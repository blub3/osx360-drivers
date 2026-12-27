# sccost: build on the G5 (Xcode 3.1), for Tiger: ppc, CPU subtype ALL (XenonPlatform refuses 7400, 7450 and 970).
#   make all     build, then check the header and that there is no vector word
CC     = gcc-4.2
SDK    = /Developer/SDKs/MacOSX10.4u.sdk
CFLAGS = -arch ppc -mcpu=G3 -mno-altivec -O2 -Wall -W -isysroot $(SDK) -mmacosx-version-min=10.4

all: sccost check

sccost: sccost.c
	$(CC) $(CFLAGS) -force_cpusubtype_ALL -o $@ sccost.c

check: sccost
	@otool -h sccost | awk 'NR == 4 { if ($$2 != 18 || $$3 != 0) { print "check: cputype/subtype " $$2 "/" $$3 ", want 18/0"; exit 1 } }'
	@n=$$(otool -tv sccost | awk '{print $$2}' | grep -c -E '^(v[a-z]|lvx|stvx|lve|stve|lvs|mfvscr|mtvscr|dst|dss)'); \
	  [ $$n = 0 ] || { echo "check: sccost has $$n vector words"; exit 1; }
	@echo "check: PASS (ppc, subtype ALL; no vector words)"
