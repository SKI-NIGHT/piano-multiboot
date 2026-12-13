# 更新日志

本文件记录 **Piano MultiBoot**（Xiaomi Pad 8 Pro / `piano`）各版本的主要变更。

---

## v2.0.0 (2026-12-13)

### WebUI 双页重构与体验优化
- **双页导航结构**：拆分为 **「启动选择」**（默认首页，专注日常切换默认启动项）与 **「条目管理」**（独立管理页，集成 96 MB 容量总览、条目增删/隐藏/升级与还原原厂 BOOT）。
- **平板横竖屏自适应布局**：横屏平板采用顶栏三段合一与左右双栏分屏（单屏完整呈现无需滚动），竖屏平板采用双列对称启动卡片网格，兼顾窄分屏与磁吸键盘触控板悬停反馈。
- **交互细节打磨**：
  - 启动卡片去掉冗余「直进」前缀并按系统类型显示清晰副标题；仅在选择具体默认系统时展示统一的「开机logo出现后按任意音量键可进入多系统选单」提示；
  - 进度弹窗内已完成完整 96 MiB 写入与读回校验，关闭弹窗后不再重复二次全盘校验；
  - 弹窗关闭加入防点穿保护与显式隐藏/显示条目名 Toast，彻底避免连点「完成」误触下层按钮。

### 4 类统一精确导入（C 端与 Python 离线端逐字节一致）
1. **原生 `PIANO-UEFIv1`（`.uefi`）**：补齐内嵌 WN8030 键盘固件的 LZ4 解压与 `NANO IC` 头/校验和验证。
2. **官方 SunUEFI 完整镜像**：同时支持 96 MiB `SUNUEFI-SPLITv1` 合体 `boot.img` 与官方独立 `SunUEFI-UEFI-Fastboot.img`（自动剥离 GZIP 流外高通 DTB 并校验 `SUNUEFI-APPv1`）。
3. **AuxiliaryOS 镜像（`AUXOS`）**：统一支持 `ANDROID!` v0–v2（兼容紧凑版与 96 MiB + AVBf 分区镜像），支持直启 Windows 配置。
4. **自带 BootShim 的第三方 UEFI 镜像（`UEFI_RAW`）**：同时支持裸二进制与 `ANDROID!` v0–v4 封装（如 Project Mu / EDK2 / UniXNU），自动剥离 fastboot 外挂 DTB 并严格区分 `ZERO_X0` 标志。

### 无损迁移与容错保护
- **官方 SunUEFI 一键迁移自动保留 `LINUX`**：升级 `SUNUEFI-SPLITv1`（含 `SUNUEFI-RSTRv1`）时自动抽出并保留内置 `LINUX` 条目（支持空暂存列表直接升级、按 `payload_sha` 去重、重名避让并当场同步本地缓存）。
- **重装状态继承**：`PIANO-MULTIv2` 重装或条目改名时，按唯一 `payload_sha` 兜底保留启动目标与隐藏状态。
- **`/data` 满盘（`ENOSPC`）还原容错**：存储空间不足或状态目录不可写时仍可顺利完成原厂 BOOT 无损还原并清理安装状态。
- **模块在线更新检测**：`module.prop` 接入 GitHub Releases 官方 `updateJson`，支持 KernelSU / SukiSU / Magisk 原生检测更新。

### 纯 Lite 单轨制精简（不兼容变更）
- **刷模块不再写 BOOT**：`customize.sh` 仅安装模块文件并初始化目录，所有 BOOT 写入统一在进系统后通过 WebUI / CLI 执行。
- **移除内置预设与内置 BootShim**：不再发布 Dual / Quad 打包与内置预设，不再内置 `bootshim.bin`（拒绝无 BootShim 的裸 `.fd`），移除局部更新及旧过渡格式（`PIANO-MULTIv1` / `PIANO-DUALv1` 等旧格式请先刷回同版本原厂 BOOT）。
- Lite 模块 ZIP、PC 离线工具包与 ARM64 CLI 均统一配齐 `pogo_fw.lz4` 与 `policy.json`；卸载模块仅还原 `PIANO-MULTIv2` 引导，不误动外部引导。

## v1.2.0 (2026-12-12)

### Lite 与 PC 工具

- Lite 和 PC 离线包随附从固定版本 SunUEFI 源码构建的 BootShim，以及经过校验的 WN8030 磁吸键盘固件。第三方系统镜像由用户按需导入，Lite 界面隐藏内置镜像相关选项。
- C 和 Python 统一校验 BootShim、键盘固件和 UEFI 容器。全局键盘固件优先于旧条目内嵌固件，并参与引导组件的更新检测。

### AuxiliaryOS 的 Windows 直启

- WebUI 和 PC 离线工具支持启用或关闭 Windows 直启，并设置 0–60 秒的 AuxiliaryOS 选单等待时间。新导入的 AuxiliaryOS 镜像默认启用直启，等待 3 秒。兼容的镜像设为 0 秒时跳过 AuxiliaryOS 选单。
- WebUI 从当前 BOOT 中已安装的条目读取直启设置，保存设置时同步条目缓存，避免显示的等待时间与实际启动配置不一致。

### 条目、OTA 与还原

