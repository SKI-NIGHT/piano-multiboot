'use strict';

const MODULE_ACTION = '/system/bin/sh /data/adb/modules/piano_multiboot/action.sh';

const I18N = {
  zh: {
    refreshLabel: '重新整理',
    pagesLabel: '頁面導覽',
    clearLabel: '清除選取項目',
    reading: '正在讀取狀態…',
    deepChecking: '正在背景檢查 OTA 更新與資料完整性…',
    slotPrefix: '槽位 ',
    navBoot: '開機選擇',
    navEntries: '項目管理',
    bootCapLbl: 'BOOT 分割區空間（96 MB）',
    capFree: '可用空間 {size}',
    chipInstalledCount: '{n} / 6 個系統',
    resultCount: '{n} 個系統',
    resultSpace: 'BOOT 已使用 {used}，剩餘 {free}',
    resultRequest: '序號 {sequence}，隱藏遮罩 0x{mask}',
    resultStock: '原廠映像檔',
    bootTitle: '預設開機項目',
    bootSub: '選擇下次開機時要啟動的項目',
    bootVolHint: '出現開機標誌後，按任一音量鍵即可開啟多系統選單',
    bootThemeTitle: '開機主題',
    bootThemeDesc: '只變更開機選單的外觀，點選後自動儲存',
    bootThemeLight: '淺色主題',
    bootThemeDark: '深色主題',
    bootThemeOk: '開機主題已設為「{theme}」',
    bootTimeoutTitle: '自動開機倒數計時',
    bootTimeoutDesc: '僅在顯示多系統選單時生效，選擇後自動儲存',
    bootOptionSingle: '新增第二個系統後即可設定開機選單',
    bootOptionLocked: '無法確認開機載入程式已解鎖，暫時無法變更開機選單',
    bootTimeoutValue: '{seconds} 秒',
    bootTimeoutCustom: '自訂',
    bootTimeoutRange: '1–60 秒',
    bootTimeoutApply: '套用',
    bootTimeoutInvalid: '請輸入 1 到 60 之間的整數',
    bootTimeoutOk: '自動開機倒數計時已設為 {seconds} 秒',
    usbChargerTitle: '關機時接上電源自動進入充電模式',
    usbChargerDesc: '從其他系統關機或拔線關機後，接上電源會直接顯示原廠充電畫面。長按電源鍵即可正常開機。',
    usbChargerNeedCore: 'BOOT 內的多系統選單與模組版本不符。請先在上方同步引導元件。',
    usbChargerChecking: '正在檢查引導元件版本…',
    usbChargerOnOk: '已啟用關機充電模式',
    usbChargerOffOk: '已停用關機充電模式，接上電源後會自動開機',
    gotoEntries: '管理項目 ›',
    gotoEntriesImport: '前往「項目管理」匯入映像檔',
    gotoEntriesManage: '管理待安裝項目',
    capStagedNote: '已選取 {count} 個待安裝項目（約 {size}），尚未寫入 BOOT。點選上方「{action}」即可寫入。',
    capStagedNoActionNote: '已選取 {count} 個待安裝項目（約 {size}），尚未寫入 BOOT。',
    capEmptyNote: '尚未安裝多系統引導。請點選下方「+ 新增」匯入第一個 UEFI 或系統映像檔。',
    capEmptyMigrateNote: '目前使用 SunUEFI 整合式引導。點選上方「立即升級」可保留 LINUX，也可點選下方「+ 新增」匯入其他映像檔。',
    capForeignNote: '偵測到不支援的外部引導程式。請先刷回相同版本的原廠 BOOT，再安裝多系統引導。',
    optMenu: '多系統選單',
    optMenuDesc: '{seconds} 秒後自動進入 Android',
    optMenuSingle: '選單中只有 Android 時會直接啟動',
    routeDefaultPrefix: '預設 ',
    tileKindAndroid: '原廠 Android GKI',
    tileKindAuxos: 'AuxiliaryOS · Windows',
    tileKindSunuefi: 'SunUEFI · Linux',
    tileKindUefi: 'UEFI 映像檔',
    tileHiddenDesc: '已從選單隱藏，設為預設項目仍可直接啟動',
    saveOnly: '儲存',
    saveReboot: '儲存並重新啟動',
    entriesTitle: '系統項目與 UEFI 管理',
    entriesSub: '新增、移除或隱藏開機項目，也可更新 UEFI 或 AuxOS。',
    entriesSubStaging: '安裝前可新增或移除 UEFI 和系統映像檔。已選取 {count} 項（約 {size}），尚未寫入 BOOT。',
    entriesSubStagingEmpty: '尚未選取項目。請點選右上角「+ 新增」匯入 .uefi、SunUEFI、AuxiliaryOS 或 UEFI 映像檔。',
    entriesSubMigrateEmpty: '點選上方「立即升級」可保留 SunUEFI 的 LINUX 項目，也可點選右上角「+ 新增」匯入更多映像檔。',
    entriesSubForeign: '目前的 BOOT 含有不支援的外部引導程式。請先刷回相同版本的原廠 BOOT，再編輯或安裝。',
    addEntryBtn: '+ 新增',
    androidFixedDesc: '原廠 Android GKI 核心，無法移除',
    hiddenTag: '已隱藏',
    stagedTag: '待安裝',
    bootEmptyTitle: '目前使用原廠 Android 引導程式',
    bootEmptyDesc: '尚未將多系統引導安裝至 BOOT。安裝後，這裡會自動顯示可用的開機項目。',
    bootEmptyMigrateTitle: '目前使用 SunUEFI 整合式引導',
    bootEmptyMigrateDesc: '請點選上方「立即升級」移轉至多系統引導。完成後，這裡會顯示所有開機項目。',
    bootEmptyForeignTitle: '偵測到不支援的外部引導程式',
    bootEmptyForeignDesc: '請先刷回相同版本的原廠 BOOT，再安裝多系統引導。',
    chipStagedCount: '{n} 個 UEFI 待安裝',
    chipStagedEmpty: '尚未選取 UEFI',
    actHide: '從選單隱藏',
    actShow: '在選單中顯示',
    actUpgrade: '更新 UEFI 映像檔',
    actRemove: '移除項目',
    addModalTitle: '新增系統或 UEFI 項目',
    customUefiLbl: '匯入 UEFI 或系統映像檔',
    customUefiHint: '自動辨識 .uefi、SunUEFI 整合式或 Fastboot 映像檔、AuxiliaryOS .img，以及含 BootShim 的 UEFI 映像檔（含 ANDROID! 封裝）。',
    pickFileBtn: '從裝置選取檔案…',
    entryNameLbl: '項目名稱（最多 15 個字元）',
    entryNameHint: '請輸入 1 至 15 個字元，可使用英文字母、數字、空格及 - _ . +',
    nameErrEmpty: '請輸入項目名稱',
    nameErrChars: '開機選單僅支援 ASCII 向量字型。請使用英文字母、數字、空格及 - _ . +',
    nameErrAlnum: '名稱須包含至少一個英文字母或數字',
    nameErrLen: '項目名稱不能超過 15 個字元',
    nameErrReserved: 'ANDROID 是原廠系統的保留名稱',
    nameErrDup: '已有名為「{name}」的項目，請使用其他名稱',
    entryIconLbl: '圖示樣式',
    directWinOpt: '自動啟動 Windows',
    directWinSeconds: 'AuxiliaryOS 選單顯示秒數',
    directWinHint: '設為 0 秒可隱藏 AuxiliaryOS 選單。關閉直接啟動功能後會保留原有選單。',
    directWinInvalid: '請輸入 0 到 60 之間的整數。',
    directWinSettings: 'Windows 直接啟動設定',
    directWinSaved: '已儲存 Windows 直接啟動設定',
    directWinLiveOnly: '已更新目前的 BOOT。模組快取中找不到對應項目，重新安裝多系統引導前請先確認項目。',
    directWinSave: '儲存直接啟動設定',
    directWinScriptWarning: '這個項目的直接啟動指令碼需要更新。儲存設定即可更新。',
    confirmAddBtn: '新增並寫入 BOOT',
    confirmAddStagedBtn: '加入待安裝清單',
    upgModalTitle: '更新項目 · {name}',
    upgHint: '系統會自動辨識映像檔、轉換為 PIANO-UEFIv1 格式，再取代目前的項目。',
    applyUpgBtn: '套用更新',
    applyUpgStagedBtn: '取代待安裝項目',
    restoreBtn: '還原原廠 BOOT',
    restoreDesc: '移除多系統引導，還原原廠映像檔',
    pickerTitle: '選取 UEFI 或系統映像檔',
    dirDownload: '下載',
    dirInternal: '內部儲存空間',
    parentDir: '回到上層資料夾',
    dirEmpty: '這個資料夾沒有 .uefi、.img、.bin 或 .fd 檔案',
    dirLoading: '正在讀取資料夾…',
    cancel: '取消',
    confirm: '確認',
    stReady: '多系統引導已就緒',
    stStock: '目前使用原廠引導程式',
    stMigrate: '偵測到 SunUEFI 整合式引導，可保留原有項目升級',
    stMismatch: '核心版本不符，請先重新啟動',
    stForeign: '偵測到不支援的外部引導程式',
    routeMenu: '多系統選單',
    routeNone: '尚未安裝',
    otaPreTitle: '更新已備妥，等待重新啟動（{slot}）',
    otaPreDesc: '重新啟動前，請先在備用槽位安裝多系統引導，更新後即可繼續使用。',
    otaPreBtn: '預先安裝至 {slot}',
    otaPrePatchedTitle: '已在備用槽位（{slot}）預先安裝',
    otaPrePatchedDesc: '引導元件、開機項目與設定已同步',
    otaPreStaleTitle: '備用槽位（{slot}）尚未同步',
    otaPreStaleDesc: '引導元件、開機項目或設定與目前使用的槽位不同。切換槽位前可再次同步。',
    otaPreStaleBtn: '同步 {slot}',
    otaRestoreBtn: '取消預先安裝',
    otaRestoreTitle: '取消在 {slot} 上的預先安裝？',
    otaRestoreBody: '備用槽位的 BOOT 將還原為原廠映像檔。',
    otaRestoreOk: '已還原槽位 {slot} 的原廠 BOOT',
    otaInProgTitle: '正在寫入系統更新（{slot}）…',
    otaInProgDesc: '請等系統提示重新啟動後，再點選「重新整理」。',
    otaPostTitle: '更新後系統已改用原廠引導程式',
    otaPostDesc: '可將快取中的 {count} 個項目（{names}）還原至槽位 {slot}。',
    otaPostBtn: '立即還原',
    otaPostConfirmTitle: '將多系統引導還原至槽位 {slot}？',
    otaPostConfirmBody: '系統會保留目前的 Android 原廠核心，還原快取中的 {count} 個項目（{names}），再讀回完整的 96 MB 資料進行驗證。',
    otaNotInstTitle: '尚未安裝多系統引導',
    otaNotInstDesc: '已暫存 {count} 個項目（{names}）。確認後會寫入槽位 {slot}。',
    otaNotInstEmptyDesc: '請先在「項目管理」匯入至少一個 UEFI 或系統映像檔，再進行安裝。',
    otaNotInstBtn: '立即安裝',
    otaGoImportBtn: '匯入項目',
    otaMigTitle: '可升級至多系統引導',
    otaMigDesc: '已驗證原廠核心。升級時會自動保留並匯入 SunUEFI 的 LINUX 項目。',
    otaMigStagedDesc: '已驗證原廠核心。升級時會寫入「項目管理」中的 {count} 個項目（{names}），並保留 SunUEFI 的 LINUX 項目，不會重複匯入。',
    otaMigBtn: '立即升級',
    otaMigConfirmBody: '系統會還原原廠核心並升級至多系統引導，自動保留並匯入 SunUEFI 的 LINUX 項目，再讀回完整的 96 MB 資料進行驗證。',
    otaMigConfirmStagedBody: '系統會還原原廠核心、升級至多系統引導，並寫入「項目管理」中的 {count} 個項目（{names}）。SunUEFI 的 LINUX 項目會保留，不會重複匯入。完成後會讀回完整的 96 MB 資料進行驗證。',
    otaMigAutoImportedOk: '已升級至多系統引導，並自動匯入 {names}',
    otaCoreTitle: '引導元件尚未同步',
    otaCoreDesc: '{components} 與目前的模組版本不符。同步後會保留所有已安裝的項目。',
    otaCoreBtn: '同步引導元件',
    otaComponentSelector: '多系統選單',
    otaComponentPogo: 'Pogo 鍵盤韌體',
    entryCacheErrorTitle: '無法更新開機項目快取',
    entryCacheErrorDesc: '無法從目前的 BOOT 重建快取。請檢查可用空間後重新整理頁面。',
    entrySourceBoot: '從 BOOT 讀取',
    installTitle: '安裝或同步多系統引導？',
    installBody: '系統會保留目前的 Android 原廠核心，寫入最新的開機項目清單，再讀回完整的 96 MB 資料進行驗證。',
    installFirstTitle: '將多系統引導安裝至槽位 {slot}？',
    installFirstBody: '系統會保留目前的 Android 原廠核心，寫入所選的 {count} 個 UEFI 項目（{names}），再讀回完整的 96 MB 資料進行驗證。',
    installInactTitle: '預先安裝至備用槽位（{slot}）？',
    installInactBody: '這不會影響目前使用的槽位。安裝完成後即可重新啟動，完成系統更新。',
    removeTitle: '移除項目「{name}」？',
    removeBody: '系統會從 BOOT 移除這個 UEFI 映像檔並釋放空間。日後可重新新增。',
    restoreTitle: '還原原廠 BOOT？',
    restoreBody: '系統會移除多系統選單，還原原廠引導程式。',
    validating: '正在辨識 UEFI 或系統映像檔格式…',
    validPrefix: '✓ 已辨識 · ',
    invalidPrefix: '✕ 無法辨識 · ',
    working: '正在處理，請勿中斷電源…',
    savedOk: '已儲存開機方式',
    hiddenOk: '已更新選單顯示狀態',
    hiddenEntryOk: '已從開機選單隱藏 {name}',
    shownEntryOk: '已在開機選單中重新顯示 {name}',
    addedOk: '已新增項目並寫入 BOOT',
    upgradedOk: '已更新項目的 UEFI 映像檔',
    removedOk: '已移除項目並釋放 BOOT 空間',
    stagedAddedOk: '已加入待安裝清單',
    stagedRemovedOk: '已從待安裝清單移除',
    stagedUpgradedOk: '已更新待安裝項目',
    rebooting: '正在重新啟動…',
    installOk: '多系統引導已就緒',
    installInactOk: '已在備用槽位 {slot} 預先安裝',
    restoreOk: '已還原原廠 BOOT',
    needManager: '請在 KernelSU、SukiSU 或 Magisk 中開啟',
    timeout: '操作逾時，請再試一次',
    failed: '操作失敗',
    progWorkingBtn: '處理中，請勿中斷電源…',
    progDoneBtn: '完成',
    progCloseBtn: '關閉',
    progInit: '正在準備…',
    progOpSave: '儲存開機方式',
    progOpReboot: '儲存開機方式並重新啟動',
    progOpVis: '變更選單顯示狀態',
    progOpAdd: '新增系統項目',
    progOpUpg: '更新系統項目',
    progOpRemove: '移除系統項目',
    progOpInstall: '安裝或同步多系統引導',
    progOpInact: '預先安裝至備用槽位（{slot}）',
    progOpRestore: '還原原廠 BOOT',
  },
  en: {
    refreshLabel: 'Refresh',
    pagesLabel: 'Pages',
    clearLabel: 'Clear selection',
    reading: 'Loading…',
    deepChecking: 'Checking OTA & integrity…',
    slotPrefix: 'Slot ',
    navBoot: 'Boot',
    navEntries: 'Entries',
    bootCapLbl: 'BOOT Partition Space (96 MB)',
    capFree: '{size} free',
    chipInstalledCount: '{n} / 6 OS',
    resultCount: '{n} OS',
    resultSpace: 'BOOT {used} used / {free} free',
    resultRequest: 'seq={sequence}, hidden=0x{mask}',
    resultStock: 'stock',
    bootTitle: 'Default Boot Entry',
    bootSub: 'Choose what starts by default on next boot',
    bootVolHint: 'Press any volume key after the boot logo appears to enter the multi-boot menu',
    bootThemeTitle: 'Boot theme',
    bootThemeDesc: 'Only affects the boot menu. Tap a theme to save it.',
    bootThemeLight: 'Light theme',
    bootThemeDark: 'Dark theme',
    bootThemeOk: 'Boot theme set to {theme}.',
    bootTimeoutTitle: 'Auto-boot countdown',
    bootTimeoutDesc: 'Only when the boot menu appears. Changes save immediately.',
    bootOptionSingle: 'Add another OS to configure the boot menu.',
    bootOptionLocked: 'Bootloader unlock check failed. Menu settings are read-only.',
    bootTimeoutValue: '{seconds}s',
    bootTimeoutCustom: 'Custom',
    bootTimeoutRange: '1–60 s',
    bootTimeoutApply: 'Apply',
    bootTimeoutInvalid: 'Enter a whole number from 1 to 60.',
    bootTimeoutOk: 'Auto-boot countdown set to {seconds}s.',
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
    capForeignNote: 'Unsupported external wrapper detected. Flash the matching stock BOOT before installing MultiBoot.',
    optMenu: 'Multi-Boot Menu',
    optMenuDesc: 'Auto Android in {seconds}s',
    optMenuSingle: 'Boots directly if only Android is visible',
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
    bootEmptyMigrateDesc: 'Not upgraded to MultiBoot yet. Tap "Upgrade Now" above to migrate and sync all boot entries here.',
    bootEmptyForeignTitle: 'Unsupported External BOOT Wrapper',
    bootEmptyForeignDesc: 'For safety, flash the matching stock BOOT before installing MultiBoot.',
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
    stReady: 'MultiBoot Ready',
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
    otaPostConfirmTitle: 'Restore MultiBoot to Slot {slot}?',
    otaPostConfirmBody: 'Wraps stock Android kernel with {count} cached entries ({names}) and verifies full 96 MB readback.',
    otaNotInstTitle: 'MultiBoot Not Installed Yet',
    otaNotInstDesc: '{count} staged entries ({names}) ready — write MultiBoot to slot {slot}',
    otaNotInstEmptyDesc: 'Import at least one UEFI / OS image on the Entries page before installing',
    otaNotInstBtn: 'Install Now',
    otaGoImportBtn: 'Go to Entries',
    otaMigTitle: 'Ready to Upgrade to MultiBoot',
    otaMigDesc: 'Stock kernel verified; upgrading automatically preserves and imports the SunUEFI LINUX entry',
    otaMigStagedDesc: 'Stock kernel verified; upgrading writes {count} staged entries ({names}) and keeps/deduplicates the SunUEFI LINUX entry',
    otaMigBtn: 'Upgrade Now',
    otaMigConfirmBody: 'Losslessly upgrades to MultiBoot while automatically preserving and importing the SunUEFI LINUX entry, with full 96 MB readback verification.',
    otaMigConfirmStagedBody: 'Losslessly upgrades to MultiBoot, writes {count} staged entries ({names}) while keeping/deduplicating the SunUEFI LINUX entry, and verifies full 96 MB readback.',
    otaMigAutoImportedOk: 'Upgraded to MultiBoot and auto-imported: {names}',
    otaCoreTitle: 'Boot Components Out of Sync',
    otaCoreDesc: '{components} in BOOT differs from this module. Syncing keeps all installed entries.',
    otaCoreBtn: 'Sync Boot Components',
    otaComponentSelector: 'MultiBoot Selector',
    otaComponentPogo: 'Pogo keyboard firmware',
    entryCacheErrorTitle: 'Could Not Refresh the Entry Cache',
    entryCacheErrorDesc: 'The entry cache could not be rebuilt from BOOT. Check available storage and refresh.',
    entrySourceBoot: 'Read from BOOT',
    installTitle: 'Install / Sync MultiBoot?',
    installBody: 'Wraps stock BOOT with 96 MB readback verification.',
    installFirstTitle: 'Install MultiBoot to Slot {slot}?',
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
    installOk: 'MultiBoot ready',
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
    progOpInstall: 'Installing / Syncing MultiBoot',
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
      : (action === 'fast-status' || action === 'browse-dir' || action === 'set-hidden' || action === 'set-timeout' || action === 'set-theme' || action === 'switch' || action === 'start-op' || action === 'poll-op') ? 15000 : 180000;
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
  document.documentElement.lang = lang === 'zh' ? 'zh-TW' : 'en';
  $('btn-lang').textContent = lang === 'zh' ? 'EN' : '繁中';
  $('btn-lang').setAttribute('aria-label', lang === 'zh' ? '切換為英文' : 'Switch to Traditional Chinese');
  $('btn-refresh').title = t('refreshLabel');
  $('btn-refresh').setAttribute('aria-label', t('refreshLabel'));
  document.querySelector('.nav-tabs').setAttribute('aria-label', t('pagesLabel'));
  $('add-staged-clear').setAttribute('aria-label', t('clearLabel'));
  ['add-close', 'upg-close', 'picker-close'].forEach(id => $(id).setAttribute('aria-label', t('progCloseBtn')));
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

function validBootTimeout(seconds) {
  return Number.isInteger(seconds) && seconds >= 1 && seconds <= 60;
}

function bootTimeout(st) {
  return validBootTimeout(st.timeout_seconds) ? st.timeout_seconds : 5;
}

function bootOptionBlocker(st) {
  if (installedEntries(st).length < 2) return 'bootOptionSingle';
  if (st.unlocked === false) return 'bootOptionLocked';
  if (typeof st.same_selector !== 'boolean') return 'usbChargerChecking';
  if (!st.same_selector) return 'usbChargerNeedCore';
  return '';
}

function validBootTheme(theme) {
  return theme === 'refind' || theme === 'dark';
}

function bootTheme(st) {
  return validBootTheme(st.menu_theme) ? st.menu_theme : 'refind';
}

function renderBootTheme(st) {
  const row = $('boot-theme-row');
  const reason = bootOptionBlocker(st);
  const disabled = busy || !!reason;
  row.classList.toggle('hidden', !installedEntries(st).length);
  row.classList.toggle('disabled', disabled);
  $('boot-theme-desc').textContent = t(reason || 'bootThemeDesc');
  row.querySelectorAll('[data-theme]').forEach(btn => {
    btn.disabled = disabled;
    btn.setAttribute('aria-pressed', String(!!st && bootTheme(st) === btn.dataset.theme));
  });
}

function showTimeoutInvalid(invalid) {
  const input = $('boot-timeout-input');
  input.classList.toggle('invalid', invalid);
  input.setAttribute('aria-invalid', String(invalid));
  $('boot-timeout-error').classList.toggle('hidden', !invalid);
}

function editBootTimeout(editing) {
  $('boot-timeout-options').classList.toggle('hidden', editing);
  $('boot-timeout-form').classList.toggle('hidden', !editing);
  const input = $('boot-timeout-input');
  showTimeoutInvalid(false);
  if (editing) {
    input.value = String(bootTimeout(curStatus));
    input.focus();
    input.select();
  }
}

function renderBootTimeout(st) {
  const row = $('boot-timeout-row');
  const reason = bootOptionBlocker(st);
  const disabled = busy || !!reason;
  row.classList.toggle('hidden', !installedEntries(st).length);
  row.classList.toggle('disabled', disabled);
  if (disabled) editBootTimeout(false);
  row.querySelectorAll('button, input').forEach(el => { el.disabled = disabled; });
  if (!st || !st.wrapped) return;
  $('boot-timeout-desc').textContent = t(reason || 'bootTimeoutDesc');
  const seconds = bootTimeout(st);
  let custom = true;
  row.querySelectorAll('[data-seconds]').forEach(btn => {
    const value = Number(btn.dataset.seconds);
    const active = value === seconds;
    if (active) custom = false;
    btn.classList.toggle('active', active);
    btn.setAttribute('aria-pressed', String(active));
    btn.textContent = fmt('bootTimeoutValue', {seconds: value});
  });
  $('boot-timeout-custom').classList.toggle('active', custom);
  $('boot-timeout-custom').setAttribute('aria-pressed', String(custom));
  $('boot-timeout-custom').title = t('bootTimeoutCustom');
  $('boot-timeout-label').textContent = custom ? fmt('bootTimeoutValue', {seconds}) : t('bootTimeoutCustom');
}

function renderBootModes(st) {
  const grid = $('mode-grid');
  grid.innerHTML = '';
  const live = installedEntries(st);
  const actionBar = $('boot-action-bar');
  const volHint = $('boot-vol-hint');
  const usbRow = $('boot-usb-chg-row');
  const usbChk = $('chk-usb-charger');
  renderBootTheme(st);
  renderBootTimeout(st);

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

  const menuDesc = live.some(e => e.id > 0 && !e.hidden)
    ? fmt('optMenuDesc', {seconds: bootTimeout(st)}) : t('optMenuSingle');
  grid.appendChild(makeTile('menu', 'menu', t('optMenu'), menuDesc, false));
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
        bVis.setAttribute('aria-label', bVis.title);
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
      bUpg.setAttribute('aria-label', bUpg.title);
      bUpg.innerHTML = SVG_UPGRADE;
      bUpg.disabled = !canMutate;
      bUpg.addEventListener('click', () => startUpgradeEntry(e));
      acts.appendChild(bUpg);

      /* 3. Remove Entry */
      const bRem = document.createElement('button');
      bRem.type = 'button';
      bRem.className = 'act-btn danger';
      bRem.title = t('actRemove');
      bRem.setAttribute('aria-label', bRem.title);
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
    countTxt = fmt('chipInstalledCount', {n});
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
    $('cap-text').textContent = fmtSize(used) + ' / ' + fmtSize(maxB) + ' (' + fmt('capFree', {size: fmtSize(free)}) + ')';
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
  if (typeof res.entry_count === 'number') parts.push(fmt('resultCount', {n: res.entry_count}));
  if (typeof res.boot_used_bytes === 'number' && typeof res.boot_free_bytes === 'number') {
    parts.push(fmt('resultSpace', {used: fmtSize(res.boot_used_bytes), free: fmtSize(res.boot_free_bytes)}));
  }
  if (typeof res.sequence === 'number' && res.operation === 'set') {
    parts.push(fmt('resultRequest', {sequence: res.sequence, mask: Number(res.hidden_mask || 0).toString(16)}));
  }
  if (res.packed_sha256) parts.push('sha256=' + String(res.packed_sha256).slice(0, 12) + '…');
  if (res.stock_sha256 && res.operation === 'restore') parts.push(t('resultStock') + '=' + String(res.stock_sha256).slice(0, 12) + '…');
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
  if (validBootTimeout(res.timeout_seconds)) curStatus.timeout_seconds = res.timeout_seconds;
  if (validBootTheme(res.menu_theme)) curStatus.menu_theme = res.menu_theme;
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
    curStatus.timeout_seconds = 5;
    curStatus.menu_theme = 'refind';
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
  if (validBootTimeout(res.timeout_seconds)) curStatus.timeout_seconds = res.timeout_seconds;
  if (validBootTheme(res.menu_theme)) curStatus.menu_theme = res.menu_theme;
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

function saveBootTheme(theme) {
  if (!validBootTheme(theme) || !curStatus || theme === bootTheme(curStatus)) return;
  const name = theme === 'dark' ? t('bootThemeDark') : t('bootThemeLight');
  return saveBootOption('set-theme', 'menu_theme', theme, fmt('bootThemeOk', {theme: name}));
}

function saveBootTimeout(seconds) {
  if (busy || Date.now() < modalGuardUntil || bootOptionBlocker(curStatus)) return;
  if (!validBootTimeout(seconds)) {
    showTimeoutInvalid(true);
    $('boot-timeout-input').focus();
    return;
  }
  editBootTimeout(false);
  if (seconds === bootTimeout(curStatus)) return;
  return saveBootOption('set-timeout', 'timeout_seconds', seconds, fmt('bootTimeoutOk', {seconds}));
}

async function saveBootOption(action, field, value, message) {
  if (busy || Date.now() < modalGuardUntil || bootOptionBlocker(curStatus)) return;
  setBusy(true);
  try {
    const res = await execAction(action, String(value));
    if (!res || res[field] !== value) throw new Error(t('failed'));
    // Menu appearance and timing are independent of an unsaved default-entry choice.
    const draftTarget = selectedTarget;
    applyRequestDelta(res);
    selectedTarget = draftTarget;
    showToast(message, 'ok');
    if (curStatus.other_wrapped) refresh(false);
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
      st.timeout_seconds = curStatus.timeout_seconds;
      st.menu_theme = curStatus.menu_theme;
      if (Array.isArray(st.entries)) {
        const hm = Number(st.hidden_mask || 0);
        st.entries.forEach((e) => {
          if (Number(e.id) > 0) e.hidden = ((hm & (1 << Number(e.id))) !== 0);
        });
      }
    }
    const keepDraft = curStatus && curStatus.wrapped && st.wrapped &&
      st.generation && curStatus.generation === st.generation && curStatus.target === st.target;
    curStatus = st;
    if (st.wrapped && !keepDraft) {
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

  $('boot-theme-row').querySelectorAll('[data-theme]').forEach(btn => {
    btn.addEventListener('click', () => saveBootTheme(btn.dataset.theme));
  });
  $('boot-timeout-options').querySelectorAll('[data-seconds]').forEach(btn => {
    btn.addEventListener('click', () => saveBootTimeout(Number(btn.dataset.seconds)));
  });
  $('boot-timeout-custom').addEventListener('click', () => editBootTimeout(true));
  $('boot-timeout-cancel').addEventListener('click', () => editBootTimeout(false));
  $('boot-timeout-input').addEventListener('input', () => showTimeoutInvalid(false));
  $('boot-timeout-form').addEventListener('submit', e => {
    e.preventDefault();
    const input = $('boot-timeout-input');
    saveBootTimeout(/^\d{1,2}$/.test(input.value) ? input.valueAsNumber : NaN);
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
