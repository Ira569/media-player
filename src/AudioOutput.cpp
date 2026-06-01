#include "AudioOutput.h"

AudioOutput::AudioOutput(QObject *parent)
    : QObject(parent)
{
}

AudioOutput::~AudioOutput()
{
    stop();
}

void AudioOutput::start(int sampleRate, int channels)
{
    if (m_audioOutput) {
        stop();
    }

    m_sampleRate = sampleRate;
    m_channels = channels;

    QAudioFormat format;
    format.setSampleRate(sampleRate);
    format.setChannelCount(channels);
    format.setSampleFormat(QAudioFormat::Int16);

    QAudioDevice info(QMediaDevices::defaultAudioOutput());
    if (!info.isFormatSupported(format)) {
        qWarning() << "不支持的音频格式，使用默认值";
        format = info.defaultFormat();
    }

    m_audioOutput = new QAudioOutput(format, this);
    m_audioOutput->setVolume(m_volume / 100.0f);
    m_device = m_audioOutput->start();
}

void AudioOutput::stop()
{
    if (m_audioOutput) {
        m_audioOutput->stop();
        delete m_audioOutput;
        m_audioOutput = nullptr;
        m_device = nullptr;
    }
}

void AudioOutput::write(const QByteArray &data)
{
    if (!m_device || !m_audioOutput) {
        return;
    }

    QMutexLocker locker(&m_mutex);
    m_buffer.append(data);

    // 当缓冲区足够大时写入音频数据
    if (m_buffer.size() >= BUFFER_THRESHOLD) {
        m_device->write(m_buffer);
        m_buffer.clear();
        emit bufferChanged(0);
    }
}

void AudioOutput::setVolume(int volume)
{
    m_volume = qBound(0, volume, 100);
    if (m_audioOutput) {
        m_audioOutput->setVolume(m_volume / 100.0f);
    }
}

bool AudioOutput::isActive() const
{
    return m_audioOutput && m_audioOutput->state() == QAudioOutput::ActiveState;
}

qint64 AudioOutput::bufferSize() const
{
    QMutexLocker locker(&m_mutex);
    return m_buffer.size();
}

void AudioOutput::processBuffer()
{
    QMutexLocker locker(&m_mutex);

    if (m_device && !m_buffer.isEmpty()) {
        m_device->write(m_buffer);
        m_buffer.clear();
        emit bufferChanged(0);
    }
}
