# avmig: build on the G5 (Xcode 3.1), for Tiger: ppc, CPU subtype ALL (XenonPlatform refuses 7400, 7450 and 970).
#   make clean all     build, then check the header and that only avmig_ops.s holds vector words
CC     = gcc-4.2
SDK    = /Developer/SDKs/MacOSX10.4u.sdk
CFLAGS = -arch ppc -mcpu=G3 -O2 -Wall -W -isysroot $(SDK) -mmacosx-version-min=10.4

all: avmig check

avmig_ops.s: gen-ops.py
	python gen-ops.py > $@

avmig: avmig.c avmig_ops.s ../emu/av_emu.c ../emu/av_emu.h
	$(CC) $(CFLAGS) -c -o avmig.o avmig.c
	$(CC) $(CFLAGS) -c -o av_emu.o ../emu/av_emu.c
	as -arch ppc -force_cpusubtype_ALL -o avmig_ops.o avmig_ops.s
	$(CC) $(CFLAGS) -force_cpusubtype_ALL -o $@ avmig.o av_emu.o avmig_ops.o

check: avmig
	@otool -h avmig | awk 'NR == 4 { if ($$2 != 18 || $$3 != 0) { print "check: cputype/subtype " $$2 "/" $$3 ", want 18/0"; exit 1 } }'
	@for o in avmig.o av_emu.o; do n=$$(otool -tv $$o | awk '{print $$2}' | grep -c -E '^(v[a-z]|lvx|stvx|lve|stve|lvs|mfvscr|mtvscr|dst|dss)'); \
	  [ $$n = 0 ] || { echo "check: $$o has $$n vector words"; exit 1; }; done
	@echo "check: PASS (ppc, subtype ALL; vector words only in avmig_ops.o)"

clean:
	rm -f avmig *.o
