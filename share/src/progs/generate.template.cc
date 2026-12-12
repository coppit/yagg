#include <iostream>
#include <sstream>
#include <map>
#include <string>
#include <vector>
#include <cerrno>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include "generator/checkpoint/checkpoint.h"
#include "generator/sampler/sampler.h"
#include <random>
#include <ctime>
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
map<string, const Forest_Symbol*> name_to_symbol;

// ---------------------------------------------------------------------------

void Print_Strings(ostream &in_stream, Rule* in_rule)
{
  // The whole string, as tokens each followed by a NUL. It holds the previous
  // string, whose unchanged start is reused: consecutive strings usually
  // differ only near the end.
  static string tokens;
  // The string as printed: a space between tokens, except after a token that
  // ends in a newline
  static string output("--\n");
  // Where each character of tokens went in output, so that only the changed
  // end of tokens needs converting
  static vector<string::size_type> printed_at;

  Rule::Begin_Output();
  in_rule->Render(tokens);
  Rule::End_Output(tokens);

  // Start at the NUL before the first change: it may have ended the previous
  // string, and now separate tokens
  string::size_type from = Rule::First_Changed();
  if (from > printed_at.size())
    from = printed_at.size();
  if (from > 0)
    from--;

  output.resize(from > 0 ? printed_at[from] : 3);
  printed_at.resize(tokens.size());

  // Not a newline, so that an empty first token is followed by a space
  char previous = from > 0 ? tokens[from - 1] : ' ';

  for (string::size_type i = from; i < tokens.size(); i++)
  {
    printed_at[i] = output.size();

    const char c = tokens[i];
    if (c != '\0')
      output += c;
    else if (i + 1 < tokens.size() && previous != '\n')
      output += ' ';

    previous = c;
  }

  output += '\n';

  // No endl: flushing after every string made writing the output most of the
  // run time. Checkpoint flushes before each fork.
  in_stream.write(output.data(), output.size());
}

// ---------------------------------------------------------------------------

void Delete_Rules()
{
  map<string, Rule*>::iterator a_rule;
  for (a_rule = name_to_rule.begin(); a_rule != name_to_rule.end(); a_rule++)
    delete a_rule->second;
}

// ---------------------------------------------------------------------------

void Generate(Rule *in_root, unsigned int in_length,
              unsigned long in_maximum_strings)
{
  cout << "Initializing grammar..." << endl;

  Rule::Set_Requested_Length(in_length);

  in_root->Initialize(in_length);

  cout << "Generating strings..." << endl;

  // Counted in memory shared with any forked processes
  unsigned long strings_printed = 0;

  while((in_maximum_strings == 0 || strings_printed < in_maximum_strings) &&
        in_root->Check_For_String())
  {
#ifdef SHORT_RULE_TRACE
    Print_Strings(cerr,in_root);
#endif // SHORT_RULE_TRACE
    Print_Strings(cout,in_root);
    strings_printed = Checkpoint::Count_String();
  }

  // When -n stops the search early, this may be a forked process. End them
  // all.
  if (in_maximum_strings != 0 && strings_printed >= in_maximum_strings)
    Checkpoint::Finish_Early();
}

// ---------------------------------------------------------------------------

// Print in_count strings of the length chosen uniformly at random from all of
// them, or all of them if there are fewer. See generator/sampler/sampler.h.
// Returns the exit status.

int Sample(const string &in_name, unsigned int in_length,
           unsigned long in_count, unsigned long long in_seed)
{
  if (Sampler::s_unsupported != NULL)
  {
    cerr << "generate -s can't sample this grammar: " <<
      Sampler::s_unsupported << endl;
    return 1;
  }

  const Forest_Symbol &symbol = *name_to_symbol[in_name];
  Rule *root = name_to_rule[in_name];

  const Sample_Count total = Sampler::Count(symbol, in_length);
  if (Sampler::Overflowed())
  {
    cerr << "generate -s can't sample this grammar at length " << in_length <<
      ": it has more than 2^128 derivations" << endl;
    return 1;
  }

  cerr << "Sampling " << in_count << " strings from " << To_String(total) <<
    " derivations, seed " << in_seed << endl;

  cout << "Sampling strings..." << endl;

  Rule::Set_Requested_Length(in_length);

  const Sample_Permutation permutation(total, in_seed);

  // The strings printed are counted in memory shared with any forked
  // processes
  Sample_Count tried = 0;
  while (tried < total && Checkpoint::Strings_Printed() < in_count)
  {
    Sample_Node *derivation =
      Sampler::Unrank(symbol, in_length, permutation(tried));
    tried++;

    // Every rule offers only its part of the derivation, so the search finds
    // its string if the actions accept it, and nothing otherwise. Either way
    // it ends with every action undone.
    root->Set_Sample(derivation);
    root->Initialize(in_length);

    while (root->Check_For_String())
    {
      Print_Strings(cout, root);
      Checkpoint::Count_String();
    }

    delete derivation;
  }

  cout.flush();
  cerr << "Tried " << To_String(tried) << " derivations, " <<
    Checkpoint::Strings_Printed() << " accepted" << endl;

  return 0;
}

// ---------------------------------------------------------------------------

