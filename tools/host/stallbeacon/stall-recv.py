#!/usr/bin/env python3
"""stall-recv.py: the receiver for stallbeacon's lines (platform thread, 2026-12-15).

    stall-recv.py OUTDIR [--port 47236] [--bind 0.0.0.0] [--stdin] [--for SECONDS] [--exit-on-end]

Writes in OUTDIR:
  beacon.log   every datagram with this computer's time in front
  kernel.log   the kernel message lines the beacon sent (K lines)
  alerts.log   one line when a condition begins and one when it ends (also printed)
  status.txt   the last line's time and number and the conditions that hold now

The conditions (limits are options, the defaults in brackets):
  SILENT        no datagram for 3 periods + 2 s; the sender's address is then pinged every 10 s and the
                answer written: "ping answers" with a silent beacon is the picture of 2026-12-14
  LOST          sequence numbers missing
  LATE          the beacon's own tick woke late [2 s]
  SAMPLER       the sampler thread has been in one step too long [10 s]: the step names the kernel
                service that blocks (load, swap, procs = the kernel funnel; disk = the I/O registry;
                stat = the file system; kmem)
  FSYNC, FULLFSYNC  the probe's call has been in flight too long [5 s]; SLOWFSYNC one took long [1 s]
  TICKS         the processors' clock ticks in a period are below 80 % of processors x hz x period;
                PROCESSOR i: that processor took none
  UWAIT         processes in uninterruptible wait in two scans running (their names follow)
  DISKERR       the disk driver's error or retry count rose; WSTOP its completed-write count stood
                still [60 s] while the probe is on
  MEMORY        free plus inactive pages below the limit [3000 pages]
  PROBE         the probe's last call failed (errno)
The sender's address is kept in memory only and written to no file. Anything shaped like a hardware
address (six hex pairs) in a line is replaced by "(hw-address)" before the line is written.
"""
import argparse, os, re, select, shlex, signal, socket, subprocess, sys, threading, time

# A hardware address in a kernel line never reaches a file: six hex pairs with colons or dashes are replaced.
HWADDR = re.compile(r"\b[0-9A-Fa-f]{2}([:-])[0-9A-Fa-f]{2}(?:\1[0-9A-Fa-f]{2}){4}\b")
HOMEDIR = re.compile(r"/(Users|home)/[^/\s:,;\"')]+")      # a kernel line can name a path: no account name in a file


def now_s():
    t = time.time()
    return time.strftime("%Y-%m-%d %H:%M:%S", time.localtime(t)) + ".%03d" % int(t % 1 * 1000)


