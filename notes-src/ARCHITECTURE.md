# 留白笔记：代码结构

沿用清单的职责划分和命名约定，使用 C++17、Qt 6.10.1、FluentUI 及 QML 自适应布局。

- src/models/Note.h：笔记数据，包括独立的倒计时结束时间和通知标记。
- src/services/NoteRepository.*：完整校验 JSON、原子保存和前一版备份。不负责界面或提醒。
- src/services/NoteService.*：笔记操作、回收站、500ms 防抖保存、每秒检查实际结束时间。check 接受检查时间，方便验证休眠和重启补查。
- src/app：FluentUI 单例生命周期适配、按数据目录隔离的单实例通道，来自清单的通用实现，保留本地副本使笔记项目独立构建。
- src/main.cpp：组合依赖、应用目录与锁、系统托盘和桌面通知。
- qml/Main.qml：搜索、列表、选中项和宽窄布局切换。
- qml/components/NoteEditor.qml：编辑草稿、纯文本输入及倒计时面板，通过 service 操作数据。
- tests/tst_notes.cpp：持久化、备份、到期去重、重启补查、回收站和损坏文件保护。

类名 PascalCase，函数与属性 camelCase，私有成员 m_ 前缀。声明与实现分离；C++ 使用项目 .clang-format，QML 使用 qmlformat。界面组件不访问文件，仓储不发系统通知。单一列表和编辑面板采用 QVariantList/Map 数据接口；后续数据量或排序复杂度增长时再引入增量列表模型。

从项目根目录运行 build-notes.ps1，编译并运行核心测试，然后部署 FluentNotes。脚本移除开发环境 PATH，验证普通窗口、720×520 窄窗口和界面操作：新建中文标题、多行正文并启动计时。示例/检查模式只使用内存，不访问个人数据。图像输出到 previews/notes-*.png，核心测试输出到构建目录 notes-results.txt。

数据 version 2，兼容 version 1。周期保存 durationSeconds / totalCycles / completedCycles，次数包含首次，范围 1–100。check 根据原 deadline 批量推进错过的周期，合并通知；只有最后一轮将 notified 置为 true。恢复时只接受完整有效的笔记数组；不可读时禁止编辑。倒计时认领后先持久化，再调用系统通知；系统没有可靠送达回执，保存失败后重启可能再次通知，避免无提示丢失。完全退出时不设置系统计划任务。

Main 的 filteredNotes / ensureSelection / transferNote 集中管理筛选和选中项。删除、还原时按原列表下标选择下一条或上一条，列表为空则清空编辑区。界面 smoke 检查覆盖新增、计时、移入回收站后切换、还原后切换和隐藏回收站计时器。构建脚本比较运行库哈希，仅部署有变化的文件；若程序仍在运行，将旧可执行文件保留为 previous 副本后部署新版，不强制结束进程。

回收站永久删除通过 NoteService::purge 执行，仅接受回收站记录。先保存已有修改，再移除并落盘；删除保存失败则恢复内存记录，不以界面消失冒充成功。Main 的确认弹窗捕获目标 ID，确认后调用 purge 并调整相邻选中项，取消不执行服务操作。测试覆盖非回收站保护、磁盘持久化、保存失败回滚，以及弹窗取消/确认和删除后的相邻项/空列表选择。

多选状态由 Main 中 selectedIds / selectedId / anchorId 管理：selectedId 是当前预览项，selectedIds 才是批量目标。clickNote 处理 Ctrl 切换、Shift 范围及 Ctrl+Shift 追加；actionIds 与当前筛选结果求交，切换筛选时重置选择。Ctrl+A 仅在列表获得焦点时启用，避免覆盖文字编辑快捷键。批量确认弹窗持有目标 ID 快照。

NoteService::applyBatch 先完整校验去重后的所有目标及分类，再保存已有草稿，进行一次变更和原子保存；失败时恢复完整快照。单条操作也复用这个入口。tst_selection.cpp 使用实际 Qt 鼠标修饰键和键盘事件验证选择、Ctrl+A 的焦点边界、筛选变化及窄窗口布局；核心测试覆盖批量无效目标保护、批量恢复/删除和失败回滚。

多选不改变原布局、边距或按钮：仅根据 selectedIds 绘制选中底色，NoteEditor 继续显示当前 selectedId。原有操作信号转交批量服务；标题正文和倒计时仍只编辑当前项。窄窗口多选后可通过列表 Enter 键进入编辑页，保留选择；不引入额外工具栏、说明行或批量面板。界面测试验证多选时原编辑器和按钮仍可见，以及原按钮的实际批量移入/还原操作。

