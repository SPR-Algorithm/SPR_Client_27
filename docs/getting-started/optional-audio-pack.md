# 可选比赛音效包

2027 指挥屏自带界面短音。阵营语音与完整配乐由本机提供，缺少录音时仍可正常操作并查看文字提示。

## 开场和菜单

直接双击 `start-windows.bat`，开场视频使用原声，指挥屏使用内置短音。要替换某一声，在项目根目录新建 `resources/local-audio/`，把对应文件放进去并重启。无需重新编译。直接运行程序时，在可执行文件旁建同名目录，或用 `RM_LOCAL_AUDIO_DIR` 指定文件夹。

| 文件名 | 触发时机 |
|---|---|
| `intro.mp3` | 随片头首帧播放，跳过或结束时停止。也可用同名 WAV、FLAC、M4A、OGG 或带声音的 MP4，保留一份即可 |
| `MenuSlideIn.wav` 或 `uslide1.wav` | 底板合拢、信息栏、车列、基地和前哨滑入 |
| `MenuSlideOut.wav` 或 `uslide2.wav` | 地图上下开板 |
| `MenuACBOpen.wav`、`MenuACBClose.wav` | 打开、关闭面板。缺少时使用 `uacbopen.wav` 或对应的滑动声 |
| `MenuClick.wav` 或 `umenucl1.wav` | 点选、选车确认 |
| `MenuTab.wav` 或 `utab.wav` | 切换视图 |