class Receiver:
    def __init__(self, a):
        self.a = a
        os.makedirs(a.outdir, exist_ok=True)
        self.f_log = open(os.path.join(a.outdir, "beacon.log"), "a", buffering=1)
        self.f_k = open(os.path.join(a.outdir, "kernel.log"), "a", buffering=1)
        self.f_al = open(os.path.join(a.outdir, "alerts.log"), "a", buffering=1)
        self.interval = None            # seconds, from START
        self.ncpu = None
        self.hz = None
        self.probe_on = False
        self.last_rx = None             # monotonic time of the last datagram
        self.last_rx_wall = None
        self.last_n = None
        self.last_k = None
        self.peer = None
        self.ended = False
        self.active = {}                # condition -> text
        self.silent_since = None
        self.last_ping = 0.0
        self.last_ping_text = None
        self.prev = {}                  # last heartbeat's parsed fields
        self.w_ops = None
        self.w_since = None
        self.count = 0
        self.noted = {}                 # condition -> monotonic time of its last note
        self.silent_note_due = False

    # ---- output ----
    def alert(self, text):
        line = "%s %s" % (now_s(), text)
        self.f_al.write(line + "\n")
        print(line, flush=True)
        self.note(text)

    # ---- an alarm as one note elsewhere (--note-cmd): once per alarm, at most once per --note-gap per condition ----
    def note(self, text):
        if not self.a.note_cmd:
            return
        if text.startswith("BEGIN SILENT"):
            self.silent_note_due = True         # noted with the first ping's answer, which follows at once
            return
        if text.startswith("SILENT for") and self.silent_note_due:
            name, body = "SILENT", text
            self.silent_note_due = False
        elif text.startswith("BEGIN "):
            name = text.split()[1]
            body = text[len("BEGIN "):]
        else:
            if text.startswith("END SILENT"):
                self.silent_note_due = False
            return
        t = time.monotonic()
        if name in self.noted and t - self.noted[name] < self.a.note_gap:
            return
        self.noted[name] = t
        msg = "ALARM stallbeacon: " + HOMEDIR.sub(r"/\1/(user)", HWADDR.sub("(hw-address)", body))[:200]
        def run():
            try:
                subprocess.run(shlex.split(self.a.note_cmd) + [msg], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL,
                               stderr=subprocess.DEVNULL, timeout=60)
            except (OSError, subprocess.TimeoutExpired):
                pass
        threading.Thread(target=run).start()

    def cond(self, name, on, text=""):
        if on and name not in self.active:
            self.active[name] = text
            self.alert("BEGIN %s %s" % (name, text))
        elif on and self.active.get(name) != text and self.a.verbose:
            self.active[name] = text
        elif not on and name in self.active:
            del self.active[name]
            self.alert("END %s" % name)

    def status(self):
        p = os.path.join(self.a.outdir, "status.txt")
        with open(p + ".tmp", "w") as f:
            f.write("last datagram: %s\nlast n: %s\nlines: %d\nended: %s\nconditions: %s\n" % (
                self.last_rx_wall, self.last_n, self.count, self.ended,
                ", ".join(sorted(self.active)) if self.active else "none"))
        os.replace(p + ".tmp", p)

    # ---- one datagram ----
    def line(self, text, peer=None):
        self.last_rx = time.monotonic()
        self.last_rx_wall = now_s()
        if peer:
            self.peer = peer
        if self.silent_since is not None:
            self.alert("END SILENT after %.1f s%s" % (self.last_rx - self.silent_since,
                       "; last ping: " + self.last_ping_text if self.last_ping_text else ""))
            self.silent_since = None
            self.last_ping_text = None
            self.active.pop("SILENT", None)
        text = HWADDR.sub("(hw-address)", text.rstrip("\r\n"))
        text = HOMEDIR.sub(r"/\1/(user)", text)
        self.f_log.write("%s %s\n" % (self.last_rx_wall, text))
        w = text.split()
        if len(w) < 2 or w[0] != "SB1":
            return
        if w[1] == "START":
            kv = dict(x.split("=", 1) for x in w[2:] if "=" in x)
            try:
                self.interval = int(kv.get("interval_ms", "5000")) / 1000.0
                self.ncpu = int(kv.get("ncpu", "0")) or None
                self.hz = int(kv.get("hz", "0")) or None
            except ValueError:
                pass
            self.probe_on = kv.get("probe") == "on"
            self.ended = False
            self.last_n = None
            self.prev = {}
            self.w_ops = None
            self.alert("START " + " ".join(w[2:]))
        elif w[1] == "END":
            self.ended = True
            for name in list(self.active):
                self.cond(name, False)
            self.alert("ENDED " + " ".join(w[2:]))
        elif w[1] == "NOTE":
            self.alert("NOTE " + " ".join(w[2:]))
        elif w[1] == "K":
            self.f_k.write("%s %s\n" % (self.last_rx_wall, text[len("SB1 K "):]))
            try:
                k = int(w[2].split("=", 1)[1])
                if self.last_k is not None and k > self.last_k + 1:
                    self.f_k.write("%s (lost %d kernel-line datagrams)\n" % (self.last_rx_wall, k - self.last_k - 1))
                self.last_k = k
            except (IndexError, ValueError):
                pass
        elif w[1].startswith("n="):
            self.heartbeat(w[1:])
        self.status()

    def heartbeat(self, w):
        a = self.a
        self.count += 1
        kv = dict(x.split("=", 1) for x in w if "=" in x)
        try:
            n = int(kv["n"])
        except (KeyError, ValueError):
            return
        consecutive = self.last_n is not None and n == self.last_n + 1
        if self.last_n is not None and n > self.last_n + 1:
            self.alert("LOST n=%d..%d (%d lines)" % (self.last_n + 1, n - 1, n - self.last_n - 1))
        self.last_n = n
        iv = self.interval or 5.0

        def num(s):
            try:
                return float(s)
            except (TypeError, ValueError):
                return None

        late = num(kv.get("late"))
        self.cond("LATE", late is not None and late >= a.late_ms, "the tick woke %s ms late" % kv.get("late"))

        sm = kv.get("sm", "").split(":")
        if len(sm) == 4:
            stage, age, done_age = sm[2], num(sm[3]), num(sm[1])
            stuck = stage not in ("idle", "hold") and age is not None and age >= a.stuck_s
            stale = stage != "hold" and done_age is not None and done_age >= 3 * iv + a.stuck_s
            self.cond("SAMPLER", stuck or stale,
                      "in step '%s' for %s s; last full scan %s s ago" % (stage, sm[3], sm[1]))
            fresh = not (stuck or stale) and stage != "hold"
        else:
            fresh = False

        for key, name in (("fs", "FSYNC"), ("ff", "FULLFSYNC")):
            f = kv.get(key, "").split(":")
            if len(f) == 4:
                fl = num(f[3])
                self.cond(name, fl is not None and fl >= a.inflight_s, "in flight for %s s; the last one finished %s s ago" % (f[3], f[2]))
                if key == "fs":
                    last = num(f[1])
                    self.cond("SLOWFSYNC", last is not None and last >= a.slow_ms and not (fl and fl >= a.inflight_s),
                              "the last fsync took %s ms" % f[1])
        pe = kv.get("pe", "0")
        self.cond("PROBE", pe not in ("0", ""), "errno %s" % pe)

        ct = kv.get("ct", "").split("/")
        if consecutive and len(ct) == 2 and self.ncpu and self.hz and num(ct[0]) is not None:
            want = self.ncpu * self.hz * iv
            self.cond("TICKS", num(ct[0]) < 0.8 * want, "%s clock ticks in the period, %d expected" % (ct[0], want))
        pc = kv.get("pc", "")
        if fresh and pc not in ("", "-") and sm[0] != self.prev.get("gen"):
            # one judgement per scan; the first scan has no period behind it (its counts are 0/0)
            if self.prev.get("gen") is not None:
                for i, part in enumerate(pc.split(",")):
                    t = num(part.split("/")[0])
                    self.cond("PROCESSOR%d" % i, t == 0, "processor %d took no clock tick between two scans" % i)
            self.prev["gen"] = sm[0]

        us = num(kv.get("us"))
        self.cond("UWAIT", fresh and us is not None and us > 0,
                  "%s processes in uninterruptible wait for two scans: %s" % (kv.get("us"), kv.get("un", "-")))

        dk = kv.get("dk", "").split("/")
        if fresh and len(dk) == 6 and all(num(x) is not None for x in dk):
            ops_w, errs, retries = int(dk[1]), int(dk[2]), int(dk[3])
            pe_, pr_ = self.prev.get("errs"), self.prev.get("retries")
            if pe_ is not None and (errs > pe_ or retries > pr_):
                self.alert("DISKERR errors %d -> %d, retries %d -> %d" % (pe_, errs, pr_, retries))
            self.prev["errs"], self.prev["retries"] = errs, retries
            t = time.monotonic()
            if self.w_ops != ops_w or kv.get("hold") == "1":      # on hold the probe does not write
                self.w_ops, self.w_since = ops_w, t
            self.cond("WSTOP", self.probe_on and kv.get("hold") != "1" and t - self.w_since >= a.wstop_s,
                      "the disk's completed-write count has stood at %d for %.0f s" % (ops_w, t - self.w_since))

        vm = kv.get("vm", "").split("/")
        if len(vm) == 4 and num(vm[0]) is not None and num(vm[2]) is not None:
            self.cond("MEMORY", num(vm[0]) + num(vm[2]) < a.low_pages,
                      "free %s + inactive %s pages" % (vm[0], vm[2]))

    # ---- silence ----
    def tick(self):
        if self.last_rx is None or self.ended or self.interval is None:
            return
        t = time.monotonic()
        quiet = t - self.last_rx
        if quiet < 3 * self.interval + self.a.silence_extra:
            return
        if self.silent_since is None:
            self.silent_since = self.last_rx
            self.active["SILENT"] = ""
            self.alert("BEGIN SILENT no datagram for %.1f s (last n=%s at %s)" % (quiet, self.last_n, self.last_rx_wall))
            self.status()
        if self.peer and not self.a.no_ping and t - self.last_ping >= self.a.ping_every:
            self.last_ping = t
            text = self.ping(self.peer)
            if text != self.last_ping_text or self.a.verbose:
                self.alert("SILENT for %.0f s; %s" % (quiet, text))
            self.last_ping_text = text

    @staticmethod
    def ping(addr):
        try:
            r = subprocess.run(["ping", "-c", "1", "-W", "2", addr], capture_output=True, text=True, timeout=5,
                               env=dict(os.environ, LC_ALL="C"))
        except (OSError, subprocess.TimeoutExpired):
            return "ping could not be run"
        if r.returncode == 0:
            ms = [x for x in r.stdout.split() if x.startswith("time=")]
            return "ping answers" + (" (%s ms)" % ms[0][5:] if ms else "")
        return "ping: no answer"


