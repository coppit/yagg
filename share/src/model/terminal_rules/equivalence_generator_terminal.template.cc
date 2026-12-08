#include "model/terminal_rules/[[[$terminal]]].h"
#include <sstream>
#include <list>
#include <map>

using namespace std;

// ---------------------------------------------------------------------------

map<unsigned int, unsigned int> [[[$terminal]]]::counts;

// ---------------------------------------------------------------------------

void [[[$terminal]]]::Release_Claim()
{
  if (m_claimed == 0)
    return;

  if (counts[m_claimed] == 1)
    counts.erase(m_claimed);
  else
    counts[m_claimed]--;

  m_claimed = 0;
}

// ---------------------------------------------------------------------------

// Resetting starts the values again from the first, so give up the value
// this instance holds. Otherwise it would stay in counts, letting other
// instances use values that should not be available yet.

void [[[$terminal]]]::Reset_String()
{
  Release_Claim();

  Terminal_Rule::Reset_String();
}

// ---------------------------------------------------------------------------

const bool [[[$terminal]]]::Check_For_String()
{
  if (!Is_Valid())
    return false;

  Release_Claim();

  m_string_count++;

  if (m_string_count > counts.size() + 1)
    return false;

  counts[m_string_count]++;
  m_claimed = m_string_count;

[[[
my ($prefix,$suffix) = $strings[0] =~ /^['"](.*(?<!\\))#(.*)["']$/;
$OUT .= "  stringstream temp_stream;\n\n";
$OUT .= "  temp_stream";
$OUT .= " << \"$prefix\"" if $prefix ne '';
$OUT .= " << m_string_count";
$OUT .= " << \"$suffix\"" if $suffix ne '';
$OUT .= ";\n";

$OUT .= "  return_value = temp_stream.str();";
]]]

  strings.clear();

  strings.push_back(return_value);

  return true;
}

// ---------------------------------------------------------------------------

const list<string>& [[[$terminal]]]::Get_String() const
{
  return strings;
}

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
]]]
