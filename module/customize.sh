#!/system/bin/sh
# Module installer: validate device/arch, set permissions and initialize state.
# BOOT is never written while flashing the module; install the multiboot wrapper
# from the WebUI (or manager.sh) after rebooting into Android.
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
ui_print "✓ 模块文件已安装，本次刷入未修改 BOOT。"
ui_print "首次安装请重启一次 Android，随后在模块管理器中打开 WebUI 导入系统镜像并安装多系统引导。"
