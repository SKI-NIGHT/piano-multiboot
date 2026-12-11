#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Exercise runtime selection and the native and Python initrd importers."""
import gzip
import json
import os
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
import piano_multiboot_offline as pm


def test_runtime(root):
    menu, bus, trace, marker = (root / name for name in ("bootmenu", "busctl", "trace", "seen"))
    menu.write_text(
        '#!/bin/sh\n'
        'if [ "$1" = --list ]; then\n'
        '  if [ "$SECONDS_SETTING" = 0 ]; then test -f "$MARKER" || exit 99; fi\n'
        '  printf "%s" "$MENU"; exit "$MENU_STATUS"\nfi\n'
        'if [ -e "$MARKER" ]; then exit 0; fi\n'
        'printf "menu\\n" >> "$TRACE"\nprintf "%s\\n" "$@" >> "$TRACE"\n'
        ': > "$MARKER"\nexit "$BOOT_STATUS"\n',
        encoding="ascii",
    )
    bus.write_text(
        '#!/bin/sh\n'
        'test -f "$MARKER" || exit 99\n'
        'printf "bus\\n" >> "$TRACE"\nprintf "%s\\n" "$@" >> "$TRACE"\n'
        'exit "$BOOT_STATUS"\n', encoding="ascii",
    )
    menu.chmod(0o755)
    bus.chmod(0o755)
    script = pm.AUTOBOOT_SCRIPT.replace(b"/bin/bootmenu", os.fsencode(menu))
    script = script.replace(b"/bin/busctl", os.fsencode(bus)).replace(b"/bin/toolbox ", b"")
    script = script.replace(b"/tmp/.bootmenu-shown", os.fsencode(marker))
    win = "UEFI\twindows:sdb18\tWindows Boot Manager\tsdb18 /EFI/Microsoft/Boot/bootmgfw.efi\n"
    other = "BLS\tlinux:1\tLinux\tother partition\n"
    for listing, menu_rc, boot_rc, selected in (
        (other + win, 0, 0, "windows:sdb18"),
        (win.replace("sdb18", "nvme0n1p5"), 0, 0, "windows:nvme0n1p5"),
        (other, 0, 0, None),
        (win + win.replace("sdb18", "sdc1"), 0, 0, None),
        (win, 1, 0, None),
        (win.replace("sdb18", 'sdb18"'), 0, 0, None),
        (win.replace("UEFI\t", "BLS\t"), 0, 0, None),
        (win, 0, 1, "windows:sdb18"),
    ):
        for seconds, preseed in ((0, True), (0, False), (3, False), (60, False)):
            trace.unlink(missing_ok=True)
            marker.unlink(missing_ok=True)
            if preseed:
                marker.write_bytes(pm.AUTOBOOT_MENU_MARKER)
            env = dict(os.environ, MENU=listing, MENU_STATUS=str(menu_rc),
                       BOOT_STATUS=str(boot_rc), TRACE=str(trace), MARKER=str(marker),
                       SECONDS_SETTING=str(seconds))
            subprocess.run(["sh", "-s", "--", str(seconds)], input=script, env=env, check=True)
            if seconds == 0:
                actual = trace.read_text(encoding="ascii").splitlines()
                assert actual[-2:] == ["menu", "--startup"]
                # A returning Boot call, including error, releases the normal menu.
                if selected is None:
                    assert actual == ["menu", "--startup"]
                else:
                    assert actual[:-3] == ["bus", "--timeout", "-1", "call", "/system/bootmgr", "Boot"]
                    assert json.loads(actual[-3]) == {"id": selected}
                assert marker.read_bytes() == b""
            elif selected is None:
                assert not trace.exists() and not marker.exists(), listing
            else:
                actual = trace.read_text(encoding="ascii").splitlines()
                assert actual == ["menu", "--startup", "--timeout", str(seconds), "--default", selected]
                assert marker.exists() == (boot_rc == 0)


def package_parts(payload):
    h = pm.parse_uefi_pkg(payload)
    k, kc, kr, d, ds, i, il = h.params
    return (payload[k:k + kc], kr, payload[d:d + ds], payload[i:i + il],
            payload[h.pogo_rel:h.pogo_rel + h.pogo_bytes])


def cpio_files(archive):
    pos = 0
    while archive[pos:pos + 6] in (b"070701", b"070702"):
        namesize = int(archive[pos + 94:pos + 102], 16)
        size = int(archive[pos + 54:pos + 62], 16)
        name_end = pos + 110 + namesize
        name = archive[pos + 110:name_end - 1].decode().removeprefix("./")
        if name == "TRAILER!!!":
            return
        data = pm.align_to(name_end, 4)
        yield name, archive[data:data + size]
        pos = pm.align_to(data + size, 4)
    raise AssertionError("CPIO trailer not found")


