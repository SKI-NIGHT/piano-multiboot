# 更新日志

本文件记录 **Piano MultiBoot**（Xiaomi Pad 8 Pro / `piano`）各版本的主要变更。

---

## v2.0.0 (开发中)

### 第一步：Lite 单轨精简（不兼容变更）

- **刷模块不再写 BOOT**：`customize.sh` 只校验设备与架构、设置权限并初始化 `/data/adb/piano-multiboot`；删除音量键安装逻辑。所有 BOOT 写入统一由进系统后的 WebUI / `manager.sh` 完成。
- **删除 Dual / Quad 构建与内置预设**：移除 `build_payloads.py`、`default_entries.conf`、内置条目胶囊与「恢复默认」，以及离线工具的 `--preset` 和 `builtin:` 别名。所有条目统一存放在 `/data/adb/piano-multiboot/entries/`。
- **删除内置 BootShim**：移除 `bootshim.bin` 及其构建脚本、`policy.json` 中的 `bootshim_*` 字段，以及 `--bootshim`。不带 BootShim 的裸 `.fd` 改为明确拒绝。
- **删除局部更新与类型提示**：移除 `--kind-hint`、`--base-uefi`、`--pogo-from` 以及单独 `app.bin` / `fd.bin` 导入。
- **删除早期过渡格式**：不再迁移 / 还原 `PIANO-MULTIv1`、`PIANO-DUALv1`，不再导入旧的单条目私有格式。遇到这类 BOOT 会拒绝写入并提示先刷回原厂 BOOT。
- 三个发布产物（Lite ZIP、PC 离线包、ARM64 CLI）都配齐 `pogo_fw.lz4` 与 `policy.json`；新增 `tools/package_release.sh`。
- WebUI 打开时若当前槽位是未包装的原厂 BOOT，且 `entries.conf` 里残留已不存在的旧路径，会自动剔除这些条目后重试，避免界面卡死。
- 卸载模块只还原本模块包装的 `PIANO-MULTIv2` BOOT，不再顺带还原用户自己刷的 SunUEFI 合体 BOOT。
- 测试改为自闭环：`tests/fixtures.py` 生成全部合成镜像，不再依赖本地外部路径。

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
