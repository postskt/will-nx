# Will NX

Nintendo Switch 上的 ADV Player HD 兼容引擎。当前以《遥仰凰华》繁体中文 PC 版为测试对象。可运行 WSC 剧情、选择分支、存读档、历史语音、鉴赏菜单及 MPEG 视频。脚本操作码、资源名、文字编码、界面坐标和分支标记含本作专用适配，其他作品尚未验证。非官方项目。

本仓库仅提供引擎源代码与测试工具。游戏、字体、存档、密钥、安装包及开发套件均不包含在内。请使用自己合法持有的文件。只加载可信的本地资源。

## 从源码构建 NRO

使用 MSYS2、devkitPro devkitA64、libnx、Switch SDL2 / SDL2_ttf / SDL2_mixer 和 UCRT64 GCC。准备 [FFmpeg 7.1.2 源码](https://ffmpeg.org/releases/ffmpeg-7.1.2.tar.xz)，本地测试归档 SHA-256 为 089bc60fb59d6aecc5d994ff530fd0dcb3ee39aa55867849a2bbc4e555f9c304。在项目根目录执行

```sh
tar xf ffmpeg-7.1.2.tar.xz
(cd ffmpeg-7.1.2 && bash ../native/ffbuild.sh)
(cd native && make -f Makefile.switch)
```

产物为 native/will-nx.nro。替换 FFmpeg 后可重新编译并链接应用。另有 WILL_ROMFS=1 构建选项用于在具有 RomFS 的应用中读取内置资源，普通 NRO 请使用默认配置。

## 运行目录

默认使用 sdmc:/switch/will-nx/。把 PC 版 ARC、外置 WSC、DFhei.ttf、OP.DAT、ED1.DAT、ED2.DAT 和 LOGO.MPG 放入该目录的 game 子目录。视频文件名在区分大小写的介质上需使用大写。用 Python 3 和主机版 FFmpeg 生成 original 目录中的四个视频索引，ROOT 参数为本地主机上的运行目录。

```sh
python native/original.py ROOT /path/to/ffmpeg
```

可选的 native/sound_cache.py 使用相同参数生成大型音效缓存。游戏进度写入 saves/。详见 [按键及旧版存档说明](CONTROLS.md)。RomFS 模式读取 romfs:/game、romfs:/original、romfs:/pcm，存档位于 sdmc:/switch/will-nx-haruuru/saves/。

## 测试与限制

用 C++17 分别编译 native 下的 audit.cc、end_routes.cc、slots.cc 和 checkui.cc，在运行目录执行。使用独立模拟器，在运行目录创建空文件 controls.once 后启动，程序会在 test-controls73/ 内执行自动按键测试。再次创建该文件并重启可检查跨进程读档。此模式会改写测试档。已在 Ryujinx 检查关键操作和加速脚本路径，未做全路线实时通关或 Switch 真机验证。混音偶有短暂停顿。

## 第三方组件

- PL_MPEG 使用 [MIT 许可](native/PL_MPEG-LICENSE.txt)。
- LZ4 使用 [BSD 许可](LZ4-LICENSE.txt)。
- FFmpeg 由用户另行构建，参见 [LGPL 2.1](FFmpeg-LGPL-2.1.txt) 和 native/ffbuild.sh。
- 本仓库未对项目自有代码另行授予开源许可。游戏权利归原权利人所有。

