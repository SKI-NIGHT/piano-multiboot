#!/system/bin/sh
MODPATH=${0%/*}
if [ "$#" = 0 ]; then
  exec /system/bin/sh "$MODPATH/manager.sh" summary
fi
exec /system/bin/sh "$MODPATH/manager.sh" "$@"
