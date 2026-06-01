#ifndef FFMPEGDECODER_H
#define FFMPEGDECODER_H

extern "C" {
#include <libavformat/avformat.h>
#include <libavcodec/avcodec.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>
#include <libswresample/swresample.h>
}

#include <QObject>
#include <QMutex>
#include <QWaitCondition>
#include <QThread>
#include <QImage>
#include <QByteArray>

struct AudioFrame {
    QByteArray data;
    int sampleRate;
    int channels;
    int64_t pts = 0;
};

struct VideoFrame {
    QImage image;
    int64_t pts = 0;
};

class FFmpegDecoder : public QObject {
    Q_OBJECT

public:
    explicit FFmpegDecoder(QObject *parent = nullptr);
    ~FFmpegDecoder();

    bool openFile(const QString &filePath);
    void closeFile();
    void play();
    void pause();
    void stop();
    void seek(qint64 positionMs);
    void setVolume(int volume);

    qint64 duration() const;
    qint64 position() const;
    bool isPlaying() const;
    bool isPaused() const;

    int videoStreamIndex() const { return m_videoStreamIndex; }
    int audioStreamIndex() const { return m_audioStreamIndex; }

signals:
    void durationChanged(qint64 duration);
    void positionChanged(qint64 position);
    void stateChanged(bool playing);
    void videoFrameAvailable(const QImage &frame);
    void audioFrameAvailable(const QByteArray &data, int sampleRate, int channels);
    void errorOccurred(const QString &error);
    void playbackFinished();

protected:
    void run() override;

private:
    bool decodePacket(AVPacket *packet);
    bool decodeVideoFrame(AVFrame *frame);
    bool decodeAudioFrame(AVFrame *frame);
    void updatePosition();

    AVFormatContext *m_formatContext = nullptr;
    AVCodecContext *m_videoCodecContext = nullptr;
    AVCodecContext *m_audioCodecContext = nullptr;
    SwsContext *m_swsContext = nullptr;
    SwrContext *m_swrContext = nullptr;

    int m_videoStreamIndex = -1;
    int m_audioStreamIndex = -1;

    QThread *m_decodeThread = nullptr;
    QMutex m_mutex;
    QWaitCondition m_condition;

    enum State { Stopped, Playing, Paused };
    State m_state = Stopped;
    bool m_stopRequested = false;

    qint64 m_duration = 0;
    qint64 m_currentPosition = 0;
    int m_volume = 100;

    // 解码缓冲
    AVFrame *m_rawFrame = nullptr;
    AVPacket *m_packet = nullptr;
    uint8_t *m_audioBuffer = nullptr;
    int m_audioBufferSize = 0;
    int64_t m_audioPts = 0;
};

#endif // FFMPEGDECODER_H
