#ifndef SAMPLER_H
#define SAMPLER_H

#include <string>
#include <vector>
#include <map>
#include <utility>

using namespace std;

#include "generator/forest/forest.h"

// Uniform random sampling of the strings of a given length, without
// enumerating them (generate -n). See the -n option in yagg's
// documentation.
//
// The derivations of a symbol at a length, ignoring actions, are counted per
// symbol and length from the grammar's Forest_Symbols, the same structure the
// lazy forest uses. Each number below the count names one derivation:
// Unrank turns it into a tree of choices (a production and a length for each
// rule of it at each nonterminal, a token at each terminal). The generator
// then searches with every rule forced to its choice, so that the actions
// run as they always do: the derivation gives one string if they accept it
// and none if one calls yyerror(), and leaves nothing in effect either way.
//
// The numbers are tried in the order of a keyed pseudo-random permutation of
// all of them, so none is tried twice and nothing is recorded. The strings
// the actions accept are thus a uniform sample of the strings the generator
// would print.

// Counts are 128-bit. Grammars with more derivations at a length than that
// aren't supported yet.
__extension__ typedef unsigned __int128 Sample_Count;

// A derivation: the choice at one of its nodes, and its children
struct Sample_Node
{
  const Forest_Symbol *symbol;
  unsigned int length;
  // A nonterminal's production, as an index into symbol->productions, and
  // the lengths of its rules
  unsigned int production;
  vector<unsigned int> allocation;
  vector<Sample_Node*> children;
  // A terminal's token, as an index into the strings it gives at its length
  unsigned int token;

  Sample_Node() : symbol(NULL), length(0), production(0), token(0) {}
  ~Sample_Node();

private:
  Sample_Node(const Sample_Node &);
  Sample_Node& operator=(const Sample_Node &);
};

class Sampler
{
public:
  // The number of derivations of the symbol at the length, ignoring actions.
  // Sets Overflowed() if it doesn't fit in a Sample_Count.
  static Sample_Count Count(const Forest_Symbol &in_symbol,
    const unsigned int in_length);
  static bool Overflowed() { return s_overflowed; }

  // The derivation numbered in_index, below Count(in_symbol, in_length).
  // The caller deletes it.
  static Sample_Node* Unrank(const Forest_Symbol &in_symbol,
    const unsigned int in_length, Sample_Count in_index);

  // A derivation's tokens, as Forest_Cursor writes them
  static void Append_Tokens(const Sample_Node *in_node, string &out_string);

  // Why the grammar can't be sampled, or NULL. Written by yagg in
  // model/utility/grammar_properties.cc.
  static const char* const s_unsupported;

private:
  // How many instances of each equivalence terminal a tree has, by the
  // terminal's number in s_classes, with no trailing zeros. A tree with k
  // instances of a terminal gives one string for each way of giving them
  // values up to renaming (Completions), whatever the trees around it, so
  // trees are counted by their occurrences alone. This counts the strings
  // the generator prints, since strings that only rename values are one.
  typedef vector<unsigned int> Occurrences;
  typedef map<Occurrences, Sample_Count> Counts_By_Occurrences;

  static Occurrences Plus(const Occurrences &a, const Occurrences &b);
  // a - b, or false if b has more of some class
  static bool Minus(const Occurrences &a, const Occurrences &b,
    Occurrences &out_difference);

  // Find the equivalence terminals below the symbol, and which symbols have
  // one below them
  static void Prepare(const Forest_Symbol &in_symbol);
  static bool Has_Equivalence(const Forest_Symbol &in_symbol);

  // The trees of the symbol at the length, by their occurrences
  static const Counts_By_Occurrences& Count_Trees(
    const Forest_Symbol &in_symbol, const unsigned int in_length);
  static const Counts_By_Occurrences& Suffix_Trees(
    const Forest_Symbol::Production &in_production,
    const unsigned int in_index, const unsigned int in_length);

