#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""Verify Symbian E32 executable imports against an allowlist of DLLs present on Nokia 5800 XM."""

import re
import subprocess
import sys

ELF2E32 = r"D:\QtSDK\Symbian\SDKs\Symbian1Qt473\epoc32\tools\elf2e32.exe"

ALLOWLIST = {
    "euser",
    "efsrv",
    "qtcore",
    "qtgui",
    "libc",
    "libm",
    "libpthread",
    "libstdcpp",
    "drtaeabi",
    "dfpaeabi",
    "dfprvct2_2",
    "scppnwdl",
    "mediaclientaudiostream",
    "mediaclientaudio",
    "hwrmvibraclient",
    "remconcoreapi",
    "remconinterfacebase",
    "etel3rdparty",
    "cone",
    "ws32",
    "avkon",
    "eikcore",
    "eikcoctl",
    "apparc",
    "apgrfx",
    "bafl",
    "estor",
    "charconv",
    "fbscli",
    "bitgdi",
}


def base_dll_name(raw_name):
    s = raw_name.strip().lower()
    if s.endswith(".dll"):
        s = s[:-4]
    s = re.sub(r"(?:\{[0-9a-f]+\})?(?:\[[0-9a-f]+\])?$", "", s)
    return s


def main():
    if len(sys.argv) != 2:
        print("Usage: check_imports.py <Crescendo.exe>")
        return 2
    exe_path = sys.argv[1]
    res = subprocess.run(
        [ELF2E32, "--dump=hids", f"--e32input={exe_path}"],
        capture_output=True,
        text=True,
    )
    if res.returncode != 0:
        print("elf2e32 failed:", res.stderr)
        return 1

    out = res.stdout
    print(out)

    # Parse imported DLL lines like: "  10 imports from QtCore{000a0000}.dll" or "Import from: ..."
    raw_dlls = []
    for line in out.splitlines():
        m = re.search(r"([A-Za-z0-9_.\-\{\}\[\]]+\.dll)", line, re.I)
        if m:
            raw_dlls.append(m.group(1))

    unique_raw = []
    for d in raw_dlls:
        if d not in unique_raw:
            unique_raw.append(d)

    if not unique_raw:
        print("[FAIL] No imported DLLs detected in elf2e32 output!")
        return 1

    bad = []
    for d in unique_raw:
        b = base_dll_name(d)
        if b not in ALLOWLIST:
            bad.append((d, b))

    print("Unique imported DLLs:", unique_raw)
    if bad:
        print("[FAIL] Disallowed DLL imports found:", bad)
        return 1

    has_remcon = any(base_dll_name(d) == "remconcoreapi" for d in unique_raw)
    print("remconcoreapi import present:", has_remcon)
    if not has_remcon:
        print("[FAIL] remconcoreapi import is missing!")
        return 1
    print("[PASS] All imports are in Nokia 5800 XM allowlist.")
    return 0


if __name__ == "__main__":
    sys.exit(main())
