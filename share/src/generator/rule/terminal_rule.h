#ifndef TERMINAL_RULE_H
#define TERMINAL_RULE_H

#include <string>
#include <list>

using namespace std;

#include "generator/rule/rule.h"

class Terminal_Rule : public Rule
{
public:
  virtual ~Terminal_Rule();

  virtual void Initialize(const unsigned int in_allowed_length, const Rule *in_previous_rule = NULL);
  virtual void Reset_String();

  virtual const bool Check_For_String();
  virtual const list<string>& Get_String() const;
  virtual void Append_String(string &out_string, bool &io_need_space) const;
  virtual void Append_Tokens(string &out_packed) const;

  virtual const Rule* operator[](const unsigned int in_index) const;

protected:
  Terminal_Rule();

private:
  Terminal_Rule(const Terminal_Rule &in_terminal);

protected:
  unsigned int m_string_count;

  // Set the terminal's current string. The list keeps its one element, so
  // that changing the string allocates nothing for short strings.
  void Set_Token(const string &in_token)
  {
    if (m_token.empty())
      m_token.push_back(in_token);
    else
      m_token.front() = in_token;
  }

  list<string> m_token;

  list<const Rule*> m_terminals;
};

#endif // TERMINAL_RULE_H
