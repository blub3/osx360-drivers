#!/usr/bin/perl
# ondisk.pl FILE RAWDEV OUT (platform, 2026-12-27): the file as it lies on the disk, read past the page cache.
#   The lead's question (a) after altivec's X4: XenonPE's dcbz patcher rewrites the file's pages in memory
#   (wrapPmapEnter, ml_phys_write by physical address). A read of FILE on the running Xbox returns those pages, so
#   its MD5 says nothing about the disk. This program asks Tiger for each 4 KiB page's place on the volume's
#   device (fcntl F_LOG2PHYS, 49: struct log2phys, pack(4): flags 4, contigbytes 8, devoffset 8 bytes; xnu-792
#   bsd/kern/kern_descrip.c case F_LOG2PHYS), reads that page from RAWDEV (the volume's raw device, e.g.
#   /dev/rdisk2s10: no buffer cache), and writes the pages in order to OUT, cut to FILE's size.
#   The MD5 of OUT against the G5's copy of the file is then the proof: equal means the disk is unchanged.
#   Needs root (sudo) for RAWDEV. Reads only; writes only OUT.
# Prints: ONDISK pages N bytes B cached <md5> disk <md5> pagesdiffer D primary0cache P0C primary0disk P0D
#   (pagesdiffer: pages where the cached read and the disk differ; primary0*: words of the dcbz patcher's
#   form (w & 0xFF0007FF) == 0x000007EC, which the original's dcbz 0x7C0007EC becomes).
# Dry run: ONDISK_MAP=FILE with lines "fileoffset devoffset" stands in for fcntl (tools/host/dcbz/dry/run-dry.sh).
use strict;
use Digest::MD5;
my ($file, $dev, $out) = @ARGV;
die "usage: ondisk.pl FILE RAWDEV OUT\n" unless defined $out;
die "STOP: $out exists\n" if -e $out;
my $PG = 4096;
open(my $f, '<', $file) or die "STOP: open $file: $!\n"; binmode $f;
open(my $d, '<', $dev) or die "STOP: open $dev: $!\n"; binmode $d;
open(my $o, '>', $out) or die "STOP: open $out: $!\n"; binmode $o;
my $size = -s $file;
my %map;
if (defined $ENV{ONDISK_MAP}) {
  open(my $m, '<', $ENV{ONDISK_MAP}) or die "STOP: map: $!\n";
  while (<$m>) { my ($a, $b) = split; $map{$a} = $b; }
}
sub devoff {
  my $off = shift;
  if (%map) { die "STOP: no map line for $off\n" unless exists $map{$off}; return $map{$off}; }
  sysseek($f, $off, 0) or die "STOP: seek $file $off: $!\n";
  my $buf = "\0" x 256;
  fcntl($f, 49, $buf) or die "STOP: F_LOG2PHYS at $off: $!\n";
  my ($fl, $chi, $clo, $dhi, $dlo) = unpack('N5', $buf);
  return $dhi * 4294967296 + $dlo;
}
sub p0 { my $s = shift; my $n = 0; for my $w (unpack('N*', $s)) { $n++ if ($w & 0xFF0007FF) == 0x000007EC; } return $n; }
my ($pages, $differ, $p0c, $p0d) = (0, 0, 0, 0);
my $mc = Digest::MD5->new; my $md = Digest::MD5->new;
for (my $off = 0; $off < $size; $off += $PG) {
  my $len = ($size - $off < $PG) ? $size - $off : $PG;
  sysseek($f, $off, 0) or die "STOP: seek $file: $!\n";
  my $c = ''; my $got = sysread($f, $c, $len); die "STOP: read $file at $off\n" unless defined $got && $got == $len;
  my $do = devoff($off);
  die "STOP: device offset $do at $off is not 512-aligned\n" if $do % 512;
  sysseek($d, $do, 0) or die "STOP: seek $dev $do: $!\n";
  my $p = ''; $got = sysread($d, $p, $PG); die "STOP: read $dev at $do\n" unless defined $got && $got == $PG;
  $p = substr($p, 0, $len);
  print $o $p; $mc->add($c); $md->add($p);
  $pages++; $differ++ if $c ne $p; $p0c += p0($c); $p0d += p0($p);
}
close $o or die "STOP: close $out: $!\n";
printf "ONDISK pages %d bytes %d cached %s disk %s pagesdiffer %d primary0cache %d primary0disk %d\n",
  $pages, $size, $mc->hexdigest, $md->hexdigest, $differ, $p0c, $p0d;
