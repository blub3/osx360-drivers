#!/usr/bin/env python3
"""NW-2 cable test: watches the owner pull and plug the Xbox's Ethernet cable.

Usage: python3 -I nw2-cable.py XBOX_IP CYCLES MAX_SECONDS SSH-COMMAND...
  (SSH-COMMAND is the ssh command line up to and including the host, e.g.
   ssh -o IgnoreUnknown=UseKeychain -o BatchMode=yes -o ConnectTimeout=5 xbox)

Pings every 0.2 s (Linux ping -D -O). An outage is a gap of more than 2 s without a
reply and ends with the next reply: one cable cycle. After each cycle one command
over SSH (tried for up to 60 s) reads the driver's link counts; when it returns, SSH
is back. At the end the driver's "Link down (n)"/"Link up (n)" lines of system.log are
matched to the cycles on the Xbox's clock (offset measured at the start).

Prints one line per event and "CYCLE i ..." lines with the numbers the pass criteria
need, then "SUMMARY ...". Exit status 0 when every criterion holds, 1 otherwise.
Criteria (docs/network-log.md, NW-2 sitting): CYCLES outages seen; for each one a
link-down line at most 3 s after the last reply before it, a link-up line before the
first reply after it, the first reply at most 10 s after the link-up line, SSH back at
most 30 s after it.
"""
import re
import select
import subprocess
import sys
import threading
import time

ip, cycles, max_seconds, ssh = sys.argv[1], int(sys.argv[2]), float(sys.argv[3]), sys.argv[4:]
GAP = 2.0
COUNTS = ("ioreg -c XenonEthernet -w0 | "
          "sed -n 's/.*\"XenonEth\\(Link[A-Za-z]*\\|TxKick\\)\" = \\([0-9]*\\).*/\\1=\\2/p' | sort | tr '\\n' ' '")
# Every link line of system.log with its time as Unix seconds, converted on the Xbox.
LINES = ("grep 'XenonEthernet: Link \\(up\\|down\\) (' /var/log/system.log | tail -400 | "
         "while read mon day hms rest; do echo \"$(date -j -f '%b %d %T' \"$mon $day $hms\" +%s) $rest\"; done")


def say(text):
    print(time.strftime('%H:%M:%S') + ' ' + text, flush=True)


def run(command, timeout):
    try:
        r = subprocess.run(ssh + [command], capture_output=True, text=True, timeout=timeout)
        return r.stdout if r.returncode == 0 else None
    except subprocess.TimeoutExpired:
        return None


# Clock offset: Xbox time minus this computer's time, from a `date +%s` over SSH.
t0 = time.time()
out = run('date +%s', 20)
t1 = time.time()
if out is None:
    say('ABORT: no SSH to the Xbox at the start')
    sys.exit(1)
offset = int(out.strip()) - (t0 + t1) / 2
start_counts = (run(COUNTS, 20) or '').strip()
say(f'Xbox clock minus this clock: {offset:+.1f} s (SSH took {t1 - t0:.1f} s); counts at the start: {start_counts}')

results = {}
lock = threading.Lock()


def after_cycle(n, t_back):
    """Times SSH after cycle n and reads the link counts."""
    while time.time() - t_back < 60:
        got = run(COUNTS, 15)
        if got is not None:
            with lock:
                results[n] = (time.time(), got.strip())
            say(f'cycle {n}: SSH back {time.time() - t_back:.1f} s after the first reply; counts: {got.strip()}')
            return
        time.sleep(1)
    with lock:
        results[n] = (None, '')
    say(f'cycle {n}: SSH NOT back within 60 s of the first reply')


ping = subprocess.Popen(['ping', '-D', '-O', '-i', '0.2', '-W', '1', ip],
                        stdout=subprocess.PIPE, stderr=subprocess.STDOUT, text=True, bufsize=1)
reply = re.compile(r'\[(\d+\.\d+)\] \d+ bytes from')
last = None          # time of the last reply
out_since = None     # time of the last reply before the current outage
outages = []         # (last reply before, first reply after)
threads = []
t_end = time.time() + max_seconds
say(f'watching for {cycles} cable cycles, at most {max_seconds:.0f} s')

while len(outages) < cycles and time.time() < t_end:
    ready, _, _ = select.select([ping.stdout], [], [], 0.5)
    if ready:
        line = ping.stdout.readline()
        if not line:
            break
        m = reply.match(line)
        if m:
            t = float(m.group(1))
            if out_since is not None:
                outages.append((out_since, t))
                n = len(outages)
                say(f'cycle {n}: no reply for {t - out_since:.1f} s, then a reply')
                th = threading.Thread(target=after_cycle, args=(n, t))
                th.start()
                threads.append(th)
                out_since = None
            last = t
            continue
    if last is not None and out_since is None and time.time() - last > GAP:
        out_since = last
        say(f'outage {len(outages) + 1} begins (last reply {time.time() - last:.1f} s ago)')

ping.terminate()
for th in threads:
    th.join(75)

# Match the driver's link lines to the cycles.
text = run(LINES, 60) or ''
events = []
for line in text.splitlines():
    m = re.match(r'(\d+) .*XenonEthernet: Link (up|down) \((\d+)\)', line)
    if m:
        events.append((int(m.group(1)) - offset, m.group(2), int(m.group(3)), line))
fails = 0
if len(outages) < cycles:
    say(f'FAIL only {len(outages)} of {cycles} cycles seen within {max_seconds:.0f} s')
    fails += 1
for n, (before, back) in enumerate(outages, 1):
    downs = [e for e in events if e[1] == 'down' and before - 2 <= e[0] <= back + 1]
    ups = [e for e in events if e[1] == 'up' and downs and downs[0][0] <= e[0] <= back + 1.5]
    ssh_back = results.get(n, (None, ''))[0]
    if not downs or not ups:
        say(f'CYCLE {n} FAIL: link lines down={len(downs)} up={len(ups)} between {before:.1f} and {back:.1f}')
        fails += 1
        continue
    t_down, t_up = downs[0][0], ups[-1][0]
    down_delay = t_down - before
    reply_after_up = back - t_up
    ssh_after_up = (ssh_back - t_up) if ssh_back else None
    ok = down_delay <= 3 and reply_after_up <= 10 and ssh_after_up is not None and ssh_after_up <= 30
    fails += 0 if ok else 1
    say(f'CYCLE {n} {"ok" if ok else "FAIL"}: out {back - before:.1f} s; link down logged {down_delay:+.1f} s '
        f'after the last reply; link up logged, first reply {reply_after_up:.1f} s later, SSH '
        f'{"never" if ssh_after_up is None else f"{ssh_after_up:.1f} s"} later; '
        f'lines down={len(downs)} up={len(ups)}')
last_counts = results[max(results)][1] if results else ''
say(f'SUMMARY cycles={len(outages)} fails={fails} counts at the end: {last_counts}')
sys.exit(1 if fails else 0)
