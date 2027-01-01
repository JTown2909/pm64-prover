// ia.h -- sound interval semantics for the decomp's single-precision code (VR4300: IEEE binary32, round to nearest even,
// no FMA; double-precision literals evaluated in binary64 then rounded, as in C).
//
// Soundness argument (PROOFS.md, "abstract semantics"):
//  * An F is a set of binary32 values [lo, hi] (closed; -0 and +0 are both inside any interval containing 0).
//  * For op in {+,-,*,/} and sqrt, the concrete result is RN(exact(a op b)). exact() is monotone in each argument
//    on each sign orthant and RN is monotone, so min/max over the corner combinations, each evaluated with the host's
//    own binary32 (resp. binary64) operation (identical to the VR4300's for these IEEE-exact operations), bound the
//    result of every concrete pair. No widening is needed because we evaluate the very same rounded operation.
//  * Division by an interval containing 0, NaN, inf, and sqrt of an interval reaching below 0 throw Imprecise
//    (the caller splits the cell or gives up: never an unsound answer).
//  * Comparisons return Tri {false, true, unknown}. Converting an unknown Tri to bool asks the path oracle, which
//    enumerates both outcomes (depth first, by re-execution). Every concrete execution follows one oracle path, so the
//    union over paths of the results contains the concrete result.
#pragma once
#include <cmath>
#include <cstdint>
#include <cfloat>
#include <vector>
#include <stdexcept>
#include <algorithm>

#if defined(__FMA__) || defined(__FP_FAST_FMA)
#error "build without FMA contraction"
#endif

struct Imprecise : std::runtime_error { using std::runtime_error::runtime_error; };

// ---------------------------------------------------------------------------------------------------- path oracle
struct Oracle {
    std::vector<int> ch, ar;   // choices made / arity at each choice point, in execution order
    size_t pos = 0;
    long maxPoints = 4000;
    int choose(int n) {
        if (n <= 1) return 0;
        if (pos < ch.size()) { if (ar[pos] != n) throw Imprecise("oracle: nondeterministic replay"); return ch[pos++]; }
        if ((long)ch.size() >= maxPoints) throw Imprecise("oracle: too many choice points");
        ch.push_back(0); ar.push_back(n); pos++; return 0;
    }
    void begin() { pos = 0; }
    // advance to the next path (depth first); false when all paths are done
    bool next() {
        while (!ch.empty() && ch.back() == ar.back() - 1) { ch.pop_back(); ar.pop_back(); }
        if (ch.empty()) return false;
        ch.back()++; return true;
    }
};
extern Oracle* gOracle;
extern long gPathsRun;

enum TriV : int { T_FALSE = 0, T_TRUE = 1, T_UNK = 2 };
struct Tri {
    int v;
    constexpr Tri(int x) : v(x) {}
    operator bool() const {
        if (v != T_UNK) return v == T_TRUE;
        return gOracle->choose(2) == 1;
    }
    Tri operator!() const { return Tri(v == T_UNK ? T_UNK : !v); }
};

// ---------------------------------------------------------------------------------------------------- D (binary64)
struct D;
struct F {
    float lo, hi;
    F() : lo(0.f), hi(0.f) {}
    F(float v) : lo(v), hi(v) { chk(); }
    F(double v) : lo((float)v), hi((float)v) { chk(); }   // C double -> float conversion (round to nearest)
    F(int v) : lo((float)v), hi((float)v) {}
    F(short v) : lo((float)v), hi((float)v) {}
    F(float a, float b) : lo(a), hi(b) { chk(); }
    F(const D& d);                   // C's implicit double -> float conversion (round to nearest)
    void chk() const {
        if (!(lo <= hi) || std::isinf(lo) || std::isinf(hi) || std::isnan(lo) || std::isnan(hi)) throw Imprecise("F: nan/inf/empty");
    }
    bool single() const { return lo == hi; }
    float width() const { return hi - lo; }
    explicit operator bool() const;              // C truthiness (x != 0)
    explicit operator int() const;               // trunc; only if single-valued
};
struct D {
    double lo, hi;
    D() : lo(0), hi(0) {}
    D(double v) : lo(v), hi(v) {}
    D(double a, double b) : lo(a), hi(b) { if (!(lo <= hi) || std::isinf(lo) || std::isinf(hi)) throw Imprecise("D: nan/inf"); }
    D(const F& f) : lo(f.lo), hi(f.hi) {}         // exact widening
};
inline F::F(const D& d) : lo((float)d.lo), hi((float)d.hi) { chk(); }   // RN is monotone

