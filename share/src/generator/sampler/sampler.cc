#include "generator/sampler/sampler.h"
#include "generator/rule/rule.h"

#include <cassert>
#include <set>

map<const Forest_Symbol*, vector<Sample_Count> > Sampler::s_counts;
map<const Forest_Symbol::Production*, vector< vector<Sample_Count> > >
  Sampler::s_suffixes;
bool Sampler::s_overflowed = false;
map<const Forest_Symbol*, unsigned int> Sampler::s_classes;
map<const Forest_Symbol*, bool> Sampler::s_has_equivalence;
map<const Forest_Symbol*,
  map< pair<unsigned int, Sampler::State>, Sampler::Counts_By_State > >
  Sampler::s_state_counts;
map<const Forest_Symbol::Production*,
  map< pair< pair<unsigned int, unsigned int>, Sampler::State>,
    Sampler::Counts_By_State > > Sampler::s_state_suffixes;

static const Sample_Count MAXIMUM_COUNT = ~(Sample_Count)0;

// ---------------------------------------------------------------------------

Sample_Node::~Sample_Node()
{
  for (vector<Sample_Node*>::iterator a_child = children.begin();
       a_child != children.end(); a_child++)
    delete *a_child;
}

// ---------------------------------------------------------------------------

Sample_Count Sampler::Add(const Sample_Count a, const Sample_Count b)
{
  if (MAXIMUM_COUNT - a < b)
  {
    s_overflowed = true;
    return MAXIMUM_COUNT;
  }

  return a + b;
}

// ---------------------------------------------------------------------------

Sample_Count Sampler::Multiply(const Sample_Count a, const Sample_Count b)
{
  if (a != 0 && b > MAXIMUM_COUNT / a)
  {
    s_overflowed = true;
    return MAXIMUM_COUNT;
  }

  return a * b;
}

// ---------------------------------------------------------------------------

bool Sampler::Has_Strings(const Forest_Symbol::Production &in_production,
  const unsigned int in_index, const unsigned int in_child_length,
  const unsigned int in_length)
{
  return Forest::Has_Strings(*in_production.children[in_index],
      in_child_length) &&
    Forest::Suffix_Has_Strings(in_production, in_index + 1,
      in_length - in_child_length);
}

// ---------------------------------------------------------------------------

Sample_Count Sampler::Plain_Count(const Forest_Symbol &in_symbol,
  const unsigned int in_length)
{
  // Once a count is too big, the sample can't be taken: stop counting, so
  // that a long length doesn't take long to find that out
  if (s_overflowed)
    return MAXIMUM_COUNT;

  vector<Sample_Count> &known = s_counts[&in_symbol];
  if (in_length < known.size() && known[in_length] != 0)
    return known[in_length] - 1;

  // A nonterminal that needs itself at the same length gets no strings that
  // way, as when the generator searches. Without a same-length cycle (which
  // the sampler refuses) this never happens.
  static set< pair<const Forest_Symbol*,unsigned int> > in_progress;
  const pair<const Forest_Symbol*,unsigned int> key(&in_symbol, in_length);
  if (in_progress.count(key))
    return 0;

  Sample_Count count = 0;

  if (in_symbol.is_terminal)
  {
    count = in_symbol.terminal_tokens(in_length).size();
  }
  else
  {
    in_progress.insert(key);

    for (vector<Forest_Symbol::Production>::const_iterator a_production =
           in_symbol.productions.begin();
         a_production != in_symbol.productions.end(); a_production++)
      if (a_production->Applies(in_length))
        count = Add(count, Suffix(*a_production, 0, in_length));

    in_progress.erase(key);
  }

  if (count == MAXIMUM_COUNT)
    s_overflowed = true;

  // s_counts may have grown while counting the productions
  vector<Sample_Count> &memo = s_counts[&in_symbol];
  if (memo.size() <= in_length)
    memo.resize(in_length + 1, 0);
  memo[in_length] = count == MAXIMUM_COUNT ? MAXIMUM_COUNT : count + 1;

  return count;
}

// ---------------------------------------------------------------------------

