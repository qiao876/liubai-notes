# 发布准备

当前项目已从待办清单和组件演示项目中独立。本地运行目录、构建依赖、工具和个人笔记不属于待提交源码。

1. 项目自身已采用根目录 [LICENSE](../LICENSE) 中的 MIT 协议，署名为 Liubai Notes contributors；发布时保留此文件。第三方代码保留原协议。
2. 在干净的 Windows 环境按 README 获取依赖、构建并运行测试；确认没有依赖开发机 Qt 环境变量。
3. 第三方原始许可、Qt SDK 清单与依赖补丁已保存在 licenses/、scripts/patches/。构建会将这些声明复制到运行目录。二进制发布还需提供匹配的依赖源码材料，见 DEPENDENCY_SOURCES.md；早期安装包不作为这一轮的发布附件。
4. 检查待提交文件列表，确认没有 data/、个人笔记、密钥、旧程序、DLL 或安装包。
5. 创建 GitHub 仓库（建议名 liubai-notes），提交源码和文档。初始化 Git 后检查 git status --short --untracked-files=all，再提交。
6. 构建安装包并运行 packaging/test-installer.ps1，确认升级和卸载保留数据。
7. 创建与软件版本一致的标签，例如 v1.1.1，在 Releases 附加安装程序、SHA256 和更新说明。

不要直接把整个本地工作区压缩上传：它仍保留被 .gitignore 排除的可运行程序、本机工具和构建缓存。
