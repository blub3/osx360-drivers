/*
 * ssidle: keeps Tiger's screen saver from starting by resetting the HID idle time (platform, 2026-12-08).
 * On the rfsen boot of 2026-12-08 04:50:56 loginwindow started ScreenSaverEngine 20 min after login although
 * both ByHost screensaver files say idleTime 0 (it reads neither; the Xbox has no en0), and relaunched it within
 * a second of every kill. This resets the idle time instead, every INTERVAL seconds:
 *   ua     UpdateSystemActivity(UsrActivity), Apple's documented call for video players (no event is posted)
 *   mouse  one mouse-moved event at the pointer's current place (CGPostMouseEvent; the pointer does not move)
 * Each round prints the Xbox's time and IOHIDSystem's HIDIdleTime in ms before and after, so the record shows
 * whether the reset took. Run on the Xbox as the console user over SSH.
 *
 *   ssidle MINUTES [ua|mouse] [INTERVAL]      defaults: ua, 30 s
 *
 * Build on the G5 against the 10.4 SDK (a Leopard-linked build dies with SIGBUS on Tiger; a ppc7400 one is "Bad CPU type"):
 *   MACOSX_DEPLOYMENT_TARGET=10.4 gcc -O1 -arch ppc -mcpu=G3 -force_cpusubtype_ALL -isysroot /Developer/SDKs/MacOSX10.4u.sdk \
 *     -mmacosx-version-min=10.4 -o ssidle ssidle.c -framework ApplicationServices -framework IOKit -framework CoreServices
 * UpdateSystemActivity acts at most once in a few seconds (a call 3 s after one did not reset): keep INTERVAL at 30.
 */
#include <ApplicationServices/ApplicationServices.h>
#include <CoreServices/CoreServices.h>
#include <IOKit/IOKitLib.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static long long idle_ms(void)
{
    io_service_t s = IOServiceGetMatchingService(kIOMasterPortDefault, IOServiceMatching("IOHIDSystem"));
    CFTypeRef v;
    long long ns = -1;

    if (!s)
        return -1;
    v = IORegistryEntryCreateCFProperty(s, CFSTR("HIDIdleTime"), kCFAllocatorDefault, 0);
    if (v) {
        if (CFGetTypeID(v) == CFNumberGetTypeID())
            CFNumberGetValue((CFNumberRef) v, kCFNumberSInt64Type, &ns);
        else if (CFGetTypeID(v) == CFDataGetTypeID() && CFDataGetLength((CFDataRef) v) == 8)
            memcpy(&ns, CFDataGetBytePtr((CFDataRef) v), 8);
        CFRelease(v);
    }
    IOObjectRelease(s);
    return ns < 0 ? -1 : ns / 1000000;
}

int main(int argc, char **argv)
{
    int minutes = (argc > 1) ? atoi(argv[1]) : 0;
    int mouse = (argc > 2 && strcmp(argv[2], "mouse") == 0);
    int every = (argc > 3) ? atoi(argv[3]) : 30;
    time_t end;

    if (minutes < 1 || every < 1 || (argc > 2 && !mouse && strcmp(argv[2], "ua") != 0)) {
        fprintf(stderr, "usage: ssidle MINUTES [ua|mouse] [INTERVAL]\n");
        return 2;
    }
    setvbuf(stdout, 0, _IOLBF, 0);
    end = time(0) + minutes * 60;
    printf("ssidle: %s every %d s for %d min\n", mouse ? "mouse" : "ua", every, minutes);
    while (time(0) < end) {
        time_t now = time(0);
        struct tm *t = localtime(&now);
        long long before = idle_ms(), after;
        int rc;

        if (mouse) {
            CGEventRef e = CGEventCreate(NULL);
            CGPoint p = e ? CGEventGetLocation(e) : CGPointMake(0, 0);
            if (e)
                CFRelease(e);
            rc = CGPostMouseEvent(p, true, 1, false);
        } else
            rc = UpdateSystemActivity(UsrActivity);
        usleep(200000);
        after = idle_ms();
        printf("%02d:%02d:%02d %s rc=%d idle_ms %lld -> %lld\n", t->tm_hour, t->tm_min, t->tm_sec,
               mouse ? "mouse" : "ua", rc, before, after);
        sleep(every);
    }
    printf("ssidle: end\n");
    return 0;
}
