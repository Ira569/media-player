#include "FFmpegDecoder.h"
#include <QDebug>
#include <QFileInfo>

FFmpegDecoder::FFmpegDecoder(QObject *parent)
    : QObject(parent)
    , m_decodeThread(new QThread(this))
{
    // 注册所有FFmpeg格式和编解码器
    avformat_network_init();
    av_register_all();

    moveToThread(m_decodeThread);
    m_decodeThread->start();

    m_rawFrame = av_frame_alloc();
    m_packet = av_packet_alloc();
}

FFmpegDecoder::~FFmpegDecoder()
{
    stop();
    closeFile();

    if (m_rawFrame) {
        av_frame_free(&m_rawFrame);
        m_rawFrame = nullptr;
    }
    if (m_packet) {
        av_packet_free(&m_packet);
        m_packet = nullptr;
    }
    if (m_audioBuffer) {
        av_free(m_audioBuffer);
        m_audioBuffer = nullptr;
    }

    if (m_decodeThread->isRunning()) {
        m_decodeThread->quit();
        m_decodeThread->wait();
    }
}

bool FFmpegDecoder::openFile(const QString &filePath)
{
    QMutexLocker locker(&m_mutex);

    closeFile();

    // 打开输入文件
    int ret = avformat_open_input(&m_formatContext, filePath.toUtf8().constData(), nullptr, nullptr);
    if (ret < 0) {
        char errorBuffer[AV_ERROR_MAX_STRING_SIZE];
        av_strerror(ret, errorBuffer, sizeof(errorBuffer));
        emit errorOccurred(QString("无法打开文件: %1").arg(errorBuffer));
        return false;
    }

    // 获取流信息
    ret = avformat_find_stream_info(m_formatContext, nullptr);
    if (ret < 0) {
        emit errorOccurred("无法获取流信息");
        return false;
    }

    // 查找视频和音频流
    for (unsigned int i = 0; i < m_formatContext->nb_streams; ++i) {
        AVStream *stream = m_formatContext->streams[i];
        const AVCodec *codec = avcodec_find_decoder(stream->codecpar->codec_id);

        if (!codec) {
            continue;
        }

        if (stream->codecpar->codec_type == AVMEDIA_TYPE_VIDEO && m_videoStreamIndex < 0) {
            m_videoStreamIndex = i;
            m_videoCodecContext = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(m_videoCodecContext, stream->codecpar);

            // 启用多线程解码
            m_videoCodecContext->thread_count = QThread::idealThreadCount();
            avcodec_open2(m_videoCodecContext, codec, nullptr);

            // 初始化视频缩放上下文
            m_swsContext = sws_getContext(
                m_videoCodecContext->width,
                m_videoCodecContext->height,
                m_videoCodecContext->pix_fmt,
                m_videoCodecContext->width,
                m_videoCodecContext->height,
                AV_PIX_FMT_RGB0,
                SWS_BILINEAR,
                nullptr, nullptr, nullptr
            );

        } else if (stream->codecpar->codec_type == AVMEDIA_TYPE_AUDIO && m_audioStreamIndex < 0) {
            m_audioStreamIndex = i;
            m_audioCodecContext = avcodec_alloc_context3(codec);
            avcodec_parameters_to_context(m_audioCodecContext, stream->codecpar);

            m_audioCodecContext->thread_count = QThread::idealThreadCount();
            avcodec_open2(m_audioCodecContext, codec, nullptr);

            // 初始化音频重采样上下文
            m_swrContext = swr_alloc();
            swr_alloc_set_opts(
                m_swrContext,
                AV_CH_LAYOUT_STEREO,           // 输出立体声
                AV_SAMPLE_FMT_S16,              // 输出16位有符号
                m_audioCodecContext->sample_rate,
                m_audioCodecContext->channel_layout,
                m_audioCodecContext->sample_fmt,
                m_audioCodecContext->sample_rate,
                0, nullptr
            );
            swr_init(m_swrContext);

            // 分配音频缓冲区
            m_audioBufferSize = av_samples_get_buffer_size(
                nullptr, 2, 4096, AV_SAMPLE_FMT_S16, 0
            );
            m_audioBuffer = (uint8_t *)av_malloc(m_audioBufferSize);
        }
    }

    if (m_videoStreamIndex < 0 && m_audioStreamIndex < 0) {
        emit errorOccurred("未找到可用的音视频流");
        return false;
    }

    // 获取总时长
    if (m_formatContext->duration != AV_NOPTS_VALUE) {
        m_duration = m_formatContext->duration / 1000; // 转换为毫秒
        emit durationChanged(m_duration);
    }

    emit stateChanged(false);
    return true;
}

