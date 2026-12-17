# Android APK 路线调研（2026-12-17）

> 更新：本调研结束后，原生 Android APK 路线已经实现并交付（v0.4），源码在
> `android/`，构建/输入实现/已知问题见 [ANDROID.md](ANDROID.md)。本文保留为早期调研记录。

## 结论摘要

目前没有找到能把这个 **Win32 → AArch64 Linux 重编译 host** 直接打成单个游戏 APK 的现成工具。现有选择分两类：

1. **使用现成的 Android Linux 容器 App**（不需要改 host，最符合“少手搓”）：在 App 的 Linux 容器里运行现有 host17，用 Android 原生 X11/音频窗口。需要额外安装/使用一个通用 App，不是独立的游戏 APK。
2. **原生 Android 移植**：用 pcrecomp 的 Android 构建配方 + ARM64 SDK/NDK + SDL2，做出单个原生游戏 APK。但 pcrecomp 的 `win32hle` 目前没有 Android 适配代码；需要把 host 和 HLE 移植到 Android。这是后续的定制工作；不宜在工具链验证前贸然开始。

## 一类：现成 Android 容器 App

### Proot Distro X11（Nwokike/proot-distro）

- 开源项目，GitHub Releases 直接提供 ARM64 APK：<https://github.com/Nwokike/proot-distro/releases>
- Google Play：<https://play.google.com/store/apps/details?id=ng.kiri.prootdistro>
- 用 proot 运行 Ubuntu/Debian/Arch 等容器；内置 Termux:X11 的 X server（Xlorie）作为原生 Android Activity，支持 X11 应用、PulseAudio 音频。
- 触摸/输入：一指拖动鼠标、两指滚动、捏合缩放；有触控板/pointer capture、键盘、剪贴板、PiP 等设置。
- 支持自定义容器、文件管理器、备份/恢复、Manual Display（运行自定义命令/工作目录/环境变量）。
- 思路：在其中装 Ubuntu，再把本仓库的 host17、原版游戏目录和 SDL2 运行库放进去，用 Manual Display 启动。可以把游戏打包成容器备份，用户只需这个 App + 备份。
- 不是专用游戏 APK；性能基于 proot，可能比当前 tawc 环境慢。

### TAWC（wmww/tawc）

- <https://github.com/wmww/tawc>
- 无需 root，运行命令行和图形 Linux 程序；自研 `tawcroot`（PRoot 替代）、Wayland 合成器、XWayland、基于 libhybris 的 Android 图形栈。官方只提供 arm64 构建，需要 Android 10+。
- 当前这个 DSH Ubuntu 运行环境的进程 exe 指向 `libtawcroot.so`，说明本机试玩环境就是 tawc 运行时在承载。
- README 明确说尚未为游戏测试/优化；不是现成的单游戏 APK 构建器。可以作为“另一个现成运行时”候选。

### Termux 路线

- <https://github.com/termux/termux-app>、<https://github.com/termux/termux-x11>
- 最通用，但需要用户安装 Termux、Termux:X11、`proot-distro`，手动装 Ubuntu 和依赖；对非程序员不够省事。
- 可以用 Termux 的 arm64 工具链（aapt/apksigner/d8 等）在本机做 Android 构建；这是另一条“在手机上构建 APK”的工具路线。

## 二类：pcrecomp 自带 Android 配方（原生 APK）

- 文档：<https://github.com/sp00nznet/pcrecomp/blob/main/docs/PORTS.md>
- 配方：`ports/recipes/build_android.sh`
- Docker 工具链：`ports/recipes/android.Dockerfile`
  - Android SDK 34、NDK 27.2.12479018、CMake 3.22.1、build-tools 34.0.0、platform android-34；
  - SDL2 2.32.10 源码。
- 配方会复制 SDL2 的 Android 工程，用 Gradle 生成 APK；需要 `ANDROID_HOME`、`SDL2_SRC` 以及一个 `android/` 工程。
- 参考工程：<https://github.com/sp00nznet/skifree> 的 `android/` 目录（本机工作区也保留了参考 clone），包含 `build.gradle`、`app/jni/CMakeLists.txt`、Gradle wrapper 等。
- 关键限制：这是给 **C 语言反编译/重编译游戏** 的 SDL2 Android 构建；`runtime/win32hle` 里没有 Android 适配（搜索 `ANDROID` 无结果）。本游戏是 Win32 PE → XWA 重编译 → win32hle host，因此若要做原生单 APK，必须自行把 host/win32hle 编到 Android 并接 SDL2 Android 生命周期，属于定制移植。

### ARM64 Android SDK/NDK 移植

- 项目：<https://github.com/zhuwanhong/android-sdk-linux-arm64>
- Google 官方只为 Linux x86_64 发布 Android 构建工具；该项目从 AOSP/LLVM 源码编译 ARM64 版本。
- Release v1.0.0 提供：
  - `android-sdk-linux-arm64-36.0.0-ours.tar.gz`（37MB 左右，aapt/aapt2/zipalign/adb 等 15 个工具）
  - NDK 27.1 或 28.2 的 ARM64 包（约 350MB）
  - 安装脚本会从 Google 获取 platform、build-tools、NDK sysroot 等，并验证 aapt2/clang/真机构建；本机尚未安装。
- 另有 Termux 的 Android 开发示例：<https://github.com/azmaveth/termux-android-hello>（aapt2/apksigner/dx，在 Termux 中构建）。

## 工具链安装状态（2026-12-17）

- **JDK**：OpenJDK 17.0.21.1（Ubuntu `openjdk-17-jdk-headless`）。
- **SDK/NDK**：使用 zhuwanhong/android-sdk-linux-arm64 v1.0.0 的 ARM64 包安装，路径 `/root/workspace/Android/Sdk`。
  - `build-tools/36.0.0`（ARM64 `aapt2` 等）；
  - `ndk/27.1.12297006`（ARM64 NDK，clang 18）；
  - `platforms/android-36` 已由安装器补入。
- 安装器已通过自检：`aapt2`、`adb`、NDK `clang`、带原生库的最小 APK 构建。
- 注意：pcrecomp 的 SkiFree Android 配方使用 SDK 34 / NDK 27.2.12479018；本项目以后创建 Android 工程时，需要给每个原生模块钉 `ndkVersion '27.1.12297006'`，否则 AGP 会尝试下载 x86_64 的默认 NDK。
- 尚未创建 White Album 的 Android 工程，也未构建游戏 APK。

## 暂未做的决定

- 没有在手机上安装上述任何 App，也没有从 GitHub 下载 APK。
- 工具链已安装；下一步需要先决定“现成容器 App”还是“原生移植”，再创建工程、移植 `win32hle` 和构建游戏 APK。

## 推荐顺序（遵循“优先现成”）

1. 先评估/试用 **Proot Distro X11** 或 **TAWC**，把现有 host17 放进 Ubuntu 容器，确认画面、音频、触控/虚拟鼠标在原生 X11 下是否比 noVNC 试玩更好。
2. 如果用户接受“现有 App + 自定义游戏容器”，优先走这条：只需准备 Ubuntu 容器/备份、运行库和启动命令，不用改 host。
3. 只有明确要独立游戏 APK 时，再用 **android-sdk-linux-arm64 + pcrecomp Android 工程 + SDL2** 做原生移植；届时需要处理 `win32hle` 的 Android 适配、SDL2 Android 生命周期、资产打包、音频/输入和 574MB CD WAV 的分发。
