# AV-3 census: the kext AVCensus and its twin for the G5. DESIGN.md.
# Built on the G5 by ../tools/g5-census.sh, which sets SDK, HOOK and TRAPCODE:
#
#   make SDK=<MacPPCKernelSDK/Headers> HOOK=<decimal> TRAPCODE=<decimal> clean all check
#
# The kext's flags are those of ../../common/kext.mk (the project's kexts;
# the target compiler takes no -arch), plus -msoft-float -mno-altivec for the C and C++ parts; only harness.s and
# the generated stubs.s hold vector instructions. Link as ~/osx360-build/bin/g5-cc
# does: ld_classic -r -static.

B        := build
CC       := /usr/bin/powerpc-apple-darwin9-gcc-4.2.1
CXX      := /usr/bin/powerpc-apple-darwin9-g++-4.2.1
TCC      := /usr/bin/gcc-4.2
LD       := /usr/bin/ld_classic
SDK      ?= $(HOME)/osx360-build/osx360-drivers/MacPPCKernelSDK/Headers
HOOK     ?= 0
TRAPCODE ?= 0
KMOD     := ../common/kmod_info.c

KFLAGS   := -O2 -fno-builtin -fno-common -mlong-branch -finline -fno-keep-inline-functions \
            -msoft-float -mno-altivec -force_cpusubtype_ALL -static -nostdinc -fmessage-length=0 \
            -D__KERNEL__ -DKERNEL -Wall -mmacosx-version-min=10.2 -I$(SDK) -I$(B) -I.
KXXFLAGS := $(KFLAGS) -x c++ -fno-rtti -fno-exceptions -fcheck-new -fapple-kext
TFLAGS   := -arch ppc -O2 -Wall -W -Werror -mdynamic-no-pic -force_cpusubtype_ALL \
            -isysroot /Developer/SDKs/MacOSX10.4u.sdk -mmacosx-version-min=10.4 -I$(B) -I.

KOBJS    := $(B)/k_census_core.o $(B)/k_AVCensus.o $(B)/k_info.o $(B)/k_harness.o $(B)/k_stubs.o
KEXT     := $(B)/AVCensus.kext

.PHONY: all clean check
all: $(KEXT) $(B)/census_twin

clean:
	rm -rf $(B)

$(B)/words.inc: words.awk ../instructions.tsv
	mkdir -p $(B)
	awk -f words.awk -v out=c ../instructions.tsv > $@
$(B)/stubs.s: words.awk ../instructions.tsv
	mkdir -p $(B)
	awk -f words.awk -v out=s ../instructions.tsv > $@
$(B)/words.txt: words.awk ../instructions.tsv
	mkdir -p $(B)
	awk -f words.awk -v out=txt ../instructions.tsv > $@

# The kext.
$(B)/k_census_core.o: census_core.c census.h $(B)/words.inc
	$(CC) $(KFLAGS) -Werror -c census_core.c -o $@
$(B)/k_AVCensus.o: AVCensus.cpp census.h
	$(CXX) $(KXXFLAGS) -c AVCensus.cpp -o $@
$(B)/AVCensus-info.c: $(KMOD)
	sed -e 's/__BUNDLE__/fish.goldfish64.osx360/' -e 's/__MODULE__/AVCensus/' \
	    -e 's/__VERSION__/0.0.1/' $(KMOD) > $@
$(B)/k_info.o: $(B)/AVCensus-info.c
	$(CC) $(KFLAGS) -c $< -o $@
$(B)/k_harness.o: harness.s
	$(CC) -force_cpusubtype_ALL -DCS_KERNEL -x assembler-with-cpp -c harness.s -o $@
$(B)/k_stubs.o: $(B)/stubs.s
	$(CC) -force_cpusubtype_ALL -x assembler -c $< -o $@
$(B)/AVCensus: $(KOBJS)
	$(LD) -arch ppc -r -static -o $@ $(KOBJS)
$(KEXT): $(B)/AVCensus Info.plist
	test $(HOOK) -ne 0 && test $(TRAPCODE) -ne 0
	mkdir -p $(KEXT)/Contents/MacOS
	sed -e 's/__HOOK__/$(HOOK)/' -e 's/__TRAPCODE__/$(TRAPCODE)/' Info.plist > $(KEXT)/Contents/Info.plist
	cp $(B)/AVCensus $(KEXT)/Contents/MacOS/AVCensus

# The twin (a user program on the G5).
$(B)/t_harness.o: harness.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler-with-cpp -c harness.s -o $@
$(B)/t_stubs.o: $(B)/stubs.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler -c $< -o $@
$(B)/census_twin: twin.c census_core.c census.h $(B)/words.inc $(B)/t_harness.o $(B)/t_stubs.o $(B)/words.txt
	$(TCC) $(TFLAGS) twin.c census_core.c $(B)/t_harness.o $(B)/t_stubs.o -o $@

# K1: the imports of the kext. K2: no vector or floating-point instruction
# outside the harness and the stubs.
check: all
	nm -u $(B)/AVCensus > $(B)/imports.txt; echo "K1 imports: `wc -l < $(B)/imports.txt`"
	n=`otool -tv $(B)/k_census_core.o $(B)/k_AVCensus.o $(B)/k_info.o | awk '{print $$2}' | \
	   grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)'`; \
	  if [ $$n -eq 0 ]; then echo "K2 pass: no vector or floating-point instruction in the C and C++ parts"; \
	  else echo "K2 FAIL: $$n"; exit 1; fi
