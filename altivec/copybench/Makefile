# copybench: built on the G5 (Xcode 3.1), the 10.4u SDK, one binary for the G5 and the Xbox.
SDK    = /Developer/SDKs/MacOSX10.4u.sdk
CC     = gcc-4.2
CFLAGS = -arch ppc -mcpu=G3 -O2 -fno-builtin -Wall -isysroot $(SDK) -mmacosx-version-min=10.4
copybench: copybench.c copykern.s
	$(CC) $(CFLAGS) -c copybench.c -o copybench.o
	as -arch ppc -force_cpusubtype_ALL -o copykern.o copykern.s
	$(CC) $(CFLAGS) -Wl,-syslibroot,$(SDK) -force_cpusubtype_ALL -o $@ copybench.o copykern.o
clean:
	rm -f copybench copybench.o copykern.o
