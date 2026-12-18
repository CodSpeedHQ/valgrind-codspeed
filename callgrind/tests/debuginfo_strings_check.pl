#!/usr/bin/perl
# Check that every F() function of debuginfo_strings.c resolves to its full
# name, to debuginfo_strings.c, and to the line of its F().
# Usage: debuginfo_strings_check.pl <source> <callgrind-output>
# Needs --compress-strings=no --compress-pos=no --dump-line=yes.

use strict;
use warnings;

my ($src, $out) = @ARGV;
die "usage: $0 <source> <callgrind-output>\n" unless defined $out;

open(my $fh, '<', $src) or die "$src: $!\n";
my ($suffix, %line_of);
while (<$fh>) {
    $suffix = $1 if /^#define NAME\(n\) debuginfo_strings_fn_##n##_(\w+)$/;
    $line_of{$1} = $. if /^F\((\d+),/;
}
close($fh);
die "no NAME macro in $src\n" unless defined $suffix;

# File and cost-line positions of each fn= block. Header lines (fi=, cfn=,
# calls=, ...) carry no cost; the cost line after calls= is the call site.
my (%file_of, %pos_of, $file, $fn);
open($fh, '<', $out) or die "$out: $!\n";
while (<$fh>) {
    chomp;
    if (/^fl=(.*)$/) {
        $file = $1;
    } elsif (/^fn=(.*)$/) {
        $fn = $1;
        $file_of{$fn} = $file;
        $pos_of{$fn} //= [];
    } elsif (/^\w+=/) {
    } elsif (defined $fn && /^(\d+) /) {
        push @{$pos_of{$fn}}, $1;
    }
}
close($fh);

my (@missing, @wrong_file, @wrong_line);
for my $n (sort { $a <=> $b } keys %line_of) {
    my $name = "debuginfo_strings_fn_${n}_$suffix";
    if (!exists $pos_of{$name}) {
        push @missing, $n;
        next;
    }
    push @wrong_file, "$n: $file_of{$name}"
        unless ($file_of{$name} // '') =~ m{(^|/)debuginfo_strings\.c$};
    my @pos = @{$pos_of{$name}};
    push @wrong_line, "$n: [@pos], expected $line_of{$n}"
        if !@pos || grep { $_ != $line_of{$n} } @pos;
}
push @wrong_file, "main: " . ($file_of{main} // 'missing')
    unless ($file_of{main} // '') =~ m{(^|/)debuginfo_strings\.c$};

sub report {
    my ($what, @bad) = @_;
    if (@bad) {
        print "$what: " . @bad . " wrong, first: $bad[0]\n";
    } else {
        print "$what: ok\n";
    }
}
report("names", map { "fn $_ missing" } @missing);
report("files", @wrong_file);
report("lines", @wrong_line);
