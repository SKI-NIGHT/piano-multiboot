'use strict';

const MODULE_ACTION = '/system/bin/sh /data/adb/modules/piano_multiboot/action.sh';

const I18N = {
  zh: {
    subtitle: '小米平板 8 Pro · 多系统引导',
    reading: '正在读取状态…',
    deepChecking: '后台检查系统状态…',
    slotPrefix: '当前槽位 ',
    navBoot: '启动选择',
    navEntries: '系统管理',
    bootCapLbl: '启动分区空间 (96 MB)',
    bootTitle: '默认启动',
    bootSub: '选择开机默认进入的系统，以及选单停留几秒',
    bootTimeoutTitle: '开机选单等待时间',
    bootTimeoutSub: '设为 0 秒跳过选单直接开机；设为 1~60 秒显示选单并倒计时',
    secUnit: '秒',
    presetDirect: '0秒 · 直进',
    preset3s: '3秒',
    preset5s: '5秒',
    preset10s: '10秒',
    bootTimeoutInvalid: '请输入 0 到 60 之间的整数',
    bootTimeoutNeedCore: '引导程序有新版本，请先点上方「更新引导」再使用这项设置',
    bootTimeoutChecking: '正在检查引导版本…',
    bootVolHint: '0 秒直进：开机亮屏后一直按住电源键约 1.5 秒，等底部进度条走满就会打开选单',
    bootVolHintLegacy: '当前还是旧版引导程序，更新前仍通过开机按音量键进入选单',
    bootAllHiddenHint: '其他系统已全部隐藏，开机将直接进入安卓系统',
    bootMenuHint: '开机显示选单 {sec} 秒，默认选中 {name}，倒计时结束自动进入',
    usbChargerTitle: '关机插电仅充电（不自动开机）',
    usbChargerDesc: '关机后插上充电器直接显示充电画面，不会自动开机进系统（想开机按电源键即可）',
    usbChargerNeedCore: '引导程序有新版本，请先点上方「更新引导」再开启',
    usbChargerChecking: '正在检查引导版本…',
    usbChargerOnOk: '已开启：关机插电将直接显示充电画面',
    usbChargerOffOk: '已关闭：恢复原厂插电自动开机',
    gotoEntries: '管理已装系统 ›',
    gotoEntriesImport: '去添加系统镜像',
    gotoEntriesManage: '管理待安装系统',
    capStagedNote: '尚未写入设备 · 已选好 {count} 个系统（约 {size}），点击上方「{action}」即可生效',
    capStagedNoActionNote: '尚未写入设备 · 已选好 {count} 个系统（约 {size}）',
    capEmptyNote: '尚未安装多系统引导 · 点下方「+ 添加」导入第一个系统镜像即可开始',
    capEmptyMigrateNote: '检测到旧版 SunUEFI 引导 · 点上方「立即升级」自动保留 Linux，也可先点下方「+ 添加」加入更多系统',
    capForeignNote: '检测到其他工具改过启动分区，请先刷回同版本原厂 boot 再安装',
    routeDirect: '直进 {name}',
    routeMenuSec: '{name} · {sec}秒',
    tileKindAndroid: '安卓系统',
    tileKindAuxos: 'Windows 引导（AuxiliaryOS）',
    tileKindSunuefi: 'Linux 引导（SunUEFI）',
    tileKindUefi: '第三方 UEFI 引导',
    tileHiddenLockedDesc: '已在选单中隐藏，取消隐藏后才能设为默认系统',
    defaultTag: '默认启动',
    actHideBlockedDefault: '当前默认系统不能隐藏，请先在「启动选择」换一个默认系统',
    saveOnly: '保存设置',
    saveReboot: '保存并重启',
    entriesTitle: '已安装的系统',
    entriesSub: '添加、更新、隐藏或删除开机选单里的系统',
    entriesSubStaging: '安装前可以先挑好要装的系统镜像（已选 {count} 个 · 约 {size}，暂不写入分区）',
    entriesSubStagingEmpty: '还没添加系统，点右上角「+ 添加」导入 Windows / Linux / macOS 等启动镜像',
    entriesSubMigrateEmpty: '点上方「立即升级」即可保留原来的 Linux，也可以点右上角「+ 添加」再多加几个系统',
    entriesSubForeign: '启动分区被其他工具修改过，请先刷回同版本原厂 boot 后再操作',
    addEntryBtn: '+ 添加',
    androidFixedDesc: '安卓系统 · 始终保留',
    hiddenTag: '已隐藏',
    stagedTag: '待安装',
    bootEmptyTitle: '当前是单系统安卓引导',
    bootEmptyDesc: '还没有安装多系统引导；去「系统管理」添加镜像并安装后，这里就能切换默认系统',
    bootEmptyMigrateTitle: '检测到旧版 SunUEFI 引导',
    bootEmptyMigrateDesc: '点上方「立即升级」即可平滑迁到新版，并自动保留原来的 Linux 系统',
    bootEmptyForeignTitle: '检测到其他工具的引导',
    bootEmptyForeignDesc: '为了安全，请先刷回同版本原厂 boot 再安装本助手',
    chipStagedCount: '待装 {n} 个',
    chipStagedEmpty: '未选镜像',
    actHide: '在选单中隐藏',
    actShow: '在选单中显示',
    actUpgrade: '替换 / 更新镜像',
    actRemove: '移除系统',
    addModalTitle: '添加系统',
    customUefiLbl: '选择启动镜像文件',
    customUefiHint: '直接选常见系统的启动镜像即可（支持 Windows 的 AuxiliaryOS、Linux 的 SunUEFI、macOS / 第三方 UEFI 的 .img 或 .uefi 文件）',
    pickFileBtn: '从平板存储选择文件…',
    entryNameLbl: '开机选单里显示的名字（最多 15 字符）',
    entryNameHint: '支持英文、数字、空格及 - _ . +（开机界面暂只支持英文和数字）',
    nameErrEmpty: '请填写系统名称',
    nameErrChars: '仅支持英文、数字、空格及 - _ . +（开机界面暂只支持英文和数字）',
    nameErrAlnum: '至少要包含一个英文字母或数字',
    nameErrLen: '名称不能超过 15 个字符',
    nameErrReserved: 'ANDROID 已保留给安卓系统，请换个名字',
    nameErrDup: '已经有一个叫「{name}」的系统了，请换个名字',
    entryIconLbl: '显示图标',
    directWinOpt: '自动进入 Windows（跳过中间菜单）',
    directWinSeconds: 'AuxiliaryOS 菜单停留秒数',
    directWinHint: '填 0 秒直接进 Windows；关闭开关则保留原菜单。',
    directWinInvalid: '请输入 0 到 60 之间的整数。',
    directWinSettings: 'Windows 自动启动设置',
    directWinSaved: 'Windows 启动设置已保存',
    directWinLiveOnly: '当前启动分区已更新。本地备份里没有对应文件，重装时请留意检查。',
    directWinSave: '保存设置',
    directWinScriptWarning: '这个 Windows 镜像的直启脚本需要更新，点下方保存即可自动升级。',
    confirmAddBtn: '添加到多系统',
    confirmAddStagedBtn: '加入待安装列表',
    upgModalTitle: '更新镜像 · {name}',
    upgHint: '选择新版启动镜像，将自动替换当前系统的引导文件',
    applyUpgBtn: '立即更新',
    applyUpgStagedBtn: '替换待安装文件',
    restoreBtn: '还原原厂引导',
    restoreDesc: '移除多系统选单，恢复到官方原样（不影响数据）',
    pickerTitle: '选择启动镜像文件',
    dirDownload: 'Download',
    dirInternal: '内部存储',
    parentDir: '返回上一级',
    dirEmpty: '这个文件夹里没有可用的镜像文件（.img / .uefi / .bin / .fd）',
    dirLoading: '正在打开文件夹…',
    cancel: '取消',
    confirm: '确认',
    stReady: '多系统已就绪',
    stStock: '当前为原厂引导',
    stMigrate: '检测到 SunUEFI（可一键升级）',
    stMismatch: '系统刚更新，请先重启',
    stForeign: '检测到其他工具的引导',
    routeMenu: '多系统选单',
    routeNone: '未安装',
    otaPreTitle: '系统刚下载了更新（槽位 {slot}）',
    otaPreDesc: '重启前先点这里适配一下，系统更新完多系统不会丢',
    otaPreBtn: '提前适配 {slot}',
    otaPrePatchedTitle: '更新槽位（{slot}）已提前适配',
    otaPrePatchedDesc: '放心重启更新系统，多系统和设置都会保留',
    otaPreStaleTitle: '更新槽位（{slot}）配置有变化',
    otaPreStaleDesc: '你刚才改过系统或启动设置，重启前可以再同步一次。',
    otaPreStaleBtn: '重新同步 {slot}',
    otaRestoreBtn: '撤销适配',
    otaRestoreTitle: '撤销槽位 {slot} 的多系统适配？',
    otaRestoreBody: '会把槽位 {slot} 恢复回原厂官方引导。',
    otaRestoreOk: '已把槽位 {slot} 还原为原厂引导',
    otaInProgTitle: '系统更新正在写入（{slot}）…',
    otaInProgDesc: '请等系统提示可以重启后，再回到这里点刷新',
    otaPostTitle: '系统更新覆盖了多系统引导',
    otaPostDesc: '一键恢复之前备份的 {count} 个系统（{names}）到当前槽位 {slot}',
    otaPostBtn: '一键恢复',
    otaPostConfirmTitle: '恢复多系统引导到槽位 {slot}？',
    otaPostConfirmBody: '保留当前安卓系统，重新装回 {count} 个系统（{names}），写完后自动校验完整。',
    otaNotInstTitle: '尚未安装多系统引导',
    otaNotInstDesc: '已挑好 {count} 个系统（{names}），点一下即可安装到槽位 {slot}',
    otaNotInstEmptyDesc: '请先去「系统管理」添加至少一个系统镜像，再回来安装',
    otaNotInstBtn: '立即安装',
    otaGoImportBtn: '去添加系统',
    otaMigTitle: '可一键无损升级到新版多系统',
    otaMigDesc: '保留安卓并自动带上原来的 Linux，不用重新找镜像',
    otaMigStagedDesc: '自动保留原来的 Linux，同时把你刚挑的 {count} 个系统（{names}）一起装进去',
    otaMigBtn: '立即升级',
    otaMigConfirmBody: '保留安卓并升级到新版多系统，自动保留原有 Linux，写完后自动校验完整。',
    otaMigConfirmStagedBody: '升级到新版多系统，自动保留原有 Linux 并写入待安装的 {count} 个系统（{names}），写完后自动校验完整。',
    otaMigAutoImportedOk: '升级完成，已自动保留：{names}',
    otaCoreTitle: '引导程序有新版本',
    otaCoreDesc: '发现 {components} 有更新；点击更新不会影响已装的任何系统。',
    otaCoreBtn: '更新引导',
    otaComponentSelector: '开机选单程序',
    otaComponentPogo: '磁吸键盘驱动',
    entryCacheErrorTitle: '本地备份刷新失败',
    entryCacheErrorDesc: '无法同步本地系统备份，请检查存储空间是否已满后刷新重试。',
    entrySourceBoot: '已在启动分区中',
    installTitle: '更新多系统引导？',
    installBody: '保留安卓和所有已装系统，更新引导程序并自动校验完整。',
    installFirstTitle: '安装多系统到槽位 {slot}？',
    installFirstBody: '保留安卓并装入已选的 {count} 个系统（{names}），写完后自动校验完整。',
    installInactTitle: '提前适配槽位 {slot}？',
    installInactBody: '只处理待重启的更新槽位，不影响当前系统，完成后即可放心重启更新。',
    removeTitle: '移除「{name}」？',
    removeBody: '只从开机选单移除并腾出启动空间，不会删除系统盘里的文件，以后随时可以重新加回来。',
    restoreTitle: '还原原厂引导？',
    restoreBody: '将移除开机多系统选单，恢复为官方原厂启动方式（不会删除个人数据）。',
    validating: '正在识别镜像文件…',
    validPrefix: '✓ 已识别 · ',
    invalidPrefix: '✕ 无法使用：',
    working: '正在写入，请勿重启或断电…',
    savedOk: '启动设置已保存',
    hiddenOk: '选单显示已更新',
    hiddenEntryOk: '已隐藏「{name}」（开机选单中不显示）',
    shownEntryOk: '已恢复显示「{name}」',
    addedOk: '已添加并生效',
    upgradedOk: '系统镜像已更新',
    removedOk: '已移除并释放空间',
    stagedAddedOk: '已加入待安装列表',
    stagedRemovedOk: '已从待安装列表移除',
    stagedUpgradedOk: '已替换待安装文件',
    rebooting: '正在重启平板…',
    installOk: '多系统已安装完成',
    installInactOk: '槽位 {slot} 已提前适配完成',
    restoreOk: '已还原为原厂引导',
    needManager: '请在 KernelSU / SukiSU / Magisk 管理器内打开本页面',
    timeout: '操作超时，请重试',
    failed: '操作失败',
    progWorkingBtn: '处理中，请勿断电…',
    progDoneBtn: '完成',
    progCloseBtn: '关闭',
    progInit: '正在准备…',
    progOpSave: '保存启动设置',
    progOpReboot: '保存设置并重启',
    progOpVis: '调整选单显示',
    progOpAdd: '添加新系统',
    progOpUpg: '更新系统镜像',
    progOpRemove: '移除系统',
    progOpInstall: '安装 / 更新多系统引导',
    progOpInact: '提前适配更新槽位 ({slot})',
    progOpRestore: '还原原厂引导',
  },
  en: {
    subtitle: 'Xiaomi Pad 8 Pro · Multi-Boot',
    reading: 'Loading…',
    deepChecking: 'Checking system status…',
    slotPrefix: 'Slot ',
    navBoot: 'Boot',
    navEntries: 'Systems',
    bootCapLbl: 'Boot Partition Space (96 MB)',
    bootTitle: 'Default System',
    bootSub: 'Choose which system starts by default and how long the boot menu waits',
    bootTimeoutTitle: 'Boot Menu Wait Time',
    bootTimeoutSub: '0s skips the menu and boots right away; 1–60s shows the menu with a countdown',
    secUnit: 's',
    presetDirect: '0s · Direct',
    preset3s: '3s',
    preset5s: '5s',
    preset10s: '10s',
    bootTimeoutInvalid: 'Enter a whole number from 0 to 60',
    bootTimeoutNeedCore: 'Boot menu update available — tap "Update Boot Menu" above before using this option',
    bootTimeoutChecking: 'Checking boot menu version…',
    bootVolHint: '0s direct boot: hold only the power button for ~1.5s as the screen turns on until the bottom bar fills to open the menu',
    bootVolHintLegacy: 'Older boot menu installed — press Volume keys at startup to open the menu until updated',
    bootAllHiddenHint: 'All other systems are hidden — startup will go straight to Android',
    bootMenuHint: 'Shows the boot menu for {sec}s with {name} selected, then starts automatically',
    usbChargerTitle: 'Charge Only When Plugged In Off',
    usbChargerDesc: 'Show the stock charging screen instead of auto-booting when plugged in while powered off (press Power to boot)',
    usbChargerNeedCore: 'Boot menu update available — tap "Update Boot Menu" above to enable',
    usbChargerChecking: 'Checking boot menu version…',
    usbChargerOnOk: 'Enabled: plugging in while off will show the charging screen',
    usbChargerOffOk: 'Disabled: restored stock auto-boot on plug-in',
    gotoEntries: 'Manage Systems ›',
    gotoEntriesImport: 'Add System Images',
    gotoEntriesManage: 'Manage Queued Systems',
    capStagedNote: 'Not installed yet · {count} queued ({size}). Tap "{action}" above to install.',
    capStagedNoActionNote: 'Not installed yet · {count} queued ({size}).',
    capEmptyNote: 'Multi-boot not installed yet · Tap "+ Add" below to import your first system image.',
    capEmptyMigrateNote: 'SunUEFI detected · Tap "Upgrade Now" above to keep Linux automatically, or tap "+ Add" to include more systems.',
    capForeignNote: 'Another tool modified the boot partition. Flash stock boot first before installing.',
    routeDirect: 'Direct {name}',
    routeMenuSec: '{name} · {sec}s',
    tileKindAndroid: 'Android',
    tileKindAuxos: 'Windows Boot (AuxiliaryOS)',
    tileKindSunuefi: 'Linux Boot (SunUEFI)',
    tileKindUefi: 'Custom UEFI Boot',
    tileHiddenLockedDesc: 'Hidden from menu — unhide to set as default',
    defaultTag: 'Default',
    actHideBlockedDefault: 'Cannot hide the default system — choose another default system first',
    saveOnly: 'Save',
    saveReboot: 'Save & Reboot',
    entriesTitle: 'Installed Systems',
    entriesSub: 'Add, update, hide, or remove systems in the boot menu',
    entriesSubStaging: 'Pick the systems to install ({count} queued · ~{size}, nothing flashed yet)',
    entriesSubStagingEmpty: 'No systems added yet — tap "+ Add" to pick a Windows, Linux, macOS, or UEFI boot image',
    entriesSubMigrateEmpty: 'Tap "Upgrade Now" above to keep your existing Linux, or tap "+ Add" to include more systems',
    entriesSubForeign: 'Boot partition was modified by another tool. Flash stock boot first to continue.',
    addEntryBtn: '+ Add',
    androidFixedDesc: 'Android · Always kept',
    hiddenTag: 'Hidden',
    stagedTag: 'Queued',
    bootEmptyTitle: 'Running Single-OS Android Boot',
    bootEmptyDesc: 'Multi-boot is not installed yet. Go to Systems to add images and install.',
    bootEmptyMigrateTitle: 'Legacy SunUEFI Detected',
    bootEmptyMigrateDesc: 'Tap "Upgrade Now" above to upgrade cleanly while keeping your existing Linux.',
    bootEmptyForeignTitle: 'Unsupported Boot Modification',
    bootEmptyForeignDesc: 'For safety, flash matching stock boot first before installing.',
    chipStagedCount: '{n} queued',
    chipStagedEmpty: 'No images',
    actHide: 'Hide from menu',
    actShow: 'Show in menu',
    actUpgrade: 'Update image',
    actRemove: 'Remove system',
    addModalTitle: 'Add System',
    customUefiLbl: 'Choose a Boot Image',
    customUefiHint: 'Pick a supported boot image directly (Windows AuxiliaryOS, Linux SunUEFI, macOS / UEFI .img or .uefi)',
    pickFileBtn: 'Browse Tablet Storage…',
    entryNameLbl: 'Label in Boot Menu (max 15 chars)',
    entryNameHint: 'Letters, numbers, space, and - _ . + (boot screen supports English/ASCII only)',
    nameErrEmpty: 'Enter a system name',
    nameErrChars: 'Use letters, numbers, space, or - _ . + (boot screen supports ASCII only)',
    nameErrAlnum: 'Include at least one letter or number',
    nameErrLen: 'Keep the name within 15 characters',
    nameErrReserved: '"ANDROID" is reserved for Android',
    nameErrDup: '"{name}" already exists — choose another name',
    entryIconLbl: 'Icon',
    directWinOpt: 'Boot straight into Windows',
    directWinSeconds: 'AuxiliaryOS menu wait time (seconds)',
    directWinHint: 'Set 0s to skip the AuxiliaryOS menu; turn off to keep the original menu.',
    directWinInvalid: 'Enter a whole number from 0 to 60.',
    directWinSettings: 'Windows Auto-Boot Settings',
    directWinSaved: 'Windows auto-boot settings saved',
    directWinLiveOnly: 'Boot partition updated. Local backup did not match — check your list before reinstalling.',
    directWinSave: 'Save Settings',
    directWinScriptWarning: 'The auto-boot script for this Windows entry needs an update. Tap Save to refresh it.',
    confirmAddBtn: 'Add to Boot Menu',
    confirmAddStagedBtn: 'Add to Queue',
    upgModalTitle: 'Update Image · {name}',
    upgHint: 'Pick a newer boot image to replace this system',
    applyUpgBtn: 'Update Now',
    applyUpgStagedBtn: 'Replace Queued File',
    restoreBtn: 'Restore Stock Boot',
    restoreDesc: 'Remove the multi-boot menu and return to official stock boot',
    pickerTitle: 'Choose Boot Image',
    dirDownload: 'Download',
    dirInternal: 'Storage',
    parentDir: 'Parent Folder',
    dirEmpty: 'No boot images (.img / .uefi / .bin / .fd) in this folder',
    dirLoading: 'Opening folder…',
    cancel: 'Cancel',
    confirm: 'Confirm',
    stReady: 'Multi-Boot Ready',
    stStock: 'Stock Boot',
    stMigrate: 'SunUEFI Detected (Ready to Upgrade)',
    stMismatch: 'System Updated — Reboot First',
    stForeign: 'Unsupported Boot Modification',
    routeMenu: 'Boot Menu',
    routeNone: 'Not Installed',
    otaPreTitle: 'System Update Ready ({slot})',
    otaPreDesc: 'Adapt slot {slot} before rebooting so multi-boot survives the update',
    otaPreBtn: 'Adapt {slot}',
    otaPrePatchedTitle: 'Update Slot ({slot}) Ready',
    otaPrePatchedDesc: 'Safe to reboot — multi-boot and all settings will stay intact',
    otaPreStaleTitle: 'Update Slot ({slot}) Needs Sync',
    otaPreStaleDesc: 'Your systems or boot settings changed — sync again before rebooting.',
    otaPreStaleBtn: 'Sync {slot}',
    otaRestoreBtn: 'Undo',
    otaRestoreTitle: 'Undo multi-boot on slot {slot}?',
    otaRestoreBody: 'Restores official stock boot on slot {slot}.',
    otaRestoreOk: 'Restored stock boot on slot {slot}',
    otaInProgTitle: 'System Update Installing ({slot})…',
    otaInProgDesc: 'Wait until the system asks to reboot, then refresh here',
    otaPostTitle: 'System Update Reset Boot Partition',
    otaPostDesc: 'Restore your {count} backed-up systems ({names}) to slot {slot} in one tap',
    otaPostBtn: 'Restore Now',
    otaPostConfirmTitle: 'Restore Multi-Boot to Slot {slot}?',
    otaPostConfirmBody: 'Keeps your Android system and restores {count} systems ({names}) with full verification.',
    otaNotInstTitle: 'Multi-Boot Not Installed Yet',
    otaNotInstDesc: '{count} systems ({names}) queued — tap to install to slot {slot}',
    otaNotInstEmptyDesc: 'Go to Systems and add at least one boot image before installing',
    otaNotInstBtn: 'Install Now',
    otaGoImportBtn: 'Go to Systems',
    otaMigTitle: 'Ready to Upgrade to Multi-Boot',
    otaMigDesc: 'Keeps Android and automatically brings over your existing Linux',
    otaMigStagedDesc: 'Keeps your existing Linux and installs {count} queued systems ({names})',
    otaMigBtn: 'Upgrade Now',
    otaMigConfirmBody: 'Upgrades cleanly while keeping Android and your existing Linux, with full verification.',
    otaMigConfirmStagedBody: 'Upgrades cleanly, keeping your existing Linux and adding {count} queued systems ({names}), with full verification.',
    otaMigAutoImportedOk: 'Upgraded and kept: {names}',
    otaCoreTitle: 'Boot Menu Update Available',
    otaCoreDesc: 'Updated {components} ready — updating keeps all your installed systems.',
    otaCoreBtn: 'Update Boot Menu',
    otaComponentSelector: 'boot menu',
    otaComponentPogo: 'keyboard driver',
    entryCacheErrorTitle: 'Could Not Refresh Local Backup',
    entryCacheErrorDesc: 'Failed to sync local entry backup. Check free storage and refresh.',
    entrySourceBoot: 'Installed in boot',
    installTitle: 'Update Multi-Boot?',
    installBody: 'Keeps Android and all systems while updating the boot menu with full verification.',
    installFirstTitle: 'Install Multi-Boot to Slot {slot}?',
    installFirstBody: 'Keeps Android and installs {count} systems ({names}) with full verification.',
    installInactTitle: 'Adapt Update Slot ({slot})?',
    installInactBody: 'Active slot stays untouched. Safe to reboot and finish your system update after.',
    removeTitle: 'Remove "{name}"?',
    removeBody: 'Removes this system from the boot menu and frees boot space (your OS files on disk are untouched).',
    restoreTitle: 'Restore Stock Boot?',
    restoreBody: 'Removes the boot menu and returns to official stock startup (personal data is untouched).',
    validating: 'Checking image file…',
    validPrefix: '✓ Ready · ',
    invalidPrefix: '✕ Unsupported: ',
    working: 'Writing — do not power off…',
    savedOk: 'Boot settings saved',
    hiddenOk: 'Menu visibility updated',
    hiddenEntryOk: 'Hidden "{name}" from boot menu',
    shownEntryOk: 'Showing "{name}" in boot menu',
    addedOk: 'System added',
    upgradedOk: 'System image updated',
    removedOk: 'System removed',
    stagedAddedOk: 'Added to install queue',
    stagedRemovedOk: 'Removed from queue',
    stagedUpgradedOk: 'Queued file updated',
    rebooting: 'Rebooting tablet…',
    installOk: 'Multi-boot is ready',
    installInactOk: 'Update slot {slot} is ready',
    restoreOk: 'Stock boot restored',
    needManager: 'Open this page inside KernelSU / SukiSU / Magisk',
    timeout: 'Timed out — please try again',
    failed: 'Action failed',
    progWorkingBtn: 'Working — do not power off…',
    progDoneBtn: 'Done',
    progCloseBtn: 'Close',
    progInit: 'Preparing…',
    progOpSave: 'Saving Boot Settings',
    progOpReboot: 'Saving Settings & Rebooting',
    progOpVis: 'Updating Visibility',
    progOpAdd: 'Adding System',
    progOpUpg: 'Updating System Image',
    progOpRemove: 'Removing System',
    progOpInstall: 'Installing / Updating Multi-Boot',
    progOpInact: 'Adapting Update Slot ({slot})',
    progOpRestore: 'Restoring Stock Boot',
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
let selectedTarget = 'entry:0'; /* 'entry:0'..'entry:5' */
let selectedTimeout = 5; /* 0..60 seconds; 0 = direct boot */
let timeoutInputValid = true;
let busy = false;
let deepLoading = false;
let statusMutationSeq = 0;
let refreshSeq = 0;
let addInspectSeq = 0;
let upgInspectSeq = 0;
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
  Object.keys(map || {}).forEach((key) => {
    const val = String(map[key]);
    s = s.replace(new RegExp('\\{' + key + '\\}', 'g'), () => val);
  });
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
      : (action === 'fast-status' || action === 'browse-dir' || action === 'set-hidden' || action === 'set-usb-charger' || action === 'switch' || action === 'start-op' || action === 'poll-op') ? 15000 : 180000;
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

function getSavedDefaultEntryId(st) {
  if (!st || !st.wrapped) return 0;
  if (typeof st.default_entry === 'number' && Number.isFinite(st.default_entry)) {
    return st.default_entry;
  }
  const tNum = Number(st.target || 0);
  return tNum > 0 ? (tNum - 1) : 0;
}

function getSavedBootTimeout(st) {
  if (!st || !st.wrapped) return 5;
  if (typeof st.boot_timeout_sec === 'number' && Number.isFinite(st.boot_timeout_sec)) {
    return Math.max(0, Math.min(60, Math.trunc(st.boot_timeout_sec)));
  }
  return Number(st.target || 0) === 0 ? 5 : 0;
}

let bootDraftDirty = false;

function syncBootDraftFromStatus(st) {
  bootDraftDirty = false;
  if (!st || !st.wrapped) {
    selectedTarget = 'entry:0';
    selectedTimeout = 5;
    timeoutInputValid = true;
  } else {
    selectedTarget = 'entry:' + getSavedDefaultEntryId(st);
    selectedTimeout = getSavedBootTimeout(st);
    timeoutInputValid = true;
  }
  const timeoutInp = $('inp-boot-timeout');
  if (timeoutInp) timeoutInp.value = String(selectedTimeout);
}

function needsUpdatedSelectorForBoot(targetKey, timeoutSec) {
  if (timeoutSec === 0) return targetKey !== 'entry:0';
  if (targetKey === 'entry:0' && timeoutSec === 5) return false;
  return true;
}

function bootTileDesc(entry) {
  if (entry.hidden) return t('tileHiddenLockedDesc');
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
  const timeoutBox = $('boot-timeout-box');
  const timeoutInp = $('inp-boot-timeout');
  const timeoutWarn = $('boot-timeout-warn');
  const volHint = $('boot-vol-hint');
  const volHintText = $('boot-vol-hint-text');
  const usbRow = $('boot-usb-chg-row');
  const usbChk = $('chk-usb-charger');

  /* Boot mode list is strictly bound to entries actually installed in BOOT */
  if (!st || !st.wrapped || live.length === 0) {
    if (actionBar) actionBar.classList.add('hidden');
    if (timeoutBox) timeoutBox.classList.add('hidden');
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
  if (timeoutBox) timeoutBox.classList.remove('hidden');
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

  /* Ensure selectedTarget exists in live BOOT entries and is not hidden (interlock) */
  const curEntry = live.find((e) => ('entry:' + e.id) === selectedTarget);
  if (!curEntry || curEntry.hidden) {
    selectedTarget = 'entry:0';
  }
  const activeEntry = live.find((e) => ('entry:' + e.id) === selectedTarget) || live[0];

  const disabled = busy || !st.wrapped;

  const makeTile = (entry) => {
    const targetKey = 'entry:' + entry.id;
    const isHidden = !!entry.hidden;
    const btn = document.createElement('button');
    btn.type = 'button';
    btn.className = 'mode-tile' + (isHidden ? ' is-locked-hidden' : '');
    btn.setAttribute('role', 'radio');
    btn.setAttribute('data-target', targetKey);
    btn.setAttribute('aria-checked', selectedTarget === targetKey ? 'true' : 'false');
    btn.disabled = disabled || isHidden;
    const ic = ICON_SVG[entry.icon] || ICON_SVG.uefi;
    const cls = ICON_CLS[entry.icon] || 'uefi-ic';
    btn.innerHTML =
      '<div class="tile-icon ' + cls + '" aria-hidden="true">' + ic + '</div>' +
      '<div class="tile-copy"><div class="tile-title-row"><strong></strong></div><span class="tile-desc"></span></div>' +
      '<span class="radio-dot"></span>';
    btn.querySelector('strong').textContent = entry.name;
    if (isHidden) {
      const hb = document.createElement('span');
      hb.className = 'badge warn';
      hb.textContent = t('hiddenTag');
      btn.querySelector('.tile-title-row').appendChild(hb);
    }
    btn.querySelector('.tile-desc').textContent = bootTileDesc(entry);
    btn.addEventListener('click', () => {
      if (btn.disabled) return;
      selectedTarget = targetKey;
      bootDraftDirty = true;
      renderState();
    });
    return btn;
  };

  live.forEach((e) => grid.appendChild(makeTile(e)));

  /* Sync Boot Menu Timeout Controls */
  if (timeoutInp) {
    timeoutInp.disabled = disabled;
    if (timeoutInputValid && document.activeElement !== timeoutInp) {
      timeoutInp.value = String(selectedTimeout);
    }
    timeoutInp.classList.toggle('invalid', !timeoutInputValid);
  }
  document.querySelectorAll('#timeout-presets .tchip').forEach((btn) => {
    const sec = Number(btn.getAttribute('data-sec'));
    btn.disabled = disabled;
    btn.classList.toggle('active', timeoutInputValid && selectedTimeout === sec);
  });

  const selChecking = typeof st.same_selector !== 'boolean';
  const needCore = timeoutInputValid && needsUpdatedSelectorForBoot(selectedTarget, selectedTimeout);
  const blockedByCore = needCore && !selChecking && st.same_selector !== true;
  if (timeoutWarn) {
    if (!timeoutInputValid) {
      timeoutWarn.textContent = t('bootTimeoutInvalid');
      timeoutWarn.classList.remove('hidden');
    } else if (needCore && selChecking) {
      timeoutWarn.textContent = t('bootTimeoutChecking');
      timeoutWarn.classList.remove('hidden');
    } else if (blockedByCore) {
      timeoutWarn.textContent = t('bootTimeoutNeedCore');
      timeoutWarn.classList.remove('hidden');
    } else {
      timeoutWarn.textContent = '';
      timeoutWarn.classList.add('hidden');
    }
  }

  if (volHint && volHintText) {
    volHint.classList.remove('hidden');
    const visibleCount = live.filter((e) => !e.hidden).length;
    if (visibleCount < 2 && st.same_selector !== false) {
      volHintText.textContent = t('bootAllHiddenHint');
    } else if (selectedTimeout === 0) {
      volHintText.textContent = st.same_selector === false ? t('bootVolHintLegacy') : t('bootVolHint');
    } else {
      volHintText.textContent = fmt('bootMenuHint', {
        sec: selectedTimeout,
        name: activeEntry ? activeEntry.name : 'ANDROID',
      });
    }
  }
}

function renderEntriesList(st, entries, canMutate, canSwitch) {
  const list = $('entries-list');
  list.innerHTML = '';
  const isWrapped = !!(st && st.wrapped);
  const savedDefaultId = isWrapped ? getSavedDefaultEntryId(st) : -1;

  entries.forEach((e) => {
    const isDefaultEntry = isWrapped && e.id === savedDefaultId;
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

    if (isDefaultEntry) {
      const db = document.createElement('span');
      db.className = 'badge default';
      db.textContent = t('defaultTag');
      tline.appendChild(db);
    }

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

      /* 1. Instant Show / Hide toggle (only when installed in BOOT; locked if default) */
      if (isWrapped) {
        const lockHide = isDefaultEntry && !e.hidden;
        const bVis = document.createElement('button');
        bVis.type = 'button';
        bVis.className = 'act-btn' + (e.hidden ? ' active' : '');
        bVis.title = lockHide ? t('actHideBlockedDefault') : (e.hidden ? t('actShow') : t('actHide'));
        bVis.setAttribute('aria-label', bVis.title);
        bVis.innerHTML = e.hidden ? SVG_EYE_OFF : SVG_EYE;
        bVis.disabled = !canSwitch || lockHide;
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
    if (!st.wrapped) {
      routeTxt = t('routeNone');
    } else {
      const defIdx = getSavedDefaultEntryId(st);
      const toSec = getSavedBootTimeout(st);
      const liveDef = installedEntries(st).find((e) => Number(e.id) === defIdx);
      const defName = String((liveDef && liveDef.name) || st.default_entry_name || 'ANDROID').toUpperCase();
      routeTxt = toSec === 0
        ? fmt('routeDirect', { name: defName })
        : fmt('routeMenuSec', { name: defName, sec: toSec });
    }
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

  const selChecking = !!(st && st.wrapped && typeof st.same_selector !== 'boolean');
  const bootNeedCore = !!(st && st.wrapped && timeoutInputValid &&
    needsUpdatedSelectorForBoot(selectedTarget, selectedTimeout));
  const bootCoreBlocked = bootNeedCore && (selChecking || st.same_selector !== true);
  const canSaveBoot = canSwitch && timeoutInputValid && !bootCoreBlocked;

  $('btn-save').disabled = !canSaveBoot;
  $('btn-reboot').disabled = !canSaveBoot;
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
  statusMutationSeq++;
  if (typeof res.target === 'number') curStatus.target = res.target;
  if (typeof res.target_name === 'string') curStatus.target_name = res.target_name;
  if (typeof res.default_entry === 'number') curStatus.default_entry = res.default_entry;
  if (typeof res.default_entry_name === 'string') curStatus.default_entry_name = res.default_entry_name;
  if (typeof res.boot_timeout_sec === 'number') curStatus.boot_timeout_sec = res.boot_timeout_sec;
  if (typeof res.sequence === 'number') curStatus.sequence = res.sequence;
  if (typeof res.hidden_mask === 'number') curStatus.hidden_mask = res.hidden_mask;
  if (typeof res.usb_charger_mode === 'boolean') curStatus.usb_charger_mode = res.usb_charger_mode;
  if (Array.isArray(res.entries) && res.entries.length > 0) curStatus.entries = res.entries;
  syncBootDraftFromStatus(curStatus);
}

function applyHeavyDelta(res, action) {
  if (!curStatus || !res || typeof res !== 'object') return false;
  statusMutationSeq++;
  if (Array.isArray(res.config_entries)) curStatus.config_entries = res.config_entries;
  if (res.staged_only) return true;
  if (action === 'install-inactive' || action === 'restore-inactive') return false;
  /* Active-slot heavy BOOT mutation resets on-disk request sequence even when generation
   * is unchanged (e.g. pogo-only update); invalidate any pre-existing in-flight refresh(). */
  refreshSeq++;
  deepLoading = false;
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
    curStatus.default_entry = 0;
    curStatus.default_entry_name = 'android';
    curStatus.boot_timeout_sec = 5;
    curStatus.boot_used_bytes = 0;
    curStatus.boot_free_bytes = 0;
    curStatus.ota_state = 'not_installed';
    curStatus.generation = '';
    curStatus.sequence = 0;
    syncBootDraftFromStatus(curStatus);
    return true;
  }
  if (res.wrapped) {
    if (typeof res.generation === 'string' && res.generation) curStatus.generation = res.generation;
    curStatus.sequence = (typeof res.sequence === 'number') ? res.sequence : 0;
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
  if (typeof res.target === 'number') curStatus.target = res.target;
  if (typeof res.target_name === 'string') curStatus.target_name = res.target_name;
  if (typeof res.default_entry === 'number') curStatus.default_entry = res.default_entry;
  if (typeof res.default_entry_name === 'string') curStatus.default_entry_name = res.default_entry_name;
  if (typeof res.boot_timeout_sec === 'number') curStatus.boot_timeout_sec = res.boot_timeout_sec;
  if (typeof res.target === 'number' || typeof res.default_entry === 'number' || typeof res.boot_timeout_sec === 'number') {
    syncBootDraftFromStatus(curStatus);
  }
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
  addInspectSeq++;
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
  addInspectSeq++;
  armModalCloseGuard(350);
  $('add-modal').classList.add('hidden');
}

async function onAddFilePicked(path, name) {
  closePicker();
  const reqSeq = ++addInspectSeq;
  addFile = null;
  $('add-staged-name').textContent = name;
  $('add-staged-result').textContent = t('validating');
  $('add-staged').className = 'aux-staged';
  $('add-form').classList.add('hidden');
  try {
    const r = await execAction('inspect-uefi', path);
    if (reqSeq !== addInspectSeq) return;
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
    if (reqSeq !== addInspectSeq) return;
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
  upgInspectSeq++;
  armModalCloseGuard(350);
  $('upgrade-modal').classList.add('hidden');
  upgTarget = null;
}

async function onUpgradeFilePicked(path, fileName) {
  closePicker();
  if (!upgTarget) return;
  const reqSeq = ++upgInspectSeq;
  const target = upgTarget;
  target.path = path;
  target.fileName = fileName;
  target.info = null;
  $('upg-title').textContent = fmt('upgModalTitle', { name: target.name });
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
    if (reqSeq !== upgInspectSeq || upgTarget !== target) return;
    if (r && r.valid) {
      target.info = r;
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
    if (reqSeq !== upgInspectSeq || upgTarget !== target) return;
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
    list.innerHTML = '';
    const errDiv = document.createElement('div');
    errDiv.className = 'p-empty';
    errDiv.textContent = (e && e.message) || t('failed');
    list.appendChild(errDiv);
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
  const myRefreshSeq = ++refreshSeq;
  deepLoading = true;
  renderState();
  try {
    /* Stage 1: Instant fast-status (~60 ms) reads live BOOT metadata + selector/pogo
     * match directly, reusing last-check.json when unchanged in this boot session. */
    if (useFastFirst && !curStatus) {
      const mutBeforeFast = statusMutationSeq;
      try {
        const fast = await execAction('fast-status');
        if (myRefreshSeq !== refreshSeq || mutBeforeFast !== statusMutationSeq) return;
        if (fast && typeof fast.wrapped === 'boolean') {
          curStatus = fast;
          syncBootDraftFromStatus(fast);
          if (fast.needs_deep_check === false) return;
          renderState();
        }
      } catch (_) {
        /* fall through to full quick-status */
      }
    }
    /* Stage 2: Non-blocking deep check (full 96 MiB integrity + B-slot OTA detection) */
    const mutBeforeDeep = statusMutationSeq;
    const st = await execAction('quick-status');
    if (myRefreshSeq !== refreshSeq) return;
    /* If a heavy mutation (repack/restore) happened while quick-status ran, discard stale snapshot */
    if (mutBeforeDeep !== statusMutationSeq) {
      const sameGen = curStatus && curStatus.wrapped && st && st.wrapped &&
        curStatus.generation && curStatus.generation === st.generation;
      if (!sameGen) return;
    }
    /* Never clobber newer atomic request-page mutations made while deep check ran */
    if (curStatus && curStatus.wrapped && st && st.wrapped &&
        curStatus.generation && curStatus.generation === st.generation &&
        Number(curStatus.sequence || 0) > Number(st.sequence || 0)) {
      st.sequence = curStatus.sequence;
      st.target = curStatus.target;
      st.target_name = curStatus.target_name;
      st.default_entry = curStatus.default_entry;
      st.default_entry_name = curStatus.default_entry_name;
      st.boot_timeout_sec = curStatus.boot_timeout_sec;
      st.hidden_mask = curStatus.hidden_mask;
      st.usb_charger_mode = curStatus.usb_charger_mode;
      if (st.other_wrapped && st.ota_state === 'pre_reboot_ota_patched') {
        st.ota_state = 'pre_reboot_ota_stale';
      }
      if (Array.isArray(st.entries)) {
        const hm = Number(st.hidden_mask || 0);
        st.entries.forEach((e) => {
          if (Number(e.id) > 0) e.hidden = ((hm & (1 << Number(e.id))) !== 0);
        });
      }
    }
    curStatus = st;
    if (st.wrapped && (!useFastFirst || !bootDraftDirty)) {
      syncBootDraftFromStatus(st);
    }
  } catch (e) {
    if (myRefreshSeq === refreshSeq) showToast(e.message || t('failed'), 'err');
  } finally {
    if (myRefreshSeq === refreshSeq) {
      deepLoading = false;
      renderState();
    }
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

  document.querySelectorAll('#timeout-presets .tchip').forEach((btn) => {
    btn.addEventListener('click', () => {
      if (btn.disabled) return;
      const sec = Number(btn.getAttribute('data-sec'));
      if (!Number.isInteger(sec) || sec < 0 || sec > 60) return;
      selectedTimeout = sec;
      timeoutInputValid = true;
      bootDraftDirty = true;
      const inp = $('inp-boot-timeout');
      if (inp) inp.value = String(sec);
      renderState();
    });
  });

  $('inp-boot-timeout').addEventListener('input', (ev) => {
    bootDraftDirty = true;
    const raw = String(ev.target.value || '').trim();
    if (/^\d+$/.test(raw)) {
      const n = Number(raw);
      if (Number.isInteger(n) && n >= 0 && n <= 60) {
        selectedTimeout = n;
        timeoutInputValid = true;
        renderState();
        return;
      }
    }
    timeoutInputValid = false;
    renderState();
  });

  $('inp-boot-timeout').addEventListener('blur', (ev) => {
    if (timeoutInputValid) {
      ev.target.value = String(selectedTimeout);
    }
  });

  $('btn-save').addEventListener('click', async () => {
    if (!timeoutInputValid) {
      showToast(t('bootTimeoutInvalid'), 'err');
      return;
    }
    setBusy(true);
    try {
      const res = await execAction('switch', selectedTarget, String(selectedTimeout));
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
    if (!timeoutInputValid) {
      showToast(t('bootTimeoutInvalid'), 'err');
      return;
    }
    setBusy(true);
    showToast(t('rebooting'), 'ok');
    let unlockTimer = null;
    try {
      await execAction('switch-reboot', selectedTarget, String(selectedTimeout));
      unlockTimer = setTimeout(() => { setBusy(false); }, 10000);
    } catch (e) {
      if (unlockTimer) clearTimeout(unlockTimer);
      showToast(e.message || t('failed'), 'err');
      setBusy(false);
    }
  });

  $('btn-ota-action').addEventListener('click', () => { if (pendingOtaFn) pendingOtaFn(); });
  $('btn-ota-restore').addEventListener('click', () => {
    const slot = (curStatus && curStatus.other_slot) || '';
    openConfirm(fmt('otaRestoreTitle', { slot }), fmt('otaRestoreBody', { slot }), async () => {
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
