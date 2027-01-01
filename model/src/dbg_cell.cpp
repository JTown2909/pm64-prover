// dbg_cell: print every abstract path output of one lemma step over one cell
// usage: dbg_cell world step(push2|move|foot|mount|ride|dismount) air x0 x1 z0 z1 y0 y1 [yaw0 yaw1 sp0 sp1 ovoff]
#include "../../proof/inv.h"
int main(int argc, char** argv) {
    load_world(argv[1]); std::string s = argv[2];
    void (*st)(F*, F*) = s == "push2" ? step_push2 : s == "mount" ? step_mount : s == "ride" ? step_ride : s == "dismount" ? step_dismount : step_foot;
    Cell c; c.airborne = atoi(argv[3]); c.x = F(strtof(argv[4], 0), strtof(argv[5], 0)); c.z = F(strtof(argv[6], 0), strtof(argv[7], 0));
    c.y = F(strtof(argv[8], 0), strtof(argv[9], 0));
    if (argc > 13) { c.yaw = F(strtof(argv[10], 0), strtof(argv[11], 0)); c.speed = F(strtof(argv[12], 0), strtof(argv[13], 0)); }
    if (argc > 14) c.overlapsOff = atoi(argv[14]);
    gCell = c; std::vector<PathOut> o; std::string why;
    if (!run_paths(st, o, &why)) { printf("imprecise: %s\n", why.c_str()); return 1; }
    Region P = ring_region_pf(2.0), Jr = ring_region(3.0);
    for (auto& p : o) printf("x [%.5f %.5f] z [%.5f %.5f]  in I_pf(2) %d  in J %d\n", p.x.lo, p.x.hi, p.z.lo, p.z.hi, box_in(P, p.x, p.z), box_in(Jr, p.x, p.z));
    printf("%zu paths, %ld inner paths\n", o.size(), gPathsRun);
}
