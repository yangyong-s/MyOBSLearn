# OBS Learning Lab · 一台摄像头的 23 个实验

## 当前练习 · 摄像头、OBS 节目输出与麦克风

```sh
./src/starter/build.sh
```

脚本编译成功后会自动打开 `build/ObsCaptureStarter.app`。脚本可从任意工作目录调用，额外的 `-D` 参数会传给 CMake，例如 `-Drepo=/主工程路径 -Dobs_build=/OBS构建路径`。

点击「开启摄像头」后，左侧 CAM 显示 Qt 采集的相机画面，右侧 PGM 显示 OBS 场景合成后的 1280×720 节目输出。两边都保持原始画面比例。摄像头和麦克风可以独立开启和关闭，首次使用请允许 macOS 访问设备。麦克风采集 48 kHz 单声道 Float PCM，界面显示每批采样的峰值。

用「加分」「减分」「重置比分」控制右侧 PGM 左上角的比分牌，最低为 0。比分牌作为独立的 OBS 同步视频源，通过 `video_render` 叠加到节目画面。相机关着时也可以练习计分。

从 [Devices.cpp](src/capture/Devices.cpp) 的 `QVideoSink::videoFrameChanged` 和 `QIODevice::readyRead` 可以看到设备数据如何进入 [采集练习入口](src/starter/main.cpp)。相机帧一路进入左侧预览，一路通过 `obs_source_output_video` 送进 OBS 异步源。右侧通过 `obs_add_raw_video_callback` 接收节目帧。

CMake 已为 `ObsCaptureStarter` 配好同一套 Studio Debug 的 OBS 头文件、libobs、运行搜索路径与 Metal 模块位置。下面的命令会检查 OBS 初始化，并用测试图验证节目输出和比分牌更新，无需开启摄像头。

```sh
build/ObsCaptureStarter.app/Contents/MacOS/ObsCaptureStarter --check-obs
```

通过 Xcode 调试时，打开 `xcode/ObsLearningLab.xcodeproj`，选 `ObsCaptureStarter` scheme 和 My Mac。建议在 `Devices::video` 的发出与接收处各设一个断点，方便顺着同一帧走到预览。

## 原 23 节实验

在 Finder 中双击 `build/ObsLearningLab.app`。默认出现运动球场，左侧 CAM 是送帧之前的输入，右侧 PGM 是 OBS 实际合成的画面。切换课程会重新创建实验并停止当前录制或回放。设备开关独立保留，直到手动关闭、退出或第 23 节释放资源。

### 建议先动手的三个实验

1. 选第 07 节，打开摄像头。点击「暂停送帧」，挥手观察左边，再点「单帧」。右边只更新一帧。展开源码找 `obs_source_output_video`，点击「连续送帧」恢复。
2. 选第 15 节，显示比分、加一分并拖动不透明度。观察左边始终没有比分牌。项目使用 GPU 绘制比分牌，这里为便于初学者阅读，先用 QPainter 画透明图，再交给 OBS 合成。
3. 选第 10 节，单独开启麦克风。录制 5 秒并在画面中拍手。点「回看文件」用系统播放器打开。对比额外偏移为 0 和晚 200 ms 时的效果。两个电平条显示最近约 8 秒的输入及节目峰值，横向按界面采样顺序排列。它们不能自动检测拍手动作或测量精确口型差。负值会提前音频时间戳，过期数据可能丢失。

录制默认保存在 `~/Movies/ObsLearningLab/`。麦克风关闭时写入静音，应用不做扬声器监听。第一次点击设备按钮时由 macOS 询问权限。拒绝后可在系统设置的「隐私与安全性」中为当前运行的 App 允许访问再重试。没有可用设备时仍然可以学习测试画面。使用默认摄像头和默认麦克风，麦克风须支持 48 kHz 单声道 Float。应用不会发起直播连接。

## 点按钮以后，下一行代码在哪里？

「运行源码」来自本次构建打包的真实文件。每个 Example.inc 都是 C++，在 Experiment 内通过 [Activities.inc](src/core/Activities.inc) 编译。注释标明按钮编号，滑块传入 -1。修改后需要重新编译。上方下拉框可读共用代码，「定位源码」与「项目对照」在 Finder 中定位本示例与原工程的文件。

- [Window.cpp](src/ui/Window.cpp) 发送按钮编号和参数。媒体线程在 [Engine.cpp](src/core/Engine.cpp) 的 Engine::run 接收，调用 Experiment::action，再进入 lesson01 至 lesson23。
- [Devices.cpp](src/capture/Devices.cpp) 使用 QCamera、QVideoSink 与 QAudioSource 采集。媒体线程每秒尝试提交 30 次，视频取最近一幅画面，音频按顺序消耗采样。CAM 标签是教学帧号换算时间，Qt 到达时刻在媒体线程接收时记录，不是设备硬件时钟。
- [Bootstrap.inc](src/core/Bootstrap.inc) 初始化 libobs、Metal、混音器和插件。Experiment::setup 建立源和场景，frame 送帧，receive 拷贝节目画面。第 12 节的教学队列与本工程扩展的 OBS 丢帧回调分别计数。第 13 节和 17 节的 B 机位由同一摄像头派生。
- [Sink.hpp](src/output/Sink.hpp) 连接 x264、AAC 和输出。第 18、19 节先点开启缓存，等待 6 秒再回放，片长受关键帧影响。媒体源只在节目里播放，现场仍继续写入缓存。第 20 节用相同运动球场对比输出设置。第 22 节使用临时 MP4 模拟连接，编码真实执行，网络状态为教学模拟。
- 第 23 节停止设备、注销回调、解除 OBS 输出通道并释放实验场景。「重新初始化」重建媒体管线。全局 obs_shutdown 在关闭整个 App 时调用。

