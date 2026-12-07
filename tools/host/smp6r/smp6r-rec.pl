#!/usr/bin/perl
# smp6r-rec.pl OUT [MINUTES]: runs ON THE XBOX as root (it reads /dev/kmem). Writes one line a
# second to OUT and fsyncs it, so the last line survives a hang. Each line: the Xbox's time,
# hw.availcpu, each processor's external-interrupt and decrementer counts (per_proc + 0x814 and
# + 0x824; per_proc of processor n is the word at PerProcTable + n*16 + 0x0C, PerProcTable at
# 0x365000 in Tiger's 10.4.11 kernel, MD5 def99c6e...), and ss=1 if ScreenSaverEngine runs.
# Stops after MINUTES (default 75). Reads only; changes nothing in the kernel.
use strict; use warnings; use IO::Handle; use Fcntl; use Time::HiRes qw(time sleep);
my ($out, $min) = @ARGV; die "usage: smp6r-rec.pl OUT [MINUTES]\n" unless $out; $min ||= 75;
open(my $k, '<', '/dev/kmem') or die "kmem: $!\n";
sub rd { my $a = shift; sysseek($k, $a, 0) or return -1; my $b = '';
         return -1 unless (sysread($k, $b, 4) || 0) == 4; return unpack('N', $b); }
my @pp = map { rd(0x365000 + $_ * 16 + 0x0C) } 0 .. 5;
sysopen(my $o, $out, O_WRONLY | O_APPEND | O_CREAT, 0644) or die "$out: $!\n";
sub put { syswrite($o, $_[0]); $o->sync; }
put(sprintf("START %s pid %d per_proc %s\n", scalar(localtime), $$, join(',', map { sprintf('0x%x', $_) } @pp)));
my $end = time + $min * 60; my $next = int(time) + 1;
while (time < $end) {
    my $s = $next - time; sleep($s) if $s > 0; $next++;
    my @t = localtime;
    my $c = join(' ', map { "c$_=" . rd($pp[$_] + 0x814) . '/' . rd($pp[$_] + 0x824) } 0 .. 5);
    my $av = `/usr/sbin/sysctl -n hw.availcpu`; chomp $av;
    my $ss = grep { /^ScreenSaverEngine$/ } `/bin/ps -axco command`;
    put(sprintf("%02d:%02d:%02d av=%s %s ss=%d\n", $t[2], $t[1], $t[0], $av, $c, $ss));
    if ($t[0] % 10 == 0) {   # every 10 s: the fault and page-in counts (the dcbz patcher works on faults)
        my %v = map { /^"?([^":]+)"?:\s+(\d+)/ ? ($1 => $2) : () } `/usr/bin/vm_stat`;
        put(sprintf("VM %02d:%02d:%02d faults=%s cow=%s zerofill=%s pageins=%s pageouts=%s\n", $t[2], $t[1], $t[0],
            map { defined $v{$_} ? $v{$_} : '-' } ('Translation faults', 'Pages copy-on-write',
                'Pages zero filled', 'Pageins', 'Pageouts')));
    }
    $next = int(time) + 1 if time > $next + 5;   # after a stall: the stall shows as a gap
}
put('END ' . scalar(localtime) . "\n");
