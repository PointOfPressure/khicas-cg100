# KhiCAS for the fx-CG100 (OS 02.20, Casio Unlocked loader), on gint.
#   make            -> build/KhiCAS.g3a
#   make libs       -> uSTL and libtommath only
#   make FLASH=1    -> build/<variant>-flash/KhiCAS.g3a, one image run from flash (cu-loader flash1)
# Toolchain: ./toolchain (a copy of ~/dev/cg100/toolchain-gint1 plus libsupc++, see REPORT).

TC      ?= $(CURDIR)/toolchain/bin
# FLASH=1: no part 2. All of KhiCAS is one image over the loader's RAM limit (0x370000), which
# the Casio Unlocked loader runs from flash (cu-loader flash1, FLASH1): 4 KiB flash pages mapped
# on demand, nothing copied, the loader's ~5.9 MiB of RAM all heap. Needs gint-cu with
# GINT_CU_FLASH, so the whole build uses toolchain-gint1 (GINT1TC: its gcc, gint and fxlibc;
# ./toolchain's libgint-cg.a has no flash mode and its gcc can't read gint1's LTO objects);
# libsupc++ still comes from ./toolchain. -> build/<variant>-flash/KhiCAS.g3a
FLASH   ?= 0
GINT1TC ?= $(HOME)/dev/cg100/toolchain-gint1
ifeq ($(FLASH),1)
TC      := $(GINT1TC)/bin
FLASHINC := -DKHICAS_FLASH
FLASHLIB := -L$(GINT1TC)/share/fxsdk/sysroot/sh3eb-elf/lib
endif
CC      := $(TC)/sh-elf-gcc
CXX     := $(TC)/sh-elf-g++
AR      := $(TC)/sh-elf-gcc-ar
OBJCOPY := $(TC)/sh-elf-objcopy
FXGXA   := $(TC)/fxgxa
export PATH := $(TC):$(PATH)

ARCH    := -m4-nofpu -mb
COMMON  := $(ARCH) -Os -MMD -MP -fno-strict-aliasing -ffunction-sections -fdata-sections \
           -DHAVE_CONFIG_H -DTIMEOUT -DRELEASE -DFILEICON -DTURTLETAB -DCG100 \
           $(FLASHINC) -Iustl/include -Itommath -Ishim/include -Icg -include shim/include/cg100_compat.h
# KhiCAS's own feature set (Makefile.90 without Python): bignum floats, steps, assistant, games
# VARIANT=light: no step-by-step solutions, no assistant; full: everything. Both are one g3a.
VARIANT ?= light
ifeq ($(FLASH),1)
B       := build/$(VARIANT)-flash
else
B       := build/$(VARIANT)
endif
FEAT    := -DMPM -DGINT_MALLOC -DKMALLOC -DCONFIG_BIGNUM -DCONFIG_VERSION=\"2020-11-08\" -DMENU_SAVES -DCHESS
ifeq ($(VARIANT),full)
FEAT    += -DWITH_STEPS -DASSISTANT
endif
CXXFLAGS := $(COMMON) $(FEAT) $(LTO) -std=gnu++11 -fpermissive -fno-exceptions -fno-use-cxa-atexit \
           -fno-threadsafe-statics -Wno-narrowing -Wno-write-strings -w
CFLAGS  := $(COMMON) $(FEAT) $(LTO) -std=gnu11 -fpermissive -Wno-incompatible-pointer-types -Wno-implicit-function-declaration -Wno-int-conversion -DFXCG -DMINIZ_NO_STDIO -DMINIZ_NO_TIME \
           -DMINIZ_LITTLE_ENDIAN=0 -w

#--- uSTL ----------------------------------------------------------------------
USTL_SRC := cmemlink memblock memlink mistream ofstream sistream sostream ualgobase \
            ubitset uexception unew ustdxept ustring
USTL_OBJ := $(USTL_SRC:%=$(B)/ustl/%.o)
$(B)/ustl/%.o: ustl/%.cc
	@mkdir -p $(dir $@)
	$(CXX) $(CXXFLAGS) -Iustl -c $< -o $@
$(B)/libustl.a: $(USTL_OBJ)
	rm -f $@; $(AR) rcs $@ $^

#--- libtommath ----------------------------------------------------------------
TM_SRC  := $(notdir $(wildcard tommath/bn_*.c))
TM_OBJ  := $(TM_SRC:%.c=$(B)/tommath/%.o)
$(B)/tommath/%.o: tommath/%.c
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) -Os -ffunction-sections -fdata-sections -Itommath -w -c $< -o $@
$(B)/libtommath.a: $(TM_OBJ)
	rm -f $@; $(AR) rcs $@ $^

