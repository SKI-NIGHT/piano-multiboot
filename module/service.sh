#!/system/bin/sh
# Post-boot entry cache refresh and OTA detection. This never writes BOOT.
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
      cmd notification post -S bigtext -t "Piano 多系統引導" piano_multiboot_ota \
        "HyperOS 完成 OTA 更新並重新啟動後，已改用原廠 BOOT。開啟模組的 WebUI 即可恢復多系統引導。" \
        >/dev/null 2>&1 || true
      ;;
    pre_reboot_ota)
      cmd notification post -S bigtext -t "Piano 多系統引導" piano_multiboot_ota \
        "HyperOS 已將 OTA 更新寫入備用槽位，正等待重新啟動。可在重新啟動前開啟模組的 WebUI，預先安裝多系統引導。" \
        >/dev/null 2>&1 || true
      ;;
    *)
      if printf '%s' "$status" | grep -q '"wrapped":true' &&
         { printf '%s' "$status" | grep -q '"same_selector":false' ||
           printf '%s' "$status" | grep -q '"same_pogo":false'; }; then
        cmd notification post -S bigtext -t "Piano 多系統引導" piano_multiboot_core \
          "目前槽位的引導元件與模組不一致。可開啟模組的 WebUI 查看詳情或同步引導元件。" \
          >/dev/null 2>&1 || true
      fi
      ;;
  esac
) >/dev/null 2>&1 </dev/null &