Sample_Count Sampler::Suffix(const Forest_Symbol::Production &in_production,
  const unsigned int in_index, const unsigned int in_length)
{
  const unsigned int rules = in_production.children.size();

  if (in_index == rules)
    return in_length == 0 ? 1 : 0;

  if (s_overflowed)
    return MAXIMUM_COUNT;

  vector< vector<Sample_Count> > &all = s_suffixes[&in_production];
  if (all.size() < rules)
    all.resize(rules);
  if (in_length < all[in_index].size() && all[in_index][in_length] != 0)
    return all[in_index][in_length] - 1;

  const Forest_Symbol &child = *in_production.children[in_index];

  Sample_Count suffix = 0;
  for (unsigned int length = 0; length <= in_length; length++)
  {
    if (!Has_Strings(in_production, in_index, length, in_length))
      continue;

    const Sample_Count child_count = Plain_Count(child, length);
    if (child_count == 0)
      continue;

    const Sample_Count rest = Suffix(in_production, in_index + 1,
      in_length - length);
    if (rest != 0)
      suffix = Add(suffix, Multiply(child_count, rest));
  }

  if (suffix == MAXIMUM_COUNT)
    s_overflowed = true;

  // s_suffixes may have grown while counting
  vector<Sample_Count> &memo = s_suffixes[&in_production][in_index];
  if (memo.size() <= in_length)
    memo.resize(in_length + 1, 0);
  memo[in_length] = suffix == MAXIMUM_COUNT ? MAXIMUM_COUNT : suffix + 1;

  return suffix;
}

// ---------------------------------------------------------------------------

void Sampler::Plain_Unrank_Into(Sample_Node &out_node,
  const Forest_Symbol &in_symbol, const unsigned int in_length,
  Sample_Count in_index)
{
  out_node.symbol = &in_symbol;
  out_node.length = in_length;

  if (in_symbol.is_terminal)
  {
    assert(in_index < in_symbol.terminal_tokens(in_length).size());
    out_node.token = (unsigned int)in_index;
    return;
  }

  for (unsigned int p = 0; p < in_symbol.productions.size(); p++)
  {
    const Forest_Symbol::Production &production = in_symbol.productions[p];

    if (!production.Applies(in_length))
      continue;

    const Sample_Count production_count = Suffix(production, 0, in_length);

    if (in_index >= production_count)
    {
      in_index -= production_count;
      continue;
    }

    out_node.production = p;

    // Split the index among the rules: for each rule in turn, the blocks
    // for each of its lengths, then within a block the rule's own index and
    // the index of the rules after it
    unsigned int remaining = in_length;
    for (unsigned int i = 0; i < production.children.size(); i++)
    {
      const Forest_Symbol &child = *production.children[i];

      for (unsigned int length = 0; length <= remaining; length++)
      {
        // As in Suffix, the rules after this one are counted only at the
        // lengths that this one has derivations for. Counting them at the
        // others can overflow, though no derivation has those lengths, and
        // an overflow stops all counting.
        const Sample_Count child_count = Plain_Count(child, length);
        if (child_count == 0)
          continue;

        const Sample_Count rest = Suffix(production, i + 1,
          remaining - length);
        const Sample_Count block = rest == 0 ? 0 :
          Multiply(child_count, rest);

        if (in_index >= block)
        {
          in_index -= block;
          continue;
        }

        out_node.allocation.push_back(length);
        out_node.children.push_back(new Sample_Node);
        Plain_Unrank_Into(*out_node.children.back(), child, length,
          in_index / rest);
        in_index %= rest;
        remaining -= length;
        break;
      }
    }

    assert(remaining == 0 && in_index == 0);
    return;
  }

  assert(false);
}

// ---------------------------------------------------------------------------

