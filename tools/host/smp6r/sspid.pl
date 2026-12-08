#!/usr/bin/perl
# sspid.pl OUT SECONDS: every second, pid<ppid:stat of each ScreenSaverEngine process (by name, ps -c)
use strict; use warnings; use IO::Handle;
my ($out, $n) = @ARGV; open(my $o, ">>", $out) or die; $o->autoflush(1);
for (1 .. $n) {
  my @t = localtime; my @p;
  for (`/bin/ps -axc -o pid,ppid,stat,command`) { push @p, "$1<$2:$3" if /^\s*(\d+)\s+(\d+)\s+(\S+)\s+ScreenSaverEngi/; }
  printf $o "%02d:%02d:%02d %s\n", $t[2], $t[1], $t[0], join(" ", @p);
  sleep 1;
}
