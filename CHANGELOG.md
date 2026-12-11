# 更新日志

本文件记录 **Piano MultiBoot**（Xiaomi Pad 8 Pro / `piano`）各版本的主要变更。

---

## Unreleased

- Lite 与 PC 包从固定 SunUEFI BSD 源码构建 BootShim，并校验裸 FD 大小。
- CI 从固定 SunUEFI 提交下载、校验并转换 WN8030 MCU 固件，Lite 与 PC 包内置 pogo_fw.lz4；不内置第三方 OS 载荷。使用 Selector 自身 LZ4 解码器验证产物，并在 same_core 中检查实际生效的 Pogo 固件，避免升级跳过。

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
