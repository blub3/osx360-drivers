//
// AVCensus: the AV-3 census as a kext, loaded by hand only, in a sitting with
// the owner at the console, one processor. DESIGN.md has the design, every
// source and every way it could take the kernel down.
//
// It runs once in start(), over the range of words its plist names, so that
// one load is one group of build/groups.txt and a stop names its group (the
// lead, 2026-12-06 12:59; LOG.md): AVCensusFirst, AVCensusCount (0 = a dry
// load: the address checks only, nothing armed), AVCensusPhaseB (0: phase A,
// does each word trap in supervisor mode?; 1: phase A again, then phase B,
// results on fixed inputs, if lvx, stvx, mtvscr and mfvscr ran) and
// AVCensusGroup (for the log). Results: the properties CensusA, CensusB,
// CensusState, CensusFirst, CensusCount, CensusPhase of this service
// (ioreg -l -w0 -r -c AVCensus), and a summary in the system log.
// tools/census-decode.py merges the loads and compares them with the G5 twin.
//
// No new kernel symbol import: the address of perfTrapHook and of the code in
// trap() that calls it come from the plist (AVCensusHook, AVCensusTrapCode,
// made by tools/g5-census.sh from nm/otool of Tiger's kernel), and are
// checked here before anything runs.
//
#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>
#include <libkern/c++/OSNumber.h>

extern "C" {
#include "census.h"
boolean_t ml_set_interrupts_enabled(boolean_t enable);
}

#define kTrapSuccess  0   // KERN_SUCCESS
#define kTrapFailure  5   // KERN_FAILURE
#define kMSRVec       0x02000000u
#define kMSRPr        0x00004000u

// struct savearea (osfmk/ppc/savearea.h, xnu-792.24.17): 64-bit fields, low word at +4.
#define kSaveSRR0Low  0x184
#define kSaveSRR1Low  0x18C
#define kSaveExc      0x1B8

static volatile UInt32 *sHookPtr;          // &perfTrapHook
static volatile UInt32  sTarget;           // address of the probed word, 0 when not armed
static volatile UInt32  sTrapped, sTrapNo, sSRR1;
static boolean_t        sInts;
static struct cs_result sResult;

//
// The trap hook: trap() calls it first (trap.c:138-139). It takes only a trap
// of the probed word in supervisor mode, and only once; everything else goes
// on as without the hook.
//
extern "C" int cs_hook(int trapno, void *ssp, unsigned int dsisr, unsigned int dar)
{
  volatile UInt8 *s = (volatile UInt8 *) ssp;
  UInt32 srr0 = *(volatile UInt32 *) (s + kSaveSRR0Low);
  UInt32 srr1 = *(volatile UInt32 *) (s + kSaveSRR1Low);
  UInt32 exc  = *(volatile UInt32 *) (s + kSaveExc);

  (void) dsisr;
  (void) dar;
  if ((sTarget == 0) || (srr0 != sTarget) || (srr1 & kMSRPr) || (exc != (UInt32) trapno)) {
    return kTrapFailure;
  }
  sTrapped = 1;
  sTrapNo  = (UInt32) trapno;
  sSRR1    = srr1;
  sTarget  = 0;
  *(volatile UInt32 *) (s + kSaveSRR0Low) = srr0 + 4;   // on to the stub's blr
  return kTrapSuccess;
}

extern "C" void cs_arm(const unsigned int *word)
{
  sInts    = ml_set_interrupts_enabled(false);
  sTrapped = 0;
  sTrapNo  = 0;
  sSRR1    = 0;
  sTarget  = (UInt32) word;
  __asm__ volatile ("sync" ::: "memory");
  *sHookPtr = (UInt32) &cs_hook;
  __asm__ volatile ("sync; isync" ::: "memory");
}

extern "C" int cs_disarm(unsigned int *trapno, unsigned int *srr1)
{
  UInt32 msr;

  *sHookPtr = 0;
  sTarget   = 0;
  __asm__ volatile ("sync; isync" ::: "memory");
  __asm__ volatile ("mfmsr %0" : "=r" (msr));
  msr &= ~kMSRVec;
  __asm__ volatile ("mtmsr %0; isync" :: "r" (msr) : "memory");
  ml_set_interrupts_enabled(sInts);
  *trapno = sTrapNo;
  *srr1   = sSRR1;
  return sTrapped ? 1 : 0;
}

class AVCensus : public IOService {
  OSDeclareDefaultStructors(AVCensus);
  typedef IOService super;

public:
  virtual bool start(IOService *provider);

private:
  bool refuse(const char *why);
};

