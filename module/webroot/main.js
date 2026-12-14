'use strict';

const MODULE_ACTION = '/system/bin/sh /data/adb/modules/piano_multiboot/action.sh';

const I18N = {
  zh: {
    subtitle: 'Xiaomi Pad 8 Pro · MultiBoot v2',
    reading: '正在读取状态…',
    deepChecking: '后台校验 OTA / 完整性…',
    slotPrefix: '槽位 ',
    navBoot: '启动选择',
    navEntries: '条目管理',
    bootCapLbl: 'BOOT 分区空间 (96 MB)',
    bootTitle: '默认启动条目',
    bootSub: '选择下次开机的默认启动项',
    bootVolHint: '开机logo出现后按任意音量键可进入多系统选单',
    usbChargerTitle: '关机插电自动进入充电模式',
    usbChargerDesc: '其他系统关机或拔线关机后插电，直接进入原厂充电界面（长按电源键正常开机）',
    usbChargerNeedCore: '当前 BOOT 中的多系统 Selector 与模块版本不一致，请先同步上方引导组件后再启用',
    usbChargerChecking: '正在校验引导组件版本…',
    usbChargerOnOk: '已开启关机插电自动充电模式',
    usbChargerOffOk: '已关闭关机插电自动充电模式（恢复官方插电自动开机）',
    gotoEntries: '管理条目 ›',
    gotoEntriesImport: '前往条目管理导入镜像',
    gotoEntriesManage: '管理待安装条目',
    capStagedNote: '尚未写入 BOOT · 待安装队列已选 {count} 项（约 {size}），点击上方「{action}」即可生效',
    capStagedNoActionNote: '尚未写入 BOOT · 待安装队列已选 {count} 项（约 {size}）',
    capEmptyNote: '尚未安装多系统引导 · 点击下方「+ 新增」导入首个 UEFI / 系统镜像',
    capEmptyMigrateNote: '当前为 SunUEFI 合体引导 · 可直接点击上方「立即升级」保留 LINUX，或点下方「+ 新增」添加其他镜像',
    capForeignNote: '检测到不支持的外部引导，请先刷回同版本原厂 BOOT 再安装 MultiBoot v2',
    optMenu: '多系统选单',
    optMenuDesc: '5 秒自动进 Android',
    routeDefaultPrefix: '默认 ',
    tileKindAndroid: '原厂 Android GKI',
    tileKindAuxos: 'AuxiliaryOS · Windows',
    tileKindSunuefi: 'SunUEFI · Linux',
    tileKindUefi: 'UEFI 镜像',
    tileHiddenDesc: '选单中已隐藏（设为默认仍可直接启动）',
    saveOnly: '保存',
    saveReboot: '保存并重启',
    entriesTitle: '系统条目与 UEFI 管理',
    entriesSub: '增删条目、瞬时显示/隐藏、统一升级任意 UEFI / AuxOS',
    entriesSubStaging: '安装前可自由增删要导入的 UEFI / 系统镜像（已选 {count} 项 · 约 {size}，暂不写入 BOOT）',
    entriesSubStagingEmpty: '尚未选择任何条目，点击右上角「+ 新增」导入 .uefi / SunUEFI / AuxiliaryOS / UEFI 镜像',
    entriesSubMigrateEmpty: '可直接点击上方「立即升级」保留原 SunUEFI 的 LINUX，或点右上角「+ 新增」添加更多镜像',
    entriesSubForeign: '当前 BOOT 存在不支持的外部引导，需先刷回同版本原厂 BOOT 后才可编辑或安装',
    addEntryBtn: '+ 新增',
    androidFixedDesc: '原厂 Android GKI 内核 · 始终包含',
    hiddenTag: '已隐藏',
    stagedTag: '待安装',
    bootEmptyTitle: '当前为原厂 Android 引导',
    bootEmptyDesc: '尚未安装多系统引导到 BOOT；安装完成后此处将自动同步已装入的系统条目',
    bootEmptyMigrateTitle: '当前为 SunUEFI 合体引导',
    bootEmptyMigrateDesc: '尚未升级至 MultiBoot v2；点击上方「立即升级」完成迁移后，此处将同步全部系统条目',
    bootEmptyForeignTitle: '检测到不支持的外部引导',
    bootEmptyForeignDesc: '为保证安全，请先刷回同版本原厂 BOOT 后再安装 MultiBoot v2',
    chipStagedCount: '待装 {n} UEFI',
    chipStagedEmpty: '未选 UEFI',
    actHide: '在选单中隐藏',
    actShow: '在选单中显示',
    actUpgrade: '升级 UEFI 镜像',
    actRemove: '移除条目',
    addModalTitle: '新增 OS / UEFI 条目',
    customUefiLbl: '导入 UEFI / 系统镜像',
    customUefiHint: '自动识别 .uefi / SunUEFI 合体或 Fastboot 镜像 / AuxiliaryOS .img / 自带 BootShim 的 UEFI 镜像（含 ANDROID! 封装）',
    pickFileBtn: '从存储选择文件…',
    entryNameLbl: '卡片名称 (最多15字符)',
    entryNameHint: '仅支持 1~15 位英文、数字、空格及 - _ . +',
    nameErrEmpty: '条目名称不能为空',
    nameErrChars: '仅支持英文、数字、空格及 - _ . +（开机选单仅内置 ASCII 矢量字库）',
    nameErrAlnum: '至少需要包含一个英文字母或数字',
    nameErrLen: '条目名称不能超过 15 个字符',
    nameErrReserved: '名称 ANDROID 已保留给默认 Android 系统',
    nameErrDup: '已存在同名条目「{name}」，请换一个名称',
    entryIconLbl: '图标样式',
    directWinOpt: '自动启动 Windows',
    directWinSeconds: 'AuxiliaryOS 菜单显示秒数',
    directWinHint: '0 秒隐藏 AuxiliaryOS 菜单。关闭直启后保留原有菜单。',
    directWinInvalid: '请输入 0 到 60 之间的整数。',
    directWinSettings: 'Windows 直启设置',
    directWinSaved: 'Windows 直启设置已保存',
    directWinLiveOnly: '当前 BOOT 已更新。模块缓存没有相同条目，重新安装多系统时请检查条目。',
    directWinSave: '保存直启设置',
    directWinScriptWarning: '直启脚本需要更新。请保存设置，更新这个条目的脚本。',
    confirmAddBtn: '写入并添加到 BOOT',
    confirmAddStagedBtn: '加入待安装列表',
    upgModalTitle: '升级条目 · {name}',
    upgHint: '自动识别并转换为统一 PIANO-UEFIv1 格式后替换当前条目',
    applyUpgBtn: '应用升级',
    applyUpgStagedBtn: '替换待安装条目',
    restoreBtn: '还原原厂 BOOT',
    restoreDesc: '恢复未修改的官方启动引导',
    pickerTitle: '选择 UEFI / 系统镜像',
    dirDownload: 'Download',
    dirInternal: '内部存储',
    parentDir: '返回上一级',
    dirEmpty: '此目录暂无 .uefi / .img / .bin / .fd 文件',
    dirLoading: '正在读取目录…',
    cancel: '取消',
    confirm: '确认',
    stReady: '多系统 v2 已就绪',
    stStock: '当前为原厂引导',
    stMigrate: '检测到 SunUEFI 合体引导（可无损升级）',
    stMismatch: '内核不一致，请先重启',
    stForeign: '存在不支持的外部引导',
    routeMenu: '多系统选单',
    routeNone: '未安装',
    otaPreTitle: '发现待重启更新 ({slot})',
    otaPreDesc: '重启前预装，更新后无缝保留多系统',
    otaPreBtn: '预装到 {slot}',
    otaPrePatchedTitle: '非活动槽位 ({slot}) 已预装',
    otaPrePatchedDesc: '引导组件、条目和启动设置已同步',
    otaPreStaleTitle: '非活动槽位 ({slot}) 待同步',
    otaPreStaleDesc: '引导组件、条目或启动设置已与当前槽位不同。切换槽位前可以重新同步。',
    otaPreStaleBtn: '同步 {slot}',
    otaRestoreBtn: '撤销预装',
    otaRestoreTitle: '撤销 {slot} 的预装？',
    otaRestoreBody: '将非活动槽位的 BOOT 恢复为原厂镜像。',
    otaRestoreOk: '已还原 {slot} 的原厂 BOOT',
    otaInProgTitle: '系统更新写入中 ({slot})…',
    otaInProgDesc: '请等系统提示重启后再点刷新',
    otaPostTitle: '系统已更新为原厂引导',
    otaPostDesc: '一键恢复写入已缓存的 {count} 个条目（{names}）到槽位 {slot}',
    otaPostBtn: '一键恢复',
    otaPostConfirmTitle: '恢复 MultiBoot v2 到槽位 {slot}？',
    otaPostConfirmBody: '将保留当前 Android 原厂内核并恢复写入 {count} 个缓存条目（{names}），写入后自动 96 MB 读回校验。',
    otaNotInstTitle: '尚未安装多系统引导',
    otaNotInstDesc: '已暂存 {count} 个条目（{names}），确认后一键写入槽位 {slot}',
    otaNotInstEmptyDesc: '请先在「条目管理」导入至少一个 UEFI / 系统镜像后再安装',
    otaNotInstBtn: '立即安装',
    otaGoImportBtn: '去导入条目',
    otaMigTitle: '可一键无损升级为 MultiBoot v2',
    otaMigDesc: '已校验原厂内核，升级将自动保留并导入原 SunUEFI 中的 LINUX 条目',
    otaMigStagedDesc: '已校验原厂内核，升级将一并写入「条目管理」中的 {count} 个条目（{names}），并自动保留去重原 SunUEFI 的 LINUX',
    otaMigBtn: '立即升级',
    otaMigConfirmBody: '将无损还原原厂内核并升级至 MultiBoot v2，自动保留并导入原 SunUEFI 中的 LINUX 条目，写入后自动 96 MB 读回校验。',
    otaMigConfirmStagedBody: '将无损还原原厂内核并升级至 MultiBoot v2，一并写入「条目管理」中的 {count} 个条目（{names}）并自动保留去重原 SunUEFI 的 LINUX，写入后自动 96 MB 读回校验。',
    otaMigAutoImportedOk: '已升级至 MultiBoot v2，并自动导入保留条目：{names}',
    otaCoreTitle: '引导组件待同步',
    otaCoreDesc: '检测到 {components} 与当前模块版本不一致；同步后保留全部已安装条目。',
    otaCoreBtn: '同步引导组件',
    otaComponentSelector: '多系统 Selector',
    otaComponentPogo: 'Pogo 键盘固件',
    entryCacheErrorTitle: '引导条目缓存更新失败',
    entryCacheErrorDesc: '无法从当前 BOOT 重建条目缓存。检查可用空间后刷新页面。',
    entrySourceBoot: '从 BOOT 读取',
    installTitle: '安装 / 同步 MultiBoot v2？',
    installBody: '将保留当前 Android 原厂内核并写入最新条目表，写入后自动 96 MB 读回校验。',
    installFirstTitle: '安装 MultiBoot v2 到槽位 {slot}？',
    installFirstBody: '将保留当前 Android 原厂内核并写入已选 {count} 个 UEFI 条目（{names}），写入后自动 96 MB 读回校验。',
    installInactTitle: '预装到非活动槽位 ({slot})？',
    installInactBody: '不影响当前运行槽位，完成后即可放心重启更新。',
    removeTitle: '移除条目 {name}？',
    removeBody: '将从 BOOT 中移除该 UEFI 载荷并释放空间（可随时重新添加）。',
    restoreTitle: '还原原厂 BOOT？',
    restoreBody: '将移除多系统选单，恢复为未修改的官方引导。',
    validating: '正在统一检测 UEFI / 镜像格式…',
    validPrefix: '✓ 已识别 · ',
    invalidPrefix: '✕ 无法识别：',
    working: '正在处理，请勿断电…',
    savedOk: '启动方式已保存',
    hiddenOk: '已更新选单显示状态',
    hiddenEntryOk: '已隐藏 {name}（开机选单中不显示）',
    shownEntryOk: '已恢复显示 {name}',
    addedOk: '已添加新条目并写入 BOOT',
    upgradedOk: '条目 UEFI 已升级完成',
    removedOk: '已移除条目并释放 BOOT 空间',
    stagedAddedOk: '已加入待安装列表',
    stagedRemovedOk: '已从待安装列表移除',
    stagedUpgradedOk: '已更新待安装条目',
    rebooting: '正在重启…',
    installOk: 'MultiBoot v2 已就绪',
    installInactOk: '非活动槽位 {slot} 已预装完成',
    restoreOk: '已还原原厂 BOOT',
    needManager: '请在 KernelSU / SukiSU / Magisk 中打开',
    timeout: '操作超时，请重试',
    failed: '操作失败',
    progWorkingBtn: '处理中，请勿断电…',
    progDoneBtn: '完成',
    progCloseBtn: '关闭',
    progInit: '正在初始化操作…',
    progOpSave: '保存开机方式',
    progOpReboot: '保存开机方式并重启',
    progOpVis: '切换选单显示状态',
    progOpAdd: '新增系统条目',
    progOpUpg: '升级系统条目',
    progOpRemove: '移除系统条目',
    progOpInstall: '安装 / 同步 MultiBoot v2',
    progOpInact: '预装非活动槽位 ({slot})',
    progOpRestore: '还原原厂 BOOT',
  },
  en: {
    subtitle: 'Xiaomi Pad 8 Pro · MultiBoot v2',
    reading: 'Loading…',
    deepChecking: 'Checking OTA & integrity…',
    slotPrefix: 'Slot ',
    navBoot: 'Boot',
    navEntries: 'Entries',
    bootCapLbl: 'BOOT Partition Space (96 MB)',
    bootTitle: 'Default Boot Entry',
    bootSub: 'Choose what starts by default on next boot',
    bootVolHint: 'Press any volume key after the boot logo appears to enter the multi-boot menu',
    usbChargerTitle: 'Auto Off-Mode Charging on Plug-In',
    usbChargerDesc: 'Enter stock charging screen when plugged in after shutdown from any OS (power key boots normally)',
    usbChargerNeedCore: 'Installed MultiBoot Selector differs from this module. Sync boot components above to enable.',
    usbChargerChecking: 'Checking boot component version…',
    usbChargerOnOk: 'Enabled auto off-mode charging on USB plug-in',
    usbChargerOffOk: 'Disabled auto off-mode charging (stock auto-boot on plug-in)',
    gotoEntries: 'Manage ›',
    gotoEntriesImport: 'Go to Entries to Import',
    gotoEntriesManage: 'Manage Staged Entries',
    capStagedNote: 'Not flashed yet · {count} staged ({size}). Tap "{action}" above to write BOOT.',
    capStagedNoActionNote: 'Not flashed yet · {count} staged ({size}).',
    capEmptyNote: 'MultiBoot not installed yet · Tap "+ Add" below to import your first UEFI / OS image.',
    capEmptyMigrateNote: 'SunUEFI combined BOOT detected · Tap "Upgrade Now" above to keep LINUX, or tap "+ Add" below for more entries.',
    capForeignNote: 'Unsupported external wrapper detected. Flash the matching stock BOOT before installing MultiBoot v2.',
    optMenu: 'Multi-Boot Menu',
    optMenuDesc: 'Auto Android in 5s',
    routeDefaultPrefix: 'Default ',
    tileKindAndroid: 'Stock Android GKI',
    tileKindAuxos: 'AuxiliaryOS · Windows',
    tileKindSunuefi: 'SunUEFI · Linux',
    tileKindUefi: 'UEFI Image',
    tileHiddenDesc: 'Hidden in menu (still starts directly as default)',
    saveOnly: 'Save',
    saveReboot: 'Save & Reboot',
    entriesTitle: 'OS Entries & Unified UEFI Manager',
    entriesSub: 'Add/remove entries, instant show/hide, upgrade any UEFI / AuxOS',
    entriesSubStaging: 'Import UEFI / OS images before install ({count} selected · ~{size}, not flashed yet)',
    entriesSubStagingEmpty: 'No entries selected yet. Tap "+ Add" to import a .uefi / SunUEFI / AuxiliaryOS / UEFI image.',
    entriesSubMigrateEmpty: 'Tap "Upgrade Now" above to keep the SunUEFI LINUX entry, or tap "+ Add" to stage more images.',
    entriesSubForeign: 'Unsupported external BOOT wrapper detected. Flash stock BOOT before editing or installing.',
    addEntryBtn: '+ Add',
    androidFixedDesc: 'Stock Android GKI kernel · Always included',
    hiddenTag: 'Hidden',
    stagedTag: 'Staged',
    bootEmptyTitle: 'Running Stock Android BOOT',
    bootEmptyDesc: 'MultiBoot is not installed yet. Boot targets will sync automatically after installation.',
    bootEmptyMigrateTitle: 'Running SunUEFI Combined BOOT',
    bootEmptyMigrateDesc: 'Not upgraded to MultiBoot v2 yet. Tap "Upgrade Now" above to migrate and sync all boot entries here.',
    bootEmptyForeignTitle: 'Unsupported External BOOT Wrapper',
    bootEmptyForeignDesc: 'For safety, flash the matching stock BOOT before installing MultiBoot v2.',
    chipStagedCount: '{n} UEFI staged',
    chipStagedEmpty: 'No UEFI selected',
    actHide: 'Hide from menu',
    actShow: 'Show in menu',
    actUpgrade: 'Upgrade UEFI image',
    actRemove: 'Remove entry',
    addModalTitle: 'Add OS / UEFI Entry',
    customUefiLbl: 'Import a UEFI / OS Image',
    customUefiHint: 'Auto-detects .uefi / SunUEFI combined or Fastboot .img / AuxiliaryOS .img / UEFI images with BootShim (raw or ANDROID!)',
    pickFileBtn: 'Choose File from Storage…',
    entryNameLbl: 'Card Name (max 15 chars)',
    entryNameHint: '1–15 ASCII chars: A–Z, 0–9, space, - _ . +',
    nameErrEmpty: 'Entry name cannot be empty',
    nameErrChars: 'Allowed: A–Z, 0–9, space, - _ . + (Pre-UEFI uses ASCII vector font)',
    nameErrAlnum: 'Must include at least one letter or digit',
    nameErrLen: 'Name cannot exceed 15 characters',
    nameErrReserved: '"ANDROID" is reserved for Entry 0',
    nameErrDup: 'Entry "{name}" already exists',
    entryIconLbl: 'Icon Style',
    directWinOpt: 'Start Windows automatically',
    directWinSeconds: 'AuxiliaryOS menu duration in seconds',
    directWinHint: 'Use 0 to hide the AuxiliaryOS menu. Turning off direct boot keeps the original menu.',
    directWinInvalid: 'Enter a whole number from 0 to 60.',
    directWinSettings: 'Windows direct boot settings',
    directWinSaved: 'Windows direct boot settings saved',
    directWinLiveOnly: 'Current BOOT updated. No matching cached entry was found. Check your entries before reinstalling.',
    directWinSave: 'Save direct boot settings',
    directWinScriptWarning: 'The direct boot script needs an update. Save to update this entry.',
    confirmAddBtn: 'Import & Write to BOOT',
    confirmAddStagedBtn: 'Add to Install Queue',
    upgModalTitle: 'Upgrade Entry · {name}',
    upgHint: 'Auto-detects and converts to unified PIANO-UEFIv1 container',
    applyUpgBtn: 'Apply Upgrade',
    applyUpgStagedBtn: 'Update Staged Entry',
    restoreBtn: 'Restore Stock BOOT',
    restoreDesc: 'Remove MultiBoot and restore stock image',
    pickerTitle: 'Choose UEFI / OS Image',
    dirDownload: 'Download',
    dirInternal: 'Storage',
    parentDir: 'Parent Folder',
    dirEmpty: 'No .uefi / .img / .bin / .fd files here',
    dirLoading: 'Loading folder…',
    cancel: 'Cancel',
    confirm: 'Confirm',
    stReady: 'MultiBoot v2 Ready',
    stStock: 'Stock BOOT',
    stMigrate: 'SunUEFI Combined Boot Detected',
    stMismatch: 'Kernel Mismatch — Reboot First',
    stForeign: 'Unsupported External Wrapper',
    routeMenu: 'Multi-Boot Menu',
    routeNone: 'Not Installed',
    otaPreTitle: 'Pending OTA Update ({slot})',
    otaPreDesc: 'Patch before rebooting to keep MultiBoot',
    otaPreBtn: 'Patch {slot}',
    otaPrePatchedTitle: 'Inactive Slot ({slot}) Patched',
    otaPrePatchedDesc: 'Boot components, entries and boot settings are in sync',
    otaPreStaleTitle: 'Inactive Slot ({slot}) Out of Sync',
    otaPreStaleDesc: 'Boot components, entries or boot settings differ from the active slot. Sync again before switching slots.',
    otaPreStaleBtn: 'Sync {slot}',
    otaRestoreBtn: 'Undo patch',
    otaRestoreTitle: 'Undo patch on {slot}?',
    otaRestoreBody: 'Restore the original stock BOOT on the inactive slot.',
    otaRestoreOk: 'Stock BOOT restored on {slot}',
    otaInProgTitle: 'OTA Installing ({slot})…',
    otaInProgDesc: 'Wait until system prompts to reboot',
    otaPostTitle: 'Stock BOOT After Update',
    otaPostDesc: 'Restore {count} cached entries ({names}) to slot {slot} in one tap',
    otaPostBtn: 'Restore Now',
    otaPostConfirmTitle: 'Restore MultiBoot v2 to Slot {slot}?',
    otaPostConfirmBody: 'Wraps stock Android kernel with {count} cached entries ({names}) and verifies full 96 MB readback.',
    otaNotInstTitle: 'MultiBoot Not Installed Yet',
    otaNotInstDesc: '{count} staged entries ({names}) ready — write MultiBoot v2 to slot {slot}',
    otaNotInstEmptyDesc: 'Import at least one UEFI / OS image on the Entries page before installing',
    otaNotInstBtn: 'Install Now',
    otaGoImportBtn: 'Go to Entries',
    otaMigTitle: 'Ready to Upgrade to MultiBoot v2',
    otaMigDesc: 'Stock kernel verified; upgrading automatically preserves and imports the SunUEFI LINUX entry',
    otaMigStagedDesc: 'Stock kernel verified; upgrading writes {count} staged entries ({names}) and keeps/deduplicates the SunUEFI LINUX entry',
    otaMigBtn: 'Upgrade Now',
    otaMigConfirmBody: 'Losslessly upgrades to MultiBoot v2 while automatically preserving and importing the SunUEFI LINUX entry, with full 96 MB readback verification.',
    otaMigConfirmStagedBody: 'Losslessly upgrades to MultiBoot v2, writes {count} staged entries ({names}) while keeping/deduplicating the SunUEFI LINUX entry, and verifies full 96 MB readback.',
    otaMigAutoImportedOk: 'Upgraded to MultiBoot v2 and auto-imported: {names}',
    otaCoreTitle: 'Boot Components Out of Sync',
    otaCoreDesc: '{components} in BOOT differs from this module. Syncing keeps all installed entries.',
    otaCoreBtn: 'Sync Boot Components',
    otaComponentSelector: 'MultiBoot Selector',
    otaComponentPogo: 'Pogo keyboard firmware',
    entryCacheErrorTitle: 'Could Not Refresh the Entry Cache',
    entryCacheErrorDesc: 'The entry cache could not be rebuilt from BOOT. Check available storage and refresh.',
    entrySourceBoot: 'Read from BOOT',
    installTitle: 'Install / Sync MultiBoot v2?',
    installBody: 'Wraps stock BOOT with 96 MB readback verification.',
    installFirstTitle: 'Install MultiBoot v2 to Slot {slot}?',
    installFirstBody: 'Wraps stock Android kernel with {count} selected UEFI entries ({names}) and verifies full 96 MB readback.',
    installInactTitle: 'Patch Inactive Slot ({slot})?',
    installInactBody: 'Active slot stays untouched. Safe to reboot after.',
    removeTitle: 'Remove {name}?',
    removeBody: 'Removes this UEFI payload from BOOT and frees space.',
    restoreTitle: 'Restore Stock BOOT?',
    restoreBody: 'Removes MultiBoot and restores original stock BOOT.',
    validating: 'Inspecting UEFI / OS image…',
    validPrefix: '✓ Valid · ',
    invalidPrefix: '✕ Invalid: ',
    working: 'Processing, keep device powered…',
    savedOk: 'Boot mode saved',
    hiddenOk: 'Menu visibility updated',
    hiddenEntryOk: 'Hidden {name} from boot menu',
    shownEntryOk: 'Showing {name} in boot menu',
    addedOk: 'Entry added and written to BOOT',
    upgradedOk: 'Entry UEFI upgraded',
    removedOk: 'Entry removed and BOOT space freed',
    stagedAddedOk: 'Added to install queue',
    stagedRemovedOk: 'Removed from install queue',
    stagedUpgradedOk: 'Staged entry updated',
    rebooting: 'Rebooting…',
    installOk: 'MultiBoot v2 ready',
    installInactOk: 'Inactive slot {slot} patched',
    restoreOk: 'Stock BOOT restored',
    needManager: 'Open inside KernelSU / SukiSU / Magisk',
    timeout: 'Timed out',
    failed: 'Action failed',
    progWorkingBtn: 'Processing, keep powered…',
    progDoneBtn: 'Done',
    progCloseBtn: 'Close',
    progInit: 'Initializing operation…',
    progOpSave: 'Saving Boot Mode',
    progOpReboot: 'Saving Boot Mode & Rebooting',
    progOpVis: 'Updating Menu Visibility',
    progOpAdd: 'Adding OS / UEFI Entry',
    progOpUpg: 'Upgrading Entry UEFI',
    progOpRemove: 'Removing OS Entry',
    progOpInstall: 'Installing / Syncing MultiBoot v2',
    progOpInact: 'Patching Inactive Slot ({slot})',
    progOpRestore: 'Restoring Stock BOOT',
  }
};

