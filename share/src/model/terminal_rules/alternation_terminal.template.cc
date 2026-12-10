#include "model/terminal_rules/[[[$terminal]]].h"
#include <sstream>
#include <deque>
[[[
$OUT .= "#include <map>\n" if $equivalence;
chomp $OUT;
'';
]]]

using namespace std;

// ---------------------------------------------------------------------------

// The strings of this terminal's values, shared by its instances. A deque,
// so that adding one doesn't move the others. A local static, so that it
// exists before any instance does.
deque<string>& ::[[[$terminal]]]::Tokens()
{
  static deque<string> tokens;

  return tokens;
}
[[[
if ($equivalence)
{
  $OUT .= <<EOF;

// ---------------------------------------------------------------------------

// Through a typedef: a leading :: would continue the map type
typedef ::$terminal This_Terminal_Rule;
map<unsigned int, unsigned int> This_Terminal_Rule::counts;
EOF
}

if (defined $class)
{
  $OUT .= <<EOF;

// ---------------------------------------------------------------------------

$class& ::${terminal}::Values()
{
  static $class values;

  return values;
}
EOF
}

chomp $OUT;
'';
]]]

// ---------------------------------------------------------------------------

const string* ::[[[$terminal]]]::Set_Value(const unsigned int in_index)
{
[[[
if (defined $class)
{
  $OUT .= <<EOF;
  if (!Values().Value(in_index, return_value))
    return NULL;
EOF
}
elsif (defined $generator_prefix)
{
  # Values are made as needed: the prefix, the value's number from 1, and
  # the suffix. The value is the string itself.
  $OUT .= <<EOF;
  if (Tokens().size() <= in_index)
  {
    stringstream temp_stream;
EOF
  $OUT .= "    temp_stream";
  $OUT .= " << \"$generator_prefix\"" if $generator_prefix ne '';
  $OUT .= " << in_index + 1";
  $OUT .= " << \"$generator_suffix\"" if $generator_suffix ne '';
  $OUT .= ";\n";
  $OUT .= <<EOF;
    Tokens().push_back(temp_stream.str());
  }

  return_value = Tokens()[in_index];

  return &Tokens()[in_index];
}
EOF
}
else
{
  $OUT .= "  switch (in_index)\n  {\n";
  for my $i (0 .. $#strings)
  {
    $OUT .= "    case $i : return_value = $strings[$i]; break;\n";
  }
  $OUT .= "    default : return NULL;\n  }\n";
}

unless (defined $generator_prefix)
{
  # Each instance asks for the values in order, so the strings of all the
  # values before this one are already there
  if ($return_type eq 'string' &&
      (!defined $nonpointer_return_type || $nonpointer_return_type eq 'string'))
  {
    $OUT .= <<EOF;

  if (Tokens().size() <= in_index)
    Tokens().push_back(return_value);

  return &Tokens()[in_index];
}
EOF
  }
  else
  {
    $OUT .= <<EOF;

  if (Tokens().size() <= in_index)
  {
    stringstream temp_stream;
    temp_stream << return_value;
    Tokens().push_back(temp_stream.str());
  }

  return &Tokens()[in_index];
}
EOF
  }
}

chomp $OUT;
'';
]]]

// ---------------------------------------------------------------------------

[[[
if (defined $nonpointer_return_type)
{
  $OUT .= <<EOF;
const $return_type ${terminal}::Get_Value()
{
  Set_Accessed(true);

  return &return_value;
}
EOF
}
else
{
  $OUT .= <<EOF;
const $return_type& ${terminal}::Get_Value()
{
  Set_Accessed(true);

  return return_value;
}
EOF
}

chomp $OUT;
'';
]]]
