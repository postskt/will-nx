# Will NX 参考项目与依赖

## 早期调研

以下链接供查阅上游资料。构建 Will NX 无需安装这四个项目。

- [GARbro](https://github.com/morkt/GARbro) 供核对 Will 系列资源容器和图像格式。
- [advhd_ws2_tools](https://github.com/DarthFly/advhd_ws2_tools) 供了解 WS2 版本差异。本作的 WSC 解释器不依赖这个工具。
- [AdvHD EasyModern](https://github.com/Visual-Novel-Modernization/AdvHD_mod_easymodern) 供了解 PC 端媒体播放，未引入其代码。
- [yuris-nx](https://github.com/postskt/yuris-nx) 作为 Switch 平台层和构建流程参考。

## 随源码提供的组件

| 项目 | 用途 | 许可 |
| --- | --- | --- |
| [PL_MPEG](https://github.com/phoboslab/pl_mpeg) · Dominic Szablewski | 从 MPEG 系统流分离音视频数据 | [MIT](native/PL_MPEG-LICENSE.txt) |
| [LZ4](https://github.com/lz4/lz4) · Yann Collet | 兼容旧版缓存 | [BSD 2-Clause](LZ4-LICENSE.txt) |

## 构建工具与外部依赖

- [devkitPro](https://devkitpro.org/) 提供交叉编译工具链。[libnx](https://github.com/switchbrew/libnx) 提供 Switch 输入、帧缓冲和文件系统接口。
- [SDL2](https://github.com/libsdl-org/SDL)、[SDL2_ttf](https://github.com/libsdl-org/SDL_ttf) 和 [SDL2_mixer](https://github.com/libsdl-org/SDL_mixer) 用于音频、文字渲染和混音。
- [FFmpeg](https://ffmpeg.org/) 7.1.2 提供 MPEG-1 视频与 MP2 音频解码、音频重采样。参见[构建脚本](native/ffbuild.sh)、[LGPL 2.1 文本](FFmpeg-LGPL-2.1.txt)与[上游许可说明](https://ffmpeg.org/legal.html)。

感谢以上项目的作者、维护者和贡献者。各上游项目保留自己的版权与许可条款。

[返回构建说明](README.md) · [Will NX 自有代码许可](LICENSE)
