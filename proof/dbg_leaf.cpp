#include "lemma.h"
// dbg_leaf world lemma mf mr x0 x1 z0 z1 y0 y1 yaw0 yaw1 s0 s1 yaw20 yaw21
int main(int argc, char** argv) {
    load_world(argv[1]); std::string name = argv[2]; double mf = atof(argv[3]), mr = atof(argv[4]);
    float v[12]; for (int i = 0; i < 12; i++) v[i] = strtof(argv[5 + i], 0);
    for (auto& L : lemmas(mf, mr)) if (L.name == name) {
        Grid Q; conclusion(L, Q);
        gCell = Cell(); gCell.x = F(v[0], v[1]); gCell.z = F(v[2], v[3]); gCell.y = F(v[4], v[5]); gCell.yaw = F(v[6], v[7]); gCell.speed = F(v[8], v[9]); gCell.yaw2 = F(v[10], v[11]);
        gCell.airborne = L.airborne; gCell.overlapsOff = L.overlapsOff;
        std::vector<PathOut> outs; std::string why; bool ok = run_paths(L.step, outs, &why);
        printf("ok %d paths %zu %s\n", ok, outs.size(), why.c_str());
        for (auto& o : outs) printf("  x[%a %a] z[%a %a] inQ %d\n", o.x.lo, o.x.hi, o.z.lo, o.z.hi, Q.box_in(o.x, o.z));
    }
}
