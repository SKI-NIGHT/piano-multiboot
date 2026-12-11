#!/system/bin/sh
set -eu
MODPATH=${0%/*}
STATE_DIR=/data/adb/piano-multiboot
ENTRIES_DIR="$STATE_DIR/entries"
ENTRIES_CONF="$STATE_DIR/entries.conf"
INSTALL_STATE="$STATE_DIR/install-state.json"
INACTIVE_STATE="$STATE_DIR/inactive-install-state.json"
OP_LOG="$STATE_DIR/op.log"
OP_STATE="$STATE_DIR/op.state"
OP_OUT="$STATE_DIR/op.out"
OP_ERR="$STATE_DIR/op.err"
OP_PID="$STATE_DIR/op.pid"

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
    _err_txt=$(cat "$OP_ERR" 2>/dev/null || echo "operation failed")
    [ -n "$_err_txt" ] || _err_txt="operation failed"
    printf ',"error":"%s"' "$(json_escape "$_err_txt")"
  fi
  printf '}\n'
  exit 0
fi

background_op=false
if [ "${1:-}" = "start-op" ]; then
  background_op=true
  shift
  [ "$#" -gt 0 ] || { echo "start-op requires sub-action" >&2; exit 2; }
fi

op_log_init() {
  [ "$background_op" = true ] || return 0
  export PIANO_PROGRESS_LOG="$OP_LOG"
  printf '%s|5|%s\n' "$(date +%H:%M:%S)" "$1" >> "$OP_LOG"
}

op_log() {
  [ "$background_op" = true ] || return 0
  printf '%s|%s|%s\n' "$(date +%H:%M:%S)" "$1" "$2" >> "$OP_LOG"
}

ui_print() { echo "$*" >&2; }
. "$MODPATH/common.sh"
piano_current_identity

if [ "$slot" = "_a" ]; then
  other_slot="_b"
else
  other_slot="_a"
fi
other_bootdev="/dev/block/by-name/boot$other_slot"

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

mkdir -p "$ENTRIES_DIR" /sdcard/Download/PianoMultiBoot 2>/dev/null || true

json_field_str() {
  printf '%s' "$1" | sed -n "s/.*\"$2\":\"\([^\"]*\)\".*/\1/p" | head -n 1
}

json_field_bool() {
  if printf '%s' "$1" | grep -q "\"$2\":true"; then echo true; else echo false; fi
}

json_field_num() {
  printf '%s' "$1" | sed -n "s/.*\"$2\":\([0-9][0-9]*\).*/\1/p" | head -n 1
}

json_field_entries_arr() {
  # Extract "entries":[...] from single-line JSON output of piano-multiboot-repack / request
  printf '%s' "$1" | sed -n 's/.*"entries":\(\[.*\]\)[,}].*/\1/p' | head -n 1
}

builtin_line_for_key() {
  _want_k="$1"
  [ -f "$payload/default_entries.conf" ] || return 1
  while IFS='|' read -r _lk _lnm _lic _lac _lp || [ -n "$_lk" ]; do
    case "$_lk" in ''|'#'*) continue ;; esac
    if [ "$_lk" = "$_want_k" ]; then
      printf '%s|%s|%s|%s|%s\n' "$_lk" "$_lnm" "$_lic" "$_lac" "$_lp"
      return 0
    fi
  done < "$payload/default_entries.conf"
  return 1
}

