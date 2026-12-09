"""Host-only BACnet/IP broadcast tests with mocked sockets and BVLC."""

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
    "stdio.h": "#pragma once\n#include <stddef.h>\ntypedef struct FILE FILE;\nint printf(const char *, ...);\n",
    "string.h": """#pragma once
#include <stddef.h>
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
""",
    "esp_netif.h": """#pragma once
#include <stdint.h>
typedef struct esp_netif esp_netif_t;
typedef struct { uint32_t addr; } ip4_address_t;
typedef struct { ip4_address_t ip, netmask, gw; } esp_netif_ip_info_t;
#define ESP_OK 0
esp_netif_t *esp_netif_get_handle_from_ifkey(const char *);
int esp_netif_get_ip_info(esp_netif_t *, esp_netif_ip_info_t *);
""",
    "lwip/ip4_addr.h": "#pragma once\n",
    "arpa/inet.h": """#pragma once
#include <stdint.h>
uint16_t htons(uint16_t);
uint16_t ntohs(uint16_t);
uint32_t htonl(uint32_t);
uint32_t ntohl(uint32_t);
""",
    "lwip/sockets.h": """#pragma once
#include <stddef.h>
#include <stdint.h>
typedef unsigned socklen_t;
struct in_addr { uint32_t s_addr; };
struct sockaddr { unsigned short family; char data[14]; };
struct sockaddr_in { unsigned short sin_family; uint16_t sin_port; struct in_addr sin_addr; char padding[8]; };
struct timeval { long tv_sec; long tv_usec; };
#define AF_INET 2
#define SOCK_DGRAM 2
#define IPPROTO_UDP 17
#define SOL_SOCKET 1
#define SO_BROADCAST 2
#define SO_RCVTIMEO 3
#define INADDR_ANY 0
int socket(int, int, int);
int close(int);
int setsockopt(int, int, int, const void *, socklen_t);
int bind(int, const struct sockaddr *, socklen_t);
int recvfrom(int, char *, size_t, int, struct sockaddr *, socklen_t *);
int sendto(int, const char *, size_t, int, const struct sockaddr *, socklen_t);
""",
}

with tempfile.TemporaryDirectory(prefix="bip-host-test-") as directory:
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
        "-ffunction-sections", "-fdata-sections", "-Wall", "-Wextra",
        "-DBACDL_MULTIPLE=1", "-DBACDL_MSTP=1", "-DBACDL_BIP=1", "-DMAX_APDU=480",
        "-DBACNET_STACK_STATIC_DEFINE", "-DPRINT_ENABLED=0",
        "-I", str(work), "-I", str(ROOT / "components" / "bacnet-stack" / "src"),
        "-c", str(Path(__file__).with_name("test_bip_bbmd.c")), "-o", str(obj),
    ], check=True)
    subprocess.run([
        LLD, "-flavor", "link", "/dll", "/noentry", "/nodefaultlib",
        "/opt:ref", f"/out:{dll}", str(obj),
    ], check=True)
    library = ctypes.CDLL(str(dll))
    try:
        for name in ("test_bbmd_and_local_broadcasts", "test_forwarded_and_result_packets"):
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
