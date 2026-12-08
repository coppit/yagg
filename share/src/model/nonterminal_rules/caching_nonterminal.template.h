#ifndef [[[$nonterminal]]]_h
#define [[[$nonterminal]]]_h

#include "generator/rule/nonterminal_rule.h"
#include "model/utility/nonterminal_utility.h"

#include <list>
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
#include <map>
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

using namespace std;

class [[[$nonterminal]]] : public Nonterminal_Rule
{
[[[
for (my $i = 1; $i <= @productions; $i++)
{
  $OUT .= "  class match_$i;\n";
}
]]]
public:
  [[[$nonterminal]]]();
  virtual ~[[[$nonterminal]]]();

  virtual void Initialize(const unsigned int in_allowed_length, const Rule *in_previous_rule = NULL);
[[[
if (defined $return_type)
{
  $OUT .= "\n  virtual const $return_type Get_Value();\n";
}
]]]
  virtual void Reset_String();

  virtual const bool Check_For_String();
  virtual const list<string>& Get_String() const;
  virtual void Append_String(string &out_string, bool &io_need_space) const;
  virtual void Append_Tokens(string &out_packed) const;

protected:
#ifndef DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION
  // Caching implementation. Each string is kept packed, as Append_Tokens
  // writes it.
  static map<const unsigned int, list< string > > m_generated_cache;
  static map<const unsigned int, list< string > > m_intermediate_cache;
  static map<const unsigned int, searchable_list< [[[$nonterminal]]]* > > m_active_terminals;
  list< string >::const_iterator m_current_string_list;
  // The current cached string's tokens, for Get_String
  mutable list< string > m_unpacked_string;
  bool m_first_cache_string;
  bool m_using_cache;
#endif // DISABLE_GENERATED_STRING_CACHING_OPTIMIZATION

[[[
foreach my $i (1..$#productions+1)
{
  $OUT .= "  match_$i *m_$i;\n";
}
]]]};

#endif // [[[$nonterminal]]]_h
