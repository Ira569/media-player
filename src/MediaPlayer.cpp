#include "MediaPlayer.h"
#include <QMenuBar>
#include <QStatusBar>
#include <QMimeData>

MediaPlayer::MediaPlayer(QWidget *parent)
    : QMainWindow(parent)
    , m_decoder(new FFmpegDecoder(this))
    , m_audioOutput(new AudioOutput(this))
    , m_positionTimer(new QTimer(this))
{
    setupUI();
    setupConnections();

    setWindowTitle("Qt FFmpeg 播放器");
    setMinimumSize(800, 600);
    resize(1024, 768);
}

MediaPlayer::~MediaPlayer()
{
}

void MediaPlayer::setupUI()
{
    // 创建中央控件
    m_centralWidget = new QWidget(this);
    setCentralWidget(m_centralWidget);

    m_mainLayout = new QVBoxLayout(m_centralWidget);
    m_mainLayout->setContentsMargins(0, 0, 0, 0);
    m_mainLayout->setSpacing(0);

    // 视频显示区域
    m_videoWidget = new VideoWidget(this);
    m_mainLayout->addWidget(m_videoWidget, 1);

    // 控制栏
    m_controlWidget = new QWidget(this);
    m_controlWidget->setFixedHeight(60);
    m_mainLayout->addWidget(m_controlWidget);

    m_controlLayout = new QHBoxLayout(m_controlWidget);
    m_controlLayout->setContentsMargins(10, 5, 10, 5);
    m_controlLayout->setSpacing(10);

    // 时间标签
    m_timeLabel = new QLabel("00:00:00 / 00:00:00", this);
    m_timeLabel->setStyleSheet("color: white; font-size: 12px;");
    m_timeLabel->setFixedWidth(130);
    m_controlLayout->addWidget(m_timeLabel);

    // 播放进度滑块
    m_positionSlider = new QSlider(Qt::Horizontal, this);
    m_positionSlider->setRange(0, 100);
    m_positionSlider->setStyleSheet(R"(
        QSlider::groove:horizontal {
            height: 4px;
            background: #555;
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            width: 12px;
            background: #00aaff;
            border-radius: 6px;
            margin: -4px 0;
        }
        QSlider::sub-page:horizontal {
            background: #00aaff;
            border-radius: 2px;
        }
    )");
    m_controlLayout->addWidget(m_positionSlider, 1);

    // 音量图标
    m_volumeIcon = new QLabel(this);
    m_volumeIcon->setText("🔊");
    m_volumeIcon->setFixedWidth(30);
    m_controlLayout->addWidget(m_volumeIcon);

    // 音量滑块
    m_volumeSlider = new QSlider(Qt::Horizontal, this);
    m_volumeSlider->setRange(0, 100);
    m_volumeSlider->setValue(100);
    m_volumeSlider->setFixedWidth(80);
    m_volumeSlider->setStyleSheet(R"(
        QSlider::groove:horizontal {
            height: 4px;
            background: #555;
            border-radius: 2px;
        }
        QSlider::handle:horizontal {
            width: 10px;
            background: white;
            border-radius: 5px;
            margin: -3px 0;
        }
        QSlider::sub-page:horizontal {
            background: white;
            border-radius: 2px;
        }
    )");
    m_controlLayout->addWidget(m_volumeSlider);

    // 设置控制栏背景
    m_controlWidget->setStyleSheet("background-color: #2a2a2a;");

    // 添加工具栏
    m_toolBar = addToolBar("主工具栏");
    m_toolBar->setMovable(false);
    m_toolBar->setFixedHeight(40);

    // 打开文件按钮
    m_openAction = new QAction(QIcon::fromTheme("document-open"), "打开", this);
    m_openAction->setShortcut(QKeySequence::Open);
    m_toolBar->addAction(m_openAction);

    m_toolBar->addSeparator();

    // 播放/暂停按钮
    m_playPauseAction = new QAction(QIcon::fromTheme("media-playback-start"), "播放", this);
    m_playPauseAction->setShortcut(Qt::Key_Space);
    m_toolBar->addAction(m_playPauseAction);

    // 停止按钮
    m_stopAction = new QAction(QIcon::fromTheme("media-playback-stop"), "停止", this);
    m_stopAction->setShortcut(Qt::Key_S);
    m_toolBar->addAction(m_stopAction);

    m_toolBar->addSeparator();

    // 静音按钮
    m_muteAction = new QAction(QIcon::fromTheme("audio-volume-high"), "静音", this);
    m_muteAction->setShortcut(Qt::Key_M);
    m_toolBar->addAction(m_muteAction);

    // 添加工具栏样式
    m_toolBar->setStyleSheet(R"(
        QToolBar {
            background-color: #333;
            border: none;
            spacing: 5px;
            padding: 5px;
        }
        QToolButton {
            background-color: transparent;
            color: white;
            border: none;
            padding: 5px;
            border-radius: 3px;
        }
        QToolButton:hover {
            background-color: #555;
        }
        QToolButton:pressed {
            background-color: #00aaff;
        }
    )");
}