## 课程索引

| 节 | 打开 C++ 示例 | 先点哪个按钮 |
| --- | --- | --- |
| 01 | [配置如何传给源？](src/lessons/01-data/Example.inc) | 创建配置 |
| 02 | [创建、更新和销毁源](src/lessons/02-source/Example.inc) | 创建图形源 |
| 03 | [改变场景项的位置](src/lessons/03-scene/Example.inc) | 添加副画面 |
| 04 | [弱引用还能找到源吗？](src/lessons/04-refs/Example.inc) | 持有强引用 |
| 05 | [同步绘制与异步送帧](src/lessons/05-sync/Example.inc) | 同步绘制 |
| 06 | [拆开一帧像素](src/lessons/06-pixels/Example.inc) | RGBA |
| 07 | [送出一帧视频](src/lessons/07-frame/Example.inc) | 暂停送帧 |
| 08 | [声音一包有多久？](src/lessons/08-audio/Example.inc) | 48 kHz |
| 09 | [一帧里的三种时间](src/lessons/09-pts/Example.inc) | 纳秒 |
| 10 | [拍手声与画面对齐了吗？](src/lessons/10-clap/Example.inc) | 晚 200 ms |
| 11 | [音频包为什么会迟到？](src/lessons/11-jitter/Example.inc) | 注入抖动 |
| 12 | [缓冲越大越好吗？](src/lessons/12-queue/Example.inc) | 模拟卡顿 |
| 13 | [两台相机能同时看见进球吗？](src/lessons/13-dual/Example.inc) | 延迟 400 ms |
| 14 | [原始输入与节目画面](src/lessons/14-preview/Example.inc) | 加节目角标 |
| 15 | [给球场加比分牌](src/lessons/15-score/Example.inc) | 显示比分 |
| 16 | [谁盖住了谁？](src/lessons/16-layers/Example.inc) | 画中画 |
| 17 | [切镜时声音跟着谁？](src/lessons/17-routing/Example.inc) | 静音 / 恢复 |
| 18 | [回看刚才的进球](src/lessons/18-replay/Example.inc) | 开启缓存 |
| 19 | [旧回放结束时怎样安全返回？](src/lessons/19-return/Example.inc) | 开启缓存 |
| 20 | [码率、分辨率和帧率](src/lessons/20-encoder/Example.inc) | 切换 720/360p |
| 21 | [从编码器写到 MP4](src/lessons/21-output/Example.inc) | 开始录制 |
| 22 | [直播状态机 · 离线模拟](src/lessons/22-live/Example.inc) | 模拟连接 |
| 23 | [资源释放与重新初始化](src/lessons/23-close/Example.inc) | 停止并释放 |

## 编译与调试

这是 macOS arm64 本地开发程序。独立于主工程构建，依赖现有仓库的 Qt 6、XBotGo UI Kit、FFmpeg 以及 build_macos_run 中同一版本的 Studio Debug Frameworks 和插件。构建配置参考桌面 MiniStudioOBS，复用了其中的设备采集、球场绘制、加载及输出代码并做了调整。无需启动 Studio，也无需连接 FalconM。不要单独移动 App 或清理被引用的依赖目录。

```sh
cd ~/Desktop/MyProject/ObsLearningLab
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build build --parallel 6
open build/ObsLearningLab.app
```

打开 `xcode/ObsLearningLab.xcodeproj`，选 ObsLearningLab scheme 和 My Mac。按 ⌘⇧O 搜索 Engine.cpp，在 Engine::run 处打断点，按 ⌘R 运行。也可直接在第 07 节 submit 内的送帧处设置条件断点 `single == true`，按「单帧」触发。长时间暂停渲染线程会改变时间关系，测延迟时请关闭断点。

```sh
cmake -S . -B xcode -G Xcode -DCMAKE_OSX_ARCHITECTURES=arm64
cmake --build xcode --config Debug --target ObsLearningLab --parallel 6
open xcode/ObsLearningLab.xcodeproj
```

若主工程位置改变，在新构建目录传入 `-Drepo=/新的仓库路径 -Dobs_build=/已有OBS构建目录`。依赖版本改变时也可以用 `-Dqt_root=...` 和 `-Dff_root=...` 指定匹配版本。应用通过开发目录查找源码，若移动学习工程也要重新配置。

## 验证

运行 `bash tests/smoke.sh`。自动演示约 80 秒，使用测试画面与静音，不触发设备授权。不要在演示期间手动干预窗口。它会保存 4 个视频与部分课程截图到终端打印的临时目录，并调用 AVFoundation 检查音轨、分辨率、帧率和画面解码。正常使用的学习进度不会被自动演示覆盖。

手动检查可按以下顺序进行。

- 第一次拒绝摄像头或麦克风，确认提示原因、按钮可重试且测试画面继续。重新授权后确认左右画面、拍手峰值及录制声音。
- 停掉外接设备，确认设备错误或摄像头长时间无帧时回落到测试画面。测试画面正常不代表真实设备可用。
- 录制时切课或退出，确认文件封装完成。回放时连续点重新回放，再手动返回，确认不会被上次的结束通知打断。
- 在第 23 节反复停止与重建。检查运行日志、系统摄像头指示灯和学习进度恢复。
