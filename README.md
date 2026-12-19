# White Album 1（1998 精汉版）— Linux/Android 移植参考

> 这是一个**个人参考仓库**，记录把 1998 年的 Win32 游戏《White Album 1》静态重编译为 AArch64 原生程序、在 Ubuntu proot 环境里做出可试玩版本，并做成独立 Android APK 的过程。非官方项目，与权利方无关联。
>
> **不包含原版游戏文件、CD 音频、由原版 exe 生成的重编译 C 代码、存档或游戏截图。** 原版游戏版权归其权利人所有；本仓库不是可直接运行的成品。要复现，请自备合法持有的原版游戏文件。

## 当前状态（2026-12-17）

- Linux ARM64（Ubuntu proot）上的重编译 host 已经能跑：SDL2 画面、`waveOut` 语音/音效、MCI CD 背景音乐、存档/读档。
- 背景音乐检测与循环已修复。关键问题是 `MCI_STATUS_MODE` 的停止值写错，游戏一直在轮询该状态；修正后游戏会在曲目结束后自动重播 BGM。
- 浏览器试玩页已可用：noVNC 画面 + 实时 MP3 音频流 + 虚拟触摸板/光标 + 右键菜单按钮。
- 试玩页快进开关的旧实现会长期改写游戏内部临时标志，导致崩溃；已改为只切换游戏自己的快进标志，并从 12:41 存档重玩到此前崩溃点未再复现。
- **Android 无资源 APK v0.6 已发布**：v0.6（versionCode 6，`com.dsh.wa1`，约 19 MB，arm64-v8a）。这一版只换启动图标：把默认 SDL 图标换成蓝底白色雪花（Material Design Icons），并加入 Android 8+ 自适应图标。没有改游戏代码、导入目录或存档格式。APK 不含游戏资源；首次启动是导入界面，用系统文件夹选择器选择用户自备的原版游戏目录（24 个文件，约 600 MB），复制到应用私有目录后开始游戏；已从 v0.4（带资源）升级的安装会直接识别已有目录。用户已确认清数据后重新导入正常。右键等游戏内输入已在 v0.4 验证。源码、构建和导入流程见 [docs/ANDROID.md](docs/ANDROID.md)。APK 不在仓库内，从 Releases 下载。
- 带资源的 v0.4（615 MB）仅保留本地备份，不公开；它的源码已由 v0.5 取代。
- **尚未完全定位的问题**：Linux 端 14:29 在快进关闭时仍出现过一次 `WM_PAINT` 文本/文件加载路径的 SIGSEGV，同局此前出现过 6 个 ASCII `C` 的提示文本；重读存档3正常，14:31 重启后的 host 到本次更新时未再复现。它不能完全归因于快进残留状态。Android 使用同一 host，也可能遇到。

## 下载

