/* q3-native-load.c (gpu, 2026-12-29): the G5's check of a built native Quake 3 module: dlopen the Mach-O file, then dlsym
   the four entry names ("dllEntry", "vmMain", "_dllEntry", "_vmMain"); prints found or missing for each. Nothing in the
   module is called. Exit 0 only if the file opens and all four are found. */
#include <dlfcn.h>
#include <stdio.h>

int main(int argc, char **argv) {
  static const char *names[4] = {"dllEntry", "vmMain", "_dllEntry", "_vmMain"};
  void *h;
  int i, found = 0;
  if (argc != 2) { fprintf(stderr, "usage: q3-native-load <module>\n"); return 2; }
  h = dlopen(argv[1], RTLD_LAZY);
  if (h == NULL) { printf("dlopen failed: %s\n", dlerror()); return 1; }
  for (i = 0; i < 4; i++) {
    const int ok = dlsym(h, names[i]) != NULL;
    printf("%s %s\n", names[i], ok ? "found" : "missing");
    found += ok;
  }
  dlclose(h);
  return found == 4 ? 0 : 1;
}
