/* linebuf: stdout and stderr line-buffered from the start (DYLD_INSERT_LIBRARIES), so a program killed later keeps every line
   it wrote to a file (Quake 3 under q3.sh, 2026-12-14). */
#include <stdio.h>
__attribute__((constructor)) static void linebuf(void) { setvbuf(stdout, NULL, _IOLBF, 0); setvbuf(stderr, NULL, _IONBF, 0); }