void MediaPlayer::setupConnections()
{
    // 文件操作
    connect(m_openAction, &QAction::triggered, this, &MediaPlayer::openFile);

    // 播放控制
    connect(m_playPauseAction, &QAction::triggered, this, &MediaPlayer::playPause);
    connect(m_stopAction, &QAction::triggered, this, &MediaPlayer::stop);

    // 静音控制
    connect(m_muteAction, &QAction::triggered, this, &MediaPlayer::toggleMute);
    connect(m_volumeSlider, &QSlider::valueChanged, this, &MediaPlayer::onVolumeChanged);

    // 进度条控制
    connect(m_positionSlider, &QSlider::sliderPressed, this, &MediaPlayer::onSliderPressed);
    connect(m_positionSlider, &QSlider::sliderReleased, this, &MediaPlayer::onSliderReleased);

    // 解码器信号
    connect(m_decoder, &FFmpegDecoder::videoFrameAvailable,
            m_videoWidget, &VideoWidget::displayFrame);

    connect(m_decoder, &FFmpegDecoder::audioFrameAvailable,
            [this](const QByteArray &data, int sampleRate, int channels) {
                if (!m_audioOutput->isActive()) {
                    m_audioOutput->start(sampleRate, channels);
                }
                m_audioOutput->write(data);
            });

    connect(m_decoder, &FFmpegDecoder::durationChanged, this, &MediaPlayer::updateDuration);
    connect(m_decoder, &FFmpegDecoder::positionChanged, this, &MediaPlayer::updatePosition);
    connect(m_decoder, &FFmpegDecoder::stateChanged, this, &MediaPlayer::onPlaybackFinished);
    connect(m_decoder, &FFmpegDecoder::playbackFinished, this, &MediaPlayer::onPlaybackFinished);
    connect(m_decoder, &FFmpegDecoder::errorOccurred, this, [this](const QString &error) {
        QMessageBox::critical(this, "错误", error);
    });

    // 定时更新
    connect(m_positionTimer, &QTimer::timeout, this, &MediaPlayer::updatePosition);
    m_positionTimer->setInterval(100);
}

void MediaPlayer::openFile()
{
    QString filePath = QFileDialog::getOpenFileName(
        this,
        "选择媒体文件",
        QDir::homePath(),
        "媒体文件 (*.mp4 *.avi *.mkv *.mov *.wmv *.flv *.mp3 *.wav *.flac *.aac *.m4a);;所有文件 (*.*)"
    );

    if (filePath.isEmpty()) {
        return;
    }

    m_currentFile = filePath;

    if (!m_decoder->openFile(filePath)) {
        return;
    }

    setWindowTitle(QString("正在播放: %1").arg(QFileInfo(filePath).fileName()));

    // 开始播放
    playPause();
}

void MediaPlayer::playPause()
{
    if (!m_decoder->duration()) {
        return;
    }

    if (m_decoder->isPlaying()) {
        m_decoder->pause();
        m_positionTimer->stop();
        m_playPauseAction->setIcon(QIcon::fromTheme("media-playback-start"));
        m_playPauseAction->setText("播放");
    } else {
        m_decoder->play();
        m_positionTimer->start();
        m_playPauseAction->setIcon(QIcon::fromTheme("media-playback-pause"));
        m_playPauseAction->setText("暂停");
    }
}

void MediaPlayer::stop()
{
    m_decoder->stop();
    m_positionTimer->stop();
    m_videoWidget->clear();
    m_positionSlider->setValue(0);
    m_timeLabel->setText("00:00:00 / 00:00:00");
    m_playPauseAction->setIcon(QIcon::fromTheme("media-playback-start"));
    m_playPauseAction->setText("播放");
}

