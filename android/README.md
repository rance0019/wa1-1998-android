# Android 工程

完整说明见 [../docs/ANDROID.md](../docs/ANDROID.md)。

从仓库根目录执行：

```sh
scripts/android_prepare.sh
scripts/android_build.sh
```

脚本需要的 `ANDROID_HOME`、`PC_ROOT`、`WA1_ROOT`、`WA1_GAME_DIR`、
`GRADLE_WRAPPER_DIR` 设置见文档。SDL2/SDL2_ttf 源码、SDL Android Java/资源、
Gradle wrapper、游戏 assets 和 `third_party/` 均由准备脚本生成，不进入仓库；
第三方和游戏内容均被 `.gitignore` 排除。
