//
//  XenonSMPProbe.cpp
//  Diagnostic for the secondary hardware threads XeLL parks in OpenBIOS.
//
//  XeLL enters a loaded image with thread 0 at offset 0x0 and the other threads at offset 0x60.
//  OpenBIOS (linked at 0x07E00000, outside XNU's memory) parks them there in "b .".
//
//  Default mode only reads the parking area. With the XenonSMPProbeRelease personality
//  property, it briefly sends the parked threads through a counting loop in the same area,
//  then parks them again. Nothing outside 0x07E00060-0x07E000DF is written.
//
//  0.0.6d2: since XenonPlatform turns "b ." into its mailbox loop at its start (XenonSMP.cpp,
//  XenonSMPInstallRelease), a probe loaded later finds that loop at 0x60, not "b .". The SPR
//  probe then works with the loop as it is: see runSPRProbe.
//

#include <IOKit/IOService.h>
#include <IOKit/IOLib.h>

extern "C" unsigned int ml_phys_read(vm_offset_t paddr);
extern "C" void ml_phys_write(vm_offset_t paddr, unsigned int data);
extern "C" void invalidate_icache(vm_offset_t addr, unsigned cnt, int phys);
extern "C" boolean_t ml_set_interrupts_enabled(boolean_t enable);

#define kParkBase       0x07E00000
#define kParkEntry      (kParkBase + 0x60)
#define kProbeCode      (kParkBase + 0x64)
#define kCounterBase    (kParkBase + 0xC0)
#define kThreadCount    6

#define kPPCBranchSelf  0x48000000  // b .
#define kPPCBranchNext  0x48000004  // b .+4
#define kPPCPriorityLow 0x7C210B78  // or r1,r1,r1 (XenonPlatform's low-priority wait, XenonSMPIdleLow)

// XenonPlatform's mailbox loop for 0x64-0xC4 (XenonSMP.cpp, kReleaseLoop; found byte for byte in
// the XenonPlatform of XRSN.MKE and of XH26.MKE). Word 0x60 holds "b .+4" or "or r1,r1,r1". A
// waiting thread passes 0x60 on every round (the "beq 0x60" at 0x7C), and leaves the loop for
// XNU's 0x100 only when its mailbox at 0xF80 + PIR * 4 is not 0. With the hang watch's observer
// armed the loop is another one (29 words), and the probe refuses.
#define kMailboxBase      (kParkBase + 0xF80)
#define kReleaseLoopWords 25
static const UInt32 kXenonReleaseLoop[kReleaseLoopWords] = {
  0x7C7FFAA6, 0x5463103A, 0x3C8007E0, 0x60840F80, 0x7CA4182E, 0x2C050000, 0x4182FFE4, 0x38A00000,
  0x7CA4192E, 0x7C421378, 0x7C0004AC, 0x38600C00, 0x38800100, 0x7C8903A6, 0x7C001A24, 0x38631000,
  0x4200FFF8, 0x7C0006AC, 0x7C4004AC, 0x386003FF, 0x786307C6, 0x7C201A24, 0x7C0006AC, 0x7C4004AC,
  0x48000102
};

// Counting loop for 0x64-0x80. Each thread increments the word at 0xC0 + PIR * 4, then
// returns to 0x60. Rewriting 0x60 back to "b ." parks the threads again.
static const UInt32 kProbeLoop[] = {
  0x7C7FFAA6, // mfspr  r3, PIR
  0x5463103A, // slwi   r3, r3, 2
  0x3C8007E0, // lis    r4, 0x07E0
  0x608400C0, // ori    r4, r4, 0xC0
  0x7CA4182E, // lwzx   r5, r4, r3
  0x38A50001, // addi   r5, r5, 1
  0x7CA4192E, // stwx   r5, r4, r3
  0x4BFFFFE0  // b      0x60
};

