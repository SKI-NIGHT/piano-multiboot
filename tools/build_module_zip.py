#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Package the Piano MultiBoot Lite Magisk / KernelSU / SukiSU module ZIP.

The module ships only infrastructure (selector, static tools, WN8030 keyboard
firmware and policy.json). OS / UEFI payloads are imported by the user in the
WebUI and stored under /data/adb/piano-multiboot/entries/.
"""
import hashlib
import json
import os
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOD = ROOT / "module"
BUILD = ROOT / "build"
# Outputs (staged payload + ZIP) may be redirected, e.g. by the test suite.
OUT = Path(os.environ.get("PIANO_STAGE_DIR") or BUILD)
PAYLOAD = OUT / "profile-lite" / "payload"

EXEC_FILES = {
    "META-INF/com/google/android/update-binary",
    "action.sh",
    "common.sh",
    "customize.sh",
    "manager.sh",
    "service.sh",
    "uninstall.sh",
    "bin/piano-multiboot-repack",
    "bin/piano-multiboot-request",
}
TEXT_EXTS = {".sh", ".prop", ".html", ".css", ".js", ".json", ".conf", ".md"}
PAYLOAD_FILES = ("selector.bin", "pogo_fw.lz4", "policy.json")
LZ4_FRAME_MAGIC = b"\x04\x22\x4d\x18"

MODULE_NAME = "Piano 多系统引导助手 (Lite)"
MODULE_DESC = (
    "Xiaomi Pad 8 Pro (piano) 统一多系统 Pre-UEFI 引导 v2（内置 WN8030 键盘固件，不含第三方系统载荷；"
    "在 WebUI 中导入 .uefi / SunUEFI / AuxiliaryOS / 自带 BootShim 的 UEFI 镜像；支持 1-6 条目、OTA 重装、无损还原）。"
)


def read_module_meta() -> tuple[str, str, str]:
    ver, code, update_json = "0.0.0", "0", ""
    for line in (MOD / "module.prop").read_text(encoding="utf-8").splitlines():
        if line.startswith("version="):
            ver = line.split("=", 1)[1].strip()
        elif line.startswith("versionCode="):
            code = line.split("=", 1)[1].strip()
        elif line.startswith("updateJson="):
            update_json = line.split("=", 1)[1].strip()
    repo = os.environ.get("PIANO_GITHUB_REPO", "").strip()
    if repo:
        update_json = f"https://github.com/{repo}/releases/latest/download/update.json"
    return ver, code, update_json


def render_module_prop() -> bytes:
    ver, code, update_json = read_module_meta()
    lines = [
        "id=piano_multiboot",
        f"name={MODULE_NAME}",
        f"version={ver}",
        f"versionCode={code}",
        "author=PianoWoa",
        f"description={MODULE_DESC}",
    ]
    if update_json:
        lines.append(f"updateJson={update_json}")
    return ("\n".join(lines) + "\n").encode("utf-8")


def add_bytes(zf: zipfile.ZipFile, arcname: str, raw: bytes) -> None:
    zi = zipfile.ZipInfo(arcname, date_time=(2026, 12, 8, 12, 0, 0))
    zi.compress_type = zipfile.ZIP_DEFLATED
    mode = 0o755 if arcname in EXEC_FILES else 0o644
    zi.external_attr = (0o100000 | mode) << 16
    zf.writestr(zi, raw)


def add_file(zf: zipfile.ZipFile, arcname: str, src: Path) -> None:
    raw = src.read_bytes()
    if src.suffix in TEXT_EXTS or arcname.endswith(("update-binary", "updater-script")):
        raw = raw.replace(b"\r\n", b"\n")
    add_bytes(zf, arcname, raw)


def stage_payload() -> Path:
    sel_bin = BUILD / "selector.bin"
    sel_json = BUILD / "selector.json"
    pogo = Path(os.environ.get("POGO_FW") or BUILD / "pogo_fw.lz4")
    if not pogo.is_file():
        raise SystemExit("missing pogo_fw.lz4: run python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4")
    pogo_data = pogo.read_bytes()
    if not 64 <= len(pogo_data) <= 128 * 1024 or pogo_data[:4] != LZ4_FRAME_MAGIC:
        raise SystemExit("invalid pogo_fw.lz4")
    if not sel_bin.is_file() or not sel_json.is_file():
        raise SystemExit(f"missing built selector artifacts: {sel_bin} / {sel_json}")
    sel_meta = json.loads(sel_json.read_text(encoding="utf-8"))
    PAYLOAD.mkdir(parents=True, exist_ok=True)
    for stale in PAYLOAD.iterdir():
        if stale.is_file() and stale.name not in PAYLOAD_FILES:
            stale.unlink()
    (PAYLOAD / "selector.bin").write_bytes(sel_bin.read_bytes())
    (PAYLOAD / "pogo_fw.lz4").write_bytes(pogo_data)
    policy = {
        "schema_version": 4,
        "wrapper": "PIANO-MULTIv2+RSTRv1",
        "profile": "lite",
        "entry_policy": "mode-a-menu-default",
        "max_entries": 6,
        "selector_bytes": sel_meta["bytes"],
        "selector_memory_bytes": sel_meta["memory_bytes"],
        "selector_metadata_offset": sel_meta["metadata_offset"],
        "selector_sha256": sel_meta["sha256"],
        "pogo_fw_bytes": len(pogo_data),
        "pogo_fw_sha256": hashlib.sha256(pogo_data).hexdigest(),
    }
    (PAYLOAD / "policy.json").write_text(json.dumps(policy, indent=2) + "\n", encoding="utf-8")
    return PAYLOAD


def main() -> int:
    ver, _, _ = read_module_meta()
    payload = stage_payload()
    out_zip = OUT / f"Piano-MultiBoot-Lite-v{ver}.zip"
    if out_zip.exists():
        out_zip.unlink()
    with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for p in sorted(MOD.rglob("*")):
            if not p.is_file():
                continue
            rel = p.relative_to(MOD).as_posix()
            if rel == "module.prop":
                add_bytes(zf, rel, render_module_prop())
            else:
                add_file(zf, rel, p)
        add_file(zf, "bin/piano-multiboot-repack", BUILD / "bin-arm64" / "piano-multiboot-repack")
        add_file(zf, "bin/piano-multiboot-request", BUILD / "bin-arm64" / "piano-multiboot-request")
        add_file(zf, "THIRD_PARTY.md", ROOT / "vendor" / "sunuefi" / "README.md")
        add_file(zf, "LICENSE", ROOT / "LICENSE")
        for name in PAYLOAD_FILES:
            add_file(zf, f"payload/{name}", payload / name)

    data = out_zip.read_bytes()
    info = {
        "zip": str(out_zip),
        "bytes": len(data),
        "sha256": hashlib.sha256(data).hexdigest(),
    }
    (OUT / "module-manifest.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    print("Packaged Lite module:", json.dumps(info, indent=2))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