void Sampler::Prepare(const Forest_Symbol &in_symbol)
{
  if (s_has_equivalence.count(&in_symbol))
    return;

  // Every symbol reachable from this one, each once
  vector<const Forest_Symbol*> symbols(1, &in_symbol);
  s_has_equivalence[&in_symbol] = false;
  for (unsigned int i = 0; i < symbols.size(); i++)
  {
    const Forest_Symbol &symbol = *symbols[i];

    if (symbol.equivalence_values != NULL)
    {
      s_has_equivalence[&symbol] = true;
      if (!s_classes.count(&symbol))
      {
        const unsigned int number = s_classes.size();
        s_classes[&symbol] = number;
      }
    }

    for (vector<Forest_Symbol::Production>::const_iterator a_production =
           symbol.productions.begin();
         a_production != symbol.productions.end(); a_production++)
      for (vector<const Forest_Symbol*>::const_iterator a_child =
             a_production->children.begin();
           a_child != a_production->children.end(); a_child++)
        if (!s_has_equivalence.count(*a_child))
        {
          s_has_equivalence[*a_child] = false;
          symbols.push_back(*a_child);
        }
  }

  // A symbol has an equivalence terminal below it if one of its rules does
  bool changed = true;
  while (changed)
  {
    changed = false;

    for (unsigned int i = 0; i < symbols.size(); i++)
    {
      const Forest_Symbol &symbol = *symbols[i];
      if (s_has_equivalence[&symbol])
        continue;

      for (vector<Forest_Symbol::Production>::const_iterator a_production =
             symbol.productions.begin();
           a_production != symbol.productions.end() &&
             !s_has_equivalence[&symbol]; a_production++)
        for (vector<const Forest_Symbol*>::const_iterator a_child =
               a_production->children.begin();
             a_child != a_production->children.end(); a_child++)
          if (s_has_equivalence[*a_child])
          {
            s_has_equivalence[&symbol] = true;
            changed = true;
            break;
          }
    }
  }
}

// ---------------------------------------------------------------------------

bool Sampler::Has_Equivalence(const Forest_Symbol &in_symbol)
{
  map<const Forest_Symbol*, bool>::const_iterator found =
    s_has_equivalence.find(&in_symbol);
  return found != s_has_equivalence.end() && found->second;
}

// ---------------------------------------------------------------------------

Sample_Count Sampler::Count(const Forest_Symbol &in_symbol,
  const unsigned int in_length)
{
  Prepare(in_symbol);

  if (!Has_Equivalence(in_symbol))
    return Plain_Count(in_symbol, in_length);

  const Counts_By_State &counts =
    Count(in_symbol, in_length, State(s_classes.size(), 0));

  Sample_Count total = 0;
  for (Counts_By_State::const_iterator a_count = counts.begin();
       a_count != counts.end(); a_count++)
    total = Add(total, a_count->second);

  return total;
}

// ---------------------------------------------------------------------------

const Sampler::Counts_By_State& Sampler::Count(
  const Forest_Symbol &in_symbol, const unsigned int in_length,
  const State &in_state)
{
  map< pair<unsigned int, State>, Counts_By_State > &known =
    s_state_counts[&in_symbol];
  const pair<unsigned int, State> key(in_length, in_state);

  map< pair<unsigned int, State>, Counts_By_State >::iterator found =
    known.find(key);
  if (found != known.end())
    return found->second;

  // A nonterminal that needs itself at the same length gets no strings that
  // way, as in Plain_Count. Asking for it while counting it happens when
  // it is the first rule of one of its productions, before the length of
  // the rules after it is known to be impossible.
  static set< pair<const Forest_Symbol*, pair<unsigned int, State> > >
    in_progress;
  const pair<const Forest_Symbol*, pair<unsigned int, State> >
    progress_key(&in_symbol, key);
  if (in_progress.count(progress_key))
  {
    static const Counts_By_State none;
    return none;
  }

  Counts_By_State counts;

  if (s_overflowed)
  {
    // Counting is over; any answer will do
  }
  else if (!Has_Equivalence(in_symbol))
  {
    const Sample_Count count = Plain_Count(in_symbol, in_length);
    if (count != 0)
      counts[in_state] = count;
  }
  else if (in_symbol.is_terminal)
  {
    // An equivalence terminal: any of the values in use, or the next one if
    // it has one
    if (in_length == 1)
    {
      const unsigned int c = s_classes[&in_symbol];
      const unsigned int used = in_state[c];

      if (used > 0)
        counts[in_state] = used;

      if (in_symbol.equivalence_values(used + 1) > used)
      {
        State next(in_state);
        next[c]++;
        counts[next] = 1;
      }
    }
  }
  else
  {
    in_progress.insert(progress_key);

    for (vector<Forest_Symbol::Production>::const_iterator a_production =
           in_symbol.productions.begin();
         a_production != in_symbol.productions.end(); a_production++)
    {
      if (!a_production->Applies(in_length) ||
          !Forest::Suffix_Has_Strings(*a_production, 0, in_length))
        continue;

      const Counts_By_State &production_counts =
        Suffix(*a_production, 0, in_length, in_state);

      for (Counts_By_State::const_iterator a_count =
             production_counts.begin();
           a_count != production_counts.end(); a_count++)
        counts[a_count->first] = Add(counts[a_count->first], a_count->second);
    }

    in_progress.erase(progress_key);
  }

  return s_state_counts[&in_symbol][key] = counts;
}