class XenonSMPProbe : public IOService {
  OSDeclareDefaultStructors(XenonSMPProbe);
  typedef IOService super;

public:
  bool start(IOService *provider);

private:
  void publishWords(const char *key, UInt32 phys, UInt32 count);
  void writeCode(UInt32 phys, UInt32 word);
  bool mailboxLoopFound(UInt32 entry);
  void runReleaseProbe(void);
  void runSPRProbe(void);
  void runICProbe(void);
};

//
// SPR probe. Each parked thread records its state at 0x07E00C00 + PIR * 0x40, which lies in
// OpenBIOS's old 0xC00 vector, unused once XNU runs. The area is restored afterwards.
// Record: MSR, six SPRs, TB (64-bit each).
//   Set 1 (default): HID0, HID1, HID4, HID6, LPCR, HRMOR.
//   Set 2 (personality key XenonSMPProbeSPRSet = 2): TSCR (921), TTR (922), CTRL (136, read),
//   TSRL (896), TSRR (897), HID6 (1017, a control with a known value). The numbers are XeLL's and
//   libxenon's xenonsprs.h; XeLL's init_regs writes TSCR and TTR on every thread. In set 2 thread 0
//   reads its own values before anything is written, so an SPR this chip lacks stops on thread 0
//   with the parking area untouched.
//
// Two ways in (0.0.6d2):
//   "b ." at 0x60 (OpenBIOS's park, before XenonPlatform's loop): the code goes to 0x64 and ends
//   in "b 0x60"; 0x60 becomes "b .+4" for the read and "b ." again after it (as up to 0.0.6d1).
//   XenonPlatform's mailbox loop at 0x60 (above): the loop is left as it is. The code goes to
//   0xD80 (OpenBIOS's old 0xD00 vector, after the records; saved and put back), starts with the
//   word 0x60 held (so the priority stays as XenonPlatform set it) and ends in "b 0x64", the
//   loop's mailbox check; 0x60 becomes "b 0xD80" for the read and its old word again after it.
//   A start of Tiger's (a mailbox not 0) is still seen on every round.
//
#define kRecordBase     (kParkBase + 0xC00)
#define kRecordSize     0x40
#define kSPRCodeMax     23  // the code: optional first word, 21 words, the final branch
#define kSPRCount       6
#define kMailboxCode    (kParkBase + 0xD80)

static const UInt32 kSPRSet1[kSPRCount] = { 1008, 1009, 1012, 1017, 318, 313 };
static const UInt32 kSPRSet2[kSPRCount] = { 921, 922, 136, 896, 897, 1017 };
static const char * const kSPRNames1[kSPRCount] = { "HID0", "HID1", "HID4", "HID6", "LPCR", "HRMOR" };
static const char * const kSPRNames2[kSPRCount] = { "TSCR", "TTR", "CTRL", "TSRL", "TSRR", "HID6" };

static inline UInt32 encodeMfspr(UInt32 rt, UInt32 spr) {
  return 0x7C0002A6 | (rt << 21) | ((spr & 0x1F) << 16) | (((spr >> 5) & 0x1F) << 11);
}

static inline UInt32 encodeStd(UInt32 rs, UInt32 ra, UInt32 ds) {
  return 0xF8000000 | (rs << 21) | (ra << 16) | (ds & 0xFFFC);
}

// Builds the code for physical offset base in the park page; first (if not 0) is its first word,
// and the code ends in a branch to the offset back. Returns the number of words.
static UInt32 buildSPRCode(UInt32 *code, const UInt32 *sprs, UInt32 base, UInt32 first, UInt32 back) {
  UInt32 n = 0;

  if (first != 0) {
    code[n++] = first;
  }
  code[n++] = encodeMfspr(3, 1023);         // mfspr r3, PIR
  code[n++] = 0x54633032;                   // slwi  r3, r3, 6
  code[n++] = 0x3C8007E0;                   // lis   r4, 0x07E0
  code[n++] = 0x60840C00;                   // ori   r4, r4, 0x0C00
  code[n++] = 0x7C841A14;                   // add   r4, r4, r3
  code[n++] = 0x7CA000A6;                   // mfmsr r5
  code[n++] = encodeStd(5, 4, 0);
  for (UInt32 i = 0; i < kSPRCount; i++) {
    code[n++] = encodeMfspr(5, sprs[i]);
    code[n++] = encodeStd(5, 4, 8 * (i + 1));
  }
  code[n++] = 0x7CAC42E6;                   // mftb  r5
  code[n++] = encodeStd(5, 4, 56);
  code[n] = 0x48000000 | ((back - (base + n * 4)) & 0x03FFFFFC);  // b back
  return n + 1;
}