const ICON_SVG = {
  menu: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="4" width="7.5" height="16" rx="2"/><rect x="13.5" y="4" width="7.5" height="16" rx="2"/></svg>',
  android: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><rect x="5" y="2.5" width="14" height="19" rx="3"/><line x1="10" y1="18" x2="14" y2="18"/></svg>',
  windows: '<svg viewBox="0 0 24 24" fill="currentColor"><path d="M3 4.5l8-1.1v7.8H3V4.5zm9-1.2L21 2v9.2h-9V3.3zM3 12.2h8v7.8l-8-1.1v-6.7zm9 0h9V21.5l-9-1.3v-8z"/></svg>',
  linux: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><rect x="3" y="4" width="18" height="16" rx="3"/><polyline points="7 9 11 12 7 15"/><line x1="13" y1="15" x2="17" y2="15"/></svg>',
  macos: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><path d="M18 3a3 3 0 0 0-3 3v12a3 3 0 0 0 3 3 3 3 0 0 0 3-3 3 3 0 0 0-3-3H6a3 3 0 0 0-3 3 3 3 0 0 0 3 3 3 3 0 0 0 3-3V6a3 3 0 0 0-3-3 3 3 0 0 0-3 3 3 3 0 0 0 3 3h12a3 3 0 0 0 3-3 3 3 0 0 0-3-3z"/></svg>',
  uefi: '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="1.9" stroke-linecap="round" stroke-linejoin="round"><rect x="6" y="6" width="12" height="12" rx="2"/><path d="M9 2v4M15 2v4M9 18v4M15 18v4M2 9h4M2 15h4M18 9h4M18 15h4"/></svg>',
};