void FFmpegDecoder::closeFile()
{
    QMutexLocker locker(&m_mutex);

    if (m_swsContext) {
        sws_freeContext(m_swsContext);
        m_swsContext = nullptr;
    }

    if (m_swrContext) {
        swr_free(&m_swrContext);
        m_swrContext = nullptr;
    }

    if (m_videoCodecContext) {
        avcodec_free_context(&m_videoCodecContext);
        m_videoCodecContext = nullptr;
    }

    if (m_audioCodecContext) {
        avcodec_free_context(&m_audioCodecContext);
        m_audioCodecContext = nullptr;
    }

    if (m_formatContext) {
        avformat_close_input(&m_formatContext);
        m_formatContext = nullptr;
    }

    m_videoStreamIndex = -1;
    m_audioStreamIndex = -1;
    m_duration = 0;
    m_currentPosition = 0;
    m_state = Stopped;
}

void FFmpegDecoder::play()
{
    QMutexLocker locker(&m_mutex);

    if (m_state == Paused) {
        m_state = Playing;
        m_condition.wakeAll();
        emit stateChanged(true);
        return;
    }

    if (!m_formatContext) {
        return;
    }

    m_state = Playing;
    QTimer::singleShot(0, this, &FFmpegDecoder::run);
    emit stateChanged(true);
}

void FFmpegDecoder::pause()
{
    QMutexLocker locker(&m_mutex);

    if (m_state == Playing) {
        m_state = Paused;
        emit stateChanged(false);
    }
}

void FFmpegDecoder::stop()
{
    QMutexLocker locker(&m_mutex);

    m_stopRequested = true;
    m_state = Stopped;
    m_condition.wakeAll();
    emit stateChanged(false);
}

void FFmpegDecoder::seek(qint64 positionMs)
{
    QMutexLocker locker(&m_mutex);

    if (!m_formatContext) {
        return;
    }

    int64_t timestamp = positionMs * 1000; // 转换为微秒
    av_seek_frame(m_formatContext, -1, timestamp, AVSEEK_FLAG_BACKWARD);
    m_currentPosition = positionMs;

    // 清空解码器缓冲区
    if (m_videoCodecContext) {
        avcodec_flush_buffers(m_videoCodecContext);
    }
    if (m_audioCodecContext) {
        avcodec_flush_buffers(m_audioCodecContext);
    }
}

void FFmpegDecoder::setVolume(int volume)
{
    QMutexLocker locker(&m_mutex);
    m_volume = qBound(0, volume, 100);
}

void FFmpegDecoder::run()
{
    QMutexLocker locker(&m_mutex);

    while (m_state == Playing && !m_stopRequested) {
        if (m_formatContext->pb->eof_reached) {
            emit playbackFinished();
            m_state = Stopped;
            emit stateChanged(false);
            break;
        }

        // 读取数据包
        int ret = av_read_frame(m_formatContext, m_packet);
        if (ret < 0) {
            if (ret == AVERROR_EOF) {
                emit playbackFinished();
                m_state = Stopped;
                emit stateChanged(false);
            }
            break;
        }

        // 处理数据包
        if (m_packet->stream_index == m_videoStreamIndex ||
            m_packet->stream_index == m_audioStreamIndex) {
            decodePacket(m_packet);
        }

        av_packet_unref(m_packet);

        // 更新当前位置
        updatePosition();
    }
}

