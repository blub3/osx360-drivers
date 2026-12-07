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
#include <IOKit/IOPlatformExpert.h>
#include <IOKit/IOLib.h>
#include <libkern/c++/OSNumber.h>

extern "C" {
#include "census.h"
boolean_t ml_set_interrupts_enabled(boolean_t enable);
}

#define kMSRVec       0x02000000u

static boolean_t        sInts;
static struct cs_result sResult;
static struct cs_cost   sCost;

//
// The hook itself is census_hook.c (cs_hook): a trap of the armed word goes to
// the earlier hook first (XenonPlatform's, only with AVCensusChain), and the
// census catches what that refuses; every other trap goes to the earlier hook.
// Arm: interrupts off, the census's hook in perfTrapHook. Disarm: the earlier
// word back (0 without a chain, as before), VEC off, interrupts as they were.
//
extern "C" void cs_arm(const unsigned int *word, unsigned int nwords)
{
  sInts = ml_set_interrupts_enabled(false);
  cs_hook_set(word, nwords);                  // the range, then the census's hook in perfTrapHook
  __asm__ volatile ("sync; isync" ::: "memory");
}

extern "C" int cs_disarm(unsigned int *trapno, unsigned int *srr1)
{
  UInt32 msr;
  int    t;

  t = cs_hook_clear(trapno, srr1);            // the earlier word back in perfTrapHook, then the range off
  __asm__ volatile ("sync; isync" ::: "memory");
  __asm__ volatile ("mfmsr %0" : "=r" (msr));
  msr &= ~kMSRVec;
  __asm__ volatile ("mtmsr %0; isync" :: "r" (msr) : "memory");
  ml_set_interrupts_enabled(sInts);
  return t;
}

extern "C" void cs_counts(unsigned int *emulated, unsigned int *caught)
{
  cs_hook_counts(emulated, caught);
}

extern "C" unsigned long long cs_ns(unsigned long long ticks)
{
  // kern/clock.h: the macro takes an AbsoluteTime and calls the uint64_t
  // function. PowerPC: absolute time is the timebase.
  union { uint64_t u; AbsoluteTime a; } t;
  uint64_t ns = 0;
  t.u = ticks;
  absolutetime_to_nanoseconds(t.a, &ns);
  return ns;
}

#ifdef CS_G14
//
// G14 (LOG.md, "G14, VRSAVE in supervisor mode"; only in AVCensus-g14, so
// that the executable of G00 to G13 stays as it was): one VEC state with
// interrupts off for all its steps; each word armed alone as in cs_arm.
//
static struct cs_vr sVR[CS_VR_N];

extern "C" int cs_vr_begin(unsigned int vec)
{
  UInt32 msr;

  sInts = ml_set_interrupts_enabled(false);
  __asm__ volatile ("mfmsr %0" : "=r" (msr));
  msr = vec ? (msr | kMSRVec) : (msr & ~kMSRVec);
  __asm__ volatile ("mtmsr %0; isync" :: "r" (msr) : "memory");
  __asm__ volatile ("mfmsr %0" : "=r" (msr));
  return ((msr & kMSRVec) != 0) == (vec != 0) ? 0 : 1;
}

extern "C" void cs_vr_end(void)
{
  UInt32 msr;

  __asm__ volatile ("mfmsr %0" : "=r" (msr));
  msr &= ~kMSRVec;
  __asm__ volatile ("mtmsr %0; isync" :: "r" (msr) : "memory");
  ml_set_interrupts_enabled(sInts);
}

extern "C" void cs_vr_arm(const unsigned int *word)
{
  cs_hook_set(word, 1);
  __asm__ volatile ("sync; isync" ::: "memory");
}

extern "C" int cs_vr_disarm(unsigned int *trapno, unsigned int *srr1)
{
  int t;

  t = cs_hook_clear(trapno, srr1);
  __asm__ volatile ("sync; isync" ::: "memory");
  return t;
}
#endif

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
  OSNumber *hookNum, *codeNum, *firstNum, *countNum, *phaseNum, *groupNum, *costNum, *fnNum;
  UInt32   hook, code, ha, lo, first, count, phaseB, group, cost, word;
  IOPlatformExpert *pe;
  bool     chain;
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
  costNum  = OSDynamicCast(OSNumber, getProperty("AVCensusCost"));
  chain    = (getProperty("AVCensusChain") == kOSBooleanTrue);
  cost     = (costNum != NULL) ? costNum->unsigned32BitValue() : 0;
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
  // perfTrapHook: 0, or (only with AVCensusChain) XenonPE's AltiVec hook as it
  // publishes it (XenonAltiVecHookFunction, set when its registry entry is read).
  word = *(volatile UInt32 *) hook;
  if (word != 0) {
    if (!chain) {
      return refuse("perfTrapHook is in use");
    }
    pe    = getPlatform();
    fnNum = (pe != NULL) ? OSDynamicCast(OSNumber, pe->getProperty("XenonAltiVecHookFunction")) : NULL;
    if ((fnNum == NULL) || (fnNum->unsigned32BitValue() != word)) {
      return refuse("perfTrapHook is in use, not by XenonPE's XenonAltiVecHookFunction");
    }
  }
  setProperty("CensusChain", (word != 0) ? "chained to XenonPE's hook" : chain ? "key on, no earlier hook" : "off");
  setProperty("CensusPrevHook", word, 32);
