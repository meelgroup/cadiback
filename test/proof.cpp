// Checks the LRAT steps that doit() reports, and that they show what it returns.
// Usage: proof [first seed] [number of CNFs]

#include "cadiback.h"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <random>
#include <set>

using Clause = std::vector<int>;

static void fail (const char *what, int64_t id, int seed) {
  printf ("ERROR: seed %d clause %ld: %s\n", seed, (long) id, what);
  exit (1);
}

struct Checker : CadiBack::Proof {
  const std::vector<Clause> &cls;
  const int seed;
  std::map<int64_t, Clause> known;
  size_t steps = 0;
  Checker (const std::vector<Clause> &cls, int seed) : cls (cls), seed (seed) {}

  void input (int64_t id, size_t nth) override {
    if (nth >= cls.size ()) fail ("not an input", id, seed);
    if (!known.emplace (id, cls[nth]).second) fail ("ID used twice", id, seed);
  }
  void derived (int64_t id, const Clause &cl,
                const std::vector<int64_t> &chain) override {
    steps++;
    std::set<int> no;
    for (int l : cl) no.insert (l);
    bool conflict = false;
    for (int64_t h : chain) {
      if (!known.count (h)) fail ("unknown clause in the chain", id, seed);
      std::set<int> left;
      for (int l : known[h])
        if (!no.count (l)) left.insert (l);
      if (left.empty ()) { conflict = true; break; }
      if (left.size () == 1) no.insert (-*left.begin ());
    }
    if (!conflict) fail ("does not follow", id, seed);
    if (!known.emplace (id, cl).second) fail ("ID used twice", id, seed);
  }
  void is (int64_t id, Clause cl) {
    if (!id) fail ("no ID", id, seed);
    if (!known.count (id)) fail ("unknown result", id, seed);
    Clause have = known[id];
    std::sort (cl.begin (), cl.end ());
    std::sort (have.begin (), have.end ());
    cl.erase (std::unique (cl.begin (), cl.end ()), cl.end ());
    if (cl != have) fail ("another clause than the result", id, seed);
  }
};

int main (int argc, char **argv) {
  const int first = argc > 1 ? atoi (argv[1]) : 1;
  const int num = argc > 2 ? atoi (argv[2]) : 500;
  size_t steps = 0, backbones = 0, bins = 0, eqs = 0, unsat = 0;
  for (int seed = first; seed < first + num; seed++) {
    std::mt19937 rnd (seed);
    const int vars = 20 + rnd () % 180;
    const double ratio = 2 + (rnd () % 25) / 10.0;
    const bool planted = rnd () % 10; // Then with a solution.
    std::vector<bool> sol (vars + 1);
    for (int v = 1; v <= vars; v++) sol[v] = rnd () % 2;
    auto sat = [&] (int l) { return sol[abs (l)] == (l > 0); };
    std::vector<Clause> cls;
    while (cls.size () < vars * ratio) {
      const size_t size = rnd () % 6 ? 3 : 2;
      std::set<int> vs;
      while (vs.size () < size) vs.insert (1 + rnd () % vars);
      Clause cl;
      for (int v : vs) cl.push_back (rnd () % 2 ? v : -v);
      if (planted && std::none_of (cl.begin (), cl.end (), sat))
        continue;
      cls.push_back (cl);
      if (rnd () % 20 == 0 && (!planted || sat (cl[0]) == sat (cl[1]))) // An equivalence.
        cls.push_back ({cl[0], -cl[1]}), cls.push_back ({-cl[0], cl[1]});
    }
    // Otherwise there are no equivalences in CNFs of this size.
    const bool often = seed % 2;
    for (const char *o : {"inprobeint", "elimint", "reduceint"})
      if (!CadiBack::set_cadical_option (o, often ? 1 : *o == 'i' ? 100 : *o == 'e' ? 2000 : 25))
        fail ("no such option", 0, seed);
    for (const char *o : {"lucky", "walk"})
      CadiBack::set_cadical_option (o, !often);

    std::vector<int> cnf;
    for (const auto &cl : cls) {
      cnf.insert (cnf.end (), cl.begin (), cl.end ());
      cnf.push_back (0);
    }

    std::vector<int> drop, backbone, red;
    std::vector<std::pair<int, int>> eq;
    bool limit = false;
    Checker check (cls, seed);
    CadiBack::ProofIDs ids;
    const int res = CadiBack::doit (cnf, 0, drop, backbone, red, eq, -1,
                                    &limit, "c ", check, ids);
    steps += check.steps;

    std::vector<int> backbone2, red2;
    std::vector<std::pair<int, int>> eq2;
    const int res2 = CadiBack::doit (cnf, 0, drop, backbone2, red2, eq2);
    std::sort (backbone.begin (), backbone.end ());
    std::sort (backbone2.begin (), backbone2.end ());
    if (res != res2 || backbone != backbone2)
      fail ("another result without a proof", 0, seed);

    if (res == 20) {
      check.is (ids.empty, {});
      unsat++;
      continue;
    }
    if (ids.backbone.size () != backbone.size () ||
        ids.red_cls.size () * 3 != red.size () || ids.eqlits.size () != eq.size ())
      fail ("wrong number of IDs", 0, seed);
    for (int64_t id : ids.backbone) {
      if (!id || !check.known.count (id) || check.known[id].size () != 1 ||
          !std::binary_search (backbone.begin (), backbone.end (), check.known[id][0]))
        fail ("not a backbone literal", id, seed);
    }
    for (size_t i = 0; i < ids.red_cls.size (); i++)
      check.is (ids.red_cls[i], {red[3 * i], red[3 * i + 1]});
    for (size_t i = 0; i < eq.size (); i++) {
      check.is (ids.eqlits[i].first, {-eq[i].first, eq[i].second});
      check.is (ids.eqlits[i].second, {eq[i].first, -eq[i].second});
    }
    backbones += backbone.size ();
    bins += ids.red_cls.size ();
    eqs += eq.size ();
  }
  printf ("OK: %zu steps, %zu backbone literals, %zu binaries, %zu equivalences, %zu unsatisfiable\n",
          steps, backbones, bins, eqs, unsat);
  return 0;
}
