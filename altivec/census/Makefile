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
# G14 (LOG.md, "G14, VRSAVE in supervisor mode"): an executable of its own,
# AVCensus-g14 (AVCensus.cpp with CS_G14, plus census_vr.c and vrstubs.s), so
# that AVCensus, the executable of G00 to G13, stays byte for byte as it was.
K14OBJS  := $(B)/k_census_core.o $(B)/k_census_hook.o $(B)/k14_AVCensus.o $(B)/k_info.o $(B)/k_harness.o \
            $(B)/k_stubs.o $(B)/k14_census_vr.o $(B)/k14_vrstubs.o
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
# VRSAVE=1: a 15th load, G14 (group 14, count 0, cost 0), with AVCensus-g14.
VRSAVE   ?= 0

.PHONY: all clean check
all: $(RUN)/loads.txt $(B)/census_twin $(B)/hooktest $(B)/AVCensus-g14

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
$(B)/k14_AVCensus.o: AVCensus.cpp census.h
	$(CXX) $(KXXFLAGS) -DCS_G14 -c AVCensus.cpp -o $@
$(B)/k14_census_vr.o: census_vr.c census.h
	$(CC) $(KFLAGS) -Werror -c census_vr.c -o $@
$(B)/k14_vrstubs.o: vrstubs.s
	$(CC) -force_cpusubtype_ALL -x assembler -c vrstubs.s -o $@
$(B)/AVCensus-g14: $(K14OBJS)
	$(LD) -arch ppc -r -static -o $@ $(K14OBJS)
# One bundle per load (the lead, 2026-12-06 12:59: a stop must name its group):
# run/g00 the dry load (count 0: the address checks only), run/g01 .. g11
# phase A, one group of groups.txt each, run/g12 phase B over all words. The
# same executable in each; only the plist's range differs. loads.txt lists
# them: group, first, count, phase B, label. HALVE splits groups (above).
$(RUN)/loads.txt: $(B)/AVCensus $(B)/AVCensus-g14 Info.plist $(B)/groups.txt
	test $(HOOK) -ne 0 && test $(TRAPCODE) -ne 0
	rm -rf $(RUN)
	mkdir -p $(RUN)
	{ echo "G00 0 0 0 dry load, the address checks only"; \
	  awk -F'\t' -v halve="$(HALVE)" 'BEGIN { split(halve, hl, " "); for (k in hl) h[hl[k]] = 1 } \
	    !($$1 in h) { print $$1, $$2, $$3, 0, $$4; next } \
	    { c = int($$3 / 2); print $$1 "a", $$2, c, 0, $$4 ", first half"; print $$1 "b", $$2 + c, $$3 - c, 0, $$4 ", second half" }' \
	    $(B)/groups.txt; \
	  echo "G12 0 175 1 phase B over all words, phase A again first"; \
	  if [ $(COST) -gt 0 ]; then echo "G13 0 0 0 cost group, n $(COST)"; fi; \
	  if [ $(VRSAVE) -eq 1 ]; then echo "G14 0 0 0 vrsave in supervisor mode"; fi; } > $(RUN)/loads.tmp
	while read g f c b label; do \
	  n=`echo $$g | sed -e 's/^G0*//' -e 's/a$$/01/' -e 's/b$$/02/'`; test -n "$$n" || n=0; \
	  d=$(RUN)/`echo $$g | tr G g`/AVCensus.kext; mkdir -p $$d/Contents/MacOS; \
	  k=0; if [ $$g = G13 ]; then k=$(COST); fi; \
	  sed -e 's/__HOOK__/$(HOOK)/' -e 's/__TRAPCODE__/$(TRAPCODE)/' -e "s/__GROUP__/$$n/" \
	      -e 's/__CHAIN__/$(CHAIN)/' -e "s/__COST__/$$k/" \
	      -e "s/__FIRST__/$$f/" -e "s/__COUNT__/$$c/" -e "s/__PHASEB__/$$b/" Info.plist > $$d/Contents/Info.plist; \
	  x=AVCensus; if [ $$g = G14 ]; then x=AVCensus-g14; fi; \
	  cp $(B)/$$x $$d/Contents/MacOS/AVCensus; \
	done < $(RUN)/loads.tmp
	mv $(RUN)/loads.tmp $@

# The twin (a user program on the G5).
$(B)/t_harness.o: harness.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler-with-cpp -c harness.s -o $@
$(B)/t_stubs.o: $(B)/stubs.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler -c $< -o $@
$(B)/t_vrstubs.o: vrstubs.s
	$(TCC) -arch ppc -force_cpusubtype_ALL -x assembler -c vrstubs.s -o $@
$(B)/census_twin: twin.c census_core.c census_vr.c census.h $(B)/words.inc $(B)/t_harness.o $(B)/t_stubs.o $(B)/t_vrstubs.o $(B)/words.txt
	$(TCC) $(TFLAGS) twin.c census_core.c census_vr.c $(B)/t_harness.o $(B)/t_stubs.o $(B)/t_vrstubs.o -o $@

# The census's hook on the host, with a fake save area and fake earlier hooks (CC4b).
$(B)/hooktest: hooktest.c census_hook.c census.h
	$(TCC) $(TFLAGS) hooktest.c census_hook.c -o $@

# K1: the imports of the kext (AVCensus-g14's must be the same). K2: no vector
# or floating-point instruction outside the harness and the stubs. K4: every
# bundle holds AVCensus (g14: AVCensus-g14), and its plist differs from the
# template only in the six values.
check: all
	nm -u $(B)/AVCensus > $(B)/imports.txt; echo "K1 imports: `wc -l < $(B)/imports.txt`"
	nm -u $(B)/AVCensus-g14 > $(B)/imports-g14.txt; \
	  if cmp -s $(B)/imports.txt $(B)/imports-g14.txt; then echo "K1 pass: AVCensus-g14 has the same imports"; \
	  else echo "K1 FAIL: AVCensus-g14's imports differ:"; diff $(B)/imports.txt $(B)/imports-g14.txt; exit 1; fi
	sed -e 's/<integer>__[A-Z]*__<\/integer>/<integer>N<\/integer>/' -e 's/<__CHAIN__\/>/<$(CHAIN)\/>/' Info.plist > $(B)/template.plist
	for d in $(RUN)/g*/AVCensus.kext; do \
	  x=AVCensus; case $$d in */g14/*) x=AVCensus-g14 ;; esac; \
	  cmp $(B)/$$x $$d/Contents/MacOS/AVCensus || exit 1; \
	  sed -e 's/<integer>[0-9]*<\/integer>/<integer>N<\/integer>/' $$d/Contents/Info.plist | cmp - $(B)/template.plist || exit 1; \
	done; echo "K4 pass: `ls -d $(RUN)/g*/AVCensus.kext | wc -l | tr -d ' '` bundles, AVCensus in each (g14: AVCensus-g14), plists differ only in their numbers"
	n=`otool -tv $(B)/k_census_core.o $(B)/k_census_hook.o $(B)/k_AVCensus.o $(B)/k_info.o \
	     $(B)/k14_AVCensus.o $(B)/k14_census_vr.o | awk '{print $$2}' | \
	   grep -cE '^(v[a-z]|lv|stv|mfvscr|mtvscr|dst|dss|f[a-z]|lf|stf|mffs|mtfs)'`; \
	  if [ $$n -eq 0 ]; then echo "K2 pass: no vector or floating-point instruction in the C and C++ parts"; \
	  else echo "K2 FAIL: $$n"; exit 1; fi
