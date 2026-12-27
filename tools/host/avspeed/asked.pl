#!/usr/bin/perl
# asked.pl (platform, 2026-12-27): runs ON THE XBOX as any user, copied there by av-speed.sh. Prints one line with
# what a program can ASK about AltiVec, and whether Tiger gives a process the vector unit (the l3q question, the queue
# row of l3q: "AltiVec usable but not advertised"; docs/platform-log.md, 2026-12-27, entry A):
#   ASKED vectorunit N optaltivec N|absent commpage 0x........ commpageav 0x.. gestalt 0x........|unread
#         uniton N|absent tbfrequency N
# vectorunit   sysctl hw.vectorunit (kern_mib.c:268-269; XenonPlatform 0.0.5d32 answers 0 with its key on)
# optaltivec   sysctl hw.optional.altivec: registered only when the commpage's kHasAltivec is set (kern_mib.c:386-393)
# commpage     the word at 0xFFFF8020 (_COMM_PAGE_CPU_CAPABILITIES, commpage.c:608), read by Perl's "P" unpack
# commpageav   the byte at 0xFFFF8024 (_COMM_PAGE_ALTIVEC, commpage.c:610-611)
# gestalt      Gestalt('ppcf') by Tiger's Python 2.3 gestalt module (closed source: what it reads is not known)
# uniton       XenonPlatform's XenonAltiVecUnitOn (0.0.5d32: pfAltivec in SPRG2's feature word); absent before d32
# Dry runs only: COMMPAGEFILE names a file holding the commpage from 0xFFFF8000 (l3v/dry/make-case.py).
use strict; use warnings;
sub one { my $v = `$_[0]`; $v = '' unless defined $v; chomp $v; $v =~ s/\s+$//; return $v; }
my ($cw, $cb);
if ($ENV{COMMPAGEFILE}) {
    open(my $f, '<', $ENV{COMMPAGEFILE}) or die "COMMPAGEFILE: $!";
    binmode $f; local $/; my $b = <$f>; close $f;
    ($cw, $cb) = (unpack('H8', substr($b, 0x20, 4)), unpack('H2', substr($b, 0x24, 1)));
} else {
    $cw = unpack('H8', unpack('P4', pack('L', 0xFFFF8020)));
    $cb = unpack('H2', unpack('P1', pack('L', 0xFFFF8024)));
}
my $opt = one('sysctl -n hw.optional.altivec 2>/dev/null');
my $ge = one(q{python -c 'import gestalt; print "0x%08x" % gestalt.gestalt("ppcf")' 2>/dev/null});
my $uo = '';
for (`ioreg -c XenonPE -w0`) { if (/"XenonAltiVecUnitOn" = (\d+)/) { $uo = $1; last; } }
printf "ASKED vectorunit %s optaltivec %s commpage 0x%s commpageav 0x%s gestalt %s uniton %s tbfrequency %s\n",
       one('sysctl -n hw.vectorunit'), ($opt ne '' ? $opt : 'absent'), $cw, $cb, ($ge =~ /^0x[0-9a-f]{8}$/ ? $ge : 'unread'),
       ($uo ne '' ? $uo : 'absent'), one('sysctl -n hw.tbfrequency 2>/dev/null') || 'unread';
