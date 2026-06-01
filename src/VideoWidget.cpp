#include "VideoWidget.h"

VideoWidget::VideoWidget(QWidget *parent)
    : QWidget(parent)
{
    // 设置背景色
    setAutoFillBackground(true);
    QPalette palette;
    palette.setColor(QPalette::Window, Qt::black);
    setPalette(palette);

    // 启用鼠标跟踪以支持拖放
    setMouseTracking(true);
    setAcceptDrops(true);
}

VideoWidget::~VideoWidget()
{
}

void VideoWidget::displayFrame(const QImage &frame)
{
    QMutexLocker locker(&m_mutex);
    m_currentFrame = frame;
    m_videoSize = frame.size();
    updateScaledFrame();
    update();
}

void VideoWidget::clear()
{
    QMutexLocker locker(&m_mutex);
    m_currentFrame = QImage();
    m_scaledFrame = QImage();
    update();
}

Qt::AspectRatioMode VideoWidget::aspectRatioMode() const
{
    return m_aspectRatioMode;
}

void VideoWidget::setAspectRatioMode(Qt::AspectRatioMode mode)
{
    m_aspectRatioMode = mode;
    updateScaledFrame();
    update();
}

void VideoWidget::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setRenderHint(QPainter::SmoothPixmapTransform);

    QMutexLocker locker(&m_mutex);

    if (m_scaledFrame.isNull()) {
        // 绘制黑色背景
        painter.fillRect(rect(), Qt::black);
        return;
    }

    // 绘制缩放后的帧
    painter.drawImage(rect(), m_scaledFrame);
}

void VideoWidget::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    updateScaledFrame();
}

void VideoWidget::updateScaledFrame()
{
    QMutexLocker locker(&m_mutex);

    if (m_currentFrame.isNull()) {
        m_scaledFrame = QImage();
        return;
    }

    // 根据宽高比模式计算缩放尺寸
    if (m_aspectRatioMode == Qt::IgnoreAspectRatio) {
        m_scaledFrame = m_currentFrame.scaled(size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation);
    } else if (m_aspectRatioMode == Qt::KeepAspectRatio) {
        m_scaledFrame = m_currentFrame.scaled(size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    } else if (m_aspectRatioMode == Qt::KeepAspectRatioByExpanding) {
        m_scaledFrame = m_currentFrame.scaled(size(), Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);

        // 如果图像大于窗口，裁剪到居中
        if (m_scaledFrame.width() > width() || m_scaledFrame.height() > height()) {
            int x = (m_scaledFrame.width() - width()) / 2;
            int y = (m_scaledFrame.height() - height()) / 2;
            m_scaledFrame = m_scaledFrame.copy(x, y, width(), height());
        }
    }
}
