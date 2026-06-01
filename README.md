# Qt FFmpeg 音视频播放器

基于 Qt6 和 FFmpeg 的轻量级音视频播放器，支持多种媒体格式。

## 功能特性

- 支持常见音视频格式（MP4, AVI, MKV, MOV, WMV, FLV, MP3, WAV, FLAC, AAC 等）
- 视频播放（支持多种编码格式）
- 音频播放
- 播放控制（播放/暂停/停止/快进/快退）
- 进度条拖动定位
- 音量控制
- 静音切换
- 支持拖拽打开文件
- 支持文件对话框打开

## 系统要求

- Qt 6.0+
- FFmpeg 开发库
- CMake 3.16+
- C++17 编译器

## 依赖安装

### Ubuntu / Debian
```bash
sudo apt-get update
sudo apt-get install qt6-base-dev qt6-multimedia-dev
sudo apt-get install libavcodec-dev libavformat-dev libavutil-dev libswscale-dev libswresample-dev
sudo apt-get install cmake build-essential pkg-config
```

### Fedora / RHEL
```bash
sudo dnf install qt6-qtbase qt6-qtmultimedia
sudo dnf install ffmpeg-devel
sudo dnf install cmake gcc-c++ pkg-config
```

### macOS (Homebrew)
```bash
brew install qt6
brew install ffmpeg
brew install cmake
```

### Windows
需要安装 MSVC 编译工具链、Qt6 和 FFmpeg 库。

## 构建项目

```bash
# 创建构建目录
mkdir build
cd build

# 配置 CMake
cmake ..

# 编译
cmake --build . --parallel

# 运行
./MediaPlayer
```

## 项目结构

```
media-player/
├── CMakeLists.txt          # CMake 构建配置
├── include/                 # 头文件目录
│   ├── FFmpegDecoder.h      # FFmpeg 解码器封装
│   ├── AudioOutput.h        # Qt 音频输出模块
│   ├── VideoWidget.h        # Qt 视频显示组件
│   └── MediaPlayer.h        # 主播放器类
├── src/                     # 源文件目录
│   ├── main.cpp             # 程序入口
│   ├── FFmpegDecoder.cpp    # FFmpeg 解码器实现
│   ├── AudioOutput.cpp      # 音频输出实现
│   ├── VideoWidget.cpp      # 视频显示实现
│   └── MediaPlayer.cpp      # 主播放器实现
└── README.md                # 项目说明
```

## 核心模块说明

### FFmpegDecoder
封装 FFmpeg 的解码功能，负责：
- 打开和解析媒体文件
- 解码视频帧并转换为 QImage
- 解码音频帧并进行重采样
- 管理播放状态和进度

### AudioOutput
基于 Qt Multimedia 的音频输出模块，负责：
- 管理 QAudioOutput
- 接收解码后的音频数据
- 控制音量

### VideoWidget
自定义 Qt 组件，负责：
- 显示视频帧
- 支持多种宽高比模式
- 响应窗口大小变化

### MediaPlayer
主窗口和业务逻辑，负责：
- UI 界面管理
- 播放控制
- 信号槽连接

## 快捷键

| 快捷键 | 功能 |
|--------|------|
| Space | 播放/暂停 |
| S | 停止 |
| M | 静音切换 |
| Ctrl+O | 打开文件 |
| 左箭头 | 快退 10 秒 |
| 右箭头 | 快进 10 秒 |

## 注意事项

1. 首次运行前请确保系统已安装 FFmpeg 运行库
2. 支持的视频编解码器取决于系统安装的 FFmpeg 版本
3. 音频输出使用 Qt Multimedia 的默认音频设备

## 许可证

MIT License