// ---------------------------------------------------------------------------

const Sampler::Counts_By_State& Sampler::Suffix(
  const Forest_Symbol::Production &in_production,
  const unsigned int in_index, const unsigned int in_length,
  const State &in_state)
{
  const pair< pair<unsigned int, unsigned int>, State> key(
    make_pair(in_index, in_length), in_state);

  map< pair< pair<unsigned int, unsigned int>, State>, Counts_By_State >
    &known = s_state_suffixes[&in_production];
  map< pair< pair<unsigned int, unsigned int>, State>, Counts_By_State >
    ::iterator found = known.find(key);
  if (found != known.end())
    return found->second;

  Counts_By_State counts;

  if (in_index == in_production.children.size())
  {
    if (in_length == 0)
      counts[in_state] = 1;
  }
  else if (!s_overflowed)
  {
    const Forest_Symbol &child = *in_production.children[in_index];

    for (unsigned int length = 0; length <= in_length; length++)
    {
      if (!Has_Strings(in_production, in_index, length, in_length))
        continue;

      // References stay valid while computing the rest adds to the maps
      // they are in, since a map's elements don't move
      const Counts_By_State &child_counts = Count(child, length, in_state);

      for (Counts_By_State::const_iterator a_child_count =
             child_counts.begin();
           a_child_count != child_counts.end(); a_child_count++)
      {
        const Counts_By_State &rest_counts = Suffix(in_production,
          in_index + 1, in_length - length, a_child_count->first);

        for (Counts_By_State::const_iterator a_rest_count =
               rest_counts.begin();
             a_rest_count != rest_counts.end(); a_rest_count++)
          counts[a_rest_count->first] = Add(counts[a_rest_count->first],
            Multiply(a_child_count->second, a_rest_count->second));
      }
    }
  }

  return s_state_suffixes[&in_production][key] = counts;
}

// ---------------------------------------------------------------------------

static Sample_Count Count_For(const map<vector<unsigned int>, Sample_Count>
  &in_counts, const vector<unsigned int> &in_state)
{
  map<vector<unsigned int>, Sample_Count>::const_iterator found =
    in_counts.find(in_state);
  return found == in_counts.end() ? 0 : found->second;
}

// ---------------------------------------------------------------------------

Sample_Node* Sampler::Unrank(const Forest_Symbol &in_symbol,
  const unsigned int in_length, Sample_Count in_index)
{
  Prepare(in_symbol);

  Sample_Node *node = new Sample_Node;

  if (!Has_Equivalence(in_symbol))
  {
    Plain_Unrank_Into(*node, in_symbol, in_length, in_index);
    return node;
  }

  // The derivations are numbered by the state they end in, then within it
  const State start(s_classes.size(), 0);
  const Counts_By_State counts = Count(in_symbol, in_length, start);

  for (Counts_By_State::const_iterator a_count = counts.begin();
       a_count != counts.end(); a_count++)
  {
    if (in_index >= a_count->second)
    {
      in_index -= a_count->second;
      continue;
    }

    Unrank_Into(*node, in_symbol, in_length, start, a_count->first, in_index);
    return node;
  }

  assert(false);
  return node;
}

// ---------------------------------------------------------------------------

