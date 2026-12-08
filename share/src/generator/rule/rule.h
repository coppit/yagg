#ifndef RULE_H
#define RULE_H

#include <string>
#include <list>
#include <vector>
#include <iostream>
#include <typeinfo>

using namespace std;

class Rule
{
  friend class Rule_List;

public:
  virtual ~Rule();

  virtual void Initialize(const unsigned int in_allowed_length, const Rule* in_previous_rule = NULL);
  virtual const unsigned int Get_Allowed_Length() const;
  virtual void Reset_String();

  virtual void Invalidate();
  virtual const bool Is_Valid();
  virtual const bool Needs_Reset() const;

  virtual const bool Check_For_String();
  virtual const list<string>& Get_String() const = 0;

  // Append this rule's current string to out_string, a space before each
  // token except at the start and after a token that ends in a newline. This
  // builds the output without copying the token lists of every level of the
  // parse tree, as Get_String does.
  virtual void Append_String(string &out_string, bool &io_need_space) const;
  static void Append_Token(const string &in_token, string &out_string,
    bool &io_need_space);

  // Append this rule's current tokens to out_packed, each followed by a NUL
  // character. The caching nonterminals store their strings this way: one
  // string each, instead of a list of token strings.
  virtual void Append_Tokens(string &out_packed) const;

  // Append this rule's current string to out_string like Append_String, but
  // reuse the part of the previous output that hasn't changed. Rules record
  // where their text went in out_string, and Mark_Changed lowers the mark
  // below which the previous output is still valid. out_string must hold the
  // previous output, and is only truncated where the first changed text
  // starts. Call Begin_Output first and End_Output after the root rule.
  void Render(string &out_string, bool &io_need_space) const;
  static void Begin_Output(const string::size_type in_start);
  static void End_Output(string &out_string);
  // Append_String for tokens packed by Append_Tokens
  static void Append_Packed(const string &in_packed, string &out_string,
    bool &io_need_space);

  virtual const Rule* Get_Previous_Rule() const;

  virtual const Rule* operator[](const unsigned int in_index) const = 0;

  // Undo the actions in effect in this rule's current string, latest first
  virtual void Undo_Live_Actions();

  // Note that this rule's text may change, so that the next Render doesn't
  // reuse it from the previous output
  void Mark_Changed() const
  {
    if (m_output_start < s_output_unchanged)
      s_output_unchanged = m_output_start;
  }

  virtual const bool Get_Accessed() const;
  virtual void Set_Accessed(const bool accessed);

protected:
  Rule();

private:
  Rule(const Rule &in_rule);

protected:
  const Rule* m_previous_rule;
  unsigned int m_allowed_length;
  bool m_is_valid;
  bool m_needs_reset;
  bool m_accessed;
  // Set by Terminal_Rule, so that Rule_List can mark a terminal changed
  // before asking it for its next string, whatever class implements it
  bool m_is_terminal;

  // Where this rule's text was in the output when last rendered, and whether
  // a space was needed after it
  mutable string::size_type m_output_start;
  mutable string::size_type m_output_end;
  mutable bool m_output_need_space;

  // The previous output is valid before this offset
  static string::size_type s_output_unchanged;
  // While reusing the previous output: where the text rendered so far ends
  static string::size_type s_output_position;
  static bool s_output_reusing;

  // Stop reusing the previous output: truncate it where the new text starts
  static void Begin_Write(string &out_string)
  {
    if (s_output_reusing)
    {
      out_string.resize(s_output_position);
      s_output_reusing = false;
    }
  }
};

ostream& operator<< (ostream& in_ostream,
    const vector<Rule*>& in_rule_list);
ostream& operator<< (ostream& in_ostream,
    const vector<const Rule*>& in_rule_list);
ostream& operator<< (ostream& in_ostream,
    const list<Rule*>& in_rule_list);
ostream& operator<< (ostream& in_ostream,
    const list<const Rule*>& in_rule_list);

#endif // RULE_H
