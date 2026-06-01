#include <QApplication>
#include <QMediaDevices>
#include <QStyleFactory>

#include "MediaPlayer.h"

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);

    // 设置应用信息
    app.setApplicationName("Qt FFmpeg 播放器");
    app.setApplicationVersion("1.0");
    app.setOrganizationName("MediaPlayer");

    // 设置Qt样式
    QApplication::setStyle(QStyleFactory::create("Fusion"));

    // 设置媒体设备
    QMediaDevices::availableVideoInputs();
    QMediaDevices::availableAudioInputs();
    QMediaDevices::availableAudioOutputs();

    // 创建并显示主窗口
    MediaPlayer player;
    player.show();

    return app.exec();
}