const SVG_EYE = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M1 12s4-8 11-8 11 8 11 8-4 8-11 8-11-8-11-8z"/><circle cx="12" cy="12" r="3"/></svg>';
const SVG_EYE_OFF = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M17.94 17.94A10.07 10.07 0 0 1 12 20c-7 0-11-8-11-8a18.45 18.45 0 0 1 5.06-5.94M9.9 4.24A9.12 9.12 0 0 1 12 4c7 0 11 8 11 8a18.5 18.5 0 0 1-2.16 3.19"/><line x1="1" y1="1" x2="23" y2="23"/></svg>';
const SVG_UPGRADE = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M21 15v4a2 2 0 0 1-2 2H5a2 2 0 0 1-2-2v-4"/><polyline points="17 8 12 3 7 8"/><line x1="12" y1="3" x2="12" y2="15"/></svg>';
const SVG_TRASH = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="3 6 5 6 21 6"/><path d="M19 6l-1 14a2 2 0 0 1-2 2H8a2 2 0 0 1-2-2L5 6"/><path d="M10 11v6M14 11v6"/></svg>';
const SVG_FOLDER = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M22 19a2 2 0 0 1-2 2H4a2 2 0 0 1-2-2V5a2 2 0 0 1 2-2h5l2 3h9a2 2 0 0 1 2 2z"/></svg>';
const SVG_UP = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><polyline points="15 18 9 12 15 6"/></svg>';
const SVG_FILE = '<svg viewBox="0 0 24 24" fill="none" stroke="currentColor" stroke-width="2" stroke-linecap="round" stroke-linejoin="round"><path d="M14 2H6a2 2 0 0 0-2 2v16a2 2 0 0 0 2 2h12a2 2 0 0 0 2-2V8z"/><polyline points="14 2 14 8 20 8"/></svg>';

const ICON_CLS = { menu: 'menu-ic', android: 'and-ic', windows: 'win-ic', linux: 'lin-ic', macos: 'mac-ic', uefi: 'uefi-ic' };
const ICON_ACCENT = { android: '3DDC84', windows: '38BDF8', linux: 'F59E0B', macos: '60A5FA', uefi: 'A855F7' };
const KIND_LABEL = { android: 'GKI', auxos: 'AUXOS', uefi_sunuefi: 'SUNUEFI', uefi_raw: 'UEFI' };

let lang = (navigator.language || '').toLowerCase().startsWith('en') ? 'en' : 'zh';
let activePage = 'boot'; /* 'boot' (default) | 'entries' */
let cbCounter = 0;
let curStatus = null;
let selectedTarget = 'menu'; /* 'menu' or 'entry:0'..'entry:5' */
let busy = false;
let deepLoading = false;
let pendingModalFn = null;
let pendingOtaFn = null;
let curBrowseDir = '/sdcard/Download';
let pickerCallback = null;

/* Add Entry modal state */
let addFile = null; /* { path, name, info } */
let addSelectedIcon = 'uefi';

/* Upgrade Entry modal state */
let upgTarget = null; /* { id, name, icon, path, fileName, info } */

const $ = (id) => document.getElementById(id);
const t = (k) => (I18N[lang] && I18N[lang][k]) || k;
const fmt = (k, map) => {
  let s = t(k);
  Object.keys(map || {}).forEach((key) => { s = s.replace(new RegExp('\\{' + key + '\\}', 'g'), map[key]); });
  return s;
};
const fmtSize = (b) => {
  const n = Number(b || 0);
  return n >= 1048576 ? (n / 1048576).toFixed(1) + ' MB' : (n / 1024).toFixed(0) + ' KB';
};

