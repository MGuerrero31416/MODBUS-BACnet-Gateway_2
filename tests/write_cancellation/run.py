"""Host-only tests of queued Modbus write cancellation."""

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
    "sdkconfig.h": "#define CONFIG_USER_MODBUS_RTU 0\n#define CONFIG_FMB_COMM_MODE_RTU_EN 0\n",
    "esp_err.h": """#pragma once
typedef int esp_err_t;
#define ESP_OK 0
#define ESP_ERR_NO_MEM 1
#define ESP_ERR_INVALID_ARG 2
#define ESP_ERR_INVALID_STATE 3
""",
    "string.h": """#pragma once
#include <stddef.h>
void *memcpy(void *, const void *, size_t);
void *memset(void *, int, size_t);
""",
    "User_Settings.h": """#pragma once
#include "point_mapping.h"
extern const gateway_point_mapping_t USER_POINT_MAPPINGS[];
extern const size_t USER_POINT_MAPPING_COUNT;
""",
    "esp_log.h": """#pragma once
void test_log(const char *, const char *, ...);
#define ESP_LOGE(...) test_log(__VA_ARGS__)
#define ESP_LOGW(...) test_log(__VA_ARGS__)
#define ESP_LOGI(...) test_log(__VA_ARGS__)
""",
    "esp_timer.h": "#pragma once\n#include <stdint.h>\nint64_t esp_timer_get_time(void);\n",
    "freertos/FreeRTOS.h": """#pragma once
typedef unsigned TickType_t;
typedef int BaseType_t;
typedef int portMUX_TYPE;
#define portMUX_INITIALIZER_UNLOCKED 0
#define portENTER_CRITICAL(lock) ((void)(lock))
#define portEXIT_CRITICAL(lock) ((void)(lock))
#define pdTRUE 1
""",
    "freertos/queue.h": """#pragma once
#include "freertos/FreeRTOS.h"
typedef void *QueueHandle_t;
BaseType_t xQueueSend(QueueHandle_t, const void *, TickType_t);
""",
    "freertos/task.h": "#pragma once\n",
}

with tempfile.TemporaryDirectory(prefix="write-host-test-") as directory:
    work = Path(directory)
    for name, content in HEADERS.items():
        path = work / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(content, encoding="ascii")
    obj = work / "test.obj"
    dll = work / "test.dll"
    compiler = [ZIG, "cc"] if ZIG else [CLANG]
    subprocess.run([
        *compiler, "--target=x86_64-windows-gnu", "-std=c11", "-O2",
        "-ffreestanding", "-fno-builtin", "-fno-stack-protector", "-mno-stack-arg-probe",
        "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra", "-Werror",
        "-I", str(work), "-I", str(ROOT / "main" / "app"),
        "-c", str(Path(__file__).with_name("test_write_cancellation.c")), "-o", str(obj),
    ], check=True)
    subprocess.run([
        LLD, "-flavor", "link", "/dll", "/noentry", "/nodefaultlib",
        "/opt:ref", f"/out:{dll}", str(obj),
    ], check=True)
    library = ctypes.CDLL(str(dll))
    try:
        for name in ("test_cancel_and_claim", "test_queue_failure_clears_cancellation"):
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
