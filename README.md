# White Album 1（1998 精汉版）— Linux/Android 移植参考

> 这是一个**私人参考仓库**，记录把 1998 年的 Win32 游戏《White Album 1》静态重编译为 AArch64 原生程序、并在 Ubuntu proot 环境里做出可试玩版本的过程，以及后续准备 Android APK 的调研。
>
> **不包含原版游戏文件、CD 音频、由原版 exe 生成的重编译 C 代码、存档或游戏截图。** 原版游戏版权归其权利人所有；本仓库不是可直接运行的成品。要复现，请自备合法持有的原版游戏文件。

## 当前状态（2026-12-17）

- Linux ARM64（Ubuntu proot）上的重编译 host 已经能跑：SDL2 画面、`waveOut` 语音/音效、MCI CD 背景音乐、存档/读档。
- 背景音乐检测与循环已修复。关键问题是 `MCI_STATUS_MODE` 的停止值写错，游戏一直在轮询该状态；修正后游戏会在曲目结束后自动重播 BGM。
- 浏览器试玩页已可用：noVNC 画面 + 实时 MP3 音频流 + 虚拟触摸板/光标 + 右键菜单按钮。
- 试玩页快进开关的旧实现会长期改写游戏内部临时标志，导致崩溃；已改为只切换游戏自己的快进标志，并从 12:41 存档重玩到此前崩溃点未再复现。
- **Android 工具链已就绪**：JDK 17、ARM64 Android SDK 36.0.0、NDK 27.1.12297006，安装器自检通过；游戏 APK 尚未构建，见 [docs/APK_RESEARCH.md](docs/APK_RESEARCH.md)。

## 仓库内容

| 路径 | 内容 |
|---|---|
| `host/` | 自写的 Win32 HLE 垫片、音频混音引擎和 host 入口；`main_trace.c` 是带崩溃调用栈记录的调试入口 |
| `web/` | 试玩 HTTP 服务、移动端试玩页、同源 noVNC 查看器 |
| `scripts/` | 试玩启动/标题检测脚本（路径按原工作目录写死，复用前需修改） |
| `patches/` | 对 pcrecomp `win32hle` 的改动补丁（3 个文件） |
| `docs/BUILD.md` | 重建和运行说明 |
| `docs/DEV_LOG.md` | 调试记录、根因、验证结果 |
| `docs/APK_RESEARCH.md` | 现成 Android 打包/运行方案调研 |

## 关键修复摘要

- **调色板颜色**：8 位 DIB 的 Windows `COLORREF` 低字节是红色，之前被当成 RGB，红蓝互换；已在 `win32hle/gdidc.c` 修正。
- **中文文本**：1998 精汉版通过 `GetGlyphOutlineW` 取字形，由 GDI 输出 CJK 字形；HLE 补上了字体映射和 FreeType 轮廓/位图支持。
- **背景音乐只响一遍**：`MCI_STATUS_MODE`（item 4）在未播放时返回了 `0x20F`（MCI_MODE_RECORD），游戏检查的是 `0x20D`（MCI_MODE_STOP）；修正后游戏会自动重播，已验证 180.6 秒的 BGM 结束后开始下一轮。
- **存档/读档**：序章结束后右键菜单可用；冷启动从标题“继续游戏”读档成功。
- **虚拟鼠标**：试玩页用同源 noVNC 画面 + 绝对指针位置叠加光标，触摸板拖动 = 移动，轻点触摸板 = 左键，顶部按钮 = 右键；不直接用手指点画面。
- **快进状态残留导致崩溃**：旧版试玩页把游戏的内部临时标志 `FLAG_ACTIVE` 置 1 且关闭时不复位；现在只切换真正的快进标志 `FLAG_FAST`，已验证关掉后不再残留，并重玩到原崩溃点通过。

## 需要自备的原版内容

- 原版游戏目录（含 `WhiteAlbum-ZH.exe`、`WAMIX.dll` 等）。
- `WhiteAlbum-CD.wav`（44.1 kHz / 16-bit / 立体声，MCI CD 曲目表的来源）。
- 用 pcrecomp/XWA 重编译工具从原版 exe 生成的 `recomp/*.c` 以及中间对象文件（本仓库不包含）。
- `wine_freetype.c`（来自 Wine 的 LGPL 代码，未包含；本机原工程使用过它）。

## 重建/运行

见 [docs/BUILD.md](docs/BUILD.md)。简要提醒：

- pcrecomp 基准提交：`f7aa4db1528c87ef63e4877f619307913e577944`；补丁通过 `git apply` 应用到该提交。
- host 的最终链接命令、对象文件和 pcrecomp 补丁都在文档里。
- 试玩依赖本机 Ubuntu 的 SDL2、SDL2_ttf、FreeType、Xvfb、x11vnc、websockify、noVNC、FFmpeg。

## 上游与许可

- [pcrecomp](https://github.com/sp00nznet/pcrecomp)：静态重编译工具链与 `win32hle`。
- [pcrecomp Android 移植配方](https://github.com/sp00nznet/pcrecomp/blob/main/ports/recipes/build_android.sh) 与 [docs/PORTS.md](https://github.com/sp00nznet/pcrecomp/blob/main/docs/PORTS.md)。
- SDL2 / SDL2_ttf、FreeType、noVNC、x11vnc、websockify、FFmpeg、Xvfb 等第三方组件。
- 试玩页通过 noVNC 使用系统安装的客户端资源。

本仓库的自写代码未另行声明许可证；使用上游代码及补丁时请遵循对应上游许可证。原版游戏及其素材的权利归原权利人所有，本仓库不提供、也不授权分发游戏内容。
