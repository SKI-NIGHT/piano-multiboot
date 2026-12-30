# SPDX-License-Identifier: BSD-2-Clause-Patent
"""Build the dual-theme Lite ZIP with Android NDK LLVM and upstream dtc 1.7.1 sources.

Use only the existing keyboard firmware in the supplied v2.1.1 module.
No device, installer or shell commands are used by this build.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import subprocess
import sys
import zipfile

root = Path(__file__).resolve().parents[1]
s = root / "selector"
b = root / "build"
obj = b / "obj"
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--ndk", type=Path, required=True)
parser.add_argument("--libfdt", type=Path, required=True, help="dtc-1.7.1/libfdt directory")
parser.add_argument("--original", type=Path, required=True, help="Official Piano-MultiBoot-Lite-v2.1.1.zip")
args = parser.parse_args()
bin_dir = args.ndk.resolve() / "toolchains/llvm/prebuilt/windows-x86_64/bin"
fdt = args.libfdt.resolve()
obj.mkdir(parents=True, exist_ok=True)

def tool(name, *args):
    return subprocess.check_output([bin_dir / (name + ".exe"), *args], cwd=s, text=True)

def require(condition, message):
    if not condition:
        raise SystemExit(message)

sha = lambda data: hashlib.sha256(data).hexdigest()
require(sha(args.original.read_bytes()) == "7bff5caf5eb6f0f77e5e4fdaeeceb326620b14fc659c642f4dc31311ea65d7f4", "Unexpected input ZIP")
with zipfile.ZipFile(args.original) as z:
    pogo = z.read("payload/pogo_fw.lz4")
require(sha(pogo) == "e0bf7881e13dbc5ba30ca32867494fe72aed0833358310dd748a7310e70c0cc8", "Unexpected keyboard firmware")
(b / "pogo_fw.lz4").write_bytes(pogo)

target = "--target=aarch64-linux-gnu"
opts = [target, "-O2", "-std=c11", "-ffreestanding", "-fno-builtin", "-fno-stack-protector",
        "-fno-unwind-tables", "-fno-asynchronous-unwind-tables", "-mgeneral-regs-only",
        "-mstrict-align", "-fshort-wchar", "-DPIANO_EARLY_SPLASH", "-DPIANO_EARLY_CHOOSER",
        "-fno-pic", "-fno-pie", "-I.", "-I", fdt]
objects = []
for name in ("Entry.S", "BootSelect.c", "BootRequest.c", "EarlyTrace.c", "EarlySplash.c",
             "EarlyKeys.c", "EarlyPogo.c", "EarlyMmio.S", "AuxLz4.c", "AuxLoader.c",
             "fdt.c", "fdt_ro.c", "fdt_rw.c", "fdt_wip.c"):
    source = (fdt if name.startswith("fdt") else s) / name
    dest = obj / (source.stem + ".o")
    if name.endswith(".S"):
        flags = [target]
    elif name.startswith("fdt"):
        flags = opts + ["-include", "./libfdt_env.h", "-Wall", "-Wno-sign-compare", "-Wno-unused-parameter"]
    else:
        flags = opts + ["-Wall", "-Wextra", "-Werror", "-Wno-misleading-indentation"]
    tool("clang", *flags, "-c", source, "-o", dest)
    objects.append(dest)
elf = obj / "bootselect_multi.elf"
raw = obj / "bootselect_multi.bin"
tool("ld.lld", "-T", "BootSelect.ld", *objects, "-o", elf)
tool("llvm-objcopy", "-O", "binary", elf, raw)
require("There are no relocations" in tool("llvm-readelf", "-r", elf), "ELF contains relocations")
require(not re.search(r"\s\.(?:got|bss)(?:\s|\.)", tool("llvm-readelf", "-SW", elf)), "Unexpected GOT or BSS")
require(not re.search("R_AARCH64_ABS(?:64|32)", tool("llvm-readelf", "-r", *objects)), "Absolute relocation")
syms = {p[2]:int(p[0],16) for line in tool("llvm-nm", elf).splitlines() if len(p:=line.split()) == 3}
stack = syms["__stack_start"]
end = syms["__image_end"]
meta = syms["multiboot_metadata"]
data = raw.read_bytes().ljust(stack, b"\x00")
require(syms["_start"] == 0 and stack == len(data) and stack % 16 == 0 and stack + 8192 == end <= 131072, "Invalid selector size or entry")
require(meta == 512 and data[meta:meta+1024] == bytes(1024), "Invalid metadata slot")
manifest = dict(file="selector.bin", bytes=stack, memory_bytes=end, metadata_offset=meta, sha256=sha(data))
(b/"selector.bin").write_bytes(data)
(b/"selector.json").write_text(json.dumps(manifest, indent=2)+"\n", encoding="utf-8")
print("Selector", manifest, flush=True)

arm = b / "bin-arm64"
arm.mkdir(exist_ok=True)
for action in ("request", "repack"):
    out = arm / ("piano-multiboot-" + action)
    sources = [root / "android-tools" / (out.name + ".c"), s / "BootRequest.c"]
    if action == "repack":
        sources.append(s / "AuxLz4.c")
    tool("clang", "--target=aarch64-linux-android28", "-O2", "-static", "-std=c11", "-Wall", "-Wextra", "-Werror",
         "-Wl,-z,max-page-size=16384", *sources, "-o", out)
    tool("llvm-strip", out)
    desc = tool("llvm-readelf", "-hlW", out)
    require("AArch64" in desc and "INTERP" not in desc and "DYNAMIC" not in desc, "Expected static ARM64 " + action)
    require(b"timeout_seconds" in out.read_bytes() and b"--timeout" in out.read_bytes(), "Missing timeout support")
    print(out.name, out.stat().st_size, flush=True)

env = os.environ.copy()
for k in ("PIANO_GITHUB_REPO","PIANO_STAGE_DIR","POGO_FW"):
    env.pop(k, None)
subprocess.run([sys.executable, root / "tools/build_module_zip.py"], cwd=root, check=True, env=env)