void Sampler::Unrank_Into(Sample_Node &out_node,
  const Forest_Symbol &in_symbol, const unsigned int in_length,
  const State &in_state, const State &in_end_state, Sample_Count in_index)
{
  if (!Has_Equivalence(in_symbol))
  {
    assert(in_state == in_end_state);
    Plain_Unrank_Into(out_node, in_symbol, in_length, in_index);
    return;
  }

  out_node.symbol = &in_symbol;
  out_node.length = in_length;

  if (in_symbol.is_terminal)
  {
    // The values in use are tokens 0 to used - 1, and the next one is token
    // used, in the order the terminal offers them
    const unsigned int used = in_state[s_classes[&in_symbol]];
    out_node.token = in_state == in_end_state ? (unsigned int)in_index : used;
    return;
  }

  for (unsigned int p = 0; p < in_symbol.productions.size(); p++)
  {
    const Forest_Symbol::Production &production = in_symbol.productions[p];

    if (!production.Applies(in_length))
      continue;

    const Sample_Count production_count =
      Count_For(Suffix(production, 0, in_length, in_state), in_end_state);

    if (in_index >= production_count)
    {
      in_index -= production_count;
      continue;
    }

    out_node.production = p;

    // For each rule in turn: blocks for each of its lengths and the states
    // it can leave, then within a block the rule's own index and the index
    // of the rules after it
    unsigned int remaining = in_length;
    State state(in_state);
    for (unsigned int i = 0; i < production.children.size(); i++)
    {
      const Forest_Symbol &child = *production.children[i];
      bool found = false;

      for (unsigned int length = 0; length <= remaining && !found; length++)
      {
        if (!Has_Strings(production, i, length, remaining))
          continue;

        const Counts_By_State &child_counts = Count(child, length, state);

        for (Counts_By_State::const_iterator a_child_count =
               child_counts.begin();
             a_child_count != child_counts.end(); a_child_count++)
        {
          const Sample_Count rest = Count_For(Suffix(production, i + 1,
            remaining - length, a_child_count->first), in_end_state);
          const Sample_Count block = Multiply(a_child_count->second, rest);

          if (in_index >= block)
          {
            in_index -= block;
            continue;
          }

          out_node.allocation.push_back(length);
          out_node.children.push_back(new Sample_Node);
          Unrank_Into(*out_node.children.back(), child, length, state,
            a_child_count->first, in_index / rest);
          in_index %= rest;
          remaining -= length;
          state = a_child_count->first;
          found = true;
          break;
        }
      }

      assert(found);
    }

    assert(remaining == 0 && in_index == 0 && state == in_end_state);
    return;
  }

  assert(false);
}

// ---------------------------------------------------------------------------

void Sampler::Append_Tokens(const Sample_Node *in_node, string &out_string)
{
  if (in_node->symbol->is_terminal)
  {
    Rule::Append_Token(
      in_node->symbol->terminal_tokens(in_node->length)[in_node->token],
      out_string);
    return;
  }

  for (vector<Sample_Node*>::const_iterator a_child =
         in_node->children.begin();
       a_child != in_node->children.end(); a_child++)
    Append_Tokens(*a_child, out_string);
}

// ---------------------------------------------------------------------------

static unsigned long long Mix(unsigned long long x)
{
  // splitmix64's finalizer
  x += 0x9e3779b97f4a7c15ULL;
  x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
  x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
  return x ^ (x >> 31);
}

// ---------------------------------------------------------------------------

Sample_Permutation::Sample_Permutation(const Sample_Count in_size,
  const unsigned long long in_seed) : m_size(in_size)
{
  unsigned int bits = 0;
  for (Sample_Count largest = in_size > 0 ? in_size - 1 : 0; largest != 0;
       largest >>= 1)
    bits++;

  m_half_bits = (bits + 1) / 2;
  if (m_half_bits == 0)
    m_half_bits = 1;

  m_mask = m_half_bits >= 64 ? ~0ULL : (1ULL << m_half_bits) - 1;

  unsigned long long state = in_seed;
  for (unsigned int i = 0; i < ROUNDS; i++)
  {
    state = Mix(state);
    m_keys[i] = state;
  }
}

// ---------------------------------------------------------------------------

Sample_Count Sample_Permutation::Encrypt(const Sample_Count in_value) const
{
  unsigned long long left = (unsigned long long)(in_value >> m_half_bits);
  unsigned long long right = (unsigned long long)in_value & m_mask;

  for (unsigned int i = 0; i < ROUNDS; i++)
  {
    const unsigned long long next = left ^ (Mix(right ^ m_keys[i]) & m_mask);
    left = right;
    right = next;
  }

  return ((Sample_Count)left << m_half_bits) | right;
}

// ---------------------------------------------------------------------------

Sample_Count Sample_Permutation::operator()(const Sample_Count in_position) const
{
  assert(in_position < m_size);

  // Walk the cycle until it comes back into range. The network permutes
  // all 2 * m_half_bits bit values, so this permutes those below m_size.
  Sample_Count value = in_position;
  do
    value = Encrypt(value);
  while (value >= m_size);

  return value;
}

// ---------------------------------------------------------------------------

string To_String(Sample_Count in_count)
{
  if (in_count == 0)
    return "0";

  string digits;
  while (in_count != 0)
  {
    digits.insert(digits.begin(), char('0' + (unsigned int)(in_count % 10)));
    in_count /= 10;
  }

  return digits;
}
