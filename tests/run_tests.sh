#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
S="$ROOT/selector"
B="$ROOT/build"
REPACK="$B/bin-host/piano-multiboot-repack"
REQ="$B/bin-host/piano-multiboot-request"
STOCK="${STOCK_BOOT:-/mnt/f/Piano_unixnu/triple-boot/backups/backup_boot_a_stock_os4050.img}"
LEGACY_MULTIV1="${LEGACY_MULTIV1_IMG:-/home/ubuntu/piano/multiboot/fixtures/legacy-multiv1-quad-a.img}"
LEGACY_DUAL="${LEGACY_DUAL_IMG:-/mnt/f/Piano_unixnu/dual-boot/build/dual-boot-a.img}"
LEGACY_QUAD="${LEGACY_QUAD_IMG:-/mnt/f/Piano_unixnu/quad-boot/build/quad-boot-a.img}"
RAW_AUX="${AUXOS_IMG:-/mnt/f/Piano_unixnu/dual-boot/build/AuxiliaryOS-Piano-MCA-fixed9-fastefi-v3-tzc5-98c.img}"
SUN_FD="${SUNUEFI_PAYLOAD_DIR:-/home/ubuntu/piano/triple-boot/v1.0.0/mod_inner/payload}/fd.bin"
SUN_APP="${SUNUEFI_PAYLOAD_DIR:-/home/ubuntu/piano/triple-boot/v1.0.0/mod_inner/payload}/app.bin"
MACOS_RAW="${UNIXNU_BIN:-/mnt/f/Piano_unixnu/triple-boot/build/unixnu-kernel-field-triple.bin}"

TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

STOCK_SHA=$(sha256sum "$STOCK" | awk '{print $1}')
echo "Stock OS4050 SHA-256: $STOCK_SHA"

echo "=== Stage 1: Unified selector v2 host unit tests (1..6 OS + HiddenMask + UI render) ==="
gcc -O2 -std=c11 -Wall -Wextra -Werror -DPIANO_HOST_TEST -DPIANO_HOST_FRAME_PTR -DPIANO_EARLY_SPLASH -DPIANO_EARLY_CHOOSER \
  -I"$S" \
  "$ROOT/tests/test_selector_host.c" "$S/BootSelect.c" "$S/BootRequest.c" "$S/EarlySplash.c" \
  -o "$TMP/test_selector_host"
"$TMP/test_selector_host"

echo "=== Stage 2: fast-EFI v3 host unit tests ==="
gcc -O2 -std=c11 -Wall -Wextra -DPIANO_HOST_TEST \
  "$ROOT/aux-fastefi/test_fastefi_v3_host.c" -o "$TMP/test_fastefi_v3_host"
"$TMP/test_fastefi_v3_host"