void MediaPlayer::seekForward()
{
    if (!m_decoder->duration()) {
        return;
    }

    qint64 newPos = m_decoder->position() + 10000; // 快进10秒
    newPos = qMin(newPos, m_decoder->duration());
    m_decoder->seek(newPos);
}

void MediaPlayer::seekBackward()
{
    if (!m_decoder->duration()) {
        return;
    }

    qint64 newPos = m_decoder->position() - 10000; // 快退10秒
    newPos = qMax(newPos, 0);
    m_decoder->seek(newPos);
}

void MediaPlayer::onSliderPressed()
{
    m_isSliderDragging = true;
    m_positionTimer->stop();
}

void MediaPlayer::onSliderReleased()
{
    if (!m_decoder->duration()) {
        m_isSliderDragging = false;
        return;
    }

    qint64 newPos = (m_positionSlider->value() * m_decoder->duration()) / 100;
    m_decoder->seek(newPos);
    m_isSliderDragging = false;

    if (m_decoder->isPlaying()) {
        m_positionTimer->start();
    }
}

void MediaPlayer::updatePosition()
{
    if (m_isSliderDragging) {
        return;
    }

    if (!m_decoder->duration()) {
        return;
    }

    qint64 currentPos = m_decoder->position();
    qint64 duration = m_decoder->duration();

    // 更新滑块
    int sliderValue = (duration > 0) ? (currentPos * 100) / duration : 0;
    m_positionSlider->setValue(sliderValue);

    // 更新时间标签
    m_timeLabel->setText(QString("%1 / %2")
        .arg(formatTime(currentPos))
        .arg(formatTime(duration)));
}

void MediaPlayer::updateDuration()
{
    qint64 duration = m_decoder->duration();
    if (duration > 0) {
        m_positionSlider->setValue(0);
        m_timeLabel->setText(QString("00:00:00 / %1").arg(formatTime(duration)));
    }
}

void MediaPlayer::onPlaybackFinished()
{
    m_positionTimer->stop();
    m_positionSlider->setValue(100);
    m_playPauseAction->setIcon(QIcon::fromTheme("media-playback-start"));
    m_playPauseAction->setText("播放");
}

void MediaPlayer::onVolumeChanged(int volume)
{
    m_audioOutput->setVolume(volume);
    m_isMuted = (volume == 0);
    updateMuteIcon();
}

void MediaPlayer::toggleMute()
{
    if (m_isMuted) {
        m_volumeSlider->setValue(m_lastVolume);
        m_isMuted = false;
    } else {
        m_lastVolume = m_volumeSlider->value();
        m_volumeSlider->setValue(0);
        m_isMuted = true;
    }
    updateMuteIcon();
}

QString MediaPlayer::formatTime(qint64 ms) const
{
    qint64 seconds = ms / 1000;
    qint64 minutes = seconds / 60;
    qint64 hours = minutes / 60;

    seconds %= 60;
    minutes %= 60;

    if (hours > 0) {
        return QString("%1:%2:%3")
            .arg(hours, 2, 10, QChar('0'))
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    } else {
        return QString("%1:%2")
            .arg(minutes, 2, 10, QChar('0'))
            .arg(seconds, 2, 10, QChar('0'));
    }
}

void MediaPlayer::updateMuteIcon()
{
    if (m_isMuted || m_volumeSlider->value() == 0) {
        m_volumeIcon->setText("🔇");
    } else if (m_volumeSlider->value() < 50) {
        m_volumeIcon->setText("🔉");
    } else {
        m_volumeIcon->setText("🔊");
    }
}

void MediaPlayer::dragEnterEvent(QDragEnterEvent *event)
{
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MediaPlayer::dropEvent(QDropEvent *event)
{
    const QMimeData *mimeData = event->mimeData();
    if (mimeData->hasUrls()) {
        QUrl url = mimeData->urls().first();
        if (url.isLocalFile()) {
            QString filePath = url.toLocalFile();
            if (m_decoder->openFile(filePath)) {
                m_currentFile = filePath;
                setWindowTitle(QString("正在播放: %1").arg(QFileInfo(filePath).fileName()));
                playPause();
            }
        }
    }
}
