#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Package unified Piano MultiBoot Magisk / KernelSU / SukiSU module ZIPs.
Supports --profile dual (Android+Windows, ~15 MiB) and --profile quad (4-OS, ~46 MiB)
from the exact same module/ source tree with strict LF line endings & POSIX perms.
"""
import argparse
import hashlib
import json
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
MOD = ROOT / "module"
BUILD = ROOT / "build"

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
TEXT_EXTS = {".sh", ".prop", ".html", ".css", ".js", ".json", ".conf"}

PROFILE_META = {
    "lite": {
        "zip_prefix": "Piano-MultiBoot-Lite",
        "name": "Piano 多系统引导助手 (Lite: 键盘支持 + 自定义 UEFI)",
        "description": (
            "Xiaomi Pad 8 Pro (piano) 统一多系统 Pre-UEFI 引导 v2（精简版，内置 WN8030 键盘固件，不含第三方系统载荷，"
            "请在 WebUI 中自行导入 .uefi / AuxiliaryOS / SunUEFI / UniXNU / UEFI .fd；支持 1-6 条目、OTA 在线重装、无损还原）。"
        ),
    },
    "dual": {
        "zip_prefix": "Piano-MultiBoot-Dual",
        "name": "Piano 多系统引导助手 (Dual: Android / Windows + 自定义 UEFI)",
        "description": (
            "Xiaomi Pad 8 Pro (piano) 统一多系统 Pre-UEFI 引导 v2（轻量双系统起步，最多支持 6 个 OS/UEFI 条目："
            "自由增删、一键显示/隐藏、统一 UEFI 管理、OTA 在线重装、卸载无损还原）。"
        ),
    },
    "quad": {
        "zip_prefix": "Piano-MultiBoot-Quad",
        "name": "Piano 多系统引导助手 (Quad: Android / Linux / macOS / Windows + 自定义 UEFI)",
        "description": (
            "Xiaomi Pad 8 Pro (piano) 统一多系统 Pre-UEFI 引导 v2（四系统完整版，最多支持 6 个 OS/UEFI 条目："
            "自由增删、一键显示/隐藏、统一 UEFI 管理、零擦除 dtbo、OTA 在线重装、卸载无损还原）。"
        ),
    },
}


def read_module_version() -> tuple[str, str]:
    ver, code = "1.0.0", "1"
    for line in (MOD / "module.prop").read_text(encoding="utf-8").splitlines():
        if line.startswith("version="):
            ver = line.split("=", 1)[1].strip()
        elif line.startswith("versionCode="):
            code = line.split("=", 1)[1].strip()
    return ver, code


def render_module_prop(profile: str) -> bytes:
    ver, code = read_module_version()
    pm = PROFILE_META[profile]
    lines = [
        "id=piano_multiboot",
        f"name={pm['name']}",
        f"version={ver}",
        f"versionCode={code}",
        "author=PianoWoa",
        f"description={pm['description']}",
    ]
    return ("\n".join(lines) + "\n").encode("utf-8")


def add_bytes(zf: zipfile.ZipFile, arcname: str, raw: bytes, compress: bool = True) -> None:
    zi = zipfile.ZipInfo(arcname, date_time=(2026, 12, 8, 12, 0, 0))
    zi.compress_type = zipfile.ZIP_DEFLATED if compress else zipfile.ZIP_STORED
    mode = 0o755 if arcname in EXEC_FILES else 0o644
    zi.external_attr = (0o100000 | mode) << 16
    zf.writestr(zi, raw)


def add_file(zf: zipfile.ZipFile, arcname: str, src: Path, compress: bool = True) -> None:
    raw = src.read_bytes()
    if src.suffix in TEXT_EXTS or arcname.endswith(("update-binary", "updater-script")):
        raw = raw.replace(b"\r\n", b"\n")
    add_bytes(zf, arcname, raw, compress=compress)


def stage_lite_payload() -> Path:
    sel_bin = BUILD / "selector.bin"
    sel_json = BUILD / "selector.json"
    shim = BUILD / "bootshim.bin"
    pogo = BUILD / "pogo_fw.lz4"
    if not pogo.is_file():
        raise SystemExit("missing pogo_fw.lz4: run python3 tools/prepare_pogo.py --download -o build/pogo_fw.lz4")
    pogo_data = pogo.read_bytes()
    if not 64 <= len(pogo_data) <= 128 * 1024 or pogo_data[:4] != b"\x04\x22\x4d\x18":
        raise SystemExit("invalid pogo_fw.lz4")
    if not shim.is_file():
        raise SystemExit("missing bootshim.bin: run bash tools/build_bootshim.sh")
    if not sel_bin.is_file() or not sel_json.is_file():
        raise SystemExit(f"missing built selector artifacts: {sel_bin} / {sel_json}")
    sel_meta = json.loads(sel_json.read_text(encoding="utf-8"))
    prof_pay = BUILD / "profile-lite" / "payload"
    prof_pay.mkdir(parents=True, exist_ok=True)
    (prof_pay / "selector.bin").write_bytes(sel_bin.read_bytes())
    (prof_pay / "bootshim.bin").write_bytes(shim.read_bytes())
    (prof_pay / "pogo_fw.lz4").write_bytes(pogo_data)
    (prof_pay / "default_entries.conf").write_text(
        "# Piano MultiBoot v2 default entries (Lite: import UEFI payloads in WebUI)\n",
        encoding="utf-8",
    )
    policy = {
        "schema_version": 3,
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
        "bootshim_bytes": shim.stat().st_size,
        "bootshim_sha256": hashlib.sha256(shim.read_bytes()).hexdigest(),
        "builtins": [],
    }
    (prof_pay / "policy.json").write_text(json.dumps(policy, indent=2) + "\n", encoding="utf-8")
    return prof_pay


def package_profile(profile: str) -> dict:
    ver, _ = read_module_version()
    pm = PROFILE_META[profile]
    out_zip = BUILD / f"{pm['zip_prefix']}-v{ver}.zip"
    prof_pay = stage_lite_payload() if profile == "lite" else (BUILD / f"profile-{profile}" / "payload")
    if not (prof_pay / "policy.json").is_file():
        raise SystemExit(f"missing staged payload dir: {prof_pay}")

    if out_zip.exists():
        out_zip.unlink()

    with zipfile.ZipFile(out_zip, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for p in sorted(MOD.rglob("*")):
            if not p.is_file():
                continue
            rel = p.relative_to(MOD).as_posix()
            if rel == "module.prop":
                add_bytes(zf, rel, render_module_prop(profile), compress=True)
            else:
                add_file(zf, rel, p, compress=True)

        add_file(zf, "bin/piano-multiboot-repack", BUILD / "bin-arm64" / "piano-multiboot-repack", compress=True)
        add_file(zf, "bin/piano-multiboot-request", BUILD / "bin-arm64" / "piano-multiboot-request", compress=True)

        if profile == "lite":
            add_file(zf, "THIRD_PARTY.md", ROOT / "vendor/sunuefi/README.md")
            add_file(zf, "LICENSE", ROOT / "LICENSE")
        for p in sorted(prof_pay.iterdir()):
            # Only the intended firmware and infrastructure, never staged OS payloads.
            if profile == "lite" and p.name not in {"selector.bin", "bootshim.bin", "pogo_fw.lz4", "policy.json", "default_entries.conf"}:
                continue
            if not p.is_file():
                continue
            # Pre-compressed large .uefi containers stored uncompressed for fast on-device install
            compress = not p.name.endswith(".uefi")
            add_file(zf, f"payload/{p.name}", p, compress=compress)

    data = out_zip.read_bytes()
    info = {
        "profile": profile,
        "zip": str(out_zip),
        "bytes": len(data),
        "mib": round(len(data) / (1024 * 1024), 2),
        "sha256": hashlib.sha256(data).hexdigest(),
    }
    (BUILD / f"module-manifest-{profile}.json").write_text(json.dumps(info, indent=2) + "\n", encoding="utf-8")
    print(f"Packaged {profile} module:", json.dumps(info, indent=2))
    return info


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("--profile", choices=("lite", "dual", "quad", "all"), default="all")
    args = ap.parse_args()

    profiles = ["dual", "quad"] if args.profile == "all" else [args.profile]
    results = {}
    for prof in profiles:
        results[prof] = package_profile(prof)
    (BUILD / "module-manifest.json").write_text(json.dumps(results, indent=2) + "\n", encoding="utf-8")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
