# 第三方软件声明

留白笔记自身的代码采用根目录 LICENSE 中的 MIT 协议，Copyright (c) 2026 Liubai Notes contributors。此授权不覆盖下列第三方库。原始许可、版权声明及 Qt SDK 的机器可读清单位于 licenses/。

## FluentUI 与其依赖

FluentUI 来源：[zhuzichu520/FluentUI](https://github.com/zhuzichu520/FluentUI)，固定提交 7e33a2f672d18239ef49ab960075b1137a1d18e7；主体 MIT，Copyright (c) 2023 zhuzichu。完整原文见 licenses/FluentUI/MIT.txt，上游汇总声明见 licenses/FluentUI/UPSTREAM_NOTICES.txt。

上游同时包含 QHotkey（BSD-3-Clause，Felix Barz）、qrencode（LGPL-2.1-or-later，Kentaro Fukuchi）、Chart.js / ChartJs2QML（MIT）以及 pinyin-pro（MIT）。保留上游汇总声明及各源文件版权标注；qrencode 的 LGPL 2.1 原文单独保存在 licenses/FluentUI/LGPL-2.1.txt。

本项目的依赖构建会应用 scripts/patches/fluentui-notes-distribution.patch，排除未使用的 GPL QCustomPlot 绘图模块，不再嵌入或分发上游的 FluentIcons.ttf。FluIcon 改为使用系统已安装的 Segoe Fluent Icons，缺省使用 Segoe MDL2 Assets；字体文件仍由 Windows 提供。此补丁不修改笔记数据和业务功能。

## Qt 6.10.1

Qt 版权归 The Qt Company Ltd. 及其他贡献者所有。程序动态使用 Qt Core、Gui、Network、Widgets、PrintSupport、Qml、Quick、Quick Controls、Quick Dialogs、Multimedia、布局、图形效果、SVG、Shader Tools 等运行模块，以及 Qt5Compat.GraphicalEffects。Qt 运行库按其可用的 LGPL 授权及第三方组件各自许可分发，不属于本项目 MIT 授权范围。

原始 Qt LGPL / GPL 许可文本和构建工具例外见 licenses/Qt/。Qt SDK 6.10.1 的 qtbase、qtdeclarative、qtsvg、qtshadertools、qtmultimedia SPDX 清单保存在 licenses/Qt/sbom/；这些是整个对应 SDK 模块的清单，可能列出本安装包未包含的工具或测试组件，不表示这些内容全部随应用分发。

第三方组件的版权、许可表达式、自定义许可文本及来源整理在 licenses/Qt/THIRD_PARTY_ATTRIBUTIONS.txt，标准许可原文位于 licenses/Qt/standard/。其中包含 FreeType、HarfBuzz、libpng、libjpeg、PCRE2、Unicode、zlib、glslang 和 SPIRV-Cross 等。保留 SBOM 中的原始许可表达式；例如带例外的许可不能简化成不带例外的 GPL。FreeType 按其可选的 FTL 路径使用，其他依赖按各自适用条款使用。

Qt5Compat.GraphicalEffects 使用 6.10.1 源码，固定提交 dbc825317c030701bc454bcb5c332aa13dcdaf94；不构建 Core5Compat 编解码模块。Qt Shader Tools 的运行库与 qsb 构建工具许可不同；安装目录不包含 qsb。

用户可以替换兼容的动态库，并为调试修改后的库而对与库组合的部分进行必要的逆向工程；本项目不施加禁止这些操作的额外限制。需要匹配相同架构、编译器及 Qt ABI。源码来源与重建方式见 DEPENDENCY_SOURCES.md。

## MinGW 运行库

程序附带 libgcc_s_seh-1.dll、libstdc++-6.dll 和 libwinpthread-1.dll，来自 Qt SDK 匹配的 MinGW 13.1.0。GCC 运行库适用 GPL 及 GCC Runtime Library Exception；MinGW-w64、winpthreads 各自的版权与许可见 licenses/MinGW/。这些运行库不采用留白笔记的 MIT 协议。

视频播放使用 Qt Multimedia 的 Windows 插件及 Windows Media Foundation。分发包排除 FFmpeg 插件和运行库。Qt Multimedia 的源码和许可文件随依赖源码包提供。

## 发布范围

程序要求 Windows 10 / 11。Direct3D 编译器和图标字体使用操作系统已安装的组件，不在安装包中另行复制这些微软文件。

GitHub 源码仓库不包含 Qt / MinGW 二进制、上游微软字体、依赖源码副本或个人笔记。许可证和可复现的依赖补丁随源码保留。对外发布二进制时，应将许可证与对应的依赖源码获取材料一起提供；不要直接重新发布早期未包含本声明的安装包。

参考：[Qt 许可](https://doc.qt.io/qt-6.10/licensing.html)、[Qt 第三方代码](https://doc.qt.io/qt-6.10/licenses-used-in-qt.html)、[Qt Shader Tools](https://doc.qt.io/qt-6.10/qtshadertools-index.html)、[Qt LGPL 说明](https://www.qt.io/development/open-source-lgpl-obligations)。