// The running thread's own values, in the same layout.
static void readOwnSPRs(UInt64 *out, UInt32 set) {
  if (set == 2) {
    __asm__ volatile (
      "mfmsr r5\n  std r5,0(%0)\n"
      "mfspr r5,921\n  std r5,8(%0)\n"
      "mfspr r5,922\n  std r5,16(%0)\n"
      "mfspr r5,136\n  std r5,24(%0)\n"
      "mfspr r5,896\n  std r5,32(%0)\n"
      "mfspr r5,897\n  std r5,40(%0)\n"
      "mfspr r5,1017\n  std r5,48(%0)\n"
      "mftb r5\n  std r5,56(%0)\n"
      : : "b" (out) : "r5", "memory");
    return;
  }
  __asm__ volatile (
    "mfmsr r5\n  std r5,0(%0)\n"
    "mfspr r5,1008\n  std r5,8(%0)\n"
    "mfspr r5,1009\n  std r5,16(%0)\n"
    "mfspr r5,1012\n  std r5,24(%0)\n"
    "mfspr r5,1017\n  std r5,32(%0)\n"
    "mfspr r5,318\n  std r5,40(%0)\n"
    "mfspr r5,313\n  std r5,48(%0)\n"
    "mftb r5\n  std r5,56(%0)\n"
    : : "b" (out) : "r5", "memory");
}

static void logRecord(const char *who, const UInt32 *w, const char * const *names) {
  IOLog("XenonSMPProbe: %s MSR %08lx%08lx %s %08lx%08lx %s %08lx%08lx %s %08lx%08lx\n", who,
        (unsigned long) w[0], (unsigned long) w[1], names[0], (unsigned long) w[2], (unsigned long) w[3],
        names[1], (unsigned long) w[4], (unsigned long) w[5], names[2], (unsigned long) w[6], (unsigned long) w[7]);
  IOLog("XenonSMPProbe: %s %s %08lx%08lx %s %08lx%08lx %s %08lx%08lx TB %08lx%08lx\n", who,
        names[3], (unsigned long) w[8], (unsigned long) w[9], names[4], (unsigned long) w[10], (unsigned long) w[11],
        names[5], (unsigned long) w[12], (unsigned long) w[13], (unsigned long) w[14], (unsigned long) w[15]);
}

OSDefineMetaClassAndStructors(XenonSMPProbe, IOService);

void XenonSMPProbe::publishWords(const char *key, UInt32 phys, UInt32 count) {
  UInt32 words[16];

  for (UInt32 i = 0; (i < count) && (i < 16); i++) {
    words[i] = ml_phys_read(phys + (i * 4));
  }
  setProperty(key, words, count * sizeof (UInt32));

  // ioreg on this system stops at the IODTNVRAM entry, so also log the values.
  IOLog("XenonSMPProbe: %s @0x%08lx:", key, (unsigned long) phys);
  for (UInt32 i = 0; (i < count) && (i < 16); i++) {
    IOLog(" %08lx", (unsigned long) words[i]);
  }
  IOLog("\n");
}

void XenonSMPProbe::writeCode(UInt32 phys, UInt32 word) {
  ml_phys_write(phys, word);
  invalidate_icache(phys, sizeof (word), 1);
}

