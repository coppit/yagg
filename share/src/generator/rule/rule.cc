#include "generator/rule/rule.h"
#include "generator/utility/utility.h"

// ---------------------------------------------------------------------------

string::size_type Rule::s_output_unchanged = 0;
string::size_type Rule::s_output_position = 0;
bool Rule::s_output_reusing = false;

// ---------------------------------------------------------------------------

Rule::Rule()
{
  // Never rendered: there is nothing to reuse, and its changes don't matter
  // until it's rendered, which its parent's change makes happen
  m_output_start = string::npos;
  m_output_end = string::npos;
  m_output_need_space = false;

  m_is_valid = true;
  m_needs_reset = true;
  m_accessed = false;
  m_is_terminal = false;
}

// ---------------------------------------------------------------------------

Rule::~Rule()
{
}

// ---------------------------------------------------------------------------

void Rule::Initialize(const unsigned int in_allowed_length, const Rule *in_previous_rule)
{
  m_allowed_length = in_allowed_length;
  m_previous_rule = in_previous_rule;
  m_needs_reset = true;
  m_accessed = false;

  Mark_Changed();
}

// ---------------------------------------------------------------------------

void Rule::Append_String(string &out_string, bool &io_need_space) const
{
  const list<string>& tokens = Get_String();

  list<string>::const_iterator a_token;
  for (a_token = tokens.begin(); a_token != tokens.end(); a_token++)
    Append_Token(*a_token, out_string, io_need_space);
}

// ---------------------------------------------------------------------------

void Rule::Append_Token(const string &in_token, string &out_string,
  bool &io_need_space)
{
  Begin_Write(out_string);

  if (io_need_space)
    out_string += ' ';

  out_string += in_token;

  io_need_space =
    in_token.empty() || in_token[in_token.size()-1] != '\n';
}

// ---------------------------------------------------------------------------

void Rule::Append_Tokens(string &out_packed) const
{
  const list<string>& tokens = Get_String();

  list<string>::const_iterator a_token;
  for (a_token = tokens.begin(); a_token != tokens.end(); a_token++)
  {
    out_packed += *a_token;
    out_packed += '\0';
  }
}

// ---------------------------------------------------------------------------

void Rule::Render(string &out_string, bool &io_need_space) const
{
  // Unchanged since it was rendered where the output has got to, so its text
  // is still there. (An empty rule is rendered instead, because the space
  // needed after it depends on the rules before it.)
  if (s_output_reusing && m_output_start == s_output_position &&
      m_output_end <= s_output_unchanged && m_output_end > m_output_start)
  {
    s_output_position = m_output_end;
    io_need_space = m_output_need_space;
    return;
  }

  // Otherwise render it. Its rules may still reuse their text, until the
  // first one that writes.
  m_output_start = s_output_reusing ? s_output_position : out_string.size();

  Append_String(out_string, io_need_space);

  m_output_end = s_output_reusing ? s_output_position : out_string.size();
  m_output_need_space = io_need_space;
}

// ---------------------------------------------------------------------------

void Rule::Begin_Output(const string::size_type in_start)
{
  s_output_reusing = true;
  s_output_position = in_start;
}

// ---------------------------------------------------------------------------

void Rule::End_Output(string &out_string)
{
  // Drop the rest of the previous output, if nothing wrote
  Begin_Write(out_string);

  s_output_unchanged = string::npos;
}

// ---------------------------------------------------------------------------

void Rule::Append_Packed(const string &in_packed, string &out_string,
  bool &io_need_space)
{
  if (in_packed.empty())
    return;

  Begin_Write(out_string);

  string::size_type start = 0;
  string::size_type end;
  while ((end = in_packed.find('\0', start)) != string::npos)
  {
    if (io_need_space)
      out_string += ' ';

    out_string.append(in_packed, start, end - start);

    io_need_space = end == start || in_packed[end-1] != '\n';

    start = end + 1;
  }
}

// ---------------------------------------------------------------------------

const unsigned int Rule::Get_Allowed_Length() const
{
  return m_allowed_length;
}

// ---------------------------------------------------------------------------

const Rule* Rule::Get_Previous_Rule() const
{
  return m_previous_rule;
}

// ---------------------------------------------------------------------------

void Rule::Reset_String()
{
  Mark_Changed();

  m_is_valid = true;
  m_needs_reset = false;
  m_accessed = false;
}

// ---------------------------------------------------------------------------