def test_foreign_startup_marker():
    foreign = pm._cpio_newc_entry(pm.AUX_AUTOBOOT_MARKER_PATH, 0o100644, b"vendor marker", 2)
    archive = foreign + pm._cpio_newc_entry("TRAILER!!!", 0, b"", 0)
    assert pm.rewrite_aux_autoboot(archive, -1) == archive
    hidden = pm.rewrite_aux_autoboot(archive, 0)
    assert hidden.startswith(foreign)
    markers = [data for path, data in cpio_files(hidden) if path == pm.AUX_AUTOBOOT_MARKER_PATH]
    assert markers == [b"vendor marker"]


def make_legacy(payload):
    h = pm.parse_uefi_pkg(payload)
    out = bytearray(payload)
    out[:pm.PAGE] = bytes(pm.PAGE)
    struct.pack_into("<16sII10Q", out, 0, b"PIANO-WINAUXv1", 1, 160,
                     len(out), *h.params, h.pogo_rel, h.pogo_bytes)
    out[112:144] = pm.hashlib.sha256(out[pm.PAGE:]).digest()
    return bytes(out)


def test_import(root, native):
    kernel = bytearray(random.Random(0).randbytes(4096) + bytes(0x100000 - 4096))
    kernel[56:60] = b"ARMd"
    dtb = struct.pack(">II", 0xD00DFEED, 4096) + b"xiaomi,piano\0"
    region = gzip.compress(kernel, compresslevel=0, mtime=0) + dtb.ljust(4096, b"\0")
    unrelated = b"unrelated service to preserve\n"
    tools = (
        ([sys.executable, str(Path(pm.__file__)), "pack-uefi"], ["--file"]),
        ([native, "import-uefi"], ["--file"]),
    )
    for custom in (False, True):
        initrd = pm._cpio_newc_entry("padding", 0o100644, bytes(4096), 2)
        initrd += pm._cpio_newc_entry("etc/esysmgr/units/other.yaml", 0o100644, unrelated, 3)
        if custom:
            initrd += pm._cpio_newc_entry("./" + pm.AUX_AUTOBOOT_UNIT_PATH, 0o100644, b"old unit\n", 1)
        initrd += pm._cpio_newc_entry("TRAILER!!!", 0, b"", 0)
        header = b"ANDROID!" + struct.pack("<9I", len(region), 0, len(initrd), 0, 0, 0, 0, 2048, 0)
        raw = header.ljust(2048, b"\0") + region.ljust(pm.align_to(len(region), 2048), b"\0") + initrd
        raw_source = root / "aux.img"
        raw_source.write_bytes(raw)
        for tool, args in tools:
            output = root / "aux.uefi"
            for source in (raw_source, root / "modern.uefi", root / "legacy.bin"):
                for mode in (None, -1, 0, 3, 60):
                    flags = [] if mode is None else ["--direct-windows", str(int(mode >= 0))]
                    if mode is not None and mode >= 0:
                        flags += ["--windows-menu-seconds", str(mode)]
                    subprocess.run(tool + args + [str(source), "--output", str(output)] + flags,
                                   check=True, stdout=subprocess.DEVNULL)
                    payload = output.read_bytes()
                    parts = package_parts(payload)
                    expected = (pm.ensure_direct_windows_initrd(initrd) if source == raw_source
                                else baseline[3]) if mode is None else pm.rewrite_aux_autoboot(
                                    initrd if source == raw_source else baseline[3], mode)
                    assert parts[3] == expected and unrelated in parts[3], (tool, source, mode)
                    if source != raw_source:
                        assert parts[:3] == baseline[:3] and parts[4] == baseline[4]
                    if source == raw_source and mode is None:
                        # Keep the raw-default kernel encoding of each importer in the seed package.
                        baseline = parts
                        (root / "modern.uefi").write_bytes(payload)
                        (root / "legacy.bin").write_bytes(make_legacy(payload))
                    info = pm.inspect_uefi_bytes(payload)
                    if mode is None and source == raw_source and not custom:
                        assert info["has_autoboot"] and info["windows_menu_seconds"] == 3
                    if mode is not None:
                        assert info["has_autoboot"] == (mode >= 0)
                        assert info["windows_menu_seconds"] == (mode if mode >= 0 else None)
                        markers = [data for path, data in cpio_files(parts[3]) if path == pm.AUX_AUTOBOOT_MARKER_PATH]
                        assert markers == ([pm.AUTOBOOT_MENU_MARKER] if mode == 0 else [])