#ifdef CS_G14
  if ((group == 14) && (count == 0) && (cost == 0)) {
    // G14: VRSAVE in supervisor mode (bundle g14, this executable only).
    cs_hook_ptr  = (volatile unsigned int *) hook;
    cs_hook_prev = word;
    setProperty("CensusState", "running vrsave");
    IOLog("AVCensus: group 14: start, hook at 0x%08lx, VRSAVE in supervisor mode, VEC off then on\n",
          (unsigned long) hook);
    cs_vr_run(sVR);
    setProperty("CensusVRSave", sVR, sizeof (sVR));
    setProperty("CensusState", "vrsave done");
    IOLog("AVCensus: group 14: vrsave done; VEC off %s, VEC on %s; start values 0x%08x and 0x%08x\n",
          cs_vr_verdict(sVR, 0), cs_vr_verdict(sVR, 1), sVR[0].value, sVR[CS_VR_STEPS].value);
    for (int i = 0; i < CS_VR_N; i++) {
      if ((sVR[i].outcome == CS_TRAP) || (sVR[i].outcome == CS_EMUL)) {
        IOLog("AVCensus: vrsave trap vec %u step %u 0x%08x trapno 0x%x srr1 0x%08x\n", sVR[i].vec,
              sVR[i].step, sVR[i].word, sVR[i].trapno, sVR[i].srr1);
      }
    }
    return true;
  }
#endif
  if ((count == 0) && (cost == 0)) {
    setProperty("CensusState", "ready, nothing run (count 0)");
    IOLog("AVCensus: group %lu: ready, hook at 0x%08lx, nothing run (count 0)\n",
          (unsigned long) group, (unsigned long) hook);
    return true;
  }
  cs_hook_ptr  = (volatile unsigned int *) hook;
  cs_hook_prev = word;

  if (cost != 0) {
    // The cost group (a load of its own: AVCensusCount 0, AVCensusCost n).
    setProperty("CensusState", "running cost");
    IOLog("AVCensus: group %lu: start, hook at 0x%08lx, cost group, n %lu, %u words per window\n",
          (unsigned long) group, (unsigned long) hook, (unsigned long) cost, CS_COST_K);
    res = cs_cost_run(&sCost, cost);
    setProperty("CensusCost", &sCost, sizeof (sCost));
    setProperty("CensusState", (res == 0) ? "cost done" : "cost stopped: a window over 1 ms");
    IOLog("AVCensus: group %lu: cost %s; windows %u and %u, emulated %u and %u, caught %u and %u\n",
          (unsigned long) group, (res == 0) ? "done" : "stopped", sCost.windows[0], sCost.windows[1],
          sCost.emulated[0], sCost.emulated[1], sCost.caught[0], sCost.caught[1]);
    return true;
  }

  setProperty("CensusState", "running");
  IOLog("AVCensus: group %lu: start, hook at 0x%08lx, phase %s, words %lu to %lu\n", (unsigned long) group,
        (unsigned long) hook, phaseB ? "A and B" : "A", (unsigned long) first, (unsigned long) (first + count - 1));
  res = cs_run(&sResult, (int) first, (int) count, (int) phaseB);

  setProperty("CensusA", sResult.a, sizeof (sResult.a));
  setProperty("CensusB", sResult.b, sizeof (sResult.b));
  setProperty("CensusState", (res == 0) ? "done" : (res == -1) ? "done, phase B not possible" : "not run: range");
  IOLog("AVCensus: group %lu: phase A ran %u trapped %u vecoff %u emulated %u; phase B %s, %u records\n",
        (unsigned long) group, sResult.ran, sResult.trapped, sResult.vecoff, sResult.emulated,
        sResult.b_run ? "run" : "not run", sResult.b_done);
  for (int i = 0; i < CS_NWORDS; i++) {
    if (sResult.a[i].outcome == CS_TRAP) {
      IOLog("AVCensus: trap %s 0x%08x trapno 0x%x srr1 0x%08x\n", cs_words[i].name,
            sResult.a[i].word, sResult.a[i].trapno, sResult.a[i].srr1);
    }
  }
  return true;
}
