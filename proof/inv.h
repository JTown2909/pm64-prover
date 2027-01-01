// inv.h -- Phase 4 lemma table: the Phase 3 table (lemma.h, unchanged) plus the lemmas of the o434 inductive
// invariant (proof/INVARIANTS.md).  Shared by prover4 (untrusted) and checker4.
//
// New families (all over every binary32 value of their domain):
//   move_a{A}_p{K}_t{IJ}   collision_main_lateral, moving branch, with enableCollisionOverlapsCheck = 1, i.e. the
//                          whole lateral update EXCEPT the final 4-direction pushes (skipping them is the only effect
//                          of that flag in collision_main_lateral).  Premise I_pf(2.0), conclusion J = ring shrunk
//                          by 3.0 (uniform).  A = airborne flags; K = yaw part of 8; IJ = tile.
//   push2_a{A}_t{IJ}       the final pushes (inv_steps.h: step_push2).  Premise J, conclusion I_pf(2.0).
// Composition (checked by model/glue.py from the statement table below): for the moving on-foot frame,
//   pos' = push2(move(pos))   and  move(I_pf(2)) in J,  push2(J) in I_pf(2)   =>   I_pf(2) -> I_pf(2).
#pragma once
#include "lemma.h"
#include "inv_steps.h"
static const double J_MARGIN = 3.0;
inline F tileX(int i) { return F(-392.0f + 25.0f * i, std::nextafter(-392.0f + 25.0f * (i + 1), -INFINITY)); }
inline F tileZ(int j) { return F(-88.0f + 30.0f * j, std::nextafter(-88.0f + 30.0f * (j + 1), -INFINITY)); }
inline std::vector<LemmaSpec> inv_lemmas(double mf, double mr) {
    std::vector<LemmaSpec> v = lemmas(mf, mr);
    F YF(25.0f, 70.0f), YG(25.0f);   // YG: grounded Mario stands on o444 at y = 25.0 exactly (side condition G1, INVARIANTS.md)
    for (int i = 0; i < 6; i++) for (int j = 0; j < 4; j++) {
        std::string t = "_t" + std::to_string(i) + std::to_string(j);
        for (int a = 0; a < 2; a++) {
            for (int k = 0; k < NPART; k++)
                v.push_back({"move_a" + std::to_string(a) + "_p" + std::to_string(k) + t, step_foot, -2.0, J_MARGIN, a, 1,
                             tileX(i), tileZ(j), a ? YF : YG, yaw_part(k, NPART), F(1.4e-45f, a ? 4.0f : 8.6f), F(0.0f), {1, 1, 1, 0.25, 0.5, 360}});
            // final pushes: grounded J -> I_pf(2.0); airborne J -> J (airborne pushes have real float cracks at the
            // quad seams: push2 J -> I_pf(2) is false for airborne Mario, see INVARIANTS.md section 3)
            v.push_back({"push2_a" + std::to_string(a) + t, step_push2, J_MARGIN, a ? J_MARGIN : -2.0, a, 0, tileX(i), tileZ(j), a ? YF : YG,
                         F(0.0f), F(0.0f), F(0.0f), {1, 1, 1, 1e9, 1e9, 1e9}});
            // moving branch without the final pushes from J into J (the premise after an airborne frame or a landing)
            for (int k = 0; k < NPART; k++)
                v.push_back({"mvJ_a" + std::to_string(a) + "_p" + std::to_string(k) + t, step_foot, J_MARGIN, J_MARGIN, a, 1,
                             tileX(i), tileZ(j), a ? YF : YG, yaw_part(k, NPART), F(1.4e-45f, a ? 4.0f : 8.6f), F(0.0f), {1, 1, 1, 0.25, 0.5, 360}});
            // the standing branch (speed == 0) of the grounded frame = one mode-0 push, the same as push2 for the
            // grounded case (the mode-1 push tests entities only: player_raycast_general returns before the colliders)
        }
    }
    return v;
}
