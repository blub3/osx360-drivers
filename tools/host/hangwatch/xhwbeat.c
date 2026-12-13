/*
 * xhwbeat: the user heartbeat for XenonPlatform's hang watch (0.0.5d13, key XenonHangWatch; platform,
 * 2026-12-08). Once a second it sets XenonPE's property XenonHangWatchBeat to 1, 2, 3, ... When user
 * processes stop, the number stops, and the hang watch writes its record after about 11 s. On SIGINT,
 * SIGTERM or the end it sets 0, which disarms the watch, so stopping xhwbeat is no false alarm.
 *
 *   xhwbeat MINUTES        as root on the Xbox; prints one line a minute
 *   xhwbeat test           sets XenonHangWatchTest once and prints XenonHangWatchLastTest
 *   xhwbeat observe        d19: arms the observer (XenonHangWatchObserve) once, then prints
 *                          XenonHangWatchObserver and XenonHangWatchObserverWords twice, 2 s apart
 *   xhwbeat show           d19: prints the observer's two properties once (no arm)
 *   xhwbeat locktest VALUE d21: test (C): sets XenonHangWatchLockTest to VALUE (hex or decimal; xenon_hw.h:
 *                          bits 0-7 the PIRs, 8-15 the flags, 16-23 log2 of the takes; 0 stops a running
 *                          test), then prints XenonHangWatchLockTestState
 *   xhwbeat lt             d21: prints XenonHangWatchLockTestState once
 *   xhwbeat parts [VALUE]  d23: sets XenonHangWatchLockMarksParts to VALUE (0 to 15; d24: to 63; XenonPE refuses it
 *                          while a second processor runs Tiger), then prints XenonHangWatchLockMarksState: the value,
 *                          the last set's result and the 16 words read back (4 places x li, tlbsync, two stores;
 *                          d24: 25, with each place's wait loop entry and word after the take, and the group lock's)
 *   xhwbeat devirq [N | show | read]
 *                          d25 (I1): N moves the device interrupts to PIR N (0: back to thread 0; XenonPE refuses
 *                          any other N than its key XenonDeviceInterruptMove), then prints XenonDeviceInterruptState;
 *                          exit 0 only if moved there. show (the default) only prints the state; read prints it with
 *                          the 16 bridge words read back from the hardware (a separate request: no source reads them)
 *
 * Build on the G5 against the 10.4 SDK (a Leopard-linked build dies on Tiger):
 *   MACOSX_DEPLOYMENT_TARGET=10.4 gcc -O1 -arch ppc -mcpu=G3 -force_cpusubtype_ALL -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *     -mmacosx-version-min=10.4 -o xhwbeat xhwbeat.c -framework IOKit -framework CoreFoundation
 */
#include <CoreFoundation/CoreFoundation.h>
#include <IOKit/IOKitLib.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stop;
static void on_signal(int s) { (void) s; stop = 1; }

static kern_return_t set_number(io_service_t pe, const char *key, unsigned int v)
{
    CFStringRef k = CFStringCreateWithCString(NULL, key, kCFStringEncodingASCII);
    CFNumberRef n = CFNumberCreate(NULL, kCFNumberIntType, &v);
    kern_return_t kr = IORegistryEntrySetCFProperty(pe, k, n);
    CFRelease(n);
    CFRelease(k);
    return kr;
}

/* XenonPE is the platform expert and is never registered ("!registered, !matched" in ioreg), so
   IOServiceGetMatchingService does not find it (seen on the Xbox, 2026-12-08 17:41). Take it by its
   path, IOService:/Xenon/XenonPE, and else walk the service plane for an object of class XenonPE. */
static io_registry_entry_t find_pe(void)
{
    io_registry_entry_t e = IORegistryEntryFromPath(kIOMasterPortDefault, "IOService:/Xenon/XenonPE");
    io_iterator_t it;
    if (e != 0 && IOObjectConformsTo(e, "XenonPE")) return e;
    if (e != 0) IOObjectRelease(e);
    if (IORegistryEntryCreateIterator(IORegistryGetRootEntry(kIOMasterPortDefault), kIOServicePlane,
                                      kIORegistryIterateRecursively, &it) != KERN_SUCCESS) return 0;
    while ((e = IOIteratorNext(it)) != 0) {
        if (IOObjectConformsTo(e, "XenonPE")) break;
        IOObjectRelease(e);
    }
    IOObjectRelease(it);
    return e;
}