libs: $(B)/libustl.a $(B)/libtommath.a

.PHONY: libs clean
clean:
	rm -rf $(B)

#--- KhiCAS ----------------------------------------------------------------------
CAS_SRC := ysym2poly kgausspol kthreaded zcsturm zmaple zrpn zmoyal kmisc zpermu input_parser \
  ksymbolic index kmodpoly kmodfactor kezgcd yderive zsolve yintg zintgab zlin zseries ksubst \
  zvecteur kglobal zifactor yalg_ext zgauss zti89 zplot zplot3d zprog yunary zusual \
  yidentificateur kgen zrisch input_lexer first zdesolve ztex zisom zquater zadd zengine \
  zreversi zdames qrcodegen cutils libbf
GUI_SRC := fileGUI menuGUI textGUI fileProvider graphicsProvider stringsProvider zdisplay \
  console main mathinput mathedit mathinput_glue mathinput_edit mathinput_eval \
  sha256
ifeq ($(VARIANT),full)
GUI_SRC += steps showsteps assistant
endif
LANG_SRC := catalogen helpen khelpen
K_SRC   := $(CAS_SRC) $(GUI_SRC) $(LANG_SRC)
K_OBJ   := $(K_SRC:%=$(B)/k/%.o)

# -Ikhicas first, as Parisse's Makefile.90 (-I. -I.../ustl): khicas/iostream (cout on the
# console) must win over uSTL's installed one (printf)
$(B)/k/%.o: khicas/%.cc
	@mkdir -p $(dir $@)
	$(CXX) -Ikhicas $(CXXFLAGS) -c $< -o $@
$(B)/k/%.o: khicas/%.cpp
	@mkdir -p $(dir $@)
	$(CXX) -Ikhicas $(CXXFLAGS) -c $< -o $@
$(B)/k/%.o: khicas/%.c
	@mkdir -p $(dir $@)
	$(CC) -Ikhicas $(CFLAGS) -c $< -o $@
$(B)/k/steps.o: khicas/steps.cc
	@mkdir -p $(dir $@)
	$(CXX) -Ikhicas $(CXXFLAGS) -std=gnu++14 -fno-sized-deallocation -c $< -o $@
$(B)/k/qrcodegen.o: khicas/qrcodegen.c
	@mkdir -p $(dir $@)
	$(CC) -Ikhicas $(CFLAGS) -std=gnu99 -c $< -o $@

kobj: $(K_OBJ)
.PHONY: kobj

