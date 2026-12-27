# copybench: built on the G5 (Xcode 3.1), the 10.4u SDK, one binary for the G5 and the Xbox.
SDK    = /Developer/SDKs/MacOSX10.4u.sdk
CC     = gcc-4.2
CFLAGS = -arch ppc -mcpu=G3 -O2 -fno-builtin -Wall -isysroot $(SDK) -mmacosx-version-min=10.4
copybench: copybench.c copykern.s fastcopy.c fastcopy.h fastcopy-ppc.s
	$(CC) $(CFLAGS) -c copybench.c -o copybench.o
	$(CC) $(CFLAGS) -c fastcopy.c -o fastcopy.o
	as -arch ppc -force_cpusubtype_ALL -o fastcopy-ppc.o fastcopy-ppc.s
	as -arch ppc -force_cpusubtype_ALL -o copykern.o copykern.s
	$(CC) $(CFLAGS) -Wl,-syslibroot,$(SDK) -force_cpusubtype_ALL -o $@ copybench.o copykern.o fastcopy.o fastcopy-ppc.o
clean:
	rm -f copybench *.o