存储目录固定为 applicationDirPath()/data。NoteStorage::prepare 检查写入权限，已有主文件则不覆盖；首次使用新目录时锁定旧数据目录，校验并原子复制旧 notes.json 及备份，保留原文件。无旧数据则写入空文档。示例模式不调用该逻辑。迁移失败提示错误，不悄悄切换保存位置。测试覆盖迁移、旧实例锁、保留旧文件、已有数据不覆盖、损坏文件保护和全新目录。安装器排除 data，升级和卸载不删除 data；安装测试额外放入合成笔记验证保留。

1.0.2–1.0.5 性能：主程序和界面测试默认使用 Qt Quick software backend，保留 --hardware-rendering 供 Direct3D11 对照验证。scripts/optimize-notes-runtime.ps1 在 windeployqt 后对白名单中的未使用样式、QML 调试工具及备用图形库做裁剪，仅 strip 项目生成的可执行文件和插件，保留 Qt SDK 运行库本体不做符号修改。运行检查覆盖默认、窄窗口、多选/计时 smoke 和硬件后端。不要仅根据文件大小删除 DLL，新增依赖后需重新验证。

MarkdownFormatter 使用 QTextDocument 的 GitHub Markdown 方言转换为预览 HTML，禁用原始 HTML 并将图片替换为文本占位。代码块设置等宽字体及背景。编辑区始终保存 Markdown 源文本，预览仅在显示时转换，不回写正文。NoteEditor 负责代码块插入与预览切换，插入选择比所选内容中的反引号更长的围栏，超过正文长度上限则不插入。测试覆盖 C++ / PowerShell 特殊字符保留、图片过滤、真实编辑区插入和预览切换不改写原文。

视觉材质拆为 AuroraBackground / GlassPanel / GlassAction：静态 Canvas 径向渐变模拟柔光，尺寸变化时才重绘；面板用带透明度的渐变与亮边模拟磨砂玻璃；按钮继承 FluFilledButton 保留交互语义。布局和业务逻辑不变，没有增加持续动画、实时模糊或新增运行库。

NativeGlass 仅负责窗口材质与外轮廓：Win11 请求 DWMWA_SYSTEMBACKDROP_TYPE Desktop Acrylic，旧系统动态查找 SetWindowCompositionAttribute，失败则设置可读的 QML 回退材质。Win10 圆角使用窗口区域，最大化清除；尺寸/状态变化后更新。GlassTitleBar 与 WindowResizeHandles 使用 QWindow 系统移动、缩放接口；NativeGlass 不接触业务数据。

1.0.5：NativeGlass 初始化原生材质一次，尺寸及设备像素比不变时不重复设置区域，合并更新队列。Win10 从 Acrylic 状态4 改为 Blur 状态3；通过原生 WM_ENTERSIZEMOVE / WM_EXITSIZEMOVE 在移动期间暂停模糊并恢复。Win11 移动时临时关闭系统 backdrop，再恢复。窗口及卡片轮廓改为有对比度的蓝色边框，并降低多层白色叠加。


1.0.6：DesktopLens 只处理真实桌面帧：Windows 10 build 19041+ 通过 WDA_EXCLUDEFROMCAPTURE 排除自身，再由独立 QThread 复用 GDI DIB/DC，按约 30fps 获取窗口覆盖区域及周边 40 个逻辑像素，隐藏/最小化时跳过。帧通知合并，互斥锁只保护共享 QImage；QQmlImageProvider 提供给一个共享 Image，所有 LensMaterial 使用该纹理，避免每张卡片各采集一份。数据服务不参与材质实现。

LensMaterial 使用预编译 qsb shader：圆角 SDF 确定边缘法线与厚度，靠边 UV 位移产生可见折射，中央位移归零；定向亮边、背光阴影和局部指针高光补充厚度。DesktopLens 的窗口事件过滤器只观察按压/移动，不截断原控件事件。Main 管理平滑响应和深浅背景文字切换，GlassPanel 复用材质；不增加功能按钮或修改布局。默认 GPU，--software-rendering / --flat-glass 显式回退；NativeGlass 在透镜模式仅保留窗口圆角。

真实桌面测试为 opt-in：notes-build/LensRenderingTests.exe，由正常交互桌面运行。测试启动独立背景进程，检查取得的底色、鼠标和按压、顶部边缘像素变化、位置更新、尺寸适配、深色文字切换及隐藏暂停；不写入个人笔记。普通 ctest 保持核心功能与软件后端界面回归。--demo --lens-test 仅允许验证标记足够的专用背景导出；用户桌面帧不写磁盘。

最终验证（2026-12-16）：核心与选择测试通过；test-notes-lens.ps1 -Measure 通过独立背景、按压边缘像素、深浅背景、移动与缩放、隐藏暂停，以及正常/窄窗口 smoke/深色三种部署预览。安装测试保持隔离 AppId，升级/卸载保留合成数据、个人数据哈希不变。性能结果保存在 previews/notes-lens-performance.json，仅代表本机短时示例。

