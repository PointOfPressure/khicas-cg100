#!/usr/bin/env python3
"""pack-part2.py ELF OUT.bin: the g3a image of a KhiCAS build linked with shim/cg100.ld.

The image is everything the loader maps at 0x00300000 (all but .khicas_p2), followed by
part 2 (.khicas_p2, KhiCAS's own code, linked to run at 0x8C200000) as a zlib stream
behind a 16-byte header: 'KZ01', run address, inflated size, zlib size (big endian).
shim/part2.c inflates it at start-up."""
import struct, subprocess, sys, zlib, os, tempfile

ROM, LIMIT = 0x00300000, 0x370000
elf, out = sys.argv[1], sys.argv[2]
tc = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "toolchain", "bin")
objcopy, nm = os.path.join(tc, "sh-elf-objcopy"), os.path.join(tc, "sh-elf-nm")

syms = {}
for line in subprocess.run([nm, elf], capture_output=True, text=True, check=True).stdout.splitlines():
    f = line.split()
    if len(f) == 3:
        syms[f[2]] = int(f[0], 16)
p2s, p2e, rend = syms["_khicas_p2_start"], syms["_khicas_p2_end"], syms["_khicas_rom_end"]

with tempfile.TemporaryDirectory() as d:
    m, p = os.path.join(d, "main.bin"), os.path.join(d, "p2.bin")
    subprocess.run([objcopy, "-O", "binary", "-R", ".bss", "-R", ".gint_bss", "-R", ".gint.bss",
                    "-R", ".khicas_p2", elf, m], check=True)
    subprocess.run([objcopy, "-O", "binary", "-j", ".khicas_p2", elf, p], check=True)
    main, p2 = open(m, "rb").read(), open(p, "rb").read()

if len(main) > rend - ROM:
    sys.exit(f"main image {len(main)} B runs past _khicas_rom_end ({rend - ROM} B)")
main += b"\0" * (rend - ROM - len(main))
if len(p2) > p2e - p2s:
    sys.exit("part 2 bigger than its symbols say")
z = zlib.compress(p2, 9)
img = main + struct.pack(">4sIII", b"KZ01", p2s, len(p2), len(z)) + z
load = (0x8C7F0000 - (len(img) + 4)) & ~0xFFFF   # cu-loader: file - 0x7000 header (+ checksum)
heap1 = load - ((p2e + 0xFFFF) & ~0xFFFF)
print(f"main {len(main)} B + part 2 {len(p2)} B deflated to {len(z)} B = image {len(img)} B "
      f"(loader limit {LIMIT}, {LIMIT - len(img)} B left)\n"
      f"part 2 runs at {p2s:#x}..{p2e:#x}; the image loads at {load:#x}; heap: _ld1 {heap1} B "
      f"+ _kz {len(z)} B after start-up (+ _uram)")
if len(img) > LIMIT:
    sys.exit("image too big for the loader")
if heap1 < 64 * 1024:
    sys.exit("part 2 and the image overlap (or leave no heap): move objects in shim/cg100.ld")
open(out, "wb").write(img)