const bool Rule::Check_For_String()
{
  if (Needs_Reset())
    this->Reset_String();

  if (!Is_Valid())
    return false;

  return true;
}

// ---------------------------------------------------------------------------

void Rule::Invalidate()
{
  m_is_valid = false;
}

// ---------------------------------------------------------------------------

const bool Rule::Is_Valid()
{
  if (Needs_Reset())
    Reset_String();

  return m_is_valid;
}

// ---------------------------------------------------------------------------

const bool Rule::Needs_Reset() const
{
  return m_needs_reset;
}

// ---------------------------------------------------------------------------

void Rule::Undo_Live_Actions()
{
}

// ---------------------------------------------------------------------------

const bool Rule::Get_Accessed() const
{
  return m_accessed;
}

// ---------------------------------------------------------------------------

void Rule::Set_Accessed(const bool accessed)
{
  m_accessed = accessed;
}

// ---------------------------------------------------------------------------

ostream& operator<< (ostream& in_ostream, const vector<Rule*>& in_rule_list)
{
  {
    in_ostream << "<";

    vector<Rule*>::const_iterator a_rule;
    for (a_rule = in_rule_list.begin(); a_rule != in_rule_list.end(); a_rule++)
    {
      if (a_rule != in_rule_list.begin())
        in_ostream << ',';
      // Work around "expression with side effects will be evaluated despite being used as an operand to 'typeid' [-Wpotentially-evaluated-expression]"
      Rule& dereferenced_rule = **a_rule;
      in_ostream << Utility::readable_type_name(typeid(dereferenced_rule));
//      in_ostream << *a_rule <<
//        "(" << Utility::readable_type_name(typeid(**a_rule)) << ")";
    }

    in_ostream << ">";
  }

  return in_ostream;
}

// ---------------------------------------------------------------------------

ostream& operator<< (ostream& in_ostream,
  const vector<const Rule*>& in_rule_list)
{
  {
    in_ostream << "<";

    vector<const Rule*>::const_iterator a_rule;
    for (a_rule = in_rule_list.begin(); a_rule != in_rule_list.end(); a_rule++)
    {
      if (a_rule != in_rule_list.begin())
        in_ostream << ',';
      // Work around "expression with side effects will be evaluated despite being used as an operand to 'typeid' [-Wpotentially-evaluated-expression]"
      const Rule& dereferenced_rule = **a_rule;
      in_ostream << Utility::readable_type_name(typeid(dereferenced_rule));
//      in_ostream << *a_rule <<
//        "(" << Utility::readable_type_name(typeid(**a_rule)) << ")";
    }

    in_ostream << ">";
  }

  return in_ostream;
}

// ---------------------------------------------------------------------------

ostream& operator<< (ostream& in_ostream, const list<Rule*>& in_rule_list)
{
  {
    in_ostream << "<";

    list<Rule*>::const_iterator a_rule;
    for (a_rule = in_rule_list.begin(); a_rule != in_rule_list.end(); a_rule++)
    {
      if (a_rule != in_rule_list.begin())
        in_ostream << ',';
      // Work around "expression with side effects will be evaluated despite being used as an operand to 'typeid' [-Wpotentially-evaluated-expression]"
      Rule& dereferenced_rule = **a_rule;
      in_ostream << Utility::readable_type_name(typeid(dereferenced_rule));
//      in_ostream << *a_rule <<
//        "(" << Utility::readable_type_name(typeid(**a_rule)) << ")";
    }

    in_ostream << ">";
  }

  return in_ostream;
}

// ---------------------------------------------------------------------------

ostream& operator<< (ostream& in_ostream,
  const list<const Rule*>& in_rule_list)
{
  {
    in_ostream << "<";

    list<const Rule*>::const_iterator a_rule;
    for (a_rule = in_rule_list.begin(); a_rule != in_rule_list.end(); a_rule++)
    {
      if (a_rule != in_rule_list.begin())
        in_ostream << ',';
      // Work around "expression with side effects will be evaluated despite being used as an operand to 'typeid' [-Wpotentially-evaluated-expression]"
      const Rule& dereferenced_rule = **a_rule;
      in_ostream << Utility::readable_type_name(typeid(dereferenced_rule));
//      in_ostream << *a_rule <<
//        "(" << Utility::readable_type_name(typeid(**a_rule)) << ")";
    }

    in_ostream << ">";
  }

  return in_ostream;
}

