#pragma once
#include "engine.h"
#include <functional>
// all abstract paths of one lemma step from gCell; returns false (with reason) if imprecise
struct PathOut { F x, z; };
inline bool run_paths(void (*step)(F*, F*), std::vector<PathOut>& outs, std::string* why, long maxPaths = 200000) {
    Oracle o; Oracle* save = gOracle; gOracle = &o; outs.clear(); gSumCache.clear();
    try {
        do { o.begin(); F x, z; step(&x, &z); outs.push_back({x, z}); if ((long)outs.size() > maxPaths) throw Imprecise("too many paths"); } while (o.next());
    } catch (Imprecise& e) { gOracle = save; if (why) *why = e.what(); return false; }
    gOracle = save; return true;
}
