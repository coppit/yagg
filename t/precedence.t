#!/usr/bin/perl

# yagg honors %left, %right, %nonassoc and %prec by rewriting the grammar
# into one nonterminal per precedence level. t/grammars/precedence.yg must
# give the same strings as t/grammars/precedence_levels.yg, which has the
# levels written out by hand, with no string twice. The counts are those of
# the strings that a bison parser built from precedence.yg accepts with a
# value that isn't negative, found by trying every string of that length.

use strict;
use warnings;

use Test::More;
use lib 't';
use Test::Utils;
use File::Spec::Functions qw( :ALL );
use File::Path qw( rmtree );

# yagg needs rsync only for a remote output directory
local $ENV{'YAGG_RSYNC'} = '';

my %bison_counts = ( 5 => 243, 7 => 3357 );

plan tests => 4 * scalar(keys %bison_counts) + 1;

diag "Generating, compiling, and running test generators. Please be patient...";

my $precedence = Build('t/grammars/precedence.yg', 'precedence');
my $levels = Build('t/grammars/precedence_levels.yg', 'levels');

is(Warnings('precedence'), '',
  'No ambiguity warning once precedence is applied');

foreach my $length (sort keys %bison_counts)
{
  SKIP:
  {
    skip("Couldn't build the generators", 4)
      unless defined $precedence && defined $levels;

    my @strings = Strings($precedence, $length);
    my @expected = Strings($levels, $length);

    is(scalar @strings, $bison_counts{$length},
      "precedence.yg gives bison's $bison_counts{$length} strings at length $length");

    my %seen;
    my @twice = grep { $seen{$_}++ } @strings;
    is(scalar @twice, 0, "No string twice at length $length");

    is_deeply([sort @strings], [sort @expected],
      "Same strings as the hand-written levels at length $length");

    is(scalar @expected, $bison_counts{$length},
      "precedence_levels.yg gives $bison_counts{$length} strings at length $length");
  }
}

# ---------------------------------------------------------------------------

# Generate and build the generator for the grammar, returning its directory
sub Build
{
  my ($grammar, $name) = @_;

  my $output_dir = catdir($TEMPDIR, $name);
  rmtree($output_dir);

  my $command = Yagg_Command() .
    " -m -o $output_dir $grammar t/grammars/precedence.lg";

  print "Running test:\n  $command\n";

  my $stdout_file = catfile($TEMPDIR, "$name.stdout");
  my $stderr_file = catfile($TEMPDIR, "$name.stderr");

  system "$command 1>$stdout_file 2>$stderr_file";

  if ($?)
  {
    diag("Encountered an error running $command\nSTDOUT:\n" .
      read_text($stdout_file) . "\nSTDERR:\n" . read_text($stderr_file));
    return undef;
  }

  return $output_dir;
}

# ---------------------------------------------------------------------------

sub Warnings
{
  my $name = shift;

  my $stderr = read_text(catfile($TEMPDIR, "$name.stderr"));
  $stderr = '' unless defined $stderr;

  return join '', grep { /warning/ } split /^/, $stderr;
}

# ---------------------------------------------------------------------------

sub Strings
{
  my ($output_dir, $length) = @_;

  my $generate = catfile($output_dir, 'progs', 'generate');
  my $output = `$generate $length 2>&1`;

  return grep { $_ ne '--' && !/^(Initializing|Generating)/ }
    split /\n/, $output;
}
