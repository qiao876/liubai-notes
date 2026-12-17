# 留白笔记安装包

构建：在根目录运行 build-installer.ps1。它使用 tools/installer-builder/ISCC.exe，也可通过 -Compiler 指定另一份 Inno Setup 编译器。

输入是已部署并验证的 FluentNotes 文件夹。输出为 dist/FluentNotes-Setup-1.1.1-x64.exe 和 SHA-256 文件。先更新程序时运行 build-notes.ps1，再运行 build-installer.ps1；发布新版本时修改 FluentNotes.iss 的 AppVersion 及构建脚本中的输出文件名，保持正式 AppId 不变。

FluentNotes.iss 设置当前用户安装、中文向导、安装路径选择、开始菜单和可选桌面快捷方式。不会创建开机启动项或删除个人笔记。关闭运行中程序由用户完成，不使用强制结束。PrepareToInstall 和 InitializeUninstall 从 Qt 锁文件读取 PID 并检查进程是否存活，避免仅凭陈旧锁文件阻止更新。

正式安装标识与测试标识独立。test-installer.ps1 编译 /DInstallerTest 变体到临时目录，跳过正式实例运行检查，使测试不打断现有程序；该变体不是分发包。测试验证文件过滤、程序哈希、独立运行、覆盖升级、卸载登记清理和已有个人数据不变，并移除测试目录。需要在正常用户环境运行安装测试；受限进程可能无法解析 Windows Shell 用户目录。

编译工具来自 Inno Setup 官方 GitHub 7.1.1 x64 发布资产。下载后已核对官方 SHA-256：8a5a6711c3766a6e5fb74f280ba0e3551e719ce94538d901fdbd1f8f9920b3f0，且 Authenticode 状态为 Valid，发布者为 Pyrsys B.V.。工具按当前用户安装到项目 tools/installer-builder，未请求管理员权限。正式安装包没有代码签名证书。

1.0.5 改为程序目录 data 存储。安装器排除 data 整个目录，检查安装目录 data/app.lock；新目录尚无数据时另检查旧版用户目录锁，避免迁移时旧版仍在写入。升级/卸载保留未被安装器跟踪的 data，测试使用合成笔记校验其哈希不变。

运行库精简由 build-notes.ps1 调用 scripts/optimize-notes-runtime.ps1 完成。正式安装脚本 InstallDelete 只列出已废弃的运行库，绝不匹配 data。安装测试会放入合成旧运行库和笔记，验证覆盖安装清理前者、保留后者。性能对照样本见 performance-results.json。

开源准备：当前源码构建会应用 FluentUI 分发补丁，排除 QCustomPlot 和捆绑字体，并把项目 LICENSE、第三方声明及 licenses/ 一起复制到运行目录。旧 dist 安装包没有自动更新；对外发布二进制之前，应重新构建、验证并配套提供依赖源码材料，见 docs/DEPENDENCY_SOURCES.md。
