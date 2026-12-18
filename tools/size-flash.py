#!/usr/bin/env python3
"""size-flash.py IMAGE.bin: says whether a FLASH=1 image runs from flash (over cu-loader's RAM
limit, 55 pages of 64 KiB = 3,604,480 B) or would be copied to RAM. Fails over 8 MiB (the rom
region of shim/cg100-flash.ld)."""
import os, sys
n = os.path.getsize(sys.argv[1])
LIMIT = 55 * 0x10000
where = "over it: cu-loader flash1 runs it from flash" if n > LIMIT else "under it: the loader copies it to RAM"
print(f"image {n} B (the loader's RAM limit is {LIMIT} B, {where})")
if n > 8 << 20:
    sys.exit("image over the 8 MiB rom region")
