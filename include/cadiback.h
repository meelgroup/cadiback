#pragma once
#include <cstdint>
#include <string>
#include <vector>

#if defined _WIN32
// dllexport only while building the DLL itself, see cadical_export.hpp
#ifdef cadiback_EXPORTS
#define CADIBACK_API __declspec (dllexport)
#else
#define CADIBACK_API
#endif
#else
#define CADIBACK_API __attribute__ ((visibility ("default")))
#endif

namespace CadiBack {
CADIBACK_API int doit (const std::vector<int>& cnf,
    int _verb,
    std::vector<int>& drop_cands,
    std::vector<int>& ret_backbone,
    std::vector<int>& ret_red_cls,
    std::vector<std::pair<int, int>>& ret_eqlits,
    int64_t max_confl = -1,
    bool* limit_hit = nullptr);

// Separate overload (not a defaulted parameter) so the symbol above keeps its
// ABI. Every stdout line starts with prefix; the overload above uses "c o ".
CADIBACK_API int doit (const std::vector<int>& cnf,
    int _verb,
    std::vector<int>& drop_cands,
    std::vector<int>& ret_backbone,
    std::vector<int>& ret_red_cls,
    std::vector<std::pair<int, int>>& ret_eqlits,
    int64_t max_confl,
    bool* limit_hit,
    const std::string& prefix);

// Gets the LRAT proof of what doit() returns: every clause that CaDiCaL derives,
// with the IDs of the clauses that imply it, in order. IDs are > 0 and unique.
class CADIBACK_API Proof {
public:
  virtual ~Proof () = default;
  // The nth clause of cnf, from 0, gets this ID.
  virtual void input (int64_t id, size_t nth) = 0;
  virtual void derived (int64_t id, const std::vector<int>& cl,
      const std::vector<int64_t>& chain) = 0;
};

// The IDs of the returned clauses, 0 if one is not known.
struct ProofIDs {
  std::vector<int64_t> backbone;
  std::vector<int64_t> red_cls;
  // Of {-first, second} and {first, -second}.
  std::vector<std::pair<int64_t, int64_t>> eqlits;
  int64_t empty = 0; // If the result is 20.
};

// As above. Nothing of the proof is kept in memory but the IDs of units and
// binaries.
CADIBACK_API int doit (const std::vector<int>& cnf,
    int _verb,
    std::vector<int>& drop_cands,
    std::vector<int>& ret_backbone,
    std::vector<int>& ret_red_cls,
    std::vector<std::pair<int, int>>& ret_eqlits,
    int64_t max_confl,
    bool* limit_hit,
    const std::string& prefix,
    Proof& proof,
    ProofIDs& ret_ids);

// Set a CaDiCaL option on the solver of every later doit() call, e.g.
// ("lucky", 0). Returns false, and sets nothing, if CaDiCaL has no such option.
CADIBACK_API bool set_cadical_option(const std::string& name, int val);

CADIBACK_API const char* get_version_sha1();
}
