#!/usr/bin/perl
# l3v-probe.pl (platform, 2026-12-27): runs ON THE XBOX as root (sudo perl l3v-probe.pl), copied there by
# l3v-check.sh and l3v-soak.sh. One pass, reads only, about 2 s. It prints KEY lines that l3v-judge.py judges
# (rows 224 and 226 of coordination/xbox/queue.md; docs/platform-log.md, 2026-12-27 "AltiVec towards the default").
#   BOOT epoch | NCPU ncpu availcpu | VECTORUNIT n | KERNEL md5-of-/mach_kernel
#   ASKED optaltivec n|absent commpage 0x........ commpageav 0x.. gestalt 0x........|unread   (as avspeed/asked.pl:
#                     what a program can ask; the l3q row)
#   FORMS name=n ... | FORMS absent   XenonAltiVecForms (0.0.5d32: the emulated words by form)
#   SIG lowGlo's 8 bytes at 0x5000 ('Hagfish ' proves the /dev/kmem path, as kwread.pl)
#   RNCPUS real_ncpus | PPE i vaddr cpu_number pf.Available   (i = 0 to 3, from PerProcTable)
#   AV name value     every numeric XenonAltiVec* property of XenonPE
#   KEY name Yes|No   XenonAltiVecEmulate, XenonAltiVecColdEmulate, XenonSMPThread1 to 5, XenonSMPDeferStart
#   LOG source installed n notinst n coldoff n   (source dmesg, or syslog: this boot's lines of system.log)
#   LOGLINE text      the first "hook installed" line seen
#   ILLEGAL n         lines with "Illegal instruction" in this boot's system.log and in dmesg
#   CRASH files n bytes n badinstr n             (every *.crash.log: the count of EXC_BAD_INSTRUCTION)
#   PANIC 0|1 | GUI name=pid ... | KEXT the XenonPlatform line | VM free n wired n
#   TEMP cpu gpu edram chassis   (hundredths of a degree C, XenonSMC's sensor poll; '-' without it)
#   END
# Addresses (Tiger 10.4.11's mach_kernel, MD5 def99c6ef0231ea3c2a627dd26201371; nm on the G5's copy, 2026-12-27):
#   _real_ncpus 0x003622e4, _PerProcTable 0x00365000 (16 bytes an entry, ppe_vaddr at +0xC: exception.h and the
#   kernel's own toss_live_vec), pf.Available at per_proc + 0xA0 (start.s's notFirst: lwz r17,0xa0(r30), ori
#   r17,r17,1, stw r17,0xa0(r30)), cpu_number at + 0 (16 bits). The judge trusts these reads only when KERNEL is
#   that MD5. Dry runs only: KMEM, SYSLOG, KERNELFILE, CRASHGLOB, PANICLOG, COMMPAGEFILE name other files (l3v/dry/).
use strict; use warnings; use Time::Local;
$| = 1;
my $kmemf = $ENV{KMEM} || '/dev/kmem';
my $syslog = $ENV{SYSLOG} || '/var/log/system.log';
my $kfile = $ENV{KERNELFILE} || '/mach_kernel';
my $crashglob = $ENV{CRASHGLOB} || '/Library/Logs/CrashReporter/*.crash.log /Users/*/Library/Logs/CrashReporter/*.crash.log';
my $paniclog = $ENV{PANICLOG} || '/Library/Logs/panic.log';
sub one { my $v = `$_[0]`; $v = '' unless defined $v; chomp $v; $v =~ s/\s+$//; return $v; }
print "PROBE l3v-probe 1 ", scalar(localtime), "\n";
my $bt = one('sysctl -n kern.boottime'); $bt = $bt =~ /sec = (\d+)/ ? $1 : $bt =~ /^(\d+)/ ? $1 : 'unread';   # either form
print "BOOT $bt\n";
printf "NCPU %s %s\n", one('sysctl -n hw.ncpu'), one('sysctl -n hw.availcpu');
printf "VECTORUNIT %s\n", one('sysctl -n hw.vectorunit');
my $km = one("md5 -q $kfile 2>/dev/null"); print "KERNEL ", ($km ne '' ? $km : 'none'), "\n";
{   # the commpage (0xFFFF8020 the capabilities word, 0xFFFF8024 the AltiVec byte), hw.optional.altivec, Gestalt 'ppcf'
    my ($cw, $cb);
    if ($ENV{COMMPAGEFILE}) {
        open(my $f, '<', $ENV{COMMPAGEFILE}) or die "COMMPAGEFILE: $!"; binmode $f; local $/; my $b = <$f>; close $f;
        ($cw, $cb) = (unpack('H8', substr($b, 0x20, 4)), unpack('H2', substr($b, 0x24, 1)));
    } else {
        $cw = unpack('H8', unpack('P4', pack('L', 0xFFFF8020))); $cb = unpack('H2', unpack('P1', pack('L', 0xFFFF8024)));
    }
    my $opt = one('sysctl -n hw.optional.altivec 2>/dev/null');
    my $ge = one(q{python -c 'import gestalt; print "0x%08x" % gestalt.gestalt("ppcf")' 2>/dev/null});
    printf "ASKED optaltivec %s commpage 0x%s commpageav 0x%s gestalt %s\n", ($opt ne '' ? $opt : 'absent'), $cw, $cb,
           ($ge =~ /^0x[0-9a-f]{8}$/ ? $ge : 'unread');
}
my $k;
if (open($k, '<', $kmemf)) {
    my $rd = sub { my ($a, $n) = @_; sysseek($k, $a, 0) or return undef; my $b = '';
                   return undef unless (sysread($k, $b, $n) || 0) == $n; return $b; };
    my $w = sub { my $b = $rd->($_[0], 4); return defined $b ? unpack('N', $b) : undef; };
    my $sig = $rd->(0x5000, 8);
    print "SIG ", (defined $sig ? "'$sig'" : 'read-failed'), "\n";
    my $n = $w->(0x003622e4);
    print "RNCPUS ", (defined $n ? $n : 'read-failed'), "\n";
    for my $i (0 .. 3) {
        my $va = $w->(0x00365000 + 16 * $i + 0xC);
        if (!defined $va) { print "PPE $i read-failed\n"; next; }
        if ($va == 0) { printf "PPE %d 0x00000000 - -\n", $i; next; }
        my $c = $rd->($va, 2); my $pf = $w->($va + 0xA0);
        printf "PPE %d 0x%08x %s %s\n", $i, $va, (defined $c ? unpack('n', $c) : 'read-failed'),
               (defined $pf ? sprintf('0x%08x', $pf) : 'read-failed');
    }
    close($k);
} else { print "SIG open-failed\nRNCPUS read-failed\n"; }
my $forms = 'absent';
for (`ioreg -c XenonPE -w0`) {
    if (/"XenonAltiVecForms" = \{(.*)\}/) { my %f = $1 =~ /"(\w+)"=(\d+)/g;
        $forms = join(' ', map { "$_=$f{$_}" } sort keys %f) || 'none'; next; }
    if (/"(XenonAltiVec\w+)" = (\d+)/) { print "AV $1 $2\n"; next; }
    if (/"(XenonAltiVec\w+|XenonSMPThread[1-5]|XenonSMPDeferStart)" = (Yes|No)/) { print "KEY $1 $2\n"; }
}
print "FORMS $forms\n";
# this boot's lines: dmesg is the kernel's own buffer (its start may be lost: CLAUDE.md rule 12 on l3s), and
# system.log's lines stamped at or after the boot (Tiger's syslog has no year: the current one, or the one before)
my @now = localtime;
my %mon = (Jan => 0, Feb => 1, Mar => 2, Apr => 3, May => 4, Jun => 5, Jul => 6, Aug => 7, Sep => 8, Oct => 9, Nov => 10, Dec => 11);
my ($first, %c) = ('');
sub count { my ($src, $l) = @_;
    if ($l =~ /AltiVec emulation hook installed/) { $c{$src}{i}++; $first = $l if $first eq ''; }
    $c{$src}{n}++ if $l =~ /AltiVec emulation not installed/;
    $c{$src}{o}++ if $l =~ /AltiVec cold path off/;
    $c{$src}{x}++ if $l =~ /Illegal instruction/; }
count('dmesg', $_) for `dmesg 2>/dev/null`;
if (open(my $s, '<', $syslog)) {
    while (my $l = <$s>) {
        next unless $l =~ /^(\w{3}) +(\d+) (\d\d):(\d\d):(\d\d) /;
        next unless exists $mon{$1};
        my $t = eval { timelocal($5, $4, $3, $2, $mon{$1}, $now[5]) }; next unless defined $t;
        $t = eval { timelocal($5, $4, $3, $2, $mon{$1}, $now[5] - 1) } if $t > time + 86400;
        next unless defined $t && $bt =~ /^\d+$/ && $t >= $bt;
        count('syslog', $l);
    }
    close($s);
}
for my $src ('dmesg', 'syslog') {
    printf "LOG %s installed %d notinst %d coldoff %d\n", $src, map { $c{$src}{$_} || 0 } ('i', 'n', 'o');
}
printf "ILLEGAL %d\n", ($c{syslog}{x} || 0) + ($c{dmesg}{x} || 0);
chomp $first; $first =~ s/\s+$//; print "LOGLINE $first\n" if $first ne '';
my ($files, $bytes, $bad) = (0, 0, 0);
for my $f (map { glob($_) } split(' ', $crashglob)) {
    next unless -f $f; $files++; $bytes += -s $f;
    if (open(my $h, '<', $f)) { while (<$h>) { $bad++ if /EXC_BAD_INSTRUCTION/; } close($h); }
}
print "CRASH files $files bytes $bytes badinstr $bad\n";
print "PANIC ", (-e $paniclog ? 1 : 0), "\n";
my %pid;
for (`ps -axco pid,command`) { $pid{$2} = $1 if /^\s*(\d+)\s+(WindowServer|loginwindow|Dock|Finder)\s*$/; }
print "GUI ", join(' ', map { "$_=" . (defined $pid{$_} ? $pid{$_} : 'none') } qw(WindowServer loginwindow Dock Finder)), "\n";
my ($kx) = grep { /osx360\.XenonPlatform / } `kextstat`; $kx = '' unless defined $kx; chomp $kx; $kx =~ s/^\s+//;
print "KEXT $kx\n";
my %v = map { /^"?([^":]+)"?:\s+(\d+)/ ? ($1 => $2) : () } `vm_stat`;
printf "VM free %s wired %s\n", map { defined $v{$_} ? $v{$_} : '-' } ('Pages free', 'Pages wired down');
my %t = map { /"(SMCTemp(?:CPU|GPU|EDRAM|Chassis))" = (\d+)/ ? ($1 => $2) : () } `ioreg -c XenonSMC -w0`;
printf "TEMP %s %s %s %s\n", map { defined $t{$_} ? $t{$_} : '-' } ('SMCTempCPU', 'SMCTempGPU', 'SMCTempEDRAM', 'SMCTempChassis');
print "END\n";
