"""Host-only NPDU dispatch tests with mocked stack handlers."""

import ctypes
import os
from pathlib import Path
import shutil
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
ZIG = os.environ.get("ZIG") or shutil.which("zig")
CLANG = os.environ.get("CLANG") or shutil.which("clang")
if not ZIG and not CLANG:
    raise SystemExit("Set ZIG or CLANG to a host-capable compiler.")
LLD = os.environ.get("LLD") or shutil.which("lld")
if not LLD:
    candidates = sorted(Path(r"C:\Espressif\tools\esp-clang").glob(r"*\esp-clang\bin\lld.exe"))
    LLD = str(candidates[-1]) if candidates else "lld"

HEADERS = {
    "math.h": "#pragma once\n",
    "stdio.h": "#pragma once\n#include <stddef.h>\ntypedef struct FILE FILE;\n",
    "string.h": "#pragma once\n#include <stddef.h>\nint strcmp(const char *, const char *);\n",
}

with tempfile.TemporaryDirectory(prefix="npdu-host-test-") as directory:
    work = Path(directory)
    for name, content in HEADERS.items():
        (work / name).write_text(content, encoding="ascii")
    obj = work / "test.obj"
    dll = work / "test.dll"
    compiler = [ZIG, "cc"] if ZIG else [CLANG]
    subprocess.run([
        *compiler, "--target=x86_64-windows-gnu", "-std=c11", "-O2",
        "-ffreestanding", "-fno-builtin", "-fno-stack-protector", "-mno-stack-arg-probe",
        "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
        "-DBACDL_MULTIPLE=1", "-DBACDL_MSTP=1", "-DBACDL_BIP=1", "-DMAX_APDU=480",
        "-DBACNET_STACK_STATIC_DEFINE", "-DPRINT_ENABLED=0",
        "-I", str(work), "-I", str(ROOT / "components" / "bacnet-stack" / "src"),
        "-c", str(Path(__file__).with_name("test_npdu_dispatch.c")), "-o", str(obj),
    ], check=True)
    subprocess.run([
        LLD, "-flavor", "link", "/dll", "/noentry", "/nodefaultlib",
        "/opt:ref", f"/out:{dll}", str(obj),
    ], check=True)
    library = ctypes.CDLL(str(dll))
    try:
        for name in ("test_local_and_routed_frames", "test_network_and_malformed_frames"):
            result = getattr(library, name)()
            if result:
                raise AssertionError(f"{name} failed at C source line {result}")
            print(f"PASS {name}")
    finally:
        kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
        kernel32.FreeLibrary.argtypes = [ctypes.c_void_p]
        kernel32.FreeLibrary.restype = ctypes.c_int
        if not kernel32.FreeLibrary(library._handle):
            raise ctypes.WinError(ctypes.get_last_error())