bool FFmpegDecoder::decodePacket(AVPacket *packet)
{
    int ret = avcodec_send_packet(
        packet->stream_index == m_videoStreamIndex ? m_videoCodecContext : m_audioCodecContext,
        packet
    );

    if (ret < 0) {
        return false;
    }

    while (ret >= 0) {
        ret = avcodec_receive_frame(
            packet->stream_index == m_videoStreamIndex ? m_videoCodecContext : m_audioCodecContext,
            m_rawFrame
        );

        if (ret == AVERROR(EAGAIN) || ret == AVERROR_EOF) {
            break;
        } else if (ret < 0) {
            return false;
        }

        if (packet->stream_index == m_videoStreamIndex) {
            decodeVideoFrame(m_rawFrame);
        } else if (packet->stream_index == m_audioStreamIndex) {
            decodeAudioFrame(m_rawFrame);
        }
    }

    return true;
}

bool FFmpegDecoder::decodeVideoFrame(AVFrame *frame)
{
    if (!m_swsContext) {
        return false;
    }

    // 分配RGB图像缓冲区
    uint8_t *rgbBuffer = (uint8_t *)av_malloc(
        av_image_get_buffer_size(AV_PIX_FMT_RGB0, frame->width, frame->height, 1)
    );

    AVFrame *rgbFrame = av_frame_alloc();
    av_image_fill_arrays(rgbFrame->data, rgbFrame->linesize, rgbBuffer,
                         AV_PIX_FMT_RGB0, frame->width, frame->height, 1);

    // 转换颜色空间
    sws_scale(m_swsContext, frame->data, frame->linesize, 0, frame->height,
               rgbFrame->data, rgbFrame->linesize);

    // 创建QImage
    QImage image(rgbBuffer, frame->width, frame->height, rgbFrame->linesize[0],
                 QImage::Format_RGB32);

    // 计算PTS
    int64_t pts = 0;
    if (frame->pts != AV_NOPTS_VALUE) {
        pts = av_rescale_q(frame->pts,
                          m_formatContext->streams[m_videoStreamIndex]->time_base,
                          {1, 1000});
    }

    // 复制图像数据
    QImage clonedImage = image.copy();
    emit videoFrameAvailable(clonedImage);

    // 清理
    av_free(rgbBuffer);
    av_frame_free(&rgbFrame);

    return true;
}

bool FFmpegDecoder::decodeAudioFrame(AVFrame *frame)
{
    if (!m_swrContext || !m_audioBuffer) {
        return false;
    }

    const uint8_t **inData = (const uint8_t **)frame->extended_data;
    int inSamples = frame->nb_samples;

    // 重采样
    int outSamples = av_rescale_rnd(
        swr_get_delay(m_swrContext, frame->sample_rate) + inSamples,
        44100, frame->sample_rate, AV_ROUND_UP
    );

    int samplesConverted = swr_convert(
        m_swrContext,
        &m_audioBuffer,
        outSamples,
        inData,
        inSamples
    );

    if (samplesConverted < 0) {
        return false;
    }

    // 复制到QByteArray
    int outBufferSize = samplesConverted * 2 * sizeof(int16_t);
    QByteArray audioData((const char *)m_audioBuffer, outBufferSize);

    // 计算PTS
    int64_t pts = 0;
    if (frame->pts != AV_NOPTS_VALUE) {
        pts = av_rescale_q(frame->pts,
                          m_formatContext->streams[m_audioStreamIndex]->time_base,
                          {1, 1000});
    }

    emit audioFrameAvailable(audioData, 44100, 2);

    return true;
}

void FFmpegDecoder::updatePosition()
{
    if (!m_formatContext || m_videoStreamIndex < 0) {
        return;
    }

    AVStream *stream = m_formatContext->streams[m_videoStreamIndex];
    if (stream && stream->cur_dts != AV_NOPTS_VALUE) {
        m_currentPosition = av_rescale_q(
            stream->cur_dts,
            stream->time_base,
            {1, 1000}
        );
        emit positionChanged(m_currentPosition);
    }
}

qint64 FFmpegDecoder::duration() const
{
    return m_duration;
}

qint64 FFmpegDecoder::position() const
{
    return m_currentPosition;
}

bool FFmpegDecoder::isPlaying() const
{
    return m_state == Playing;
}

bool FFmpegDecoder::isPaused() const
{
    return m_state == Paused;
}
