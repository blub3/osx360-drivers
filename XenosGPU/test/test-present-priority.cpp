// test-present-priority.cpp (2026-12-28, gpusys; 0.0.6d14): the rule of XenosPresentPriority.h, and a model of the present
// timer against one client that submits back to back, with and without the rule.
//
//   c++ -Wall -Wextra -I XenosGPU/src -o /tmp/test-present-priority XenosGPU/test/test-present-priority.cpp && /tmp/test-present-priority
//
// The model is a model, not a measurement. Its times (microseconds):
//   T     the present timer's period, 15,000 (kPresentIntervalMS)
//   pre   a submission's copy and check under the command gate, before the drain: 100 + 0.2 a word
//   write its ring writes after the drain, still under the gate: 67 + 0.19 a word (pre + write: the submit call's
//         167 us + 0.39 us a word measured on 12-15 and in row 215)
//   gpu   the GPU's time for the batch after its last word: a NOP batch 0.05 a word, or a drawing batch 10,000
//   P     the GPU's time for one desktop present: 1,500 (not measured)
//   L     from the fence's completion to the client's next submission: 300 to 800, drawn from a fixed
//         pseudo-random sequence (its fence wait and its own work; without the spread the model locks into one phase)
// A timer tick that falls due while a submission holds the gate runs when the gate is free again (the work loop's
// lock). A tick on a drained ring draws the present; on a busy ring it counts a busy tick (XenosGPU::present).
// With the rule, a submission that finds busyRun >= K after its drain draws the present first and waits for it.
//
// Checks: the two functions; with K = 1, 2, 3 the longest time without a present stays within (K + 1) T + 2 cycles + P
// for every case (a cycle with L at its longest), and the client keeps at least half its batches a second. Without the
// rule nothing is judged: the model's numbers are printed beside row 215's.

#include <cstdio>
#include <cstdint>
#include "XenosPresentPriority.h"

static int gChecks = 0, gFailures = 0;
static void check(bool ok, const char *what) {
  gChecks++;
  if (!ok) {
    gFailures++;
    std::printf("FAIL %s\n", what);
  }
}

struct Result {
  double presentsPerSecond, batchesPerSecond, longestGapMS;
  uint32_t priorityPresents;
};

static double maxOf(double a, double b) { return a > b ? a : b; }

// One run of simulated seconds; words a batch, the batch's GPU time, K (0: off).
static Result run(uint32_t words, double gpu, uint32_t K, double seconds) {
  const double T = 15000, P = 1500, end = seconds * 1e6;
  uint32_t seed = 12345;
  const double pre = 100 + 0.2 * words, write = 67 + 0.19 * words;
  double nextTick = T, nextSubmit = 0, gateFree = 0, ringBusy = 0, lastPresent = 0, longest = 0;
  uint32_t busyRun = 0, presents = 0, batches = 0, priority = 0;
  auto presentAt = [&](double t) {
    if (t - lastPresent > longest) longest = t - lastPresent;
    lastPresent = t;
    ringBusy = t + P;
    busyRun = 0;
    presents++;
  };
  while (true) {
    const double tickAt = maxOf(nextTick, gateFree), submitAt = maxOf(nextSubmit, gateFree);
    if (tickAt > end && submitAt > end) break;
    if (tickAt <= submitAt) {                       // the timer first on a tie
      if (ringBusy <= tickAt) presentAt(tickAt);
      else busyRun++;
      nextTick = tickAt + T;                        // re-armed from the tick (setTimeoutMS)
      continue;
    }
    double t = submitAt + pre;                      // copy and check under the gate
    t = maxOf(t, ringBusy);                         // the drain
    const int desktopPath = 1;
    if (xenosPresentDue(K, busyRun, desktopPath)) {
      presentAt(t);
      priority++;
      t = ringBusy;                                 // the present drained too
    }
    t += write;
    ringBusy = t + gpu;
    gateFree = t;
    batches++;
    seed = seed * 1103515245u + 12345u;
    nextSubmit = ringBusy + 300 + (seed >> 16) % 501; // the client's fence, then its next submission
  }
  if (end - lastPresent > longest) longest = end - lastPresent;
  Result r = { presents / seconds, batches / seconds, longest / 1000.0, priority };
  return r;
}

int main() {
  // The key.
  check(xenosPresentPriorityTicks(0, 1, 2) == 0, "absent: off");
  check(xenosPresentPriorityTicks(1, 0, 2) == 0, "not a number: off");
  check(xenosPresentPriorityTicks(1, 1, 0) == 0, "0: off");
  check(xenosPresentPriorityTicks(1, 1, 1) == 1, "1");
  check(xenosPresentPriorityTicks(1, 1, 10) == 10, "10");
  check(xenosPresentPriorityTicks(1, 1, 11) == 0, "11: off");
  check(xenosPresentPriorityTicks(1, 1, 0xFFFFFFFFu) == 0, "huge: off");
  // The rule.
  check(!xenosPresentDue(0, 100, 1), "off: never due");
  check(!xenosPresentDue(2, 1, 1), "K 2, one busy tick: not due");
  check(xenosPresentDue(2, 2, 1), "K 2, two busy ticks: due");
  check(xenosPresentDue(2, 9, 1), "K 2, nine busy ticks: due");
  check(!xenosPresentDue(2, 9, 0), "not the desktop's path: never due");
  check(xenosPresentDue(1, 1, 1), "K 1, one busy tick: due");

  // The model.
  const uint32_t sizes[] = { 1, 4096, 7680, 10000, 15360 };
  const double gpus[] = { -1, 10000 };              // -1: a NOP batch (0.05 us a word)
  for (double g : gpus) {
    for (uint32_t words : sizes) {
      const double gpu = g < 0 ? 0.05 * words : g;
      const Result off = run(words, gpu, 0, 20);
      std::printf("%-7s %5u words: off  %5.1f presents/s, longest %7.1f ms, %6.1f batches/s\n",
                  g < 0 ? "NOP" : "drawing", words, off.presentsPerSecond, off.longestGapMS, off.batchesPerSecond);
      for (uint32_t K = 1; K <= 3; K++) {
        const Result on = run(words, gpu, K, 20);
        const double cycle = 100 + 0.2 * words + 67 + 0.19 * words + gpu + 800;
        const double boundMS = ((K + 1) * 15000.0 + 2 * cycle + 1500) / 1000.0;
        std::printf("                     K %u  %5.1f presents/s, longest %7.1f ms (bound %6.1f), %6.1f batches/s, "
                    "%u by the rule\n", K, on.presentsPerSecond, on.longestGapMS, boundMS, on.batchesPerSecond,
                    on.priorityPresents);
        char what[160];
        std::snprintf(what, sizeof(what), "%u words, gpu %.0f, K %u: longest gap %.1f ms within %.1f", words, gpu, K,
                      on.longestGapMS, boundMS);
        check(on.longestGapMS <= boundMS, what);
        std::snprintf(what, sizeof(what), "%u words, gpu %.0f, K %u: batches %.1f/s at least half of %.1f", words, gpu,
                      K, on.batchesPerSecond, off.batchesPerSecond);
        check(on.batchesPerSecond >= 0.5 * off.batchesPerSecond, what);
      }
    }
  }
  std::printf("test-present-priority: %d checks, %d failures: %s\n", gChecks, gFailures, gFailures == 0 ? "PASS" : "FAIL");
  return gFailures == 0 ? 0 : 1;
}
