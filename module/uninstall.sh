#!/system/bin/sh
# Uninstall hook: restores stock BOOT if active BOOT is PIANO-MULTIv2/v1 AND matches running kernel.
MODPATH=${0%/*}
ui_print() { echo "$*"; }
[ -x "$MODPATH/bin/piano-multiboot-repack" ] && [ -r "$MODPATH/common.sh" ] || exit 0
. "$MODPATH/common.sh"
piano_current_identity || exit 0

status=$("$MODPATH/bin/piano-multiboot-repack" status --device "$bootdev" 2>/dev/null || true)
if printf '%s' "$status" | grep -qE '"wrapped":true|"foreign_restorable":true'; then
  "$MODPATH/bin/piano-multiboot-repack" restore --device "$bootdev" --require-running-kernel --execute >/dev/null 2>&1 &&
    echo "Piano MultiBoot: 已无损还原当前系统原厂 BOOT ($slot)。" ||
    echo "Piano MultiBoot: 为防止覆盖 OTA 新内核，已跳过还原；BOOT 保持原样。"
else
  echo "Piano MultiBoot: 当前 BOOT 非本模块包装，保持原样。"
fi
rm -rf /data/adb/piano-multiboot 2>/dev/null || true
