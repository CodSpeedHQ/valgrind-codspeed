#!/usr/bin/perl
# Verify that a blocking syscall on the main thread is not charged to
# worker_fn on the worker thread when worker_fn runs while main is blocked.

use strict;
use warnings;

my $prefix = $ARGV[0] or die "usage: $0 <out-prefix>\n";
my @files = sort glob("$prefix*");
die "no output files matching $prefix*\n" unless @files;

my ($events_idx_syscount, $events_idx_systime);
my $worker_syscount = 0;
my $worker_systime  = 0;
my $max_systime     = 0;
my $worker_thread_systime = 0;
my $found_worker = 0;

for my $file (@files) {
    open(my $fh, '<', $file) or die "$file: $!\n";
    my ($file_systime, $saw_worker, $in_worker, $skip_next_cost) = (0, 0, 0, 0);
    while (<$fh>) {
        chomp;
        if (/^events:\s*(.+)$/) {
            my @ev = split /\s+/, $1;
            for my $i (0 .. $#ev) {
                $events_idx_syscount = $i if $ev[$i] eq 'sysCount';
                $events_idx_systime  = $i if $ev[$i] eq 'sysTime';
            }
        } elsif (/^summary:\s*(.+)$/) {
            my @v = split /\s+/, $1;
            if (defined $events_idx_systime) {
                $file_systime = $v[$events_idx_systime] // 0;
                $max_systime = $file_systime if $file_systime > $max_systime;
            }
        } elsif (/^fn=(.*)$/) {
            my $fn = $1;
            $in_worker = ($fn =~ /\bworker_fn\b/) ? 1 : 0;
            $saw_worker = 1 if $in_worker;
            $found_worker = 1 if $in_worker;
            $skip_next_cost = 0;
        } elsif (/^\s*$/) {
            $in_worker = 0;
            $skip_next_cost = 0;
        } elsif (/^calls=/) {
            # The cost line immediately following calls= is an inclusive
            # call-edge cost, not a self cost of worker_fn.
            $skip_next_cost = 1;
        } elsif (/^(?:cfn|cob|cfi|cfl|ob|fi|fl|fe|jcnd|jump)=/) {
            next;
        } elsif ($in_worker && /^(?:\*|[+-]?\d+|0x[0-9a-fA-F]+)\s+(.+)$/) {
            if ($skip_next_cost) {
                $skip_next_cost = 0;
                next;
            }
            my @v = split /\s+/, $1;
            $worker_syscount += $v[$events_idx_syscount] // 0;
            $worker_systime  += $v[$events_idx_systime]  // 0;
        }
    }
    close($fh);
    $worker_thread_systime = $file_systime if $saw_worker;
}

die "sysCount/sysTime events not found\n"
    unless defined $events_idx_syscount && defined $events_idx_systime;
die "worker_fn not found in callgrind output\n"
    unless $found_worker;

if ($worker_syscount != 0 || $worker_systime != 0) {
    print "FAIL: worker_fn charged sysCount=$worker_syscount sysTime=$worker_systime\n";
    exit 1;
}
if ($max_systime < 10000 || $worker_thread_systime >= 10000) {
    print "FAIL: unexpected thread sysTime (max=$max_systime worker_thread=$worker_thread_systime)\n";
    exit 1;
}
print "OK: worker_fn sysCount=0 sysTime=0\n";
