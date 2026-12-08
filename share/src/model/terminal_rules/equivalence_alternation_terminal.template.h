#ifndef [[[$terminal]]]_h
#define [[[$terminal]]]_h

#include "generator/rule/terminal_rule.h"
#include "model/utility/terminal_utility.h"

#include <map>

class [[[$terminal]]] : public Terminal_Rule
{
public:
  [[[$terminal]]]() : m_claimed(0) {}

  virtual void Reset_String();
  virtual const bool Check_For_String();
  virtual const list<string>& Get_String() const;
[[[
if (defined $nonpointer_return_type)
{
  $OUT .= "  virtual const $return_type Get_Value();";
}
else
{
  $OUT .= "  virtual const $return_type& Get_Value();";
}
]]]

protected:
  void Release_Claim();

  // How many instances of this terminal currently hold each value. A value
  // can be used only if all the smaller ones are in use, so that strings
  // that differ only by renaming aren't generated twice.
  static std::map<unsigned int, unsigned int> counts;

  // The value this instance holds in counts, or 0 if none
  unsigned int m_claimed;

  list<string> strings;
[[[
if (defined $nonpointer_return_type)
{
  $OUT .= "  $nonpointer_return_type return_value;";
}
else
{
  $OUT .= "  $return_type return_value;";
}
]]]
};

#endif // [[[$terminal]]]_h
