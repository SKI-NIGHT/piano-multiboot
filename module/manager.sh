#!/system/bin/sh
set -eu
MODPATH=${0%/*}
STATE_DIR="${PIANO_STATE_DIR:-/data/adb/piano-multiboot}"
ENTRIES_DIR="$STATE_DIR/entries"
ENTRIES_CONF="$STATE_DIR/entries.conf"
BACKUP_GEN_FILE="$STATE_DIR/backup-generation.txt"
INSTALL_STATE="$STATE_DIR/install-state.json"
INACTIVE_STATE="$STATE_DIR/inactive-install-state.json"
LAST_CHECK="$STATE_DIR/last-check.json"
FALLBACK_OP_DIR="${PIANO_FALLBACK_OP_DIR:-/dev/.piano-multiboot-op}"

select_op_dir() {
  if mkdir -p "$STATE_DIR" 2>/dev/null && ( : > "$STATE_DIR/.op-probe.$$" ) 2>/dev/null; then
    rm -f "$STATE_DIR/.op-probe.$$" 2>/dev/null || true
    printf '%s' "$STATE_DIR"
    return 0
  fi
  if mkdir -p "$FALLBACK_OP_DIR" 2>/dev/null && ( : > "$FALLBACK_OP_DIR/.op-probe.$$" ) 2>/dev/null; then
    rm -f "$FALLBACK_OP_DIR/.op-probe.$$" 2>/dev/null || true
    printf '%s' "$FALLBACK_OP_DIR"
    return 0
  fi
  printf '%s' "$STATE_DIR"
  return 1
}

OP_DIR=$(select_op_dir) || true
OP_LOG="$OP_DIR/op.log"
OP_STATE="$OP_DIR/op.state"
OP_OUT="$OP_DIR/op.out"
OP_ERR="$OP_DIR/op.err"
OP_PID="$OP_DIR/op.pid"

json_escape() {
  printf '%s' "$1" | sed 's/\\/\\\\/g; s/"/\\"/g' | tr '\n\r' '  '
}

emit_op_lines_body() {
  _pct=0
  _first=1
  if [ -f "$OP_LOG" ]; then
    while IFS='|' read -r _ts _p _msg || [ -n "$_ts" ]; do
      [ -n "$_msg" ] || continue
      case "$_p" in
        [0-9]|[0-9][0-9]|100) _pct="$_p" ;;
      esac
      [ "$_first" = 1 ] || printf ','
      _first=0
      printf '{"ts":"%s","pct":%s,"msg":"%s"}' "$(json_escape "$_ts")" "${_p:-0}" "$(json_escape "$_msg")"
    done < "$OP_LOG"
  fi
}

if [ "${1:-}" = "read-op-log" ] || [ "${1:-}" = "poll-op" ]; then
  _st="idle"
  _rc=0
  if [ -f "$OP_STATE" ]; then
    _raw_st=$(cat "$OP_STATE" 2>/dev/null || echo "idle")
    case "$_raw_st" in
      running)
        _st="running"
        if [ -f "$OP_PID" ]; then
          _wpid=$(cat "$OP_PID" 2>/dev/null || echo "")
          if [ -n "$_wpid" ] && ! kill -0 "$_wpid" 2>/dev/null; then
            _st="error"; _rc=1
          fi
        fi
        ;;
      done:0) _st="done"; _rc=0 ;;
      done:*) _st="error"; _rc="${_raw_st#done:}" ;;
    esac
  fi
  printf '{"operation":"poll-op","state":"%s","rc":%s,"lines":[' "$_st" "${_rc:-0}"
  emit_op_lines_body
  printf '],"pct":%s' "$_pct"
  if [ "$_st" = "done" ] && [ -s "$OP_OUT" ]; then
    _res_json=$(tr -d '\r\n' < "$OP_OUT")
    case "$_res_json" in
      '{'*'}') printf ',"result":%s' "$_res_json" ;;
    esac
  elif [ "$_st" = "error" ]; then
    _err_txt=$(cat "$OP_ERR" 2>/dev/null || echo "操作失敗")
    [ -n "$_err_txt" ] || _err_txt="操作失敗"
    printf ',"error":"%s"' "$(json_escape "$_err_txt")"
  fi
  printf '}\n'
  exit 0
fi

background_op=false
if [ "${1:-}" = "start-op" ]; then
  background_op=true
  shift
  [ "$#" -gt 0 ] || { echo "請指定 start-op 要執行的操作。" >&2; exit 2; }
fi

op_log_init() {
  [ "$background_op" = true ] || return 0
  export PIANO_PROGRESS_LOG="$OP_LOG"
  printf '%s|5|%s\n' "$(date +%H:%M:%S)" "$1" >> "$OP_LOG" 2>/dev/null || true
}

op_log() {
  [ "$background_op" = true ] || return 0
  printf '%s|%s|%s\n' "$(date +%H:%M:%S)" "$1" "$2" >> "$OP_LOG" 2>/dev/null || true
}

ui_print() { echo "$*" >&2; }
. "$MODPATH/common.sh"
piano_current_identity

if [ "$slot" = "_a" ]; then
  other_slot="_b"
else
  other_slot="_a"
fi
other_bootdev="${PIANO_BOOT_DIR:-/dev/block/by-name}/boot$other_slot"

repack="$MODPATH/bin/piano-multiboot-repack"
request="$MODPATH/bin/piano-multiboot-request"
payload="$MODPATH/payload"
operation=${1:-quick-status}
arg1=${2:-}
arg2=${3:-}
arg3=${4:-}
arg4=${5:-}
arg5=${6:-}
arg6=${7:-}

case "$operation" in
  fast-status|quick-status|status|summary|browse-dir|inspect-uefi|windows-direct-info) ;;
  *) mkdir -p "$ENTRIES_DIR" /sdcard/Download/PianoMultiBoot 2>/dev/null || true ;;
esac

current_boot_id() {
  _bid=""
  [ -r /proc/sys/kernel/random/boot_id ] && IFS= read -r _bid < /proc/sys/kernel/random/boot_id 2>/dev/null || true
  printf '%s' "$_bid"
}

read_module_version() {
  _mv=""
  if [ -r "$MODPATH/module.prop" ]; then
    while IFS= read -r _ln || [ -n "$_ln" ]; do
      case "$_ln" in
        version=*) _mv="${_ln#version=}"; break ;;
      esac
    done < "$MODPATH/module.prop"
  fi
  printf '%s' "${_mv:-unknown}"
}

json_field_str() {
  _p="\"$2\":\""
  case "$1" in
    *"$_p"*)
      _v=${1#*"$_p"}
      _q='"'
      printf '%s' "${_v%%"$_q"*}"
      ;;
  esac
}

json_field_bool() {
  _p="\"$2\":true"
  case "$1" in
    *"$_p"*) echo true ;;
    *) echo false ;;
  esac
}

json_field_num() {
  _p="\"$2\":"
  case "$1" in
    *"$_p"*)
      _v=${1#*"$_p"}
      _v=${_v%%,*}
      _b='}'
      _v=${_v%%"$_b"*}
      case "$_v" in
        ''|*[!0-9]*) ;;
        *) printf '%s' "$_v" ;;
      esac
      ;;
  esac
}

valid_timeout_seconds() {
  case "$1" in
    [1-9]|[1-5][0-9]|60) return 0 ;;
    *) return 1 ;;
  esac
}

json_timeout_seconds() {
  _sec=$(json_field_num "$1" timeout_seconds)
  valid_timeout_seconds "$_sec" || _sec=5
  printf '%s' "$_sec"
}

valid_menu_theme() {
  case "$1" in
    refind|dark) return 0 ;;
    *) return 1 ;;
  esac
}

json_menu_theme() {
  _theme=$(json_field_str "$1" menu_theme)
  valid_menu_theme "$_theme" || _theme=refind
  printf '%s' "$_theme"
}

json_field_entries_arr() {
  _p='"entries":['
  case "$1" in
    *"$_p"*)
      _v=${1#*"$_p"}
      _r=']'
      printf '[%s]' "${_v%%"$_r"*}"
      ;;
  esac
}

emit_config_entries_json() {
  printf '['
  [ -f "$ENTRIES_CONF" ] || { printf ']'; return 0; }
  _first=1
  _idx=0
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    [ -n "$_p" ] || continue
    _idx=$((_idx + 1))
    case "$_p" in
      /*) _full="$_p" ;;
      *)  _full="$payload/$_p" ;;
    esac
    if [ -f "$ENTRIES_DIR/$_k.label" ]; then
      _lbl=$(head -n 1 "$ENTRIES_DIR/$_k.label")
    else
      _lbl=$(basename "$_p")
    fi
    _sz=$(stat -c %s "$_full" 2>/dev/null || echo 0)
    _kind=uefi_raw
    if [ -f "$_full" ]; then
      case "$(od -An -tx1 -j32 -N4 "$_full" 2>/dev/null | tr -d ' \n')" in
        02000000) _kind=uefi_sunuefi ;;
        04000000) _kind=auxos ;;
      esac
    fi
    [ "$_first" = 1 ] || printf ','
    _first=0
    printf '{"id":%d,"key":"%s","name":"%s","icon":"%s","accent":"#%s","source_label":"%s","bytes":%s,"kind":"%s"}' \
      "$_idx" "$(json_escape "$_k")" "$(json_escape "$_nm")" "$(json_escape "$_ic")" \
      "$(printf '%s' "$_ac" | tr 'A-F' 'a-f')" "$(json_escape "$_lbl")" "$_sz" "$_kind"
  done < "$ENTRIES_CONF"
  printf ']'
}

detect_ab_ota_signal() {
  prefs=/data/misc/update_engine/prefs
  if [ -f "$prefs/system-updated-marker" ]; then
    echo "pending_reboot"
    return 0
  fi
  if [ -f "$prefs/update-state-next-data-offset" ]; then
    off=$(cat "$prefs/update-state-next-data-offset" 2>/dev/null || echo 0)
    case "$off" in
      ''|0) ;;
      *) echo "in_progress"; return 0 ;;
    esac
  fi
  bctl=""
  for c in /system/bin/bootctl /vendor/bin/bootctl /data/adb/ksu/bin/bootctl; do
    [ -x "$c" ] && { bctl="$c"; break; }
  done
  if [ -n "$bctl" ]; then
    cur_s=$("$bctl" get-current-slot 2>/dev/null || echo "")
    act_s=$("$bctl" get-active-boot-slot 2>/dev/null || echo "")
    case "$cur_s:$act_s" in
      0:1|1:0)
        echo "pending_reboot"
        return 0
        ;;
    esac
  fi
  echo "none"
}

run_repack_status() {
  "$repack" status --device "$1" --payload-dir "$payload" 2>/dev/null || true
}

backup_files_present() {
  [ -f "$ENTRIES_CONF" ] || return 1
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    case "$_p" in
      /*) _full="$_p" ;;
      ?*) _full="$payload/$_p" ;;
      *)  return 1 ;;
    esac
    [ -f "$_full" ] || return 1
  done < "$ENTRIES_CONF"
  return 0
}

# Remove obsolete boot-cache.* directories and unreferenced .uefi/.label files
# under $ENTRIES_DIR. Only runs when $ENTRIES_CONF is readable.
gc_orphan_entry_files() {
  [ -f "$ENTRIES_CONF" ] && [ -d "$ENTRIES_DIR" ] || return 0
  _active_paths=""
  _active_keys=""
  _active_dirs=""
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    _active_keys="${_active_keys}|${_k}|"
    [ -n "$_p" ] || continue
    _active_paths="${_active_paths}|${_p}|"
    case "$_p" in
      "$ENTRIES_DIR"/boot-cache.*/*)
        _d="${_p%/*}"
        _active_dirs="${_active_dirs}|${_d}|"
        ;;
    esac
  done < "$ENTRIES_CONF"
  for _item in "$ENTRIES_DIR"/boot-cache.*; do
    [ -d "$_item" ] || continue
    case "$_active_dirs" in
      *"|${_item}|"*) ;;
      *) rm -rf "$_item" 2>/dev/null || true ;;
    esac
  done
  for _item in "$ENTRIES_DIR"/*.uefi; do
    [ -f "$_item" ] || continue
    case "$_active_paths" in
      *"|${_item}|"*) ;;
      *) rm -f "$_item" 2>/dev/null || true ;;
    esac
  done
  for _item in "$ENTRIES_DIR"/*.label; do
    [ -f "$_item" ] || continue
    _lk=$(basename "$_item" .label)
    case "$_active_keys" in
      *"|${_lk}|"*) ;;
      *) rm -f "$_item" 2>/dev/null || true ;;
    esac
  done
  return 0
}

# Best-effort OTA recovery backup: export entries from a wrapped BOOT only when
# its generation differs from the current backup (or a backup file is missing),
# then garbage-collect any stale boot-cache.* directories and orphan files.
sync_backup_from_boot() {
  _want_gen="${1:-}"
  [ -n "$_want_gen" ] || return 0
  if [ -f "$BACKUP_GEN_FILE" ] &&
     [ "$(cat "$BACKUP_GEN_FILE" 2>/dev/null || true)" = "$_want_gen" ] &&
     backup_files_present; then
    gc_orphan_entry_files
    return 0
  fi
  (
    umask 077
    if [ "${PIANO_READONLY_OP:-}" = 1 ]; then
      exec 8>"$OP_DIR/entries.lock" 2>/dev/null || exit 1
      flock -xn 8 || exit 0
    fi
    mkdir -p "$ENTRIES_DIR" || exit 1
    cache_dir=$(mktemp -d "$ENTRIES_DIR/boot-cache.XXXXXX") || exit 1
    published=false
    trap 'if [ "$published" = false ]; then
      rm -f "$cache_dir"/*.uefi "$cache_dir/entries.conf"
      rmdir "$cache_dir" 2>/dev/null || true
    fi' EXIT
    "$repack" export-entries --device "$bootdev" --output "$cache_dir" >/dev/null || exit 1
    [ -f "$ENTRIES_CONF" ] && cp -p "$ENTRIES_CONF" "$STATE_DIR/entries.conf.previous" 2>/dev/null || true
    mv -f "$cache_dir/entries.conf" "$ENTRIES_CONF" || exit 1
    printf '%s\n' "$_want_gen" > "$BACKUP_GEN_FILE.tmp" && mv -f "$BACKUP_GEN_FILE.tmp" "$BACKUP_GEN_FILE" || true
    published=true
  ) 2>/dev/null || return 1
  gc_orphan_entry_files
  return 0
}

# Drop entries.conf lines whose payload file no longer exists (e.g. retired
# v1.x preset paths or deleted staging files when active BOOT is unwrapped).
prune_missing_entry_paths() (
  [ -f "$ENTRIES_CONF" ] || exit 1
  tmp="$ENTRIES_CONF.prune.$$"
  trap 'rm -f "$tmp"' EXIT
  printf '# Piano MultiBoot v2 entries: KEY|NAME|ICON|ACCENT|PATH\n' > "$tmp"
  dropped=0
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    case "$_p" in
      /*) _full="$_p" ;;
      *)  _full="$payload/$_p" ;;
    esac
    if [ -n "$_p" ] && [ -f "$_full" ]; then
      printf '%s|%s|%s|%s|%s\n' "$_k" "$_nm" "$_ic" "$_ac" "$_p" >> "$tmp"
    else
      dropped=$((dropped + 1))
    fi
  done < "$ENTRIES_CONF"
  [ "$dropped" -gt 0 ] || exit 1
  cp -p "$ENTRIES_CONF" "$STATE_DIR/entries.conf.previous" 2>/dev/null || true
  mv -f "$tmp" "$ENTRIES_CONF"
)

inspect_active_status() {
  active=$("$repack" status --device "$bootdev" --payload-dir "$payload" 2>/dev/null) || return 1
  if [ "$(json_field_bool "$active" wrapped)" = true ]; then
    _agen=$(json_field_str "$active" generation)
    sync_backup_from_boot "$_agen" 2>/dev/null || true
  else
    prune_missing_entry_paths 2>/dev/null || true
    gc_orphan_entry_files
  fi
  printf '%s\n' "$active"
}

piano_fast_status() {
  mod_ver=$(read_module_version)
  boot_id=$(current_boot_id)
  unlocked=false
  piano_is_unlocked && unlocked=true

  wrapped=false; entry_count=0; hidden_mask=0; usb_charger=false; timeout_seconds=5; menu_theme=refind; chosen=0; tname=none; seq=0; gen=""; cbytes=0
  same_selector=false; same_pogo=false; same_core=false
  entries_arr="[]"
  if info=$("$request" status --device "$bootdev" --payload-dir "$payload" 2>/dev/null); then
    wrapped=true
    entry_count=$(json_field_num "$info" entry_count)
    hidden_mask=$(json_field_num "$info" hidden_mask)
    usb_charger=$(json_field_bool "$info" usb_charger_mode)
    timeout_seconds=$(json_timeout_seconds "$info")
    menu_theme=$(json_menu_theme "$info")
    chosen=$(json_field_num "$info" target)
    tname=$(json_field_str "$info" target_name)
    seq=$(json_field_num "$info" sequence)
    gen=$(json_field_str "$info" generation)
    cbytes=$(json_field_num "$info" container_bytes)
    same_selector=$(json_field_bool "$info" same_selector)
    same_pogo=$(json_field_bool "$info" same_pogo)
    same_core=$(json_field_bool "$info" same_core)
    ea=$(json_field_entries_arr "$info")
    [ -n "$ea" ] && entries_arr="$ea"
  fi
  used_est=0; free_est=0
  if [ "${cbytes:-0}" -gt 0 ]; then
    used_est=$((cbytes + 73728))
    free_est=$((100663296 - used_est))
    [ "$free_est" -ge 0 ] || free_est=0
  fi

  ota_signal=$(detect_ab_ota_signal)
  partial=true
  needs_deep=true
  fast_ota="none"
  fast_ota_slot=""
  can_patch_inactive=false
  other_present=false; other_valid=false; other_wrapped=false; other_same_core=false
  other_rel=""; other_stock_sha=""; boot_rel=""; run_rel=""; sel_sha=""

  if [ "$wrapped" = "true" ]; then
    cfg_json="[]"
    if [ -r "$LAST_CHECK" ] && [ -n "$boot_id" ] && [ "$ota_signal" = "none" ]; then
      lc=""
      IFS= read -r lc < "$LAST_CHECK" 2>/dev/null || true
      if [ -n "$lc" ] &&
         [ "$(json_field_str "$lc" boot_id)" = "$boot_id" ] &&
         [ "$(json_field_str "$lc" slot)" = "$slot" ] &&
         [ "$(json_field_bool "$lc" wrapped)" = true ] &&
         [ "$(json_field_str "$lc" generation)" = "$gen" ] &&
         [ "$(json_field_num "$lc" timeout_seconds)" = "$timeout_seconds" ] &&
         [ "$(json_field_str "$lc" menu_theme)" = "$menu_theme" ] &&
         [ "$(json_field_bool "$lc" same_selector)" = "$same_selector" ] &&
         [ "$(json_field_bool "$lc" same_pogo)" = "$same_pogo" ] &&
         [ "$(json_field_bool "$lc" kernel_matches_running)" = true ] &&
         [ "$(json_field_str "$lc" ota_signal)" = "none" ] &&
         [ "$(json_field_str "$lc" ota_state)" = "none" ]; then
        partial=false
        needs_deep=false
        can_patch_inactive=$(json_field_bool "$lc" can_patch_inactive)
        other_present=$(json_field_bool "$lc" other_present)
        other_valid=$(json_field_bool "$lc" other_valid)
        other_wrapped=$(json_field_bool "$lc" other_wrapped)
        other_same_core=$(json_field_bool "$lc" other_same_core)
        other_rel=$(json_field_str "$lc" other_kernel_release)
        other_stock_sha=$(json_field_str "$lc" other_stock_sha256)
        boot_rel=$(json_field_str "$lc" boot_kernel_release)
        run_rel=$(json_field_str "$lc" running_kernel_release)
        sel_sha=$(json_field_str "$lc" selector_sha256)
        _lu=$(json_field_num "$lc" boot_used_bytes)
        _lf=$(json_field_num "$lc" boot_free_bytes)
        [ -n "$_lu" ] && used_est="$_lu"
        [ -n "$_lf" ] && free_est="$_lf"
      fi
    fi
  else
    cfg_json=$(emit_config_entries_json)
    if [ -f "$INSTALL_STATE" ]; then
      fast_ota="post_reboot_ota"
    else
      fast_ota="not_installed"
    fi
    fast_ota_slot="$slot"
  fi

  printf '{"operation":"fast-status","partial":%s,"needs_deep_check":%s,"boot_id":"%s","format":"PIANO-MULTIv2","wrapped":%s,"foreign_wrapper":false,"foreign_restorable":false,"legacy_format":"","entry_count":%s,"max_entries":6,"hidden_mask":%s,"usb_charger_mode":%s,"timeout_seconds":%s,"menu_theme":"%s","same_core":%s,"same_entries":true,"same_selector":%s,"same_pogo":%s,"kernel_matches_running":true,"needs_ota_update":false,"ota_signal":"%s","ota_state":"%s","ota_target_slot":"%s","boot_used_bytes":%s,"boot_free_bytes":%s,"boot_max_bytes":100663296,"boot_kernel_release":"%s","running_kernel_release":"%s","slot":"%s","other_slot":"%s","other_present":%s,"other_valid":%s,"other_wrapped":%s,"other_same_core":%s,"other_kernel_release":"%s","other_stock_sha256":"%s","can_patch_inactive":%s,"target":%s,"target_name":"%s","sequence":%s,"generation":"%s","selector_sha256":"%s","unlocked":%s,"module_version":"%s","entries":%s,"config_entries":%s}\n' \
    "$partial" "$needs_deep" "$boot_id" "$wrapped" "${entry_count:-0}" "${hidden_mask:-0}" "$usb_charger" "$timeout_seconds" "$menu_theme" \
    "$same_core" "$same_selector" "$same_pogo" "$ota_signal" "$fast_ota" "$fast_ota_slot" \
    "$used_est" "$free_est" "$boot_rel" "$run_rel" "$slot" "$other_slot" \
    "$other_present" "$other_valid" "$other_wrapped" "$other_same_core" \
    "$other_rel" "$other_stock_sha" "$can_patch_inactive" \
    "${chosen:-0}" "${tname:-none}" "${seq:-0}" "$gen" "$sel_sha" "$unlocked" "$mod_ver" \
    "$entries_arr" "$cfg_json"
}

piano_quick_status() {
  mod_ver=$(read_module_version)
  boot_id=$(current_boot_id)
  unlocked=false
  piano_is_unlocked && unlocked=true

  # 1. Inspect active slot directly from BOOT (zero disk .uefi hashing)
  full=$(inspect_active_status) || {
    echo "無法讀取目前的 BOOT 或驗證模組的引導元件。" >&2
    return 1
  }
  wrapped=$(json_field_bool "$full" wrapped)
  foreign=$(json_field_bool "$full" foreign_wrapper)
  foreign_restorable=$(json_field_bool "$full" foreign_restorable)
  legacy_fmt=$(json_field_str "$full" legacy_format)
  same_selector=$(json_field_bool "$full" same_selector)
  same_pogo=$(json_field_bool "$full" same_pogo)
  same_entries=true
  same_core=false
  if [ "$wrapped" = "true" ] && [ "$same_selector" = "true" ] && [ "$same_pogo" = "true" ]; then
    same_core=true
  fi
  kmatch=$(json_field_bool "$full" kernel_matches_running)
  boot_rel=$(json_field_str "$full" boot_kernel_release)
  run_rel=$(json_field_str "$full" running_kernel_release)
  active_stock_sha=$(json_field_str "$full" stock_sha256)
  active_sel_sha=$(json_field_str "$full" selector_sha256)
  entry_count=$(json_field_num "$full" entry_count)
  hidden_mask=$(json_field_num "$full" hidden_mask)
  usb_charger=$(json_field_bool "$full" usb_charger_mode)
  timeout_seconds=$(json_timeout_seconds "$full")
  menu_theme=$(json_menu_theme "$full")
  boot_used=$(json_field_num "$full" boot_used_bytes)
  boot_free=$(json_field_num "$full" boot_free_bytes)
  boot_max=$(json_field_num "$full" boot_max_bytes)
  entries_arr=$(json_field_entries_arr "$full")
  [ -n "$entries_arr" ] || entries_arr="[]"

  chosen=$(json_field_num "$full" target)
  tname=$(json_field_str "$full" target_name)
  seq=0; gen=$(json_field_str "$full" generation)
  if [ "$wrapped" = "true" ]; then
    if info=$("$request" status --device "$bootdev" 2>/dev/null); then
      chosen=$(json_field_num "$info" target)
      tname=$(json_field_str "$info" target_name)
      seq=$(json_field_num "$info" sequence)
      gen=$(json_field_str "$info" generation)
      hm=$(json_field_num "$info" hidden_mask)
      [ -n "$hm" ] && hidden_mask="$hm"
      uc=$(json_field_bool "$info" usb_charger_mode)
      [ -n "$uc" ] && usb_charger="$uc"
      timeout_seconds=$(json_timeout_seconds "$info")
      menu_theme=$(json_menu_theme "$info")
    fi
  fi

  # 2. Inspect inactive slot (direct BOOT check, zero disk .uefi hashing)
  other_present=false; other_wrapped=false; other_foreign=false; other_foreign_restorable=false
  other_same_core=false; other_same_sel=false; other_same_pogo=false; other_gen=""
  other_rel=""; other_stock_sha=""; other_valid=false
  other_target=""; other_hidden=""; other_usb_charger="false"; other_timeout_seconds=5; other_menu_theme=refind
  if [ -b "$other_bootdev" ] || { [ -n "${PIANO_BOOT_DIR:-}" ] && [ -f "$other_bootdev" ]; }; then
    other_present=true
    if "$request" status --device "$other_bootdev" >/dev/null 2>&1; then
      ofull=$(run_repack_status "$other_bootdev")
    else
      ofull=$("$repack" status --device "$other_bootdev" 2>/dev/null || true)
    fi
    if [ -n "$ofull" ]; then
      other_valid=true
      other_wrapped=$(json_field_bool "$ofull" wrapped)
      other_foreign=$(json_field_bool "$ofull" foreign_wrapper)
      other_foreign_restorable=$(json_field_bool "$ofull" foreign_restorable)
      other_same_sel=$(json_field_bool "$ofull" same_selector)
      other_same_pogo=$(json_field_bool "$ofull" same_pogo)
      if [ "$other_wrapped" = "true" ] && [ "$other_same_sel" = "true" ] && [ "$other_same_pogo" = "true" ]; then
        other_same_core=true
      fi
      other_gen=$(json_field_str "$ofull" generation)
      other_rel=$(json_field_str "$ofull" boot_kernel_release)
      other_stock_sha=$(json_field_str "$ofull" stock_sha256)
      other_target=$(json_field_num "$ofull" target)
      other_hidden=$(json_field_num "$ofull" hidden_mask)
      other_usb_charger=$(json_field_bool "$ofull" usb_charger_mode)
      other_timeout_seconds=$(json_timeout_seconds "$ofull")
      other_menu_theme=$(json_menu_theme "$ofull")
    fi
  fi

  # 3. Synthesize OTA state
  ota_signal=$(detect_ab_ota_signal)
  ota_state="none"
  ota_target_slot=""
  can_patch_inactive=false
  inactive_prepared=false
  inactive_synced=false

  if [ "$other_wrapped" = true ] && [ -n "$other_stock_sha" ]; then
    prepared=$(cat "$INACTIVE_STATE" 2>/dev/null || true)
    if [ "$(json_field_str "$prepared" source_slot)" = "$slot" ] &&
       [ "$(json_field_str "$prepared" slot)" = "$other_slot" ] &&
       [ "$(json_field_str "$prepared" stock_sha256)" = "$other_stock_sha" ]; then
      inactive_prepared=true
    fi
    if [ "$other_same_core" = true ] &&
       [ -n "$gen" ] && [ "$other_gen" = "$gen" ] &&
       [ -n "$chosen" ] && [ "$other_target" = "$chosen" ] && [ "$other_hidden" = "$hidden_mask" ] &&
       [ "$other_usb_charger" = "$usb_charger" ] &&
       [ "$other_timeout_seconds" = "$timeout_seconds" ] &&
       [ "$other_menu_theme" = "$menu_theme" ]; then
      inactive_synced=true
    fi
  fi

  if [ "$other_valid" = "true" ] && { [ "$other_foreign" = "false" ] || [ "$other_foreign_restorable" = "true" ]; }; then
    [ "$ota_signal" = "in_progress" ] || can_patch_inactive=true
  fi

  if [ "$ota_signal" = "in_progress" ]; then
    ota_state="ota_in_progress"; ota_target_slot="$other_slot"
  elif [ "$foreign" = "true" ] && [ "$foreign_restorable" = "false" ]; then
    ota_state="foreign_blocked"
  elif [ "$kmatch" = "false" ]; then
    ota_state="active_kernel_mismatch"
  elif [ "$foreign" = "true" ] && [ "$foreign_restorable" = "true" ]; then
    ota_state="migrate_multiboot"; ota_target_slot="$slot"
  elif [ "$wrapped" = "false" ]; then
    if [ -f "$INSTALL_STATE" ]; then
      ota_state="post_reboot_ota"; ota_target_slot="$slot"
    else
      ota_state="not_installed"; ota_target_slot="$slot"
    fi
  elif [ "$inactive_prepared" = true ] || [ "$ota_signal" = "pending_reboot" ]; then
    if [ "$inactive_synced" = true ]; then
      ota_state="pre_reboot_ota_patched"
    elif [ "$other_wrapped" = true ]; then
      ota_state="pre_reboot_ota_stale"
    else
      ota_state="pre_reboot_ota"
    fi
    ota_target_slot="$other_slot"
  elif [ "$other_valid" = "true" ] && [ "$other_wrapped" = "false" ] && [ "$other_foreign" = "false" ] &&
       [ -n "$other_stock_sha" ] && [ -n "$active_stock_sha" ] && [ "$other_stock_sha" != "$active_stock_sha" ]; then
    seen_file="$STATE_DIR/seen-inactive-sha.txt"
    cur_sig="${other_slot}:${other_stock_sha}"
    prev_sig=$(cat "$seen_file" 2>/dev/null || echo "")
    case "$prev_sig" in
      "${other_slot}:"*)
        if [ "$prev_sig" != "$cur_sig" ]; then
          ota_state="pre_reboot_ota_candidate"; ota_target_slot="$other_slot"
        fi ;;
      *) printf '%s\n' "$cur_sig" > "$seen_file" 2>/dev/null || true ;;
    esac
  fi

  needs_ota=false
  case "$ota_state" in
    post_reboot_ota|pre_reboot_ota|pre_reboot_ota_candidate|pre_reboot_ota_stale) needs_ota=true ;;
  esac

  if [ "$wrapped" = "true" ]; then
    cfg_json="[]"
  else
    cfg_json=$(emit_config_entries_json)
  fi

  qs_json=$(printf '{"operation":"quick-status","partial":false,"needs_deep_check":false,"boot_id":"%s","format":"PIANO-MULTIv2","wrapped":%s,"foreign_wrapper":%s,"foreign_restorable":%s,"legacy_format":"%s","entry_count":%s,"max_entries":6,"hidden_mask":%s,"usb_charger_mode":%s,"timeout_seconds":%s,"menu_theme":"%s","same_core":%s,"same_entries":%s,"same_selector":%s,"same_pogo":%s,"kernel_matches_running":%s,"needs_ota_update":%s,"ota_signal":"%s","ota_state":"%s","ota_target_slot":"%s","boot_used_bytes":%s,"boot_free_bytes":%s,"boot_max_bytes":%s,"boot_kernel_release":"%s","running_kernel_release":"%s","slot":"%s","other_slot":"%s","other_present":%s,"other_valid":%s,"other_wrapped":%s,"other_same_core":%s,"other_kernel_release":"%s","other_stock_sha256":"%s","can_patch_inactive":%s,"target":%s,"target_name":"%s","sequence":%s,"generation":"%s","selector_sha256":"%s","unlocked":%s,"module_version":"%s","entries":%s,"config_entries":%s}' \
    "$boot_id" "$wrapped" "$foreign" "$foreign_restorable" "$(json_escape "$legacy_fmt")" \
    "${entry_count:-0}" "${hidden_mask:-0}" "$usb_charger" "$timeout_seconds" "$menu_theme" \
    "$same_core" "$same_entries" "$same_selector" "$same_pogo" "$kmatch" "$needs_ota" \
    "$ota_signal" "$ota_state" "$ota_target_slot" \
    "${boot_used:-0}" "${boot_free:-0}" "${boot_max:-100663296}" \
    "$(json_escape "$boot_rel")" "$(json_escape "$run_rel")" \
    "$slot" "$other_slot" "$other_present" "$other_valid" "$other_wrapped" "$other_same_core" \
    "$(json_escape "$other_rel")" "$other_stock_sha" "$can_patch_inactive" \
    "${chosen:-0}" "${tname:-none}" "${seq:-0}" "$gen" "$active_sel_sha" "$unlocked" "$mod_ver" \
    "$entries_arr" "$cfg_json")
  ( printf '%s\n' "$qs_json" > "$LAST_CHECK.tmp.$$" && mv -f "$LAST_CHECK.tmp.$$" "$LAST_CHECK" ) 2>/dev/null || true
  printf '%s\n' "$qs_json"
}

piano_browse_dir() {
  raw_dir="${1:-/sdcard/Download}"
  case "$raw_dir" in
    /storage/emulated/0) raw_dir="/sdcard" ;;
    /storage/emulated/0/*) raw_dir="/sdcard/${raw_dir#/storage/emulated/0/}" ;;
  esac
  while [ "${#raw_dir}" -gt 7 ] && [ "${raw_dir%/}" != "$raw_dir" ]; do
    raw_dir="${raw_dir%/}"
  done
  case "$raw_dir" in
    /sdcard|/sdcard/*) ;;
    *) raw_dir="/sdcard/Download" ;;
  esac
  case "$raw_dir" in
    *..*|*\"*|*\'*|*\;*|*\|*|*\&*|*\$*|*\`*) raw_dir="/sdcard/Download" ;;
  esac
  if [ ! -d "$raw_dir" ]; then
    raw_dir="/sdcard/Download"
    [ -d "$raw_dir" ] || raw_dir="/sdcard"
  fi
  parent=""
  if [ "$raw_dir" != "/sdcard" ]; then
    parent="${raw_dir%/*}"
    [ -n "$parent" ] || parent="/sdcard"
  fi
  printf '{"operation":"browse-dir","path":"%s","parent":"%s","dirs":[' \
    "$(json_escape "$raw_dir")" "$(json_escape "$parent")"
  first=1
  for d in "$raw_dir"/*; do
    [ -d "$d" ] || continue
    bn=$(basename "$d")
    case "$bn" in Android|LOST.DIR) continue ;; esac
    [ "$first" = 1 ] || printf ','
    first=0
    printf '{"name":"%s","path":"%s"}' "$(json_escape "$bn")" "$(json_escape "$d")"
  done
  printf '],"files":['
  first=1
  for f in "$raw_dir"/*; do
    [ -f "$f" ] || continue
    case "$f" in
      *.uefi|*.UEFI|*.img|*.IMG|*.bin|*.BIN|*.fd|*.FD) ;;
      *) continue ;;
    esac
    sz=$(stat -c %s "$f" 2>/dev/null || echo 0)
    [ "$sz" -ge 4096 ] && [ "$sz" -le 134217728 ] || continue
    bn=$(basename "$f")
    [ "$first" = 1 ] || printf ','
    first=0
    printf '{"name":"%s","path":"%s","bytes":%s}' "$(json_escape "$bn")" "$(json_escape "$f")" "$sz"
  done
  printf ']}\n'
}

validate_user_path() {
  p="$1"
  case "$p" in
    /sdcard/*|/storage/emulated/0/*|/data/adb/piano-multiboot/*) ;;
    *) echo "為確保安全，只能從 /sdcard/、/storage/emulated/0/ 或 /data/adb/piano-multiboot/ 讀取 UEFI 或子系統映像檔。" >&2; exit 2 ;;
  esac
  case "$p" in
    *..*|*\"*|*\'*|*\;*|*\|*|*\&*|*\$*|*\`*) echo "路徑含有不允許的字元。" >&2; exit 2 ;;
  esac
  [ -f "$p" ] || { echo "找不到檔案「$p」。" >&2; exit 2; }
}

count_config_entries() {
  _c=0
  while IFS= read -r _ln || [ -n "$_ln" ]; do
    case "$_ln" in ''|'#'*) continue ;; esac
    _c=$((_c + 1))
  done < "$ENTRIES_CONF"
  echo "$_c"
}

get_config_line_by_idx() {
  _want="$1"
  _c=0
  while IFS= read -r _ln || [ -n "$_ln" ]; do
    case "$_ln" in ''|'#'*) continue ;; esac
    _c=$((_c + 1))
    if [ "$_c" = "$_want" ]; then
      printf '%s\n' "$_ln"
      return 0
    fi
  done < "$ENTRIES_CONF"
  return 1
}

validate_entry_name_shell() {
  _raw="$1"
  _trimmed=$(printf '%s' "$_raw" | sed 's/^ *//; s/ *$//; s/  */ /g')
  [ -n "$_trimmed" ] || { echo "請輸入項目名稱。" >&2; return 1; }
  _upper=$(printf '%s' "$_trimmed" | tr 'a-z' 'A-Z')
  _bad=$(printf '%s' "$_upper" | tr -d 'A-Z0-9 _.+-')
  if [ -n "$_bad" ]; then
    echo "項目名稱只能使用英文字母、數字、空格及 - _ . +，因為開機選單只內建 ASCII 向量字型。" >&2
    return 1
  fi
  _alnum=$(printf '%s' "$_upper" | tr -cd 'A-Z0-9')
  if [ -z "$_alnum" ]; then
    echo "項目名稱至少須包含一個英文字母或數字。" >&2
    return 1
  fi
  if [ "${#_upper}" -gt 15 ]; then
    echo "項目名稱不能超過 15 個字元。" >&2
    return 1
  fi
  if [ "$_upper" = "ANDROID" ]; then
    echo "ANDROID 是預設 Android 系統的保留名稱，請使用其他名稱。" >&2
    return 1
  fi
  printf '%s' "$_upper"
  return 0
}

