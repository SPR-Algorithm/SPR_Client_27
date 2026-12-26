# SPR 客户端使用指南

本指南从 GitHub 下载开始，依次完成编译、离线打开、模拟裁判数据和现场接入。以下命令从含有 `CMakeLists.txt` 的仓库根目录执行，除非步骤注明要切换目录。

## 1. 获取源码

GitHub 的 **Code → Download ZIP** 提供源码压缩包。解压后进入含 `CMakeLists.txt` 的目录。需要后续用 Git 更新时，改用以下命令下载。

```bash
git clone https://github.com/SPR-Algorithm/SPR_Client_27.git
cd SPR_Client_27
```

仓库包含源码、地图等资源、模拟器及部分启动和打包工具。源码包里的 Windows 脚本用于编译和启动自定义客户端。预编译客户端、官方赛事引擎和 USB 驱动需要另行取得。手上已经有战队完整运行包的队员可以按[运行包说明](../../scripts/portable/README.md)直接运行。

## 2. 安装依赖并编译

### Windows x64，从 CMD 开始

1. **装 MSYS2** — 从 [MSYS2 官网](https://www.msys2.org/)下载 Windows x64 安装器。保留默认路径 `C:\msys64`。
2. **打开 CMD** — 打开能看到 `CMakeLists.txt` 的源码文件夹，在资源管理器地址栏输入 `cmd`，回车。

下面每次**只复制左边的命令**，上一条成功后再跑下一条。

| CMD 命令 | 这步干什么 |
| --- | --- |
| `start-windows.bat check` | 检查 MSYS2。看到 `MSYS2 found` 和 `Using UCRT64` 再继续。 |
| `start-windows.bat update` | 更新 MSYS2。遇到 `[Y/n]` 输入 `Y` 回车。 |
| `start-windows.bat setup` | 下载 UCRT64 版编译器、Qt 等依赖。遇到 `[Y/n]` 输入 `Y` 回车。看到 `Build dependencies ready` 再继续。 |
| `start-windows.bat build` | 编译并打开客户端。看到客户端界面就完成了。 |

- **提示 `MSYS2 not found`** — 先安装 MSYS2。装在其他盘时，先执行 `set "MSYS2_ROOT=D:\msys64"`（换成实际路径），再跑 `check`。
- **找不到 `mingw-w64-x86_64-qt6-serialport` 等包** — 这是旧脚本。Git 克隆用户先执行 `git pull --ff-only` 更新源码，ZIP 用户重新下载最新版。再从 `check` 开始。
- **更新提示要关闭所有 MSYS2 进程** — 输入 `Y` 回车，它会结束这轮更新。回到 CMD 再跑一次 `update`。CMD 如果也关了，就从文件夹地址栏重新打开。更新结束后再跑 `setup`。
- **以后怎么打开** — 默认安装路径直接双击源码根目录的 [start-windows.bat](../../start-windows.bat)。用自定义安装路径时，从设好 `MSYS2_ROOT` 的 CMD 执行 `start-windows.bat`。改了源码就再跑 `build`。

### Ubuntu 24.04 图形桌面

在终端执行以下命令安装系统依赖。Qt 6.8.3 与 CI 一致，从 [Qt 在线安装器](https://www.qt.io/download-qt-installer)选择 **Desktop gcc 64-bit**，并安装 **Qt Multimedia** 和 **Qt Serial Port**。

```bash
sudo apt update
sudo apt install -y git build-essential cmake ninja-build pkg-config \
  libgl1-mesa-dev libxcb-cursor0 libxkbcommon-x11-0 libpulse0 libasound2t64 \
  fonts-noto-cjk libabsl-dev libprotobuf-dev protobuf-compiler libpaho-mqtt-dev \
  libavcodec-dev libavformat-dev libavutil-dev libswscale-dev
```

进入源码目录后配置、编译并启动。将 `qt_prefix` 改为实际安装前缀，且从有桌面会话的终端启动。

```bash
qt_prefix="$HOME/Qt/6.8.3/gcc_64"
cmake -S . -B build/linux -G Ninja -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=OFF -DCMAKE_PREFIX_PATH="$qt_prefix"
cmake --build build/linux --parallel 4
(cd build/linux && ./RoboMasterClient2025)
```

编译后的程序沿用兼容文件名 `RoboMasterClient2025`。构建会把配置与声音资源复制到程序目录。后续都从该目录启动，以便使用同一份本地配置。配置阶段如提示未找到 Paho MQTT 或 FFmpeg，界面仍可用于离线预览，相关通信或视频功能需要补齐依赖后重新配置和编译。

## 3. 离线打开并检查界面

1. 按上述系统对应的启动命令打开客户端。初次启动保持示例配置，地址指向本机，无需接赛事路由器。
2. 按 `P` 打开设置，选择超级对抗赛、联盟赛 3V3 或联盟赛 1V1，再选择对应车位。例如选择超抗后可登录红方 3 号或蓝方 3 号。赛项和车位的对应关系见 [README](../../README.md#赛项与车位)。
3. 确认指挥屏地图与赛项匹配。按 `Ctrl+T` 切换到主图传界面，检查顶部比赛栏仍可见。按住 `Tab` 查看全屏战况，按 `M` 查看大地图。离线时等待图传、等待雷达和血量显示 `—` 均属预期。 [完整快捷键](keyboard-shortcuts.md)

到这里已经完成客户端启动。需要看动态数据时，再继续第 4 步。

超抗或 3V3 登录红方 R1、蓝方 B1 会直接进入重装操作台，按 `Ctrl+T` 返回指挥屏。手边控制器的串口接入、本机联调和初稿报文见[自定义控制器联调](custom-controller.md)，固件同学从[控制器固件对接单](controller-firmware.md)开始。

### 启动动画

- 把 [dsh-robomaster-boot 的原版视频](https://github.com/6ch3oh/dsh-robomaster-boot/blob/a9ebeaee433bddc9863095fa1fb643109b93dcaf/assets/boot.mp4) 下载为 `boot.mp4`。双击 `start-windows.bat` 时，脚本会找**项目根目录**下的 `resources/videos/boot.mp4`。直接运行可执行文件时，把视频放到**可执行文件旁**的 `resources/videos/`。
- Windows 高清版可选。原片放好后，双击一次 [prepare-boot-hq.bat](../../scripts/portable/windows/prepare-boot-hq.bat)，等转码结束。脚本需要 UCRT64 或 PATH 中的 FFmpeg。它保留原片，另存保留原音轨的 2560×1440 等比放大锐化版。以后双击 `start-windows.bat` 会优先用同目录的 `boot-hq.mp4`。若已指定 `RM_BOOT_VIDEO`，以指定路径为准。
- 默认播放视频原声。[片头专用曲](optional-audio-pack.md#开场和菜单)用 `intro.mp3`，随视频跳过。要让音乐跨界面播放，用 [bgm.mp3](optional-audio-pack.md#连续配乐与分阶段配乐)，按键跳过时配乐继续。跳过用的按键不会同时触发客户端快捷键。视频最后一帧在同一窗口淡出，红蓝底色合拢，地图上下开板，随后显示战况和阵容。顶部先滑入基地血条，再滑入前哨血条。
- 缺少视频时直接进客户端。只想静音片头，设 `RM_MUTE_BOOT=1`。跳过整个片头，设 `RM_SKIP_BOOT=1`。

### 比赛中怎么用

- 在 2027 指挥屏下方点按钮切换视图。点「战况」可停留查看，点返回或按 `Esc` 关闭。按住 `Tab` 则松手就返回。
- 看底栏的裁判、战况和雷达状态。中断后旧数字仅供参考。裁判恢复前，客户端暂停判断哪队领先。
- 联盟赛两侧可查看近一分钟的控制度或血量。鼠标移到一条曲线上，另一边同步选中同一秒。断报处留空。
- 2027 指挥屏内置开板、车列滑入、血条锁定、选车和切换面板音效。想换其中某一声，按[文件名对照表](optional-audio-pack.md#开场和菜单)放在 `resources/local-audio/`，重启即可。中途打开设置或切换视图会停止剩余的进场音效。
- [阵营语音](optional-audio-pack.md#红蓝阵营语音)按所选红蓝车位试听。开战后按己方视角播报基地警报、阵亡、复活、装配与胜负。按 `P` 调整主音量和背景音乐，播报时配乐会自动降低。
- 按 `P` → 底部「界面音效」可在本次运行中关闭进场、面板切换、选车、暂停和重装安装提示音。赛事播报仍保留。再点一次恢复。「音效未加载」表示未找到菜单音效或启动时已禁用。
- 如需从启动起就关闭这些提示音，在项目根目录的 CMD 中依次执行以下两行。

```bat
set RM_DISABLE_UI_SFX=1
start-windows.bat
```

关掉这个 CMD 窗口后，双击启动脚本即可恢复默认设置。若需关闭全部客户端音效，将第一行换成 `set RM_DISABLE_AUDIO=1`。

## 4. 在本地接入模拟比赛

建议首次在同一台 Ubuntu 主机运行客户端与模拟器，回环地址可直接复用。Windows 可使用 Git Bash，确保 Python 与 Mosquitto 可在该终端调用，按[模拟器说明](../../sim/README.md)准备环境。模拟器沿用 2026 协议基线，请在客户端设置里切换到 **2026 联调**。

1. Ubuntu 安装 Python 环境和 Mosquitto，再在源码根目录安装模拟器。

   ```bash
   sudo apt install -y python3 python3-venv mosquitto ffmpeg
   python3 -m venv sim/.venv
   sim/.venv/bin/python -m pip install -e sim
   ```

2. 从源码根目录启动模拟器，保持终端运行。

   ```bash
   bash sim/run_sim.sh --no-video --mqtt-host 127.0.0.1 --mqtt-port 3333 --current-robot-id 3
   ```

3. 确认客户端程序旁 `config.json` 的 `network.mqtt_broker`、`network.mqtt_port` 和车位分别与模拟器的 `127.0.0.1`、`3333`、红方 3 号一致。启动客户端，在 `P` 中选「2026 联调」与红方 3 号。
4. 浏览器打开 `http://127.0.0.1:8000`。在「一键赛事演示」点击「一键开始」，确认客户端阶段、倒计时、血量或赛事事件随模拟器变化。
5. 测试主图传时，保持协议服务运行，另开终端从源码根目录执行下方命令。把路径换成可播放的视频文件，保留客户端监听 UDP `3334`，用 `Ctrl+T` 查看主图传。测试工业相机时，在 Web 控制台的工业相机区域选择视频并开始推流，用指挥屏预览或 `Ctrl+Y` 查看。

   ```bash
   bash sim/run_sim.sh --video-only --video-file /path/to/demo.mp4 --target-ip 127.0.0.1
   ```

## 5. 切换到官方赛事环境

1. 在客户端设备上保留已验证可运行的构建。按本场赛项从官方渠道准备赛事引擎与官方选手端，并按对应说明安装官方图传驱动。在官方选手端登录本场车位，先验证官方软件有比赛数据和主图传。 [官方资料索引](../references/official-materials.md)
2. 用有线网络按现场分配设置本机地址及掩码。记录原有网卡配置以便恢复。接入前以当场官方说明确认 Broker 地址、端口和主图传目标。
3. 退出 SPR 客户端，编辑可执行文件旁的 `config.json`。缺少文件时从仓库的 `config.example.json` 复制。2027 档填写 `competition.profile`、`competition.mqtt_broker` 和 `competition.mqtt_port`。主图传端口同时写入 `network.video_port` 和 `video.stream_url`，模板为 `udp://0.0.0.0:3334`。工业相机复用赛事 MQTT，前提是该车位有对应数据源。 [配置说明](configuration.md)
4. 按第 2 步的启动方式重新打开。在 `P` 中选择同一赛项和车位，先确认比赛阶段与计时和官方端一致，再按 `Ctrl+T` 确认主图传。需要工业相机时单独核对该画面。
5. 联调结束后关闭客户端，恢复联调前的网卡设置。2027 正式赛场环境仍待实机验证，联调记录建议包含赛项、车位、软件版本和通过的链路。

## 常见问题

| 表现 | 检查顺序 |
| --- | --- |
| CMake 找不到 Qt、Protobuf 或 Abseil | 检查 SDK 路径与所选编译器；若换过工具链，用新的 `build/` 子目录重新配置。 |
| Windows 启动时提示缺 DLL 或 Qt platform plugin | 用本节提供的脚本启动，它会为本次运行设置依赖目录。若仍报错，检查 MSYS2 安装路径和 setup 步骤。 |
| 程序能打开但没有比赛数据 | 先查 CMake 是否启用 MQTT，再核对当前协议档位、Broker 地址、端口和车位。 |
| 有比赛数据但主图传黑屏 | 先确认视频源已出图，核对发送目的 IP、UDP 端口、客户端防火墙与 FFmpeg 解码支持。 |
| 主图传正常但工业相机等待 | 检查是否有对应车位的 MQTT `CustomByteBlock` 视频源。 |
