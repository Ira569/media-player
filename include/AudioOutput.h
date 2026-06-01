#ifndef AUDIOOUTPUT_H
#define AUDIOOUTPUT_H

#include <QObject>
#include <QByteArray>
#include <QAudioOutput>
#include <QIODevice>
#include <QQueue>
#include <QMutex>

class AudioOutput : public QObject {
    Q_OBJECT

public:
    explicit AudioOutput(QObject *parent = nullptr);
    ~AudioOutput();

    void start(int sampleRate, int channels);
    void stop();
    void write(const QByteArray &data);
    void setVolume(int volume);

    bool isActive() const;
    qint64 bufferSize() const;

signals:
    void bufferChanged(qint64 bufferedBytes);

private:
    void processBuffer();

    QAudioOutput *m_audioOutput = nullptr;
    QIODevice *m_device = nullptr;
    QByteArray m_buffer;
    QMutex m_mutex;
    int m_sampleRate = 44100;
    int m_channels = 2;
    int m_volume = 100;

    static const int BUFFER_THRESHOLD = 8192;
};

#endif // AUDIOOUTPUT_H