static inline float fmin4(float a, float b, float c, float d) { return std::min(std::min(a, b), std::min(c, d)); }
static inline float fmax4(float a, float b, float c, float d) { return std::max(std::max(a, b), std::max(c, d)); }
static inline double dmin4(double a, double b, double c, double d) { return std::min(std::min(a, b), std::min(c, d)); }
static inline double dmax4(double a, double b, double c, double d) { return std::max(std::max(a, b), std::max(c, d)); }

// volatile round trips keep GCC from re-associating or contracting anything (we also build with -ffp-contract=off)
static inline float fadd(float a, float b) { volatile float r = a + b; return r; }
static inline float fsub(float a, float b) { volatile float r = a - b; return r; }
static inline float fmul(float a, float b) { volatile float r = a * b; return r; }
static inline float fdiv(float a, float b) { volatile float r = a / b; return r; }
static inline double dadd(double a, double b) { volatile double r = a + b; return r; }
static inline double dsub(double a, double b) { volatile double r = a - b; return r; }
static inline double dmul(double a, double b) { volatile double r = a * b; return r; }
static inline double ddiv(double a, double b) { volatile double r = a / b; return r; }

inline F operator+(const F& a, const F& b) { return F(fadd(a.lo, b.lo), fadd(a.hi, b.hi)); }
inline F operator-(const F& a, const F& b) { return F(fsub(a.lo, b.hi), fsub(a.hi, b.lo)); }
inline F operator-(const F& a) { return F(-a.hi, -a.lo); }
inline F operator*(const F& a, const F& b) {
    if (&a == &b) {   // x*x of one variable (SQ macro): same value both sides
        float l = fmul(a.lo, a.lo), h = fmul(a.hi, a.hi);
        if (a.lo >= 0) return F(l, h);
        if (a.hi <= 0) return F(h, l);
        return F(0.0f, std::max(l, h));
    }
    float p1 = fmul(a.lo, b.lo), p2 = fmul(a.lo, b.hi), p3 = fmul(a.hi, b.lo), p4 = fmul(a.hi, b.hi);
    return F(fmin4(p1, p2, p3, p4), fmax4(p1, p2, p3, p4));
}
// Sign split of a variable (non-const lvalue right operand of *): if its interval spans 0, the oracle enumerates
// the three sign classes (< 0, == 0, > 0) and the variable itself is narrowed to the chosen class for the rest of
// the path.  Sound: on a concrete path the variable holds one value, which lies in exactly one class.  This keeps the
// correlation in the triangle tests' "(edge expression) * distToTrianglePlane < 0" (collision.c): without it a ray
// origin near a triangle's plane makes every edge test undecidable.
extern bool gSignSplit;
inline F operator*(const F& a, F& b) {
    if (gSignSplit && &a != &b && b.lo <= 0.0f && b.hi >= 0.0f && !(b.lo == 0.0f && b.hi == 0.0f)) {
        extern Oracle* gOracle;
        int cls[3], n = 0;                       // the sign classes this interval meets: <0, ==0, >0
        if (b.lo < 0.0f) cls[n++] = 0;
        cls[n++] = 1;
        if (b.hi > 0.0f) cls[n++] = 2;
        int k = cls[gOracle->choose(n)];
        if (k == 0) b = F(b.lo, -1.4e-45f); else if (k == 1) b = F(0.0f, 0.0f); else b = F(1.4e-45f, b.hi);
    }
    return static_cast<const F&>(a) * static_cast<const F&>(b);
}
inline F operator*(F& a, F& b) { return static_cast<const F&>(a) * b; }
inline F operator/(const F& a, const F& b) {
    if (b.lo <= 0.0f && b.hi >= 0.0f) throw Imprecise("F: division by interval containing 0");
    float p1 = fdiv(a.lo, b.lo), p2 = fdiv(a.lo, b.hi), p3 = fdiv(a.hi, b.lo), p4 = fdiv(a.hi, b.hi);
    return F(fmin4(p1, p2, p3, p4), fmax4(p1, p2, p3, p4));
}
inline D operator+(const D& a, const D& b) { return D(dadd(a.lo, b.lo), dadd(a.hi, b.hi)); }
inline D operator-(const D& a, const D& b) { return D(dsub(a.lo, b.hi), dsub(a.hi, b.lo)); }
inline D operator-(const D& a) { return D(-a.hi, -a.lo); }
inline D operator*(const D& a, const D& b) {
    double p1 = dmul(a.lo, b.lo), p2 = dmul(a.lo, b.hi), p3 = dmul(a.hi, b.lo), p4 = dmul(a.hi, b.hi);
    return D(dmin4(p1, p2, p3, p4), dmax4(p1, p2, p3, p4));
}
inline D operator/(const D& a, const D& b) {
    if (b.lo <= 0.0 && b.hi >= 0.0) throw Imprecise("D: division by interval containing 0");
    double p1 = ddiv(a.lo, b.lo), p2 = ddiv(a.lo, b.hi), p3 = ddiv(a.hi, b.lo), p4 = ddiv(a.hi, b.hi);
    return D(dmin4(p1, p2, p3, p4), dmax4(p1, p2, p3, p4));
}
// mixed: F op double -> D (C usual arithmetic conversions); F op float / int -> F
#define MIXD(op) \
    inline D operator op(const F& a, double b) { return D(a) op D(b); } \
    inline D operator op(double a, const F& b) { return D(a) op D(b); } \
    inline D operator op(const D& a, double b) { return a op D(b); } \
    inline D operator op(double a, const D& b) { return D(a) op b; } \
    inline D operator op(const D& a, const F& b) { return a op D(b); } \
    inline D operator op(const F& a, const D& b) { return D(a) op b; } \
    inline F operator op(const F& a, float b) { return a op F(b); } \
    inline F operator op(float a, const F& b) { return F(a) op b; } \
    inline F operator op(const F& a, int b) { return a op F(b); } \
    inline F operator op(int a, const F& b) { return F(a) op b; }
