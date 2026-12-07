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

KOBJS    := $(B)/k_census_core.o $(B)/k_census_hook.o $(B)/k_AVCensus.o $(B)/k_info.o $(B)/k_harness.o $(B)/k_stubs.o
RUN      := $(B)/run
# HALVE="G05": that group of groups.txt as two loads, G05a and G05b (group
# numbers 501 and 502 in the plist), for a sitting after a stop in G05.
# Empty: the 13 loads as staged on 2026-12-06.
HALVE    ?=
# CHAIN=true: the plist key AVCensusChain (step A: the census asks XenonPE's
# AltiVec hook first). COST=n: a 14th load, G13, the cost group with n words
# of each kind. Defaults: the 13 loads as before, the key false.
CHAIN    ?= false
COST     ?= 0

.PHONY: all clean check
all: $(RUN)/loads.txt $(B)/census_twin $(B)/hooktest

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
$(B)/groups.txt: words.awk ../instructions.tsv
	mkdir -p $(B)
	awk -f words.awk -v out=g ../instructions.tsv > $@

# The kext.
$(B)/k_census_core.o: census_core.c census.h $(B)/words.inc
	$(CC) $(KFLAGS) -Werror -c census_core.c -o $@
$(B)/k_census_hook.o: census_hook.c census.h
	$(CC) $(KFLAGS) -Werror -c census_hook.c -o $@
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
# One bundle per load (the lead, 2026-12-06 12:59: a stop must name its group):
# run/g00 the dry load (count 0: the address checks only), run/g01 .. g11
# phase A, one group of groups.txt each, run/g12 phase B over all words. The
# same executable in each; only the plist's range differs. loads.txt lists
# them: group, first, count, phase B, label. HALVE splits groups (above).
$(RUN)/loads.txt: $(B)/AVCensus Info.plist $(B)/groups.txt
	test $(HOOK) -ne 0 && test $(TRAPCODE) -ne 0
	rm -rf $(RUN)
	mkdir -p $(RUN)
	{ echo "G00 0 0 0 dry load, the address checks only"; \
	  awk -F'\t' -v halve="$(HALVE)" 'BEGIN { split(halve, hl, " "); for (k in hl) h[hl[k]] = 1 } \
	    !($$1 in h) { print $$1, $$2, $$3, 0, $$4; next } \
	    { c = int($$3 / 2); print $$1 "a", $$2, c, 0, $$4 ", first half"; print $$1 "b", $$2 + c, $$3 - c, 0, $$4 ", second half" }' \
	    $(B)/groups.txt; \
	  echo "G12 0 175 1 phase B over all words, phase A again first"; \
	  if [ $(COST) -gt 0 ]; then echo "G13 0 0 0 cost group, n $(COST)"; fi; } > $(RUN)/loads.tmp
	while read g f c b label; do \
	  n=`echo $$g | sed -e 's/^G0*//' -e 's/a$$/01/' -e 's/b$$/02/'`; test -n "$$n" || n=0; \
	  d=$(RUN)/`echo $$g | tr G g`/AVCensus.kext; mkdir -p $$d/Contents/MacOS; \
	  k=0; if [ $$g = G13 ]; then k=$(COST); fi; \
	  sed -e 's/__HOOK__/$(HOOK)/' -e 's/__TRAPCODE__/$(TRAPCODE)/' -e "s/__GROUP__/$$n/" \
	      -e 's/__CHAIN__/$(CHAIN)/' -e "s/__COST__/$$k/" \
	      -e "s/__FIRST__/$$f/" -e "s/__COUNT__/$$c/" -e "s/__PHASEB__/$$b/" Info.plist > $$d/Contents/Info.plist; \
	  cp $(B)/AVCensus $$d/Contents/MacOS/AVCensus; \
	done < $(RUN)/loads.tmp
	mv $(RUN)/loads.tmp $@

# The twin (a user program on the G5).
$(B)/t_harness.o: harness.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler-with-cpp -c harness.s -o $@
$(B)/t_stubs.o: $(B)/stubs.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler -c $< -o $@
$(B)/census_twin: twin.c census_core.c census.h $(B)/words.inc $(B)/t_harness.o $(B)/t_stubs.o $(B)/words.txt
	$(TCC) $(TFLAGS) twin.c census_core.c $(B)/t_harness.o $(B)/t_stubs.o -o $@

# The census's hook on the host, with a fake save area and fake earlier hooks (CC4b).
$(B)/hooktest: hooktest.c census_hook.c census.h
	$(TCC) $(TFLAGS) hooktest.c census_hook.c -o $@

# K1: the imports of the kext. K2: no vector or floating-point instruction
# outside the harness and the stubs. K4: every bundle holds the same
# executable, and its plist differs from the template only in the six values.
check: all
	nm -u $(B)/AVCensus > $(B)/imports.txt; echo "K1 imports: `wc -l < $(B)/imports.txt`"
	sed -e 's/<integer>__[A-Z]*__<\/integer>/<integer>N<\/integer>/' -e 's/<__CHAIN__\/>/<$(CHAIN)\/>/' Info.plist > $(B)/template.plist
	for d in $(RUN)/g*/AVCensus.kext; do \
	  cmp $(B)/AVCensus $$d/Contents/MacOS/AVCensus || exit 1; \
	  sed -e 's/<integer>[0-9]*<\/integer>/<integer>N<\/integer>/' $$d/Contents/Info.plist | cmp - $(B)/template.plist || exit 1; \
	done; echo "K4 pass: `ls -d $(RUN)/g*/AVCensus.kext | wc -l | tr -d ' '` bundles, one executable, plists differ only in their numbers"
	n=`otool -tv $(B)/k_census_core.o $(B)/k_census_hook.o $(B)/k_AVCensus.o $(B)/k_info.o | awk '{print $$2}' | \
	   grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)'`; \
	  if [ $$n -eq 0 ]; then echo "K2 pass: no vector or floating-point instruction in the C and C++ parts"; \
	  else echo "K2 FAIL: $$n"; exit 1; fi
