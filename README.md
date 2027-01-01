# Piano MultiBoot

**简体中文** | [English](README.en.md)

[![CI & Release](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml/badge.svg)](https://github.com/SKI-NIGHT/piano-multiboot/actions/workflows/ci-release.yml)
[![Device](https://img.shields.io/badge/Device-Xiaomi%20Pad%208%20Pro%20(piano)-38bdf8.svg)](docs/ARCHITECTURE.md)
[![SoC](https://img.shields.io/badge/SoC-Snapdragon%208%20Elite%20(SM8750)-f59e0b.svg)](docs/ARCHITECTURE.md)
[![License](https://img.shields.io/badge/License-BSD--2--Clause--Patent-6366f1.svg)](LICENSE)

给 **小米平板 8 Pro（`piano`）** 做的开机多系统启动工具：带开机图形选单、平板 WebUI 管理页面，以及电脑端纯 Python 离线工具。

不用动 `dtbo`，也不会破坏原有安卓系统和 Recovery——只需要利用 `boot` 分区，就能在一台平板上同时管理 **最多 6 个系统**（始终保留安卓，再自由添加 Windows、Linux、macOS 或其他 UEFI 启动镜像），并且随时可以**一键无损还原回原厂引导**。

> [!IMPORTANT]
> **致谢（Project SunUEFI）**
> 本项目的合体 `boot` 思路、原厂无损还原方案、小米平板 8 Pro 启动适配与原装磁吸键盘驱动参考，均源自并基于 **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)**（`slwyts/Project-SunUEFI`）的开创性工作。特此致谢！

---

## 界面预览

<table>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/boot-menu-4os.png" alt="开机多系统选单" /><br/>
      <sub><b>开机多系统选单</b>（支持原装磁吸键盘与音量键/电源键）</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/power-hold-overlay.png" alt="0秒直进长按电源键唤出选单" /><br/>
      <sub><b>0 秒直进 · 按住电源键 1.5 秒进选单</b>（进度条走满松手即可选系统）</sub>
    </td>
  </tr>
  <tr>
    <td align="center" width="50%">
      <img src="docs/images/webui-boot-zh.png" alt="WebUI 启动选择" /><br/>
      <sub><b>平板 WebUI · 启动选择</b>（选默认系统、设等待秒数、开关关机充电）</sub>
    </td>
    <td align="center" width="50%">
      <img src="docs/images/webui-entries-zh.png" alt="WebUI 系统管理" /><br/>
      <sub><b>平板 WebUI · 系统管理</b>（增删/隐藏/更新系统，一键还原原厂引导）</sub>
    </td>
  </tr>
</table>

---

## 能做什么

- **开机图形选单，支持原装磁吸键盘**：开机直接显示高刷多系统卡片界面，用平板音量键/电源键，或者接上小米原装磁吸键盘（方向键 / 数字 `1~6` / 回车 / `Esc` 暂停）都能选系统。
- **想等几秒自己定（`0~60` 秒）**：
  - 设为 **`1~60` 秒**：开机显示选单并高亮默认系统，倒计时结束自动进入；
  - 设为 **`0` 秒直进**：平时开机无延迟直接进默认系统；临时想切系统时，在**亮屏后一直按住电源键约 1.5 秒**（等底部蓝色进度条走满）就会打开选单并暂停倒计时，期间还会顺带提前把磁吸键盘连好。
- **支持常见系统镜像直接导入**：不用自己折腾格式转换，直接在页面里选文件就行（自动识别 Windows 的 AuxiliaryOS、Linux 的 SunUEFI、macOS / 第三方 UEFI 的 `.img` 或 `.uefi` 文件；不含第三方系统镜像，需自行准备）。
- **随时隐藏系统 & 关机插电仅充电**：
  - 暂时不用的系统可以一键在选单中隐藏（默认启动项不能被隐藏，防误操作锁死）；
  - 开启「关机插电仅充电」后，无论刚从哪个系统关机，插上充电器都会直接显示原厂充电画面，不会自己开机进系统。
- **系统更新（OTA）不丢多系统 & 随时无损还原**：
  - 系统收到更新但还没重启前，在 WebUI 里点一下「提前适配」，更新完重启依然保留多系统；
  - 每次写入都会自动做完整校验，哪怕平板存储满了也能无损还原回官方原厂 `boot`；直接卸载模块也会自动还原。
- **自带电脑端离线工具**：不想在平板上操作时，可以用电脑上的 [piano_multiboot_offline.py](tools/piano_multiboot_offline.py) 离线打包或还原 `boot.img`（纯 Python，不装任何依赖，不碰本机磁盘设备）。

---

## 快速上手

### 方法一：直接在平板上安装（推荐，支持 KernelSU / SukiSU / Magisk）

前往 [Releases](https://github.com/SKI-NIGHT/piano-multiboot/releases) 下载对应文件：

| 文件 | 用途 |
| --- | --- |
| **`Piano-MultiBoot-Lite-v2.2.0.zip`** | 平板端模块包（在 KernelSU / SukiSU / Magisk 中刷入，不含第三方系统镜像）。 |
| **`piano-multiboot-offline-pc-v2.2.0.zip`** | 电脑端离线工具包（给习惯用电脑打包 `boot.img` 的用户）。 |

**使用步骤：**
1. 在 KernelSU / SukiSU / Magisk 里刷入 `Piano-MultiBoot-Lite-v2.2.0.zip` 后**重启一次平板**。
   - 新用户刷入模块时**不会修改原厂 `boot`**，可以放心先装好再看界面；
   - 已经用本模块装过多系统的老用户升级时，刷入过程会自动同步新版引导并保留所有系统，只需重启一次。
2. 打开模块 **WebUI**：
   - **首次安装**：切到「系统管理」，点右上角 `+ 添加` 导入你准备好的 Windows / Linux / macOS 启动镜像，然后点顶部 **「立即安装」**；
   - **从原版 SunUEFI 升级**：打开后会自动识别，直接点 **「立即升级」** 就能保留原来的 Linux，不用重找镜像；
   - **日常切换**：在「启动选择」页点选默认系统、设置选单等待秒数（`0~60` 秒）或开关「关机插电仅充电」，点保存或保存并重启即可；
   - **想恢复原厂**：在「系统管理」页点 **「还原原厂引导」**，或者直接卸载本模块。

> [!NOTE]
> 如果你以前刷过非常早期的测试版（v1.x 过渡格式），请先刷回同版本官方原厂 `boot`，再安装 `v2.2.0`。

### 方法二：电脑端离线打包 `boot.img`

装有 Python 3.8+ 的 Windows / Linux / macOS 电脑都能直接运行（解压 `piano-multiboot-offline-pc-v2.2.0.zip` 后去掉示例里的 `tools/` 即可）：

```bash
# 查看一份 boot.img 的当前状态
python3 tools/piano_multiboot_offline.py status boot_stock.img

# 把 Windows / Linux 镜像打包进原厂 boot.img（输出到新文件，不覆盖原文件）
python3 tools/piano_multiboot_offline.py install -i boot_stock.img -o boot_mb.img --payload-dir payload \
  --entry "WINDOWS|windows||AuxiliaryOS.img" \
  --entry "LINUX|linux||SunUEFI-UEFI-Fastboot.img"

# 后续增删系统、更新镜像、修改默认系统 / 等待秒数 / 隐藏状态 / 关机充电开关
python3 tools/piano_multiboot_offline.py add -i boot_mb.img -o boot_3os.img -f ProjectMu.img --name "UEFI" --icon uefi
python3 tools/piano_multiboot_offline.py upgrade -i boot_3os.img -o boot_upg.img -e windows -f AuxiliaryOS_new.img
python3 tools/piano_multiboot_offline.py switch -i boot_upg.img -o boot_win.img --target windows --timeout 3 --hide uefi --usb-charger 1
python3 tools/piano_multiboot_offline.py remove -i boot_win.img -o boot_2os.img -e uefi

# 导出里面的系统镜像 / 无损还原回原厂 boot.img
python3 tools/piano_multiboot_offline.py extract-entries -i boot_mb.img -d ./exported_uefi
python3 tools/piano_multiboot_offline.py restore -i boot_mb.img -o boot_restored_stock.img
```

### Windows 自动启动设置（AuxiliaryOS）

- 在 WebUI 导入或更新 AuxiliaryOS 镜像时（或者点 Windows 右侧的齿轮 `⚙`），可以设置是否跳过 AuxiliaryOS 中间菜单直接进 Windows，以及等待秒数（`0` 秒直进，`1~60` 秒倒计时）。
- 电脑端也可以直接修改已有 `boot.img`：

```bash
python3 tools/piano_multiboot_offline.py windows-direct -i boot_mb.img -o boot_direct.img -e windows --direct-windows 1 --windows-menu-seconds 0
```

> 开机选单里的系统名称仅支持 `1~15` 位英文、数字、空格及 `- _ . +`（不能叫 `ANDROID`，也不能重名）。

---

## 开发者说明与源码构建

详细的二进制分区布局与协议规范见 **[docs/ARCHITECTURE.md](docs/ARCHITECTURE.md)**。

```bash
# 依赖：clang/lld/llvm-objcopy + libfdt, aarch64-linux-gnu-gcc + gcc, python3 >= 3.8, zip, node
bash build_all.sh          # 一键编译并打包发布产物到 build/release-dist/
bash tests/run_tests.sh    # 运行全部 12 阶段自动化测试
```

- **目录结构**：`selector/`（开机选单程序）、`android-tools/`（平板端打包与配置命令行工具）、`aux-fastefi/`（AuxiliaryOS 启动加速补丁）、`module/`（Android 模块脚本与 WebUI）、`tools/`（电脑端 Python 工具与打包脚本）、`tests/`（测试套件）、`vendor/sunuefi/`（第三方键盘固件说明）。
- **第三方固件说明**：发布包内置经过校验的小米原装磁吸键盘固件（`pogo_fw.lz4`），该固件不适用本项目 BSD 源码许可，详见 [vendor/sunuefi/README.md](vendor/sunuefi/README.md)。源码构建可通过 `python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4` 获取。

---

## 致谢与许可证

- **[Project SunUEFI](https://github.com/slwyts/Project-SunUEFI)**（`@slwyts` 及贡献者）
- **[UniXNU](https://github.com/UniXNU/UniXNU)** / **AuxiliaryOS** / **EDK2 (`mu_basecore`)** / **[KernelSU](https://github.com/tiann/KernelSU)** / **SukiSU** / **Magisk**

本项目源码基于 **[BSD-2-Clause-Patent](LICENSE)** 开源；二次分发请保留版权与上游致谢声明。
