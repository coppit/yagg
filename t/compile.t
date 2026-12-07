#!/usr/bin/perl

use strict;
use warnings;

use lib 't';
use Test::Utils;
use Test::More;
use yagg::Config;
use File::Spec::Functions qw( :ALL );
use File::Copy qw( copy );
use File::Find;
use File::Path qw( mkpath );
use Cwd qw( getcwd );

plan tests => 3;

# Like yagg, keep the variables of a make running these tests (such as LD=cc
# from "make disttest") out of the C++ build
delete @ENV{qw( MAKEFLAGS MFLAGS MAKELEVEL MAKEOVERRIDES )};

# Build a copy of the sample code, so that the build doesn't write into t/
my $build_dir = catdir($TEMPDIR, 'logical_expressions_simple');
Copy_Tree(catdir('t', 'logical_expressions_simple'), $build_dir);
Adapt_Makefile(catfile($build_dir, 'GNUmakefile'));

my $original_dir = getcwd();
chdir $build_dir or die "Can't chdir to $build_dir: $!";
END { chdir $original_dir if defined $original_dir }

diag "Running \"make\" on some C++ code. Please be patient...";

my $testname = [splitdir($0)]->[-1];
$testname =~ s#\.t##;

my $test_stdout = catfile($TEMPDIR,"${testname}.stdout");
my $test_stderr = catfile($TEMPDIR,"${testname}.stderr");

#---------------------------------------------------------------------------

{
  system "$yagg::Config{'programs'}{'make'} clean 1>$test_stdout 2>$test_stderr";

  if ($?)
  {
    my $stdout = read_text($test_stdout);
    my $stderr = read_text($test_stderr);

    ok(0, "Encountered an error cleaning up.\nSTDOUT:\n$stdout\nSTDERR:\n$stderr\n");
  }
  else
  {
    ok(1, "Running make clean (first time)");
  }
}

#---------------------------------------------------------------------------

SKIP:
{
  skip("Make failed earlier",1) if $?;

  system "$yagg::Config{'programs'}{'make'} 1>$test_stdout 2>$test_stderr";

  if ($?)
  {
    my $stdout = read_text($test_stdout);
    my $stderr = read_text($test_stderr);

    ok(0, "Encountered an error building the sample code.\nSTDOUT:\n$stdout\nSTDERR:\n$stderr\n");
  }
  elsif (!-e 'progs/generate')
  {
    my $stdout = read_text($test_stdout);
    my $stderr = read_text($test_stderr);

    ok(0, "Build succeeded, but there is no \"progs/generate\".\nSTDOUT:\n$stdout\nSTDERR:\n$stderr\n");
  }
  else
  {
    ok(1, "Running make");
  }
}

#---------------------------------------------------------------------------

SKIP:
{
  skip("Make failed earlier",1) if $?;

  system "$yagg::Config{'programs'}{'make'} clean 1>$test_stdout 2>$test_stderr";

  if ($?)
  {
    my $stdout = read_text($test_stdout);
    my $stderr = read_text($test_stderr);

    ok(0, "Encountered an error cleaning up.\nSTDOUT:\n$stdout\nSTDERR:\n$stderr\n");
  }
  else
  {
    ok(1, "Running make clean");
  }
}

#---------------------------------------------------------------------------

sub Copy_Tree
{
  my $source = shift;
  my $destination = shift;

  find({ no_chdir => 1, wanted => sub {
    my $relative = abs2rel($File::Find::name, $source);
    my $target = $relative eq '.' ? $destination : catfile($destination, $relative);

    if (-d $File::Find::name)
    {
      mkpath($target);
    }
    else
    {
      copy($File::Find::name, $target)
        or die "Can't copy $File::Find::name to $target: $!";
      chmod((stat $File::Find::name)[2] & 07777, $target);
    }
  }}, $source);
}

#---------------------------------------------------------------------------

# Do what yagg does to the makefiles it writes: on a BSD find, such as
# macOS's, use its extended regular expressions
sub Adapt_Makefile
{
  my $filename = shift;

  open my $in, '<', $filename or die "Can't read $filename: $!";
  binmode $in;
  my $code = do { local $/; <$in> };
  close $in;

  my $adapted = yagg::Config::Adapt_Makefile_For_Find($code);
  return if $adapted eq $code;

  open my $out, '>', $filename or die "Can't write $filename: $!";
  binmode $out;
  print $out $adapted;
  close $out or die "Can't write $filename: $!";
}