MIXD(+) MIXD(-) MIXD(*) MIXD(/)
#undef MIXD
inline F& operator+=(F& a, const F& b) { a = a + b; return a; }
inline F& operator-=(F& a, const F& b) { a = a - b; return a; }
inline F& operator*=(F& a, const F& b) { F t = a * b; a = t; return a; }
inline F& operator/=(F& a, const F& b) { a = a / b; return a; }
inline F& operator+=(F& a, const D& b) { a = F(D(a) + b); return a; }
inline F& operator-=(F& a, const D& b) { a = F(D(a) - b); return a; }
inline F& operator*=(F& a, const D& b) { a = F(D(a) * b); return a; }
inline F& operator/=(F& a, const D& b) { a = F(D(a) / b); return a; }
inline F& operator+=(F& a, double b) { return a += D(b); }
inline F& operator-=(F& a, double b) { return a -= D(b); }
inline F& operator*=(F& a, double b) { return a *= D(b); }
inline F& operator/=(F& a, double b) { return a /= D(b); }
inline F& operator+=(F& a, float b) { return a += F(b); }
inline F& operator-=(F& a, float b) { return a -= F(b); }
inline F& operator*=(F& a, float b) { return a *= F(b); }
inline F& operator/=(F& a, float b) { return a /= F(b); }

