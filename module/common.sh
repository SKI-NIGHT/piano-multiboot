#!/system/bin/sh
# Shared helpers for Piano MultiBoot v2 (PIANO-MULTIv2 + PIANO-UEFIv1) module.

piano_fail() { ui_print "! $*"; return 1; }

piano_current_identity() {
  device=$(getprop ro.product.device)
  [ -n "$device" ] || device=$(getprop ro.product.vendor.device)
  case "$device" in
    piano) ;;
    *) piano_fail "本模組僅支援 Xiaomi Pad 8 Pro（piano），目前裝置為 ${device:-unknown}。"; return 1 ;;
  esac
  slot=$(getprop ro.boot.slot_suffix)
  case "$slot" in
    _a|_b) ;;
    *) piano_fail "無法辨識目前的 A/B 槽位（${slot:-empty}）。"; return 1 ;;
  esac
  bootdev="${PIANO_BOOT_DIR:-/dev/block/by-name}/boot$slot"
  if [ -n "${PIANO_BOOT_DIR:-}" ]; then
    [ -f "$bootdev" ] || [ -b "$bootdev" ] || { piano_fail "找不到映像檔「$bootdev」。"; return 1; }
  else
    [ -b "$bootdev" ] || { piano_fail "找不到區塊裝置「$bootdev」。"; return 1; }
  fi
  return 0
}

# Check true hardware bootloader unlock state, immune to Play Integrity / oh_my_keymint resetprop spoofing.
piano_is_unlocked() {
  if [ -r /proc/bootconfig ]; then
    if grep -qE 'androidboot\.(vbmeta\.device_state[[:space:]]*=[[:space:]]*"unlocked"|verifiedbootstate[[:space:]]*=[[:space:]]*"orange"|flash\.locked[[:space:]]*=[[:space:]]*"0")' /proc/bootconfig 2>/dev/null; then
      return 0
    fi
  fi
  if [ -r /proc/cmdline ]; then
    if grep -qE 'androidboot\.(vbmeta\.device_state=unlocked|verifiedbootstate=orange|flash\.locked=0)' /proc/cmdline 2>/dev/null; then
      return 0
    fi
  fi
  if [ "$(getprop ro.boot.flash.locked)" = "0" ] ||
     [ "$(getprop ro.boot.vbmeta.device_state)" = "unlocked" ] ||
     [ "$(getprop ro.boot.verifiedbootstate)" = "orange" ]; then
    return 0
  fi
  [ "${PIANO_CONFIRMED_UNLOCKED:-}" = "1" ] && return 0
  return 1
}

piano_check_unlocked() {
  if ! piano_is_unlocked; then
    piano_fail "無法確認 Bootloader 已解鎖（/proc/bootconfig 和系統屬性均顯示已鎖定），已取消寫入 BOOT。"
    return 1
  fi
  return 0
}

# Create /data/adb/piano-multiboot/entries.conf if it does not exist yet.
# Existing entries are never pruned here: stale paths are reconciled from the
# current BOOT by manager.sh (export-entries) or dropped there when unrecoverable.
# Usage: piano_ensure_entries_conf <state_dir>
piano_ensure_entries_conf() {
  _state_dir="$1"
  _conf="$_state_dir/entries.conf"
  mkdir -p "$_state_dir/entries" 2>/dev/null || true
  [ -f "$_conf" ] && return 0
  printf '# Piano MultiBoot v2 entries: KEY|NAME|ICON|ACCENT|PATH\n' > "$_conf"
}