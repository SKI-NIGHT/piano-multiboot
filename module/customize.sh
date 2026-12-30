#!/system/bin/sh
# Module installer: validate device/arch, set permissions, initialize state,
# and safely refresh active BOOT components ONLY for existing module-managed
# PIANO-MULTIv2 upgrades. Fresh installs, SunUEFI migrations, and external/PC
# flashed BOOT images are never overwritten during installation.
SKIPMOUNT=true
PROPFILE=false
POSTFSDATA=false
LATESTARTSERVICE=true

[ "$BOOTMODE" = true ] || abort "請正常啟動 Android，再透過模組管理器（Magisk、KernelSU 或 SukiSU）安裝。"
[ "${ARCH:-}" = arm64 ] || abort "本模組僅支援 ARM64 版 Android。"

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
piano_current_identity || abort "裝置驗證失敗。本模組僅支援 Xiaomi Pad 8 Pro（piano）。"
piano_ensure_entries_conf "$STATE_DIR"

ui_print "Piano 多系統引導"
ui_print "目前使用的槽位為 $slot（$bootdev）"

OLD_PAYLOAD="/data/adb/modules/piano_multiboot/payload"
auto_res=$(/system/bin/sh "$MODPATH/manager.sh" auto-upgrade-on-install "$OLD_PAYLOAD" 2>/dev/null || echo "skip:write_failed")

case "$auto_res" in
  updated:ok)
    ui_print "✓ 已自動同步目前槽位（$slot）的引導元件，並保留所有開機項目與啟動設定。"
    ui_print "重新啟動 Android 後，新版模組與引導元件即可同時生效。"
    ;;
  updated:inactive_stale)
    ui_print "✓ 已自動同步目前槽位（$slot）的引導元件，並保留所有開機項目與啟動設定。"
    ui_print "! 先前已在備用槽位預先安裝多系統引導。若要繼續 OTA 更新，請在重新啟動前開啟 WebUI，重新同步該槽位。"
    ;;
  skip:up_to_date)
    ui_print "✓ 模組檔案已更新。目前槽位（$slot）的引導元件已是最新版本，未重複寫入 BOOT。"
    ;;
  skip:external_boot)
    ui_print "✓ 模組檔案已安裝。目前的 BOOT 可能由電腦工具或其他方式寫入，因此保留原樣。"
    ui_print "已同步本機的項目備份。如需使用模組內建的引導元件，請在重新啟動後開啟 WebUI，手動同步引導元件。"
    ;;
  skip:kernel_mismatch)
    ui_print "✓ 模組檔案已安裝。目前的 BOOT 核心與執行中的系統核心不一致，已略過自動寫入 BOOT。"
    ui_print "請先重新啟動裝置，讓系統載入相符的核心，再開啟 WebUI 繼續操作。"
    ;;
  skip:ota_in_progress)
    ui_print "✓ 模組檔案已安裝。系統正在背景寫入 OTA 更新，已略過自動寫入 BOOT。"
    ;;
  skip:locked)
    ui_print "✓ 模組檔案已安裝。無法確認 Bootloader 的解鎖狀態，未修改 BOOT。"
    ;;
  skip:not_wrapped)
    ui_print "✓ 模組檔案已安裝，未修改 BOOT。"
    ui_print "首次安裝或從舊版移轉時，請先重新啟動 Android，再從模組管理器開啟 WebUI，匯入系統映像檔並安裝多系統引導。"
    ;;
  *)
    ui_print "✓ 模組檔案已安裝。這次未自動同步引導元件，已保留目前的 BOOT。"
    ui_print "重新啟動後，請開啟 WebUI，點選「同步引導元件」。"
    ;;
esac