int main(int argc, char **argv)
{
    io_service_t pe = find_pe();
    unsigned int beat = 0;
    time_t end;

    if (pe == 0 || argc < 2) {
        fprintf(stderr, pe ? "usage: xhwbeat MINUTES | test | observe | show | locktest VALUE | lt | parts [VALUE] | devirq [N | show | read]\n" : "xhwbeat: no XenonPE\n");
        return 2;
    }
    if (strcmp(argv[1], "devirq") == 0) {   /* d25 (I1) */
        CFMutableDictionaryRef all = NULL;
        CFTypeRef t = NULL;
        char buf[1024], want_text[48], *end = NULL;
        const char *mode = (argc >= 3) ? argv[2] : "show";
        unsigned long want = 0;
        kern_return_t kr;
        int move = 0, ok = 0;

        if (strcmp(mode, "show") == 0) {
            kr = set_number(pe, "XenonDeviceInterruptShow", 1);
        } else if (strcmp(mode, "read") == 0) {
            kr = set_number(pe, "XenonDeviceInterruptRead", 1);
        } else {
            want = strtoul(mode, &end, 0);
            if (end == mode || *end != 0 || want > 5) {
                fprintf(stderr, "usage: xhwbeat devirq [N | show | read], N from 0 to 5\n");
                return 2;
            }
            move = 1;
            kr = set_number(pe, "XenonDeviceInterruptPIR", (unsigned int) want);
        }
        printf("%ld xhwbeat devirq %s: set 0x%x\n", (long) time(NULL), mode, kr);
        if (IORegistryEntryCreateCFProperties(pe, &all, NULL, 0) == KERN_SUCCESS && all != NULL) {
            t = CFDictionaryGetValue(all, CFSTR("XenonDeviceInterruptState"));
        }
        if (t != NULL && CFGetTypeID(t) == CFStringGetTypeID() &&
            CFStringGetCString((CFStringRef) t, buf, sizeof(buf), kCFStringEncodingASCII)) {
            printf("%s", buf);
            snprintf(want_text, sizeof(want_text), "devirq: device PIR %lu;", want);
            ok = (kr == KERN_SUCCESS) && (!move || (strncmp(buf, want_text, strlen(want_text)) == 0 &&
                                                    strstr(buf, "; last: moved") != NULL));
        } else {
            printf("XenonDeviceInterruptState: none (no hang watch, or no XenonPlatform 0.0.5d25)\n");
        }
        if (all != NULL) CFRelease(all);
        return ok ? 0 : 1;
    }
    if (strcmp(argv[1], "parts") == 0) {   /* d23 */
        CFMutableDictionaryRef all = NULL;
        CFTypeRef t = NULL;
        char buf[1024];
        if (argc >= 3) {
            printf("xhwbeat parts %lu: set 0x%x\n", strtoul(argv[2], NULL, 0),
                   set_number(pe, "XenonHangWatchLockMarksParts", (unsigned int) strtoul(argv[2], NULL, 0)));
        }
        if (IORegistryEntryCreateCFProperties(pe, &all, NULL, 0) == KERN_SUCCESS && all != NULL) {
            t = CFDictionaryGetValue(all, CFSTR("XenonHangWatchLockMarksState"));
        }
        if (t != NULL && CFGetTypeID(t) == CFStringGetTypeID() &&
            CFStringGetCString((CFStringRef) t, buf, sizeof(buf), kCFStringEncodingASCII)) {
            printf("%ld XenonHangWatchLockMarksState: %s\n", (long) time(NULL), buf);
        } else {
            printf("%ld XenonHangWatchLockMarksState: none\n", (long) time(NULL));
        }
        if (all != NULL) CFRelease(all);
        return 0;
    }
    if (strcmp(argv[1], "locktest") == 0 || strcmp(argv[1], "lt") == 0) {   /* d21 */
        CFTypeRef t;
        char buf[1024];
        if (argv[1][1] == 'o') {
            if (argc < 3) {
                fprintf(stderr, "usage: xhwbeat locktest VALUE\n");
                return 2;
            }
            printf("xhwbeat locktest 0x%lx: set 0x%x\n", strtoul(argv[2], NULL, 0),
                   set_number(pe, "XenonHangWatchLockTest", (unsigned int) strtoul(argv[2], NULL, 0)));
        }
        /* All properties, not one: only a read of the whole entry runs XenonPE's publish (serializeProperties),
           so a single property would be the value of the last such read (seen with "observe" in T7). */
        {
            CFMutableDictionaryRef all = NULL;
            t = NULL;
            if (IORegistryEntryCreateCFProperties(pe, &all, NULL, 0) == KERN_SUCCESS && all != NULL) {
                t = CFDictionaryGetValue(all, CFSTR("XenonHangWatchLockTestState"));
            }
            if (t != NULL && CFGetTypeID(t) == CFStringGetTypeID() &&
                CFStringGetCString((CFStringRef) t, buf, sizeof(buf), kCFStringEncodingASCII)) {
                printf("%ld XenonHangWatchLockTestState: %s\n", (long) time(NULL), buf);
            } else {
                printf("%ld XenonHangWatchLockTestState: none\n", (long) time(NULL));
            }
            if (all != NULL) CFRelease(all);
        }
        return 0;
    }
    if (strcmp(argv[1], "observe") == 0 || strcmp(argv[1], "show") == 0) {
        static const char *keys[2] = { "XenonHangWatchObserver", "XenonHangWatchObserverWords" };
        int round, k, rounds = (strcmp(argv[1], "observe") == 0) ? 2 : 1;
        if (rounds == 2) {
            printf("xhwbeat observe: set 0x%x\n", set_number(pe, "XenonHangWatchObserve", 1));
        }
        for (round = 0; round < rounds; round++) {
            if (rounds == 2) sleep(2);
            for (k = 0; k < 2; k++) {
                CFStringRef key = CFStringCreateWithCString(NULL, keys[k], kCFStringEncodingASCII);
                CFTypeRef t = IORegistryEntryCreateCFProperty(pe, key, NULL, 0);
                char buf[1024];
                if (t != NULL && CFGetTypeID(t) == CFStringGetTypeID() &&
                    CFStringGetCString((CFStringRef) t, buf, sizeof(buf), kCFStringEncodingASCII)) {
                    printf("%ld %s: %s\n", (long) time(NULL), keys[k], buf);
                } else {
                    printf("%ld %s: none\n", (long) time(NULL), keys[k]);
                }
                if (t != NULL) CFRelease(t);
                CFRelease(key);
            }
        }
        return 0;
    }
    if (strcmp(argv[1], "test") == 0) {
        kern_return_t kr = set_number(pe, "XenonHangWatchTest", 1);
        CFStringRef t = IORegistryEntryCreateCFProperty(pe, CFSTR("XenonHangWatchLastTest"), NULL, 0);
        char buf[4096];
        printf("xhwbeat test: set 0x%x\n", kr);
        if (t != NULL && CFGetTypeID(t) == CFStringGetTypeID() &&
            CFStringGetCString(t, buf, sizeof(buf), kCFStringEncodingASCII)) {
            printf("%s", buf);
        } else {
            printf("xhwbeat test: no XenonHangWatchLastTest\n");
        }
        return kr == KERN_SUCCESS ? 0 : 1;
    }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    setvbuf(stdout, NULL, _IOLBF, 0);
    end = time(NULL) + 60 * atoi(argv[1]);
    while (!stop && time(NULL) < end) {
        kern_return_t kr = set_number(pe, "XenonHangWatchBeat", ++beat);
        if (kr != KERN_SUCCESS || beat % 60 == 1) {
            printf("%ld beat %u set 0x%x\n", (long) time(NULL), beat, kr);
        }
        sleep(1);
    }
    printf("xhwbeat: disarm 0x%x after %u beats\n", set_number(pe, "XenonHangWatchBeat", 0), beat);
    return 0;
}