void XenonSMPProbe::runReleaseProbe(void) {
  boolean_t ints;

  // Only proceed if the parking area holds exactly what OpenBIOS left there.
  if ((ml_phys_read(kParkEntry) != kPPCBranchSelf) || ((ml_phys_read(kParkBase) & 0xFC000003) != 0x48000000)) {
    setProperty("ReleaseProbe", "skipped: parking loop not found");
    IOLog("XenonSMPProbe: release skipped, parking loop not found\n");
    return;
  }
  for (UInt32 off = 0x64; off < 0x100; off += 4) {
    if (ml_phys_read(kParkBase + off) != 0) {
      setProperty("ReleaseProbe", "skipped: area 0x64-0xFF not empty");
      IOLog("XenonSMPProbe: release skipped, area 0x64-0xFF not empty\n");
      return;
    }
  }

  ints = ml_set_interrupts_enabled(false);
  for (UInt32 i = 0; i < (sizeof (kProbeLoop) / sizeof (kProbeLoop[0])); i++) {
    ml_phys_write(kProbeCode + (i * 4), kProbeLoop[i]);
  }
  invalidate_icache(kProbeCode, sizeof (kProbeLoop), 1);
  writeCode(kParkEntry, kPPCBranchNext);
  ml_set_interrupts_enabled(ints);

  IODelay(100000);
  publishWords("CountersAfter100ms", kCounterBase, kThreadCount);
  IODelay(100000);
  publishWords("CountersAfter200ms", kCounterBase, kThreadCount);

  // Park the threads again in "b ." at 0x60.
  writeCode(kParkEntry, kPPCBranchSelf);
  IODelay(10000);
  publishWords("CountersParked1", kCounterBase, kThreadCount);
  IODelay(100000);
  publishWords("CountersParked2", kCounterBase, kThreadCount);

  setProperty("ReleaseProbe", "done");
  IOLog("XenonSMPProbe: release probe done\n");
}

bool XenonSMPProbe::start(IOService *provider) {
  if (!super::start(provider)) {
    return false;
  }

  publishWords("Words0x00", kParkBase, 4);
  publishWords("Words0x60", kParkEntry, 8);
  publishWords("Words0xC0", kCounterBase, 8);

  if (getProperty("XenonSMPProbeIC") == kOSBooleanTrue) {
    runICProbe();
  } else if (getProperty("XenonSMPProbeSPR") == kOSBooleanTrue) {
    runSPRProbe();
  } else if (getProperty("XenonSMPProbeRelease") == kOSBooleanTrue) {
    runReleaseProbe();
  } else {
    setProperty("ReleaseProbe", "not requested");
  }

  registerService();
  return true;
}

// True only for XenonPlatform's mailbox loop as built (kXenonReleaseLoop), with every mailbox 0.
bool XenonSMPProbe::mailboxLoopFound(UInt32 entry) {
  if ((entry != kPPCBranchNext) && (entry != kPPCPriorityLow)) {
    IOLog("XenonSMPProbe: 0x60 holds %08lx, neither b . nor b .+4 nor or 1,1,1\n", (unsigned long) entry);
    return false;
  }
  for (UInt32 i = 0; i < kReleaseLoopWords; i++) {
    UInt32 w = ml_phys_read(kProbeCode + (i * 4));
    if (w != kXenonReleaseLoop[i]) {
      IOLog("XenonSMPProbe: 0x%02lx holds %08lx, the mailbox loop has %08lx\n", (unsigned long) (0x64 + (i * 4)),
            (unsigned long) w, (unsigned long) kXenonReleaseLoop[i]);
      return false;
    }
  }
  for (UInt32 pir = 0; pir < kThreadCount; pir++) {
    UInt32 w = ml_phys_read(kMailboxBase + (pir * 4));
    if (w != 0) {
      IOLog("XenonSMPProbe: mailbox of PIR %lu holds %08lx, not 0\n", (unsigned long) pir, (unsigned long) w);
      return false;
    }
  }
  return true;
}