// comparisons (IEEE: -0 == +0; no NaN inside an F)
inline Tri lt(double alo, double ahi, double blo, double bhi) { if (ahi < blo) return T_TRUE; if (alo >= bhi) return T_FALSE; return T_UNK; }
inline Tri le(double alo, double ahi, double blo, double bhi) { if (ahi <= blo) return T_TRUE; if (alo > bhi) return T_FALSE; return T_UNK; }
inline Tri eq(double alo, double ahi, double blo, double bhi) {
    if (alo == ahi && blo == bhi && alo == blo) return T_TRUE;
    if (ahi < blo || alo > bhi) return T_FALSE; return T_UNK;
}
#define CMPS(T1, T2) \
    inline Tri operator<(const T1& a, const T2& b) { return lt(a.lo, a.hi, b.lo, b.hi); } \
    inline Tri operator<=(const T1& a, const T2& b) { return le(a.lo, a.hi, b.lo, b.hi); } \
    inline Tri operator>(const T1& a, const T2& b) { return lt(b.lo, b.hi, a.lo, a.hi); } \
    inline Tri operator>=(const T1& a, const T2& b) { return le(b.lo, b.hi, a.lo, a.hi); } \
    inline Tri operator==(const T1& a, const T2& b) { return eq(a.lo, a.hi, b.lo, b.hi); } \
    inline Tri operator!=(const T1& a, const T2& b) { return !eq(a.lo, a.hi, b.lo, b.hi); }
CMPS(F, F) CMPS(D, D) CMPS(F, D) CMPS(D, F)
#undef CMPS
#define CMPSC(T, C, W) \
    inline Tri operator<(const T& a, C b) { return a < W(b); } inline Tri operator<(C a, const T& b) { return W(a) < b; } \
    inline Tri operator<=(const T& a, C b) { return a <= W(b); } inline Tri operator<=(C a, const T& b) { return W(a) <= b; } \
    inline Tri operator>(const T& a, C b) { return a > W(b); } inline Tri operator>(C a, const T& b) { return W(a) > b; } \
    inline Tri operator>=(const T& a, C b) { return a >= W(b); } inline Tri operator>=(C a, const T& b) { return W(a) >= b; } \
    inline Tri operator==(const T& a, C b) { return a == W(b); } inline Tri operator==(C a, const T& b) { return W(a) == b; } \
    inline Tri operator!=(const T& a, C b) { return a != W(b); } inline Tri operator!=(C a, const T& b) { return W(a) != b; }
CMPSC(F, float, F) CMPSC(F, int, F) CMPSC(F, double, D) CMPSC(D, double, D) CMPSC(D, float, D) CMPSC(D, int, D)
#undef CMPSC

inline F::operator bool() const { return (bool)(*this != 0.0f); }
// (s32) cast.  The only (s32) of an f32 in gen/verbatim.inc is npc_collision.c's no-effect statement
// "if ((s32)startY && startY && startY);" whose value is discarded; only its truthiness is evaluated.  A multi-valued
// range that excludes 0 returns a nonzero representative (truthiness exact); a range containing 0 throws.
inline F::operator int() const {
    int a = (int)lo, b = (int)hi;
    if (std::fabs(lo) >= 2147483520.0f || std::fabs(hi) >= 2147483520.0f) throw Imprecise("F->int out of range");
    if (a == b) return a;
    if (a > 0 || b < 0) return a != 0 ? a : b;
    throw Imprecise("F->int not single-valued");
}

inline F fabsf_a(const F& a) { if (a.lo >= 0) return a; if (a.hi <= 0) return F(-a.hi, -a.lo); return F(0.0f, std::max(-a.lo, a.hi)); }
inline D fabs_a(const D& a) { if (a.lo >= 0) return a; if (a.hi <= 0) return D(-a.hi, -a.lo); return D(0.0, std::max(-a.lo, a.hi)); }
inline F sqrtf_a(const F& a) {
    if (a.lo < 0.0f) throw Imprecise("sqrtf of possibly negative");
    volatile float l = sqrtf(a.lo), h = sqrtf(a.hi); return F((float)l, (float)h);
}
inline F hull(const F& a, const F& b) { return F(std::min(a.lo, b.lo), std::max(a.hi, b.hi)); }
inline bool inside(const F& a, const F& b) { return b.lo <= a.lo && a.hi <= b.hi; }   // a subset of b
