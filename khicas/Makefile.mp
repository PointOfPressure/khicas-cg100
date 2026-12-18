# -*- mode:Makefile -*-
# debug dans emacs
# lancer l'emulateur
# wine "C:\Program Files (x86)\CASIO\fx-CG Manager PLUS Subscription for fx-CG50series\fx-CG_Manager_PLUS_Subscription_for_fx-CG50series.exe" /n"fx-CG Manager PLUS Subscription for fx-CG50series"
# sh3eb-elf-gdb -i=mi -ex "target remote localhost:31188" emucas.elf
CXX	= sh3eb-elf-g++
CC	= sh3eb-elf-gcc
AR	= sh3eb-elf-gcc-ar
RANLIB	= sh3eb-elf-gcc-ranlib
OBJCOPY = sh3eb-elf-objcopy

RM	= /bin/rm

# if -DGINT_MALLOC, define GINT_MALLOC in stdlib.c (or Makefile there) and rm kgen.o main.o
FLTO = -flto # does not work for 2 addins
# if comiling without bignum, change to tommath in config.h and link with libtommath
#if compiling with bignum, link to cutils.o and libbf.o
# two versions (no room in flash for both MicroPython and the steps):
#   make -f Makefile.mp        the steps (showsteps) and the assistant, without MicroPython
#   make -f Makefile.mp PY=1   MicroPython (without the steps nor the assistant)
# (the objects of the other version must be removed first: make -f Makefile.mp clean)
# -DMENU_SAVES: MENU saves the session at once (-DMENU_CONFIRM: asks first)
# -DSESSION_FILE_SIZE=n: the size of session.xw (8192 by default, fixed: never grown by the OS)
BASE = -DCONFIG_BIGNUM -DCONFIG_VERSION=\"2020-11-08\" -DMENU_SAVES
ifdef PY
FULL = $(BASE) -DMICROPY_LIB -DNO_APPROX_FACTOR # (factor, cfactor: the modular algorithm only, room in flash)
else
FULL = $(BASE) -DWITH_STEPS -DASSISTANT
endif
ifneq (,$(findstring MICROPY_LIB,$(FULL)))
MICROPY = -lmicropy
EXTRA_OBJS =
else
MICROPY =
EXTRA_OBJS = sha256.o # (else in libmicropy)
endif
ifneq (,$(findstring WITH_STEPS,$(FULL)))
EXTRA_OBJS += steps.o showsteps.o
endif
ifneq (,$(findstring ASSISTANT,$(FULL)))
EXTRA_OBJS += assistant.o
endif
CXXFLAGS1 = -Wno-narrowing -Wno-write-strings -O3 -mb -m4a-nofpu  -mhitachi -std=c++11 -fpermissive $(FLTO) -fno-use-cxa-atexit -fno-threadsafe-statics -fno-strict-aliasing -fno-exceptions -DHAVE_CONFIG_H -DTIMEOUT -DRELEASE  -I. -I/home/parisse/casiolocal/include/ustl -DMPM -DFILEICON -DKMALLOC  -DGINT_MALLOC -DTURTLETAB $(FULL) -DCHESS  # -fno-rtti  #  -DNO_TEMPLATE_MULTGCD -DGIAC_GENERIC_CONSTANTS -fno-zero-initialized-in-bss -ffunction-sections -fdata-sections -ffast-math

CXXFLAGS = -Wno-narrowing -Wno-write-strings -g -Os -mb -m4a-nofpu  -mhitachi -std=c++11 -fpermissive $(FLTO) -fno-use-cxa-atexit -fno-threadsafe-statics -fno-strict-aliasing -fno-exceptions -DHAVE_CONFIG_H -DTIMEOUT -DRELEASE  -I. -I/home/parisse/casiolocal/include/ustl -DMPM -DFILEICON -DTURTLETAB  -DGINT_MALLOC -DKMALLOC $(FULL) -DCHESS # -fno-rtti  #  -DNO_TEMPLATE_MULTGCD -DGIAC_GENERIC_CONSTANTS -fno-zero-initialized-in-bss -ffunction-sections -fdata-sections -ffast-math

