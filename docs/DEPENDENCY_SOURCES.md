# 依赖源码与重建

本项目自身的源码按 MIT 协议提供；依赖各自保留原协议。此文档记录对应的确切版本，供修改、重建和替换动态库使用。

| 组件 | 对应源码 |
| --- | --- |
| FluentUI | https://github.com/zhuzichu520/FluentUI/tree/7e33a2f672d18239ef49ab960075b1137a1d18e7 |
| Qt5Compat 6.10.1 | https://github.com/qt/qt5compat/tree/dbc825317c030701bc454bcb5c332aa13dcdaf94 |
| Qt Base 6.10.1 SDK 源版本 | https://github.com/qt/qtbase/tree/90b845d15ffb97693dba527385db83510ebd121a |
| Qt Declarative 6.10.1 SDK 源版本 | https://github.com/qt/qtdeclarative/tree/22fb5e739a2ea700448b22d34ade0d5c1927cb48 |
| Qt Multimedia 6.10.1 | https://github.com/qt/qtmultimedia/tree/v6.10.1 |
| Qt SVG 6.10.1 SDK 源版本 | https://github.com/qt/qtsvg/tree/4b1a183d3592f497bc3fd3a2c7130f228175b899 |
| Qt Shader Tools 6.10.1 | https://github.com/qt/qtshadertools/tree/v6.10.1 |
| GCC 13.1.0 | https://ftp.gnu.org/gnu/gcc/gcc-13.1.0/ |
| MinGW-w64 / winpthreads | 11.0.1，https://github.com/mingw-w64/mingw-w64/tree/v11.0.1，版权与声明见 licenses/MinGW/ |

Qt 官方源码归档位于 https://download.qt.io/archive/qt/6.10/6.10.1/submodules/ 。SDK 中更精确的源提交、组件来源和版本记录在 licenses/Qt/sbom/ 的 downloadLocation、versionInfo 字段中；涉及第三方库时还应保留这些模块内的对应源码与声明。

运行 scripts/fetch-dependencies.ps1 获取固定的 FluentUI / Qt5Compat 源码，再运行 build-dependencies.ps1。构建会自动应用仓库内的分发补丁，移除未使用的 QCustomPlot 与捆绑字体；补丁可直接审阅并重复应用。之后按 README 构建应用。仓库没有修改 Qt SDK 自带运行库，Qt5Compat 是从指定版本源码单独构建。

替换运行库前完全退出托盘中的应用，备份自己的 data/。使用同架构与 ABI 兼容的动态库替换运行目录中相应 DLL / QML 模块，保留需要的配套插件。源码和构建脚本不限制用户重新编译或调试这些修改。

v1.6.0 随版本提供 FluentNotes-Dependencies-1.6.0-sources.zip，包含上述 Qt 模块源码、FluentUI 构建源码与分发补丁、GCC 13.1.0、MinGW-w64 11.0.1，以及 MinGW-Builds 发布时期的构建脚本与构建配置信息。源码包内列出来源、提交和 SHA256。FluentUI 源码归档不含微软字体或上游预编译 DLL，使用本仓库脚本应用补丁后按 Qt 6 构建。后续更换依赖时同步更新源码材料。
