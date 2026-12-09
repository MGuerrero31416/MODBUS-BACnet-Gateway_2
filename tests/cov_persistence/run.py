"""Host-only COV persistence tests; no ESP32 build or serial-port access."""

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
    raise SystemExit("Set ZIG to zig.exe or CLANG to a host-capable clang.exe.")
LLD = os.environ.get("LLD") or shutil.which("lld")
if not LLD:
    candidates = sorted(Path(r"C:\Espressif\tools\esp-clang").glob(r"*\esp-clang\bin\lld.exe"))
    LLD = str(candidates[-1]) if candidates else "lld"

HEADERS = {
    "math.h": "#pragma once\n",
    "stdio.h": "#pragma once\n#include <stddef.h>\ntypedef struct FILE FILE;\n",
    "string.h": """#pragma once
#include <stddef.h>
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
int strcmp(const char *, const char *);
""",
    "esp_log.h": """#pragma once
void test_log(int, const char *, const char *, ...);
#define ESP_LOGE(...) test_log(1, __VA_ARGS__)
#define ESP_LOGW(...) test_log(2, __VA_ARGS__)
#define ESP_LOGI(...) test_log(3, __VA_ARGS__)
#define ESP_LOGD(...) test_log(4, __VA_ARGS__)
""",
    "nvs.h": """#pragma once
#include <stddef.h>
typedef int esp_err_t;
typedef unsigned nvs_handle_t;
#define ESP_OK 0
#define ESP_ERR_NVS_NOT_FOUND 1
#define NVS_READWRITE 1
#define NVS_READONLY 0
const char *esp_err_to_name(esp_err_t);
esp_err_t nvs_open(const char *, int, nvs_handle_t *);
esp_err_t nvs_set_blob(nvs_handle_t, const char *, const void *, size_t);
esp_err_t nvs_get_blob(nvs_handle_t, const char *, void *, size_t *);
esp_err_t nvs_erase_key(nvs_handle_t, const char *);
esp_err_t nvs_commit(nvs_handle_t);
void nvs_close(nvs_handle_t);
""",
}

TESTS = [
    "test_restart_and_transport",
    "test_distinct_ip_and_legacy_restore",
    "test_checkpoint_renew_cancel_expire",
    "test_invalid_data_and_disabled_links",
    "test_storage_failure_retry",
    "test_confirmed_retry_and_reject",
    "test_property_increment_rejected",
    "test_unavailable_link_persistence",
    "test_subscription_logging",
]

with tempfile.TemporaryDirectory(prefix="cov-host-test-") as directory:
    work = Path(directory)
    for name, content in HEADERS.items():
        (work / name).write_text(content, encoding="ascii")
    dll = work / "test.dll"
    obj = work / "test.obj"
    compiler = [ZIG, "cc"] if ZIG else [CLANG]
    compile_options = [
        *compiler, "--target=x86_64-windows-gnu", "-std=c11", "-O2",
        "-ffreestanding", "-fno-builtin", "-fno-stack-protector", "-mno-stack-arg-probe",
        "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
        "-DESP_PLATFORM", "-DBACDL_MULTIPLE=1", "-DBACDL_MSTP=1", "-DBACDL_BIP=1",
        "-DMAX_APDU=480",
        "-DBACNET_STACK_STATIC_DEFINE",
        "-DPRINT_ENABLED=0", "-DMAX_COV_SUBCRIPTIONS=8", "-DMAX_COV_ADDRESSES=8",
        "-I", str(work), "-I", str(ROOT / "components" / "bacnet-stack" / "src"),
    ]
    for source, tests in (("test_cov_persistence.c", TESTS),
                          ("test_negative_responses.c", ["test_negative_responses"])):
        subprocess.run([
            *compile_options, "-c", str(Path(__file__).with_name(source)), "-o", str(obj),
        ], check=True)
        subprocess.run([
            LLD, "-flavor", "link", "/dll", "/noentry", "/nodefaultlib",
            "/opt:ref", f"/out:{dll}", str(obj),
        ], check=True)
        library = ctypes.CDLL(str(dll))
        try:
            for name in tests:
                result = getattr(library, name)()
                if result:
                    raise AssertionError(f"{name} failed at {source} line {result}")
                if library.test_unexpected_calls():
                    raise AssertionError(f"{name} called an unrelated protocol mock")
                print(f"PASS {name}")
        finally:
            kernel32 = ctypes.WinDLL("kernel32", use_last_error=True)
            kernel32.FreeLibrary.argtypes = [ctypes.c_void_p]
            kernel32.FreeLibrary.restype = ctypes.c_int
            if not kernel32.FreeLibrary(library._handle):
                raise ctypes.WinError(ctypes.get_last_error())
