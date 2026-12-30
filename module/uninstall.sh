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
  echo "Piano 多系統引導｜無法讀取目前的 BOOT，已保留設定與備份。"
  return 0
}
if printf '%s' "$status" | grep -q '"wrapped":true'; then
  if "$repack" restore --device "$bootdev" --require-running-kernel --execute >/dev/null 2>&1; then
    echo "Piano 多系統引導｜已還原目前槽位（$slot）的原廠 BOOT。"
  else
    echo "Piano 多系統引導｜尚未完成目前槽位的 BOOT 還原，已保留設定與備份。"
  fi
else
  echo "Piano 多系統引導｜目前的 BOOT 並非由本模組封裝，已保留原樣。"
fi
}
mkdir -p /data/adb/piano-multiboot || exit 1
restore_on_uninstall 9>/data/adb/piano-multiboot/entries.lock
