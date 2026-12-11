#include "model/nonterminal_rules/[[[$nonterminal]]].h"
#include <cassert>

#ifdef SHORT_RULE_TRACE
#include "generator/utility/utility.h"
#endif // SHORT_RULE_TRACE

[[[

  my %rules;
  foreach my $production (@productions)
  {
    # A mid-rule action reads the symbols before it in the enclosing rule
    foreach my $rule (@{$production->{'rules'}},
                      @{$production->{'previous symbols'} || []})
    {
      $rules{$rule} = 1;
    }
  }

  # Sort so that output files can more easily be compared
  foreach my $rule (sort keys %rules)
  {
    next if $rule eq $nonterminal;

    if (grep { $_ eq $rule } @{$grammar->{'TERMINALS'}})
    {
      $OUT .= qq{#include "model/terminal_rules/$rule.h"\n};
    }
    else
    {
      $OUT .= qq{#include "model/nonterminal_rules/$rule.h"\n};
    }
  }
]]]
#include <list>

using namespace std;

// Rule class names are qualified with :: so that a nonterminal named like a
// standard library name, such as initializer_list, isn't ambiguous. A class
// definition can't start with ::, hence this typedef.
typedef ::yagg_[[[$nonterminal]]] This_Nonterminal_Rule;

// ---------------------------------------------------------------------------

[[[
foreach my $i (1..$#productions+1)
{
    $OUT .=<<EOF;

// ---------------------------------------------------------------------------

class This_Nonterminal_Rule::match_$i : public Rule_List
{
  friend class ::yagg_${nonterminal};
EOF

    $OUT .= "\n  $return_type dollar_dollar;\n"
      if defined $return_type;

    # -----------------------------------------------------------
    # Constructor

    $OUT .=<<EOF;

  match_$i()
  {
EOF

    $OUT .= "    dollar_dollar = new $nonpointer_return_type;\n\n"
      if defined $nonpointer_return_type;

    foreach my $rule (@{$productions[$i-1]{'rules'}})
    {
      $OUT .= "    push_back(new ::yagg_${rule});\n";
    }

    $OUT .=<<EOF;
  }
EOF

    # -----------------------------------------------------------
    # Destructor

    if (defined $nonpointer_return_type)
    {
      $OUT .=<<EOF;

  ~match_$i()
  {
    delete dollar_dollar;
  }
EOF
    }

    # -----------------------------------------------------------
    # Do_Action

    if(defined $productions[$i-1]{'action code'})
    {
      $OUT .=<<EOF;

  void Do_Action()
  {
EOF

      $OUT .= "    $return_type old_dollar_dollar = dollar_dollar;\n"
        if defined $nonpointer_return_type;

      $OUT .= $productions[$i-1]{'action code'} . "\n";

      $OUT .= "\n    if (dollar_dollar != old_dollar_dollar)\n" .
              "      delete old_dollar_dollar;\n"
        if defined $nonpointer_return_type;

      $OUT .=<<EOF;
  }
EOF
    }

    # -----------------------------------------------------------
    # Undo_Action

    if(defined $productions[$i-1]{'unaction code'})
    {
      $OUT .=<<EOF;

  void Undo_Action()
  {
$productions[$i-1]{'unaction code'}
  }
EOF
    }

    # -----------------------------------------------------------
    # Get_Value

    if (defined $return_type)
    {
      # The default action $$ = $1 of a production without an action block
      my $value = defined $productions[$i-1]{'default value'} ?
        $productions[$i-1]{'default value'} : 'dollar_dollar';

      $OUT .=<<EOF;

  const $return_type Get_Value() const
  {
    return $value;
  }
EOF

    }
    $OUT .=<<EOF;

};
EOF
}
]]]
// ---------------------------------------------------------------------------

::yagg_[[[$nonterminal]]]::yagg_[[[$nonterminal]]]() : Nonterminal_Rule()
{
[[[
  foreach my $i (1..$#productions+1)
  {
    $OUT .= "  m_$i = NULL;\n";
  }
]]]
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
  m_first_string = true;
  m_exhausted = false;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
}

// ---------------------------------------------------------------------------

::yagg_[[[$nonterminal]]]::~yagg_[[[$nonterminal]]]()
{
[[[
  foreach my $i (1..$#productions+1)
  {
    $OUT .= <<EOF;
  if (m_$i != NULL)
    delete m_$i;
EOF
  }
]]]}

// ---------------------------------------------------------------------------

void ::yagg_[[[$nonterminal]]]::Initialize(const unsigned int in_allowed_length, const Rule *in_previous_rule)
{
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
  // The strings come from the forest, so the productions aren't needed
  Rule::Initialize(in_allowed_length, in_previous_rule);
  return;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

  m_rule_lists.clear();
[[[
  foreach my $i (1..$#productions+1)
  {
    my $operator = $productions[$i-1]{'length constraint'} =~ /^=/ ? '==' : '>=';
    my ($number) = $productions[$i-1]{'length constraint'} =~ /(\d+)/;

    $OUT .=<<"EOF";

#ifndef DISABLE_PRODUCTION_LENGTH_OPTIMIZATION
  if (in_allowed_length $operator $number)
#endif // DISABLE_PRODUCTION_LENGTH_OPTIMIZATION
  {
    if (m_$i == NULL)
      m_$i = new match_$i;

    m_rule_lists.push_back(m_$i);
  }
EOF
  }

  $OUT .= "\n  Nonterminal_Rule::Initialize(in_allowed_length, in_previous_rule);\n";
  $OUT .= "}\n";

  if (defined $return_type)
  {
    $OUT .=<<EOF;

// ---------------------------------------------------------------------------

const $return_type yagg_${nonterminal}::Get_Value()
EOF
    $OUT .= "{\n";
    $OUT .=<<EOF;
  Set_Accessed(true);

  // The current rule list is one of the m_i. Comparing pointers finds it
  // much faster than dynamic_cast, which took a quarter of the run time of
  // grammars whose actions read values.
  const Rule_List *current_rule_list = *m_current_rule_list;

EOF

    foreach my $i (1..$#productions+1)
    {
      $OUT .=<<EOF;
  if (current_rule_list == m_$i)
    return m_$i->Get_Value();

EOF
    }

    $OUT .= "  assert(false);\n\n";

    if (defined $nonpointer_return_type)
    {
      $OUT .= "  return new $nonpointer_return_type();\n";
    }
    else
    {
      $OUT .= "  return $return_type();\n";
    }

    $OUT .= "}\n";
  }

  chomp $OUT;
]]]
// ---------------------------------------------------------------------------

void ::yagg_[[[$nonterminal]]]::Reset_String()
{
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
#ifdef SHORT_RULE_TRACE
  cerr << "RESET: " << Utility::indent << "Nonterminal: " <<
    Utility::readable_type_name(typeid(*this)) <<
    "(" << m_allowed_length << ") [Using forest]" << endl;
#endif // SHORT_RULE_TRACE

  // Rule::Reset_String also makes it valid again: the same object may have
  // been invalidated at another length
  Rule::Reset_String();

  const Forest_Node *forest = Get_Forest(m_allowed_length);

  m_first_string = true;
  m_exhausted = false;

  if (forest->count == 0)
    Invalidate();
  else
    m_cursor.Reset(forest);

  return;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

  Nonterminal_Rule::Reset_String();
}

// ---------------------------------------------------------------------------

const bool ::yagg_[[[$nonterminal]]]::Check_For_String()
{
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
  if (!Rule::Check_For_String() || m_exhausted)
    return false;

  if (m_first_string)
  {
    Mark_Changed();
    m_first_string = false;
    return true;
  }

  if (m_cursor.Next())
  {
    // Consecutive strings usually differ only near the end, so the next
    // Render can reuse the start of this one
    Mark_Changed_After(m_cursor.Unchanged_Bytes());
    return true;
  }

  Mark_Changed();
  m_exhausted = true;
  return false;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

  return Nonterminal_Rule::Check_For_String();
}

// ---------------------------------------------------------------------------

void ::yagg_[[[$nonterminal]]]::Append_Tokens(string &out_string) const
{
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
  // While rendering, keep the start that hasn't changed since last time
  if (m_cursor.Unchanged_Bytes() > 0 &&
      Reuse_Output(m_cursor.Unchanged_Bytes()) > 0)
    m_cursor.Append_Changed_Tokens(out_string);
  else
    m_cursor.Append_Tokens(out_string);
  return;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

  Nonterminal_Rule::Append_Tokens(out_string);
}

// ---------------------------------------------------------------------------

[[[$forest_code]]]