#!/usr/bin/perl
# kwread.pl [INTERVAL_S] [MINUTES]: runs ON THE XBOX as root, its output read over SSH by smp6r-run.sh
# (the KW stream). Reads Tiger's TLB-invalidate lock word through /dev/kmem every INTERVAL_S seconds
# (default 0.5) and prints one line per read: "KW hh:mm:ss.mmm WORD", WORD in hex (1 = held, 0 = free,
# ffffffff = the read failed). Added 2026-12-09 (the lead's suggestion after 08:02; docs/platform-log.md,
# "two, then three processors", the addendum of 08:3x): a holder stuck at tlbsync leaves the word 1, and a
# reader that is still alive at a hang shows it in its last lines.
# Where the word is (Tiger 10.4.11's mach_kernel, MD5 def99c6e...): hw_rem_map, handlePF and hw_protect_gv
# take it with lwarx/stwcx. at 0x5180 (li rN,0x5180) and free it with stw 0 to 0x5180; the holder stores 1.
# The kernel maps low memory one to one; the first line checks that: lowGlo's verification code at 0x5000
# ("SIG ..." should read 'Hagfish '). /dev/kmem's read path (mmrw minor 1: offsets above 0xfff, kernacc ->
# pmap_find_phys(kernel_pmap), uiomove64) takes no TLB-invalidate lock; smp6r-rec.pl uses the same path.
# Reads only. No busy loop: it sleeps between reads. Ends after MINUTES (default 480) or when stdout closes.
use strict; use warnings; use Time::HiRes qw(time sleep);
my ($iv, $min) = @ARGV; $iv = 0.5 unless defined $iv && $iv >= 0.1; $min ||= 480;
$SIG{PIPE} = sub { exit 0 };
$| = 1;
open(my $k, '<', '/dev/kmem') or die "kmem: $!\n";
sub rdn { my ($a, $n) = @_; sysseek($k, $a, 0) or return undef; my $b = '';
          return undef unless (sysread($k, $b, $n) || 0) == $n; return $b; }
sub stamp { my $t = time; my @t = localtime($t); sprintf('%02d:%02d:%02d.%03d', $t[2], $t[1], $t[0], int(($t - int($t)) * 1000)); }
my $sig = rdn(0x5000, 8);
printf "SIG %s %s pid %d interval %.2f\n", stamp(), defined $sig ? "'" . $sig . "'" : 'read-failed', $$, $iv;
my $end = time + $min * 60;
while (time < $end) {
    my $w = rdn(0x5180, 4);
    printf "KW %s %x\n", stamp(), defined $w ? unpack('N', $w) : 0xffffffff;
    sleep($iv);
}
print "KWEND ", stamp(), "\n";
