#ifndef MEDIAPLAYER_H
#define MEDIAPLAYER_H

#include <QMainWindow>
#include <QFileDialog>
#include <QMessageBox>
#include <QSlider>
#include <QTimer>
#include <QLabel>
#include <QToolBar>
#include <QAction>
#include <QStyle>
#include <QBoxLayout>
#include <QHBoxLayout>
#include <QVBoxLayout>

#include "FFmpegDecoder.h"
#include "AudioOutput.h"
#include "VideoWidget.h"

class MediaPlayer : public QMainWindow {
    Q_OBJECT

public:
    explicit MediaPlayer(QWidget *parent = nullptr);
    ~MediaPlayer();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void openFile();
    void playPause();
    void stop();
    void seekForward();
    void seekBackward();
    void onSliderPressed();
    void onSliderReleased();
    void updatePosition();
    void updateDuration();
    void onPlaybackFinished();

    void onVolumeChanged(int volume);
    void toggleMute();

private:
    void setupUI();
    void setupConnections();
    QString formatTime(qint64 ms) const;

    FFmpegDecoder *m_decoder = nullptr;
    AudioOutput *m_audioOutput = nullptr;
    VideoWidget *m_videoWidget = nullptr;

    QWidget *m_centralWidget = nullptr;
    QVBoxLayout *m_mainLayout = nullptr;

    QWidget *m_controlWidget = nullptr;
    QHBoxLayout *m_controlLayout = nullptr;

    QSlider *m_positionSlider = nullptr;
    QSlider *m_volumeSlider = nullptr;
    QLabel *m_timeLabel = nullptr;
    QLabel *m_volumeIcon = nullptr;

    QToolBar *m_toolBar = nullptr;
    QAction *m_openAction = nullptr;
    QAction *m_playPauseAction = nullptr;
    QAction *m_stopAction = nullptr;
    QAction *m_muteAction = nullptr;

    QTimer *m_positionTimer = nullptr;
    bool m_isSliderDragging = false;
    bool m_isMuted = false;
    int m_lastVolume = 100;
    QString m_currentFile;
};

#endif // MEDIAPLAYER_H
