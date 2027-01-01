// cworld.c -- concrete side for the CEGAR loop: loads the static kzn_18 world file (proof/data/kzn18_world.txt, dumped
// from pmcore) into pmcore.so's own gCollisionData, so the REAL compiled decomp functions (not the abstract build) can
// evaluate a counterexample point without an emulator recording.  No entities are loaded (none in the box).
#include "common.h"
#include "npc.h"
// no system headers (they clash with libultra's declarations); the few libc functions used, declared by hand
typedef struct _IO_FILE FILE;
FILE* fopen(const char*, const char*); int fscanf(FILE*, const char*, ...); int fgetc(FILE*); int fclose(FILE*);
float strtof(const char*, char**); void* pmc_calloc_(unsigned long, unsigned long) __asm__("calloc"); int strcmp(const char*, const char*);
#define EOF (-1)
extern CollisionData gCollisionData; extern PlayerStatus gPlayerStatus; extern PlayerStatus* gPlayerStatusPtr;
HitID collision_check_player_intersecting_world(s32 mode, s32 arg1, f32 yaw);
void collision_main_lateral(void);
static float hx(const char* s) { return strtof(s, NULL); }
int cw_load(const char* path) {
    FILE* f = fopen(path, "r"); if (!f) return -1;
    char tag[64]; int nc; if (fscanf(f, "%63s %d", tag, &nc) != 2) return -2;
    Collider* C = pmc_calloc_(nc, sizeof(Collider)); ColliderBoundingBox* B = pmc_calloc_(nc, sizeof(ColliderBoundingBox));
    ColliderTriangle* T = pmc_calloc_(4096, sizeof(ColliderTriangle)); int (*TV)[3] = pmc_calloc_(4096, sizeof(int[3]));
    Vec3f* V = NULL; int nt = 0, cur = -1, nv = 0; char a[16][64];
    while (fscanf(f, "%63s", tag) == 1) {
        if (!strcmp(tag, "C")) { int i, fl, n; fscanf(f, "%d %d %d", &i, &fl, &n); for (int k = 0; k < 6; k++) fscanf(f, "%63s", a[k]);
            C[i].flags = fl; C[i].numTriangles = n; C[i].triangleTable = T + nt; C[i].aabb = &B[i];
            B[i].min.x = hx(a[0]); B[i].min.y = hx(a[1]); B[i].min.z = hx(a[2]); B[i].max.x = hx(a[3]); B[i].max.y = hx(a[4]); B[i].max.z = hx(a[5]); cur = i; }
        else if (!strcmp(tag, "T")) { int os; fscanf(f, "%d %d %d", &TV[nt][0], &TV[nt][1], &TV[nt][2]); for (int k = 0; k < 12; k++) fscanf(f, "%63s", a[k]); fscanf(f, "%d", &os);
            ColliderTriangle* t = &T[nt]; t->e13.x = hx(a[0]); t->e13.y = hx(a[1]); t->e13.z = hx(a[2]); t->e21.x = hx(a[3]); t->e21.y = hx(a[4]); t->e21.z = hx(a[5]);
            t->e32.x = hx(a[6]); t->e32.y = hx(a[7]); t->e32.z = hx(a[8]); t->normal.x = hx(a[9]); t->normal.y = hx(a[10]); t->normal.z = hx(a[11]); t->oneSided = os; nt++; }
        else if (!strcmp(tag, "vertices")) { fscanf(f, "%d", &nv); V = pmc_calloc_(nv, sizeof(Vec3f));
            for (int i = 0; i < nv; i++) { fscanf(f, "%63s %63s %63s %63s", a[0], a[1], a[2], a[3]); V[i].x = hx(a[1]); V[i].y = hx(a[2]); V[i].z = hx(a[3]); } }
        else { int c; while ((c = fgetc(f)) != '\n' && c != EOF); }
    }
    for (int k = 0; k < nt; k++) { T[k].v1 = &V[TV[k][0]]; T[k].v2 = &V[TV[k][1]]; T[k].v3 = &V[TV[k][2]]; }
    gCollisionData.vertices = V; gCollisionData.colliderList = C; gCollisionData.aabbs = B; gCollisionData.numColliders = nc;
    gPlayerStatus.colliderDiameter = 26; gPlayerStatus.colliderHeight = 37; gPlayerStatus.runSpeed = 4.0f; gPlayerStatusPtr = &gPlayerStatus;
    fclose(f); return nt;
}
static void setp(float x, float y, float z, int air) {
    PlayerStatus* p = &gPlayerStatus; p->flags = air ? PS_FLAG_JUMPING : 0; p->animFlags = 0; p->actionState = air ? ACTION_STATE_JUMP : ACTION_STATE_RUN;
    p->pos.x = x; p->pos.y = y; p->pos.z = z; p->pushVel.x = p->pushVel.y = p->pushVel.z = 0; p->timeInAir = 0; p->spriteFacingAngle = 0;
}
// the final pushes of the moving branch (7BB60.c), exactly as in collision_main_lateral
void cw_push2(float x, float y, float z, int air, float* ox, float* oz) {
    PlayerStatus* playerStatus = &gPlayerStatus; setp(x, y, z, air); f32 yaw2 = 0.0f;
    if (collision_check_player_intersecting_world(PLAYER_COLLISION_0, 0, yaw2) <= NO_COLLIDER) {
        collision_check_player_intersecting_world(PLAYER_COLLISION_1, playerStatus->colliderHeight * 0.75f, yaw2);
    }
    *ox = playerStatus->pos.x; *oz = playerStatus->pos.z;
}
// the whole lateral update from curSpeed S / targetYaw Y with a neutral stick (live-in yaw/speed from the prefix)
void cw_foot(float x, float y, float z, float S, float Y, int air, int ovOff, float* ox, float* oz) {
    PlayerStatus* p = &gPlayerStatus; setp(x, y, z, air); p->enableCollisionOverlapsCheck = ovOff; p->curSpeed = S; p->targetYaw = Y;
    p->stickAxis[0] = 0; p->stickAxis[1] = 0; collision_main_lateral(); *ox = p->pos.x; *oz = p->pos.z;
}
// live-in (yaw, speed) that collision_main_lateral's prefix computes from curSpeed S / targetYaw Y with a neutral stick
// (same expressions as 7BB60.c; pmcore's own atan2 / sin_cos_rad, looked up in pmcore.so to avoid libm's atan2)
void* dlopen(const char*, int); void* dlsym(void*, const char*);
void cw_prefix(float S, float Y, int air, float* yaw, float* speed) {
    static f32 (*at)(f32, f32, f32, f32); static void (*sc)(f32, f32*, f32*);
    if (!at) { void* h = dlopen("@PM64_PROVER@/build/pmcore.so", 1 | 4); at = dlsym(h, "atan2"); sc = dlsym(h, "sin_cos_rad"); }
    f32 s, c; sc(DEG_TO_RAD(Y), &s, &c); f32 px = 0.0f + S * s, pz = 0.0f - S * c;
    *yaw = at(0.0f, 0.0f, px, pz); *speed = sqrtf(SQ(px) + SQ(pz));
    if (air && *speed > gPlayerStatus.runSpeed) *speed = gPlayerStatus.runSpeed;
}
// CEGAR helper: concrete push2 over an nx x nz grid of binary32 points (every k-th float from x0 / z0 upward); returns
// the number of outputs whose per-face margin is below 13 max(|nx|,|nz|) - delta (i.e. outside I_pf(delta)); the
// first such point goes to bad[0..3] (in x, in z, out x, out z).
static const double RING[14][2] = {{-331, -80}, {-357, -70}, {-380, -50}, {-385, -30}, {-380, -10}, {-357, 10}, {-331, 20},
                                   {-314, 20}, {-270, 10}, {-255, -10}, {-250, -30}, {-255, -50}, {-270, -70}, {-314, -80}};