- 打开 WebUI 或启动 Android 后自动将条目缓存与当前 BOOT 对齐。界面分别提示 Selector、键盘固件和条目缓存的状态。
- 重打包时按条目名称保留启动目标和隐藏状态。最新的启动请求页无效时，Selector、C 和 Python 会回退到另一张有效页。
- 非活动槽位的预装状态在刷新后仍可识别。引导组件、条目或启动设置变化后可重新同步，也可从 WebUI 撤销预装。OTA 正在写入时会拦截非活动槽位的预装和还原。
- 修复后台操作同时发起时覆盖进度日志和结果的问题。主动还原当前 BOOT 后清除安装标记，卸载模块时保留用户配置和已有备份。
- 收紧 BOOT、AVB、无损还原目录、UEFI 容器和 gzip 的边界校验，改善异常镜像的识别。

## v1.1.0 (2026-12-08)

### 核心架构升级
- **统一动态条目协议（`PIANO-MULTIv2` + `PIANO-UEFIv1` + `PIANO-NEXTv1` v2）**：
  - 将固定四系统槽位升级为通用动态条目表，支持 **1 ~ 6 个 OS / UEFI 条目**（条目 0 固定为原厂 Android GKI，条目 1..5 可自由增删、升级与隐藏）；
  - 新增统一自校验载荷容器 `PIANO-UEFIv1`（256 字节头 + SHA-256），一套入口自动识别并封装 `.uefi`、AuxiliaryOS `.img`、SunUEFI `app.bin` / `fd.bin` / `boot.img`、UniXNU `.bin` 与裸 UEFI `.fd`（自动附加 432 B `BootShim`）；
  - `PIANO-NEXTv1` 升级至 v2，新增 `HiddenMask` 选单隐藏位图（4 KiB 原子切换，按住音量键开机可随时绕过直进与隐藏状态）；
  - 兼容从旧版 `PIANO-MULTIv1`、`PIANO-DUALv1` 及原版 [Project SunUEFI](https://github.com/slwyts/Project-SunUEFI) `SUNUEFI-SPLITv1` / `SUNUEFI-RSTRv1` 一键无损迁移。

### 新增 PC 端纯 Python 离线工具
- 新增 [tools/piano_multiboot_offline.py](tools/piano_multiboot_offline.py)：
  - 仅依赖 Python 3.8+ 标准库，跨平台（Windows / Linux / macOS）原生运行；
  - 严格纯离线文件输入/输出（显式拒绝设备节点路径并禁止原地覆写输入文件），内置 96 MiB 内存无损自检与写回校验；
  - 支持 `status` / `install` / `add` / `remove` / `upgrade` / `rename` / `switch` / `restore` / `inspect-uefi` / `pack-uefi` / `extract-entries`，生成镜像与 C 版 `piano-multiboot-repack` 逐字节 100% 一致。

### Android 模块与 WebUI 体验优化
- **实时进度条与终端日志流**：重构 BOOT 写入执行路径为后台非阻塞任务（`start-op` / `poll-op`），彻底解决 KernelSU 单线程 `ksu.exec` 阻塞日志输出的问题；消除 `98%` 后的重复 96 MiB 运算与多余的全量后台刷新，实现 100% 瞬间解锁「完成」按钮。
- **极速两阶段加载**：新增 16 KiB `fast-status` 秒开页面，随后在后台无阻塞校验双槽位 OTA 状态，并配有顶部动态加载条。
- **干净安装与选择性安装体验**：
  - 刷入时选择「仅安装助手（音量－）」默认不预选任何内置 UEFI 镜像，进 WebUI 后可先在暂存队列自由增删内置或自定义条目（不触碰 BOOT），选定后再一键写入；
  - 准确区分「尚未安装多系统引导（`not_installed`）」与「系统更新后被覆盖为原厂（`post_reboot_ota`）」；
  - 「开机方式」列表严格与当前 `boot` 分区实际已装入的条目动态同步。

### 四端统一名称校验与字库补齐
- 在 WebUI、Android Shell（`manager.sh`）、C CLI（`uefi_pkg.h` / `repack`）、Python 离线工具及 Pre-UEFI 选单四端强制执行同一规范：`1 ~ 15` 位 ASCII（`A-Z` `0-9` 空格 `-` `_` `.` `+`，至少含一个字母或数字），禁止保留名 `ANDROID` 与重名条目。
- 补齐 `EarlySplash.c` 裸机矢量字库中缺失的 `_` 下划线笔画，收紧 `CopyCardName` 字符白名单。

### 测试与工程化
- 扩展至 **13 阶段全栈自动化验证套件**（`tests/run_tests.sh`），覆盖 1..6 OS 选择器单测、5000+ fast-EFI v3 单测、名称与重名拦截测试、旧版无损迁移测试、以及 Python 离线工具与 C 工具的 96 MiB 逐字节一致性校验。
- 新增 GitHub Actions CI 与 Release 自动构建工作流（自动编译 `selector.bin`、ARM64/x86_64 C CLI、纯开源 `Lite` 模块 ZIP 及 PC 离线工具包并生成 `SHA256SUMS.txt`）。

---

## v1.0.0

- 首个统一多系统引导版本：整合 Dual（Android + Windows）与 Quad（Android + Linux + macOS + Windows）配置，集成 60fps 暗色横向 Dock Pre-UEFI 选单、Nanosic WN8030 原装磁吸键盘驱动、fast-EFI v3 加速与 `RSTRv1` 原厂无损还原机制。
