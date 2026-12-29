/* q3-native-entry.c (gpu, 2026-12-29; docs/gpu-q3-native-modules-plan.md): the second spelling of a native Quake 3
   module's two entries. id's Sys_LoadDll (code/macosx/macosx_sys.m) asks dlsym for "_dllEntry" and "_vmMain"; Tiger's dyld
   (dyld-46.16 dlsym) adds the underscore itself, so it finds only C functions named _dllEntry and _vmMain. These only call
   id's dllEntry and vmMain, so either spelling works. Linked into each bundle beside id's sources; ours, not id's. */
void dllEntry(int (*syscallptr)(int arg, ...));
int vmMain(int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8,
           int arg9, int arg10, int arg11);

void _dllEntry(int (*syscallptr)(int arg, ...)) { dllEntry(syscallptr); }

int _vmMain(int command, int arg0, int arg1, int arg2, int arg3, int arg4, int arg5, int arg6, int arg7, int arg8,
            int arg9, int arg10, int arg11) {
  return vmMain(command, arg0, arg1, arg2, arg3, arg4, arg5, arg6, arg7, arg8, arg9, arg10, arg11);
}
