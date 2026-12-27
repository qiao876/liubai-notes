# 留白笔记 · Liubai Notes

Windows 桌面笔记软件，使用 C++17、Qt Quick 和 FluentUI。当前版本 **1.6.0**。

![留白笔记荧光流体材质](previews/notes-material-fluorescent.png)

[查看白瓷材质](previews/notes-material-porcelain.png)

支持笔记搜索和自动保存、Markdown 编辑与预览、代码块、回收站、Ctrl / Shift 多选，以及每条笔记的倒计时和重复计时。

1.6.0 新增荧光流体材质和蓝色折角纸页图标。在“材质”菜单中选择荧光流体，再选择浅色、深色或跟随系统。材质和模式各自显示勾选状态。

## 使用

运行本地构建的 **FluentNotes/FluentNotes.exe** 即可打开笔记。安装包位于 dist/FluentNotes-Setup-1.6.0-x64.exe，校验文件为同名 .sha256。

直接[下载 1.6.0 Windows 安装包](https://github.com/qiao876/liubai-notes/releases/download/v1.6.0/FluentNotes-Setup-1.6.0-x64.exe) 或查看 [GitHub Releases](https://github.com/qiao876/liubai-notes/releases)。普通用户只需下载 .exe。升级前请从系统托盘完全退出旧版，安装到原目录。新版支持读取旧笔记，包含暂停计时时使用第 5 版格式。若要降级，请先保留升级前的 data 备份。

笔记和设置保存在 **安装目录下的 data/**，请安装到当前用户可写的位置。升级与卸载保留数据。主文件缺失时优先校验并恢复本地备份。仅在两者均不存在时尝试迁移旧版用户目录中的笔记。快捷键、保存失败处理与恢复步骤见[使用说明](docs/USAGE.md)。Preview-Notes.cmd 使用内存示例，不读取或修改个人笔记。

系统要求：Windows 10 / 11 x64。液态玻璃和荧光流体需要 Windows 10 2004 或更高版本及可用 GPU；也可以选择白瓷材质，或使用 --software-rendering 启动。

## 从源码构建

准备 Git、PowerShell、CMake 3.21+、Ninja、Qt **6.10.1 MinGW 64-bit** 及匹配的 MinGW 编译器。Qt 需要包含 Declarative、Widgets、Network、Test、Shader Tools、SVG、Multimedia；FluentUI 还需要 PrintSupport。不要混用 MSVC 与 MinGW 的二进制。

```powershell
# 首次获取固定版本的依赖；已有的匹配版本会保留。
.\scripts\fetch-dependencies.ps1

# 根据自己的 Qt 安装位置修改这三个路径。
$qt = 'C:\qiao\Qt\6.10.1\mingw_64'
$compiler = 'C:\qiao\Qt\Tools\mingw1310_64\bin'
$ninja = 'C:\qiao\Qt\Tools\Ninja\ninja.exe'
.\build-dependencies.ps1 -QtRoot $qt -CompilerBin $compiler -Ninja $ninja
.\build-notes.ps1 -QtRoot $qt -CompilerBin $compiler -Ninja $ninja
```

依赖从源码独立构建到 notes-deps/runtime/，不需要旧待办清单或 FluentUI 演示程序。应用构建会运行核心与界面测试，再部署运行库并检查独立启动。输出默认位于 FluentNotes/，可用 -OutputDirectory 指定工作区内其他目录。

构建会自动应用仓库内的 FluentUI 分发补丁：排除未使用的 QCustomPlot，不捆绑微软图标字体，图标使用 Windows 已安装字体。补丁和原始第三方许可证随仓库提供。

真实桌面折射测试需要交互式 Windows 桌面，可另外运行 test-notes-lens.ps1，并传入自己的 -QtRoot、-CompilerBin。测试使用受控文字和网格背景。

## 安装包

版本号统一读取根目录 VERSION，更新记录维护在 [CHANGELOG.md](CHANGELOG.md)。从修复或新增功能到发布的完整流程见 [发布流程](docs/RELEASING.md)。

安装 Inno Setup，完成应用构建后执行：

```powershell
.\build-installer.ps1 -Compiler 'C:\Program Files (x86)\Inno Setup 6\ISCC.exe'
```

本机保留的编译器位于 tools/installer-builder/ISCC.exe，因此本机也可以直接执行 build-installer.ps1。安装测试见 packaging/test-installer.ps1。

## 目录与开发约定

| 目录 / 文件 | 职责 |
| --- | --- |
| notes-src/src/models/ | 笔记数据结构 |
| notes-src/src/services/ | 笔记操作、存储、格式转换和设置 |
| notes-src/src/app/ | 窗口、托盘、单实例及原生材质 |
| notes-src/qml/ | 界面、样式和复用组件 |
| notes-src/shaders/ | 液态玻璃与荧光流体着色器 |
| notes-src/tests/ | 核心、界面与桌面渲染测试 |
| scripts/、packaging/ | 依赖获取、运行库优化和安装打包 |
| docs/ | 发布准备和第三方依赖说明 |

具体模块边界、数据流及代码规范见 [ARCHITECTURE.md](notes-src/ARCHITECTURE.md)。界面不直接读写 JSON，业务逻辑放在服务层，原生窗口与材质逻辑放在应用层。

## GitHub 发布准备

源码与必要的预览图适合提交 Git；运行程序、依赖源码和构建目录、安装包、本机工具、日志及个人数据已加入 .gitignore。安装包和 SHA256 文件放在 GitHub Releases。

本项目自身的代码采用 [MIT License](LICENSE)，版权署名为 Liubai Notes contributors。第三方依赖继续适用各自的许可证，见 [第三方依赖说明](docs/THIRD_PARTY_NOTICES.md)。

第三方许可原文保存在 licenses/，确切版本与重建方式见 [依赖源码说明](docs/DEPENDENCY_SOURCES.md)。GitHub 源码仓库不含运行库、个人数据和安装包。二进制 Releases 需要另附匹配的许可与依赖源码材料，具体见 [发布清单](docs/RELEASING.md)。
