# Android 工程

完整说明见 [../docs/ANDROID.md](../docs/ANDROID.md)。

从仓库根目录执行：

```sh
scripts/android_prepare.sh
scripts/android_build.sh
```

脚本需要的 `ANDROID_HOME`、`PC_ROOT`、`WA1_ROOT`、`GRADLE_WRAPPER_DIR`
设置见文档。SDL2/SDL2_ttf 源码、SDL Android Java/资源、Gradle wrapper 和
`third_party/` 均由准备脚本生成，不进入仓库；第三方和游戏内容均被
`.gitignore` 排除。

APK 默认不包含任何游戏资源。首次启动时用户通过系统文件选择器选中自己合法
持有的原版游戏文件夹，应用把 24 个必需文件复制到私有目录；已从带资源的
v0.4 升级的安装会直接识别旧目录。