entry_name_exists() {
  _want="$1"
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    _u=$(printf '%s' "$_nm" | tr 'a-z' 'A-Z')
    [ "$_u" = "$_want" ] && return 0
  done < "$ENTRIES_CONF"
  return 1
}

boot_is_wrapped() {
  "$request" status --device "$bootdev" >/dev/null 2>&1
}

get_live_entry_json() {
  _linfo=$("$request" status --device "$bootdev" 2>/dev/null) || return 1
  printf '%s' "$_linfo" | sed -n "s/.*\({\"id\":$1,[^}]*}\).*/\1/p" | head -n 1
}

live_entry_name_exists() {
  _linfo=$("$request" status --device "$bootdev" 2>/dev/null) || return 1
  printf '%s' "$_linfo" | grep -qi "\"name\":\"$1\""
}

emit_staged_result() {
  _op="$1"
  printf '{"operation":"%s","staged_only":true,"wrapped":false,"config_entries":%s}\n' \
    "$(json_escape "$_op")" "$(emit_config_entries_json)"
}

emit_boot_op_result() {
  _raw=$(printf '%s' "$1" | tr -d '\r\n')
  _body=$(printf '%s' "$_raw" | sed 's/}$//')
  printf '%s,"config_entries":%s}\n' \
    "$_body" "$(emit_config_entries_json)"
}