double sqrt(double);
static int pf_ok(double x, double z, double delta) {
    for (int i = 0; i < 14; i++) {
        const double* p = RING[i]; const double* q = RING[(i + 1) % 14];
        double a = -(q[1] - p[1]), b = q[0] - p[0], c = a * p[0] + b * p[1];
        if (a * -317.5 + b * -30 < c) { a = -a; b = -b; c = -c; }
        double l = sqrt(a * a + b * b), m = 13.0 * ((a < 0 ? -a : a) > (b < 0 ? -b : b) ? (a < 0 ? -a : a) : (b < 0 ? -b : b)) / l - delta;
        if ((a * x + b * z - c) / l < m) return 0;
    }
    return 1;
}
static float fstep_up(float v, int k) { union { float f; int i; } u; u.f = v; u.i += (v >= 0 ? k : -k); return u.f; }
long cw_scan_push2(float x0, int nx, int kx, float z0, int nz, int kz, float y, int air, double delta, float* bad) {
    long nbad = 0; float x = x0;
    for (int i = 0; i < nx; i++, x = fstep_up(x, kx)) { float z = z0;
        for (int j = 0; j < nz; j++, z = fstep_up(z, kz)) {
            float ox, oz; cw_push2(x, y, z, air, &ox, &oz);
            if (!pf_ok(ox, oz, delta)) { if (!nbad) { bad[0] = x; bad[1] = z; bad[2] = ox; bad[3] = oz; } nbad++; }
        } }
    return nbad;
}
