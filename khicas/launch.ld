/* OUTPUT_FORMAT(binary)  */
OUTPUT_FORMAT(elf32-sh)
OUTPUT_ARCH(sh3)

/* Entry point.  Not really important here, since doing binary output 
   In g3a, entrypoint is at offset 0x7000, icons at 0x1000, 0x4000 
   with 2 areas empty at 0x3e00-0x4000 and 0x6e00-0x7000
   could be used for signatures 
   for main menu, name=0x80800040, ep=0x80807000, pict1=0x80801000, pict2=0x80804000
*/
ENTRY(initialize)
 
MEMORY
{
        /* Loads code at 300000 */
        rom (rx) : o = 0x00300000, l = 64k
        ram (rwx) : o = 0x08101000, l = 432k  /* skip 4k at start */
}
 
SECTIONS
{
        /* Code, in ROM */
        .text : {
                *(.pretext)     /* init stuff */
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

}
