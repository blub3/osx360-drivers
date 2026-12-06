#!/usr/bin/perl -w
# NW-3 test tool, runs on the Xbox as root: sends one ARP reply through BPF with the header
# complete, so that its source MAC is one the console does not have.
#
#   nw3-arp.pl IF SENDER-MAC SENDER-IP TARGET-MAC TARGET-IP
#
# Example (nw3-test.sh, part promisc): "192.168.178.250 is at 02:00:00:4e:33:01", sent to the
# test host. The host's neighbour entry then points at that MAC, and the switch learns the
# MAC on the console's port, so the host's pings to the address reach the console's port
# with a destination MAC the controller must drop unless it is in promiscuous mode.
# One frame; nothing is left behind on the console.
use strict;

my ($if, $smac, $sip, $tmac, $tip) = @ARGV;
die "usage: nw3-arp.pl IF SENDER-MAC SENDER-IP TARGET-MAC TARGET-IP\n" unless defined $tip;

sub mac {
  my @b = split /:/, $_[0];
  die "bad MAC $_[0]\n" unless @b == 6 && !grep { !/^[0-9a-fA-F]{1,2}$/ } @b;
  return pack('C6', map { hex } @b);
}
sub ip4 {
  my @b = split /\./, $_[0];
  die "bad address $_[0]\n" unless @b == 4 && !grep { !/^\d{1,3}$/ || $_ > 255 } @b;
  return pack('C4', @b);
}

# Ethernet header, then the ARP reply: hardware 1 (Ethernet), protocol 0x0800, lengths 6
# and 4, operation 2 (reply). Padded to 60 bytes, the minimum frame without its FCS.
my $frame = mac($tmac) . mac($smac) . pack('n', 0x0806)
  . pack('nnCCn', 1, 0x0800, 6, 4, 2)
  . mac($smac) . ip4($sip) . mac($tmac) . ip4($tip);
$frame .= "\0" x (60 - length $frame);

# NW3_ARP_DUMP=1: print the frame in hexadecimal and send nothing.
if ($ENV{NW3_ARP_DUMP}) {
  print unpack('H*', $frame), "\n";
  exit 0;
}

my $fh;
for my $n (0 .. 15) {
  last if open($fh, '+<', "/dev/bpf$n");
  undef $fh;
}
die "no free /dev/bpf device\n" unless $fh;
binmode $fh;

# BIOCSETIF = _IOW('B', 108, struct ifreq): the name in 16 bytes, then a 16-byte union.
ioctl($fh, 0x8020426C, pack('a16 x16', $if)) or die "BIOCSETIF $if: $!\n";
# BIOCSHDRCMPLT = _IOW('B', 117, u_int): keep the frame's own source MAC.
ioctl($fh, 0x80044275, pack('L', 1)) or die "BIOCSHDRCMPLT: $!\n";

my $w = syswrite($fh, $frame);
die "write: $!\n" unless defined $w && $w == length $frame;
close $fh;
print "sent $w bytes on $if: $sip is at $smac, to $tip ($tmac)\n";