- [v0.6 无资源 APK](https://github.com/rance0019/wa1-1998-android/releases/tag/v0.6)：约 19 MB，arm64-v8a，不含游戏资源。
- [v0.5 无资源 APK](https://github.com/rance0019/wa1-1998-android/releases/tag/v0.5)：旧版，仅保留历史下载。
- 需要自备合法持有的原版游戏文件；安装和导入步骤见 [docs/ANDROID.md](docs/ANDROID.md)。

## 仓库内容

| 路径 | 内容 |
|---|---|
| `host/` | 自写的 Win32 HLE 垫片、音频混音引擎和 host 入口；`main_trace.c` 是带崩溃调用栈记录的调试入口 |
| `android/` | Android APK 工程的自写源码（Activity/导入界面、CMake、Android 入口、manifest/字符串）；第三方 SDL Java/资源由脚本准备，APK 不含游戏 assets |
| `web/` | 试玩 HTTP 服务、移动端试玩页、同源 noVNC 查看器 |
| `scripts/` | 试玩启动/标题检测脚本，以及 Android 的 `android_prepare.sh` / `android_build.sh` |
| `patches/` | 对 pcrecomp `win32hle` 的改动补丁（5 个文件，含 Android 字体/虚拟鼠标/输入修复） |
| `docs/BUILD.md` | 重建和运行说明 |
| `docs/DEV_LOG.md` | 调试记录、根因、验证结果 |
| `docs/ANDROID.md` | Android APK 的架构、输入实现、构建步骤、版本迭代和已知问题 |
| `docs/APK_RESEARCH.md` | 早期 Android 打包/运行方案调研（现已走原生 APK 路线） |
| `docs/releases/0.5.md` | v0.5 公开发行说明（无资源 APK、导入流程、要求与已知问题） |
| `THIRD_PARTY.md` | 第三方归属、pcrecomp MIT 许可、游戏权利与非官方声明 |
| `LICENSE` | 本项目自写代码与文档的 MIT 许可（不覆盖游戏内容/第三方） |

## 关键修复摘要

- **调色板颜色**：8 位 DIB 的 Windows `COLORREF` 低字节是红色，之前被当成 RGB，红蓝互换；已在 `win32hle/gdidc.c` 修正。
- **中文文本**：1998 精汉版通过 `GetGlyphOutlineW` 取字形，由 GDI 输出 CJK 字形；HLE 补上了字体映射和 FreeType 轮廓/位图支持。
- **背景音乐只响一遍**：`MCI_STATUS_MODE`（item 4）在未播放时返回了 `0x20F`（MCI_MODE_RECORD），游戏检查的是 `0x20D`（MCI_MODE_STOP）；修正后游戏会自动重播，已验证 180.6 秒的 BGM 结束后开始下一轮。
- **存档/读档**：序章结束后右键菜单可用；冷启动从标题“继续游戏”读档成功。
- **虚拟鼠标**：试玩页用同源 noVNC 画面 + 绝对指针位置叠加光标，触摸板拖动 = 移动，轻点触摸板 = 左键，顶部按钮 = 右键；不直接用手指点画面。
- **快进状态残留（独立问题）**：旧版试玩页把游戏的内部临时标志 `FLAG_ACTIVE` 置 1 且关闭时不复位；现在只切换真正的快进标志 `FLAG_FAST`，已验证关掉后不再残留。它不能完全解释 14:29 快进关闭时的另一次崩溃，见上方已知问题。
- **Android 输入**：控制面板用不可触摸的窗口只负责显示，触摸由 Activity 先拦截；HLE 虚拟点击按下保持 200 ms 再松开（游戏按帧轮询鼠标键，同帧 down/up 会被漏掉）；音量键在 `dispatchKeyEvent` 先于 SDLActivity 拦截；右键/音量下/返回键先归中再右键。见 [docs/ANDROID.md](docs/ANDROID.md)。

## 需要自备的原版内容

- 原版游戏目录（含 `WhiteAlbum-ZH.exe`、`WAMIX.dll` 等）。
- `WhiteAlbum-CD.wav`（44.1 kHz / 16-bit / 立体声，MCI CD 曲目表的来源）。
- Android v0.5 APK 不含上述文件；首次启动请用手机上的系统文件夹选择器选中
  这些原版文件所在的目录，应用会复制约 600MB 到私有目录后启动。
- 用 pcrecomp/XWA 重编译工具从原版 exe 生成的 `recomp/*.c` 以及中间对象文件（本仓库不包含）。
- SDL2 2.32.10、SDL2_ttf 2.24.0 源码（`scripts/android_prepare.sh` 会下载并校验）；Android SDK/NDK 已随环境准备。
- `wine_freetype.c`（来自 Wine 的 LGPL 代码，未包含；本机原工程使用过它）。

## 重建/运行

见 [docs/BUILD.md](docs/BUILD.md)。简要提醒：

- pcrecomp 基准提交：`f7aa4db1528c87ef63e4877f619307913e577944`；补丁通过 `git apply` 应用到该提交。
- host 的最终链接命令、对象文件和 pcrecomp 补丁都在文档里。
- 试玩依赖本机 Ubuntu 的 SDL2、SDL2_ttf、FreeType、Xvfb、x11vnc、websockify、noVNC、FFmpeg。
- Android APK 见 [docs/ANDROID.md](docs/ANDROID.md)：`scripts/android_prepare.sh` 只准备 SDL Java/资源、wrapper 和 `local.properties`，再运行 `scripts/android_build.sh` 得到无资源 APK；游戏文件在首次启动时由用户导入。

## 公开范围（对照白2项目）

同类公开项目 [dorakyuraduang/whitealbum2-Android](https://github.com/dorakyuraduang/whitealbum2-Android)
（MIT）的 README 明确说明：公开仓库不包含原游戏 EXE、PAK、生成的游戏函数或
初始化数据，完整 AOT 构建需要自备输入；公开的是自写引擎/启动器源码、文档，
以及**不包含游戏资源的 APK**，游戏资源由用户自行准备。

本仓库按同样的边界公开：

- 已公开：`host/`、`android/` 自写源码、`patches/`、`scripts/`、`web/`、文档、
  `THIRD_PARTY.md`、本许可证，以及 **v0.5 无资源 APK**（与白2的无资源 APK
  同类，游戏文件由用户自己导入）。
- 不公开：原游戏 EXE、PAK、CD 音频、存档、截图、recomp 生成 C、游戏初始化数据，
  以及**带 598MB 游戏资源的 v0.4 APK**（615MB，仅本地备份）。
- v0.5 已实现并公开“用户自选原版目录并导入”的流程，公开 APK 的边界与白2一致。

## 上游与许可

- [pcrecomp](https://github.com/sp00nznet/pcrecomp)：静态重编译工具链与 `win32hle`。
- [pcrecomp Android 移植配方](https://github.com/sp00nznet/pcrecomp/blob/main/ports/recipes/build_android.sh) 与 [docs/PORTS.md](https://github.com/sp00nznet/pcrecomp/blob/main/docs/PORTS.md)。
- [dorakyuraduang/whitealbum2-Android](https://github.com/dorakyuraduang/whitealbum2-Android)：同类的公开静态重编译项目，参考其公开边界与发布方式。
- SDL2 / SDL2_ttf、FreeType、noVNC、x11vnc、websockify、FFmpeg、Xvfb 等第三方组件。
- 试玩页通过 noVNC 使用系统安装的客户端资源。
- 第三方归属、pcrecomp 的 MIT 许可全文和游戏权利声明见 [THIRD_PARTY.md](THIRD_PARTY.md)。

本项目自写的 host、Android 工程、试玩工具和文档采用 MIT License，见
[LICENSE](LICENSE)。pcrecomp 的补丁遵循 pcrecomp 的 MIT 许可；SDL2、SDL2_ttf、
FreeType 等第三方组件遵循各自许可，见 [THIRD_PARTY.md](THIRD_PARTY.md)。
原版游戏及其素材的权利归原权利人所有，本仓库不提供、也不授权分发游戏内容。