OSDefineMetaClassAndStructors(AVCensus, IOService);

bool AVCensus::refuse(const char *why)
{
  setProperty("CensusState", why);
  IOLog("AVCensus: not run: %s\n", why);
  return true;
}

bool AVCensus::start(IOService *provider)
{
  OSNumber *hookNum, *codeNum, *firstNum, *countNum, *phaseNum, *groupNum;
  UInt32   hook, code, ha, lo, first, count, phaseB, group;
  int      res;

  if (!super::start(provider)) {
    return false;
  }

  hookNum = OSDynamicCast(OSNumber, getProperty("AVCensusHook"));
  codeNum = OSDynamicCast(OSNumber, getProperty("AVCensusTrapCode"));
  if ((hookNum == NULL) || (codeNum == NULL)) {
    return refuse("AVCensusHook or AVCensusTrapCode missing");
  }
  hook = hookNum->unsigned32BitValue();
  code = codeNum->unsigned32BitValue();

  firstNum = OSDynamicCast(OSNumber, getProperty("AVCensusFirst"));
  countNum = OSDynamicCast(OSNumber, getProperty("AVCensusCount"));
  phaseNum = OSDynamicCast(OSNumber, getProperty("AVCensusPhaseB"));
  groupNum = OSDynamicCast(OSNumber, getProperty("AVCensusGroup"));
  if ((firstNum == NULL) || (countNum == NULL) || (phaseNum == NULL) || (groupNum == NULL)) {
    return refuse("AVCensusFirst, AVCensusCount, AVCensusPhaseB or AVCensusGroup missing");
  }
  first  = firstNum->unsigned32BitValue();
  count  = countNum->unsigned32BitValue();
  phaseB = phaseNum->unsigned32BitValue();
  group  = groupNum->unsigned32BitValue();
  if ((first > CS_NWORDS) || (count > CS_NWORDS - first) || (phaseB > 1)) {
    return refuse("range or phase out of bounds");
  }
  setProperty("CensusFirst", first, 32);
  setProperty("CensusCount", count, 32);
  setProperty("CensusPhase", phaseB ? "B" : "A");
  if ((hook == 0) || (code == 0) || (hook & 3) || (code & 3) || (hook >= 0x01000000) || (code >= 0x01000000)) {
    return refuse("hook or trap code address out of range");
  }

  // trap() must load the hook from this address: lis r2,ha16(hook); lwz r12,lo16(hook)(r2).
  ha = ((hook + 0x8000) >> 16) & 0xFFFF;
  lo = hook & 0xFFFF;
  if ((((volatile UInt32 *) code)[0] != (0x3C400000u | ha)) || (((volatile UInt32 *) code)[1] != (0x81820000u | lo))) {
    return refuse("trap() does not load the hook from AVCensusHook");
  }
  if (*(volatile UInt32 *) hook != 0) {
    return refuse("perfTrapHook is in use");
  }
  if (count == 0) {
    setProperty("CensusState", "ready, nothing run (count 0)");
    IOLog("AVCensus: group %lu: ready, hook at 0x%08lx, nothing run (count 0)\n",
          (unsigned long) group, (unsigned long) hook);
    return true;
  }
  sHookPtr = (volatile UInt32 *) hook;

  setProperty("CensusState", "running");
  IOLog("AVCensus: group %lu: start, hook at 0x%08lx, phase %s, words %lu to %lu\n", (unsigned long) group,
        (unsigned long) hook, phaseB ? "A and B" : "A", (unsigned long) first, (unsigned long) (first + count - 1));
  res = cs_run(&sResult, (int) first, (int) count, (int) phaseB);

  setProperty("CensusA", sResult.a, sizeof (sResult.a));
  setProperty("CensusB", sResult.b, sizeof (sResult.b));
  setProperty("CensusState", (res == 0) ? "done" : (res == -1) ? "done, phase B not possible" : "not run: range");
  IOLog("AVCensus: group %lu: phase A ran %u trapped %u vecoff %u; phase B %s, %u records\n", (unsigned long) group,
        sResult.ran, sResult.trapped, sResult.vecoff, sResult.b_run ? "run" : "not run", sResult.b_done);
  for (int i = 0; i < CS_NWORDS; i++) {
    if (sResult.a[i].outcome == CS_TRAP) {
      IOLog("AVCensus: trap %s 0x%08x trapno 0x%x srr1 0x%08x\n", cs_words[i].name,
            sResult.a[i].word, sResult.a[i].trapno, sResult.a[i].srr1);
    }
  }
  return true;
}
