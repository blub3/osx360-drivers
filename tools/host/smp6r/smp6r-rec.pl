#!/usr/bin/perl
# smp6r-rec.pl OUT [MINUTES] [ssoff]: runs ON THE XBOX as root (it reads /dev/kmem). Writes one line a
# second to OUT and fsyncs it, so the last line survives a hang. Each line: the Xbox's time,
# hw.availcpu, each processor's external-interrupt and decrementer counts (per_proc + 0x814 and
# + 0x824; per_proc of processor n is the word at PerProcTable + n*16 + 0x0C, PerProcTable at
# 0x365000 in Tiger's 10.4.11 kernel, MD5 def99c6e...), and ss=N, the number of ScreenSaverEngine
# processes, with ssp=pid<ppid:stat,... when N > 0 (added 2026-12-08 after the 04:58 trial left open
# whether 12.7 minutes of ss=1 were relaunches or one engine that did not die).
# Stops after MINUTES (default 75). Reads only; changes nothing in the kernel. With 'ssoff' it
# also stops ScreenSaverEngine the second it is seen (killall, as root) and writes an SSKILL line:
# the trial with the screen saver kept off, without knowing which per-host setting it reads.
use strict; use warnings; use IO::Handle; use Fcntl; use Time::HiRes qw(time sleep);
my ($out, $min, $mode) = @ARGV; die "usage: smp6r-rec.pl OUT [MINUTES] [ssoff]\n" unless $out; $min ||= 75;
my $ssoff = (defined $mode && $mode eq 'ssoff') ? 1 : 0;
open(my $k, '<', '/dev/kmem') or die "kmem: $!\n";
sub rd { my $a = shift; sysseek($k, $a, 0) or return -1; my $b = '';
         return -1 unless (sysread($k, $b, 4) || 0) == 4; return unpack('N', $b); }
my @pp = map { rd(0x365000 + $_ * 16 + 0x0C) } 0 .. 5;
sysopen(my $o, $out, O_WRONLY | O_APPEND | O_CREAT, 0644) or die "$out: $!\n";
sub put { syswrite($o, $_[0]); $o->sync; }
put(sprintf("START %s pid %d ssoff %d per_proc %s\n", scalar(localtime), $$, $ssoff, join(',', map { sprintf('0x%x', $_) } @pp)));
my $end = time + $min * 60; my $next = int(time) + 1;
while (time < $end) {
    my $s = $next - time; sleep($s) if $s > 0; $next++;
    my @t = localtime;
    my $c = join(' ', map { "c$_=" . rd($pp[$_] + 0x814) . '/' . rd($pp[$_] + 0x824) } 0 .. 5);
    my $av = `/usr/sbin/sysctl -n hw.availcpu`; chomp $av;
    my @sp = map { /^\s*(\d+)\s+(\d+)\s+(\S+)\s+ScreenSaverEngi/ ? ("$1<$2:$3") : () } `/bin/ps -axco pid,ppid,stat,command`;
    my $ss = scalar @sp;   # ssp= pid<ppid:stat of each: a relaunch shows as a new pid, a stuck engine as the same one
    # kw= added 2026-12-09 (the lead's suggestion after 08:02): Tiger's TLB-invalidate lock word at 0x5180
    # (1 = held, 0 = free; kwread.pl says where it is), read last so that it is the newest value of the line;
    # at the end of the line so that smp6r-check.py's parse (av= ... ss=) is unchanged
    my $kw = rd(0x5180);
    put(sprintf("%02d:%02d:%02d av=%s %s ss=%d%s kw=%x\n", $t[2], $t[1], $t[0], $av, $c, $ss, $ss ? ' ssp=' . join(',', @sp) : '', $kw & 0xffffffff));
    if ($ssoff && $ss) {
        system('/usr/bin/killall', 'ScreenSaverEngine');
        put(sprintf("SSKILL %02d:%02d:%02d exit %d\n", $t[2], $t[1], $t[0], $? >> 8));
    }
    if ($t[0] % 10 == 0) {   # every 10 s: the fault and page-in counts (the dcbz patcher works on faults)
        my %v = map { /^"?([^":]+)"?:\s+(\d+)/ ? ($1 => $2) : () } `/usr/bin/vm_stat`;
        # free= and wired= added 2026-12-09 (the lead's point 4): the pages free and wired down, at the end
        put(sprintf("VM %02d:%02d:%02d faults=%s cow=%s zerofill=%s pageins=%s pageouts=%s free=%s wired=%s\n",
            $t[2], $t[1], $t[0],
            map { defined $v{$_} ? $v{$_} : '-' } ('Translation faults', 'Pages copy-on-write',
                'Pages zero filled', 'Pageins', 'Pageouts', 'Pages free', 'Pages wired down')));
        # every 10 s: the SMC's temperatures (hundredths of a degree C) as XenonSMC's sensor poll left them
        # (XenonSMCSensorPoll, rfsen); '-' when there is no poll (smp6c). Added 2026-12-08 after K1: the
        # three rfsen hangs left no temperatures. ioreg only reads properties.
        my %s = map { /"(SMCTemp(?:CPU|GPU|EDRAM|Chassis)|SMCFanTargetRaw|SMCSensorReplies)" = (\d+)/ ? ($1 => $2) : () }
                `/usr/sbin/ioreg -c XenonSMC -w0`;
        put(sprintf("TEMP %02d:%02d:%02d cpu=%s gpu=%s edram=%s chassis=%s fan=%s replies=%s\n", $t[2], $t[1], $t[0],
            map { defined $s{$_} ? $s{$_} : '-' } ('SMCTempCPU', 'SMCTempGPU', 'SMCTempEDRAM', 'SMCTempChassis',
                'SMCFanTargetRaw', 'SMCSensorReplies')));
    }
    $next = int(time) + 1 if time > $next + 5;   # after a stall: the stall shows as a gap
}
put('END ' . scalar(localtime) . "\n");
