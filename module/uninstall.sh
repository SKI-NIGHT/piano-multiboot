#!/system/bin/sh
# Uninstall hook: restores stock BOOT if active BOOT is PIANO-MULTIv2/v1 AND matches running kernel.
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
if printf '%s' "$status" | grep -qE '"wrapped":true|"foreign_restorable":true'; then
  if "$repack" restore --device "$bootdev" --require-running-kernel --execute >/dev/null 2>&1; then
    echo "Piano MultiBoot: 已无损还原当前系统原厂 BOOT ($slot)。"
  else
    echo "Piano MultiBoot: 当前 BOOT 还原未完成，保留配置与备份。"
  fi
else
  echo "Piano MultiBoot: 当前 BOOT 非本模块包装，保持原样。"
fi
}
mkdir -p /data/adb/piano-multiboot || exit 1
restore_on_uninstall 9>/data/adb/piano-multiboot/entries.lock