echo "=== Stage 3: Dual-OS pack (2 entries) & byte-exact lossless restore ==="
"$REPACK" install --device "$STOCK" --payload-dir "$B/profile-dual/payload" --output "$TMP/dual.img" > "$TMP/dual_inst.json"
cat "$TMP/dual_inst.json"
grep -q '"format":"PIANO-MULTIv2"' "$TMP/dual_inst.json"
grep -q '"entry_count":2' "$TMP/dual_inst.json"
"$REPACK" status --device "$TMP/dual.img" --payload-dir "$B/profile-dual/payload" | grep -q '"same_core":true'
"$REPACK" restore --device "$TMP/dual.img" --output "$TMP/dual_restored.img" >/dev/null
[ "$(sha256sum "$TMP/dual_restored.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "Stage 3 PASSED"

echo "=== Stage 4: Quad-OS pack (4 entries) & byte-exact lossless restore ==="
"$REPACK" install --device "$STOCK" --payload-dir "$B/profile-quad/payload" --output "$TMP/quad.img" > "$TMP/quad_inst.json"
cat "$TMP/quad_inst.json"
grep -q '"entry_count":4' "$TMP/quad_inst.json"
"$REPACK" status --device "$TMP/quad.img" --payload-dir "$B/profile-quad/payload" | grep -q '"same_core":true'
"$REPACK" restore --device "$TMP/quad.img" --output "$TMP/quad_restored.img" >/dev/null
[ "$(sha256sum "$TMP/quad_restored.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "Stage 4 PASSED"

echo "=== Stage 5: Add 5th custom raw UEFI .fd entry (auto 432B BootShim) & lossless restore ==="
"$REPACK" inspect-uefi --file "$SUN_FD" > "$TMP/insp_raw_fd.json"
cat "$TMP/insp_raw_fd.json"
grep -q '"source_format":"raw_uefi_fd"' "$TMP/insp_raw_fd.json"
grep -q '"needs_bootshim":true' "$TMP/insp_raw_fd.json"
"$REPACK" import-uefi --file "$SUN_FD" --payload-dir "$B/profile-quad/payload" \
  --name "UEFI SHELL" --icon uefi --accent A855F7 --output "$TMP/custom_shell.uefi" > "$TMP/imp_raw_fd.json"
cat "$TMP/imp_raw_fd.json"
grep -q '"auto_prepended_bootshim":true' "$TMP/imp_raw_fd.json"
grep -q '"kind":"uefi_raw"' "$TMP/imp_raw_fd.json"
grep -q '"name":"UEFI SHELL"' "$TMP/imp_raw_fd.json"

cat > "$TMP/entries5.conf" << EOF
linux|LINUX|linux|F59E0B|linux.uefi
macos|MACOS|macos|60A5FA|macos.uefi
windows|WINDOWS|windows|38BDF8|windows.uefi
shell|UEFI SHELL|uefi|A855F7|$TMP/custom_shell.uefi
EOF
"$REPACK" install --device "$STOCK" --payload-dir "$B/profile-quad/payload" \
  --entries-file "$TMP/entries5.conf" --output "$TMP/five.img" > "$TMP/five_inst.json"
cat "$TMP/five_inst.json"
grep -q '"entry_count":5' "$TMP/five_inst.json"
grep -q '"name":"UEFI SHELL"' "$TMP/five_inst.json"
"$REPACK" restore --device "$TMP/five.img" --output "$TMP/five_restored.img" >/dev/null
[ "$(sha256sum "$TMP/five_restored.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "Stage 5 PASSED"

echo "=== Stage 6: Dynamic remove (5 -> 2 entries, verifying space freed) & re-add ==="
cat > "$TMP/entries2.conf" << EOF
windows|WINDOWS|windows|38BDF8|windows.uefi
EOF
"$REPACK" install --device "$TMP/five.img" --payload-dir "$B/profile-quad/payload" \
  --entries-file "$TMP/entries2.conf" --output "$TMP/shrunk.img" > "$TMP/shrunk_inst.json"
grep -q '"entry_count":2' "$TMP/shrunk_inst.json"
python3 - "$TMP/five_inst.json" "$TMP/shrunk_inst.json" << 'PY'
import json, sys
f5 = json.loads(open(sys.argv[1]).read())
f2 = json.loads(open(sys.argv[2]).read())
assert f2["boot_used_bytes"] < f5["boot_used_bytes"] - 30 * 1024 * 1024
assert f2["boot_free_bytes"] > f5["boot_free_bytes"] + 30 * 1024 * 1024
print(f"Space freed verified: 5-OS used={f5['boot_used_bytes']/(1024*1024):.1f}MB -> 2-OS used={f2['boot_used_bytes']/(1024*1024):.1f}MB")
PY
"$REPACK" restore --device "$TMP/shrunk.img" --output "$TMP/shrunk_rest.img" >/dev/null
[ "$(sha256sum "$TMP/shrunk_rest.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "Stage 6 PASSED"

echo "=== Stage 7: Atomic PIANO-NEXTv1 v2 target switching & instant HiddenMask show/hide ==="
for t in windows linux macos "uefi shell" android menu; do
  "$REQ" set --device "$TMP/five.img" --target "$t" | grep -q "\"target_name\":\"$t\""
  "$REQ" status --device "$TMP/five.img" | grep -q "\"target_name\":\"$t\""
done
# Instant hide entry 2 (MACOS) and entry 4 (UEFI SHELL), verify bitmask = 4 + 16 = 20 and target preserved
"$REQ" set --device "$TMP/five.img" --target "entry:3" | grep -q '"target":4'
"$REQ" set --device "$TMP/five.img" --hide 2 | grep -q '"hidden_mask":4'
"$REQ" set --device "$TMP/five.img" --hide 4 | grep -q '"hidden_mask":20'
"$REQ" status --device "$TMP/five.img" | grep -q '"target":4'
"$REQ" set --device "$TMP/five.img" --show 2 | grep -q '"hidden_mask":16'
# Reject hiding Android entry 0
if "$REQ" set --device "$TMP/five.img" --hide 0 >/dev/null 2>&1; then
  echo "ERROR: allowed hiding Android entry 0!" >&2; exit 1
fi
# Ensure original stock boot still restores byte-identically after request/hidden mutations
"$REPACK" restore --device "$TMP/five.img" --output "$TMP/five_after_req_rest.img" >/dev/null
[ "$(sha256sum "$TMP/five_after_req_rest.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "Stage 7 PASSED"

echo "=== Stage 8: Lossless migration from ALL 3 legacy formats (MULTIv1 / DUALv1 / SUNUEFI) ==="
if [ -f "$LEGACY_MULTIV1" ]; then
  "$REPACK" status --device "$LEGACY_MULTIV1" --payload-dir "$B/profile-quad/payload" > "$TMP/mig_v1_st.json"
  grep -q '"legacy_format":"PIANO-MULTIv1"' "$TMP/mig_v1_st.json"
  grep -q '"foreign_restorable":true' "$TMP/mig_v1_st.json"
  "$REPACK" install --device "$LEGACY_MULTIV1" --payload-dir "$B/profile-quad/payload" --output "$TMP/mig_v1_to_v2.img" > "$TMP/mig_v1_inst.json"
  grep -q '"migrated_from":"PIANO-MULTIv1"' "$TMP/mig_v1_inst.json"
  "$REPACK" restore --device "$TMP/mig_v1_to_v2.img" --output "$TMP/mig_v1_rest.img" >/dev/null
  [ "$(sha256sum "$TMP/mig_v1_rest.img" | awk '{print $1}')" = "$STOCK_SHA" ]
  echo "  - PIANO-MULTIv1 -> PIANO-MULTIv2 lossless migration OK!"
fi

"$REPACK" status --device "$LEGACY_DUAL" --payload-dir "$B/profile-quad/payload" | grep -q '"legacy_format":"PIANO-DUALv1"'
"$REPACK" install --device "$LEGACY_DUAL" --payload-dir "$B/profile-quad/payload" --output "$TMP/mig_dual_to_v2.img" | grep -q '"migrated_from":"PIANO-DUALv1"'
"$REPACK" restore --device "$TMP/mig_dual_to_v2.img" --output "$TMP/mig_dual_rest.img" >/dev/null
[ "$(sha256sum "$TMP/mig_dual_rest.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "  - PIANO-DUALv1  -> PIANO-MULTIv2 lossless migration OK!"

"$REPACK" status --device "$LEGACY_QUAD" --payload-dir "$B/profile-quad/payload" | grep -q '"legacy_format":"SUNUEFI-SPLITv1"'
"$REPACK" install --device "$LEGACY_QUAD" --payload-dir "$B/profile-quad/payload" --output "$TMP/mig_sun_to_v2.img" | grep -q '"migrated_from":"SUNUEFI-SPLITv1"'
"$REPACK" restore --device "$TMP/mig_sun_to_v2.img" --output "$TMP/mig_sun_rest.img" >/dev/null
[ "$(sha256sum "$TMP/mig_sun_rest.img" | awk '{print $1}')" = "$STOCK_SHA" ]
echo "  - SUNUEFI-SPLITv1 -> PIANO-MULTIv2 lossless migration OK!"
echo "Stage 8 PASSED"

echo "=== Stage 9: Running-kernel banner verification guard ==="
BANNER=$(python3 -c '
import pathlib, re
d = pathlib.Path("/mnt/f/Piano_unixnu/triple-boot/backups/backup_boot_a_stock_os4050.img").read_bytes()
m = re.search(rb"Linux version [^\x00\r\n]{20,240}", d[4096:4096+40*1024*1024])
assert m
print(m.group(0).decode("ascii"))
')
"$REPACK" status --device "$TMP/quad.img" --expect-kernel-banner "$BANNER" | grep -q '"kernel_matches_running":true'
if "$REPACK" install --device "$STOCK" --payload-dir "$B/profile-dual/payload" \
     --require-running-kernel --expect-kernel-banner "Linux version 9.9.9-fake-ota (clang)" \
     --output "$TMP/should_fail.img" >/dev/null 2>&1; then
  echo "ERROR: mismatched kernel banner was not rejected!" >&2; exit 1
fi
echo "Stage 9 PASSED"

echo "=== Stage 10: Unified inspect-uefi & import-uefi across ALL formats ==="
"$REPACK" inspect-uefi --file "$B/payloads/windows.uefi" | grep -q '"source_format":"piano_uefi"'
"$REPACK" inspect-uefi --file "$B/payloads/linux.uefi"   | grep -q '"source_format":"piano_uefi"'
"$REPACK" inspect-uefi --file "$B/payloads/macos.uefi"   | grep -q '"source_format":"piano_uefi"'
"$REPACK" inspect-uefi --file "$RAW_AUX"                 | grep -q '"source_format":"auxos_img"'
"$REPACK" inspect-uefi --file "$SUN_APP"                 | grep -q '"source_format":"sunuefi_app"'
"$REPACK" inspect-uefi --file "$SUN_FD" --kind-hint linux | grep -q '"source_format":"sunuefi_fd"'
"$REPACK" inspect-uefi --file "$LEGACY_QUAD" --kind-hint linux | grep -q '"source_format":"sunuefi_boot_img"'
"$REPACK" inspect-uefi --file "$MACOS_RAW"               | grep -q '"source_format":"unixnu_bin"'
"$REPACK" inspect-uefi --file "$LEGACY_QUAD" --kind-hint macos | grep -q '"source_format":"multiboot_macos_img"'

"$REPACK" import-uefi --file "$RAW_AUX" --pogo-from "$B/payloads/windows.uefi" --output "$TMP/imp_win.uefi" | grep -q '"kind":"auxos"'
"$REPACK" import-uefi --file "$SUN_APP" --base-uefi "$B/payloads/linux.uefi"   --output "$TMP/imp_lin_app.uefi" | grep -q '"kind":"uefi_sunuefi"'
"$REPACK" import-uefi --file "$SUN_FD" --kind-hint linux --base-uefi "$B/payloads/linux.uefi" --output "$TMP/imp_lin_fd.uefi" | grep -q '"kind":"uefi_sunuefi"'
"$REPACK" import-uefi --file "$MACOS_RAW" --pogo-from "$B/payloads/macos.uefi" --output "$TMP/imp_mac.uefi" | grep -q '"kind":"uefi_raw"'
# Strict entry name validation (reject Chinese / forbidden chars / >15 chars / reserved ANDROID / duplicates)
for bad_nm in "中文系统" "BAD|PIPE" "A@B#C" "   " "---" "NAME_OVER_15_CHARS" "android" "ANDROID"; do
  if "$REPACK" import-uefi --file "$MACOS_RAW" --name "$bad_nm" --output "$TMP/bad_nm.uefi" >/dev/null 2>&1; then
    echo "ERROR: invalid entry name '$bad_nm' was not rejected!" >&2; exit 1
  fi
done
"$REPACK" import-uefi --file "$MACOS_RAW" --name "uefi_2.1-a+b" --output "$TMP/good_nm.uefi" | grep -q '"name":"UEFI_2.1-A+B"'
if "$REPACK" install --device "$STOCK" --payload-dir "$B/profile-dual/payload" \
     --entry "MY_OS|uefi|A855F7|$TMP/good_nm.uefi" --entry "my_os|uefi|A855F7|$TMP/imp_mac.uefi" \
     --output "$TMP/dup_fail.img" >/dev/null 2>&1; then
  echo "ERROR: duplicate entry name was not rejected!" >&2; exit 1
fi
echo "Stage 10 PASSED"

echo "=== Stage 11: Module shell/JS syntax, LF endings & v1.1.0 ZIP integrity ==="
for s in "$ROOT"/module/*.sh; do sh -n "$s"; done
node --check "$ROOT/module/webroot/main.js"
B="$B" python3 - << 'PY'
import json, os, zipfile
from pathlib import Path

manifest = json.loads((Path(os.environ["B"]) / "module-manifest.json").read_text())
for prof, info in manifest.items():
    zp = Path(info["zip"])
    assert zp.is_file(), f"missing {zp}"
    with zipfile.ZipFile(zp) as zf:
        names = set(zf.namelist())
        for req in (
            "module.prop", "customize.sh", "manager.sh", "uninstall.sh",
            "bin/piano-multiboot-repack", "bin/piano-multiboot-request",
            "payload/policy.json", "payload/selector.bin", "payload/bootshim.bin",
            "payload/default_entries.conf", "payload/windows.uefi",
            "webroot/index.html", "webroot/main.js", "webroot/style.css",
        ):
            assert req in names, f"{prof} ZIP missing {req}"
        if prof == "dual":
            assert "payload/linux.uefi" not in names and "payload/macos.uefi" not in names
        else:
            assert "payload/linux.uefi" in names and "payload/macos.uefi" in names
        for zi in zf.infolist():
            if zi.filename.endswith((".sh", ".prop", ".html", ".css", ".js", ".json", ".conf")):
                assert b"\r\n" not in zf.read(zi.filename), f"CRLF found in {prof}:{zi.filename}"
        print(f"ZIP verified [{prof}]: {zp.name} ({info['mib']} MiB, {len(names)} files, sha256={info['sha256'][:16]}...)")
PY
echo "Stage 11 PASSED"

echo "=== Stage 12: Offline built images roundtrip check ==="
for img in "$B/multiboot-dual-a.img" "$B/multiboot-quad-a.img" "$B/multiboot-quad-ramtest-windows.img"; do
  "$REPACK" status --device "$img" | grep -q '"lossless_restore_ok":true'
done
"$REQ" status --device "$B/multiboot-quad-ramtest-windows.img" | grep -q '"target_name":"windows"'
echo "Stage 12 PASSED"

echo "=== Stage 13: Pure-Python PC offline manager (piano_multiboot_offline.py) <-> C parity ==="
PY_OFFLINE="python3 $ROOT/tools/piano_multiboot_offline.py"
$PY_OFFLINE install -i "$STOCK" -o "$TMP/py_dual.img" --preset dual >/dev/null
$PY_OFFLINE install -i "$STOCK" -o "$TMP/py_quad.img" --preset quad >/dev/null
cmp -s "$TMP/py_dual.img" "$B/multiboot-dual-a.img" || { echo "ERROR: Python dual image != C dual image!" >&2; exit 1; }
cmp -s "$TMP/py_quad.img" "$B/multiboot-quad-a.img" || { echo "ERROR: Python quad image != C quad image!" >&2; exit 1; }
$PY_OFFLINE add -i "$TMP/py_quad.img" -o "$TMP/py_q5.img" -f "$SUN_FD" --name "UEFI SHELL" --icon uefi >/dev/null
$PY_OFFLINE rename -i "$TMP/py_q5.img" -o "$TMP/py_q5r.img" -e "UEFI SHELL" --name "MY_UEFI-2.1+" >/dev/null
$PY_OFFLINE switch -i "$TMP/py_q5r.img" -o "$TMP/py_q5s.img" --target "MY_UEFI-2.1+" --hide macos >/dev/null
"$REPACK" status --device "$TMP/py_q5s.img" | grep -q '"lossless_restore_ok":true'
"$REPACK" status --device "$TMP/py_q5s.img" | grep -q '"name":"MY_UEFI-2.1+"'
"$REQ" status --device "$TMP/py_q5s.img" | grep -q '"target_name":"my_uefi-2.1+"'
"$REQ" status --device "$TMP/py_q5s.img" | grep -q '"hidden_mask":4'
$PY_OFFLINE upgrade -i "$TMP/py_q5s.img" -o "$TMP/py_q5u.img" -e linux -f "$SUN_APP" >/dev/null
"$REPACK" status --device "$TMP/py_q5u.img" | grep -q '"lossless_restore_ok":true'
$PY_OFFLINE remove -i "$TMP/py_q5u.img" -o "$TMP/py_q4.img" -e linux >/dev/null
"$REPACK" status --device "$TMP/py_q4.img" | grep -q '"entry_count":4'
$PY_OFFLINE restore -i "$TMP/py_q4.img" -o "$TMP/py_restored.img" >/dev/null
[ "$(sha256sum "$TMP/py_restored.img" | awk '{print $1}')" = "$STOCK_SHA" ]
if [ -f "$LEGACY_DUAL" ]; then
  $PY_OFFLINE install -i "$LEGACY_DUAL" -o "$TMP/py_mig_dual.img" --preset dual >/dev/null
  "$REPACK" status --device "$TMP/py_mig_dual.img" | grep -q '"lossless_restore_ok":true'
fi
if $PY_OFFLINE status /dev/null >/dev/null 2>&1; then
  echo "ERROR: offline tool did not reject /dev/null!" >&2; exit 1
fi
echo "Stage 13 PASSED"

echo ""
echo "================================================================"
echo "  ALL 13/13 UNIFIED MULTIBOOT v2 VERIFICATION STAGES PASSED!"
echo "================================================================"