void XenonSMPProbe::runSPRProbe(void) {
  UInt32    code[kSPRCodeMax];
  UInt32    savedCode[kSPRCodeMax];
  UInt32    savedRecords[(6 * kRecordSize) / 4];
  UInt64    own[8] __attribute__((aligned(8)));
  UInt32    record[16];
  boolean_t ints;

  // Where the threads wait decides where the code goes and how they enter and leave it.
  UInt32 entry = ml_phys_read(kParkEntry);
  bool   mailbox = (entry != kPPCBranchSelf);
  if (mailbox && !mailboxLoopFound(entry)) {
    setProperty("SPRProbe", "skipped: parking loop not found");
    IOLog("XenonSMPProbe: SPR probe skipped, parking loop not found\n");
    return;
  }
  UInt32 codeBase = mailbox ? (kMailboxCode - kParkBase) : (kProbeCode - kParkBase);
  UInt32 codePhys = kParkBase + codeBase;
  UInt32 enterWord = mailbox ? (0x48000000 | ((codeBase - 0x60) & 0x03FFFFFC)) : kPPCBranchNext;
  UInt32 leaveWord = mailbox ? entry : kPPCBranchSelf;
  IOLog("XenonSMPProbe: SPR probe by %s: 0x60 %08lx, code at 0x%08lx, enter %08lx, leave %08lx\n",
        mailbox ? "the mailbox loop" : "b .", (unsigned long) entry, (unsigned long) codePhys,
        (unsigned long) enterWord, (unsigned long) leaveWord);

  OSNumber *setKey = OSDynamicCast(OSNumber, getProperty("XenonSMPProbeSPRSet"));
  UInt32 set = ((setKey != NULL) && (setKey->unsigned32BitValue() == 2)) ? 2 : 1;
  const UInt32 *sprs = (set == 2) ? kSPRSet2 : kSPRSet1;
  const char * const *names = (set == 2) ? kSPRNames2 : kSPRNames1;
  IOLog("XenonSMPProbe: SPR probe, set %lu\n", (unsigned long) set);

  // Set 2: thread 0 reads its own values first, before anything is written.
  if (set == 2) {
    ints = ml_set_interrupts_enabled(false);
    readOwnSPRs(own, set);
    ml_set_interrupts_enabled(ints);
    logRecord("PIR0 first", reinterpret_cast<UInt32*>(own), names);
  }

  UInt32 words = buildSPRCode(code, sprs, codeBase, mailbox ? entry : 0, mailbox ? 0x64 : 0x60);
  for (UInt32 i = 0; i < words; i++) {
    savedCode[i] = ml_phys_read(codePhys + (i * 4));
  }
  for (UInt32 i = 0; i < (sizeof (savedRecords) / 4); i++) {
    savedRecords[i] = ml_phys_read(kRecordBase + (i * 4));
    ml_phys_write(kRecordBase + (i * 4), 0);
  }

  ints = ml_set_interrupts_enabled(false);
  for (UInt32 i = 0; i < words; i++) {
    ml_phys_write(codePhys + (i * 4), code[i]);
  }
  invalidate_icache(codePhys, words * 4, 1);
  writeCode(kParkEntry, enterWord);
  ml_set_interrupts_enabled(ints);

  for (UInt32 pass = 0; pass < 2; pass++) {
    IODelay(50000);
    // Read every thread's latest time base back to back, then compare with our own read after
    // them. Each value can only be older than ours, by at most the time the reads take.
    UInt64 theirs[kThreadCount];
    ints = ml_set_interrupts_enabled(false);
    for (UInt32 pir = 1; pir < kThreadCount; pir++) {
      UInt32 tbHi = ml_phys_read(kRecordBase + (pir * kRecordSize) + 56);
      UInt32 tbLo = ml_phys_read(kRecordBase + (pir * kRecordSize) + 60);
      theirs[pir] = (((UInt64) tbHi) << 32) | tbLo;
    }
    readOwnSPRs(own, set);
    ml_set_interrupts_enabled(ints);
    for (UInt32 pir = 1; pir < kThreadCount; pir++) {
      UInt64 delta = own[7] - theirs[pir];
      IOLog("XenonSMPProbe: pass %lu PIR %lu TB behind PIR 0 by %08lx%08lx ticks\n", (unsigned long) pass,
            (unsigned long) pir, (unsigned long) (delta >> 32), (unsigned long) delta);
    }
  }

  logRecord("PIR0", reinterpret_cast<UInt32*>(own), names);
  for (UInt32 pir = 1; pir < kThreadCount; pir++) {
    char who[8] = { 'P', 'I', 'R', (char) ('0' + pir), 0 };
    for (UInt32 i = 0; i < 16; i++) {
      record[i] = ml_phys_read(kRecordBase + (pir * kRecordSize) + (i * 4));
    }
    logRecord(who, record, names);
  }

  // Park the threads (or give the loop its word at 0x60 back), then put back what was there before.
  writeCode(kParkEntry, leaveWord);
  IODelay(10000);
  for (UInt32 i = 0; i < words; i++) {
    ml_phys_write(codePhys + (i * 4), savedCode[i]);
  }
  invalidate_icache(codePhys, words * 4, 1);
  for (UInt32 i = 0; i < (sizeof (savedRecords) / 4); i++) {
    ml_phys_write(kRecordBase + (i * 4), savedRecords[i]);
  }
  invalidate_icache(kRecordBase, sizeof (savedRecords), 1);

  // The state after it: 0x60 as before and, by the mailbox loop, every mailbox still 0.
  UInt32 after = ml_phys_read(kParkEntry);
  UInt32 busy = 0;
  for (UInt32 pir = 0; mailbox && (pir < kThreadCount); pir++) {
    busy += (ml_phys_read(kMailboxBase + (pir * 4)) != 0) ? 1 : 0;
  }
  IOLog("XenonSMPProbe: after the read 0x60 %08lx (%s), mailboxes not 0: %lu\n", (unsigned long) after,
        (after == leaveWord) ? "as before" : "CHANGED", (unsigned long) busy);

  setProperty("SPRProbe", "done");
  IOLog("XenonSMPProbe: SPR probe done, threads parked, areas restored\n");
}