do_add_entry() {
  src="$1"; opt_name="${2:-}"; opt_icon="${3:-}"; opt_accent="${4:-}"; opt_dw="${5:-1}"; opt_sec="${6:-3}"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "準備從「$src」新增作業系統或 UEFI 項目"
    piano_check_unlocked
    live_info=$("$request" status --device "$bootdev" 2>/dev/null) || { op_log -1 "無法讀取目前的 BOOT"; exit 1; }
    live_cnt=$(json_field_num "$live_info" entry_count)
    [ "${live_cnt:-0}" -lt 6 ] || { op_log -1 "已達 6 個項目的上限"; echo "最多可加入 6 個開機項目（Android 和 5 個 UEFI 或作業系統），請先移除一個項目。" >&2; exit 2; }
  else
    cur_n=$(count_config_entries)
    [ "$cur_n" -lt 5 ] || { echo "最多可加入 6 個開機項目（Android 和 5 個 UEFI 或作業系統），請先移除一個項目。" >&2; exit 2; }
  fi

  tmp_conf="$STATE_DIR/entries.tmp.$$"
  tmp_uefi=""
  trap 'rm -f "$tmp_conf" "$tmp_uefi"' EXIT

  validate_user_path "$src"
  if [ -n "$opt_name" ]; then
    opt_name=$(validate_entry_name_shell "$opt_name") || { [ "$is_live" != "true" ] || op_log -1 "項目名稱無效"; exit 2; }
    if [ "$is_live" = "true" ]; then
      if live_entry_name_exists "$opt_name"; then
        op_log -1 "項目名稱「$opt_name」重複"
        echo "已有名為「$opt_name」的項目，請使用其他名稱。" >&2
        exit 2
      fi
    else
      if entry_name_exists "$opt_name"; then
        echo "已有名為「$opt_name」的項目，請使用其他名稱。" >&2
        exit 2
      fi
    fi
  fi
  src_base=$(basename "$src")
  dw=1; [ "$opt_dw" != "0" ] || dw=0
  new_key="custom-$(date +%s)"
  tmp_uefi="$ENTRIES_DIR/$new_key.tmp.$$"
  final_uefi="$ENTRIES_DIR/$new_key.uefi"

  name_a=""; [ -z "$opt_name" ] || name_a="--name"
  icon_a=""; [ -z "$opt_icon" ] || icon_a="--icon"
  acc_a="";  [ -z "$opt_accent" ] || acc_a="--accent"

  [ "$is_live" != "true" ] || op_log 10 "正在匯入並封裝「$src_base」"
  # shellcheck disable=SC2086
  imp=$("$repack" import-uefi --file "$src" --payload-dir "$payload" \
    ${name_a:+$name_a "$opt_name"} ${icon_a:+$icon_a "$opt_icon"} ${acc_a:+$acc_a "$opt_accent"} \
    --direct-windows "$dw" --windows-menu-seconds "$opt_sec" --output "$tmp_uefi")

  f_name=$(json_field_str "$imp" name)
  f_icon=$(json_field_str "$imp" icon)
  f_acc=$(json_field_str "$imp" accent | tr -d '#' | tr 'a-f' 'A-F')
  [ -n "$f_name" ] || f_name="UEFI"
  [ -n "$f_icon" ] || f_icon="uefi"
  [ -n "$f_acc" ]  || f_acc="A855F7"

  if [ "$is_live" = "true" ]; then
    if live_entry_name_exists "$f_name"; then
      op_log -1 "項目名稱「$f_name」重複"
      echo "已有名為「$f_name」的項目，請使用其他名稱。" >&2
      exit 2
    fi
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
      --entries-from-boot "$bootdev" --append-entry "$f_name|$f_icon|$f_acc|$tmp_uefi" \
      --require-running-kernel --execute)
    rm -f "$tmp_uefi"
    printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
    rm -f "$LAST_CHECK" 2>/dev/null || true
    sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
    op_log 99 "已新增項目「$f_name」（$src_base）並更新 BOOT"
    emit_boot_op_result "$out"
  else
    if entry_name_exists "$f_name"; then
      echo "已有名為「$f_name」的項目，請使用其他名稱。" >&2
      exit 2
    fi
    cp -f "$ENTRIES_CONF" "$tmp_conf"
    printf '%s|%s|%s|%s|%s\n' "$new_key" "$f_name" "$f_icon" "$f_acc" "$final_uefi" >> "$tmp_conf"
    mv -f "$tmp_uefi" "$final_uefi"
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    printf '%s\n' "$src_base" > "$ENTRIES_DIR/$new_key.label"
    rm -f "$BACKUP_GEN_FILE" 2>/dev/null || true
    emit_staged_result "add-entry"
  fi
}

