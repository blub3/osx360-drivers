# Builds the emulator test on the G5 (Mac OS X 10.5, Xcode 3.1) and checks
# that the emulator is fit for the kernel.
#
#   make clean all      build from clean, run the kernel checks (K1, K2)
#
# The emulator object is built as a kext's code is built: -mkernel (with it
# Apple's GCC adds -static, -fno-builtin, -msoft-float, -mno-altivec and
# -mlong-branch for PowerPC). The test links that same object.
# K1: the object needs no symbol from outside (no library call, no helper for
#     64-bit division, no memcpy).
# K2: the object has no vector and no floating-point instruction.
# Both with gcc-4.2 (the kexts' compiler, CLAUDE.md section 9) and gcc-4.0.

CC      = gcc-4.0
KCC     = gcc-4.2
B       = build
CFLAGS  = -arch ppc -O2 -Wall -W
KFLAGS  = -arch ppc -O2 -Wall -W -Werror -mkernel

all: $(B)/emutest $(B)/emubench check

$(B)/listwords.inc: ../instructions.tsv
	mkdir -p $(B)
	awk -F'\t' '!/^#/ { w = ($$3 == 31) ? 31 * 67108864 + $$4 * 2 : 4 * 67108864 + $$4; \
	  printf "{ \"%s\", %.0fu },\n", $$1, w; \
	  if ($$6 == "rc") printf "{ \"%s.\", %.0fu },\n", $$1, w + 1024; \
	  if ($$6 == "t") printf "{ \"%st\", %.0fu },\n", $$1, w + 33554432; \
	  if ($$6 == "a") printf "{ \"dssall\", %.0fu },\n", w + 33554432 }' ../instructions.tsv > $@

$(B)/av_emu.o: av_emu.c av_emu.h
	mkdir -p $(B)
	$(KCC) $(KFLAGS) -c -o $@ av_emu.c

$(B)/av_emu40.o: av_emu.c av_emu.h
	mkdir -p $(B)
	$(CC) $(KFLAGS) -c -o $@ av_emu.c

$(B)/emutest: emutest.c harness.s $(B)/av_emu.o $(B)/listwords.inc
	$(CC) $(CFLAGS) -mcpu=750 -I$(B) -c -o $(B)/emutest.o emutest.c
	$(CC) $(CFLAGS) -force_cpusubtype_ALL -c -o $(B)/harness.o harness.s
	$(CC) $(CFLAGS) -o $@ $(B)/emutest.o $(B)/harness.o $(B)/av_emu.o

# AV-5, host part: the speed of one instruction, real and emulated. Built
# for Mac OS X 10.4 as avtest is (the signal context's field names).
SDK     = /Developer/SDKs/MacOSX10.4u.sdk
BFLAGS  = -arch ppc -isysroot $(SDK) -mmacosx-version-min=10.4 -mcpu=750 -O2 -Wall -W -force_cpusubtype_ALL

$(B)/emubench: emubench.c harness.s benchsub.s $(B)/av_emu.o
	$(CC) $(BFLAGS) -c -o $(B)/emubench.o emubench.c
	$(CC) $(BFLAGS) -c -o $(B)/bharness.o harness.s
	$(CC) $(BFLAGS) -c -o $(B)/benchsub.o benchsub.s
	$(CC) $(BFLAGS) -o $@ $(B)/emubench.o $(B)/bharness.o $(B)/benchsub.o $(B)/av_emu.o

# The reserved-field probe (LOG.md, "AV-4 open point: reserved fields on
# the G5"); not part of all.
$(B)/rsvprobe: rsvprobe.c harness.s $(B)/av_emu.o
	$(CC) $(CFLAGS) -mcpu=750 -c -o $(B)/rsvprobe.o rsvprobe.c
	$(CC) $(CFLAGS) -force_cpusubtype_ALL -c -o $(B)/rharness.o harness.s
	$(CC) $(CFLAGS) -o $@ $(B)/rsvprobe.o $(B)/rharness.o $(B)/av_emu.o

# The emulator against the G5's recorded registers of those words; links the
# kernel build's object, as emutest does.
$(B)/rsvcheck: rsvcheck.c $(B)/av_emu.o
	$(CC) $(CFLAGS) -mcpu=750 -c -o $(B)/rsvcheck.o rsvcheck.c
	$(CC) $(CFLAGS) -o $@ $(B)/rsvcheck.o $(B)/av_emu.o

check: $(B)/av_emu.o $(B)/av_emu40.o
	@for o in $(B)/av_emu.o $(B)/av_emu40.o; do \
	  u=`nm -u $$o`; \
	  if [ -n "$$u" ]; then echo "K1 FAIL $$o needs: $$u"; exit 1; fi; \
	  echo "K1 pass $$o: no undefined symbol"; \
	  n=`otool -tv $$o | awk 'NR > 2 { print $$2 }' | grep -c -E '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)'`; \
	  if [ "$$n" != 0 ]; then echo "K2 FAIL $$o: $$n vector or floating-point instructions"; exit 1; fi; \
	  echo "K2 pass $$o: `otool -tv $$o | awk 'NR > 2' | wc -l | tr -d ' '` instructions, none vector or floating point"; \
	done

clean:
	rm -rf $(B)

.PHONY: all check clean
