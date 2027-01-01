#include "lemma.h"
#include <chrono>
int main(int argc, char** argv) {
    load_world(argv[1]);
    for (auto& L : lemmas(-2, 9.1)) if (L.name == "dismount_a0_next") {
        Concl Q; Q.poly = conclusion_poly(L); conclusion(L, Q.grid);
        Cell c; c.x = F(-370.15649f, -370.15628f); c.z = F(-45.46875f, -45.46851f); c.y = F(36.619f, 36.61901f); c.yaw = F(0.0f); c.speed = F(0.142855f, 0.142856f); c.yaw2 = F(0.0f);
        auto t0 = std::chrono::steady_clock::now(); std::string w; float bad[3];
        bool ok = verify_enum(L, Q, c, &w, bad, 15);
        double s = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        printf("ok %d points %ld  %.3f s  %.1f us/point\n", ok, enum_count(c, 15), s, 1e6 * s / enum_count(c, 15));
    }
}
