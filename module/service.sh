#!/system/bin/sh
# Post-boot read-only OTA auto-detector for Piano MultiBoot.
# Never modifies BOOT silently; records status & notifies user if OTA action is needed.
MODPATH=${0%/*}
STATE_DIR=/data/adb/piano-multiboot

(
  i=0
  while [ "$(getprop sys.boot_completed)" != "1" ] && [ "$i" -lt 60 ]; do
    sleep 2
    i=$((i + 1))
  done
  sleep 3

  mkdir -p "$STATE_DIR" 2>/dev/null || true
  status=$(/system/bin/sh "$MODPATH/manager.sh" quick-status 2>/dev/null) || exit 0
  printf '%s\n' "$status" > "$STATE_DIR/last-check.json"

  ota_state=$(printf '%s' "$status" | sed -n 's/.*"ota_state":"\([^"]*\)".*/\1/p')
  case "$ota_state" in
    post_reboot_ota)
      cmd notification post -S bigtext -t "Piano 多系统引导" piano_multiboot_ota \
        "检测到 HyperOS 已通过 OTA 重启更新为原厂 BOOT，打开模块 WebUI 即可一键恢复多系统引导。" \
        >/dev/null 2>&1 || true
      ;;
    pre_reboot_ota)
      cmd notification post -S bigtext -t "Piano 多系统引导" piano_multiboot_ota \
        "检测到 HyperOS OTA 已写入非活动槽位等待重启，可在重启前打开模块 WebUI 一键预装多系统引导。" \
        >/dev/null 2>&1 || true
      ;;
  esac
) >/dev/null 2>&1 </dev/null &
