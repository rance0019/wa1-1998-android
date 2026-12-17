# Android APK（`com.dsh.wa1`）

2026-12-17 已完成独立 Android APK 并交付用户；v0.4（versionCode 4）用户确认右键菜单可用。
本仓库不含 APK、游戏资源、SDL2 源码 tarball、重编译生成代码。

## 产物

| 项 | 值 |
|---|---|
| 包名 | `com.dsh.wa1` |
| 版本 | 0.4（versionCode 4） |
| 启动 Activity | `com.dsh.wa1.SplashActivity` → `com.dsh.wa1.GameActivity`（`SDLActivity`） |
| ABI | `arm64-v8a` |
| minSdk / targetSdk / compileSdk | 24 / 36 / 36 |
| APK 大小 | 约 615 MB（24 个游戏文件，其中 `WhiteAlbum-CD.wav` 约 574 MB） |
| APK SHA-256（v0.4） | `9ef47b9f823871dcc77dfae92e324a173d951891a47469643c61a1152ef7eb94` |
| 签名 | Android debug key（CN=Android Debug）；仅供侧载，不适合上架 |

APK 不带旧存档。首次启动由 `SplashActivity` 把 `assets/game` 解包到应用私有
`files/game`（约 600 MB），完成后启动游戏；之后启动不再复制。
`WAsav*.sav`、`build-report.json`、`启动游戏.cmd` 不进入 APK。

## 构建工具链

- JDK 17
- Gradle 9.7.1（wrapper 来自已移植的 ARM64 Android SDK 仓库的 `tests/`）
- AGP 9.3.2
- NDK 27.1.12297006，clang 18.0.2
- 系统 CMake（本机为 `/usr/bin/cmake`，`cmake.dir=/usr`）
- SDL2 2.32.10、SDL2_ttf 2.24.0（其 `external/freetype` 为 vendored FreeType 2.13.3）

`android_prepare.sh` 会下载并校验：

```text
SDL2-2.32.10.tar.gz
  https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
  5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165
SDL2_ttf-2.24.0.tar.gz
  https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz
  0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd
```

## 工程结构

```text
android/
  settings.gradle, build.gradle, gradle.properties
  app/build.gradle
  app/src/main/AndroidManifest.xml
  app/src/main/java/com/dsh/wa1/{SplashActivity,GameActivity}.java
  app/src/main/cpp/CMakeLists.txt
  app/src/main/cpp/main_host_android.c
  app/src/main/cpp/include/SDL2/SDL_ttf.h   # 构建期头文件路径补丁
  app/src/main/res/values/strings.xml
```

以下内容由 `scripts/android_prepare.sh` 生成/拷贝，**不入库**：

- `app/src/main/java/org/libsdl/`（SDL2 Android Java）；
- 模板 `res` 里的图标、`colors.xml`、`styles.xml`；
- `app/src/main/assets/game/`（游戏文件）；
- `third_party/`（SDL2、SDL2_ttf 源码）；
- `gradlew` / `gradle/`（从 Android SDK 移植仓库的 `tests/` 拷贝）；
- `local.properties`。

## 架构

`libmain.so` = 自写 Android 入口 + `wa1_shims.c`/`wa1_audio.c` + 打补丁的
`win32hle`（28 个非自检 `.c`）+ 3 个 recomp 生成 `.c` + `recomp_dispatch.c`，
通过 AGP CMake 一起编译；依赖 SDL2、SDL2_ttf、vendored FreeType。

- `SplashActivity`：后台复制 `assets/game` 到 `files/game`，写
  `.wa1-assets-v1` 标记，然后启动 `GameActivity`；保持屏幕常亮。
- `GameActivity` 继承 `SDLActivity`；`libmain.so` 的 `SDL_main` 是
  `main_host_android.c`。
- 原生入口先 `SDL_AndroidGetInternalStoragePath()`，`chdir(files/game)`，
  再启动 recomp host；`GetModuleFileNameA` 看到 `./WhiteAlbum-ZH.exe`。
- Android 没有 fontconfig、也没有可见系统光标：
  - HLE `hle_font_file` 在 `__ANDROID__` 下用
    `/system/fonts/NotoSansCJK-Regular.ttc`（TTC face 2；无则回退
    `DroidSansFallbackFull.ttf` / `Roboto-Regular.ttf`）。
  - HLE 自行画一个游戏内指针（`SDL_RenderGeometry`，只在 Android 编译），
    并维护游戏坐标的虚拟鼠标位置。

## 输入实现（v0.4）

最终方案不是在被 SDL `SurfaceView` 覆盖的窗口里放原生按钮，而是：

1. 悬浮控件窗（`WindowManager`，`TYPE_APPLICATION_PANEL`）只负责**显示**，
   设置 `FLAG_NOT_TOUCHABLE`。它不会被 SDL 的 Surface 遮挡，也不接触摸。
2. 所有触摸都进入 Activity 的 `dispatchTouchEvent`，由 Java 按控件矩形拦截；
   游戏区域仍直接交给 SDL。这样不会再出现“面板键点不到/触摸穿透到游戏”。
3. 默认只显示左侧中间的小 **“鼠标”** 标签；点它展开面板，面板内有触控板、
   右键、左键、归中、收起。面板不影响游戏时可“收起”。