emit_config_entries_json() {
  printf '['
  _first=1
  _idx=0
  while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
    case "$_k" in ''|'#'*) continue ;; esac
    [ -n "$_p" ] || continue
    _idx=$((_idx + 1))
    _is_custom=false
    case "$_p" in
      /*) _full="$_p"; _is_custom=true ;;
      *)  _full="$payload/$_p" ;;
    esac
    _has_def=false
    builtin_line_for_key "$_k" >/dev/null 2>&1 && _has_def=true
    _lbl="builtin"
    if [ "$_is_custom" = "true" ]; then
      if [ -f "$ENTRIES_DIR/$_k.label" ]; then
        _lbl=$(head -n 1 "$ENTRIES_DIR/$_k.label")
      else
        _lbl=$(basename "$_p")
      fi
    fi
    _sz=$(stat -c %s "$_full" 2>/dev/null || echo 0)
    _kind=uefi_raw
    if [ -f "$_full" ] && [ "$(od -An -tx1 -j32 -N4 "$_full" 2>/dev/null | tr -d ' \n')" = 04000000 ]; then
      _kind=auxos
    fi
    [ "$_first" = 1 ] || printf ','
    _first=0
    printf '{"id":%d,"key":"%s","name":"%s","icon":"%s","accent":"#%s","is_custom":%s,"has_builtin":%s,"source_label":"%s","bytes":%s,"kind":"%s"}' \
      "$_idx" "$(json_escape "$_k")" "$(json_escape "$_nm")" "$(json_escape "$_ic")" \
      "$(printf '%s' "$_ac" | tr 'A-F' 'a-f')" "$_is_custom" "$_has_def" "$(json_escape "$_lbl")" "$_sz" "$_kind"
  done < "$ENTRIES_CONF"
  printf ']'
}

emit_available_builtins_json() {
  printf '['
  _first=1
  if [ -f "$payload/default_entries.conf" ]; then
    while IFS='|' read -r _k _nm _ic _ac _p || [ -n "$_k" ]; do
      case "$_k" in ''|'#'*) continue ;; esac
      [ -n "$_p" ] || continue
      _full="$payload/$_p"
      [ -f "$_full" ] || continue
      _sz=$(stat -c %s "$_full" 2>/dev/null || echo 0)
      _installed=false
      grep -q "^${_k}|" "$ENTRIES_CONF" 2>/dev/null && _installed=true
      [ "$_first" = 1 ] || printf ','
      _first=0
      printf '{"key":"%s","name":"%s","icon":"%s","accent":"#%s","file":"%s","bytes":%s,"installed":%s}' \
        "$(json_escape "$_k")" "$(json_escape "$_nm")" "$(json_escape "$_ic")" \
        "$(printf '%s' "$_ac" | tr 'A-F' 'a-f')" "$(json_escape "$_p")" "$_sz" "$_installed"
    done < "$payload/default_entries.conf"
  fi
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
  "$repack" status --device "$1" --payload-dir "$payload" --entries-file "$ENTRIES_CONF" 2>/dev/null || true
}

# Called under entries.lock. Publish the new manifest only after all files
# round-trip through the same parser used for the next BOOT rebuild.
reconcile_entry_cache() (
  umask 077
  cache_dir=$(mktemp -d "$ENTRIES_DIR/boot-cache.XXXXXX") || exit 1
  published=false
  trap 'if [ "$published" = false ]; then
    rm -f "$cache_dir"/*.uefi "$cache_dir/entries.conf"
    rmdir "$cache_dir" 2>/dev/null || true
  fi' EXIT
  "$repack" export-entries --device "$bootdev" --output "$cache_dir" >/dev/null || exit 1
  checked=$("$repack" status --device "$bootdev" --payload-dir "$payload" \
    --entries-file "$cache_dir/entries.conf") || exit 1
  [ "$(json_field_bool "$checked" same_entries)" = true ] || exit 1
  cp -p "$ENTRIES_CONF" "$STATE_DIR/entries.conf.previous" || exit 1
  mv -f "$cache_dir/entries.conf" "$ENTRIES_CONF" || exit 1
  published=true
  printf '%s\n' "$checked"
)

inspect_active_entries() {
  cache_read_failed=false
  active=$("$repack" status --device "$bootdev" --payload-dir "$payload" \
    --entries-file "$ENTRIES_CONF" 2>/dev/null) || {
    cache_read_failed=true
    active=$("$repack" status --device "$bootdev" --payload-dir "$payload" \
      --entries-file /dev/null 2>/dev/null) || return 1
  }
  if [ "$(json_field_bool "$active" wrapped)" = true ] &&
     { [ "$cache_read_failed" = true ] || [ "$(json_field_bool "$active" same_entries)" != true ]; }; then
    if updated=$(reconcile_entry_cache 2>/dev/null); then
      active=$updated
    else
      active=$(printf '%s' "$active" | sed 's/"same_entries":true/"same_entries":false/; s/"same_core":true/"same_core":false/')
    fi
  elif [ "$cache_read_failed" = true ]; then
    return 1
  fi
  printf '%s\n' "$active"
}

piano_fast_status() {
  mod_ver=$(sed -n 's/^version=//p' "$MODPATH/module.prop" | head -n 1)
  [ -n "$mod_ver" ] || mod_ver="unknown"
  unlocked=false
  piano_is_unlocked && unlocked=true

  wrapped=false; entry_count=0; hidden_mask=0; chosen=0; tname=none; seq=0; gen=""; cbytes=0
  entries_arr="[]"
  if info=$("$request" status --device "$bootdev" 2>/dev/null); then
    wrapped=true
    entry_count=$(json_field_num "$info" entry_count)
    hidden_mask=$(json_field_num "$info" hidden_mask)
    chosen=$(json_field_num "$info" target)
    tname=$(json_field_str "$info" target_name)
    seq=$(json_field_num "$info" sequence)
    gen=$(json_field_str "$info" generation)
    cbytes=$(json_field_num "$info" container_bytes)
    ea=$(json_field_entries_arr "$info")
    [ -n "$ea" ] && entries_arr="$ea"
  fi
  used_est=0; free_est=0
  if [ "${cbytes:-0}" -gt 0 ]; then
    used_est=$((cbytes + 73728))
    free_est=$((100663296 - used_est))
    [ "$free_est" -ge 0 ] || free_est=0
  fi
  cfg_json=$(emit_config_entries_json)
  builtins_json=$(emit_available_builtins_json)
  fast_ota="none"
  fast_ota_slot=""
  if [ "$wrapped" = "false" ]; then
    if [ -f "$INSTALL_STATE" ]; then
      fast_ota="post_reboot_ota"
    else
      fast_ota="not_installed"
    fi
    fast_ota_slot="$slot"
  fi

  printf '{"operation":"fast-status","partial":true,"format":"PIANO-MULTIv2","wrapped":%s,"foreign_wrapper":false,"foreign_restorable":false,"legacy_format":"","entry_count":%s,"max_entries":6,"hidden_mask":%s,"same_core":true,"kernel_matches_running":true,"needs_ota_update":false,"ota_signal":"none","ota_state":"%s","ota_target_slot":"%s","boot_used_bytes":%s,"boot_free_bytes":%s,"boot_max_bytes":100663296,"slot":"%s","other_slot":"%s","can_patch_inactive":false,"target":%s,"target_name":"%s","sequence":%s,"generation":"%s","unlocked":%s,"module_version":"%s","entries":%s,"config_entries":%s,"available_builtins":%s}\n' \
    "$wrapped" "${entry_count:-0}" "${hidden_mask:-0}" \
    "$fast_ota" "$fast_ota_slot" \
    "$used_est" "$free_est" "$slot" "$other_slot" \
    "${chosen:-0}" "${tname:-none}" "${seq:-0}" "$gen" "$unlocked" "$mod_ver" \
    "$entries_arr" "$cfg_json" "$builtins_json"
}

piano_quick_status() {
  mod_ver=$(sed -n 's/^version=//p' "$MODPATH/module.prop" | head -n 1)
  [ -n "$mod_ver" ] || mod_ver="unknown"
  unlocked=false
  piano_is_unlocked && unlocked=true

  # 1. Inspect active slot
  full=$(inspect_active_entries) || {
    echo "无法读取当前 BOOT 或校验模块引导组件。" >&2
    return 1
  }
  wrapped=$(json_field_bool "$full" wrapped)
  foreign=$(json_field_bool "$full" foreign_wrapper)
  foreign_restorable=$(json_field_bool "$full" foreign_restorable)
  legacy_fmt=$(json_field_str "$full" legacy_format)
  same_core=$(json_field_bool "$full" same_core)
  same_entries=$(json_field_bool "$full" same_entries)
  same_selector=$(json_field_bool "$full" same_selector)
  same_pogo=$(json_field_bool "$full" same_pogo)
  kmatch=$(json_field_bool "$full" kernel_matches_running)
  boot_rel=$(json_field_str "$full" boot_kernel_release)
  run_rel=$(json_field_str "$full" running_kernel_release)
  active_stock_sha=$(json_field_str "$full" stock_sha256)
  entry_count=$(json_field_num "$full" entry_count)
  hidden_mask=$(json_field_num "$full" hidden_mask)
  boot_used=$(json_field_num "$full" boot_used_bytes)
  boot_free=$(json_field_num "$full" boot_free_bytes)
  boot_max=$(json_field_num "$full" boot_max_bytes)
  entries_arr=$(json_field_entries_arr "$full")
  [ -n "$entries_arr" ] || entries_arr="[]"

  chosen=$(json_field_num "$full" target)
  tname=$(json_field_str "$full" target_name)
  seq=0; gen=""
  if [ "$wrapped" = "true" ]; then
    if info=$("$request" status --device "$bootdev" 2>/dev/null); then
      chosen=$(json_field_num "$info" target)
      tname=$(json_field_str "$info" target_name)
      seq=$(json_field_num "$info" sequence)
      gen=$(json_field_str "$info" generation)
      hm=$(json_field_num "$info" hidden_mask)
      [ -n "$hm" ] && hidden_mask="$hm"
    fi
  fi

  # 2. Inspect inactive slot (skip redundant --payload-dir hashing unless wrapped)
  other_present=false; other_wrapped=false; other_foreign=false; other_foreign_restorable=false
  other_same_core=false; other_rel=""; other_stock_sha=""; other_valid=false
  other_target=""; other_hidden=""
  if [ -b "$other_bootdev" ]; then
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
      other_same_core=$(json_field_bool "$ofull" same_core)
      other_rel=$(json_field_str "$ofull" boot_kernel_release)
      other_stock_sha=$(json_field_str "$ofull" stock_sha256)
      other_target=$(json_field_num "$ofull" target)
      other_hidden=$(json_field_num "$ofull" hidden_mask)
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
    if [ "$same_entries" = true ] && [ "$other_same_core" = true ] &&
       [ -n "$chosen" ] && [ "$other_target" = "$chosen" ] && [ "$other_hidden" = "$hidden_mask" ]; then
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

  cfg_json=$(emit_config_entries_json)
  builtins_json=$(emit_available_builtins_json)

  printf '{"operation":"quick-status","format":"PIANO-MULTIv2","wrapped":%s,"foreign_wrapper":%s,"foreign_restorable":%s,"legacy_format":"%s","entry_count":%s,"max_entries":6,"hidden_mask":%s,"same_core":%s,"same_entries":%s,"same_selector":%s,"same_pogo":%s,"kernel_matches_running":%s,"needs_ota_update":%s,"ota_signal":"%s","ota_state":"%s","ota_target_slot":"%s","boot_used_bytes":%s,"boot_free_bytes":%s,"boot_max_bytes":%s,"boot_kernel_release":"%s","running_kernel_release":"%s","slot":"%s","other_slot":"%s","other_present":%s,"other_valid":%s,"other_wrapped":%s,"other_same_core":%s,"other_kernel_release":"%s","other_stock_sha256":"%s","can_patch_inactive":%s,"target":%s,"target_name":"%s","sequence":%s,"generation":"%s","unlocked":%s,"module_version":"%s","entries":%s,"config_entries":%s,"available_builtins":%s}\n' \
    "$wrapped" "$foreign" "$foreign_restorable" "$(json_escape "$legacy_fmt")" \
    "${entry_count:-0}" "${hidden_mask:-0}" \
    "$same_core" "$same_entries" "$same_selector" "$same_pogo" "$kmatch" "$needs_ota" \
    "$ota_signal" "$ota_state" "$ota_target_slot" \
    "${boot_used:-0}" "${boot_free:-0}" "${boot_max:-100663296}" \
    "$(json_escape "$boot_rel")" "$(json_escape "$run_rel")" \
    "$slot" "$other_slot" "$other_present" "$other_valid" "$other_wrapped" "$other_same_core" \
    "$(json_escape "$other_rel")" "$other_stock_sha" "$can_patch_inactive" \
    "${chosen:-0}" "${tname:-none}" "${seq:-0}" "$gen" "$unlocked" "$mod_ver" \
    "$entries_arr" "$cfg_json" "$builtins_json"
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
    *) echo "出于安全考虑，仅允许从 /sdcard/、/storage/emulated/0/ 或 /data/adb/piano-multiboot/ 读取 UEFI/子系统镜像。" >&2; exit 2 ;;
  esac
  case "$p" in
    *..*|*\"*|*\'*|*\;*|*\|*|*\&*|*\$*|*\`*) echo "路径包含非法字符。" >&2; exit 2 ;;
  esac
  [ -f "$p" ] || { echo "找不到文件: $p" >&2; exit 2; }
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
  [ -n "$_trimmed" ] || { echo "条目名称不能为空。" >&2; return 1; }
  _upper=$(printf '%s' "$_trimmed" | tr 'a-z' 'A-Z')
  _bad=$(printf '%s' "$_upper" | tr -d 'A-Z0-9 _.+-')
  if [ -n "$_bad" ]; then
    echo "条目名称仅支持英文、数字、空格及 - _ . +（开机选单仅内置 ASCII 矢量字库）。" >&2
    return 1
  fi
  _alnum=$(printf '%s' "$_upper" | tr -cd 'A-Z0-9')
  if [ -z "$_alnum" ]; then
    echo "条目名称至少需要包含一个英文字母或数字。" >&2
    return 1
  fi
  if [ "${#_upper}" -gt 15 ]; then
    echo "条目名称不能超过 15 个字符。" >&2
    return 1
  fi
  if [ "$_upper" = "ANDROID" ]; then
    echo "名称 ANDROID 已保留给默认 Android 系统，请使用其他名称。" >&2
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

emit_staged_result() {
  _op="$1"
  printf '{"operation":"%s","staged_only":true,"wrapped":false,"config_entries":%s,"available_builtins":%s}\n' \
    "$(json_escape "$_op")" "$(emit_config_entries_json)" "$(emit_available_builtins_json)"
}

emit_boot_op_result() {
  _raw=$(printf '%s' "$1" | tr -d '\r\n')
  _body=$(printf '%s' "$_raw" | sed 's/}$//')
  printf '%s,"config_entries":%s,"available_builtins":%s}\n' \
    "$_body" "$(emit_config_entries_json)" "$(emit_available_builtins_json)"
}

do_add_entry() {
  src="$1"; opt_name="${2:-}"; opt_icon="${3:-}"; opt_accent="${4:-}"; opt_dw="${5:-1}"; opt_sec="${6:-3}"
  cur_n=$(count_config_entries)
  [ "$cur_n" -lt 5 ] || { op_log -1 "已达上限 6 个条目"; echo "最多支持 6 个系统条目（Android + 5 个 UEFI/OS），请先移除一个条目。" >&2; exit 2; }

  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "准备新增 OS / UEFI 条目 ($src)"
    piano_check_unlocked
  fi

  tmp_conf="$STATE_DIR/entries.tmp.$$"
  tmp_uefi=""
  trap 'rm -f "$tmp_conf" "$tmp_uefi"' EXIT
  cp -f "$ENTRIES_CONF" "$tmp_conf"

  case "$src" in
    builtin:*)
      bkey="${src#builtin:}"
      bline=$(builtin_line_for_key "$bkey") || { op_log -1 "找不到内置预设: $bkey"; echo "找不到内置预设: $bkey" >&2; exit 2; }
      if grep -q "^${bkey}|" "$tmp_conf" 2>/dev/null; then
        op_log -1 "内置条目 $bkey 已存在"
        echo "内置条目 $bkey 已在当前列表中。" >&2; exit 2
      fi
      printf '%s\n' "$bline" >> "$tmp_conf"
      if [ "$is_live" = "true" ]; then
        op_log 25 "准备添加内置预设条目: $bkey"
        out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$tmp_conf" --require-running-kernel --execute)
        mv -f "$tmp_conf" "$ENTRIES_CONF"
        printf '%s\n' "$out" > "$INSTALL_STATE"
        op_log 99 "已添加内置条目 $bkey 并同步 entries.conf"
        emit_boot_op_result "$out"
      else
        mv -f "$tmp_conf" "$ENTRIES_CONF"
        emit_staged_result "add-entry"
      fi
      ;;
    *)
      validate_user_path "$src"
      if [ -n "$opt_name" ]; then
        opt_name=$(validate_entry_name_shell "$opt_name") || { [ "$is_live" != "true" ] || op_log -1 "条目名称不合法"; exit 2; }
        if entry_name_exists "$opt_name"; then
          [ "$is_live" != "true" ] || op_log -1 "条目名称重复: $opt_name"
          echo "已存在同名条目「$opt_name」，请更换名称。" >&2
          exit 2
        fi
      fi
      src_base=$(basename "$src")
      dw=1; [ "$opt_dw" != "0" ] || dw=0
      new_key="custom-$(date +%s)"
      tmp_uefi="$ENTRIES_DIR/$new_key.tmp.$$"
      final_uefi="$ENTRIES_DIR/$new_key.uefi"

      base_a=""
      [ ! -f "$payload/linux.uefi" ] || base_a="--base-uefi $payload/linux.uefi"
      name_a=""; [ -z "$opt_name" ] || name_a="--name"
      icon_a=""; [ -z "$opt_icon" ] || icon_a="--icon"
      acc_a="";  [ -z "$opt_accent" ] || acc_a="--accent"

      [ "$is_live" != "true" ] || op_log 10 "开始导入并封装 $src_base"
      # shellcheck disable=SC2086
      imp=$("$repack" import-uefi --file "$src" --payload-dir "$payload" \
        ${name_a:+$name_a "$opt_name"} ${icon_a:+$icon_a "$opt_icon"} ${acc_a:+$acc_a "$opt_accent"} \
        --direct-windows "$dw" --windows-menu-seconds "$opt_sec" $base_a --output "$tmp_uefi")

      f_name=$(json_field_str "$imp" name)
      f_icon=$(json_field_str "$imp" icon)
      f_acc=$(json_field_str "$imp" accent | tr -d '#' | tr 'a-f' 'A-F')
      [ -n "$f_name" ] || f_name="UEFI"
      if entry_name_exists "$f_name"; then
        [ "$is_live" != "true" ] || op_log -1 "条目名称重复: $f_name"
        echo "已存在同名条目「$f_name」，请更换名称。" >&2
        exit 2
      fi
      [ -n "$f_icon" ] || f_icon="uefi"
      [ -n "$f_acc" ]  || f_acc="A855F7"

      printf '%s|%s|%s|%s|%s\n' "$new_key" "$f_name" "$f_icon" "$f_acc" "$tmp_uefi" >> "$tmp_conf"
      if [ "$is_live" = "true" ]; then
        out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$tmp_conf" --require-running-kernel --execute)
        mv -f "$tmp_uefi" "$final_uefi"
        sed "s|$tmp_uefi|$final_uefi|g" "$tmp_conf" > "$ENTRIES_CONF"
        rm -f "$tmp_conf"
        printf '%s\n' "$src_base" > "$ENTRIES_DIR/$new_key.label"
        printf '%s\n' "$out" > "$INSTALL_STATE"
        op_log 99 "已新增条目 $f_name ($src_base) 并更新 entries.conf"
        emit_boot_op_result "$out"
      else
        mv -f "$tmp_uefi" "$final_uefi"
        sed "s|$tmp_uefi|$final_uefi|g" "$tmp_conf" > "$ENTRIES_CONF"
        rm -f "$tmp_conf"
        printf '%s\n' "$src_base" > "$ENTRIES_DIR/$new_key.label"
        emit_staged_result "add-entry"
      fi
      ;;
  esac
}

do_upgrade_entry() {
  idx="$1"; fp="$2"; opt_dw="${3:-1}"; opt_sec="${4:-3}"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "准备升级条目 #$idx"
    piano_check_unlocked
  fi
  case "$idx" in [1-5]) ;; *) op_log -1 "非法条目编号"; echo "条目编号必须为 1..5（Android 条目 0 由系统自身内核提供）。" >&2; exit 2 ;; esac
  validate_user_path "$fp"
  line=$(get_config_line_by_idx "$idx") || { op_log -1 "找不到条目 #$idx"; echo "找不到条目 #$idx" >&2; exit 2; }

  ekey=$(printf '%s' "$line" | cut -d'|' -f1)
  ename=$(printf '%s' "$line" | cut -d'|' -f2)
  eicon=$(printf '%s' "$line" | cut -d'|' -f3)
  eacc=$(printf '%s' "$line" | cut -d'|' -f4)
  epath=$(printf '%s' "$line" | cut -d'|' -f5)
  case "$epath" in /*) efull="$epath" ;; *) efull="$payload/$epath" ;; esac

  src_base=$(basename "$fp")
  [ "$is_live" != "true" ] || op_log 10 "正在导入新镜像 $src_base → 替换 $ename"
  dw=1; [ "$opt_dw" != "0" ] || dw=0
  tmp_uefi="$ENTRIES_DIR/$ekey.tmp.$$"
  final_uefi="$ENTRIES_DIR/$ekey.uefi"
  tmp_conf="$STATE_DIR/entries.tmp.$$"
  trap 'rm -f "$tmp_uefi" "$tmp_conf"' EXIT

  hint_arg=""
  case "$eicon" in linux|macos|windows) hint_arg="--kind-hint $eicon" ;; esac
  base_arg=""
  if [ -f "$efull" ]; then base_arg="--base-uefi $efull"
  elif [ -f "$payload/linux.uefi" ]; then base_arg="--base-uefi $payload/linux.uefi"; fi

  # shellcheck disable=SC2086
  imp=$("$repack" import-uefi --file "$fp" --payload-dir "$payload" $hint_arg \
    --name "$ename" --icon "$eicon" --accent "$eacc" --direct-windows "$dw" --windows-menu-seconds "$opt_sec" \
    $base_arg --output "$tmp_uefi")

  : > "$tmp_conf"
  _c=0
  while IFS= read -r _ln || [ -n "$_ln" ]; do
    case "$_ln" in ''|'#'*) printf '%s\n' "$_ln" >> "$tmp_conf"; continue ;; esac
    _c=$((_c + 1))
    if [ "$_c" = "$idx" ]; then
      printf '%s|%s|%s|%s|%s\n' "$ekey" "$ename" "$eicon" "$eacc" "$tmp_uefi" >> "$tmp_conf"
    else
      printf '%s\n' "$_ln" >> "$tmp_conf"
    fi
  done < "$ENTRIES_CONF"

  if [ "$is_live" = "true" ]; then
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$tmp_conf" --require-running-kernel --execute)
    mv -f "$tmp_uefi" "$final_uefi"
    sed "s|$tmp_uefi|$final_uefi|g" "$tmp_conf" > "$ENTRIES_CONF"
    rm -f "$tmp_conf"
    printf '%s\n' "$src_base" > "$ENTRIES_DIR/$ekey.label"
    printf '%s\n' "$out" > "$INSTALL_STATE"
    op_log 99 "条目 $ename 升级完成 ($src_base)"
    emit_boot_op_result "$out"
  else
    mv -f "$tmp_uefi" "$final_uefi"
    sed "s|$tmp_uefi|$final_uefi|g" "$tmp_conf" > "$ENTRIES_CONF"
    rm -f "$tmp_conf"
    printf '%s\n' "$src_base" > "$ENTRIES_DIR/$ekey.label"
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
  case "$1" in [1-5]) ;; *) echo "非法条目编号" >&2; exit 2 ;; esac
  if boot_is_wrapped; then
    exec "$repack" windows-direct-info --device "$bootdev" --entry-id "$1"
  fi
  line=$(get_config_line_by_idx "$1")
  cf=$(config_entry_path "$line")
  exec "$repack" inspect-uefi --file "$cf"
}

do_windows_direct_entry() {
  idx="$1"; dw="$2"; sec="$3"
  case "$idx" in [1-5]) ;; *) echo "非法条目编号" >&2; exit 2 ;; esac
  live=false
  if boot_is_wrapped; then
    live=true
    op_log_init "正在设置 AuxiliaryOS 的 Windows 直启 (#$idx)"
    piano_check_unlocked
  fi
  line=$(get_config_line_by_idx "$idx" || true)
  cf=$(config_entry_path "$line" || true)
  tmp_uefi="$ENTRIES_DIR/windows-direct.tmp.$$"
  tmp_conf="$STATE_DIR/entries.tmp.$$"
  trap 'rm -f "$tmp_uefi" "$tmp_conf"' EXIT
  sync_config=false
  if [ "$live" = true ]; then
    out=$("$repack" windows-direct --device "$bootdev" --entry-id "$idx" \
      --direct-windows "$dw" --windows-menu-seconds "$sec" --entry-output "$tmp_uefi" \
      --require-running-kernel --execute)
    printf '%s\n' "$out" > "$INSTALL_STATE"
    previous=$(json_field_str "$out" previous_entry_sha256)
    if [ -n "$previous" ] && [ -f "$cf" ]; then
      local_sha=$(sha256sum "$cf" | cut -d' ' -f1)
      [ "$local_sha" != "$previous" ] || sync_config=true
    fi
    if [ "$sync_config" = false ]; then
      op_log 99 "已更新当前 BOOT。模块缓存中没有相同条目，未改动缓存。"
    fi
  else
    [ -f "$cf" ] || { echo "找不到条目 #$idx" >&2; exit 2; }
    info=$("$repack" inspect-uefi --file "$cf")
    [ "$(json_field_str "$info" kind)" = auxos ] || { echo "该条目不是 AuxiliaryOS" >&2; exit 2; }
    "$repack" import-uefi --file "$cf" --direct-windows "$dw" --windows-menu-seconds "$sec" \
      --output "$tmp_uefi" >/dev/null
    sync_config=true
  fi
  if [ "$sync_config" = true ]; then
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
  fi
  if [ "$live" = true ]; then
    tagged=$(printf '%s' "$out" | sed "s/}$/,\"config_synced\":$sync_config}/")
    emit_boot_op_result "$tagged"
  else
    emit_staged_result "windows-direct-entry"
  fi
}

do_reset_entry() {
  idx="$1"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "准备恢复条目 #$idx 为内置默认"
    piano_check_unlocked
  fi
  case "$idx" in [1-5]) ;; *) op_log -1 "非法条目编号"; echo "条目编号必须为 1..5。" >&2; exit 2 ;; esac
  line=$(get_config_line_by_idx "$idx") || { op_log -1 "找不到条目 #$idx"; echo "找不到条目 #$idx" >&2; exit 2; }
  ekey=$(printf '%s' "$line" | cut -d'|' -f1)
  bline=$(builtin_line_for_key "$ekey") || { op_log -1 "条目 $ekey 不是内置预设"; echo "条目 $ekey 不是内置预设，无法恢复默认。" >&2; exit 2; }

  tmp_conf="$STATE_DIR/entries.tmp.$$"
  trap 'rm -f "$tmp_conf"' EXIT
  : > "$tmp_conf"
  _c=0
  while IFS= read -r _ln || [ -n "$_ln" ]; do
    case "$_ln" in ''|'#'*) printf '%s\n' "$_ln" >> "$tmp_conf"; continue ;; esac
    _c=$((_c + 1))
    if [ "$_c" = "$idx" ]; then
      printf '%s\n' "$bline" >> "$tmp_conf"
    else
      printf '%s\n' "$_ln" >> "$tmp_conf"
    fi
  done < "$ENTRIES_CONF"

  if [ "$is_live" = "true" ]; then
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$tmp_conf" --require-running-kernel --execute)
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    rm -f "$ENTRIES_DIR/$ekey.uefi" "$ENTRIES_DIR/$ekey.label"
    printf '%s\n' "$out" > "$INSTALL_STATE"
    op_log 99 "已恢复 $ekey 为内置默认 UEFI"
    emit_boot_op_result "$out"
  else
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    rm -f "$ENTRIES_DIR/$ekey.uefi" "$ENTRIES_DIR/$ekey.label"
    emit_staged_result "reset-entry"
  fi
}

do_remove_entry() {
  idx="$1"
  is_live=false
  boot_is_wrapped && is_live=true
  if [ "$is_live" = "true" ]; then
    op_log_init "准备移除条目 #$idx 并释放 BOOT 空间"
    piano_check_unlocked
  fi
  case "$idx" in [1-5]) ;; *) op_log -1 "只能移除次级条目 1..5"; echo "只能移除次级条目 1..5（Android 条目 0 不可移除）。" >&2; exit 2 ;; esac
  line=$(get_config_line_by_idx "$idx") || { op_log -1 "找不到条目 #$idx"; echo "找不到条目 #$idx" >&2; exit 2; }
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

  if [ "$is_live" = "true" ]; then
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$tmp_conf" --require-running-kernel --execute)
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    case "$epath" in
      "$ENTRIES_DIR"/*) rm -f "$epath" "$ENTRIES_DIR/$ekey.label" ;;
    esac
    printf '%s\n' "$out" > "$INSTALL_STATE"
    op_log 99 "已移除条目 $ekey 并释放 BOOT 空间"
    emit_boot_op_result "$out"
  else
    mv -f "$tmp_conf" "$ENTRIES_CONF"
    case "$epath" in
      "$ENTRIES_DIR"/*) rm -f "$epath" "$ENTRIES_DIR/$ekey.label" ;;
    esac
    emit_staged_result "remove-entry"
  fi
}

main() {
piano_ensure_entries_conf "$STATE_DIR" "$payload"

# Refresh again before any operation that consumes the installed entry list.
case "$operation" in
  add-entry|upgrade-entry|reset-entry|remove-entry|reinstall|install-inactive)
    active_status=$(inspect_active_entries) || {
      echo "无法校验当前 BOOT 或模块引导组件。" >&2
      exit 1
    }
    if [ "$(json_field_bool "$active_status" wrapped)" = true ] &&
       [ "$(json_field_bool "$active_status" same_entries)" != true ]; then
      echo "无法从当前 BOOT 更新条目缓存，已取消写入。" >&2
      exit 1
    fi
    ;;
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
    echo "Piano 统一多系统引导助手 (MultiBoot v2)"
    echo "当前槽位: $slot | 非活动槽位: $other_slot | 已装载系统条目: ${ec:-0}/6"
    case "$ota_st" in
      pre_reboot_ota|pre_reboot_ota_candidate)
        echo "OTA 自动检测: 发现非活动槽位 ($other_slot) 存在新版原厂 BOOT，可在重启前于 WebUI 一键预装！" ;;
      pre_reboot_ota_patched)
        echo "非活动槽位 ($other_slot) 已预装多系统引导。" ;;
      pre_reboot_ota_stale)
        echo "非活动槽位 ($other_slot) 的引导组件、条目或启动设置与当前槽位不一致。" ;;
      post_reboot_ota)
        echo "OTA 自动检测: 当前槽位 ($slot) 为原厂 BOOT（内核校验一致），打开 WebUI 可一键恢复多系统引导！" ;;
      not_installed)
        echo "当前状态: 尚未安装多系统引导（当前为原厂 BOOT），打开 WebUI 可自由选择内置/自定义 UEFI 并一键安装。" ;;
      migrate_multiboot)
        echo "当前状态: 检测到可无损迁移的旧版引导，打开 WebUI 可一键升级至 MultiBoot v2。" ;;
      *)
        if [ "$tname" = "menu" ] || [ -z "$tname" ]; then
          echo "启动策略: 开机弹出多系统选单（按住音量键可强制显示全部条目）"
        else
          echo "启动策略: 直进 $tname（开机按住音量键可唤出完整选单）"
        fi ;;
    esac
    ;;
  switch|switch-reboot)
    [ -n "$arg1" ] || { echo "缺少目标参数" >&2; exit 2; }
    op_log_init "正在写入开机目标: $arg1 ($bootdev)"
    res=$("$request" set --device "$bootdev" --target "$arg1")
    if [ "$operation" = "switch-reboot" ]; then
      op_log 99 "启动方式已写入，1 秒后自动重启设备..."
      (sleep 1; /system/bin/reboot) 9>&- >/dev/null 2>&1 </dev/null &
      printf '{"operation":"switch-reboot","target":"%s","rebooting":true}\n' "$(json_escape "$arg1")"
    else
      op_log 99 "启动方式已原子保存"
      printf '%s\n' "$res"
    fi
    ;;
  set-hidden)
    case "$arg1" in [1-5]) ;; *) echo "仅次级条目 1..5 支持显示/隐藏（Android 条目 0 不可隐藏）。" >&2; exit 2 ;; esac
    if [ "$arg2" = "1" ] || [ "$arg2" = "true" ]; then
      op_log_init "原子隐藏选单条目 #$arg1 (仅修改 4 KiB 请求页)"
      out=$("$request" set --device "$bootdev" --hide "$arg1")
    else
      op_log_init "原子恢复显示选单条目 #$arg1 (仅修改 4 KiB 请求页)"
      out=$("$request" set --device "$bootdev" --show "$arg1")
    fi
    op_log 99 "选单显示状态已更新"
    printf '%s\n' "$out"
    ;;
  inspect-uefi)
    validate_user_path "$arg1"
    if [ -n "$arg2" ]; then
      exec "$repack" inspect-uefi --file "$arg1" --kind-hint "$arg2"
    else
      exec "$repack" inspect-uefi --file "$arg1"
    fi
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
  reset-entry)
    do_reset_entry "$arg1"
    ;;
  remove-entry)
    do_remove_entry "$arg1"
    ;;
  reinstall)
    op_log_init "正在安装 / 同步 MultiBoot v2 至当前槽位 ($slot)"
    piano_check_unlocked
    out=$("$repack" install --device "$bootdev" --payload-dir "$payload" --entries-file "$ENTRIES_CONF" --require-running-kernel --execute)
    printf '%s\n' "$out" > "$INSTALL_STATE"
    op_log 99 "当前槽位 ($slot) MultiBoot v2 写入并校验完成"
    emit_boot_op_result "$out"
    ;;
  install-inactive)
    op_log_init "正在预装 MultiBoot v2 至非活动槽位 ($other_slot)"
    piano_check_unlocked
    [ -b "$other_bootdev" ] || { op_log -1 "找不到非活动槽位: $other_bootdev"; echo "找不到非活动槽位块设备: $other_bootdev" >&2; exit 1; }
    sig=$(detect_ab_ota_signal)
    [ "$sig" != "in_progress" ] || { op_log -1 "OTA 正在后台写入中"; echo "OTA 正在后台写入非活动槽位，请等待系统提示重启后再执行！" >&2; exit 1; }
    tgt=menu
    hmask=0
    if [ "$(json_field_bool "$active_status" wrapped)" = true ]; then
      current_target=$(json_field_num "$active_status" target)
      hmask=$(json_field_num "$active_status" hidden_mask)
      [ -n "$current_target" ] && [ -n "$hmask" ] || {
        echo "无法读取当前槽位的启动目标和隐藏状态。" >&2
        exit 1
      }
      if [ "$current_target" -ge 1 ]; then
        tgt="entry:$((current_target - 1))"
      fi
    fi
    out=$("$repack" install --device "$other_bootdev" --payload-dir "$payload" --entries-file "$ENTRIES_CONF" \
      --target "$tgt" --hidden-mask "$hmask" --execute)
    prep_sha=$(json_field_str "$out" stock_sha256)
    [ "${#prep_sha}" -eq 64 ] || { echo "非活动槽位已写入，但缺少原厂 BOOT 校验值。" >&2; exit 1; }
    printf '{"source_slot":"%s","slot":"%s","stock_sha256":"%s"}\n' "$slot" "$other_slot" "$prep_sha" > "$INACTIVE_STATE.tmp"
    mv -f "$INACTIVE_STATE.tmp" "$INACTIVE_STATE"
    op_log 99 "非活动槽位 ($other_slot) 预装完成"
    emit_boot_op_result "$out"
    ;;
  restore-inactive)
    op_log_init "正在还原非活动槽位 ($other_slot) 原厂 BOOT"
    piano_check_unlocked
    [ -b "$other_bootdev" ] || { op_log -1 "找不到非活动槽位"; echo "找不到非活动槽位块设备: $other_bootdev" >&2; exit 1; }
    sig=$(detect_ab_ota_signal)
    [ "$sig" != "in_progress" ] || { echo "OTA 正在写入非活动槽位，已取消还原。" >&2; exit 1; }
    out=$("$repack" restore --device "$other_bootdev" --execute)
    rm -f "$INACTIVE_STATE"
    restored_sha=$(json_field_str "$out" stock_sha256)
    printf '%s:%s\n' "$other_slot" "$restored_sha" > "$STATE_DIR/seen-inactive-sha.txt"
    op_log 99 "非活动槽位原厂 BOOT 还原完成"
    emit_boot_op_result "$out"
    ;;
  browse-dir)
    piano_browse_dir "$arg1"
    ;;
  restore)
    op_log_init "正在还原当前槽位 ($slot) 原厂 BOOT"
    piano_check_unlocked
    out=$("$repack" restore --device "$bootdev" --require-running-kernel --execute)
    rm -f "$INSTALL_STATE"
    op_log 99 "当前槽位 ($slot) 已还原为原厂 BOOT"
    emit_boot_op_result "$out"
    ;;
  *)
    echo "未知操作: $operation" >&2
    exit 2
    ;;
esac
}
run_locked() {
  if [ "$background_op" != true ]; then
    flock -x 9
    main
    return
  fi

  flock -xn 9 || { echo "有其他多系统操作正在执行，请稍后重试。" >&2; return 1; }
  : > "$OP_LOG"
  : > "$OP_OUT"
  : > "$OP_ERR"
  rm -f "$OP_PID"
  printf 'running\n' > "$OP_STATE.tmp"
  mv -f "$OP_STATE.tmp" "$OP_STATE"
  (
    # Keep the inherited lock until the result is published.
    set +e
    (set -e; main) > "$OP_OUT" 2> "$OP_ERR"
    printf 'done:%d\n' "$?" > "$OP_STATE.tmp"
    mv -f "$OP_STATE.tmp" "$OP_STATE"
  ) </dev/null >/dev/null 2>&1 &
  worker=$!
  printf '%s\n' "$worker" > "$OP_PID"
  printf '{"operation":"start-op","started":true,"subop":"%s","pid":%s}\n' "$(json_escape "$operation")" "$worker"
}

run_locked 9>"$STATE_DIR/entries.lock"