界面短音使用 PCM WAV。单独指定某一步时，可用[表中的文件名](../../ASSET_LICENSES.md#2027-指挥屏短音)，例如 `base.wav` 只给基地滑入使用。正在播放的同一条录音不会叠放。

- 未设置连续配乐时，自备的 `intro.*` 会覆盖片头原声，两者不会叠放。旧版静音的 `boot-hq.mp4` 会从同目录的 `boot.mp4` 读取声音。视频和自备音轨均不随源码分发。
- 只关闭片头声音，在 CMD 运行 `set RM_MUTE_BOOT=1` 后再启动。
- 只替换部分短音时，其余动作仍用内置音效。临时忽略本地短音，设 `RM_BUILTIN_UI_SFX=1`。

## 连续配乐与分阶段配乐

把文件放进 `resources/local-audio/`，重启客户端。以下名称以 MP3 为例，也可用 WAV、FLAC、OGG、M4A。每个名字只保留一个文件。不能直接播放加密的 NCM 文件，改扩展名也无效。

| 想要的效果 | 文件 |
|---|---|
| 从片头到指挥屏连续循环，按键跳过视频时音乐继续 | `bgm.mp3`、`Grinder.mp3` 或 `menu.mp3`，任选一个 |
| 只在片头播放，视频结束或跳过时停 | 只放 `intro.mp3`，不要同时设置连续配乐 |
| 准备 | `prepare.mp3` |
| 自检、倒计时 | `selfcheck.mp3`、`countdown.mp3`，缺少时沿用准备阶段的配乐 |
| 战斗 | `battle.mp3` |
| 战斗最后一分钟 | `final-minute.mp3`，没有就继续原曲。按裁判倒计时切换，暂停时不抢播 |
| 胜利、失败、平局 | `win.mp3`、`loss.mp3`、`draw.mp3`，缺少时先查 `settlement.mp3` |

同一阶段可按阵营配乐。比如 `blue/battle.flac` 只在蓝方战斗时播放，红方沿用根目录的 `battle.flac`。同队换车不重播。

可用 `RM_BGM_FILE` 指定一首通用配乐的完整路径。阶段专用曲优先，缺少时沿用通用曲，再查本机的 `fallback-menu`、`fallback-prepare` 或 `fallback-battle`。切换 P、Tab、M 和图传不会重播同一首曲目。暂停比赛时音乐暂停，播报时音乐自动降低。

## 2027 红蓝阵营语音

选车时按点选的阵营试听，开赛后按登录阵营播报。红方读 `resources/local-audio/red/`，蓝方读 `resources/local-audio/blue/`。例如蓝方听到己方基地受击时播放 `blue/base-attack.wav`。需要两边通用时，可以放一份同名录音在 `resources/local-audio/` 根目录。

如果本机音频包带有 `战场语音.html`，双击打开就能搜索事件、单独试听或红蓝连播。试听页和个人录音随本机音频包保留，未放进公开源码。部分战术提示用近义对白，具体靶型、数量、原因以客户端文字为准。

| 触发场景，按列出顺序对应 | 文件名，省略扩展名 |
|---|---|
| 选择重装工程、重装英雄、步兵上排、步兵下排、空中系统、哨兵 | `seat-1`、`hero`、`seat-3`、`seat-4`、`seat-6`、`seat-7` |
| 准备、自检、倒计时、开赛、暂停、恢复 | `standby`、`signal`、`goodluck`、`online`、`timer-stop`、`timer-go` |
| 倒计时经过两分钟、一分钟 | `two-minutes`、`minute` |
| 胜利、战败、平局 | `victory`、`defeat`、`end`。胜利后接通用 `cheer` |
| 本方基地受击、本方护甲展开、敌方护甲展开 | `base-attack`、`defenses-offline`、`power-down` |
| 本方前哨受击、被摧毁、可修复、重建 | `outpost-attack`、`outpost-lost`、`repair-needed`、`rebuild` |
| 敌方前哨停转、敌方前哨被摧毁 | `building-off`、`main-target` |
| 阵地取得、失守、堡垒占领提醒、地图标记 | `station-taken`、`station-lost`、`fortress`、`beacon` |
| 飞镖可开闸、敌方开闸、本方命中、遭到命中 | `dart-ready`、`incoming-dart`、`strike`、`alert` |
| 能量机关机会、激活 | `rune-ready`、`rune-active`。有 `rune-large-次数` 或 `rune-small-次数` 时优先播对应机会提醒 |
| 本方空中支援、敌方空中支援、被锁定 | `air-own`、`air-enemy`、`alert` |
| 对方步兵买活、其他地面车买活 | `enemy-infantry`、`enemy-heavy` |
| 本方阵亡、本车复活、友车复活、哨兵复活、本车升级 | `lost`、`ready`、`reinforce`、`seat-7`、`promoted` |
| 本车击破、首杀、双杀、三连击及以上 | `knockout`、`first-kill`、`streak`、`main-target` |
| 重装获安装权限、裁判确认安装成功 | `available`、`upgrade-complete` 后接 `hero`。同一时刻收到两者时优先播成功 |
| 装配成功、装配件拔出、装配或协作超时、离开装配区、装配时阵亡、退出、未检测到能量单元 | `assembly`、`abandoned`、`mission-fail`、`danger`、`lost-vital`、`cancel`、`power-low` |
| 攻击、防御、冷却、功率、回复、其他增益、负面效果 | `buff-attack`、`buff-armor`、`cooling`、`power-up`、`repairing`、`upgraded`、`danger` |
| 本方经济降至零、科技升级、裁判警告 | `cash-low`、`tech`、`warning` |

警报优先于选车试听。连续扣血、重复消息会合并，过期提示会丢弃。中途接入或大幅调时会跳过已经过去的报时。按 P 可以调整音量或关闭选车试听。2027 模式下缺少阵营和通用语音时，保留文字提示，不会混入旧版录音。

## 2026 兼容模式的旧提示音

| 场景 | 文件 |
|---|---|
| 准备/自检背景音乐 | `min3bgm.mp3` |
| 比赛背景音乐 | `gameBg.mp3` |
| 比赛开始倒计时 | `3-1比赛开始.mp3` |
| 剩余时间提示 | `2自检.mp3` |
| 正常或异常结算 | `20game_finish.mp3`、`game_finish.mp3` |
| 普通击杀、第一滴血 | `dead.wav`、`firstblood.wav` |
| 二至五连杀 | `2kill.wav`、`3kill.wav`、`4kill.wav`、`5kill.wav` |

### 旧提示音的安装位置

使用团队自制或已获授权的音频，并保持上述文件名。运行源码构建时，把文件放到
`resources/sounds/`；也可以放到可执行文件旁的 `resources/sounds/`。击杀语音还会检查当前工作
目录和 macOS Bundle 的 `Contents/Resources/sounds/`。

不要提交来源不明的旧音频。准备把语音随公开源码或安装包发行时，需要同时完成：

1. 在 `ASSET_LICENSES.md` 和素材策略中登记来源、作者、许可证与证据；
2. 运行 `python3 tools/release/check_runtime_resources.py`，补齐检查要求的 QRC alias；
3. 在支持的平台上验证格式、音量、重复播放、阶段切换和静音开关；
4. 重新生成源码 SBOM 和发行校验和。

这套可选资源契约的原因和边界见 [ADR 0004](../decisions/0004-optional-audio-pack.md)。