4. 触控板拖动走 `nativeVirtualMove(dx,dy)`；右键/音量下/返回键走
   `nativeVirtualClickCenter(3)`，先归中再右键。左键走当前指针位置。
5. 音量键在 `GameActivity.dispatchKeyEvent` 中先于 `SDLActivity` 拦截：
   - 音量下 = 右键（归中）
   - 音量上 = 左键
   - Android 返回键 = 右键（归中）
   SDLActivity 自己的实现会把音量键 `return false` 交给系统，之前 HLE 的
   `onKeyDown` 从未被调用——这是 v0.3 音量键无效的原因。
6. HLE 的虚拟点击必须先按下、**保持 200 ms** 再松开。游戏按帧轮询鼠标键；
   同一帧内 down+up 会被漏掉（标题只高亮不进入、右键完全没反应）。
   在 Linux 测试 host 上用真鼠标验证：快速点无反应，按住约 0.35 s 后读取
   存档界面立即右键退回标题。试玩页的 `mouse_click` 也一直有明显按下时间，
   所以试玩版正常。

## 版本迭代记录

- v0.1：首个完整 APK（游戏 host + 资源）。右上角一个“菜单”按钮，没有虚拟鼠标。
- v0.2：右上角按钮换成常驻左侧面板 + 触控板；但面板窗口是触摸目标，
  触摸被穿透到游戏，按钮无效、指针跟手乱跳并误触发左键。
- v0.3：面板改成纯显示 + Activity 拦截；默认收起成“鼠标”标签；灵敏度降到
  1.0；轻点需短且不动。但虚拟点击 down/up 同帧，游戏漏读；音量键被
  SDLActivity 拦截；右键仍无反应。
- v0.4：HLE 虚拟点击按下保持 200 ms；音量键从 `dispatchKeyEvent` 先拦截；
  右键统一归中。用户确认右键菜单可用。

## 从源码构建（本机路径示例）

前置：

1. pcrecomp 在基准提交 `f7aa4db1528c87ef63e4877f619307913e577944` 上应用
   `patches/pcrecomp-win32hle-wa1.patch`；
2. 已用 pcrecomp/XWA 从合法持有的原版 exe 生成 `recomp/recomp_*.c`；
3. `WA1_ROOT` 指向包含 `recomp/`、`wa1_shims.c`、`wa1_audio.c`、`game/`
   的工作目录（本机为 `/root/workspace/wa1-1998`）；
4. 安装 ARM64 Android SDK、NDK 27.1.12297006、JDK 17、系统 CMake；
5. 已准备好的 Gradle wrapper 目录（本机为
   `/root/workspace/android-sdk-linux-arm64/tests`，含 `gradlew` 和
   `gradle/wrapper`）。

```sh
export ANDROID_HOME=/root/workspace/Android/Sdk
export ANDROID_NDK_HOME=/root/workspace/Android/Sdk/ndk/27.1.12297006
export PC_ROOT=/root/workspace/pcrecomp
export WA1_ROOT=/root/workspace/wa1-1998
export WA1_GAME_DIR=/root/workspace/wa1-1998/game
export GRADLE_WRAPPER_DIR=/root/workspace/android-sdk-linux-arm64/tests

scripts/android_prepare.sh
scripts/android_build.sh
```

`android_prepare.sh` 负责校验/解包 SDL、拷贝 SDL Android Java/res（不覆盖
仓库里我们的文件）、准备 wrapper 和 `local.properties`、把 `WA1_GAME_DIR`
中除存档/说明之外的文件放进 assets。`android_build.sh` 设置好
`PC_ROOT`/`WA1_ROOT` 后执行 `./gradlew :app:assembleRelease`。

本仓库的这套脚本已实际从零准备并构建成功：v0.4 Release、约 615 MB。
在 ARM64 构建机上，如果 Maven 的 aapt2 不可用，需要在
`~/.gradle/gradle.properties` 设置
`android.aapt2FromMavenOverride=/path/to/Android/Sdk/build-tools/36.0.0/aapt2`
（这是本机使用的配置，不在仓库的 `gradle.properties` 中）。

产物：

```text
android/app/build/outputs/apk/release/app-release.apk
```

## 已知问题与限制

- **Linux 端 14:29 的日程界面偶发崩溃尚未完全定位**：快进关闭时
  `SIGSEGV addr≈0x76ec000000`，栈在 `WM_PAINT` 的
  `sub_00429A80 → sub_0042AEF0`（文本/文件加载路径）；同局此前出现过 6 个
  ASCII `C` 的提示文本，重读存档3恢复正常。14:31 重启后的 Linux host 到本次
  更新时仍在运行且未再复现，但根因未解，Android 使用同一 host，也可能遇到。
  早先把问题完全归因于快进残留状态的结论不成立；快进状态修复（只切换
  `FLAG_FAST`）是一个已确认的独立修复。
- APK 用 debug key 签名；首次启动要复制约 600 MB，耗时取决于存储速度。
- 资产和 native 库只做 `arm64-v8a`。
- HLE 补丁保留 `WA1_VIRT_TEST` 测试钩子（F8=虚拟移动、F9=虚拟右键、
  F10=虚拟左键，仅在该宏定义时参与 Linux 测试 host 编译；Android 不定义）。
- 本仓库不包含原版游戏、CD 音频、recomp 生成代码、SDL 源码/资源模板、
  构建产物或 APK；需自备合法游戏文件。
