# 素材来源与授权清单

项目源代码采用 [MIT License](LICENSE)。图片、字体、音频、视频、队徽、商标等非代码内容不因
代码采用 MIT 而自动获得同一许可，其公开范围以本清单和素材快照为准。

本项目由社区团队独立开发，与 DJI 或 RoboMaster 无隶属或官方合作关系。RoboMaster、DJI 及相关名称和标识属于其各自权利人。

## 公开素材范围

[`tools/release/public_assets.json`](tools/release/public_assets.json) 登记的各组固定 Git 索引快照可随
本仓库公开发布和再分发，包括发布稿中的赛场截图、演示视频、参赛队名称和赛事画面。授权范围只
覆盖台账中 `file_count` 与 `sha256` 对应的内容；新增、删除或替换素材后需重新复核并更新快照。

本确认不代表 DJI 或 RoboMaster 官方对项目背书，也不转移第三方名称、商标和标识的权利。使用者
在项目以外复用相关标识或赛事画面时，仍应自行确认具体使用场景下的权利边界。

## 状态定义

- **可发布**：作者、来源、许可证和再分发范围均有记录，并已满足声明义务。
- **待确认**：尚未完成来源或再分发范围复核，不进入公开发行快照。
- **排除公开发行**：当前没有再分发依据，或内容包含内部、个人、现场信息。

## 素材清单