//
// IC probe: real-mode 64-bit access to the interrupt controller at 0x200_0005_0000. Real mode is
// cache-inhibited here (LPCR = 2, RMCI). Each routine fits in one page, checked before use, so
// it cannot take an instruction fault with data translation off.
//
extern "C" void xenonProbeICRead(UInt32 offset, UInt64 *value);
extern "C" void xenonProbeICWrite(UInt32 offset, const UInt64 *value);
extern "C" void xenonProbeICEnd(void);

__asm__(
  ".text\n"
  ".align 6\n"
  ".globl _xenonProbeICRead\n"
  "_xenonProbeICRead:\n"
  "  mfmsr   r9\n"
  "  li      r10,0\n"
  "  ori     r10,r10,0x8010\n"   // EE | DR
  "  andc    r11,r9,r10\n"
  "  li      r12,1\n"
  "  rldimi  r11,r12,63,0\n"     // SF
  "  li      r10,0x200\n"
  "  rldicr  r10,r10,32,31\n"    // 0x200_0000_0000
  "  oris    r10,r10,0x0005\n"   // + 0x0005_0000
  "  rldicl  r3,r3,0,32\n"
  "  or      r10,r10,r3\n"
  "  mtmsrd  r11\n"
  "  isync\n"
  "  ld      r12,0(r10)\n"
  "  sync\n"
  "  mtmsrd  r9\n"
  "  isync\n"
  "  std     r12,0(r4)\n"
  "  blr\n"
  ".globl _xenonProbeICWrite\n"
  "_xenonProbeICWrite:\n"
  "  ld      r12,0(r4)\n"
  "  mfmsr   r9\n"
  "  li      r10,0\n"
  "  ori     r10,r10,0x8010\n"
  "  andc    r11,r9,r10\n"
  "  li      r8,1\n"
  "  rldimi  r11,r8,63,0\n"
  "  li      r10,0x200\n"
  "  rldicr  r10,r10,32,31\n"
  "  oris    r10,r10,0x0005\n"
  "  rldicl  r3,r3,0,32\n"
  "  or      r10,r10,r3\n"
  "  mtmsrd  r11\n"
  "  isync\n"
  "  std     r12,0(r10)\n"
  "  sync\n"
  "  mtmsrd  r9\n"
  "  isync\n"
  "  blr\n"
  ".globl _xenonProbeICEnd\n"
  "_xenonProbeICEnd:\n"
  "  blr\n"
);

