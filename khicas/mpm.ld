OUTPUT_FORMAT(elf32-sh)
OUTPUT_ARCH(sh3)
ENTRY(initialize)
 
MEMORY
{
        /* Loads code in RAM, no g3a header */
        rom (rx) : o = 0x8c350000, l = 3801088 /* 0x6f0000-0x350000 */
        ram (rwx) : o = 0x8c780000, l = 512k  
	/* 0x88160000/8c160000 virtualized to 0x08100000 */
        ilram (rwx) : o = 0xE5200000, l = 4k
	/* RAM is available at 0x8c200000, 3M maybe more */
}
 
SECTIONS
{
        /* Code, in ROM */
        .text : {
		*(.pretext)
                *(.text)
                *(.text.*)
        } > rom

        /* Read-only data, in ROM */
        .rodata : {
                *(.rodata)
                *(.rodata.*)
        } > rom
       
        /* RW initialized data, VMA in RAM but LMA in ROM */
        .data : ALIGN(4) {
                _datald = LOADADDR(.data) ;
                _sdata = . ;
                *(.data)
                *(.data.*);
                _edata = . ;
        } >ram AT>rom
       
        /* Uninitialized data (fill with 0), in RAM */
        .bss ALIGN(4) : ALIGN(4) {
                _bbss = . ;
                *(.bss)
                *(.bss*)
                *(COMMON)
                _ebss = . ;

		/* Extra unused static space */
		_sextra = ALIGN(32);
		_eextra = ORIGIN(ram) + LENGTH(ram);
        } >ram

	/DISCARD/ : {
		*(.debug_*) ;
		*(.comment) ;
	}
}