1.0.7：新增 GlassControlSurface，统一普通/主按钮、下拉选择框和数字输入框的圆角、透明底色、边线与悬浮/按下/禁用状态。GlassAction 复用 GlassButton，仅保留浅蓝强调；GlassCombo 替换原生内容区、Popup 与 delegate，菜单采用同一 GlassPanel 材质；GlassNumber 的左右 indicator 仅绘制、不截断事件，继续由 FluentUI/Qt SpinBox 管理加减、长按、上下限与输入提交。选择回归测试增加键盘选择、数字输入、加减与下限保护，透镜测试导出菜单和自定义分钟控件的深浅背景预览。

1.0.8：Note 增加可选 preview 布尔字段（v2 向后兼容，旧文件缺省 false，错误类型拒绝读取）。NoteService::setPreview 复用防抖/退出保存，不修改 updated，回收站仍允许切换阅读模式。NoteEditor.load 在 loading 保护下恢复各笔记状态；插入代码块时快照选择范围，Menu 固定 Popup.Item，菜单可在预览态调用，应用插入后持久化编辑态。替换文字期间暂停正文保存，仅提交完整代码块。

窗口恢复集中到 Main.restoreWindow：记录最后一次普通/最大化模式，最小化或隐藏不覆盖；标题栏最小化先记录状态，C++ 托盘/单实例/通知入口统一调用 restoreWindow，使用 showMaximized 或 showNormal。选择测试覆盖真实菜单四种语言、选择保留、预览插入与切换保持；核心测试覆盖重启保存、旧字段缺省、无效字段保护及回收站保留；软件与原生材质测试覆盖最大化最小化、隐藏恢复和普通窗口恢复。

1.0.9：新增 WindowController 统一窗口模式与 normalGeometry。仅在稳定的普通可见状态采集矩形；最小化/隐藏/程序状态切换期间不覆盖。显式最大化先保留矩形，还原时清除原生最大化状态并恢复该矩形，切换队列使用 generation 取消过时回调。Windows 状态与 Qt flags 共同判定模式，最小化恢复保留先前模式；原生拖拽/非全屏尺寸调整继续更新普通矩形。Main/标题栏只委托控制器，按钮图标、圆角及缩放边缘共用 windowMaximized，不依赖瞬态 visibility。

WindowLifecycleChecks 在软件与真实桌面 GPU 下共用：两组不同尺寸/位置，每组3轮真实按钮最大化、最小化/重开、关闭到托盘/重开、按钮还原，逐次断言保存矩形、实际普通矩形及图标；模拟隐藏阶段的最大尺寸通知，验证不会污染保存值；核对 Win32 实际窗口框尺寸与 Qt frameGeometry 一致。还覆盖普通窗口最小化/隐藏恢复、重新调整尺寸以及原生状态变化。

1.1.0：WhitePalette.qml 集中中性白/银灰、文字、焦点、选择、控件状态与弹层颜色；各组件持有无状态的调色对象，避免跨引擎单例生命周期与组件资源注册变化。GlassPanel / GlassControlSurface / 列表 / 编辑器 / 下拉与代码菜单复用配色，深背景焦点与多选边线增强对比。透镜 shader 去掉蓝色染色，只保留中性白光与灰影；NativeGlass 旧系统回退 tint 同步中性化。MarkdownFormatter 仅调整预览 CSS/代码文字颜色，不改变原文或格式转换逻辑。LensVerification 改用中性文字网格并同步验证标记色，继续覆盖真实桌面折射与窗口还原全流程。


1.1.1：MaterialSettings 只负责 appearance.json 的校验及 QSaveFile 原子持久化，缺省 porcelain，支持 frost/liquid；空路径为内存示例，不访问个人设置。MaterialRuntime 负责有效材质、NativeGlass 及 DesktopLens 的生命周期；必须在 QQmlApplicationEngine 之后构造，使原生材质在窗口销毁前释放。NativeGlass 监听 PlatformSurface，平台表面销毁后不再取 winId，避免销毁时重新创建窗口。DesktopLens.detach 等待工作线程结束、清除捕获排除及共享帧，epoch 拒绝过时通知，允许重复 attach。

Main 的 materialMode 对应实际效果，菜单打开时同步勾选；切换只更新材质和采集，不重建笔记编辑器或窗口。GlassPanel.surface 按材质解析表面颜色，白瓷不透明，柔雾使用高白色透明度，液态保留 shader；仅液态开启背景深浅自适应。Core 测试覆盖设置重启恢复、损坏及写入失败；UI 测试覆盖按钮位置、三项菜单与勾选、切换不改正文/选中项；桌面测试覆盖重复切换、线程停止/恢复、旧回调、截图排除标记复位与退出。安装测试增加 appearance.json 的升级/卸载保留。