function shellQuote(s) {
  return "'" + String(s).replace(/'/g, "'\\''") + "'";
}

function showToast(msg, kind) {
  const el = $('toast');
  if (!msg) { el.className = 'toast hidden'; el.textContent = ''; return; }
  el.className = 'toast' + (kind ? ' ' + kind : '');
  el.textContent = msg;
}

function execAction(action, ...args) {
  if (!window.ksu || typeof window.ksu.exec !== 'function') {
    return Promise.reject(new Error(t('needManager')));
  }
  let cmd = MODULE_ACTION + ' ' + action;
  args.forEach((a) => {
    if (a !== undefined && a !== null) cmd += ' ' + shellQuote(a);
  });
  return new Promise((resolve, reject) => {
    const cb = 'piano_mb_cb_' + (++cbCounter);
    const ms = action === 'quick-status' ? 45000
      : (action === 'fast-status' || action === 'browse-dir' || action === 'set-hidden' || action === 'switch' || action === 'start-op' || action === 'poll-op') ? 15000 : 180000;
    const timer = setTimeout(() => { delete window[cb]; reject(new Error(t('timeout'))); }, ms);
    window[cb] = (code, stdout, stderr) => {
      clearTimeout(timer);
      delete window[cb];
      const text = String(stdout || '').trim();
      if (Number(code) !== 0) {
        try {
          const parsed = JSON.parse(text);
          if (parsed && typeof parsed.valid === 'boolean') { resolve(parsed); return; }
        } catch (_) {}
        reject(new Error(String(stderr || text || t('failed')).trim()));
        return;
      }
      try { resolve(JSON.parse(text)); }
      catch (_) { reject(new Error(text || t('failed'))); }
    };
    const run = () => {
      try { window.ksu.exec(cmd, '{}', cb); }
      catch (e) { clearTimeout(timer); delete window[cb]; reject(e); }
    };
    if (typeof requestAnimationFrame === 'function') requestAnimationFrame(() => requestAnimationFrame(run));
    else run();
  });
}

function setBusy(v) {
  busy = v;
  renderState();
}

function switchPage(page) {
  activePage = (page === 'entries') ? 'entries' : 'boot';
  const isBoot = activePage === 'boot';
  $('page-boot').classList.toggle('hidden', !isBoot);
  $('page-entries').classList.toggle('hidden', isBoot);
  $('tab-boot').classList.toggle('active', isBoot);
  $('tab-boot').setAttribute('aria-selected', isBoot ? 'true' : 'false');
  $('tab-entries').classList.toggle('active', !isBoot);
  $('tab-entries').setAttribute('aria-selected', !isBoot ? 'true' : 'false');
  renderState();
}

function applyI18n() {
  document.documentElement.lang = lang === 'zh' ? 'zh-CN' : 'en';
  $('btn-lang').textContent = lang === 'zh' ? 'EN' : '中文';
  document.querySelectorAll('[data-i18n]').forEach((el) => {
    const k = el.getAttribute('data-i18n');
    if (I18N[lang][k]) el.textContent = I18N[lang][k];
  });
  renderState();
}

function installedEntries(st) {
  if (!st || !st.wrapped || !Array.isArray(st.entries)) return [];
  return st.entries;
}

function mergedEntries(st) {
  if (!st) return [];
  const live = installedEntries(st);
  const cfgs = Array.isArray(st.config_entries) ? st.config_entries : [];
  if (st.wrapped && live.length > 0) {
    // An offline BOOT can have a different entry order and different files.
    const configMatches = !st.partial && st.same_entries === true;
    return live.map((e) => {
      const cfg = configMatches && e.id > 0 ? cfgs.find((c) => c.id === e.id && c.name === e.name) : null;
      return Object.assign({}, e, {
        key: cfg ? cfg.key : (e.id === 0 ? 'android' : 'e' + e.id),
        source_label: cfg ? cfg.source_label : '',
        staged: false,
      });
    });
  }
  /* Not wrapped yet: show Android + editable staging queue from config_entries */
  const out = [{ id: 0, key: 'android', name: 'ANDROID', kind: 'android', icon: 'android', accent: '#3ddc84', hidden: false, payload_bytes: 0, staged: false }];
  cfgs.forEach((c) => {
    out.push({
      id: c.id, key: c.key, name: c.name, kind: c.kind || 'uefi_raw', icon: c.icon, accent: c.accent,
      hidden: false, payload_bytes: c.bytes || 0,
      source_label: c.source_label || '',
      staged: true,
    });
  });
  return out;
}

function entrySourceText(entry) {
  if (/^boot-[0-9a-f]{32}-[1-5]\.uefi$/.test(entry.source_label || '')) {
    return t('entrySourceBoot');
  }
  return entry.source_label || '';
}

function bootTileDesc(entry) {
  if (entry.hidden) return t('tileHiddenDesc');
  if (entry.kind === 'android') return t('tileKindAndroid');
  if (entry.kind === 'auxos') return t('tileKindAuxos');
  if (entry.kind === 'uefi_sunuefi') return t('tileKindSunuefi');
  return t('tileKindUefi');
}

function renderBootModes(st) {
  const grid = $('mode-grid');
  grid.innerHTML = '';
  const live = installedEntries(st);
  const actionBar = $('boot-action-bar');
  const volHint = $('boot-vol-hint');
  const usbRow = $('boot-usb-chg-row');
  const usbChk = $('chk-usb-charger');

  /* Boot mode list is strictly bound to entries actually installed in BOOT */
  if (!st || !st.wrapped || live.length === 0) {
    if (actionBar) actionBar.classList.add('hidden');
    if (volHint) volHint.classList.add('hidden');
    if (usbRow) usbRow.classList.add('hidden');
    const foreignBlocked = !!(st && st.foreign_wrapper && !st.foreign_restorable);
    const isMigrate = !!(st && st.ota_state === 'migrate_multiboot');
    const cfgs = (st && Array.isArray(st.config_entries)) ? st.config_entries : [];
    const empty = document.createElement('div');
    empty.className = 'mode-empty';
    empty.innerHTML =
      '<div class="mode-empty-top">' +
      '<div class="tile-icon and-ic" aria-hidden="true">' + ICON_SVG.android + '</div>' +
      '<div class="tile-copy"><strong></strong><span class="tile-desc"></span></div>' +
      '</div>';
    empty.querySelector('strong').textContent = foreignBlocked
      ? t('bootEmptyForeignTitle')
      : isMigrate
        ? t('bootEmptyMigrateTitle')
        : t('bootEmptyTitle');
    empty.querySelector('.tile-desc').textContent = foreignBlocked
      ? t('bootEmptyForeignDesc')
      : isMigrate
        ? t('bootEmptyMigrateDesc')
        : t('bootEmptyDesc');
    if (st && !st.wrapped && !foreignBlocked) {
      const goBtn = document.createElement('button');
      goBtn.type = 'button';
      goBtn.className = 'btn soft full';
      goBtn.textContent = cfgs.length > 0 ? t('gotoEntriesManage') : t('gotoEntriesImport');
      goBtn.addEventListener('click', () => switchPage('entries'));
      empty.appendChild(goBtn);
    }
    grid.appendChild(empty);
    return;
  }

  if (actionBar) actionBar.classList.remove('hidden');
  if (usbRow && usbChk) {
    const selChecking = typeof st.same_selector !== 'boolean';
    const selMatched = st.same_selector === true;
    const curOn = !!st.usb_charger_mode;
    const canToggleUsb = !busy && st.wrapped && !selChecking && (selMatched || curOn);
    usbRow.classList.remove('hidden');
    usbRow.classList.toggle('disabled', !canToggleUsb);
    usbChk.checked = curOn;
    usbChk.disabled = !canToggleUsb;
    const descEl = $('usb-charger-desc');
    if (descEl) {
      descEl.textContent = selChecking
        ? t('usbChargerChecking')
        : (!selMatched ? t('usbChargerNeedCore') : t('usbChargerDesc'));
    }
  }

  /* Ensure selectedTarget still exists in live BOOT entries */
  if (selectedTarget !== 'menu' && !live.some((e) => ('entry:' + e.id) === selectedTarget)) {
    selectedTarget = 'menu';
  }
  if (volHint) volHint.classList.toggle('hidden', selectedTarget === 'menu');

  const disabled = busy || !st.wrapped;

  const makeTile = (targetKey, iconKey, title, desc, isHidden) => {
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'mode-tile';
    btn.setAttribute('role', 'radio');
    btn.setAttribute('data-target', targetKey);
    btn.setAttribute('aria-checked', selectedTarget === targetKey ? 'true' : 'false');
    btn.disabled = disabled;
    const ic = ICON_SVG[iconKey] || ICON_SVG.uefi;
    const cls = ICON_CLS[iconKey] || 'uefi-ic';
    btn.innerHTML =
      '<div class="tile-icon ' + cls + '" aria-hidden="true">' + ic + '</div>' +
      '<div class="tile-copy"><div class="tile-title-row"><strong></strong></div><span class="tile-desc"></span></div>' +
      '<span class="radio-dot"></span>';
    btn.querySelector('strong').textContent = title;
    if (isHidden) {
      const hb = document.createElement('span');
      hb.className = 'badge warn';
      hb.textContent = t('hiddenTag');
      btn.querySelector('.tile-title-row').appendChild(hb);
    }
    btn.querySelector('.tile-desc').textContent = desc;
    btn.addEventListener('click', () => {
      if (btn.disabled) return;
      selectedTarget = targetKey;
      renderState();
    });
    return btn;
  };

  grid.appendChild(makeTile('menu', 'menu', t('optMenu'), t('optMenuDesc'), false));
  live.forEach((e) => {
    const tKey = 'entry:' + e.id;
    grid.appendChild(makeTile(tKey, e.icon, e.name, bootTileDesc(e), !!e.hidden));
  });
}

function renderEntriesList(st, entries, canMutate, canSwitch) {
  const list = $('entries-list');
  list.innerHTML = '';
  const isWrapped = !!(st && st.wrapped);

  entries.forEach((e) => {
    const row = document.createElement('div');
    row.className = 'entry-row' + (e.hidden ? ' is-hidden' : '');

    const ic = ICON_SVG[e.icon] || ICON_SVG.uefi;
    const cls = ICON_CLS[e.icon] || 'uefi-ic';
    const icDiv = document.createElement('div');
    icDiv.className = 'tile-icon ' + cls;
    icDiv.innerHTML = ic;
    row.appendChild(icDiv);

    const info = document.createElement('div');
    info.className = 'entry-info';
    const tline = document.createElement('div');
    tline.className = 'entry-title-line';
    const nm = document.createElement('strong');
    nm.textContent = e.name;
    tline.appendChild(nm);

    const kb = document.createElement('span');
    kb.className = 'badge' + (e.id === 0 ? ' muted' : '');
    kb.textContent = KIND_LABEL[e.kind] || 'UEFI';
    tline.appendChild(kb);

    if (e.staged) {
      const sb = document.createElement('span');
      sb.className = 'badge staged';
      sb.textContent = t('stagedTag');
      tline.appendChild(sb);
    }

    if (e.hidden) {
      const hb = document.createElement('span');
      hb.className = 'badge warn';
      hb.textContent = t('hiddenTag');
      tline.appendChild(hb);
    }
    info.appendChild(tline);

    const meta = document.createElement('span');
    meta.className = 'entry-meta';
    if (e.id === 0) {
      meta.textContent = t('androidFixedDesc');
    } else {
      const srcTxt = entrySourceText(e);
      meta.textContent = [fmtSize(e.payload_bytes), srcTxt].filter(Boolean).join(' · ');
    }
    info.appendChild(meta);
    row.appendChild(info);

    if (e.id > 0) {
      const acts = document.createElement('div');
      acts.className = 'entry-acts';

      /* 1. Instant Show / Hide toggle (only when installed in BOOT) */
      if (isWrapped) {
        const bVis = document.createElement('button');
        bVis.type = 'button';
        bVis.className = 'act-btn' + (e.hidden ? ' active' : '');
        bVis.title = e.hidden ? t('actShow') : t('actHide');
        bVis.innerHTML = e.hidden ? SVG_EYE_OFF : SVG_EYE;
        bVis.disabled = !canSwitch;
        bVis.addEventListener('click', () => toggleEntryHidden(e));
        acts.appendChild(bVis);
      }

      if (e.kind === 'auxos') {
        const bDirect = document.createElement('button');
        bDirect.type = 'button';
        bDirect.className = 'act-btn';
        bDirect.title = t('directWinSettings');
        bDirect.setAttribute('aria-label', t('directWinSettings'));
        bDirect.textContent = '⚙';
        bDirect.disabled = !canMutate;
        bDirect.addEventListener('click', () => openWindowsDirectSettings(e));
        acts.appendChild(bDirect);
      }

      /* 2. Upgrade UEFI */
      const bUpg = document.createElement('button');
      bUpg.type = 'button';
      bUpg.className = 'act-btn';
      bUpg.title = t('actUpgrade');
      bUpg.innerHTML = SVG_UPGRADE;
      bUpg.disabled = !canMutate;
      bUpg.addEventListener('click', () => startUpgradeEntry(e));
      acts.appendChild(bUpg);

      /* 3. Remove Entry */
      const bRem = document.createElement('button');
      bRem.type = 'button';
      bRem.className = 'act-btn danger';
      bRem.title = t('actRemove');
      bRem.innerHTML = SVG_TRASH;
      bRem.disabled = !canMutate;
      bRem.addEventListener('click', () => triggerRemoveEntry(e));
      acts.appendChild(bRem);

      row.appendChild(acts);
    }

    list.appendChild(row);
  });

}

function renderState() {
  const dot = $('status-dot');
  const head = $('status-headline');
  const otaCard = $('ota-card');
  const otaTitle = $('ota-title');
  const otaDesc = $('ota-desc');
  const otaBtn = $('btn-ota-action');
  const otaRestoreBtn = $('btn-ota-restore');

  otaCard.className = 'card ota-card hidden';
  otaBtn.classList.add('hidden');
  otaRestoreBtn.classList.add('hidden');
  pendingOtaFn = null;

  const st = curStatus;
  const foreignBlocked = st && st.foreign_wrapper && !st.foreign_restorable;
  const otaState = st ? (st.ota_state || 'none') : 'none';
  const entries = mergedEntries(st);
  const cfgEntries = (st && Array.isArray(st.config_entries)) ? st.config_entries : [];
  const cfgBytes = cfgEntries.reduce((acc, c) => acc + Number(c.bytes || 0), 0);
  const cfgNames = cfgEntries.map((c) => c.name).join(' / ');

  if (!st) {
    dot.className = 'dot warn'; head.textContent = t('reading');
  } else if (foreignBlocked) {
    dot.className = 'dot err'; head.textContent = t('stForeign');
  } else if (!st.kernel_matches_running) {
    dot.className = 'dot err'; head.textContent = t('stMismatch');
  } else if (st.foreign_wrapper && st.foreign_restorable) {
    dot.className = 'dot warn'; head.textContent = t('stMigrate');
  } else if (st.wrapped) {
    dot.className = 'dot ok'; head.textContent = t('stReady');
  } else {
    dot.className = 'dot warn'; head.textContent = t('stStock');
  }

  const slotTxt = st ? (t('slotPrefix') + st.slot) : '-';
  $('chip-slot').textContent = slotTxt;
  $('cap-slot').textContent = slotTxt;
  let routeTxt = '-';
  if (st) {
    if (!st.wrapped) routeTxt = t('routeNone');
    else if (st.target === 0 || st.target_name === 'menu') routeTxt = t('routeMenu');
    else routeTxt = t('routeDefaultPrefix') + String(st.target_name || '').toUpperCase();
  }
  $('chip-route').textContent = routeTxt;
  const tabBadge = $('tab-entries-badge');
  let countTxt = '-';
  if (!st) {
    countTxt = '-';
    tabBadge.classList.add('hidden');
  } else if (st.wrapped) {
    const n = installedEntries(st).length;
    countTxt = n + ' / 6 OS';
    tabBadge.textContent = n + '/6';
    tabBadge.classList.remove('hidden');
  } else {
    countTxt = cfgEntries.length > 0
      ? fmt('chipStagedCount', { n: cfgEntries.length })
      : t('chipStagedEmpty');
    if (cfgEntries.length > 0) {
      tabBadge.textContent = String(cfgEntries.length);
      tabBadge.classList.remove('hidden');
    } else {
      tabBadge.classList.add('hidden');
    }
  }
  $('chip-count').textContent = countTxt;
  $('cap-count').textContent = countTxt;

  /* Dynamic subtitle for Entries section (staging vs live installed) */
  const subEl = $('entries-sub');
  if (foreignBlocked) {
    subEl.textContent = t('entriesSubForeign');
  } else if (st && !st.wrapped) {
    subEl.textContent = cfgEntries.length > 0
      ? fmt('entriesSubStaging', { count: cfgEntries.length, size: fmtSize(cfgBytes) })
      : (otaState === 'migrate_multiboot' ? t('entriesSubMigrateEmpty') : t('entriesSubStagingEmpty'));
  } else {
    subEl.textContent = t('entriesSub');
  }

  /* 96 MiB Capacity Bar (Entries management page) */
  const capWrap = $('cap-wrap');
  const capNote = $('cap-unwrapped-note');
  if (st && st.wrapped && st.boot_max_bytes > 0) {
    const used = Number(st.boot_used_bytes || 0);
    const maxB = Number(st.boot_max_bytes || 100663296);
    const free = Math.max(0, maxB - used);
    const pct = Math.min(100, Math.round((used / maxB) * 100));
    $('cap-text').textContent = fmtSize(used) + ' / ' + fmtSize(maxB) + ' (' + fmtSize(free) + ' free)';
    $('cap-pct').textContent = pct + '%';
    const fill = $('cap-fill');
    fill.style.width = pct + '%';
    fill.className = 'cap-fill' + (pct >= 88 ? ' warn' : '');
    capWrap.classList.remove('hidden');
    capNote.classList.add('hidden');
  } else {
    capWrap.classList.add('hidden');
    if (st && !st.wrapped) {
      if (foreignBlocked) {
        capNote.textContent = t('capForeignNote');
      } else if (cfgEntries.length > 0) {
        const topActLbl = !st.kernel_matches_running ? ''
          : otaState === 'migrate_multiboot' ? t('otaMigBtn')
          : otaState === 'post_reboot_ota' ? t('otaPostBtn')
          : otaState === 'not_installed' ? t('otaNotInstBtn')
          : '';
        capNote.textContent = topActLbl
          ? fmt('capStagedNote', { count: cfgEntries.length, size: fmtSize(cfgBytes), action: topActLbl })
          : fmt('capStagedNoActionNote', { count: cfgEntries.length, size: fmtSize(cfgBytes) });
      } else {
        capNote.textContent = otaState === 'migrate_multiboot' ? t('capEmptyMigrateNote') : t('capEmptyNote');
      }
      capNote.classList.remove('hidden');
    } else {
      capNote.classList.add('hidden');
    }
  }

  /* Dynamic OTA / Install / Migration / Component Update Card */
  let otaNeedsSelection = false;
  const components = bootComponentUpdates(st);
  const cacheFailed = st && st.wrapped && st.same_entries === false;
  if (st) {
    const oSlot = st.other_slot || '';
    if (cacheFailed) {
      otaCard.className = 'card ota-card warn';
      otaTitle.textContent = t('entryCacheErrorTitle');
      otaDesc.textContent = t('entryCacheErrorDesc');
    } else if (otaState === 'pre_reboot_ota' || otaState === 'pre_reboot_ota_candidate') {
      otaCard.className = 'card ota-card';
      otaTitle.textContent = fmt('otaPreTitle', { slot: oSlot });
      otaDesc.textContent = fmt('otaPreDesc', { slot: oSlot });
      otaBtn.textContent = fmt('otaPreBtn', { slot: oSlot });
      otaBtn.classList.remove('hidden');
      pendingOtaFn = triggerInstallInactive;
    } else if (otaState === 'pre_reboot_ota_patched' || otaState === 'pre_reboot_ota_stale') {
      const stale = otaState === 'pre_reboot_ota_stale';
      otaCard.className = stale ? 'card ota-card warn' : 'card ota-card ok';
      otaTitle.textContent = fmt(stale ? 'otaPreStaleTitle' : 'otaPrePatchedTitle', { slot: oSlot });
      otaDesc.textContent = fmt(stale ? 'otaPreStaleDesc' : 'otaPrePatchedDesc', { slot: oSlot });
      otaRestoreBtn.textContent = t('otaRestoreBtn');
      otaRestoreBtn.classList.remove('hidden');
      if (stale) {
        otaBtn.textContent = fmt('otaPreStaleBtn', { slot: oSlot });
        otaBtn.classList.remove('hidden');
        pendingOtaFn = triggerInstallInactive;
      }
    } else if (otaState === 'ota_in_progress') {
      otaCard.className = 'card ota-card warn';
      otaTitle.textContent = fmt('otaInProgTitle', { slot: oSlot });
      otaDesc.textContent = fmt('otaInProgDesc', { slot: oSlot });
    } else if (otaState === 'not_installed') {
      otaCard.className = 'card ota-card';
      otaTitle.textContent = t('otaNotInstTitle');
      otaDesc.textContent = cfgEntries.length > 0
        ? fmt('otaNotInstDesc', { count: cfgEntries.length, names: cfgNames, slot: st.slot || '' })
        : t('otaNotInstEmptyDesc');
      if (cfgEntries.length === 0 && activePage === 'boot') {
        otaBtn.textContent = t('otaGoImportBtn');
        otaBtn.classList.remove('hidden');
        pendingOtaFn = () => switchPage('entries');
        otaNeedsSelection = false;
      } else {
        otaBtn.textContent = t('otaNotInstBtn');
        otaBtn.classList.remove('hidden');
        pendingOtaFn = triggerInstallActive;
        otaNeedsSelection = cfgEntries.length === 0;
      }
    } else if (otaState === 'post_reboot_ota') {
      otaCard.className = 'card ota-card';
      otaTitle.textContent = t('otaPostTitle');
      otaDesc.textContent = cfgEntries.length > 0
        ? fmt('otaPostDesc', { count: cfgEntries.length, names: cfgNames, slot: st.slot || '' })
        : t('otaNotInstEmptyDesc');
      if (cfgEntries.length === 0 && activePage === 'boot') {
        otaBtn.textContent = t('otaGoImportBtn');
        otaBtn.classList.remove('hidden');
        pendingOtaFn = () => switchPage('entries');
        otaNeedsSelection = false;
      } else {
        otaBtn.textContent = t('otaPostBtn');
        otaBtn.classList.remove('hidden');
        pendingOtaFn = triggerInstallActive;
        otaNeedsSelection = cfgEntries.length === 0;
      }
    } else if (otaState === 'migrate_multiboot') {
      otaCard.className = 'card ota-card';
      otaTitle.textContent = t('otaMigTitle');
      otaDesc.textContent = cfgEntries.length > 0
        ? fmt('otaMigStagedDesc', { count: cfgEntries.length, names: cfgNames })
        : t('otaMigDesc');
      otaBtn.textContent = t('otaMigBtn');
      otaBtn.classList.remove('hidden');
      pendingOtaFn = triggerInstallActive;
      otaNeedsSelection = false;
    } else if (components.length && st.kernel_matches_running) {
      otaCard.className = 'card ota-card';
      otaTitle.textContent = t('otaCoreTitle');
      otaDesc.textContent = fmt('otaCoreDesc', { components: components.join(' / ') });
      otaBtn.textContent = t('otaCoreBtn');
      otaBtn.classList.remove('hidden');
      pendingOtaFn = triggerInstallActive;
    }
  }

  const canSwitch = !busy && st && st.wrapped;
  const canWrite = !busy && st && !st.partial && !foreignBlocked && st.kernel_matches_running;
  const canStage = !busy && st && !foreignBlocked;
  const canMutateEntries = (st && st.wrapped) ? canWrite && !cacheFailed : canStage;
  const canInact = !busy && st && st.can_patch_inactive && otaState !== 'ota_in_progress';

  renderBootModes(st);
  renderEntriesList(st, entries, canMutateEntries, canSwitch);

  $('btn-save').disabled = !canSwitch;
  $('btn-reboot').disabled = !canSwitch;
  $('btn-add-entry').disabled = !canMutateEntries || entries.length >= 6;
  $('btn-refresh').disabled = busy || deepLoading;
  $('top-loader').classList.toggle('hidden', !(busy || deepLoading));
  $('top-loader-entries').classList.toggle('hidden', !(busy || deepLoading));
  $('status-sync-lbl').classList.toggle('hidden', !deepLoading);
  const otaNavOnly = cfgEntries.length === 0 && activePage === 'boot' &&
    (otaState === 'not_installed' || otaState === 'post_reboot_ota');
  otaBtn.disabled = otaNavOnly
    ? busy
    : (busy || otaNeedsSelection || (pendingOtaFn === triggerInstallInactive ? !canInact : !canWrite));
  otaRestoreBtn.disabled = !canInact;
  $('sec-restore').classList.toggle('hidden', !(st && st.wrapped));
  $('btn-restore').disabled = !canWrite;
}

/* ============================================================================
 * Unified Progress & Live Log Runner for ALL BOOT-modifying operations
 * ============================================================================ */
let progRunning = false;
let pendingPostOpRefresh = false;
let modalGuardUntil = 0;

function armModalCloseGuard(ms = 500) {
  modalGuardUntil = Math.max(modalGuardUntil, Date.now() + ms);
}

function renderOpLogLines(lines, extraLine) {
  const box = $('prog-log');
  box.innerHTML = '';
  const list = Array.isArray(lines) ? lines : [];
  list.forEach((item) => {
    const div = document.createElement('div');
    const isErr = Number(item.pct) < 0 || String(item.msg || '').startsWith('ERROR:');
    const isOk = Number(item.pct) >= 100;
    div.className = 'log-ln' + (isErr ? ' err' : (isOk ? ' ok' : ''));
    const ts = document.createElement('span');
    ts.className = 'log-ts';
    const pNum = Number(item.pct);
    ts.textContent = pNum < 0 ? '[ERR]' : ('[' + String(pNum).padStart(3, ' ') + '%]');
    div.appendChild(ts);
    div.appendChild(document.createTextNode(String(item.msg || '')));
    box.appendChild(div);
  });
  if (extraLine) {
    const div = document.createElement('div');
    div.className = 'log-ln ' + (extraLine.kind || '');
    const ts = document.createElement('span');
    ts.className = 'log-ts';
    ts.textContent = extraLine.kind === 'err' ? '[ERR]' : (extraLine.kind === 'ok' ? '[100%]' : '[  0%]');
    div.appendChild(ts);
    div.appendChild(document.createTextNode(extraLine.msg));
    box.appendChild(div);
  }
  box.scrollTop = box.scrollHeight;
}

function setProgVisual(state, pct, stepMsg) {
  const sp = $('prog-spinner');
  const bar = $('prog-bar');
  const pctEl = $('prog-pct');
  const stepEl = $('prog-step');
  const btn = $('prog-close');
  const clamped = Math.max(0, Math.min(100, Number(pct || 0)));

  sp.className = 'prog-spinner' + (state === 'ok' ? ' ok' : (state === 'err' ? ' err' : ''));
  bar.className = 'prog-bar' + (state === 'ok' ? ' ok' : (state === 'err' ? ' err' : ''));
  pctEl.className = 'prog-pct' + (state === 'ok' ? ' ok' : (state === 'err' ? ' err' : ''));
  const finalPct = state === 'running' ? Math.max(5, clamped) : (state === 'ok' ? 100 : Math.max(12, clamped));
  bar.style.transition = (state === 'running') ? 'width .18s linear' : 'none';
  bar.style.width = finalPct + '%';
  void bar.offsetWidth;
  pctEl.textContent = (state === 'ok' ? 100 : clamped) + '%';
  if (stepMsg) stepEl.textContent = stepMsg;

  if (state === 'running') {
    btn.disabled = true;
    btn.textContent = t('progWorkingBtn');
  } else {
    btn.disabled = false;
    btn.textContent = state === 'ok' ? t('progDoneBtn') : t('progCloseBtn');
  }
}

function summarizeBootResult(res, fallbackMsg) {
  if (!res || typeof res !== 'object') return fallbackMsg;
  const parts = [fallbackMsg];
  if (typeof res.entry_count === 'number') parts.push(res.entry_count + ' OS');
  if (typeof res.boot_used_bytes === 'number' && typeof res.boot_free_bytes === 'number') {
    parts.push('BOOT ' + fmtSize(res.boot_used_bytes) + ' used / ' + fmtSize(res.boot_free_bytes) + ' free');
  }
  if (typeof res.sequence === 'number' && res.operation === 'set') {
    parts.push('seq=' + res.sequence + ', hidden=0x' + Number(res.hidden_mask || 0).toString(16));
  }
  if (res.packed_sha256) parts.push('sha256=' + String(res.packed_sha256).slice(0, 12) + '…');
  if (res.stock_sha256 && res.operation === 'restore') parts.push('stock=' + String(res.stock_sha256).slice(0, 12) + '…');
  return parts.join(' · ');
}

function closeProgressModal() {
  if (progRunning) return;
  armModalCloseGuard(500);
  $('progress-modal').classList.add('hidden');
  if (pendingPostOpRefresh) {
    pendingPostOpRefresh = false;
    refresh(false);
  }
}

function applyRequestDelta(res) {
  if (!curStatus || !res || typeof res !== 'object') return;
  if (typeof res.target === 'number') curStatus.target = res.target;
  if (typeof res.target_name === 'string') curStatus.target_name = res.target_name;
  if (typeof res.sequence === 'number') curStatus.sequence = res.sequence;
  if (typeof res.hidden_mask === 'number') curStatus.hidden_mask = res.hidden_mask;
  if (typeof res.usb_charger_mode === 'boolean') curStatus.usb_charger_mode = res.usb_charger_mode;
  if (Array.isArray(res.entries) && res.entries.length > 0) curStatus.entries = res.entries;
  const tNum = Number(curStatus.target || 0);
  selectedTarget = tNum === 0 ? 'menu' : ('entry:' + (tNum - 1));
}

function applyHeavyDelta(res, action) {
  if (!curStatus || !res || typeof res !== 'object') return false;
  if (Array.isArray(res.config_entries)) curStatus.config_entries = res.config_entries;
  if (res.staged_only) return true;
  if (action === 'install-inactive' || action === 'restore-inactive') return false;
  if (res.operation === 'restore' || action === 'restore') {
    curStatus.wrapped = false;
    curStatus.partial = false;
    curStatus.foreign_wrapper = false;
    curStatus.foreign_restorable = false;
    curStatus.same_core = false;
    curStatus.same_entries = true;
    curStatus.entries = [];
    curStatus.entry_count = 0;
    curStatus.hidden_mask = 0;
    curStatus.usb_charger_mode = false;
    curStatus.target = 0;
    curStatus.target_name = 'none';
    curStatus.boot_used_bytes = 0;
    curStatus.boot_free_bytes = 0;
    curStatus.ota_state = 'not_installed';
    selectedTarget = 'menu';
    return true;
  }
  if (res.wrapped) {
    curStatus.wrapped = true;
    curStatus.partial = false;
    curStatus.foreign_wrapper = false;
    curStatus.foreign_restorable = false;
    if (action !== 'windows-direct-entry') {
      curStatus.same_core = true;
      curStatus.same_entries = true;
      curStatus.same_selector = true;
      curStatus.same_pogo = true;
    } else {
      curStatus.same_entries = res.config_synced !== false;
      if (res.config_synced === false) curStatus.same_core = false;
    }
    if (curStatus.ota_state === 'not_installed' || curStatus.ota_state === 'post_reboot_ota' || curStatus.ota_state === 'migrate_multiboot') {
      curStatus.ota_state = 'none';
    } else if (curStatus.other_wrapped && curStatus.ota_state === 'pre_reboot_ota_patched') {
      curStatus.ota_state = 'pre_reboot_ota_stale';
    }
  }
  if (typeof res.entry_count === 'number') curStatus.entry_count = res.entry_count;
  if (typeof res.hidden_mask === 'number') curStatus.hidden_mask = res.hidden_mask;
  if (typeof res.usb_charger_mode === 'boolean') curStatus.usb_charger_mode = res.usb_charger_mode;
  if (typeof res.target === 'number') {
    curStatus.target = res.target;
    selectedTarget = res.target === 0 ? 'menu' : ('entry:' + (res.target - 1));
  }
  if (typeof res.target_name === 'string') curStatus.target_name = res.target_name;
  if (typeof res.boot_used_bytes === 'number') curStatus.boot_used_bytes = res.boot_used_bytes;
  if (typeof res.boot_free_bytes === 'number') curStatus.boot_free_bytes = res.boot_free_bytes;
  if (typeof res.boot_max_bytes === 'number') curStatus.boot_max_bytes = res.boot_max_bytes;
  if (Array.isArray(res.entries) && res.entries.length > 0) curStatus.entries = res.entries;
  /* Active-slot BOOT ops already perform full 96 MiB readback verification inside
   * the progress modal and return the authoritative state; skip redundant second scan. */
  return !!res.wrapped;
}

async function runStagedOp(action, args, okMsg) {
  setBusy(true);
  try {
    const res = await execAction(action, ...args);
    applyHeavyDelta(res);
    showToast(okMsg, 'ok');
    return res;
  } catch (e) {
    showToast((e && e.message) || t('failed'), 'err');
    return null;
  } finally {
    setBusy(false);
  }
}

async function runBootOp({ title, okMsg, action, args = [], skipRefresh = false }) {
  progRunning = true;
  pendingPostOpRefresh = false;
  setBusy(true);
  $('prog-title').textContent = title;
  setProgVisual('running', 5, t('progInit'));
  renderOpLogLines([], { msg: title + ' (' + action + ')' });
  $('progress-modal').classList.remove('hidden');

  try {
    /* Spawn heavy BOOT op in background so KernelSU's single-threaded ksu.exec
     * is immediately free to serve live poll-op progress & log frames! */
    const started = await execAction('start-op', action, ...args);

    let lastLines = [];
    if (started && started.operation && started.operation !== 'start-op') {
      const res = started;
      progRunning = false;
      const deltaComplete = applyHeavyDelta(res, action);
      const summary = summarizeBootResult(res, okMsg);
      renderOpLogLines([], { kind: 'ok', msg: '✓ ' + summary });
      setProgVisual('ok', 100, okMsg);
      showToast(okMsg, 'ok');
      setBusy(false);
      pendingPostOpRefresh = !skipRefresh && !deltaComplete;
      return res;
    }
    const deadline = Date.now() + 180000;
    for (;;) {
      if (Date.now() > deadline) throw new Error(t('timeout'));
      await new Promise((r) => setTimeout(r, 220));
      const p = await execAction('poll-op');
      if (p && Array.isArray(p.lines) && p.lines.length > 0) {
        lastLines = p.lines;
        const latest = lastLines[lastLines.length - 1];
        const pct = Math.max(5, Math.min(99, Number(p.pct || 5)));
        if (p.state === 'running') setProgVisual('running', pct, latest.msg);
        renderOpLogLines(lastLines, null);
      }
      if (p && p.state === 'done') {
        const res = p.result || {};
        progRunning = false;
        const deltaComplete = applyHeavyDelta(res, action);
        if (res && res.config_synced === false) okMsg = t('directWinLiveOnly');
        if (res && Array.isArray(res.auto_imported) && res.auto_imported.length > 0) {
          const importedNames = res.auto_imported.map((x) => x.name).filter(Boolean).join(' / ');
          if (importedNames) okMsg = fmt('otaMigAutoImportedOk', { names: importedNames });
        }
        const summary = summarizeBootResult(res, okMsg);
        renderOpLogLines(lastLines, { kind: 'ok', msg: '✓ ' + summary });
        setProgVisual('ok', 100, okMsg);
        showToast(okMsg, 'ok');
        setBusy(false);
        pendingPostOpRefresh = !skipRefresh && !deltaComplete;
        return res;
      }
      if (p && p.state === 'error') {
        throw new Error(p.error || t('failed'));
      }
    }
  } catch (e) {
    let lastLines = [];
    try {
      const finalLog = await execAction('poll-op');
      if (finalLog && Array.isArray(finalLog.lines) && finalLog.lines.length > 0) lastLines = finalLog.lines;
    } catch (_) {}
    progRunning = false;
    const errMsg = (e && e.message) || t('failed');
    renderOpLogLines(lastLines, { kind: 'err', msg: '✕ ' + errMsg });
    setProgVisual('err', 100, errMsg);
    showToast(errMsg, 'err');
    setBusy(false);
    return null;
  }
}

/* ============================================================================
 * Instant Show / Hide (8 KiB atomic write, ~40 ms, no modal needed!)
 * ============================================================================ */
async function toggleEntryHidden(entry) {
  if (Date.now() < modalGuardUntil) return;
  const nextHidden = !entry.hidden;
  setBusy(true);
  try {
    const res = await execAction('set-hidden', String(entry.id), nextHidden ? '1' : '0');
    applyRequestDelta(res);
    showToast(fmt(nextHidden ? 'hiddenEntryOk' : 'shownEntryOk', { name: entry.name }), 'ok');
    if (curStatus && curStatus.other_wrapped) refresh(false);
  } catch (e) {
    showToast(e.message || t('failed'), 'err');
  } finally {
    setBusy(false);
  }
}

async function toggleUsbChargerMode(nextOn) {
  if (Date.now() < modalGuardUntil || !curStatus || !curStatus.wrapped) return;
  if (nextOn && curStatus.same_selector !== true) {
    const chk = $('chk-usb-charger');
    if (chk) chk.checked = !!curStatus.usb_charger_mode;
    showToast(t('usbChargerNeedCore'), 'err');
    return;
  }
  setBusy(true);
  try {
    const res = await execAction('set-usb-charger', nextOn ? '1' : '0');
    applyRequestDelta(res);
    showToast(t(nextOn ? 'usbChargerOnOk' : 'usbChargerOffOk'), 'ok');
    if (curStatus && curStatus.other_wrapped) refresh(false);
  } catch (e) {
    showToast(e.message || t('failed'), 'err');
    const chk = $('chk-usb-charger');
    if (chk) chk.checked = !!curStatus.usb_charger_mode;
  } finally {
    setBusy(false);
  }
}

/* ============================================================================
 * Add Entry Modal (Re-add Built-in OR Import Custom UEFI / AuxOS)
 * ============================================================================ */
function validateEntryName(raw) {
  const trimmed = String(raw || '').trim().replace(/\s+/g, ' ');
  if (!trimmed) return { ok: false, value: '', error: t('nameErrEmpty') };
  const upper = trimmed.toUpperCase();
  if (/[^A-Z0-9 _.+-]/.test(upper)) return { ok: false, value: upper, error: t('nameErrChars') };
  if (!/[A-Z0-9]/.test(upper)) return { ok: false, value: upper, error: t('nameErrAlnum') };
  if (upper.length > 15) return { ok: false, value: upper, error: t('nameErrLen') };
  if (upper === 'ANDROID') return { ok: false, value: upper, error: t('nameErrReserved') };
  const existing = mergedEntries(curStatus);
  if (existing.some((e) => String(e.name || '').toUpperCase() === upper)) {
    return { ok: false, value: upper, error: fmt('nameErrDup', { name: upper }) };
  }
  return { ok: true, value: upper, error: '' };
}

function uniqueSuggestedName(base) {
  const clean = String(base || 'UEFI').toUpperCase().replace(/[^A-Z0-9 _.+-]/g, '').trim().slice(0, 15) || 'UEFI';
  if (validateEntryName(clean).ok) return clean;
  for (let n = 2; n <= 9; ++n) {
    const suf = ' ' + n;
    const cand = clean.slice(0, 15 - suf.length).trim() + suf;
    if (validateEntryName(cand).ok) return cand;
  }
  return clean;
}

function updateAddNameValidation() {
  const inp = $('inp-entry-name');
  const hint = $('add-name-hint');
  const btn = $('btn-confirm-add');
  const v = validateEntryName(inp.value);
  inp.classList.toggle('invalid', !v.ok);
  hint.textContent = v.ok ? t('entryNameHint') : v.error;
  hint.classList.toggle('err', !v.ok);
  btn.disabled = !addFile || !v.ok;
  return v;
}

function renderDirectOptions(prefix, info, defaultEnabled) {
  const isAux = info && info.kind === 'auxos';
  const checkbox = $(prefix + '-chk-dw');
  const seconds = $(prefix + '-dw-seconds');
  $(prefix + '-row-dw').classList.toggle('hidden', !isAux);
  checkbox.checked = !!(isAux && (info.has_autoboot || defaultEnabled));
  const configuredSeconds = info?.windows_menu_seconds;
  seconds.value = String(Number.isInteger(configuredSeconds) && configuredSeconds >= 0
    ? configuredSeconds : 3);
  seconds.disabled = !checkbox.checked;
}

function directOptions(prefix) {
  const enabled = $(prefix + '-chk-dw').checked;
  const input = $(prefix + '-dw-seconds');
  if (enabled && (!input.validity.valid || !input.value || !Number.isInteger(input.valueAsNumber))) {
    showToast(t('directWinInvalid'), 'err');
    input.focus();
    return null;
  }
  return [enabled ? '1' : '0', enabled ? String(input.valueAsNumber) : '0'];
}

function resetAddForm() {
  addFile = null;
  $('add-staged').className = 'aux-staged hidden';
  $('add-form').classList.add('hidden');
  $('add-row-dw').classList.add('hidden');
  $('inp-entry-name').classList.remove('invalid');
  $('add-name-hint').textContent = t('entryNameHint');
  $('add-name-hint').classList.remove('err');
}

function setAddIcon(ic) {
  addSelectedIcon = ic || 'uefi';
  document.querySelectorAll('#icon-choices .ichip').forEach((b) => {
    b.classList.toggle('active', b.getAttribute('data-icon') === addSelectedIcon);
  });
}

function openAddModal() {
  resetAddForm();
  const isWrapped = !!(curStatus && curStatus.wrapped);
  $('btn-confirm-add').textContent = isWrapped ? t('confirmAddBtn') : t('confirmAddStagedBtn');
  $('add-modal').classList.remove('hidden');
}

function closeAddModal() {
  armModalCloseGuard(350);
  $('add-modal').classList.add('hidden');
}

async function onAddFilePicked(path, name) {
  closePicker();
  addFile = null;
  $('add-staged-name').textContent = name;
  $('add-staged-result').textContent = t('validating');
  $('add-staged').className = 'aux-staged';
  $('add-form').classList.add('hidden');
  try {
    const r = await execAction('inspect-uefi', path);
    if (r && r.valid) {
      addFile = { path, name, info: r };
      $('add-staged').className = 'aux-staged ok';
      let desc = (r.source_format || r.kind) + ' · ' + fmtSize(r.file_bytes);
      $('add-staged-result').textContent = t('validPrefix') + desc;
      $('inp-entry-name').value = uniqueSuggestedName(r.suggested_name || 'UEFI');
      setAddIcon(r.suggested_icon || 'uefi');
      renderDirectOptions('add', r, r.source_format === 'auxos_img');
      $('add-form').classList.remove('hidden');
      updateAddNameValidation();
    } else {
      $('add-staged').className = 'aux-staged err';
      $('add-staged-result').textContent = t('invalidPrefix') + ((r && r.error) || t('failed'));
    }
  } catch (e) {
    $('add-staged').className = 'aux-staged err';
    $('add-staged-result').textContent = t('invalidPrefix') + (e.message || t('failed'));
  }
}

/* ============================================================================
 * Upgrade Existing Entry Modal
 * ============================================================================ */
function startUpgradeEntry(entry) {
  upgTarget = { id: entry.id, name: entry.name, icon: entry.icon, path: '', fileName: '', info: null };
  $('picker-title').textContent = t('pickerTitle') + ' · ' + entry.name;
  openPicker('/sdcard/Download', onUpgradeFilePicked);
}

async function openWindowsDirectSettings(entry) {
  const target = { id: entry.id, name: entry.name, icon: entry.icon, settings: true, info: null };
  upgTarget = target;
  $('upg-title').textContent = t('directWinSettings');
  $('upg-hint').textContent = t('directWinHint');
  $('btn-confirm-upg').textContent = t('directWinSave');
  $('upg-staged-name').textContent = entry.name;
  $('upg-staged').className = 'aux-staged';
  $('upg-staged-result').textContent = t('reading');
  $('upg-controls').classList.add('hidden');
  $('upg-row-dw').classList.add('hidden');
  $('upgrade-modal').classList.remove('hidden');
  try {
    const info = await execAction('windows-direct-info', String(entry.id));
    if (upgTarget !== target) return;
    if (!info || info.kind !== 'auxos') throw new Error(t('failed'));
    target.info = info;
    const scriptNeedsUpdate = info.has_autoboot && info.current_autoboot_script === false;
    $('upg-staged').className = scriptNeedsUpdate ? 'aux-staged err' : 'aux-staged ok';
    $('upg-staged-result').textContent = scriptNeedsUpdate ? t('directWinScriptWarning') : '';
    renderDirectOptions('upg', info, false);
    $('upg-controls').classList.remove('hidden');
  } catch (e) {
    if (upgTarget !== target) return;
    $('upg-staged').className = 'aux-staged err';
    $('upg-staged-result').textContent = e.message || t('failed');
  }
}

function closeUpgradeModal() {
  armModalCloseGuard(350);
  $('upgrade-modal').classList.add('hidden');
  upgTarget = null;
}

async function onUpgradeFilePicked(path, fileName) {
  closePicker();
  if (!upgTarget) return;
  upgTarget.path = path;
  upgTarget.fileName = fileName;
  upgTarget.info = null;
  $('upg-title').textContent = fmt('upgModalTitle', { name: upgTarget.name });
  $('upg-hint').textContent = t('upgHint');
  $('btn-confirm-upg').textContent = (curStatus && curStatus.wrapped) ? t('applyUpgBtn') : t('applyUpgStagedBtn');
  $('upg-staged-name').textContent = fileName;
  $('upg-staged-result').textContent = t('validating');
  $('upg-staged').className = 'aux-staged';
  $('upg-controls').classList.add('hidden');
  $('upg-row-dw').classList.add('hidden');
  $('upgrade-modal').classList.remove('hidden');

  try {
    const r = await execAction('inspect-uefi', path);
    if (r && r.valid) {
      upgTarget.info = r;
      $('upg-staged').className = 'aux-staged ok';
      let desc = (r.source_format || r.kind) + ' · ' + fmtSize(r.file_bytes);
      $('upg-staged-result').textContent = t('validPrefix') + desc;
      renderDirectOptions('upg', r, r.source_format === 'auxos_img');
      $('upg-controls').classList.remove('hidden');
    } else {
      $('upg-staged').className = 'aux-staged err';
      $('upg-staged-result').textContent = t('invalidPrefix') + ((r && r.error) || t('failed'));
    }
  } catch (e) {
    $('upg-staged').className = 'aux-staged err';
    $('upg-staged-result').textContent = t('invalidPrefix') + (e.message || t('failed'));
  }
}

function triggerRemoveEntry(entry) {
  if (curStatus && !curStatus.wrapped) {
    runStagedOp('remove-entry', [String(entry.id)], t('stagedRemovedOk'));
    return;
  }
  openConfirm(fmt('removeTitle', { name: entry.name }), t('removeBody'), async () => {
    await runBootOp({
      title: t('progOpRemove') + ' · ' + entry.name,
      okMsg: t('removedOk'),
      action: 'remove-entry',
      args: [String(entry.id)],
    });
  });
}

/* ============================================================================
 * Interactive File Picker
 * ============================================================================ */
function openPicker(dir, onSelect) {
  pickerCallback = onSelect;
  $('picker-modal').classList.remove('hidden');
  browseDir(dir || curBrowseDir);
}

function closePicker() {
  armModalCloseGuard(350);
  $('picker-modal').classList.add('hidden');
}

function makePickerRow(iconClass, svg, name, meta, onClick) {
  const btn = document.createElement('button');
  btn.type = 'button';
  btn.className = 'p-item';
  btn.innerHTML = '<span class="p-ic ' + iconClass + '">' + svg + '</span>';
  const sp = document.createElement('span');
  sp.className = 'p-name';
  sp.textContent = name;
  btn.appendChild(sp);
  if (meta) {
    const sm = document.createElement('span');
    sm.className = 'p-meta';
    sm.textContent = meta;
    btn.appendChild(sm);
  }
  btn.addEventListener('click', onClick);
  return btn;
}

async function browseDir(dir) {
  const list = $('picker-list');
  list.innerHTML = '<div class="p-empty">' + t('dirLoading') + '</div>';
  try {
    const res = await execAction('browse-dir', dir);
    curBrowseDir = res.path || '/sdcard';
    $('picker-path').textContent = curBrowseDir;
    document.querySelectorAll('.qchip').forEach((c) => {
      c.classList.toggle('active', c.getAttribute('data-dir') === curBrowseDir);
    });
    list.innerHTML = '';

    if (res.parent) {
      list.appendChild(makePickerRow('up', SVG_UP, t('parentDir'), '', () => browseDir(res.parent)));
    }
    const dirs = Array.isArray(res.dirs) ? res.dirs : [];
    const files = Array.isArray(res.files) ? res.files : [];

    dirs.forEach((d) => {
      list.appendChild(makePickerRow('dir', SVG_FOLDER, d.name, '›', () => browseDir(d.path)));
    });
    files.forEach((f) => {
      list.appendChild(makePickerRow('file', SVG_FILE, f.name, fmtSize(f.bytes), () => {
        if (pickerCallback) pickerCallback(f.path, f.name);
      }));
    });

    if (!dirs.length && !files.length) {
      const empty = document.createElement('div');
      empty.className = 'p-empty';
      empty.textContent = t('dirEmpty');
      list.appendChild(empty);
    }
  } catch (e) {
    list.innerHTML = '<div class="p-empty">' + (e.message || t('failed')) + '</div>';
  }
}

/* Confirmation Dialog */
function openConfirm(title, body, fn) {
  $('modal-title').textContent = title;
  $('modal-body').textContent = body;
  pendingModalFn = fn;
  $('confirm-modal').classList.remove('hidden');
}

function closeConfirm() {
  armModalCloseGuard(350);
  $('confirm-modal').classList.add('hidden');
  pendingModalFn = null;
}

async function refresh(useFastFirst = true) {
  /* Stage 1: Instant fast-status (~60 ms) reads live BOOT metadata + selector/pogo
   * match directly, reusing last-check.json when unchanged in this boot session. */
  if (useFastFirst && !curStatus) {
    deepLoading = true;
    renderState();
    try {
      const fast = await execAction('fast-status');
      if (fast && typeof fast.wrapped === 'boolean') {
        curStatus = fast;
        if (fast.wrapped) {
          const tNum = Number(fast.target || 0);
          selectedTarget = tNum === 0 ? 'menu' : ('entry:' + (tNum - 1));
        } else {
          selectedTarget = 'menu';
        }
        if (fast.needs_deep_check === false) {
          deepLoading = false;
          renderState();
          return;
        }
        renderState();
      }
    } catch (_) {
      /* fall through to full quick-status */
    }
  }
  /* Stage 2: Non-blocking deep check (full 96 MiB integrity + B-slot OTA detection) */
  deepLoading = true;
  renderState();
  try {
    const st = await execAction('quick-status');
    /* Never clobber newer atomic request-page mutations made while deep check ran */
    if (curStatus && curStatus.wrapped && st && st.wrapped &&
        curStatus.generation && curStatus.generation === st.generation &&
        Number(curStatus.sequence || 0) > Number(st.sequence || 0)) {
      st.sequence = curStatus.sequence;
      st.target = curStatus.target;
      st.target_name = curStatus.target_name;
      st.hidden_mask = curStatus.hidden_mask;
      st.usb_charger_mode = curStatus.usb_charger_mode;
      if (Array.isArray(st.entries)) {
        const hm = Number(st.hidden_mask || 0);
        st.entries.forEach((e) => {
          if (Number(e.id) > 0) e.hidden = ((hm & (1 << Number(e.id))) !== 0);
        });
      }
    }
    curStatus = st;
    if (st.wrapped) {
      const tNum = Number(st.target || 0);
      selectedTarget = tNum === 0 ? 'menu' : ('entry:' + (tNum - 1));
    }
  } catch (e) {
    showToast(e.message || t('failed'), 'err');
  } finally {
    deepLoading = false;
    renderState();
  }
}

function bootComponentUpdates(st) {
  if (!st || !st.wrapped) return [];
  const updates = [];
  if (st.same_selector === false) updates.push(t('otaComponentSelector'));
  if (st.same_pogo === false) updates.push(t('otaComponentPogo'));
  return updates;
}

function triggerInstallActive() {
  const isWrapped = !!(curStatus && curStatus.wrapped);
  const cfgs = (curStatus && Array.isArray(curStatus.config_entries)) ? curStatus.config_entries : [];
  const names = cfgs.map((c) => c.name).join(' / ');
  const updates = bootComponentUpdates(curStatus);
  const isMigrate = !!(curStatus && curStatus.ota_state === 'migrate_multiboot');
  const isPostOta = !!(curStatus && curStatus.ota_state === 'post_reboot_ota');
  const slot = (curStatus && curStatus.slot) || '';
  const title = updates.length ? t('otaCoreTitle')
    : isMigrate ? t('otaMigTitle')
    : isPostOta ? fmt('otaPostConfirmTitle', { slot })
    : !isWrapped ? fmt('installFirstTitle', { slot })
    : t('installTitle');
  const body = updates.length ? fmt('otaCoreDesc', { components: updates.join(' / ') })
    : isMigrate ? (cfgs.length > 0 ? fmt('otaMigConfirmStagedBody', { count: cfgs.length, names }) : t('otaMigConfirmBody'))
    : (isPostOta && cfgs.length > 0) ? fmt('otaPostConfirmBody', { count: cfgs.length, names })
    : (!isWrapped && cfgs.length > 0) ? fmt('installFirstBody', { count: cfgs.length, names })
    : t('installBody');
  openConfirm(title, body, async () => {
    await runBootOp({
      title: t('progOpInstall'),
      okMsg: t('installOk'),
      action: 'reinstall',
    });
  });
}

function triggerInstallInactive() {
  const oSlot = (curStatus && curStatus.other_slot) || '';
  openConfirm(fmt('installInactTitle', { slot: oSlot }), fmt('installInactBody', { slot: oSlot }), async () => {
    await runBootOp({
      title: fmt('progOpInact', { slot: oSlot }),
      okMsg: fmt('installInactOk', { slot: oSlot }),
      action: 'install-inactive',
    });
  });
}

document.addEventListener('click', (e) => {
  if (Date.now() < modalGuardUntil) {
    e.stopPropagation();
    e.preventDefault();
  }
}, true);

document.addEventListener('DOMContentLoaded', () => {
  $('tab-boot').addEventListener('click', () => switchPage('boot'));
  $('tab-entries').addEventListener('click', () => switchPage('entries'));
  $('btn-goto-entries').addEventListener('click', () => switchPage('entries'));
  $('btn-lang').addEventListener('click', () => { lang = lang === 'zh' ? 'en' : 'zh'; applyI18n(); });
  $('btn-refresh').addEventListener('click', () => { showToast(''); refresh(false); });

  $('btn-save').addEventListener('click', async () => {
    setBusy(true);
    try {
      const res = await execAction('switch', selectedTarget);
      applyRequestDelta(res);
      showToast(t('savedOk'), 'ok');
      if (curStatus && curStatus.other_wrapped) refresh(false);
    } catch (e) {
      showToast(e.message || t('failed'), 'err');
    } finally {
      setBusy(false);
    }
  });

  $('chk-usb-charger').addEventListener('change', (e) => toggleUsbChargerMode(!!e.target.checked));

  $('btn-reboot').addEventListener('click', async () => {
    setBusy(true);
    showToast(t('rebooting'), 'ok');
    try {
      await execAction('switch-reboot', selectedTarget);
    } catch (e) {
      showToast(e.message || t('failed'), 'err');
      setBusy(false);
    }
  });

  $('btn-ota-action').addEventListener('click', () => { if (pendingOtaFn) pendingOtaFn(); });
  $('btn-ota-restore').addEventListener('click', () => {
    const slot = (curStatus && curStatus.other_slot) || '';
    openConfirm(fmt('otaRestoreTitle', { slot }), t('otaRestoreBody'), async () => {
      await runBootOp({
        title: t('progOpRestore'),
        okMsg: fmt('otaRestoreOk', { slot }),
        action: 'restore-inactive',
      });
    });
  });

  /* Add Entry Modal events */
  $('btn-add-entry').addEventListener('click', openAddModal);
  $('add-close').addEventListener('click', closeAddModal);
  $('add-modal').addEventListener('click', (e) => { if (e.target === $('add-modal')) closeAddModal(); });
  $('add-staged-clear').addEventListener('click', resetAddForm);
  $('btn-pick-new').addEventListener('click', () => {
    $('picker-title').textContent = t('pickerTitle');
    openPicker('/sdcard/Download', onAddFilePicked);
  });
  $('inp-entry-name').addEventListener('input', updateAddNameValidation);
  document.querySelectorAll('#icon-choices .ichip').forEach((b) => {
    b.addEventListener('click', () => setAddIcon(b.getAttribute('data-icon')));
  });
  ['add', 'upg'].forEach((prefix) => {
    $(prefix + '-chk-dw').addEventListener('change', (ev) => {
      $(prefix + '-dw-seconds').disabled = !ev.target.checked;
    });
  });
  $('btn-confirm-add').addEventListener('click', async () => {
    if (!addFile) return;
    const v = updateAddNameValidation();
    if (!v.ok) return;
    const nm = v.value;
    const ic = addSelectedIcon || 'uefi';
    const acc = ICON_ACCENT[ic] || 'A855F7';
    const options = directOptions('add');
    if (!options) return;
    const fp = addFile.path;
    closeAddModal();
    if (curStatus && !curStatus.wrapped) {
      await runStagedOp('add-entry', [fp, nm, ic, acc, ...options], t('stagedAddedOk'));
      return;
    }
    await runBootOp({
      title: t('progOpAdd') + ' · ' + nm,
      okMsg: t('addedOk'),
      action: 'add-entry',
      args: [fp, nm, ic, acc, ...options],
    });
  });

  /* Upgrade Entry Modal events */
  $('upg-close').addEventListener('click', closeUpgradeModal);
  $('upgrade-modal').addEventListener('click', (e) => { if (e.target === $('upgrade-modal')) closeUpgradeModal(); });
  $('btn-confirm-upg').addEventListener('click', async () => {
    if (!upgTarget || !upgTarget.info) return;
    const id = String(upgTarget.id);
    const nm = upgTarget.name;
    const fp = upgTarget.path;
    const options = directOptions('upg');
    if (!options) return;
    const settings = !!upgTarget.settings;
    const action = settings ? 'windows-direct-entry' : 'upgrade-entry';
    const args = settings ? [id, ...options] : [id, fp, ...options];
    closeUpgradeModal();
    if (curStatus && !curStatus.wrapped) {
      await runStagedOp(action, args, t(settings ? 'directWinSaved' : 'stagedUpgradedOk'));
      return;
    }
    await runBootOp({
      title: t(settings ? 'directWinSettings' : 'progOpUpg') + ' · ' + nm,
      okMsg: t(settings ? 'directWinSaved' : 'upgradedOk'),
      action,
      args,
    });
  });

  /* Picker Modal */
  $('picker-close').addEventListener('click', closePicker);
  $('picker-modal').addEventListener('click', (e) => { if (e.target === $('picker-modal')) closePicker(); });
  document.querySelectorAll('.qchip').forEach((c) => {
    c.addEventListener('click', () => browseDir(c.getAttribute('data-dir')));
  });

  /* Restore */
  $('btn-restore').addEventListener('click', () => {
    openConfirm(t('restoreTitle'), t('restoreBody'), async () => {
      await runBootOp({
        title: t('progOpRestore'),
        okMsg: t('restoreOk'),
        action: 'restore',
      });
    });
  });

  /* Progress Modal Close */
  $('prog-close').addEventListener('click', (e) => {
    e.stopPropagation();
    closeProgressModal();
  });
  $('progress-modal').addEventListener('click', (e) => {
    if (e.target === $('progress-modal')) {
      e.stopPropagation();
      closeProgressModal();
    }
  });

  /* Confirm Modal */
  $('modal-cancel').addEventListener('click', closeConfirm);
  $('confirm-modal').addEventListener('click', (e) => { if (e.target === $('confirm-modal')) closeConfirm(); });
  $('modal-confirm').addEventListener('click', () => {
    const fn = pendingModalFn;
    closeConfirm();
    if (fn) fn();
  });

  applyI18n();
  refresh();
});
