# Piano MultiBoot

**简体中文** | [English](README.en.md)

[![CI & Release](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml/badge.svg)](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml)
[![Device](https://img.shields.io/badge/Device-Xiaomi%20Pad%208%20Pro%20(piano)-38bdf8.svg)](docs/ARCHITECTURE.md)
[![SoC](https://img.shields.io/badge/SoC-Snapdragon%208%20Elite%20(SM8750)-f59e0b.svg)](docs/ARCHITECTURE.md)
[![Protocol](https://img.shields.io/badge/Protocol-PIANO--MULTIv2%20%2B%20PIANO--UEFIv1-10b981.svg)](docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-BSD--2--Clause--Patent-6366f1.svg)](LICENSE)

面向 **Xiaomi Pad 8 Pro（代号 `piano` / 骁龙 8 至尊版 SM8750）** 的统一多系统 **Pre-UEFI 引导链、Android 图形化 WebUI 模块与纯 Python 离线管理工具**。

通过「合体 BOOT」架构，在 **不擦除原厂 `dtbo`、不破坏原厂 Android/HyperOS 内核、不影响原厂 Recovery** 的前提下，于单个 96 MiB `boot` 分区内动态承载 **1 ~ 6 个系统 / UEFI 条目**（固定条目 0 原厂 Android + 最多 5 个可自由增删的 Windows / Linux / macOS / 自定义 UEFI 载荷），并支持随时**逐字节无损还原原厂 `boot`**。

> [!IMPORTANT]
> **致谢与上游来源声明（Project SunUEFI）**
> 本项目的「合体 BOOT（Combined BOOT）」零擦除 `dtbo` 架构、原厂无损还原目录思路、骁龙 8 Elite (`piano`) Pre-UEFI 引导实践、Linux 侧 `PianoUEFI-product.fd` / `SUNUEFI-APPv1` (SimpleInit) 生态兼容以及磁吸键盘固件参考，均深受并基于 **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)**（`slwyts/Project-SunUEFI`）的开创性工作。特此向 **Project SunUEFI** 作者与社区贡献者致以诚挚感谢！更多上游致谢见文末 [致谢与上游项目](#致谢与上游项目)。

---

## 目录

- [工作原理](#工作原理)
- [核心特性](#核心特性)
- [快速开始](#快速开始)
  - [方式一：Android 模块（KernelSU / SukiSU / Magisk）](#方式一android-模块kernelsu--sukisu--magisk)
  - [方式二：PC 端纯 Python 离线管理（零设备读写）](#方式二pc-端纯-python-离线管理零设备读写)
- [条目名称规范](#条目名称规范)
- [仓库结构](#仓库结构)
- [从源码构建与测试](#从源码构建与测试)
- [Lite：内置键盘固件与 BootShim 说明](#lite内置键盘固件与-bootshim-说明)
- [安全机制与故障恢复](#安全机制与故障恢复)
- [致谢与上游项目](#致谢与上游项目)
- [许可证](#许可证)

---

## 工作原理

原厂 Android GKI 内核保持原位，仅将头部跳转指令指向紧随其后的裸机 Pre-UEFI 选择器（`selector.bin`，位置无关、零重定位、`< 128 KiB`），并在同一 96 MiB `boot` 分区内顺序封存 8 KiB 双页原子启动请求区、所有已选的 `PIANO-UEFIv1` 载荷以及 `PIANO-RSTRv1 v3` 原厂还原目录：

```mermaid
flowchart LR
    ABL["Xiaomi XBL / ABL"] --> SEL["Pre-UEFI 选择器<br/>PIANO-MULTIv2 · 60fps Dark Dock<br/>音量键 / 磁吸键盘 1~6"]
    SEL -->|"条目 0 (5s 默认)"| AND["原厂 Android GKI<br/>HyperOS 完整保留"]
    SEL -->|"KIND=AUXOS"| WIN["AuxiliaryOS<br/>fast-EFI v3 + TZC5<br/>Windows 11 ARM64"]
    SEL -->|"KIND=UEFI_SUNUEFI"| LIN["SunUEFI (EDK2)<br/>SimpleInit APPv1<br/>Linux (Debian / Arch / ...)"]
    SEL -->|"KIND=UEFI_RAW"| MAC["UniXNU / 自定义 UEFI<br/>BootShim + UEFI FD (+ DTB)"]
```

详细二进制布局与协议规范见 [docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)。

---

## 核心特性

| 模块 | 能力说明 |
| --- | --- |
| **Pre-UEFI 选单 (`selector/`)** | 裸机 3200×2136 60fps 抗锯齿矢量 UI（自适应 2/3/4/5/6 卡片 Dark Horizontal Dock）；内置 EL1 1:1 MMU + 脏矩形突发刷新；支持 **音量键** 与 **Nanosic WN8030 原装磁吸键盘**（方向键 / `1..6` / `Enter` / `Esc`）；支持按住音量键在启动瞬间强制绕过直进策略与隐藏状态。 |
| **统一载荷容器 (`PIANO-UEFIv1`)** | 256 B 自校验头 + 全量 SHA-256 + 内嵌 Pogo `NANO IC` 固件校验，精确识别 4 类导入格式：① 原生 `.uefi`；② 官方 SunUEFI 完整镜像（96 MiB `SUNUEFI-SPLITv1` 合体 `boot.img` 与独立 `SunUEFI-UEFI-Fastboot.img`）；③ AuxiliaryOS `.img`（`ANDROID!` v0–v2，兼容紧凑版及 96 MiB + AVBf 镜像，可选直进 Windows）；④ 自带 BootShim 的 UEFI 镜像（裸二进制或 `ANDROID!` 封装的 Project Mu / EDK2 / UniXNU，自动剥离 fastboot 外挂 DTB）。 |
| **8 KiB 原子请求页 (`PIANO-NEXTv1` v2)** | 双页乒乓写入 + 单调递增序号 + IEEE CRC32；切换「下次开机目标」或「选单显示/隐藏（`HiddenMask`）」仅改写 4 KiB，耗时约 40 ms，断电自动回退旧页且无需重打包 96 MiB；重装或条目改名时按唯一 `payload_sha` 兜底保留目标与隐藏状态。 |
| **原厂无损还原 (`PIANO-RSTRv1` v3)** | 打包前强制执行内存 96 MiB 逐字节往返自检；支持随时无损还原出与原厂 SHA-256 完全一致的 `boot`（即使 `/data` 空间已满也不阻断还原）；从官方 `SUNUEFI-SPLITv1`（含 `SUNUEFI-RSTRv1`）迁移时自动无损抽出并保留内置 `LINUX` 条目。 |
| **Android 图形化 WebUI (`module/`)** | 兼容 KernelSU / SukiSU / Magisk：双阶段极速加载、后台异步实时进度条与终端日志流、导入暂存队列（不误刷 BOOT）、「开机方式」严格关联实装条目、A/B 槽位 OTA 自动检测与重启前预装到非活动槽位。 |
| **PC 纯 Python 离线工具 (`tools/`)** | [piano_multiboot_offline.py](tools/piano_multiboot_offline.py) 零第三方依赖，仅做本地文件输入/输出（严禁访问任何设备节点），打包结果与 C 版 `piano-multiboot-repack` **96 MiB 逐字节 100% 一致**。 |

---

## 快速开始

### 方式一：Android 模块（KernelSU / SukiSU / Magisk）

[Releases](https://github.com/SKI-NIGHT/piano-multiboot/releases) 提供以下发布文件：

| 文件 | 说明 |
| --- | --- |
| **`Piano-MultiBoot-Lite-v2.0.0.zip`** | KernelSU / SukiSU / Magisk 引导助手模块。含源码构建的 Selector、静态 ARM64 工具与 WN8030 磁吸键盘固件，**不含任何第三方系统镜像**，安装后在 WebUI 自行导入。 |
| **`piano-multiboot-offline-pc-v2.0.0.zip`** | PC 端纯 Python 离线工具包（含 `selector.bin` / `pogo_fw.lz4` / `policy.json` 与 Linux x86_64 C CLI）。 |
| **`piano-multiboot-cli-arm64-v2.0.0.tar.gz`** | Android ARM64 静态 CLI（`piano-multiboot-repack` / `piano-multiboot-request`）与 `payload/`（`selector.bin` / `pogo_fw.lz4` / `policy.json`）。 |
| `SHA256SUMS.txt` | 上述文件的 SHA-256 校验值。 |

> [!NOTE]
> v2.0.0 起只发布 Lite 单轨模块：不再提供 Dual / Quad 内置镜像包和内置预设，不再内置 BootShim，也不再支持 `PIANO-MULTIv1` / `PIANO-DUALv1` 等早期过渡格式（请先刷回同版本原厂 BOOT 再安装）。

**安装步骤：**

1. 确保设备已解锁 Bootloader，且 Android 已具备 KernelSU / SukiSU / Magisk 环境。
2. 在模块管理器中刷入 `Piano-MultiBoot-Lite-v2.0.0.zip`。刷入过程**只安装模块文件，绝不修改 `boot`**。
3. **重启一次 Android** 让模块生效，随后在模块管理器中打开 **WebUI**：
   - 未安装态下点击 `+ 新增` 导入 `.uefi`、官方 SunUEFI（`boot.img` 或 `SunUEFI-UEFI-Fastboot.img`）、AuxiliaryOS `.img` 或自带 BootShim 的 UEFI 镜像（裸镜像或 `ANDROID!` 封装的 Project Mu / EDK2 / UniXNU），选好后点 **「立即安装」**；若当前已是官方 `SUNUEFI-SPLITv1`（含 `SUNUEFI-RSTRv1`）合体 BOOT，无需预先导入即可直接点击 **「立即升级」**，系统会自动无损迁移并保留内置 `LINUX` 条目；
   - 已安装态下可瞬时切换开机方式、一键显示/隐藏条目、增删或原地升级任意 UEFI、以及在系统 OTA 重启前一键预装到非活动槽位；
   - 在模块管理器中卸载本模块或点击 WebUI 底部 **「还原原厂 BOOT」** 均可无损恢复原厂引导。

### 方式二：PC 端纯 Python 离线管理（零设备读写）

无需安装 Android 模块、无需 Root、无需 WSL 或 C 编译器，任意装有 Python 3.8+ 的电脑均可直接离线编辑 96 MiB `boot.img` 并输出新镜像。

下载并解压 `piano-multiboot-offline-pc-v2.0.0.zip` 后，脚本位于包根目录，内置组件在 `payload/`（下文以源码仓库路径 `tools/` 为例，使用发布包时去掉 `tools/` 前缀即可）：

```bash
# 1. 查看任意 96 MiB boot.img 状态（支持原厂 / MultiBoot v2 / SunUEFI 合体）
python3 tools/piano_multiboot_offline.py status boot_stock.img

# 2. 用自备的载荷离线打包（自动生成新文件，绝不覆写原文件）
#    --entry 格式："名称|图标|强调色|文件路径"（图标：linux / macos / windows / uefi；强调色留空则按图标取默认色）
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_mb.img --payload-dir payload \
  --entry "WINDOWS|windows||AuxiliaryOS.img" \
  --entry "MACOS|macos||macos.uefi"

# 3. 增删 / 升级 / 重命名条目
python3 tools/piano_multiboot_offline.py add -i boot_mb.img -o boot_3os.img -f MyUEFI.img --name "UEFI SHELL" --icon uefi
python3 tools/piano_multiboot_offline.py rename -i boot_3os.img -o boot_ren.img -e "UEFI SHELL" --name "EDK2_2.1+"
python3 tools/piano_multiboot_offline.py upgrade -i boot_ren.img -o boot_upg.img -e windows -f AuxiliaryOS_new.img
python3 tools/piano_multiboot_offline.py remove -i boot_upg.img -o boot_2os.img -e macos

# 4. 离线修改默认开机目标或选单隐藏状态（仅更新 8 KiB 请求页）
python3 tools/piano_multiboot_offline.py switch -i boot_mb.img -o boot_win.img --target windows --hide macos

# 5. 导出内置 .uefi 容器，或无损还原原厂 96 MiB boot.img
python3 tools/piano_multiboot_offline.py extract-entries -i boot_mb.img -d ./exported_uefi
python3 tools/piano_multiboot_offline.py restore -i boot_mb.img -o boot_restored_stock.img
```

### AuxiliaryOS 的 Windows 直启

在 WebUI 导入或升级 AuxiliaryOS 时，可以设置「自动启动 Windows」和「AuxiliaryOS 菜单显示秒数」。已经导入的条目可以点右侧齿轮直接修改。关闭直启会恢复 AuxiliaryOS 原有菜单。启用后设为 **0 秒**会跳过 AuxiliaryOS 菜单，设为 **1–60 秒**会显示可操作的菜单，倒计时结束后启动 Windows。这个设置只影响 AuxiliaryOS。要跳过外层多系统选单，还需要把开机方式设为直进该条目。

仅在找到唯一的 Windows Boot Manager 时自动启动。找不到或发现多个时，保留原 AuxiliaryOS 菜单。PC 工具可以直接修改现有 BOOT 镜像，无需重新导入原文件。

```bash
python3 tools/piano_multiboot_offline.py windows-direct -i boot_mb.img -o boot_direct.img -e windows --direct-windows 1 --windows-menu-seconds 0
```

`status` 会显示各 AuxiliaryOS 条目的直启状态。同时支持在 `pack-uefi`、`install`、`add` 和 `upgrade` 导入时设置这两个参数。导入预封装的 AuxiliaryOS 时，省略参数会保留原设置。

> 提示：所有子命令均支持 `--json` 输出。生成镜像后可自行通过 `fastboot boot <out.img>` 临时验证，再按需决定是否刷入。

---

## 条目名称规范

为保证 WebUI、Android Shell、C CLI 与 Pre-UEFI 裸机矢量字库表现完全一致，所有端强制执行同一校验规则：

- **长度**：`1 ~ 15` 个 ASCII 字符（自动去首尾空格、折叠连续空格、英文字母统一转大写）。
- **允许字符**：`A-Z`、`0-9`、空格、`-`、`_`、`.`、`+`，且至少包含一个字母或数字。
- **保留与唯一性**：禁止使用保留名 `ANDROID`（固定条目 0），且同一 `boot` 内禁止重名（不区分大小写）。

---

## 仓库结构

```text
piano-multiboot/
├── selector/                # AArch64 裸机 Pre-UEFI 多系统选择器（60fps Dark Dock UI + Pogo 键盘驱动 + AuxLoader）
├── android-tools/           # 静态 AArch64 / Host C CLI（piano-multiboot-repack & piano-multiboot-request）
├── aux-fastefi/             # AuxiliaryOS fast-EFI v3 内存映射加速与 TZC5 温控补丁源码与测试
├── module/                  # Magisk / KernelSU / SukiSU 模块脚本与 WebUI (HTML/CSS/JS)
├── vendor/sunuefi/          # 第三方材料说明（WN8030 键盘固件来源，打包为 THIRD_PARTY.md）
├── tools/
│   ├── piano_multiboot_offline.py   # PC 端纯 Python 离线管理工具（零依赖、零设备读写）
│   ├── build_selector.sh            # 编译零重定位 / 零 .bss 的 selector.bin
│   ├── build_android_tools.sh       # 交叉编译 ARM64 静态版与 Host x86_64 C CLI
│   ├── prepare_pogo.py              # 获取并校验转换 WN8030 键盘固件 (pogo_fw.lz4)
│   ├── build_module_zip.py          # 打包规范 LF/POSIX 权限的 Lite 模块刷机包
│   └── package_release.sh           # 生成 Lite / ARM64 CLI / PC 离线三个发布产物与 SHA256SUMS
├── tests/                   # 自闭环测试（fixtures.py 生成全部合成镜像；C<->Python 逐字节对拍）
├── docs/ARCHITECTURE.md     # 二进制格式与 A/B OTA 状态机技术规范
├── build_all.sh             # 一键构建脚本
├── CHANGELOG.md             # 变更记录
└── LICENSE                  # BSD-2-Clause-Patent
```

---

## 从源码构建与测试

### 构建依赖

- **Pre-UEFI 选择器 (`selector/`)**：`clang` / `ld.lld` / `llvm-objcopy`（AArch64 目标）+ EDK2 `MdePkg` / `libfdt` 头文件（可通过 `BOOTSELECT_CC`、`MDE_INCLUDE`、`LIBFDT_DIR`、`LLVM_BIN` 环境变量指定）。
- **C CLI (`android-tools/`)**：`aarch64-linux-gnu-gcc`（ARM64 静态构建）与 `gcc`（Host 构建）。
- **脚本与打包 (`tools/`)**：`python3 >= 3.8`、`lz4`（可选，无 `lz4` 时离线工具内置纯 Python LZ4 Frame 编码器）、`node`（可选，用于 JS 语法校验）。

### 构建与验证命令

```bash
# 一键构建 selector + CLI + 键盘固件 + 三个发布产物（输出到 build/release-dist/）
bash build_all.sh

# 或分步执行
bash tools/build_selector.sh
bash tools/build_android_tools.sh
python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4
bash tools/package_release.sh

# 运行自闭环测试套件（不依赖任何外部镜像；可选 PIANO_REAL_IMAGES_DIR 对真实镜像做 C/Python 识别与逐字节对拍）
bash tests/run_tests.sh
```

---

## Lite：内置键盘固件与 BootShim 说明

三个发布产物都包含从固定 SunUEFI 提交获取并校验转换的 WN8030 原厂 MCU 固件（`pogo_fw.lz4`）与 `policy.json`，不含第三方 OS 载荷。该固件不适用本项目 BSD 源码许可；其再分发授权尚未独立确认。来源见 [第三方材料说明](vendor/sunuefi/README.md)。

v2.0.0 起不再内置 BootShim：导入的 UEFI 镜像必须自带与其 FD_BASE / FD_SIZE 匹配的 BootShim（SunUEFI、Project Mu、EDK2、UniXNU 的官方发布均如此），不带 BootShim 的裸 `.fd` 会被拒绝。

下列命令仅供源码构建或手动重新生成固件使用，Release 用户无需单独下载。

```bash
python3 tools/prepare_pogo.py --download -o pogo_fw.lz4
# 或：python3 tools/prepare_pogo.py --input MCU_Upgrade.bin -o pogo_fw.lz4
```

用户主动下载固定 SunUEFI 版本并校验 SHA-256，或导入相同版本本地固件。将输出放入离线工具 payload/ 目录，或以 root 权限复制到已安装模块的 `/data/adb/modules/piano_multiboot/payload/pogo_fw.lz4`，随后通过 WebUI 重新安装引导（先确认槽位并备份原厂 BOOT）。仅复制文件不会更新 BOOT；工具本身不访问设备、不刷写。当前 payload 中校验通过的全局 Pogo 固件优先于条目内嵌固件，确保更新后生效。

---

## 安全机制与故障恢复

1. **零擦除 `dtbo`**：合体 BOOT 不依赖擦除或篡改原厂 `dtbo_a` / `dtbo_b`，原厂 HyperOS、Recovery 与传感器/屏幕校准完整保留。
2. **运行内核身份校验**：在 Android 端写入 `boot` 前会比对 `/proc/version` 与目标 `boot` 中的 GKI 内核横幅，防止 OTA 尚未重启时误操作。
3. **无损往返自检**：每次打包均先在内存中执行 `PIANO-RSTRv1 v3` 完整 96 MiB 还原并与原厂镜像逐字节比对通过后才落盘，写盘后再执行全量读回校验。
4. **如何恢复原厂**：
   - 在 Android WebUI 点击 **「还原原厂 BOOT」**（即使 `/data` 写满也不阻断分区还原），或在 KernelSU / Magisk 中卸载模块；
   - 或在电脑上运行 `python3 tools/piano_multiboot_offline.py restore -i <wrapped.img> -o stock_boot.img` 抽出逐字节一致的原厂镜像。

---

## 致谢与上游项目

本项目的诞生离不开以下优秀开源项目与社区开发者的贡献：

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)**（`@slwyts` 及贡献者）
  - 衷心感谢 **Project SunUEFI** 提出并验证了面向小米骁龙 8 Elite（`piano`）的 **合体 BOOT（Combined BOOT）** 与 **无损还原目录** 架构，打通了在不破坏原厂 HyperOS / Recovery / `dtbo` 前提下共存多系统的关键路线；
  - 本项目直接参考并兼容了 Project SunUEFI 的 `PianoUEFI-product.fd`、`SUNUEFI-APPv1`（SimpleInit）载荷规范、Nanosic WN8030 磁吸键盘固件初始化机制，并提供从原版 `SUNUEFI-SPLITv1` / `SUNUEFI-RSTRv1` 到 `PIANO-MULTIv2` 的无损平滑迁移。
- **[UniXNU](https://github.com/UniXNU/UniXNU)**：提供了 Apple Silicon / ARM64 UEFI 启动链研究与 `mu_basecore` 基础设施参考。
- **AuxiliaryOS / Project Aloha / EDK2 (`mu_basecore`)**：提供了 Windows on ARM 启动环境与标准 `libfdt` / UEFI 头文件基础。
- **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**：提供了 Android 侧模块生命周期与 WebUI 运行环境。

---

## 许可证

本项目代码采用 **[BSD-2-Clause-Patent](LICENSE)** 许可证发布。
再分发或二次开发时请保留各源码文件原有的版权与许可证声明；如引用了 [Project SunUEFI](https://github.com/slwyts/Project-SunUEFI) 相关设计、固件或文档，请一并遵守上游署名要求并链接回原仓库。
