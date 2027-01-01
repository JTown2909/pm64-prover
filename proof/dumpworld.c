// Dumps the loaded core's static collision world + player/partner parameters (text) for the abstract engine.
#include "common.h"
#include "npc.h"
#include <stdio.h>
extern CollisionData gCollisionData;
extern PlayerStatus gPlayerStatus;
int pmcdump_world(const char* path) {
    FILE* f = fopen(path, "w"); if (!f) return -1;
    CollisionData* cd = &gCollisionData;
    Vec3f* V = cd->vertices; int maxv = 0;
    fprintf(f, "colliders %d\n", cd->numColliders);
    for (int i = 0; i < cd->numColliders; i++) {
        Collider* c = &cd->colliderList[i];
        fprintf(f, "C %d %d %d %a %a %a %a %a %a\n", i, c->flags, c->numTriangles,
            c->aabb ? c->aabb->min.x : 0.f, c->aabb ? c->aabb->min.y : 0.f, c->aabb ? c->aabb->min.z : 0.f,
            c->aabb ? c->aabb->max.x : 0.f, c->aabb ? c->aabb->max.y : 0.f, c->aabb ? c->aabb->max.z : 0.f);
        for (int j = 0; j < c->numTriangles; j++) {
            ColliderTriangle* t = &c->triangleTable[j];
            int a = t->v1 - V, b = t->v2 - V, d = t->v3 - V;
            if (a > maxv) maxv = a; if (b > maxv) maxv = b; if (d > maxv) maxv = d;
            fprintf(f, "T %d %d %d %a %a %a %a %a %a %a %a %a %a %a %a %d\n", a, b, d,
                t->e13.x, t->e13.y, t->e13.z, t->e21.x, t->e21.y, t->e21.z, t->e32.x, t->e32.y, t->e32.z,
                t->normal.x, t->normal.y, t->normal.z, t->oneSided);
        }
    }
    fprintf(f, "vertices %d\n", maxv + 1);
    for (int i = 0; i <= maxv; i++) fprintf(f, "V %a %a %a\n", V[i].x, V[i].y, V[i].z);
    PlayerStatus* p = &gPlayerStatus;
    fprintf(f, "player %d %d %a %a %a pos %a %a %a\n", p->colliderDiameter, p->colliderHeight, p->walkSpeed, p->runSpeed, p->maxJumpSpeed, p->pos.x, p->pos.y, p->pos.z);
    Npc* n = get_npc_unsafe(NPC_PARTNER);
    if (n) fprintf(f, "partner %d %d %d %a %a %a\n", n->collisionDiameter, n->collisionHeight, n->collisionChannel, n->pos.x, n->pos.y, n->pos.z);
    fclose(f); return 0;
}
