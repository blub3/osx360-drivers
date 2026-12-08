#!/usr/bin/perl
# sse-trace.pl OUT [WAITMIN]: who starts ScreenSaverEngine, and which preference files are read when it starts
# (platform, 2026-12-08). Runs ON THE XBOX as root. Reads only.
#   - waits until IOHIDSystem's HIDIdleTime passes 1140 s (60 s before Tiger's 20-minute start), checking every 5 s;
#   - then runs `fs_usage -w -f filesys` and keeps only the lines that name screensaver or ByHost (OUT.fs);
#   - polls `ps` every 0.2 s and writes each new ScreenSaverEngine's pid, ppid and its parent's command (OUT.ps, the first 5);
#   - stops fs_usage 60 s after the first ScreenSaverEngine, or after WAITMIN minutes (default 40) without one.
use strict; use warnings; use Time::HiRes qw(time sleep);
my ($out, $wait) = @ARGV; die "usage: sse-trace.pl OUT [WAITMIN]\n" unless $out; $wait ||= 40;
my $end = time + $wait * 60;
sub idle { my $l = `/usr/sbin/ioreg -c IOHIDSystem`; return $l =~ /"HIDIdleTime" = (\d+)/ ? int($1 / 1e9) : -1; }
sub ts { my @t = localtime; sprintf("%02d:%02d:%02d", @t[2, 1, 0]); }
open(my $p, '>>', "$out.ps") or die "$out.ps: $!\n"; select((select($p), $| = 1)[0]);
print $p ts() . " waiting; idle " . idle() . " s\n";
while (time < $end) { last if idle() >= 1140; sleep 5; }
print $p ts() . " idle " . idle() . " s: fs_usage starts\n";
system("/usr/bin/fs_usage -w -f filesys 2>&1 | /usr/bin/grep -i -e screensaver -e byhost > '$out.fs' &");
my (%seen, $first, $n);
while (time < $end) {
    for (`/bin/ps -axww -o pid,ppid,command`) {
        next unless /^\s*(\d+)\s+(\d+)\s+(.*ScreenSaverEngine.*)$/;
        next if $seen{$1}++ || $n >= 5;
        my ($pid, $ppid, $cmd) = ($1, $2, $3);
        my $par = `/bin/ps -ww -o command= -p $ppid`; chomp $par;
        printf $p "%s pid %d ppid %d (%s): %s\n", ts(), $pid, $ppid, $par, $cmd;
        $n++; $first ||= time;
    }
    last if $first && time > $first + 60;
    sleep 0.2;
}
system('/usr/bin/killall', 'fs_usage');
print $p ts() . " end: " . ($first ? "$n seen" : "none seen") . "\n";
