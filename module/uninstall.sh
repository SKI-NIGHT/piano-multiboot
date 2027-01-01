#!/system/bin/sh
# Uninstall hook: restores stock BOOT if the active BOOT is PIANO-MULTIv2 AND matches the running kernel.
MODPATH=${0%/*}
ui_print() { echo "$*"; }
[ -x "$MODPATH/bin/piano-multiboot-repack" ] && [ -r "$MODPATH/common.sh" ] || exit 0
. "$MODPATH/common.sh"
piano_current_identity || exit 0

restore_on_uninstall() {
flock -x 9 || return 1
repack="$MODPATH/bin/piano-multiboot-repack"
status=$("$repack" status --device "$bootdev" 2>/dev/null) || {
  echo "Piano MultiBoot: 无法读取当前 BOOT，保留配置与备份。"
  return 0
}
if printf '%s' "$status" | grep -q '"wrapped":true'; then
  if "$repack" restore --device "$bootdev" --require-running-kernel --execute >/dev/null 2>&1; then
    echo "Piano MultiBoot: 已无损还原当前系统原厂 BOOT ($slot)。"
  else
    echo "Piano MultiBoot: 当前 BOOT 还原未完成，保留配置与备份。"
  fi
else
  echo "Piano MultiBoot: 当前 BOOT 非本模块包装，保持原样。"
fi
}
LOCK_DIR="/data/adb/piano-multiboot"
if ! mkdir -p "$LOCK_DIR" 2>/dev/null || ! ( : >> "$LOCK_DIR/entries.lock" ) 2>/dev/null; then
  LOCK_DIR="/dev/.piano-multiboot-op"
  mkdir -p "$LOCK_DIR" 2>/dev/null || exit 1
fi
restore_on_uninstall 9>"$LOCK_DIR/entries.lock"