  // The ways to give values to in_remaining more instances of the terminal,
  // when earlier ones use in_used values: each reuses one of them or takes
  // the next one, if the terminal has it
  static Sample_Count Completions(const Forest_Symbol &in_terminal,
    const unsigned int in_remaining, const unsigned int in_used);
  // The product of Completions(terminal, k, 0) over the classes
  static Sample_Count Value_Choices(const Occurrences &in_occurrences);

  // The tree numbered in_index among those of the symbol at the length with
  // the occurrences. Equivalence terminals get their tokens afterward.
  static void Unrank_Into(Sample_Node &out_node,
    const Forest_Symbol &in_symbol, const unsigned int in_length,
    const Occurrences &in_occurrences, Sample_Count in_index);
  // The equivalence terminals of a tree, per class, in string order
  static void Collect_Occurrences(Sample_Node *in_node,
    vector< vector<Sample_Node*> > &io_occurrences);

  static Sample_Count Plain_Count(const Forest_Symbol &in_symbol,
    const unsigned int in_length);

  // Whether rule in_index of the production can have in_child_length, and
  // the rules after it the rest of in_length. Counting skips the lengths
  // that can't, which are most of them in a large grammar.
  static bool Has_Strings(const Forest_Symbol::Production &in_production,
    const unsigned int in_index, const unsigned int in_child_length,
    const unsigned int in_length);

  // Each equivalence terminal's number in Occurrences, and the terminal
  // with each number
  static map<const Forest_Symbol*, unsigned int> s_classes;
  static vector<const Forest_Symbol*> s_class_terminals;
  // Whether each symbol seen has an equivalence terminal below it
  static map<const Forest_Symbol*, bool> s_has_equivalence;
  static map<const Forest_Symbol*,
    map<unsigned int, Counts_By_Occurrences> > s_tree_counts;
  static map<const Forest_Symbol::Production*,
    map< pair<unsigned int, unsigned int>, Counts_By_Occurrences > >
    s_tree_suffixes;
  // Per terminal, Completions by remaining and used, kept like s_counts
  static map<const Forest_Symbol*, vector< vector<Sample_Count> > >
    s_completions;

  // The number of derivations of the rules of the production from in_index
  // on, when they have in_length in total. It doesn't depend on the length of
  // the production's nonterminal, so it is kept per production.
  static Sample_Count Suffix(const Forest_Symbol::Production &in_production,
    const unsigned int in_index, const unsigned int in_length);

  // Plain_Count and Plain_Unrank_Into are for symbols with no equivalence
  // terminal below them
  static void Plain_Unrank_Into(Sample_Node &out_node,
    const Forest_Symbol &in_symbol, const unsigned int in_length,
    Sample_Count in_index);

  static Sample_Count Add(const Sample_Count a, const Sample_Count b);
  static Sample_Count Multiply(const Sample_Count a, const Sample_Count b);

  // Per symbol, the count at each length; 0 means unknown, otherwise the
  // count plus 1 (so a count of the maximum is treated as overflow)
  static map<const Forest_Symbol*, vector<Sample_Count> > s_counts;
  // Per production, Suffix at each index and length, kept like s_counts
  static map<const Forest_Symbol::Production*,
    vector< vector<Sample_Count> > > s_suffixes;
  static bool s_overflowed;
};

// ---------------------------------------------------------------------------

// A keyed pseudo-random permutation of [0, N): a balanced Feistel network on
// the smallest even number of bits that holds N - 1, with cycle walking for
// the values of N and above. At most 4 tries per value on average. The i-th
// value for i = 0, 1, ... visits every number below N once.
class Sample_Permutation
{
public:
  Sample_Permutation(const Sample_Count in_size, const unsigned long long in_seed);

  Sample_Count operator()(const Sample_Count in_position) const;

private:
  static const unsigned int ROUNDS = 6;

  Sample_Count m_size;
  unsigned int m_half_bits;
  unsigned long long m_mask;
  unsigned long long m_keys[ROUNDS];

  Sample_Count Encrypt(const Sample_Count in_value) const;
};

// Writes a Sample_Count in decimal
string To_String(Sample_Count in_count);

#endif // SAMPLER_H
