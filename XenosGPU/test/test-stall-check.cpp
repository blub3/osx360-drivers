// test-stall-check.cpp (2026-12-28, gpusys; 0.0.6d15): the rule of XenosStallCheck.h, and a model of the present
// timer's busy path (XenosGPU::present) with the old rule (the 10th busy tick) and the new one (the read pointer still
// for 150 ms), run on the same tick sequences.
//
//   c++ -Wall -Wextra -I XenosGPU/src -o /tmp/test-stall-check XenosGPU/test/test-stall-check.cpp && /tmp/test-stall-check
//
// The model follows the driver line by line: a tick on a drained ring presents (the busy run, the logged flag and the
// standstill measurement start again); a busy tick sets _stillSince when the read pointer moved, declares the hang
// after kHangMS without movement, counts _busyRun, and writes the stall line when its rule says so. The tick sequences
// are made up, not recorded: the moving ring of decision 99 is a ring busy at every tick with the read pointer moving
// between ticks. Times in the time base's ticks, 50,000 a millisecond, as kTimeBasePerMS.

#include <cstdio>
#include <cstdint>
#include <vector>
#include "XenosStallCheck.h"

static const uint32_t kPerMS = 50000, kHangMS = 2000;
static int gChecks = 0, gFailures = 0;
static void check(bool ok, const char *what) {
  gChecks++;
  if (!ok) {
    gFailures++;
    std::printf("FAIL %s\n", what);
  }
}

struct Tick {
  uint32_t ms;       // when the tick runs, from the start (ms)
  bool drained;      // the ring drained at the tick
  uint32_t readPtr;  // CP_RB_RPTR at the tick
};

struct Outcome {
  int lines;              // stall lines written
  int firstLineTick;      // index of the tick that wrote the first, -1 none
  uint32_t firstStillMS;  // the standstill the first line reports (new rule), ms
  int hangTick;           // index of the tick that declared the hang, -1 none
};

// One run of the timer over the ticks. newRule: XenosStallCheck.h; otherwise the 10th busy tick (through 0.0.6d14).
static Outcome run(const std::vector<Tick> &ticks, bool newRule, uint32_t startTB = 0) {
  Outcome o = {0, -1, 0, -1};
  uint32_t lastReadPtr = 0xFFFFFFFF, stillSince = 0, busyRun = 0;
  int stallLogged = 0;
  for (size_t i = 0; i < ticks.size(); i++) {
    uint32_t now = startTB + ticks[i].ms * kPerMS;
    if (ticks[i].drained) {      // presentDesktop, then _busyRun = 0
      stallLogged = 0;
      lastReadPtr = 0xFFFFFFFF;
      busyRun = 0;
      continue;
    }
    uint32_t readPtr = ticks[i].readPtr;
    if (readPtr != lastReadPtr) {
      lastReadPtr = readPtr;
      stillSince = now;
    } else if (now - stillSince >= kHangMS * kPerMS) {
      o.hangTick = (int)i;
      return o;                  // the timer is not armed again
    }
    bool due;
    if (newRule) {
      busyRun++;
      due = xenosStallDue(now, stillSince, kPerMS, stallLogged);
    } else {
      due = ++busyRun == 10 && !stallLogged;
    }
    if (due) {
      stallLogged = 1;
      if (o.lines == 0) {
        o.firstLineTick = (int)i;
        o.firstStillMS = (now - stillSince) / kPerMS;
      }
      o.lines++;
    }
  }
  return o;
}

// Busy ticks every periodMS from startMS, count of them, the read pointer from ptr0 moving by step every moveEvery
// ticks (moveEvery 0: never moves).
static void busy(std::vector<Tick> &t, uint32_t &ms, int count, uint32_t periodMS, uint32_t &ptr, int moveEvery) {
  for (int k = 0; k < count; k++) {
    if (moveEvery != 0 && k % moveEvery == 0) ptr = (ptr + 0x1e0) & 0x3fff;
    t.push_back(Tick{ms, false, ptr});
    ms += periodMS;
  }
}
static void present(std::vector<Tick> &t, uint32_t &ms, uint32_t periodMS) {
  t.push_back(Tick{ms, true, 0});
  ms += periodMS;
}

