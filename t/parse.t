#!/usr/bin/perl

# Bison and yacc syntax that yagg's grammar parser accepts. Found by
# generating Bison grammars from Bison's own grammar and comparing what bison
# and yagg accept.

use strict;
use warnings;

use Test::More;
use yagg::Grammar;

# [ name, grammar, expected warnings (regex), check ]
my @accepted = (
  [ '%token-table is not lexed as %token',
    "%token-table\n%%\na : 'x' ;\n", qr/"%token-table" is not supported/ ],
  [ '%expect-rr is not lexed as %expect',
    "%expect-rr 0\n%%\na : 'x' ;\n", qr/"%expect-rr" is not supported/ ],
  [ 'a mid-rule action in the first rule leaves it the start symbol',
    "%%\na : { } b ;\nb : 'x' ;\n", undef,
    sub { is($_[0]{RULES}[0][1][0], 'a', 'start symbol') } ],
  [ 'mid-rule action nonterminals are C++ identifiers',
    "%%\na : 'x' { } 'y' ;\n", undef,
    sub { ok(!grep(/\W/, grep { $_ ne '$start' } keys %{ $_[0]{NTERM} }), 'nonterminal names') } ],
  [ "a nonterminal's rules split into groups",
    "%%\na : b ;\nb : 'x' ;\na : 'y' ;\n", undef,
    sub { is(scalar(grep { $_->[0] eq 'a' } @{ $_[0]{RULES} }), 2, 'rules for a') } ],
  [ '%type on a token',
    "%union { int i; }\n%token NUM\n%type <i> NUM e\n%%\ne : NUM ;\n", undef,
    sub { ok(exists $_[0]{TERM}{NUM}, 'NUM is a terminal') } ],
  [ '%type without a tag',
    "%type e\n%%\ne : 'x' ;\n" ],
  [ 'a character literal in %token',
    "%token 'x' 'y'\n%%\ne : 'x' 'y' ;\n" ],
  [ 'a character literal with an alias in %token',
    "%token '+' \"plus\"\n%%\ne : 'x' \"plus\" 'x' ;\n" ],
  [ 'token numbers in precedence declarations',
    "%left PLUS 43\n%%\ne : 'x' ;\n", qr/numeric token codes are not supported/ ],
  [ '%defines with a file name',
    "%defines \"x.h\"\n%%\na : 'x' ;\n", qr/"%defines" is not supported/ ],
  [ '%output with a file name',
    "%output \"x.c\"\n%%\na : 'x' ;\n", qr/"%output" is not supported/ ],
  [ '%name-prefix and %file-prefix without =',
    "%name-prefix \"zz\"\n%file-prefix \"f\"\n%%\na : 'x' ;\n",
    qr/"%name-prefix" is not supported/ ],
  [ '%parse-param and %lex-param with code',
    "%parse-param {int *x} {int y}\n%lex-param {int z}\n%%\na : 'x' ;\n",
    qr/"%parse-param" is not supported/ ],
  [ '%prec with a symbol without precedence only warns',
    "%%\na : 'x' %prec 'y' ;\n", qr/No precedence for symbol/ ],
  [ 'declarations in the rules section',
    "%%\na : b ;\n%token X ;\nb : X ;\n" ],
  [ 'another alternative after a semicolon',
    "%%\na : 'x' ; | 'y' ;\n", undef,
    sub { is(scalar(grep { $_->[0] eq 'a' } @{ $_[0]{RULES} }), 2, 'rules for a') } ],
  [ 'a named %union',
    "%union value { int i; }\n%type <i> a\n%%\na : 'x' ;\n", undef,
    sub { is($_[0]{TYPES}{a}, 'i', 'type of a') } ],
  [ 'types from a declaration that spans lines',
    "%union { int i; }\n%token <i>\n  NUM\n  OTHER\n%%\na : NUM OTHER ;\n", undef,
    sub { is_deeply($_[0]{TYPES}, { NUM => 'i', OTHER => 'i' }, 'types') } ],
  [ 'types only for the declared symbols',
    "%union { int i; }\n%type <i> b %%\na : b ;\nb : 'x' ;\n", undef,
    sub { is_deeply($_[0]{TYPES}, { b => 'i' }, 'types') } ],
);

# A yacc grammar in the style of the POSIX yacc specification's example,
# which must parse unchanged
{
  open my $fh, '<', 't/grammars/posix_calc.y' or die $!;
  local $/;
  push @accepted, [ 'a POSIX yacc grammar', scalar <$fh> ];
}

my @rejected = (
  [ 'mid-rule actions that use $n',
    "%%\na : 'x' { f(\$1); } 'y' ;\n", qr/Mid-rule actions that use/ ],
);

plan tests => 2 * @accepted + scalar(grep { defined $_->[3] } @accepted) +
  @rejected;

foreach my $test (@accepted)
{
  my ($name, $input, $warning, $check) = @$test;

  my @warnings;
  local $SIG{__WARN__} = sub { push @warnings, @_ };

  my $grammar = eval { yagg::Grammar->new(input => $input) };
  ok(defined $grammar, $name) or diag($@, @warnings);

  if (defined $warning)
  {
    ok(grep({ /$warning/ } @warnings), "$name: warning")
      or diag(@warnings);
  }
  else
  {
    is(join('', @warnings), '', "$name: no warnings");
  }

  $check->($grammar->{GRAMMAR}) if defined $check && defined $grammar;
}

foreach my $test (@rejected)
{
  my ($name, $input, $error) = @$test;

  local $SIG{__WARN__} = sub {};

  eval { yagg::Grammar->new(input => $input) };
  like($@, $error, $name);
}