| 范围 | 公开状态 | 说明与处理要求 |
|------|----------|----------------|
| `resources/app_icon.png` | 可发布 | 已按素材台账中的固定快照批准公开。 |
| `resources/crosshair/**` | 可发布 | 已按素材台账中的固定快照批准公开。 |
| `resources/icons/**` | 可发布 | 已按素材台账中的固定快照批准公开。 |
| `resources/images/**` | 可发布 | 来自上游公开快照。SPR 角色矢量图依据仓库内的上游头像绘制。2027 地图单独适用下方许可。 |
| `resources/sounds/**` | 可发布 | 保留原有 31 项，另含下方记录的 16 个指挥屏短音。 |
| `resources/sundry_icon.png` | 可发布 | 已按素材台账中的固定快照批准公开。 |
| `sim/server/static/minimap_bg.png` | 可发布 | 已按素材台账中的固定快照批准公开。 |
| `resources/images-2-*`、`tmp_*.png` | 排除公开发行 | 重复资源、抽取结果或临时对比图，不属于正式发行内容。 |
| `resources/local-audio/**` | 仅本地使用 | 用户自行提供的开场音轨和界面音效。由启动脚本读取，不纳入 Git、QRC 或公开运行包。 |
| `resources/videos/**` | 排除公开发行 | 该目录按仓库规则忽略；发布演示视频应另行脱敏，并取得画面、声音和参与者授权。 |
| `resources/videos/boot.mp4` | 仅本地使用 | 原版来自 [dsh-robomaster-boot](https://github.com/6ch3oh/dsh-robomaster-boot/tree/a9ebeaee433bddc9863095fa1fb643109b93dcaf)。保留原版画面与声音。片中音乐、赛场镜头和徽标的再分发许可未确认，源码和公开运行包均不附带此文件。 |
| 官方 PDF | 已从公开树排除 | 属于 DJI/RoboMaster 官方资料。公开可下载不等于允许随仓库再次分发；仓库只保留官方链接、版本和校验信息。 |
| 官方手册逐页 OCR、页面截图和衍生图片 | 已从公开树排除 | 这类文件实质重现官方内容，无明确许可时不得重新加入公开发行。 |
| 项目自行编写的协议兼容性说明 | 可发布 | 保留独立表达的实现说明和必要事实，不复制官方文档版式、长段文字或图片。 |
| 未登记的采访文字、照片和视频 | 待确认 | 优先链接官方已发布采访；摘录或转载前单独确认发布方和出镜者授权。 |

客户端从系统字体列表选择可用字体，仓库不捆绑来源不明的字体文件。公开发布预检会检查素材台账
覆盖、裸 LFS 指针、伪造图片或字体文件头以及临时下载后缀；PNG 还会校验块结构、CRC 和压缩数据。

文件完整性检查和再分发授权是两项独立要求。新增 MOV、M4A 或音频时，应人工复核 `title`、
`comment`、`location`、`device`、`creation_time` 等元数据，清理隐私后保留原始授权证据。

## 2027 指挥屏短音

`resources/sounds/console/` 下的 16 个 WAV 仅在显式设置 `RM_BUILTIN_UI_SFX=1` 时启用。文件使用 48 kHz、16 位立体声 PCM。SPR 对下列采样做了裁剪、变速、滤波和声像处理，叠加合成脉冲及气流声。未提取《红色警戒 2》的游戏文件、对白或音乐。

| 文件名（省略 .wav） | 触发点 |
| --- | --- |
| dock、shutter、rail | 红蓝底板合拢、地图开板、下方信息栏展开 |
| rack5、rack3、rack1 | 超抗、3V3、1V1 的车辆依次入列，每次选用一条 |
| base、outpost、online | 基地、前哨血条进场及界面就绪 |
| open、close、switch | 面板开关、视图切换 |
| select、confirm | 选项变更、选车确认 |
| warn、upgrade | 比赛暂停、本队重装安装成功 |

### 机械和开关采样

Kenney 制作，[CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/)。以下链接指向 AtomCut 素材库中的包清单，文件位于各包的 `audio/` 子目录。

- [kenney-impact-sounds](https://github.com/novincode/atomcut-library/blob/main/packs/kenney-impact-sounds/pack.json) · `impact-plate-heavy-000.m4a`、`impact-plate-light-000.m4a`、`impact-plate-medium-004.m4a`
- [kenney-ui-audio](https://github.com/novincode/atomcut-library/blob/main/packs/kenney-ui-audio/pack.json) · `click4.m4a`、`mouseclick1.m4a`、`mouserelease1.m4a`、`switch1.m4a`、`switch13.m4a`、`switch19.m4a`、`switch24.m4a`、`switch28.m4a`、`switch31.m4a`、`switch4.m4a`
- [kenney-sci-fi-sounds](https://github.com/novincode/atomcut-library/blob/main/packs/kenney-sci-fi-sounds/pack.json) · `engine-circular-002.m4a`、`impact-metal-001.m4a`、`space-engine-low-001.m4a`
- [kenney-interface-sounds](https://github.com/novincode/atomcut-library/blob/main/packs/kenney-interface-sounds/pack.json) · `scroll-003.m4a`

### 选择和取消的合成音

选中和返回的短脉冲参考了民间项目 [baiiab/red-alert-web](https://github.com/baiiab/red-alert-web) 的 [AudioManager.js](https://github.com/baiiab/red-alert-web/blob/main/src/AudioManager.js) 中的 `playSelect` 和 `playCancel`，离线合成后与机械声混音。保留原项目的 [MIT 许可](https://github.com/baiiab/red-alert-web/blob/main/LICENSE)。

```text
MIT License

Copyright (c) 2026 baiiab

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## 新增素材登记

新增或替换素材时，请在 PR 中提供：

- 文件路径和用途；
- 作者或权利人；
- 原始来源 URL 或内部创作记录；
- 明确的许可证或书面授权；
- 是否修改，以及修改内容；
- 是否包含人物、商标、比赛现场或个人信息；
- 需要保留的署名和许可证文本。

仅写“来自网络”“官方资源”“团队群文件”或“在线工具生成”不足以证明可以再分发。借助生成工具制作的素材还需记录所用服务、输入来源和服务条款允许的使用范围。

## 发行复核

每次发行应完成：

1. 从公开 Git 历史中清除排除项，确保旧提交也不再保留这些内容；
2. 为保留素材建立逐项清单和许可证副本；
3. 用团队原创、可复现的替代素材替换权属不明内容；
4. 对展示截图和视频进行隐私、现场信息和商标检查；
5. 确认发行包、源码包、文档站和项目主页使用的是同一套已批准素材。

## SPR 2027 地图

`resources/images/rmuc2027.*`、`rmul3v3.*` 和 `rmul1v1.*` 依据 RoboMaster 高校赛务发布的 [RMU 2027 场地图纸与可移动道具](https://bbs.robomaster.com/article/1970956) 制作。SPR 调整了俯视角度、材质、照明和显示配色，SVG 小地图按场地结构重绘。地图按 [CC BY-NC-SA 4.0](https://creativecommons.org/licenses/by-nc-sa/4.0/) 提供，复用时应标注原作者、出处与改动，并遵守非商业及相同方式共享条款。

## README 运行截图

`docs/images/readme/` 展示 SPR 客户端的指挥屏、操作手 HUD 和全屏战况。截图由 SPR 从 `test_mainwindow_tactical_hotkey_integration.cpp` 的本机测试画面截取。队伍状态、计时和血量由测试填充，主图传截图使用仓库已登记的 `resources/images/tactical_camera_preview_default.png` 作为演示帧。画面内的地图和其余资源继续适用各自许可。地图署名和授权见上一节。
