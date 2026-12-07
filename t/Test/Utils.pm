package Test::Utils;

# Small helpers shared by the tests, so that they need only core modules.

use strict;
use warnings;

use Exporter 'import';
use File::Temp ();
use Test::More;

our @EXPORT = qw( Do_Diff read_text $TEMPDIR );

our $TEMPDIR = File::Temp::tempdir(CLEANUP => 1);

# ---------------------------------------------------------------------------

# Read a whole file, normalizing Windows line endings
sub read_text
{
  my $filename = shift;

  open my $fh, '<', $filename or die "Can't open $filename: $!";
  local $/;
  my $text = <$fh>;
  close $fh;

  $text = '' unless defined $text;
  $text =~ s/\r\n/\n/g;
  return $text;
}

# ---------------------------------------------------------------------------

# Compare a file the test wrote with the expected output, after removing any
# text matching $exclude_pattern from the former
sub Do_Diff
{
  my $filename = shift;
  my $expected_filename = shift;
  my $exclude_pattern = shift;

  local $Test::Builder::Level = $Test::Builder::Level + 1;

  my $got = read_text($filename);
  $got =~ s/$exclude_pattern//g
    if defined $exclude_pattern && $exclude_pattern ne '';

  my $expected = read_text($expected_filename);

  is($got, $expected, "$filename compared to $expected_filename");
}

# ---------------------------------------------------------------------------

1;
