#ifndef SAMPLER_H
#define SAMPLER_H

#include <string>
#include <vector>
#include <map>
#include <utility>

using namespace std;

#include "generator/forest/forest.h"

// Uniform random sampling of the strings of a given length, without
// enumerating them (generate -s). See the "Random sampling" section of yagg's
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
  // The number of derivations of the rules of the production from in_index
  // on, when they have in_length in total. It doesn't depend on the length of
  // the production's nonterminal, so it is kept per production.
  static Sample_Count Suffix(const Forest_Symbol::Production &in_production,
    const unsigned int in_index, const unsigned int in_length);

  static void Unrank_Into(Sample_Node &out_node,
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