do_upgrade_entry() {
  idx="$1"; fp="$2"; opt_dw="${3:-1}"; opt_sec="${4:-3}"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "準備升級項目 #$idx"
    piano_check_unlocked
  fi
  case "$idx" in [1-5]) ;; *) op_log -1 "項目編號無效"; echo "項目編號須為 1 至 5。編號 0 保留給使用原廠核心的 Android 系統。" >&2; exit 2 ;; esac
  validate_user_path "$fp"

  if [ "$is_live" = "true" ]; then
    ej=$(get_live_entry_json "$idx") || { op_log -1 "找不到項目 #$idx"; echo "找不到項目 #$idx" >&2; exit 2; }
    [ -n "$ej" ] || { op_log -1 "找不到項目 #$idx"; echo "找不到項目 #$idx" >&2; exit 2; }
    ekey="live-$idx"
    ename=$(json_field_str "$ej" name)
    eicon=$(json_field_str "$ej" icon)
    eacc=$(json_field_str "$ej" accent | tr -d '#' | tr 'a-f' 'A-F')
  else
    line=$(get_config_line_by_idx "$idx") || { echo "找不到項目 #$idx" >&2; exit 2; }
    ekey=$(printf '%s' "$line" | cut -d'|' -f1)
    ename=$(printf '%s' "$line" | cut -d'|' -f2)
    eicon=$(printf '%s' "$line" | cut -d'|' -f3)
    eacc=$(printf '%s' "$line" | cut -d'|' -f4)
  fi

  src_base=$(basename "$fp")
  [ "$is_live" != "true" ] || op_log 10 "正在匯入新映像檔「$src_base」以取代「$ename」"
  dw=1; [ "$opt_dw" != "0" ] || dw=0
  tmp_uefi="$ENTRIES_DIR/$ekey.tmp.$$"
  final_uefi="$ENTRIES_DIR/$ekey.uefi"
  tmp_conf="$STATE_DIR/entries.tmp.$$"
  trap 'rm -f "$tmp_uefi" "$tmp_conf"' EXIT

  # shellcheck disable=SC2086
  imp=$("$repack" import-uefi --file "$fp" --payload-dir "$payload" \
    --name "$ename" --icon "$eicon" --accent "$eacc" --direct-windows "$dw" --windows-menu-seconds "$opt_sec" \
    --output "$tmp_uefi")

  if [ "$is_live" = "true" ]; then
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
      --entries-from-boot "$bootdev" --replace-entry-id "$idx" --replace-entry "$ename|$eicon|$eacc|$tmp_uefi" \
      --require-running-kernel --execute)
    rm -f "$tmp_uefi"
    printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
    rm -f "$LAST_CHECK" 2>/dev/null || true
    sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
    op_log 99 "項目「$ename」已升級（$src_base）"
    emit_boot_op_result "$out"
  else
    : > "$tmp_conf"
    _c=0
    while IFS= read -r _ln || [ -n "$_ln" ]; do
      case "$_ln" in ''|'#'*) printf '%s\n' "$_ln" >> "$tmp_conf"; continue ;; esac
      _c=$((_c + 1))
      if [ "$_c" = "$idx" ]; then
        printf '%s|%s|%s|%s|%s\n' "$ekey" "$ename" "$eicon" "$eacc" "$final_uefi" >> "$tmp_conf"
      else
        printf '%s\n' "$_ln" >> "$tmp_conf"
      fi
    done < "$ENTRIES_CONF"
    mv -f "$tmp_uefi" "$final_uefi"
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    printf '%s\n' "$src_base" > "$ENTRIES_DIR/$ekey.label"
    rm -f "$BACKUP_GEN_FILE" 2>/dev/null || true
    gc_orphan_entry_files
    emit_staged_result "upgrade-entry"
  fi
}

