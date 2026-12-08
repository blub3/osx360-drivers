#!/usr/bin/perl
# sigterm.pl OUT HH:MM:SS: at that time, one killall ScreenSaverEngine (root, SIGTERM), the PIDs every 0.25 s for 3 s,
# then one killall a second for 60 s, as the recorder did on 2026-12-08 morning; each line with the time and the PIDs.
use strict; use warnings; use IO::Handle; use Time::HiRes qw(time sleep);
my ($out, $at) = @ARGV; open(my $o, ">>", $out) or die; $o->autoflush(1);
sub ts { my $t = time; my @l = localtime($t); sprintf("%02d:%02d:%02d.%02d", @l[2,1,0], int(($t - int($t)) * 100)); }
sub pids { my @p; for (`/bin/ps -axc -o pid,ppid,stat,command`) { push @p, "$1<$2:$3" if /^\s*(\d+)\s+(\d+)\s+(\S+)\s+ScreenSaverEngi/; } join(" ", @p) || "none"; }
my ($h, $m, $s) = split /:/, $at; my @n = localtime; my $wait = ($h * 3600 + $m * 60 + $s) - ($n[2] * 3600 + $n[1] * 60 + $n[0]);
print $o ts() . " waiting $wait s; now " . pids() . "\n"; sleep($wait) if $wait > 0;
print $o ts() . " before: " . pids() . "\n";
system("/usr/bin/killall", "ScreenSaverEngine"); print $o ts() . " killall exit " . ($? >> 8) . "\n";
for (1 .. 12) { sleep 0.25; print $o ts() . " " . pids() . "\n"; }
for (1 .. 60) { system("/usr/bin/killall", "ScreenSaverEngine"); my $e = $? >> 8; sleep 1; print $o ts() . " killall exit $e; " . pids() . "\n"; }
print $o ts() . " end: " . pids() . "\n";
