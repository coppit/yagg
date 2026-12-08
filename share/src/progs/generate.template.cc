#include <iostream>
#include <sstream>
#include <map>
#include <string>
#include "generator/checkpoint/checkpoint.h"
[[[
foreach my $rule (@{$grammar->{'NONTERMINALS'}})
{
  $OUT .= qq{#include "model/nonterminal_rules/$rule.h"\n};
}
foreach my $rule (@{$grammar->{'TERMINALS'}})
{
  $OUT .= qq{#include "model/terminal_rules/$rule.h"\n};
}

chomp $OUT;
]]]

using namespace std;

string chosen_rule;
map<string, Rule*> name_to_rule;

// ---------------------------------------------------------------------------

void Print_Strings(ostream &in_stream, Rule* in_rule)
{
  // Holds the previous string, whose unchanged start is reused. Consecutive
  // strings usually differ only near the end.
  static string output("--\n");
  bool need_space = false;

  Rule::Begin_Output(3);
  in_rule->Render(output, need_space);
  Rule::End_Output(output);
  output += '\n';

  // No endl: flushing after every string made writing the output most of the
  // run time. Checkpoint flushes before each fork.
  in_stream.write(output.data(), output.size());

  output.resize(output.size() - 1);
}

// ---------------------------------------------------------------------------

int main(int argc, char *argv[])
{
  // -n <count> stops after printing that many strings
  unsigned long maximum_strings = 0;

  if (argc >= 3 && string(argv[1]) == "-n")
  {
    istringstream count_string(argv[2]);
    if (!(count_string >> maximum_strings) || maximum_strings == 0)
    {
      cerr << "The -n option needs a positive number of strings\n";
      return 1;
    }

    argc -= 2;
    argv += 2;
  }

  if (argc != 2 && argc != 3)
  {
    cerr << "Usage: generate [-n count] [rule name] <length>\n";
    return 1;
  }

[[[
foreach my $rule (@{$grammar->{'NONTERMINALS'}})
{
  $OUT .= qq{  name_to_rule["$rule"] = new $rule();\n};
}
foreach my $rule (@{$grammar->{'TERMINALS'}})
{
  $OUT .= qq{  name_to_rule["$rule"] = new $rule();\n};
}
]]]
  map<string, unsigned int> name_to_minimum_length;
[[[
foreach my $rule (@{$grammar->{'NONTERMINALS'}})
{
  $OUT .= qq{  name_to_minimum_length["$rule"] = $minimum_lengths{$rule};\n};
}
foreach my $rule (@{$grammar->{'TERMINALS'}})
{
  $OUT .= qq{  name_to_minimum_length["$rule"] = 1;\n};
}
]]]
  unsigned int allowed_length;

  if (argc == 2)
  {
    chosen_rule = "[[[$starting_rule]]]";
    istringstream number_string(argv[1]);
    number_string >> allowed_length;
  }
  else
  {
    istringstream name_string(argv[1]);
    name_string >> chosen_rule;
    istringstream number_string(argv[2]);
    number_string >> allowed_length;
  }


  if (allowed_length < name_to_minimum_length[chosen_rule])
  {
    cerr << "You must provide a number greater than or equal to " <<
      name_to_minimum_length[chosen_rule] << endl;

    map<string, Rule*>::iterator a_rule;
    for (a_rule = name_to_rule.begin(); a_rule != name_to_rule.end(); a_rule++)
      delete a_rule->second;

    return 1;
  }

  cout << "Initializing grammar..." << endl;

  name_to_rule[chosen_rule]->Initialize(allowed_length);

  cout << "Generating strings..." << endl;

  // Counted in memory shared with any forked processes
  unsigned long strings_printed = 0;

  while((maximum_strings == 0 || strings_printed < maximum_strings) &&
        name_to_rule[chosen_rule]->Check_For_String())
  {
#ifdef SHORT_RULE_TRACE
    Print_Strings(cerr,name_to_rule[chosen_rule]);
#endif // SHORT_RULE_TRACE
    Print_Strings(cout,name_to_rule[chosen_rule]);
    strings_printed = Checkpoint::Count_String();
  }

  // When -n stops the search early, this may be a forked process. End them
  // all.
  if (maximum_strings != 0 && strings_printed >= maximum_strings)
    Checkpoint::Finish_Early();

  map<string, Rule*>::iterator a_rule;
  for (a_rule = name_to_rule.begin(); a_rule != name_to_rule.end(); a_rule++)
    delete a_rule->second;

  return 0;
}