def test_existing_boot(root, native, stock, payload_dir, other_entry):
    py = [sys.executable, str(Path(pm.__file__))]
    other_entry = str(Path(other_entry).resolve())
    wrapped, new_c, new_py = (root / n for n in ("wrapped.img", "native.img", "offline.img"))
    aux = root / "modern.uefi"
    subprocess.run(py + ["install", "-i", stock, "-o", str(wrapped), "--payload-dir", payload_dir,
                         "--entry", other_entry, "--entry", str(aux), "--target", "entry:2",
                         "--hide", "1"], check=True, stdout=subprocess.DEVNULL)
    original = wrapped.read_bytes()
    stock_bytes, original_meta, first_core, request_offset = pm.restore_multiv2_boot(original)
    before = pm.inspect_boot_image(original)
    export_dir = root / "exported"
    export_dir.mkdir()
    subprocess.run([native, "export-entries", "--device", str(wrapped),
                    "--output", str(export_dir)], check=True, stdout=subprocess.DEVNULL)
    assert wrapped.read_bytes() == original
    status_args = [native, "status", "--device", str(wrapped), "--payload-dir", payload_dir]
    missing = json.loads(subprocess.check_output(status_args + ["--entries-file", os.devnull]))
    restored_cache = json.loads(subprocess.check_output(
        status_args + ["--entries-file", str(export_dir / "entries.conf")]))
    assert missing["same_selector"] and missing["same_pogo"] and not missing["same_entries"]
    assert restored_cache["same_entries"] and restored_cache["same_core"]
    # The valid second page must survive either damage or an obsolete target on page 0.
    generation = original_meta.bundle_sha256[:16]
    with wrapped.open("r+b") as image:
        for first in (bytes(pm.PAGE), pm.make_request_page_v2(generation, 2, 4, 0)):
            image.seek(request_offset)
            image.write(first)
            image.flush()
            native_state = json.loads(subprocess.check_output(status_args))
            request = Path(native).with_name("piano-multiboot-request")
            cli_state = json.loads(subprocess.check_output([str(request), "status", "--device", str(wrapped)]))
            offline_state = pm.inspect_boot_image(wrapped.read_bytes())
            for state in (native_state, cli_state, offline_state):
                for key in ("target", "hidden_mask"):
                    assert state[key] == before[key], (key, state[key], before[key])
    # Leave page 0 invalid while exercising C and Python repacking.
    # Install the same payloads in a new order, then remove either entry.
    for entries, target, hidden in (
        ([aux, other_entry], 2, 4),
        ([aux], 2, 0),
        ([other_entry], 0, 2),
    ):
        for out in (new_c, new_py):
            out.unlink(missing_ok=True)
        entry_args = [arg for entry in entries for arg in ("--entry", str(entry))]
        subprocess.run([native, "install", "--device", str(wrapped), "--output", str(new_c),
                        "--payload-dir", payload_dir] + entry_args, check=True, stdout=subprocess.DEVNULL)
        subprocess.run(py + ["install", "-i", str(wrapped), "-o", str(new_py),
                             "--payload-dir", payload_dir] + entry_args, check=True, stdout=subprocess.DEVNULL)
        assert new_c.read_bytes() == new_py.read_bytes()
        migrated = pm.inspect_boot_image(new_c.read_bytes())
        assert (migrated["target"], migrated["hidden_mask"]) == (target, hidden)

    # The inactive slot is normally a stock BOOT. Exercise the flags used to copy its policy.
    new_c.unlink()
    subprocess.run([native, "install", "--device", stock, "--output", str(new_c),
                    "--payload-dir", payload_dir, "--entries-file", str(export_dir / "entries.conf"),
                    "--target", f"entry:{before['target'] - 1}", "--hidden-mask", str(before["hidden_mask"])],
                   check=True, stdout=subprocess.DEVNULL)
    inactive = pm.inspect_boot_image(new_c.read_bytes())
    for key in ("target", "hidden_mask", "entries", "stock_sha256"):
        assert inactive[key] == before[key]

    for enabled, seconds in ((1, 3), (1, 0), (0, 0)):
        flags = ["--direct-windows", str(enabled), "--windows-menu-seconds", str(seconds)]
        for out in (new_c, new_py):
            out.unlink(missing_ok=True)
        subprocess.run([native, "windows-direct", "--device", str(wrapped), "--entry-id", "2",
                        "--output", str(new_c)] + flags, check=True, stdout=subprocess.DEVNULL)
        subprocess.run(py + ["windows-direct", "-i", str(wrapped), "-o", str(new_py), "-e", "2"] + flags,
                       check=True, stdout=subprocess.DEVNULL)
        data = new_c.read_bytes()
        assert data == new_py.read_bytes()
        snapshot = pm.inspect_boot_image(data)
        for k in ("target", "hidden_mask", "stock_sha256"):
            assert before[k] == snapshot[k], k
        assert snapshot["entries"][:2] == before["entries"][:2]
        assert snapshot["entries"][2]["has_autoboot"] == bool(enabled)
        assert snapshot["entries"][2]["windows_menu_seconds"] == (seconds if enabled else None)
        restored, new_meta, new_core, _ = pm.restore_multiv2_boot(data)
        assert restored == stock_bytes
        assert first_core == new_core
        off1 = pm.PAGE + original_meta.pogo_fw_off
        off2 = pm.PAGE + new_meta.pogo_fw_off
        assert original_meta.pogo_fw_bytes == new_meta.pogo_fw_bytes
        assert original[off1:off1 + original_meta.pogo_fw_bytes] == data[off2:off2 + new_meta.pogo_fw_bytes]
        new_c.replace(wrapped)


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as td:
        root = Path(td)
        test_runtime(root)
        test_foreign_startup_marker()
        test_import(root, sys.argv[1])
        if len(sys.argv) > 2:
            test_existing_boot(root, *sys.argv[1:])
    print("AuxiliaryOS Windows autoboot checks passed.")
