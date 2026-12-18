KhiCAS for casio math+
mpcas.bin is split in 2 files using split -a 1 -b 1900544 mpcas.bin mpcasfr
(1st part size is 0x1d0000)
These files are compressed using the compress program.
lauch.g3a will 
1/ load mpcasfra.mz at 0x8c200000 and uncompress at 0x8c350000, then
2/ load mpcasfrb.mz at 0x8c200000 and uncompress at 0x8c520000
Memory map
0x8c200000 kmalloc ram arena (0x150000=1.32M)
0x8c350000 end arena, begin ROM code in ram
0x8c520000 1st ROM part end/2nd ROM part begin
0x8c6f0000 launcher code
0x8c700000 mpm 
0x8c780000 static ram