#--- the CG100+ base library (cg/) and the libfxcg shim (shim/) ---------------------
GINTDEF := $(FLASHINC) -DFXCG50 -DTARGET_FXCG50 -fno-builtin -Wa,--dsp
CG_SRC  := $(wildcard cg/*.c cg/tlb/*.c)
CG_OBJ  := $(CG_SRC:%.c=$(B)/%.o) $(B)/cg/tlb/tlbh.o
FONTS   := $(B)/cg/font_s.o $(B)/cg/font_m.o $(B)/cg/font_l.o $(B)/cg/font_mono.o
$(B)/cg/%.o: cg/%.c
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) $(GINTDEF) -Os -std=gnu11 -ffunction-sections -fdata-sections -Icg -w -c $< -o $@
$(B)/cg/tlb/tlbh.o: cg/tlb/tlbh.S
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) $(GINTDEF) -c $< -o $@
F_s := 11x13 13
F_m := 14x17 17
F_l := 25x23 23
F_mono := 13x14 14
$(B)/cg/font_%.o:
	@mkdir -p $(dir $@)
	$(TC)/fxconv -f cg/fonts/font_$* -o $@ --cg --toolchain=sh-elf name:font_$* charset:unicode \
	  grid.size:$(word 1,$(F_$*)) height:$(word 2,$(F_$*)) proportional:true char-spacing:0
SHIM_OBJ := $(B)/shim/fxcg_gint.o $(B)/shim/start.o $(B)/shim/part2.o $(B)/shim/tinfl.o
$(B)/shim/fxcg_gint.o $(B)/shim/part2.o: $(B)/shim/%.o: shim/%.c
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) $(GINTDEF) -Os -MMD -MP -std=gnu11 -ffunction-sections -fdata-sections -Icg -Ishim/include -Wall -Wno-unused -c $< -o $@
$(B)/shim/tinfl.o: shim/tinfl.c
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) -O2 -std=gnu11 -ffunction-sections -fdata-sections -w -c $< -o $@
$(B)/shim/start.o: shim/start.cc
	@mkdir -p $(dir $@)
	$(CXX) -Ikhicas $(CXXFLAGS) $(GINTDEF) -c $< -o $@

#--- link ----------------------------------------------------------------------------
SYSLIB  := toolchain/share/fxsdk/sysroot/sh3eb-elf/lib
# KhiCAS's own objects (k/) run from RAM at 0x8C200000 and travel deflated in the image:
# see shim/part2.c and tools/pack-part2.py
LDSCRIPT := shim/cg100.ld
ifeq ($(FLASH),1)
# FLASH=1: one image (shim/cg100-flash.ld, an 8 MiB rom region), no part 2
LDSCRIPT := shim/cg100-flash.ld
SHIM_OBJ := $(B)/shim/fxcg_gint.o $(B)/shim/start.o
endif
$(B)/KhiCAS.elf: $(K_OBJ) $(SHIM_OBJ) $(CG_OBJ) $(FONTS) $(B)/libustl.a $(B)/libtommath.a $(LDSCRIPT)
	$(CXX) $(ARCH) $(LTO) -Os -nostdlib -T $(LDSCRIPT) -Wl,--gc-sections -Wl,--no-warn-rwx-segments \
	  -Wl,-Map=$(B)/KhiCAS.map -o $@ $(K_OBJ) $(SHIM_OBJ) $(CG_OBJ) $(FONTS) -L$(B) $(FLASHLIB) -L$(SYSLIB) \
	  -Wl,--start-group -lustl -ltommath -lsupc++ -lgint-cg -lc -lopenlibm -lgcc -Wl,--end-group
ifeq ($(FLASH),1)
$(B)/KhiCAS.bin: $(B)/KhiCAS.elf tools/size-flash.py
	$(OBJCOPY) -O binary -R .bss -R .gint_bss -R .gint.bss $< $@
	python3 -I tools/size-flash.py $@
else
$(B)/KhiCAS.bin: $(B)/KhiCAS.elf tools/pack-part2.py
	python3 -I tools/pack-part2.py $< $@
endif
$(B)/KhiCAS.g3a: $(B)/KhiCAS.bin khicas/khicasio.png khicas/khicasio1.png
	$(FXGXA) --g3a -n KhiCAS --icon-uns=khicas/khicasio.png --icon-sel=khicas/khicasio1.png $< -o $@
all: $(B)/KhiCAS.g3a
.DEFAULT_GOAL := all


#--- giac's CAS core for CG100+ (make core) --------------------------------------------
# giac without KhiCAS's interface, behind a C interface (giaccore/giac_cg.h), for CG100+ to link
# (cg100-addins: CG_GIAC=<this dir>/build/<variant>/giaccore). Nothing is drawn, no key is read
# but AC (break) and no file is opened: giaccore/giac_cg_os.c, giac_cg_glue.cc.
# A CG100+ built with it is GPL-3.0-or-later as a whole (REPORT-khicas1.md 1.1, 8).
CORE_SRC := $(filter-out zreversi zdames qrcodegen,$(CAS_SRC))
CORE_OBJ := $(CORE_SRC:%=$(B)/k/%.o) $(B)/k/sha256.o $(B)/core/giac_cg.o $(B)/core/giac_cg_glue.o \
            $(B)/core/giac_cg_os.o
CORE    := $(B)/giaccore
$(B)/core/%.o: giaccore/%.cc giaccore/giac_cg.h
	@mkdir -p $(dir $@)
	$(CXX) -Ikhicas -Igiaccore $(CXXFLAGS) -c $< -o $@
$(B)/core/giac_cg_os.o: giaccore/giac_cg_os.c
	@mkdir -p $(dir $@)
	$(CC) $(ARCH) $(GINTDEF) -Os -std=gnu11 -ffunction-sections -fdata-sections -Icg -Ishim/include -Wall -Wno-unused -c $< -o $@
$(CORE)/libgiaccore.a: $(CORE_OBJ)
	@mkdir -p $(dir $@)
	rm -f $@; $(AR) rcs $@ $^
$(CORE)/%.a: $(B)/%.a
	@mkdir -p $(dir $@)
	cp $< $@
$(CORE)/libsupc++.a: $(SYSLIB)/libsupc++.a
	@mkdir -p $(dir $@)
	cp $< $@
$(CORE)/giac_cg.h: giaccore/giac_cg.h
	@mkdir -p $(dir $@)
	cp $< $@
core: $(CORE)/libgiaccore.a $(CORE)/libustl.a $(CORE)/libtommath.a $(CORE)/libsupc++.a $(CORE)/giac_cg.h
.PHONY: core

-include $(shell find $(B) -name '*.d' 2>/dev/null)
