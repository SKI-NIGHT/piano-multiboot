#!/system/bin/sh
# Shared helpers for Piano MultiBoot v2 (PIANO-MULTIv2 + PIANO-UEFIv1) module.

piano_fail() { ui_print "! $*"; return 1; }

piano_read_key() {
  command -v getevent >/dev/null && command -v timeout >/dev/null || return 1
  deadline=$(($(date +%s) + 30))
  while :; do
    remaining=$((deadline - $(date +%s)))
    [ "$remaining" -gt 0 ] || return 1
    event=$(timeout "$remaining" getevent -qlc 1 2>/dev/null) || return 1
    case "$event" in
      *KEY_VOLUMEUP*DOWN*|*" 0001 0073 00000001"*) echo up; return ;;
      *KEY_VOLUMEDOWN*DOWN*|*" 0001 0072 00000001"*) echo down; return ;;
    esac
  done
}

piano_choose_boot_install() {
  if [ "${PIANO_AUTO_INSTALL:-}" = "1" ]; then
    ui_print "已授权自动安装：正在安装/更新多系统引导..."
    return 0
  fi
  ui_print "音量＋：立即安装或更新多系统引导到当前槽位。"
  ui_print "音量－：仅安装引导助手模块，暂不修改 BOOT（稍后可在 WebUI 安装）。"
  ui_print "30 秒无操作将默认仅安装引导助手。"
  key=$(piano_read_key) || key=down
  if [ "$key" = up ]; then
    ui_print "已确认：正在安装/更新多系统引导..."
    return 0
  fi
  ui_print "已跳过写入 BOOT。首次安装请先重启一次 Android 让模块生效，随后在模块 WebUI 中自由选择内置/自定义 UEFI 并一键安装。"
  return 1
}

piano_current_identity() {
  device=$(getprop ro.product.device)
  [ -n "$device" ] || device=$(getprop ro.product.vendor.device)
  case "$device" in
    piano) ;;
    *) piano_fail "仅支持 Xiaomi Pad 8 Pro (piano)，当前设备: ${device:-unknown}"; return 1 ;;
  esac
  slot=$(getprop ro.boot.slot_suffix)
  case "$slot" in
    _a|_b) ;;
    *) piano_fail "无法识别当前 A/B 槽位: ${slot:-empty}"; return 1 ;;
  esac
  bootdev="/dev/block/by-name/boot$slot"
  [ -b "$bootdev" ] || { piano_fail "找不到块设备: $bootdev"; return 1; }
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
    piano_fail "无法确认 Bootloader 已解锁（/proc/bootconfig 与属性均显示已锁），拒绝写入 BOOT。"
    return 1
  fi
  return 0
}

# Initialize / validate /data/adb/piano-multiboot/entries.conf against available payloads.
# Usage: piano_ensure_entries_conf <state_dir> <payload_dir> [empty|default]
piano_ensure_entries_conf() {
  _state_dir="$1"
  _pay_dir="$2"
  _seed_mode="${3:-empty}"
  _conf="$_state_dir/entries.conf"
  mkdir -p "$_state_dir/entries" 2>/dev/null || true
  if [ ! -f "$_conf" ]; then
    if [ "$_seed_mode" = "default" ] && [ -f "$_pay_dir/default_entries.conf" ]; then
      cp -f "$_pay_dir/default_entries.conf" "$_conf"
    else
      printf '# Piano MultiBoot v2 entries: KEY|NAME|ICON|ACCENT|PATH\n' > "$_conf"
    fi
    return 0
  fi
  # Prune any broken paths (e.g. switching from Quad to Dual ZIP where linux.uefi no longer exists)
  _tmp="$_conf.chk.$$"
  printf '# Piano MultiBoot v2 entries: KEY|NAME|ICON|ACCENT|PATH\n' > "$_tmp"
  _kept=0
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    [ -n "$_p" ] || continue
    case "$_p" in
      /*) _full="$_p" ;;
      *)  _full="$_pay_dir/$_p" ;;
    esac
    if [ -f "$_full" ]; then
      printf '%s|%s|%s|%s|%s\n' "$_k" "$_nm" "$_ic" "$_ac" "$_p" >> "$_tmp"
      _kept=$((_kept + 1))
    fi
  done < "$_conf"
  if [ "$_kept" -eq 0 ] && [ "$_seed_mode" = "default" ] && [ -f "$_pay_dir/default_entries.conf" ]; then
    cp -f "$_pay_dir/default_entries.conf" "$_tmp"
  fi
  if cmp -s "$_tmp" "$_conf"; then
    rm -f "$_tmp"
  else
    mv -f "$_tmp" "$_conf"
  fi
}