int main() {
  // The function.
  check(xenosStallDue(150 * kPerMS, 0, kPerMS, 0), "due at exactly 150 ms");
  check(!xenosStallDue(150 * kPerMS - 1, 0, kPerMS, 0), "not due one time base tick before 150 ms");
  check(!xenosStallDue(500 * kPerMS, 0, kPerMS, 1), "not due once logged in this busy run");
  check(xenosStallDue(0x00100000u, 0xFFFFFFFFu - 150 * kPerMS + 0x00100000u, kPerMS, 0), "due across the wrap");
  check(!xenosStallDue(0x00000010u, 0xFFFFFFF0u, kPerMS, 0), "not due across the wrap, 32 ticks still");

  // 1. Decision 99's moving ring: busy at every 15 ms tick for 10 s, the read pointer moving at each tick.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0;
    present(t, ms, 15); busy(t, ms, 667, 15, ptr, 1);
    Outcome o = run(t, false), n = run(t, true);
    check(o.lines == 1 && o.firstLineTick == 10, "1 old rule: one line at the 10th busy tick on the moving ring");
    check(n.lines == 0 && n.hangTick == -1, "1 new rule: no line, no hang on the moving ring");
    std::printf("1 moving ring, every tick:     old %d line(s) (tick %d), new %d\n", o.lines, o.firstLineTick, n.lines);
  }
  // 2. Moving more slowly: the read pointer moves every 5th tick (75 ms), ticks late at 20 ms.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0;
    present(t, ms, 20); busy(t, ms, 300, 20, ptr, 5);
    Outcome o = run(t, false), n = run(t, true);
    check(o.lines == 1, "2 old rule: one line");
    check(n.lines == 0 && n.hangTick == -1, "2 new rule: no line while the pointer moves every 100 ms");
    std::printf("2 moving every 5th of 20 ms:   old %d, new %d\n", o.lines, n.lines);
  }
  // 3. Many busy runs, each 12 ticks long with the pointer moving, a present between them: the old rule writes one
  //    line per run (the h13 control's two lines in 32 s were two such runs), the new none.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0;
    for (int r = 0; r < 20; r++) { present(t, ms, 15); busy(t, ms, 12, 15, ptr, 1); }
    Outcome o = run(t, false), n = run(t, true);
    check(o.lines == 20 && n.lines == 0, "3 one line per run under the old rule, none under the new");
    std::printf("3 20 runs of 12 moving ticks:  old %d, new %d\n", o.lines, n.lines);
  }
  // 4. A real stall: the pointer moves for 5 ticks, then stands. The new rule writes once, 150 ms after the last
  //    movement, before the hang at 2,000 ms; the old one at the 10th busy tick.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0;
    present(t, ms, 15); busy(t, ms, 5, 15, ptr, 1); busy(t, ms, 200, 15, ptr, 0);
    Outcome o = run(t, false), n = run(t, true);
    check(n.lines == 1 && n.firstStillMS >= 150 && n.firstStillMS < 165, "4 new rule: one line 150 to 165 ms into the standstill");
    check(n.hangTick > n.firstLineTick && n.hangTick != -1, "4 new rule: the line before the hang");
    check(o.hangTick == n.hangTick, "4 the hang at the same tick under both rules");
    std::printf("4 stall after 5 moving ticks:  old line at tick %d, new at tick %d (still %u ms), hang at tick %d\n",
                o.firstLineTick, n.firstLineTick, n.firstStillMS, n.hangTick);
  }
  // 5. A stall from the first busy tick: the old rule and the new one write at about the same moment.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0x100;
    present(t, ms, 15); busy(t, ms, 200, 15, ptr, 0);
    Outcome o = run(t, false), n = run(t, true);
    check(n.lines == 1 && o.lines == 1, "5 one line under each rule");
    check(n.firstLineTick == 11 && o.firstLineTick == 10, "5 new at the 11th busy tick (150 ms after the 1st), old at the 10th");
    std::printf("5 stall from the first tick:   old tick %d, new tick %d\n", o.firstLineTick, n.firstLineTick);
  }
  // 6. Two standstills of 200 ms in one busy run, the pointer moving between them: once per busy run, as before.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0;
    present(t, ms, 15); busy(t, ms, 1, 15, ptr, 1); busy(t, ms, 14, 15, ptr, 0); busy(t, ms, 1, 15, ptr, 1); busy(t, ms, 14, 15, ptr, 0);
    Outcome n = run(t, true);
    check(n.lines == 1, "6 new rule: one line per busy run");
    present(t, ms, 15); busy(t, ms, 1, 15, ptr, 1); busy(t, ms, 14, 15, ptr, 0);
    check(run(t, true).lines == 2, "6 new rule: a present between them allows a second line");
  }
  // 7. Slow ticks (XenosGPUSlowPresent, 50 ms) on a stuck ring: the new rule at 150 ms, the old after 10 ticks (450 ms).
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0x200;
    present(t, ms, 50); busy(t, ms, 60, 50, ptr, 0);
    Outcome o = run(t, false), n = run(t, true);
    check(n.firstStillMS == 150 && o.firstLineTick == 10, "7 slow ticks: new at 150 ms, old at the 10th tick");
    std::printf("7 slow ticks, stuck ring:      old at %u ms, new at %u ms\n", t[o.firstLineTick].ms - t[1].ms, n.firstStillMS);
  }
  // 8. The time base wrapping during a standstill: the line still at 150 ms.
  {
    std::vector<Tick> t; uint32_t ms = 0, ptr = 0x300;
    present(t, ms, 15); busy(t, ms, 30, 15, ptr, 0);
    Outcome n = run(t, true, 0xFFFFFFFFu - 100 * kPerMS);
    check(n.lines == 1 && n.firstStillMS >= 150 && n.firstStillMS < 165, "8 the wrap: one line at 150 to 165 ms");
  }

  std::printf("test-stall-check: %d checks, %d failures: %s\n", gChecks, gFailures, gFailures == 0 ? "PASS" : "FAIL");
  return gFailures == 0 ? 0 : 1;
}
