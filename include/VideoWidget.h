#ifndef VIDEOWIDGET_H
#define VIDEOWIDGET_H

#include <QWidget>
#include <QImage>
#include <QPaintEvent>
#include <QResizeEvent>
#include <QMutex>

class VideoWidget : public QWidget {
    Q_OBJECT

public:
    explicit VideoWidget(QWidget *parent = nullptr);
    ~VideoWidget();

    void displayFrame(const QImage &frame);
    void clear();

    Qt::AspectRatioMode aspectRatioMode() const;
    void setAspectRatioMode(Qt::AspectRatioMode mode);

protected:
    void paintEvent(QPaintEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    void updateScaledFrame();

    QImage m_currentFrame;
    QImage m_scaledFrame;
    QMutex m_mutex;
    Qt::AspectRatioMode m_aspectRatioMode = Qt::KeepAspectRatio;
    QSize m_videoSize;
};

#endif // VIDEOWIDGET_H
