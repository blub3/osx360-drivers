// A stand-in for the kernel classes XenosAccel uses, for test-client.cpp only: reference counts, attach, start,
// stop, terminate and properties, single-threaded. Termination runs at once, or with `later` set (as the kernel
// does it) when the test says so.
#ifndef fakekit_h
#define fakekit_h
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <map>
#include <set>
#include <string>

typedef uint32_t UInt32; typedef int32_t SInt32; typedef int16_t SInt16; typedef unsigned char UInt8;
typedef int IOReturn; typedef UInt32 IOOptionBits, IOItemCount;
typedef struct task *task_t;
enum { kIOReturnSuccess = 0, kIOReturnError = (int)0xe00002bc, kIOReturnNoMemory = (int)0xe00002bd,
       kIOReturnBadArgument = (int)0xe00002c2, kIOReturnExclusiveAccess = (int)0xe00002c5,
       kIOReturnUnsupported = (int)0xe00002c7, kIOReturnBusy = (int)0xe00002d5, kIOReturnNotReady = (int)0xe00002d8,
       kIOReturnNotPermitted = (int)0xe00002e2, kIOReturnNoSpace = (int)0xe00002db };

extern int live;                      // objects not freed
struct IOService;
extern bool later;
extern std::set<IOService *> waiting;  // inactive, not stopped yet
extern int failAttach, failStart, failInit, failNew, failLock;
extern std::string kernelLog;
extern task_t currentTask;
static inline task_t current_task() { return currentTask; }
void IOLog(const char *format, ...) __attribute__((format(printf, 1, 2)));
#define bzero(p, n) memset(p, 0, n)

struct OSObject {
  int references;
  OSObject() : references(1) { live++; }
  virtual ~OSObject() { live--; }
  void *operator new(size_t n) noexcept { return failNew ? 0 : calloc(1, n); }
  void operator delete(void *p) { ::free(p); }
  void retain() { references++; }
  void release() { if (references <= 0) { printf("FAIL released too often\n"); abort(); } if (--references == 0) free(); }
  virtual void free() { delete this; }
};
#define OSDeclareDefaultStructors(c)
#define OSDefineMetaClassAndStructors(c, s)
#define OSDynamicCast(c, p) dynamic_cast<c *>(p)

struct OSBoolean : OSObject {};
extern OSBoolean *kOSBooleanTrue;
struct OSString : OSObject {
  std::string text;
  static OSString *withCString(const char *s) { OSString *o = new OSString; o->text = s; return o; }
  bool isEqualTo(const char *s) { return text == s; }
};
struct OSNumber : OSObject { UInt32 value = 0; UInt32 unsigned32BitValue() { return value; } };
struct OSDictionary : OSObject {
  std::map<std::string, OSObject *> all;
  static OSDictionary *withCapacity(unsigned) { return new OSDictionary; }
  bool setObject(const char *k, OSObject *o) { o->retain(); all[k] = o; return true; }
  void free() { for (auto &e : all) e.second->release(); OSObject::free(); }
};
struct IOMemoryDescriptor : OSObject {};
struct IONotifier : OSObject { void remove() { release(); } };
struct IOUserClient;
typedef const void *FakePlane;
extern FakePlane gIOServicePlane, gIOMatchedNotification;

struct IOService : OSObject {
  std::map<std::string, OSObject *> properties;
  std::set<IOService *> clients;
  IOService *provider;
  bool inactive;
  OSObject *getProperty(const char *k) { auto i = properties.find(k); return i == properties.end() ? 0 : i->second; }
  bool put(const char *k, OSObject *o) { removeProperty(k); properties[k] = o; return true; }
  bool setProperty(const char *k, OSObject *o) { o->retain(); return put(k, o); }
  bool setProperty(const char *k, const char *v) { return put(k, OSString::withCString(v)); }
  bool setProperty(const char *k, void *, unsigned) { return put(k, new OSNumber); }
  bool setProperty(const char *k, unsigned long long v, unsigned) { OSNumber *n = new OSNumber; n->value = (UInt32)v; return put(k, n); }
  void removeProperty(const char *k) { auto i = properties.find(k); if (i != properties.end()) { i->second->release(); properties.erase(i); } }
  virtual bool start(IOService *) { return !failStart; }
  virtual void stop(IOService *) {}
  void free() { for (auto &e : properties) e.second->release(); OSObject::free(); }
  bool attach(IOService *p) { if (failAttach) return false; provider = p; p->retain(); retain(); p->clients.insert(this); return true; }
  void detach(IOService *p) { if (provider != p) return; p->clients.erase(this); provider = 0; release(); p->release(); }
  bool terminate() {
    if (inactive) return true;
    inactive = true;
    if (later) { retain(); waiting.insert(this); return true; }
    end();
    return true;
  }
  void end() {
    while (!clients.empty()) { IOService *c = *clients.begin(); c->inactive = true; waiting.erase(c) ? c->release() : (void)0; c->end(); if (clients.count(c)) abort(); }
    IOService *p = provider;
    if (p) { retain(); stop(p); detach(p); release(); }
  }
  bool isInactive() const { return inactive; }
  bool getPath(char *b, int *n, FakePlane) { strcpy(b, "IOService:/fake"); *n = (int)strlen(b); return true; }
  const char *getName() { return "fake"; }
  static OSDictionary *serviceMatching(const char *) { return OSDictionary::withCapacity(1); }
  IONotifier *addNotification(FakePlane, OSDictionary *m, bool (*f)(void *, void *, IOService *), void *target);
  virtual IOReturn newUserClient(task_t, void *, UInt32, OSDictionary *, IOUserClient **) { return kIOReturnUnsupported; }
};
extern IOService *framebuffer;
struct IOAccelerator : IOService {};

typedef IOReturn (IOService::*IOMethod)(void *, void *, void *, void *, void *, void *);
enum { kIOUCScalarIScalarO = 0, kIOUCScalarIStructO = 2, kIOUCScalarIStructI = 4 };
extern int failMalloc;
static inline void *IOMalloc(size_t n) { if (failMalloc) return 0; live++; void *p = malloc(n); memset(p, 1, n); return p; }
static inline void IOFree(void *p, size_t) { live--; free(p); }
#define bcopy(a, b, n) memmove(b, a, n)
struct IOExternalMethod { IOService *object; IOMethod func; UInt32 flags, count0, count1; };
struct IOUserClient : IOService {
  virtual bool initWithTask(task_t, void *, UInt32, OSDictionary *) { return !failInit; }
  virtual IOReturn clientClose() { return kIOReturnUnsupported; }
  virtual IOExternalMethod *getTargetAndMethodForIndex(IOService **, UInt32) { return 0; }
  virtual IOReturn clientMemoryForType(UInt32, IOOptionBits *, IOMemoryDescriptor **) { return kIOReturnUnsupported; }
};

extern int held;
struct IOLock {};
static inline IOLock *IOLockAlloc() { if (failLock) return 0; live++; return new IOLock; }
static inline void IOLockFree(IOLock *l) { live--; delete l; }
static inline void IOLockLock(IOLock *l) { if (!l || held++) { printf("FAIL lock\n"); abort(); } }
static inline void IOLockUnlock(IOLock *l) { if (!l || --held) { printf("FAIL unlock\n"); abort(); } }
#endif
