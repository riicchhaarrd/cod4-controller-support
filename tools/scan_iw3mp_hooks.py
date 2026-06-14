#!/usr/bin/env python3
from pathlib import Path
import hashlib
import struct
import sys

PATTERNS = {
    "CL_CreateCmd": (
        bytes.fromhex("83 ec 10 d9 05 00 00 00 00 57 8b f8 d9 5c 24 08 8b c6 e8 00 00 00 00 33 c0 89 07 89 47 04 89 47 08"),
        "xxxxx????xxxxxxxxxx????xxxxxxxxxx",
    ),
    "CL_MouseMove": (
        bytes.fromhex("83 ec 4c 53 8b 5c 24 54 56 57 8b f8 8d 54 24 10 8d 74 24 14 b8 00 00 00 00 e8"),
        "xxxxxxxxxxxxxxxxxxxxx????x",
    ),
    "IN_MouseMove": (
        bytes.fromhex("55 8b ec 83 e4 f8 83 ec 08 56 57 ff 15 00 00 00 00 3b 05 00 00 00 00 0f 85"),
        "xxxxxxxxxxxxx????xx????xx",
    ),
    "CL_KeyEvent": (
        bytes.fromhex("8b 44 24 0c 81 ec 04 04 00 00 53 8b 9c 24 0c 04 00 00 69 db 28 0d 00 00 55"),
        "xxxxxxxxxxxxxxxxxxxxxxxxx",
    ),
}

def pe_sections(data):
    peoff = struct.unpack_from("<I", data, 0x3C)[0]
    if data[:2] != b"MZ" or data[peoff:peoff+4] != b"PE\0\0":
        raise ValueError("not a PE file")
    imagebase = struct.unpack_from("<I", data, peoff + 24 + 28)[0]
    nsects = struct.unpack_from("<H", data, peoff + 6)[0]
    opt_size = struct.unpack_from("<H", data, peoff + 20)[0]
    sectoff = peoff + 24 + opt_size
    sections = []
    for i in range(nsects):
        off = sectoff + i * 40
        name = data[off:off+8].split(b"\0")[0].decode(errors="replace")
        vsize, vaddr, raw_size, raw_ptr = struct.unpack_from("<IIII", data, off + 8)
        sections.append((name, imagebase + vaddr, raw_ptr, raw_size, vsize))
    return imagebase, sections

def find_pattern(buf, pat, mask):
    n = len(pat)
    out = []
    for i in range(0, len(buf) - n + 1):
        for j, m in enumerate(mask):
            if m == "x" and buf[i+j] != pat[j]:
                break
        else:
            out.append(i)
    return out

def read_u32(data, off):
    return struct.unpack_from("<I", data, off)[0]

def main():
    if len(sys.argv) != 2:
        print(f"usage: {Path(sys.argv[0]).name} /path/to/iw3mp.exe", file=sys.stderr)
        return 2
    path = Path(sys.argv[1])
    data = path.read_bytes()
    print(f"file: {path}")
    print(f"sha256: {hashlib.sha256(data).hexdigest()}")
    imagebase, sections = pe_sections(data)
    print(f"imagebase: 0x{imagebase:08X}")
    text = next((s for s in sections if s[0] == ".text"), None)
    if not text:
        print("no .text section")
        return 1
    _, text_va, text_raw, text_raw_size, text_vsize = text
    text_data = data[text_raw:text_raw+text_raw_size]
    found = {}
    for name, (pat, mask) in PATTERNS.items():
        hits = find_pattern(text_data, pat, mask)
        print(f"{name}: {len(hits)} hit(s)")
        for idx, hit in enumerate(hits[:8]):
            va = text_va + hit
            print(f"  [{idx}] 0x{va:08X}")
        if hits:
            found[name] = text_va + hits[0]
    if "CL_CreateCmd" in found:
        cc_file = text_raw + (found["CL_CreateCmd"] - text_va)
        view = read_u32(data, cc_file + 5)
        print(f"viewangles from CL_CreateCmd+5: 0x{view:08X}")
        keycatcher = 0
        for i in range(160):
            q = cc_file + i
            if data[q] == 0xA1 and data[q+5:q+10] == bytes.fromhex("c1 e8 03 a8 01"):
                keycatcher = read_u32(data, q+1)
                break
        print(f"keycatcher from CL_CreateCmd scan: 0x{keycatcher:08X}")
    if "CL_MouseMove" in found:
        mm_file = text_raw + (found["CL_MouseMove"] - text_va)
        mouse_base = 0
        # Known pattern: B8 <base> near CL_MouseMove+20. Keep a small scan for variants.
        for i in range(0, 40):
            if data[mm_file + i] == 0xB8:
                mouse_base = read_u32(data, mm_file + i + 1)
                break
        if mouse_base:
            print(f"mouseBase from CL_MouseMove: 0x{mouse_base:08X}")
            print(f"mouseDx ring:              0x{mouse_base + 0x25630:08X}")
            print(f"mouseDy ring:              0x{mouse_base + 0x25638:08X}")
            print(f"mouseIndex:                0x{mouse_base + 0x25640:08X}")
        frame_msec = 0
        for i in range(0, 0x60):
            q = mm_file + i
            if data[q] == 0x8B and data[q+1] == 0x35:
                frame_msec = read_u32(data, q+2)
                break
        print(f"frame_msec:                0x{frame_msec:08X}")
        com_printf = 0
        for i in range(0, 0x180):
            q = mm_file + i
            if data[q] == 0x6A and data[q+1] == 0x0E and data[q+2] == 0xE8:
                rel = struct.unpack_from("<i", data, q+3)[0]
                com_printf = (found["CL_MouseMove"] + i + 7 + rel) & 0xFFFFFFFF
                break
        print(f"Com_Printf from CL_MouseMove: 0x{com_printf:08X}")
    return 0

if __name__ == "__main__":
    raise SystemExit(main())
