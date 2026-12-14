#!/system/bin/sh
# Module installer: validate device/arch, set permissions, initialize state,
# and safely refresh active BOOT components ONLY for existing module-managed
# PIANO-MULTIv2 upgrades. Fresh installs, SunUEFI migrations, and external/PC
# flashed BOOT images are never overwritten during installation.
SKIPMOUNT=true
PROPFILE=false
POSTFSDATA=false
LATESTARTSERVICE=true

[ "$BOOTMODE" = true ] || abort "请在正常启动的 Android 模块管理器（Magisk/KernelSU/SukiSU）中安装。"
[ "${ARCH:-}" = arm64 ] || abort "此模块仅支持 ARM64 Android。"

set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/bin/piano-multiboot-repack"  0 0 0755
set_perm "$MODPATH/bin/piano-multiboot-request" 0 0 0755
set_perm "$MODPATH/action.sh"                   0 0 0755
set_perm "$MODPATH/manager.sh"                  0 0 0755
set_perm "$MODPATH/common.sh"                   0 0 0755
set_perm "$MODPATH/service.sh"                  0 0 0755
set_perm "$MODPATH/uninstall.sh"                0 0 0755

STATE_DIR=/data/adb/piano-multiboot
mkdir -p "$STATE_DIR/entries" /sdcard/Download/PianoMultiBoot 2>/dev/null || true

. "$MODPATH/common.sh"
piano_current_identity || abort "设备校验未通过（仅支持 Xiaomi Pad 8 Pro / piano）。"
piano_ensure_entries_conf "$STATE_DIR"

ui_print "Piano 统一多系统引导助手 (MultiBoot v2)"
ui_print "当前运行槽位: $slot ($bootdev)"

OLD_PAYLOAD="/data/adb/modules/piano_multiboot/payload"
auto_res=$(/system/bin/sh "$MODPATH/manager.sh" auto-upgrade-on-install "$OLD_PAYLOAD" 2>/dev/null || echo "skip:write_failed")

case "$auto_res" in
  updated:ok)
    ui_print "✓ 已自动无损同步当前槽位 ($slot) 引导组件，全部系统条目与启动设置已保留。"
    ui_print "重启一次 Android 后，新版模块与新版引导组件即可同时生效。"
    ;;
  updated:inactive_stale)
    ui_print "✓ 已自动无损同步当前槽位 ($slot) 引导组件，全部系统条目与启动设置已保留。"
    ui_print "! 检测到此前预装过非活动槽位，重启前如需继续 OTA 请在 WebUI 重新同步非活动槽位。"
    ;;
  skip:up_to_date)
    ui_print "✓ 模块文件已更新；当前槽位 ($slot) 引导组件已是最新，未重复写入 BOOT。"
    ;;
  skip:external_boot)
    ui_print "✓ 模块文件已安装；检测到当前 BOOT 并非由旧版模块写入（可能由 PC 工具或外部刷入），已保留原样未改写。"
    ui_print "已同步本地条目备份；如需替换为本模块内置引导组件，重启后可在 WebUI 手动点击更新。"
    ;;
  skip:kernel_mismatch)
    ui_print "✓ 模块文件已安装；当前 BOOT 内核与运行中系统不一致，已跳过自动写入 BOOT。"
    ui_print "请先重启对齐内核，再打开 WebUI 处理。"
    ;;
  skip:ota_in_progress)
    ui_print "✓ 模块文件已安装；检测到系统 OTA 正在后台写入，已跳过自动写入 BOOT。"
    ;;
  skip:locked)
    ui_print "✓ 模块文件已安装；Bootloader 状态校验未通过，未修改 BOOT。"
    ;;
  skip:not_wrapped)
    ui_print "✓ 模块文件已安装，本次刷入未修改 BOOT。"
    ui_print "首次安装或旧版迁移请重启一次 Android，随后在模块管理器中打开 WebUI 导入系统镜像并安装多系统引导。"
    ;;
  *)
    ui_print "✓ 模块文件已安装，本次自动同步引导组件未执行（已保留当前 BOOT）。"
    ui_print "重启后可打开 WebUI 手动点击「更新引导组件」。"
    ;;
esac
