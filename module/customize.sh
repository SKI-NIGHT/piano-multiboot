#!/system/bin/sh
SKIPMOUNT=true
PROPFILE=false
POSTFSDATA=false
LATESTARTSERVICE=true

[ "$BOOTMODE" = true ] || abort "请在正常启动的 Android 模块管理器（Magisk/KernelSU/SukiSU）中安装。"
[ "${ARCH:-}" = arm64 ] || abort "此模块仅支持 ARM64 Android。"

set_perm_recursive "$MODPATH" 0 0 0755 0644
set_perm "$MODPATH/bin/piano-multiboot-repack"  0 0 0755
set_perm "$MODPATH/bin/piano-multiboot-request" 0 0 0755
set_perm "$MODPATH/action.sh"                   0 0 0755
set_perm "$MODPATH/manager.sh"                  0 0 0755
set_perm "$MODPATH/common.sh"                   0 0 0755
set_perm "$MODPATH/service.sh"                  0 0 0755
set_perm "$MODPATH/uninstall.sh"                0 0 0755

STATE_DIR=/data/adb/piano-multiboot
mkdir -p "$STATE_DIR/entries" /sdcard/Download/PianoMultiBoot 2>/dev/null || true

. "$MODPATH/common.sh"
piano_current_identity || abort "设备校验未通过，尚未写入 BOOT。"
piano_ensure_entries_conf "$STATE_DIR" "$MODPATH/payload" empty

repack="$MODPATH/bin/piano-multiboot-repack"
ui_print "Piano 统一多系统引导助手 (MultiBoot v2)"
ui_print "当前运行槽位: $slot ($bootdev)"
ui_print "正在校验当前槽位 BOOT 是否与运行中内核一致..."

status_json=$("$repack" status --device "$bootdev" --payload-dir "$MODPATH/payload" --entries-file "$STATE_DIR/entries.conf" 2>&1) || {
  ui_print "! 无法解析当前 BOOT: $status_json"
  ui_print "模块文件已安装，未写入 BOOT。"
  return 0
}

if printf '%s' "$status_json" | grep -q '"foreign_wrapper":true'; then
  if printf '%s' "$status_json" | grep -q '"foreign_restorable":true'; then
    ui_print "✓ 检测到旧版多系统/双系统引导，已从内置 RSTRv1 无损校验通过原厂 Android BOOT，可直接平滑升级至 v2！"
  else
    ui_print "! 检测到不支持的第三方引导包装（缺少有效 RSTRv1 原厂还原目录），已跳过写入 BOOT。"
    ui_print "模块已安装。请先恢复原厂 boot 后再在 WebUI 中安装多系统引导。"
    return 0
  fi
fi

if ! printf '%s' "$status_json" | grep -q '"kernel_matches_running":true'; then
  ui_print "! 安全拦截：当前槽位 BOOT 中的内核与正在运行的 Android (/proc/version) 不一致！"
  ui_print "  （常见原因：刚完成 OTA 尚未重启，或手动刷入了未重启生效的 boot）"
  ui_print "已跳过写入 BOOT，请先重启进目标 Android 系统后再在 WebUI 中一键安装。"
  return 0
fi

ui_print "✓ 已确认 $bootdev 为当前正在运行的 Android 系统内核。"

if printf '%s' "$status_json" | grep -q '"same_core":true'; then
  ui_print "当前 BOOT 已是相同 MultiBoot v2 核心与条目表，保留现有启动选择与显示设置。"
  return 0
fi

if printf '%s' "$status_json" | grep -q '"wrapped":true' &&
   ! printf '%s' "$status_json" | grep -q '"same_entries":true'; then
  ui_print "模块已安装。打开 WebUI 后会从当前 BOOT 自动刷新条目缓存。"
  return 0
fi

if piano_choose_boot_install; then
  piano_check_unlocked || abort "Bootloader 校验未通过，尚未写入 BOOT。"
  piano_ensure_entries_conf "$STATE_DIR" "$MODPATH/payload" default
  out=$("$repack" install --device "$bootdev" --payload-dir "$MODPATH/payload" --entries-file "$STATE_DIR/entries.conf" --require-running-kernel --execute 2>&1) ||
    abort "写入多系统引导失败：$out"
  printf '%s\n' "$out" > "$STATE_DIR/install-state.json"
  ui_print "✓ 多系统引导 v2 已安装（已使用当前运行 Android BOOT 并通过 96 MiB 读回校验）！"
  ui_print "首次安装请重启一次 Android 使模块 WebUI 生效，开机即可体验多系统选单并在 WebUI 中管理条目与 OTA。"
fi
