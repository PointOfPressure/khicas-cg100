/* KhiCAS on the fx-CG100: part 2.

   KhiCAS's own code and read-only data (every object under build/<variant>/k/) are
   linked at 0x8C200000, the start of the RAM the Casio Unlocked loader gives an
   add-in (its _ld1 heap). tools/pack-part2.py deflates that part and appends it to
   the g3a image, so the add-in stays one file under the loader's 0x370000 limit.

   - khicas_preentry() is the first code of the image (0x00300000). Before gint
     starts, it raises the start of the _ld1 heap past part 2.
   - khicas_part2_load(), first thing in main(), inflates part 2 into place, syncs
     the caches, then hands the space the deflated copy took back to the heap as
     the arena "_kz". KhiCAS's C++ constructors run after it (see cg100.ld).

   Copyright 2026 the khicas-cg100 port; GPL-3.0-or-later like giac. */

#include <stdint.h>
#include <string.h>
#include <gint/kmalloc.h>
#include "../khicas/miniz.h"

extern char khicas_p2_start[], khicas_p2_end[], khicas_rom_end[];
extern uint32_t *gint_load_info;
int start(int load_type, uint32_t *load_info);

#define MPM0      0x4d504d30
#define TAG_START 0x10
#define TAG_END   0x11
#define ROM_VADDR 0x00300000u

/* Runs before gint: no .data, no .bss, nothing outside this function. */
__attribute__((section(".text.preentry"), used, noinline))
int khicas_preentry(int load_type, uint32_t *info)
{
	uint32_t copy[16];
	if(load_type != MPM0 || !info || ((uint32_t)info & 3))
		return start(load_type, info);

	uint32_t end = 0, p2 = ((uint32_t)khicas_p2_end + 0xffff) & ~0xffffu;
	for(int i = 0; i < 14 && info[i]; i += 2)
		if(info[i] == TAG_END) end = info[i+1];

	int i = 0;
	for(; i < 14 && info[i]; i += 2) {
		copy[i] = info[i];
		copy[i+1] = info[i+1];
		if(copy[i] == TAG_START && copy[i+1] < p2) {
			/* Not enough room: drop the heap (tag 0x7f is ignored by gint);
			   khicas_part2_load() reports it */
			if(p2 >= end) copy[i] = 0x7f;
			else copy[i+1] = p2;
		}
	}
	copy[i] = 0;
	copy[i+1] = 0;
	return start(load_type, copy);
}

struct part2_header {
	uint32_t magic;		/* 'KZ01' */
	uint32_t start;		/* where it runs: _khicas_p2_start */
	uint32_t size;		/* inflated size */
	uint32_t zsize;		/* size of the zlib stream that follows */
};

static kmalloc_arena_t kz_arena;

static void cache_sync(char *start, char *end)
{
	for(char *p = (char *)((uint32_t)start & ~31u); p < end; p += 32)
		__asm__ volatile("ocbwb @%0" :: "r"(p) : "memory");
	for(char *p = (char *)((uint32_t)start & ~31u); p < end; p += 32)
		__asm__ volatile("icbi @%0" :: "r"(p) : "memory");
}

/* NULL when part 2 is in place, or a message for the user */
char const *khicas_part2_load(void)
{
	uint32_t rom = 0;
	for(int i = 0; gint_load_info && gint_load_info[i]; i += 2)
		if(gint_load_info[i] == TAG_END) rom = gint_load_info[i+1];
	if(!rom)
		return "KhiCAS needs the Casio Unlocked loader (MPM).";
	if((uint32_t)khicas_p2_end > rom)
		return "Not enough RAM: the add-in image is too big.";

	struct part2_header const *h = (void *)khicas_rom_end;
	uint32_t size = khicas_p2_end - khicas_p2_start;
	if(h->magic != 0x4b5a3031 || h->start != (uint32_t)khicas_p2_start
	   || h->size > size)
		return "KhiCAS.g3a is damaged (part 2 header).";

	size_t got = tinfl_decompress_mem_to_mem(khicas_p2_start, size,
		(void const *)(h + 1), h->zsize, TINFL_FLAG_PARSE_ZLIB_HEADER);
	if(got != h->size)
		return "KhiCAS.g3a is damaged (part 2 data).";
	memset(khicas_p2_start + got, 0, size - got);
	cache_sync(khicas_p2_start, khicas_p2_end);

	/* The deflated copy is dead now: give its RAM to the heap. It sits at the
	   same offset in the loader's physical copy of the image (P1 address
	   rom + offset); check that before trusting it. */
	uint32_t off = (uint32_t)khicas_rom_end - ROM_VADDR;
	char *p1 = (char *)(rom + off);
	if(!memcmp(p1, h, sizeof *h)) {
		char *s = (char *)(((uint32_t)p1 + 31) & ~31u);
		char *e = (char *)(((uint32_t)p1 + sizeof *h + h->zsize) & ~31u);
		/* drop the lines read through the add-in mapping */
		for(char *p = (char *)((uint32_t)h & ~31u);
		    p < (char *)(h + 1) + h->zsize; p += 32)
			__asm__ volatile("ocbp @%0" :: "r"(p) : "memory");
		if(e - s >= 4096) {
			kz_arena.name = "_kz";
			kz_arena.is_default = 1;
			kz_arena.start = s;
			kz_arena.end = e;
			kmalloc_init_arena(&kz_arena, 1);
			kmalloc_add_arena(&kz_arena);
		}
	}
	return NULL;
}