def main():
    ap = argparse.ArgumentParser(description="receiver for stallbeacon")
    ap.add_argument("outdir")
    ap.add_argument("--port", type=int, default=47236)
    ap.add_argument("--bind", default="0.0.0.0")
    ap.add_argument("--stdin", action="store_true", help="read lines from standard input instead of UDP")
    ap.add_argument("--for", dest="seconds", type=float, default=0, help="stop after this many seconds")
    ap.add_argument("--exit-on-end", action="store_true")
    ap.add_argument("--no-ping", action="store_true")
    ap.add_argument("--verbose", action="store_true")
    ap.add_argument("--late-ms", type=float, default=2000)
    ap.add_argument("--stuck-s", type=float, default=10)
    ap.add_argument("--inflight-s", type=float, default=5)
    ap.add_argument("--slow-ms", type=float, default=1000)
    ap.add_argument("--wstop-s", type=float, default=60)
    ap.add_argument("--low-pages", type=float, default=3000)
    ap.add_argument("--silence-extra", type=float, default=2.0)
    ap.add_argument("--ping-every", type=float, default=10.0)
    ap.add_argument("--note-cmd", default="", help="a command that gets each alarm's text as its last argument, once per "
                    "alarm (a silence: with the first ping's answer), e.g. 'bash desk.sh note platform'")
    ap.add_argument("--note-gap", type=float, default=1800.0, help="seconds before the same condition is noted again")
    a = ap.parse_args()

    r = Receiver(a)
    stop = []
    signal.signal(signal.SIGTERM, lambda *_: stop.append(1))
    signal.signal(signal.SIGINT, lambda *_: stop.append(1))
    end = time.monotonic() + a.seconds if a.seconds else None
    if a.stdin:
        src, sock = sys.stdin.buffer, None
    else:
        sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
        sock.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        sock.bind((a.bind, a.port))
        src = sock
    with open(os.path.join(a.outdir, "receiver.pid"), "w") as f:
        f.write("%d\n" % os.getpid())
    r.f_log.write("# %s receiver started (%s)\n" % (now_s(), "stdin" if a.stdin else "UDP port %d" % a.port))
    eof = False
    while not stop and not eof:
        if end and time.monotonic() >= end:
            break
        try:
            ready, _, _ = select.select([src], [], [], 0.5)
        except InterruptedError:
            continue
        if ready:
            if sock:
                data, peer = sock.recvfrom(4096)
                r.line(data.decode("ascii", "replace"), peer[0])
            else:
                data = src.readline()
                if not data:
                    eof = True
                else:
                    r.line(data.decode("ascii", "replace"))
        r.tick()
        if r.ended and a.exit_on_end:
            break
    r.f_log.write("# %s receiver stopped\n" % now_s())
    r.status()
    try:
        os.unlink(os.path.join(a.outdir, "receiver.pid"))
    except OSError:
        pass
    return 0


if __name__ == "__main__":
    sys.exit(main())