config_entry_path() {
  _conf_path=$(printf '%s' "$1" | cut -d'|' -f5)
  case "$_conf_path" in
    /*) printf '%s\n' "$_conf_path" ;;
    ?*) printf '%s/%s\n' "$payload" "$_conf_path" ;;
    *) return 1 ;;
  esac
}

do_windows_direct_info() {
  case "$1" in [1-5]) ;; *) echo "項目編號無效" >&2; exit 2 ;; esac
  if boot_is_wrapped; then
    exec "$repack" windows-direct-info --device "$bootdev" --entry-id "$1"
  fi
  line=$(get_config_line_by_idx "$1")
  cf=$(config_entry_path "$line")
  exec "$repack" inspect-uefi --file "$cf"
}

do_windows_direct_entry() {
  idx="$1"; dw="$2"; sec="$3"
  case "$idx" in [1-5]) ;; *) echo "項目編號無效" >&2; exit 2 ;; esac
  live=false
  if boot_is_wrapped; then
    live=true
    op_log_init "正在設定 AuxiliaryOS 項目 #$idx 的 Windows 直接啟動選項"
    piano_check_unlocked
  fi
  tmp_uefi="$ENTRIES_DIR/windows-direct.tmp.$$"
  tmp_conf="$STATE_DIR/entries.tmp.$$"
  trap 'rm -f "$tmp_uefi" "$tmp_conf"' EXIT
  if [ "$live" = true ]; then
    out=$("$repack" windows-direct --device "$bootdev" --entry-id "$idx" \
      --direct-windows "$dw" --windows-menu-seconds "$sec" \
      --require-running-kernel --execute)
    printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
    rm -f "$LAST_CHECK" 2>/dev/null || true
    sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
    tagged=$(printf '%s' "$out" | sed 's/}$/,"config_synced":true}/')
    emit_boot_op_result "$tagged"
  else
    line=$(get_config_line_by_idx "$idx" || true)
    cf=$(config_entry_path "$line" || true)
    [ -f "$cf" ] || { echo "找不到項目 #$idx" >&2; exit 2; }
    info=$("$repack" inspect-uefi --file "$cf")
    [ "$(json_field_str "$info" kind)" = auxos ] || { echo "此項目不屬於 AuxiliaryOS" >&2; exit 2; }
    "$repack" import-uefi --file "$cf" --direct-windows "$dw" --windows-menu-seconds "$sec" \
      --output "$tmp_uefi" >/dev/null
    key=$(printf '%s' "$line" | cut -d'|' -f1)
    final="$ENTRIES_DIR/$key.uefi"
    n=0
    : > "$tmp_conf"
    while IFS= read -r row || [ -n "$row" ]; do
      case "$row" in ''|'#'*) printf '%s\n' "$row" >> "$tmp_conf"; continue ;; esac
      n=$((n + 1))
      if [ "$n" = "$idx" ]; then
        printf '%s|%s\n' "$(printf '%s' "$row" | cut -d'|' -f1-4)" "$final" >> "$tmp_conf"
      else
        printf '%s\n' "$row" >> "$tmp_conf"
      fi
    done < "$ENTRIES_CONF"
    if [ "$cf" != "$final" ] && [ ! -f "$ENTRIES_DIR/$key.label" ]; then
      printf '%s\n' "$(basename "$cf")" > "$ENTRIES_DIR/$key.label"
    fi
    mv -f "$tmp_uefi" "$final"
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    rm -f "$BACKUP_GEN_FILE" 2>/dev/null || true
    gc_orphan_entry_files
    emit_staged_result "windows-direct-entry"
  fi
}

do_remove_entry() {
  idx="$1"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "準備移除項目 #$idx 並釋出 BOOT 空間"
    piano_check_unlocked
  fi
  case "$idx" in [1-5]) ;; *) op_log -1 "只能移除編號 1 至 5 的項目"; echo "只能移除編號 1 至 5 的項目，無法移除 Android（編號 0）。" >&2; exit 2 ;; esac

  if [ "$is_live" = "true" ]; then
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
      --entries-from-boot "$bootdev" --remove-entry-id "$idx" --require-running-kernel --execute)
    printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
    rm -f "$LAST_CHECK" 2>/dev/null || true
    sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
    op_log 99 "已移除項目 #$idx 並釋出 BOOT 空間"
    emit_boot_op_result "$out"
  else
    line=$(get_config_line_by_idx "$idx") || { echo "找不到項目 #$idx" >&2; exit 2; }
    ekey=$(printf '%s' "$line" | cut -d'|' -f1)
    epath=$(printf '%s' "$line" | cut -d'|' -f5)
    tmp_conf="$STATE_DIR/entries.tmp.$$"
    trap 'rm -f "$tmp_conf"' EXIT
    : > "$tmp_conf"
    _c=0
    while IFS= read -r _ln || [ -n "$_ln" ]; do
      case "$_ln" in ''|'#'*) printf '%s\n' "$_ln" >> "$tmp_conf"; continue ;; esac
      _c=$((_c + 1))
      [ "$_c" = "$idx" ] || printf '%s\n' "$_ln" >> "$tmp_conf"
    done < "$ENTRIES_CONF"
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    case "$epath" in
      "$ENTRIES_DIR"/*) rm -f "$epath" "$ENTRIES_DIR/$ekey.label" ;;
    esac
    rm -f "$BACKUP_GEN_FILE" 2>/dev/null || true
    gc_orphan_entry_files
    emit_staged_result "remove-entry"
  fi
}

do_auto_upgrade_on_install() {
  old_pay_dir="${1:-}"
  st=$("$repack" status --device "$bootdev" --payload-dir "$payload" 2>/dev/null) || {
    printf 'skip:status_failed\n'; return 0
  }
  [ "$(json_field_bool "$st" wrapped)" = true ] || {
    printf 'skip:not_wrapped\n'; return 0
  }
  boot_gen=$(json_field_str "$st" generation)
  boot_stock=$(json_field_str "$st" stock_sha256)
  boot_sel=$(json_field_str "$st" selector_sha256)
  sync_backup_from_boot "$boot_gen" 2>/dev/null || true

  if [ "$(json_field_bool "$st" same_selector)" = true ] &&
     [ "$(json_field_bool "$st" same_pogo)" = true ]; then
    printf 'skip:up_to_date\n'; return 0
  fi
  [ "$(json_field_bool "$st" kernel_matches_running)" = true ] || {
    printf 'skip:kernel_mismatch\n'; return 0
  }
  piano_is_unlocked || {
    printf 'skip:locked\n'; return 0
  }
  [ "$(detect_ab_ota_signal)" != "in_progress" ] || {
    printf 'skip:ota_in_progress\n'; return 0
  }

  # Ownership check: only auto-refresh BOOT when the current BOOT matches the
  # module's last recorded install-state (never overwrite external/PC-flashed BOOT).
  owned=false
  if [ -f "$INSTALL_STATE" ]; then
    prev_state=$(cat "$INSTALL_STATE" 2>/dev/null || true)
    st_gen=$(json_field_str "$prev_state" generation)
    st_stock=$(json_field_str "$prev_state" stock_sha256)
    st_sel=$(json_field_str "$prev_state" selector_sha256)
    if [ -n "$st_gen" ] && [ -n "$st_stock" ] &&
       [ "$boot_gen" = "$st_gen" ] && [ "$boot_stock" = "$st_stock" ]; then
      if [ -n "$st_sel" ]; then
        [ "$boot_sel" = "$st_sel" ] && owned=true
      else
        # One-time bridge from legacy v2.0.0 install-state.json (without selector_sha256):
        # if the replaced module's policy.json has a different selector than the new one,
        # require the active BOOT to match that replaced module's selector.
        old_pol_sel=""
        new_pol_sel=""
        [ -n "$old_pay_dir" ] && [ -f "$old_pay_dir/policy.json" ] && \
          old_pol_sel=$(json_field_str "$(cat "$old_pay_dir/policy.json" 2>/dev/null || true)" selector_sha256)
        [ -f "$payload/policy.json" ] && \
          new_pol_sel=$(json_field_str "$(cat "$payload/policy.json" 2>/dev/null || true)" selector_sha256)
        if [ -n "$old_pol_sel" ] && [ -n "$new_pol_sel" ] && [ "$old_pol_sel" != "$new_pol_sel" ]; then
          [ "$boot_sel" = "$old_pol_sel" ] && owned=true
        else
          owned=true
        fi
      fi
    fi
  fi
  [ "$owned" = true ] || {
    printf 'skip:external_boot\n'; return 0
  }

  out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
    --entries-from-boot "$bootdev" --require-running-kernel --execute 2>/dev/null) || {
    printf 'skip:write_failed\n'; return 0
  }
  printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
  rm -f "$LAST_CHECK" 2>/dev/null || true
  sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
  if [ -f "$INACTIVE_STATE" ]; then
    printf 'updated:inactive_stale\n'
  else
    printf 'updated:ok\n'
  fi
  return 0
}

main() {
case "$operation" in
  restore|restore-inactive|auto-upgrade-on-install) piano_ensure_entries_conf "$STATE_DIR" 2>/dev/null || true ;;
  *) piano_ensure_entries_conf "$STATE_DIR" ;;
esac

case "$operation" in
  fast-status)
    piano_fast_status
    ;;
  quick-status)
    piano_quick_status
    ;;
  status)
    run_repack_status "$bootdev"
    ;;
  summary)
    info=$(piano_quick_status)
    ota_st=$(json_field_str "$info" ota_state)
    ec=$(json_field_num "$info" entry_count)
    tname=$(json_field_str "$info" target_name)
    echo "Piano 多系統引導"
    echo "目前使用的槽位 $slot ｜ 備用槽位 $other_slot ｜ 已載入的開機項目 ${ec:-0}/6"
    case "$ota_st" in
      pre_reboot_ota|pre_reboot_ota_candidate)
        echo "OTA 已將新版原廠 BOOT 寫入備用槽位（$other_slot），可在重新啟動前開啟 WebUI 預先安裝多系統引導。" ;;
      pre_reboot_ota_patched)
        echo "已在備用槽位（$other_slot）預先安裝多系統引導。" ;;
      pre_reboot_ota_stale)
        echo "備用槽位（$other_slot）的引導元件、項目或啟動設定與目前槽位不一致。" ;;
      post_reboot_ota)
        echo "OTA 更新後，目前槽位（$slot）使用原廠 BOOT，核心驗證相符。可開啟 WebUI 恢復多系統引導。" ;;
      not_installed)
        echo "目前使用原廠 BOOT，尚未安裝多系統引導。請開啟 WebUI，匯入系統映像檔後再安裝。" ;;
      migrate_multiboot)
        echo "偵測到可移轉的 SunUEFI 整合式引導。可開啟 WebUI 升級多系統引導並保留原有項目。" ;;
      *)
        if [ "$tname" = "menu" ] || [ -z "$tname" ]; then
          echo "開機時會顯示多系統選單。按住音量鍵可顯示所有項目。"
        else
          echo "開機時會直接進入 $tname。按住音量鍵可顯示完整選單。"
        fi ;;
    esac
    ;;
  switch|switch-reboot)
    [ -n "$arg1" ] || { echo "請指定啟動目標。" >&2; exit 2; }
    op_log_init "正在將啟動目標「$arg1」寫入 $bootdev"
    res=$("$request" set --device "$bootdev" --target "$arg1")
    if [ "$operation" = "switch-reboot" ]; then
      op_log 99 "已儲存啟動方式，裝置將於 1 秒後自動重新啟動…"
      (sleep 1; /system/bin/reboot) 9>&- >/dev/null 2>&1 </dev/null &
      printf '{"operation":"switch-reboot","target":"%s","rebooting":true}\n' "$(json_escape "$arg1")"
    else
      op_log 99 "已儲存啟動方式"
      printf '%s\n' "$res"
    fi
    ;;
  set-hidden)
    case "$arg1" in [1-5]) ;; *) echo "只能顯示或隱藏編號 1 至 5 的項目，無法隱藏 Android（編號 0）。" >&2; exit 2 ;; esac
    if [ "$arg2" = "1" ] || [ "$arg2" = "true" ]; then
      op_log_init "正在隱藏選單項目 #$arg1（只修改 4 KiB 的請求頁面）"
      out=$("$request" set --device "$bootdev" --hide "$arg1")
    else
      op_log_init "正在重新顯示選單項目 #$arg1（只修改 4 KiB 的請求頁面）"
      out=$("$request" set --device "$bootdev" --show "$arg1")
    fi
    op_log 99 "已更新選單項目的顯示設定"
    printf '%s\n' "$out"
    ;;
  set-timeout|set-theme)
    if [ "$operation" = set-theme ]; then
      valid_menu_theme "$arg1" || { echo "開機主題只能選擇 refind 或 dark。" >&2; exit 2; }
      menu_option=--theme
      menu_label="開機主題"
    else
      valid_timeout_seconds "$arg1" || { echo "倒數時間須為 1 至 60 秒，請輸入整數。" >&2; exit 2; }
      menu_option=--timeout
      menu_label="自動開機倒數計時"
    fi
    piano_check_unlocked
    st_chk=$("$request" status --device "$bootdev" --payload-dir "$payload" 2>/dev/null || true)
    generation=$(json_field_str "$st_chk" generation)
    if [ "$(json_field_bool "$st_chk" wrapped)" != true ] ||
       [ "$(json_field_bool "$st_chk" same_selector)" != true ] ||
       [ "${#generation}" -ne 32 ]; then
      echo "請先同步目前槽位的引導元件，再設定${menu_label}。" >&2
      exit 1
    fi
    op_log_init "正在將${menu_label}設為 $arg1"
    out=$("$request" set --device "$bootdev" --expect-generation "$generation" "$menu_option" "$arg1")
    rm -f "$LAST_CHECK" 2>/dev/null || true
    op_log 99 "${menu_label}已更新"
    printf '%s\n' "$out"
    ;;
  set-usb-charger)
    if [ "$arg1" = "1" ] || [ "$arg1" = "true" ]; then
      st_chk=$("$request" status --device "$bootdev" --payload-dir "$payload" 2>/dev/null || true)
      if [ "$(json_field_bool "$st_chk" wrapped)" != true ] ||
         [ "$(json_field_bool "$st_chk" same_selector)" != true ]; then
        echo "目前槽位的引導元件（selector.bin）與模組不一致。請先同步引導元件，再啟用關機充電模式。" >&2
        exit 1
      fi
      op_log_init "正在啟用關機充電模式（只修改 4 KiB 的請求頁面）"
      out=$("$request" set --device "$bootdev" --usb-charger 1)
    elif [ "$arg1" = "0" ] || [ "$arg1" = "false" ]; then
      op_log_init "正在停用關機充電模式（只修改 4 KiB 的請求頁面）"
      out=$("$request" set --device "$bootdev" --usb-charger 0)
    else
      echo "參數無效，請輸入 0 或 1。" >&2; exit 2
    fi
    op_log 99 "已更新關機充電模式"
    printf '%s\n' "$out"
    ;;
  auto-upgrade-on-install)
    do_auto_upgrade_on_install "$arg1"
    ;;
  inspect-uefi)
    validate_user_path "$arg1"
    exec "$repack" inspect-uefi --file "$arg1"
    ;;
  add-entry)
    do_add_entry "$arg1" "$arg2" "$arg3" "$arg4" "$arg5" "$arg6"
    ;;
  upgrade-entry)
    do_upgrade_entry "$arg1" "$arg2" "$arg3" "$arg4"
    ;;
  windows-direct-info)
    do_windows_direct_info "$arg1"
    ;;
  windows-direct-entry)
    do_windows_direct_entry "$arg1" "$arg2" "$arg3"
    ;;
  remove-entry)
    do_remove_entry "$arg1"
    ;;
  reinstall)
    op_log_init "正在為目前槽位（$slot）安裝或同步多系統引導"
    piano_check_unlocked
    if boot_is_wrapped; then
      out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
        --entries-from-boot "$bootdev" --require-running-kernel --execute)
    else
      prune_missing_entry_paths 2>/dev/null || true
      out=$("$repack" install --device "$bootdev" --payload-dir "$payload" \
        --entries-file "$ENTRIES_CONF" --require-running-kernel --execute)
    fi
    printf '%s\n' "$out" > "$INSTALL_STATE" 2>/dev/null || true
    rm -f "$LAST_CHECK" 2>/dev/null || true
    sync_backup_from_boot "$(json_field_str "$out" generation)" 2>/dev/null || true
    op_log 99 "目前槽位（$slot）的多系統引導已寫入並通過驗證"
    emit_boot_op_result "$out"
    ;;
  install-inactive)
    op_log_init "正在為備用槽位（$other_slot）預先安裝多系統引導"
    piano_check_unlocked
    [ -b "$other_bootdev" ] || { [ -n "${PIANO_BOOT_DIR:-}" ] && [ -f "$other_bootdev" ]; } || { op_log -1 "找不到備用槽位「$other_bootdev」"; echo "找不到備用槽位的區塊裝置「$other_bootdev」。" >&2; exit 1; }
    sig=$(detect_ab_ota_signal)
    [ "$sig" != "in_progress" ] || { op_log -1 "OTA 正在背景寫入更新"; echo "OTA 正在將更新寫入備用槽位。請等系統提示重新啟動時再試一次。" >&2; exit 1; }
    tgt=menu
    hmask=0
    uchg=0
    timeout_seconds=5
    menu_theme=refind
    if boot_is_wrapped; then
      active_info=$("$request" status --device "$bootdev" 2>/dev/null) || {
        echo "無法讀取目前槽位的啟動目標與項目隱藏設定。" >&2
        exit 1
      }
      current_target=$(json_field_num "$active_info" target)
      hmask=$(json_field_num "$active_info" hidden_mask)
      [ "$(json_field_bool "$active_info" usb_charger_mode)" = true ] && uchg=1
      timeout_seconds=$(json_timeout_seconds "$active_info")
      menu_theme=$(json_menu_theme "$active_info")
      [ -n "$current_target" ] && [ -n "$hmask" ] || {
        echo "無法讀取目前槽位的啟動目標與項目隱藏設定。" >&2
        exit 1
      }
      if [ "$current_target" -ge 1 ]; then
        tgt="entry:$((current_target - 1))"
      fi
      out=$("$repack" install --device "$other_bootdev" --payload-dir "$payload" \
        --entries-from-boot "$bootdev" \
        --target "$tgt" --hidden-mask "$hmask" --usb-charger "$uchg" --timeout "$timeout_seconds" --theme "$menu_theme" --execute)
    else
      prune_missing_entry_paths 2>/dev/null || true
      out=$("$repack" install --device "$other_bootdev" --payload-dir "$payload" \
        --entries-file "$ENTRIES_CONF" \
        --target "$tgt" --hidden-mask "$hmask" --usb-charger "$uchg" --timeout "$timeout_seconds" --theme "$menu_theme" --execute)
    fi
    prep_sha=$(json_field_str "$out" stock_sha256)
    [ "${#prep_sha}" -eq 64 ] || { echo "已寫入備用槽位，但缺少原廠 BOOT 的校驗值。" >&2; exit 1; }
    printf '{"source_slot":"%s","slot":"%s","stock_sha256":"%s"}\n' "$slot" "$other_slot" "$prep_sha" > "$INACTIVE_STATE.tmp"
    mv -f "$INACTIVE_STATE.tmp" "$INACTIVE_STATE"
    rm -f "$LAST_CHECK" 2>/dev/null || true
    op_log 99 "已完成備用槽位（$other_slot）的預先安裝"
    emit_boot_op_result "$out"
    ;;
  restore-inactive)
    op_log_init "正在還原備用槽位（$other_slot）的原廠 BOOT"
    piano_check_unlocked
    [ -b "$other_bootdev" ] || { [ -n "${PIANO_BOOT_DIR:-}" ] && [ -f "$other_bootdev" ]; } || { op_log -1 "找不到備用槽位"; echo "找不到備用槽位的區塊裝置「$other_bootdev」。" >&2; exit 1; }
    sig=$(detect_ab_ota_signal)
    [ "$sig" != "in_progress" ] || { echo "OTA 正在將更新寫入備用槽位，已取消還原。" >&2; exit 1; }
    out=$("$repack" restore --device "$other_bootdev" --execute)
    rm -f "$INACTIVE_STATE" "$LAST_CHECK" 2>/dev/null || true
    restored_sha=$(json_field_str "$out" stock_sha256)
    ( printf '%s:%s\n' "$other_slot" "$restored_sha" > "$STATE_DIR/seen-inactive-sha.txt" ) 2>/dev/null || true
    op_log 99 "已還原備用槽位的原廠 BOOT"
    emit_boot_op_result "$out"
    ;;
  browse-dir)
    piano_browse_dir "$arg1"
    ;;
  restore)
    op_log_init "正在還原目前槽位（$slot）的原廠 BOOT"
    piano_check_unlocked
    out=$("$repack" restore --device "$bootdev" --require-running-kernel --execute)
    rm -f "$INSTALL_STATE" "$LAST_CHECK" 2>/dev/null || true
    op_log 99 "已還原目前槽位（$slot）的原廠 BOOT"
    emit_boot_op_result "$out"
    ;;
  *)
    echo "無法辨識操作「$operation」。" >&2
    exit 2
    ;;
esac
}
run_locked() {
  if [ "$background_op" != true ]; then
    [ "${PIANO_NO_LOCK:-}" = 1 ] || flock -x 9
    main
    return
  fi

  [ "${PIANO_NO_LOCK:-}" = 1 ] || flock -xn 9 || { echo "其他多系統操作正在執行，請稍後再試。" >&2; return 1; }
  if ! ( : > "$OP_LOG" && : > "$OP_OUT" && : > "$OP_ERR" &&
         rm -f "$OP_PID" && printf 'running\n' > "$OP_STATE.tmp" && mv -f "$OP_STATE.tmp" "$OP_STATE" ) 2>/dev/null; then
    case "$operation" in
      restore|restore-inactive)
        # /data full or unwritable: run restore synchronously instead of aborting.
        background_op=false
        main
        return
        ;;
      *)
        echo "無法寫入狀態目錄「$OP_DIR」，請檢查儲存空間。" >&2
        return 1
        ;;
    esac
  fi
  (
    # Keep the inherited lock until the result is published.
    set +e
    (set -e; main) > "$OP_OUT" 2> "$OP_ERR"
    _rc=$?
    printf 'done:%d\n' "$_rc" > "$OP_STATE.tmp" 2>/dev/null && mv -f "$OP_STATE.tmp" "$OP_STATE" 2>/dev/null || true
  ) </dev/null >/dev/null 2>&1 &
  worker=$!
  printf '%s\n' "$worker" > "$OP_PID" 2>/dev/null || true
  printf '{"operation":"start-op","started":true,"subop":"%s","pid":%s}\n' "$(json_escape "$operation")" "$worker"
}

case "$operation" in
  fast-status|quick-status|status|summary|browse-dir|inspect-uefi|windows-direct-info)
    # Read-only status/browse operations never hold the exclusive write lock so
    # users can switch targets / toggle options immediately without waiting.
    PIANO_READONLY_OP=1 PIANO_NO_LOCK=1 run_locked
    ;;
  *)
    if ( : >> "$OP_DIR/entries.lock" ) 2>/dev/null; then
      run_locked 9>"$OP_DIR/entries.lock"
    else
      case "$operation" in
        restore|restore-inactive)
          PIANO_NO_LOCK=1 run_locked
          ;;
        *)
          echo "無法建立操作鎖定檔「$OP_DIR/entries.lock」，請檢查儲存空間。" >&2
          exit 1
          ;;
      esac
    fi
    ;;
esac