CFLAGS = -Wno-narrowing -Wno-write-strings -Os -mb -m4a-nofpu  -mhitachi $(FLTO) -fno-strict-aliasing -DFXCG -DMPM -DHAVE_CONFIG_H -DTIMEOUT -DRELEASE  -I. -I/home/parisse/casiolocal/include/ustl -DFILEICON  -DTURTLETAB  -DGINT_MALLOC -DKMALLOC  $(FULL) -DMINIZ_NO_STDIO -DMINIZ_NO_TIME -DMINIZ_LITTLE_ENDIAN=0 # -DQUICKJS  -fno-rtti  #  -DNO_TEMPLATE_MULTGCD -DGIAC_GENERIC_CONSTANTS -fno-zero-initialized-in-bss -ffunction-sections -fdata-sections -ffast-math


LAUNCHLDFLAGS =  -g -static -nostdlib -Tlaunch.ld -Wl,--gc-sections,--print-memory-usage 
# LAUNCHEMULDFLAGS =  -g -static -nostdlib -Tlaunchemu.ld -Wl,--gc-sections,--print-memory-usage 
LDFLAGS =  -g -static -nostdlib -Tmpm.ld -Wl,--gc-sections,--print-memory-usage
# LDEMUFLAGS =  -g -static -nostdlib -Tprizmemu.ld -Wl,--gc-sections,--print-memory-usage

# pour voir les conflits entre fichiers objets
# nm archive.a -f posix | sed -E '/:$/ d; /[^ ]+ [a-zU]/ d; s/^([^ ]+).*$/\1/'
# sh3eb-elf-size *.o pour avoir les tailles
# zgen and zglobal were not upgraded to giac 1.7.0
CAS_OBJS = ysym2poly.o kgausspol.o kthreaded.o zcsturm.o zmaple.o zrpn.o zmoyal.o kmisc.o zpermu.o input_parser.o ksymbolic.o index.o kmodpoly.o kmodfactor.o kezgcd.o yderive.o zsolve.o yintg.o zintgab.o zlin.o zseries.o ksubst.o zvecteur.o kglobal.o zifactor.o yalg_ext.o zgauss.o zti89.o zplot.o zplot3d.o zprog.o yunary.o zusual.o yidentificateur.o kgen.o zrisch.o input_lexer.o first.o zdesolve.o ztex.o zisom.o zquater.o zadd.o zengine.o zreversi.o zdames.o overclock.o qrcodegen.o cutils.o libbf.o # memmgr.o mem.o

# old console: kmisc.cc should be compiled with -DOLD_CONSOLE
#GUI_OBJS = fileGUI.o inputGUI.o menuGUI.o textGUI.o fileProvider.o graphicsProvider.o stringsProvider.o history.o kdisplay.o dConsole.o dmain.o
# new console
GUI_OBJS = fileGUI.o menuGUI.o textGUI.o fileProvider.o graphicsProvider.o stringsProvider.o zdisplay.o console.o main.o mathinput.o mathedit.o mathinput_glue.o mathinput_edit.o mathinput_eval.o $(EXTRA_OBJS)

LIBS = -L. -L/home/parisse/casio/mpmfxcg/lib/  -Wl,--start-group -lsupc++ $(MICROPY) -ltommath  -lustl -lm -lc -lgcc -Wl,--end-group
#LIBS = -L. -L/home/parisse/casiolocal/lib -Wl,--start-group  -ltommath -lustl -lm -lc -lgcc -Wl,--end-group

.PRECIOUS: libcas.a libgui.a

all: khicasmp.g3a compress mpcasa.mzs mpcasb.mzs # emucas90.9e # emucas90.g3a excas50.g3a emucas50.g3a  # pour la version console, supprimer le lien iostream -> iostream.new

compress: compress.cc miniz.c miniz.h
	gcc -c -g miniz.c -o minizpc.o
	g++ -g  compress.cc minizpc.o -o compress

sign: sign.cc
	g++ -g sign.cc -lgiac -lgmp -Wall -o sign

mpcasa.mzs: mpcasa.mz sign
	./sign mpcasa.mz

mpcasb.mzs: mpcasb.mz sign
	./sign mpcasb.mz

mpcasa.mz: khicasmp.g3a mpcas.bin compress
	printf '1234' >> mpcas.bin  # additionnal signature to be checked by the launcher at end of mpcasb once uncompressed
	split -a 1 -b 1900544 mpcas.bin mpcas
	./compress mpcasa
	./compress mpcasb

mpcasena.mzs: mpcasena.mz sign
	./sign mpcasena.mz
	cp mpcasena.mzs cas100a.mzs

mpcasenb.mzs: mpcasenb.mz sign
	./sign mpcasenb.mz
	cp mpcasenb.mzs cas100b.mzs

mpcasena.mz: khicasmp.g3a mpcasen.bin compress
	split -a 1 -b 1900544 mpcasen.bin mpcasen
	./compress mpcasena
	./compress mpcasenb

