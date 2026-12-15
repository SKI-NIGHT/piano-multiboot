# 更新日志

本文件记录 **Piano MultiBoot**（Xiaomi Pad 8 Pro / `piano`）各版本的主要变更。

---

## v2.1.1 (2026-12-15)

- **修复关机插电充电模式在实机上未生效的问题**：小米平板 8 Pro 原厂 `vendor_boot` 的 ramdisk 长度不是 4 字节对齐，导致高通 ABL 写入 `bootconfig` 尾部大小时不为 4 的倍数；修复了选择器中过严的 4 字节整除校验，并按 ABL 同款规则对齐结束地址，使冷插电唤醒后可稳定注入 `androidboot.mode = "charger"` 进入原厂充电界面。

## v2.1.0 (2026-12-14)

- **新增「关机插电自动进入充电模式」开关**：在 WebUI「启动选择」页一键开关（PC 离线工具同步支持 `--usb-charger 0|1`）。开启后，无论从 Windows / Linux / macOS 还是拔线关机，插上充电器都会直接进入原厂充电界面，不再自动开机进系统；长按电源键仍正常进入原定系统，按音量键照常进入多系统选单。
- **老用户更新模块只需重启一次**：通过模块管理器升级时，如果当前 `boot` 是由旧版模块安装的，刷入过程会自动无损更新引导组件并保留全部系统条目与设置，不用再“重启一次进 WebUI 点更新、再重启第二次”。首次安装、SunUEFI 迁移以及用 PC 工具刷过的自定义 `boot` 仍保持原样不自动覆盖。
- **WebUI 打开更快、不再卡死按钮**：打开 WebUI 时毫秒级读取当前状态与组件版本，同一次开机内不再每次强制等待数秒全盘校验；后台校验期间也能立即切换默认系统、隐藏条目或拨动开关，不再互相阻塞。
- **直接以当前 BOOT 为准 + 自动清理残留缓存**：已安装多系统后的组件更新、增删条目与 OTA 预装全部直接以当前 `boot` 分区里的真实条目为准，不再因本地缓存对不上而报错锁死；本地目录仅保留 1 份有效备份供首次安装暂存和 OTA 后一键恢复，自动清理残留的历史缓存文件。
- **版本防呆与提示优化**：当 `boot` 中的引导组件与模块版本不一致时，自动锁定新版专属开关防止误写，开机后也会发通知提醒到 WebUI 同步；修正了多处横幅与弹窗文案，与实际页面和操作保持一致。

## v2.0.0 (2026-12-13)

- **纯 Lite 单轨制（不兼容变更）**：刷入模块不再写入 BOOT；移除 Dual / Quad 预设、内置 BootShim、局部更新及早期过渡格式（`PIANO-MULTIv1` / `PIANO-DUALv1` 等旧格式请先刷回同版本原厂 BOOT）。
- **4 类统一导入**：支持 `.uefi`、官方 SunUEFI（合体 `boot.img` / `SunUEFI-UEFI-Fastboot.img`）、AuxiliaryOS（`ANDROID!` v0–v2）及自带 BootShim 的第三方 UEFI（如 Project Mu / EDK2 / UniXNU），C 端与 PC Python 工具逐字节一致。
- **SunUEFI 无损迁移**：从官方 `SUNUEFI-SPLITv1` 升级时自动保留并导入内置 `LINUX` 条目。
- **WebUI 双页重构与平板适配**：拆分为「启动选择」（默认首页）与「条目管理」两页，适配平板横竖屏分屏布局；优化弹窗防点穿与校验流程，避免重复扫描 BOOT。
- **容错与在线更新**：重装或改名条目按校验和保留启动目标与隐藏状态；`/data` 满盘时仍可无损还原原厂 BOOT；新增 GitHub 官方 `updateJson` 模块更新检测。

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