int main(int argc, char *argv[])
{
  // -n <count> stops after printing that many strings. -s <count> prints
  // that many strings chosen uniformly at random instead, and -S <seed>
  // seeds the choice.
  unsigned long maximum_strings = 0;
  unsigned long sample_strings = 0;
  unsigned long long seed = 0;
  bool seed_given = false;

  while (argc >= 3 && (string(argv[1]) == "-n" || string(argv[1]) == "-s" ||
                       string(argv[1]) == "-S"))
  {
    const string option(argv[1]);
    istringstream value_string(argv[2]);

    if (option == "-S")
    {
      if (!(value_string >> seed))
      {
        cerr << "The -S option needs a number\n";
        return 1;
      }

      seed_given = true;
    }
    else
    {
      unsigned long &count =
        option == "-n" ? maximum_strings : sample_strings;

      if (!(value_string >> count) || count == 0)
      {
        cerr << "The " << option << " option needs a positive number of " <<
          "strings\n";
        return 1;
      }
    }

    argc -= 2;
    argv += 2;
  }

  if ((argc != 2 && argc != 3) || (maximum_strings != 0 && sample_strings != 0))
  {
    cerr << "Usage: generate [-n count | -s count [-S seed]] [rule name] " <<
      "<length>\n";
    return 1;
  }

  if (sample_strings != 0 && !seed_given)
  {
    random_device device;
    seed = ((unsigned long long)device() << 32) ^ device() ^
      (unsigned long long)time(NULL);
  }


[[[
foreach my $rule (@{$grammar->{'NONTERMINALS'}})
{
  $OUT .= qq{  name_to_rule["$rule"] = new yagg_${rule}();\n};
}
foreach my $rule (@{$grammar->{'TERMINALS'}})
{
  $OUT .= qq{  name_to_rule["$rule"] = new yagg_${rule}();\n};
}

foreach my $rule (@{$grammar->{'NONTERMINALS'}})
{
  $OUT .= qq{  name_to_symbol["$rule"] = &yagg_${rule}::Symbol();\n};
}

foreach my $rule (@{$grammar->{'TERMINALS'}})
{
  $OUT .= qq{  name_to_symbol["$rule"] = &Terminal_Symbol<yagg_${rule}>();\n};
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
  // The %start symbols. With no rule name, generate prints the strings of
  // each in turn.
  vector<string> start_rules;
[[[
foreach my $rule ($starting_rule, @{$grammar->{'OTHER_STARTS'} || []})
{
  $OUT .= qq{  start_rules.push_back("$rule");\n};
}
]]]
  unsigned int allowed_length;
  bool all_starts = false;

  if (argc == 2)
  {
    chosen_rule = start_rules[0];
    all_starts = start_rules.size() > 1;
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

  if (name_to_rule.find(chosen_rule) == name_to_rule.end())
  {
    cerr << "Unknown rule \"" << chosen_rule << "\". Rules are:";
    map<string, Rule*>::iterator a_rule;
    for (a_rule = name_to_rule.begin(); a_rule != name_to_rule.end(); a_rule++)
      cerr << " " << a_rule->first;
    cerr << endl;

    Delete_Rules();
    return 1;
  }

  // With several start symbols, the length has to suit at least one
  unsigned int minimum_length = name_to_minimum_length[chosen_rule];
  if (all_starts)
    for (unsigned int i = 0; i < start_rules.size(); i++)
      if (name_to_minimum_length[start_rules[i]] < minimum_length)
        minimum_length = name_to_minimum_length[start_rules[i]];

  if (allowed_length < minimum_length)
  {
    cerr << "You must provide a number greater than or equal to " <<
      minimum_length << endl;

    Delete_Rules();
    return 1;
  }

  if (!all_starts)
  {
    // Look the rule up once: a map lookup with a string key for every string
    // took about a quarter of the time for hexadecimal.yg
    int status = 0;

    if (sample_strings != 0)
      status = Sample(chosen_rule, allowed_length, sample_strings, seed);
    else
      Generate(name_to_rule[chosen_rule], allowed_length, maximum_strings);

    Delete_Rules();
    return status;
  }

  // Each start symbol is generated in its own process, so that rules and
  // checkpoint forks begin afresh, and -n counts the strings of each. The
  // child handles Ctrl-C and reports; this process waits for it.
  signal(SIGINT, SIG_IGN);

  int status = 0;

  for (unsigned int i = 0; i < start_rules.size() && status == 0; i++)
  {
    cout << "Start symbol " << start_rules[i] << ":" << endl;

    if (allowed_length < name_to_minimum_length[start_rules[i]])
    {
      cout.flush();
      cerr << "No strings of length " << allowed_length << " from " <<
        start_rules[i] << " (shortest is " <<
        name_to_minimum_length[start_rules[i]] << ")" << endl;
      continue;
    }

    cout.flush();
    fflush(NULL);

    pid_t pid = fork();

    if (pid < 0)
    {
      perror("yagg generator: fork failed");
      status = 1;
      break;
    }

    if (pid == 0)
    {
      signal(SIGINT, SIG_DFL);
      if (sample_strings != 0)
      {
        int sample_status =
          Sample(start_rules[i], allowed_length, sample_strings, seed);
        if (sample_status != 0)
        {
          Delete_Rules();
          exit(sample_status);
        }
      }
      else
        Generate(name_to_rule[start_rules[i]], allowed_length,
          maximum_strings);

      if (Checkpoint::Strings_Printed() == 0)
      {
        cout.flush();
        cerr << "No strings of length " << allowed_length << " from " <<
          start_rules[i] << endl;
      }

      Delete_Rules();
      exit(0);
    }

    int child_status;
    while (waitpid(pid, &child_status, 0) < 0)
    {
      if (errno != EINTR)
      {
        perror("yagg generator: waitpid failed");
        child_status = 1 << 8;
        break;
      }
    }

    if (WIFEXITED(child_status))
      status = WEXITSTATUS(child_status);
    else
      status = 128 + WTERMSIG(child_status);
  }

  Delete_Rules();
  return status;
}
