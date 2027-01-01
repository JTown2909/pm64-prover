#include "lemma.h"
int main(int argc, char** argv) {
    load_world(argv[1]);
    float x = strtof(argv[2], 0), y = strtof(argv[3], 0), z = strtof(argv[4], 0), s0 = atof(argv[5]), s1 = atof(argv[6]);
    gCell = Cell(); gCell.x = F(x); gCell.y = F(y); gCell.z = F(z); gCell.speed = F(s0, s1); gCell.yaw = F(0.0f); gCell.yaw2 = F(0.0f);
    std::vector<PathOut> outs; std::string why;
    bool ok = run_paths(step_mount, outs, &why);
    printf("ok %d paths %zu %s\n", ok, outs.size(), why.c_str());
    for (auto& o : outs) printf("  x[%.4f %.4f] z[%.4f %.4f]\n", o.x.lo, o.x.hi, o.z.lo, o.z.hi);
}