static UInt64 icRead(UInt32 offset) {
  UInt64 value __attribute__((aligned(8))) = 0;
  xenonProbeICRead(offset, &value);
  return value;
}

static void icWrite(UInt32 offset, UInt64 data) {
  UInt64 value __attribute__((aligned(8))) = data;
  xenonProbeICWrite(offset, &value);
}

#define kICThread         3                 // parked thread with external interrupts off
#define kICBlock          (kICThread * 0x1000)
#define kICLogicalID      0x00
#define kICPriority       0x08
#define kICIPIGen         0x10
#define kICAck            0x50
#define kICEOI            0x60
#define kICSpurious       0x70

void XenonSMPProbe::runICProbe(void) {
  static const UInt32 priorities[] = { 0x00, 0x40, 0x70, 0x74, 0x77, 0x78, 0x7C };
  static const UInt32 vectors[]    = { 0x78, 0x70 };
  UInt32    start = reinterpret_cast<UInt32>(&xenonProbeICRead);
  UInt32    end   = reinterpret_cast<UInt32>(&xenonProbeICEnd);
  UInt64    savedID, savedPriority, savedSpurious;
  boolean_t ints;

  if ((start & ~0xFFFUL) != (end & ~0xFFFUL)) {
    IOLog("XenonSMPProbe: IC probe skipped, access routine crosses a page\n");
    return;
  }

  ints = ml_set_interrupts_enabled(false);
  savedID       = icRead(kICBlock + kICLogicalID);
  savedPriority = icRead(kICBlock + kICPriority);
  savedSpurious = icRead(kICBlock + kICSpurious);
  ml_set_interrupts_enabled(ints);
  IOLog("XenonSMPProbe: PIR %d block before: ID %lx priority %lx spurious %lx\n", kICThread,
        (unsigned long) savedID, (unsigned long) savedPriority, (unsigned long) savedSpurious);

  for (UInt32 v = 0; v < (sizeof (vectors) / sizeof (vectors[0])); v++) {
    for (UInt32 p = 0; p < (sizeof (priorities) / sizeof (priorities[0])); p++) {
      UInt64 delivered;
      UInt64 later = 0x7C;

      ints = ml_set_interrupts_enabled(false);
      icWrite(kICBlock + kICSpurious, 0x7C);
      icWrite(kICBlock + kICLogicalID, 1ULL << kICThread);
      icWrite(kICBlock + kICPriority, priorities[p]);
      icWrite(kICIPIGen, ((UInt64) (1U << kICThread) << 16) | vectors[v]);   // from thread 0's block
      delivered = icRead(kICBlock + kICAck) & 0x7F;
      if (delivered != 0x7C) {
        icWrite(kICBlock + kICEOI, 0);
      } else {
        // Not delivered at this priority: open the block to see whether it was latched.
        icWrite(kICBlock + kICPriority, 0);
        later = icRead(kICBlock + kICAck) & 0x7F;
        if (later != 0x7C) {
          icWrite(kICBlock + kICEOI, 0);
        }
      }
      ml_set_interrupts_enabled(ints);

      IOLog("XenonSMPProbe: IPI vector %02lx at priority %02lx: ack %02lx (latched %02lx)\n",
            (unsigned long) vectors[v], (unsigned long) priorities[p], (unsigned long) delivered,
            (unsigned long) later);
    }
  }

  ints = ml_set_interrupts_enabled(false);
  icWrite(kICBlock + kICSpurious, savedSpurious);
  icWrite(kICBlock + kICPriority, savedPriority);
  icWrite(kICBlock + kICLogicalID, savedID);
  ml_set_interrupts_enabled(ints);
  setProperty("ICProbe", "done");
  IOLog("XenonSMPProbe: IC probe done, PIR %d block restored\n", kICThread);
}
