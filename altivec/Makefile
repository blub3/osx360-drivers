# Builds avtest on the G5 (Mac OS X 10.5, Xcode 3.1) for Mac OS X 10.4, PowerPC.
#
#   make clean all     build from clean and run the build checks
#
# The header's CPU subtype must be ALL: the console's kernel refuses a program
# with subtype 7400, 7450 or 970 (LOG.md). -force_cpusubtype_ALL makes the
# assembler accept the AltiVec mnemonics of harness.s and keeps the subtype.
# -mcpu=750: the compiler emits no AltiVec instruction for the C code.

CC      = gcc-4.0
SDK     = /Developer/SDKs/MacOSX10.4u.sdk
B       = build
TARGET  = -arch ppc -isysroot $(SDK) -mmacosx-version-min=10.4
CFLAGS  = $(TARGET) -mcpu=750 -O1 -Wall -W -force_cpusubtype_ALL
LDFLAGS = $(TARGET) -force_cpusubtype_ALL -static-libgcc

all: $(B)/avtest check

$(B)/gen: src/gen.c
	mkdir -p $(B)
	$(CC) -O1 -Wall -W -o $@ src/gen.c

$(B)/forms.inc: $(B)/gen instructions.tsv
	$(B)/gen instructions.tsv $(B)

# AV-5 (host part): AV-4's emulator, built as emu/Makefile builds it for the
# kernel (gcc-4.2 -mkernel: no library call, no vector or floating point).
$(B)/av_emu.o: emu/av_emu.c emu/av_emu.h
	mkdir -p $(B)
	gcc-4.2 -arch ppc -O2 -Wall -W -Werror -mkernel -c -o $@ emu/av_emu.c

$(B)/avtest: src/avtest.c src/harness.s $(B)/forms.inc $(B)/av_emu.o
	$(CC) $(CFLAGS) -I$(B) -Iemu -c -o $(B)/avtest.o src/avtest.c
	$(CC) $(CFLAGS) -c -o $(B)/harness.o src/harness.s
	$(CC) $(CFLAGS) -c -o $(B)/stubs.o $(B)/stubs.s
	$(CC) $(LDFLAGS) -o $@ $(B)/avtest.o $(B)/harness.o $(B)/stubs.o $(B)/av_emu.o

check: $(B)/avtest
	sh tools/check-build.sh $(B)

clean:
	rm -rf $(B)

.PHONY: all check clean