launchmp.o: launch.cc
	$(CXX) $(CXXFLAGS) -c launch.cc -o launchmp.o

launch100.o: launch50.cc
	$(CXX) $(CXXFLAGS) -c launch50.cc -o launch100.o

%.o: %.cc
	$(CXX) $(CXXFLAGS) -c $<

steps.o: steps.cc
	$(CXX) $(CXXFLAGS) -std=c++14 -fno-sized-deallocation -c $<

sha256.o: sha256.c
	$(CC) $(CFLAGS) -fno-lto -c $< # (lto: an internal error of gcc 7.3 at the link)

qrcodegen.o: qrcodegen.c
	$(CC) -std=c99 $(CFLAGS) -c $<

%.o: %.c
	$(CC) $(CFLAGS) -c $<

%.o: %.cpp
	$(CXX) $(CXXFLAGS) -c $<

libgui.a: $(GUI_OBJS)
	$(RM) -f $@
	$(AR) cru $@ $^
	$(RANLIB) $@

libcas.a: $(CAS_OBJS)
	$(RM) -f $@
	$(AR) cru $@ $^
	$(RANLIB) $@

mkhelp: mkhelp.cc
	c++ mkhelp.cc -o mkhelp

khelpfr.o: khelpfr.cc static_help.h mkhelp
	./mkhelp
	$(CXX) $(CXXFLAGS) -c khelpfr.cc -o khelpfr.o	

khelpen.o: khelpen.cc static_help.h
	./mkhelp
	$(CXX) $(CXXFLAGS) -c khelpen.cc -o khelpen.o	

OBJFLAGS= -O binary -R .bss -R .gint_bss -R .debug_info -R .debug_abbrev -R .debug_loc -R .debug_aranges -R .debug_ranges -R .debug_line -R .debug_str -R.comment -R  debug_frame

launchmp.elf: launchmp.o miniz.o
	$(CXX) $(LAUNCHLDFLAGS) -Wl,-Map=launchmp.map $^ $(LIBS) -o $@
	sh3eb-elf-objdump -C -t launchmp.elf | sort > dump_launchmp

launchmp.bin: launchmp.elf
	$(OBJCOPY) $(OBJFLAGS) launchmp.elf launchmp.bin

khicasmp.g3a: launchmp.bin
	mkg3a -n basic:Khicasmp -n internal:KHICASMP -V 1.8.0 -i uns:khicasio.png -i sel:khicasio1.png $^ $@
#	echo "Max size for khicasmp.g3a is 64K"
#	ls -l khicasmp.g3a

mpcas.elf: $(CAS_OBJS) $(GUI_OBJS) khelpfr.o catalogfr.o helpfr.o mpm.ld
	$(CXX) $(LDFLAGS) -Wl,-Map=mpcas.map catalogfr.o helpfr.o $(CAS_OBJS) khelpfr.o $(GUI_OBJS) $(LIBS) -o $@
	sh3eb-elf-objdump -C -t mpcas.elf | sort > dumpmp_cas

mpcas.bin: mpcas.elf 
	$(OBJCOPY) $(OBJFLAGS) mpcas.elf mpcas.bin

launch100.elf: launch100.o miniz.o # sha256.o
	$(CXX) $(LAUNCHLDFLAGS) -Wl,-Map=launch100.map $^ $(LIBS) -o $@
	sh3eb-elf-objdump -C -t launch100.elf | sort > dump_launch100

launch100.bin: launch100.elf
	$(OBJCOPY) $(OBJFLAGS) launch100.elf launch100.bin

khicas1z.g3a: launch100.bin
	mkg3a -n basic:Khicas1z -n internal:KHICAS1z -V 1.8.0 -i uns:khicasio.png -i sel:khicasio1.png $^ $@

mpcasen.elf: $(CAS_OBJS) $(GUI_OBJS) khelpen.o catalogen.o helpen.o mpm.ld
	$(CXX) $(LDFLAGS) -Wl,-Map=mpcasen.map catalogen.o helpen.o $(CAS_OBJS) khelpfr.o $(GUI_OBJS) $(LIBS) -o $@
	sh3eb-elf-objdump -C -t mpcasen.elf | sort > dumpmpen_t

mpcasen.bin: mpcasen.elf 
	$(OBJCOPY) $(OBJFLAGS) mpcasen.elf mpcasen.bin

clean:
	$(RM) -f *.o libcas.a libgui.a  *.elf *.g3a *.bin *.map dump*