数字输入：GlassNumber 开启 Qt SpinBox live，commitInput 校验并提交当前文本；NoteEditor.startTimer 先提交输入法及两个数字框，再调用服务，避免按钮未转移焦点时读取旧值。UI 测试通过实际键盘输入37分钟/4次后直接点击开始，检查保存的持续时间和总次数，并覆盖 Enter 和非法0输入。

## 1.1.2 稳定性修复

NoteStorage 在主文件缺失时优先恢复本地备份。NoteRepository 对读取的同一份字节做完整校验和原子复制，避免保存时把损坏的主文件写进滚动备份。彻底删除使用删除后的快照更新备份。旧数据迁移时先写主文件，避免中断后误把旧备份当成当前版本。

NoteService 的 saveChange 在保存成功或回滚后才发出变更信号。计时设置失败会保留原先的草稿和待保存标记。flushForExit 允许没有待保存内容的只读会话退出，有未保存更改时仍要求写入成功。托盘记录最近一次 due 通知的 ID 列表，点击时在 Main 中按 ID 定位首条仍有效的笔记。

搜索结果会保留当前选中项，改变范围时重算。批量操作要求选中项全部可见。ListView 以结果数量驱动委托，按索引更新条目内容，避免编辑时重置滚动位置。超限输入使用服务中最后一次接受的正文恢复，代码块插入先检查整体长度。

Windows 版本资源、应用和安装程序从根目录 VERSION 读取同一版本。build-installer.ps1 会检查可执行文件与安装包的 ProductVersion。

## 1.2.0 紧凑布局

WhitePalette 统一白瓷配色和深色背景下的文字颜色。GlassPanel 按面板设置玻璃衬底透明度，编辑区、选中行和菜单分别控制背景透光程度。MarkdownFormatter 根据背景亮度调整链接颜色。

FocusTimer 负责计时控件、输入校验和状态展示，NoteEditor 切换笔记时调用 load 恢复计时设置。默认计时条高度为 56，运行或结束后展开进度行。自定义时长在空间不足时换行。界面测试覆盖 720 × 520、900 × 520 和 1180 × 820 下的计时操作与控件位置。

## 1.3.0 笔记管理

NoteRepository 读取第 1 至 3 版格式。第 3 版增加 pinned 和 tags。旧数据缺省为未置顶和空标签列表。NoteService 在显示时稳定排序，保留原始存储顺序，排序偏好单独写入 data/preferences.ini。

NoteEditor 编辑当前笔记的置顶和标签，Main 组合标签筛选、全文搜索和选中项。NoteManagement 处理排序、文件选择和恢复确认。服务层先验证并暂存备份，确认后再保存草稿和恢复前的快照，避免轮换备份时改变恢复目标。恢复成功后重新检查到期计时。

## 1.4.0 编辑器

MarkdownFormatter 按围栏和媒体引用划分预览段落。NotePreview 渲染正文、代码和媒体，复制使用原始代码文本。NoteFind 搜索正文或各预览段的可见文本，选区变更不会重新扫描。菜单与下拉项使用不透明状态色，停用颜色过渡。

NoteMedia 处理 UTF-8 文件和本地附件。媒体键由内容摘要和扩展名组成，导入只读取同级 media 文件夹内的受支持文件。包含附件时 NoteRepository 写入第 4 版 JSON，媒体随笔记和备份保存。没有附件时仍写第 3 版。预览将验证过的媒体写到会话临时目录，视频使用 Qt Multimedia 的 Windows 后端。

## 1.5.0 使用体验

MaterialSettings 分别保存材质和明暗主题。DesktopActions 管理 Windows 全局快捷键和手动更新检查。更新请求只接受正式版本号，API 限流时从 GitHub 最新发布页的跳转地址获取版本号。

NoteService 以毫秒保存暂停时的剩余时间，暂停时清空截止时间，恢复时重算截止时间。存在暂停计时时使用第 5 版 JSON。剪贴板通过 NoteMedia 处理文件列表、图像和媒体数据，混合选区通过自定义格式保留 Markdown 原文。文件引用使用会话临时目录，粘贴时重新校验媒体内容。

## 1.6.0 荧光流体与图标

MaterialRuntime 让荧光流体和液态玻璃复用 DesktopLens。Main 提供共享动画时钟，窗口隐藏或最小化时暂停。GlassPanel 将主题和正文占用高度传入 LensMaterial，荧光着色器依据这些值调整液体在文字区和留白区的强度。菜单使用两个独立的 ButtonGroup，材质与明暗模式分别选中。

主图标通过 Windows 资源和 Qt 资源提供给程序、窗口及快捷方式，托盘使用简化图标。安装程序使用同一主图标。
