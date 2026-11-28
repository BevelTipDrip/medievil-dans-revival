/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_MIN_STEP (fix (b), Dan's 30 FPS minimum steps; card research/patches/ue4/dan-min-step.md,
 * research/docs/study-dan-stuck-p19.md sections 11 and 12). Release and dev builds; off by default (nothing installed).
 * At 237 FPS Dan's per-tick moves are 1/8 of the PS4's: the step-up's forward probe (the blocked rest of the tick's
 * move), the stand-off PullBackHit leaves after a blocked sweep, and the first move from rest (a dt^2). Raised
 * slabs and kerbs he steps over at 30 FPS hang him up at 60 from a stop and at 237 even at full speed. Three
 * minimums, Dan's movement component only (owner class BP_df_character_C), each switchable:
 * - b1 (DMS_PROBE), StepUp (vtable +0x6c8) inside Dan's MoveAlongFloor, a retry only: the game's StepUp runs first,
 *   unchanged; a step-up it takes is left exactly as it is (stairs). Only when it fails (and has put Dan back) is it
 *   called again with a forward probe of 2, 4, 8, then 15 cm in the move's direction (lengths not longer than the
 *   stock probe skipped); the first that succeeds is kept, none: the stock (failed) result. After a successful retry
 *   PhysWalking's "Velocity = displacement / dt" would count the extra few cm as speed; w_walk puts the horizontal
 *   velocity back to the one the tick had at the step-up (only if the recompute made it faster). No other state.
 * - b2 (DMS_PULLBACK), the sweep copy's pull-back (src/dan_min_step_hook.h): a blocked sweep of Dan's that moves
 *   mostly sideways, outside ResolvePenetration and outside the lengthened moves of b1 / b3, is pulled back as the
 *   same move at 30 FPS would be: DesiredTimeBack = clamp(0.1 Dist k, 0.1, 1) / Dist + 0.001, k = (1/30) / dt; never
 *   less than the game's; the hit Time is clamped at 0 as before (never behind the start).
 * - b3 (DMS_FROM_REST), MoveAlongFloor (+0x830) from rest with the stick held: the move is at least a (1/30)^2 along
 *   the velocity (the input direction), at most 15 cm; CalcVelocity's velocity is kept when it went further than the
 *   stock move (bJustTeleported), so the velocity integration is unchanged.
 * Every tick at 30 FPS or slower (dt >= 1/30 s - 1 ms) is untouched. No lock, no allocation, no log line. */
#define _GNU_SOURCE
#include "runtime.h"
#include <math.h>
#include <string.h>
#include <xmmintrin.h>
#include "runtime_dan_min_step.h"
#if GOW3_DEV_TOOLS
#include "runtime_dan_trace.h"
#endif

/* gpu/shim/gow3_levels.cpp: 1 when the FName's text is `text`. */
int gow3_fname_equals(uint64_t fname, const char *text);

#define DAN_CLASS "BP_df_character_C"
enum { REJECTS = 256 };
enum {
    CMC_UPDATED = 0xf0, CMC_VELOCITY = 0x104, CMC_OWNER = 0x188, CMC_MODE = 0x1a8, CMC_ACCEL = 0x264,
    CMC_TELEPORTED = 0x3b3, UOB_SLIDE = 0x780, COMP_LOCATION = 0x190, OBJ_CLASS = 0x10, OBJ_NAME = 0x18,
    TELEPORTED_BIT = 0x20
};
typedef struct { float x, y, z; } V3;
typedef ABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef ABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
typedef ABI uint32_t (*ResolveFn)(uintptr_t, const float *, const unsigned char *, const void *);
typedef ABI uint32_t (*StepUpFn)(uintptr_t, const float *, const float *, const unsigned char *, void *);
typedef ABI void (*WalkFn)(uintptr_t, float, uint32_t);
typedef ABI void (*AlongFn)(uintptr_t, const float *, float, void *);

static unsigned mask;
static uintptr_t original[DMS_WRAPS];
static uintptr_t dan_cmc;
static uint64_t dan_class, other_ticks, rejects[REJECTS];
static unsigned reject_count;
static uint64_t counts[3], probe_taken;
/* Dan's tick (game thread). */
static __thread int in_tick;
static __thread float pull_k; /* the stand-off scale for the sweep running now (0: the game's) */
static float tick_dt;
static unsigned resolve_depth, walk_depth, modified;
static V3 walk_v0, walk_slide;
static int retry_won;      /* a b1 retry stepped up in this PhysWalking call */
static V3 retry_velocity;  /* Velocity (CalcVelocity's) at that step-up */
static struct {
    int active, from_rest;
    float speed;  /* |MoveVelocity.xy| as the game computed it */
    float full;   /* this tick's move as MoveAlongFloor makes it (after b3) */
    float accel;
    V3 dir;       /* its direction (xy) */
} along;

static inline float len3(V3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static inline float len2(V3 v) { return sqrtf(v.x * v.x + v.y * v.y); }
static inline V3 rdv(uintptr_t p) {
    V3 v;
    memcpy(&v, (const void *)p, sizeof(v));
    return v;
}
static inline uint64_t rd64(uintptr_t p) {
    uint64_t v;
    memcpy(&v, (const void *)p, 8);
    return v;
}
static inline V3 location(uintptr_t cmc) {
    const uintptr_t c = (uintptr_t)rd64(cmc + CMC_UPDATED);
    return c ? rdv(c + COMP_LOCATION) : (V3){0, 0, 0};
}
static inline float dist3(V3 a, V3 b) { return len3((V3){a.x - b.x, a.y - b.y, a.z - b.z}); }
static inline void set_teleported(uintptr_t cmc) { *(unsigned char *)(cmc + CMC_TELEPORTED) |= TELEPORTED_BIT; }
static inline void bump(unsigned kind) {
    const unsigned i = kind == DMS_ROW_PROBE ? 0 : kind == DMS_ROW_PULLBACK ? 1 : 2;
    __atomic_store_n(&counts[i], counts[i] + 1, __ATOMIC_RELAXED);
}
static inline void row(unsigned kind, float before, float after, float target, float extra) {
#if GOW3_DEV_TOOLS
    runtime_dan_trace_min_step(kind, before, after, target, extra);
#else
    (void)kind; (void)before; (void)after; (void)target; (void)extra;
#endif
}

static int is_dan(uintptr_t cmc) {
    const uintptr_t owner = (uintptr_t)rd64(cmc + CMC_OWNER);
    if (!owner) return 0;
    const uintptr_t cls = (uintptr_t)rd64(owner + OBJ_CLASS);
    if (!cls) return 0;
    const uint64_t name = rd64(cls + OBJ_NAME);
    if (dan_class) return name == dan_class;
    for (unsigned i = 0; i < reject_count; ++i)
        if (rejects[i] == name) return 0;
    if (gow3_fname_equals(name, DAN_CLASS)) {
        dan_class = name;
        return 1;
    }
    if (reject_count < REJECTS) rejects[reject_count++] = name;
    return 0;
}

/* ---- the rules ---- */
int runtime_dan_min_step_gate(float dt) { return dt > 0.0f && dt < DMS_GATE_S; }
/* The game's 1 / Dist: vrsqrtss and one Newton step, in the game's order (separate statements: no contraction). */
static inline float game_inv(float x) {
    const float r = _mm_cvtss_f32(_mm_rsqrt_ss(_mm_set_ss(x)));
    float t = x * r;
    t = t * r;
    t = t + -3.0f;
    const float h = r * -0.5f;
    return h * t;
}
float runtime_dan_min_step_game_pullback(float dist_sq) {
    const float inv = game_inv(dist_sq);
    const float tenth = inv * 0.1f;
    if (!(inv > 0.1f)) {                     /* jbe: Dist >= 10 (or unordered) */
        if (!(tenth > 0.1f)) return -0.001f - inv;
        return -0.001f - tenth;
    }
    return 0.1f < tenth ? -0.001f - tenth : -0.101f;
}
float runtime_dan_min_step_pullback_rule(float dist_sq, float k) {
    const float game = runtime_dan_min_step_game_pullback(dist_sq);
    if (!(k > 1.0f) || !isfinite(k) || !(dist_sq > 0.0f) || !isfinite(dist_sq)) return game;
    const float inv = game_inv(dist_sq);
    if (!(inv > 0.0f) || !isfinite(inv)) return game;
    float standoff = 0.1f * (sqrtf(dist_sq) * k); /* the stand-off of the same move at 30 FPS */
    if (standoff < 0.1f) standoff = 0.1f;
    if (standoff > 1.0f) standoff = 1.0f;
    const float want = -(standoff * inv + 0.001f);
    return want < game ? want : game;
}
float runtime_dan_min_step_rest_move(float accel) {
    const float m = accel / (DMS_FRAME_RATE * DMS_FRAME_RATE);
    return m > DMS_CAP_CM ? DMS_CAP_CM : m;
}
const float runtime_dan_min_step_retries[DMS_RETRIES] = DMS_RETRY_CM;

/* ---- b2: the stub's helper ---- */
ABI float runtime_dan_min_step_pullback(float dist_sq) {
    const float k = pull_k;
    if (!(k > 1.0f)) return runtime_dan_min_step_game_pullback(dist_sq);
    const float game = runtime_dan_min_step_game_pullback(dist_sq);
    const float out = runtime_dan_min_step_pullback_rule(dist_sq, k);
    if (out < game) {
        bump(DMS_ROW_PULLBACK);
        const float dist = sqrtf(dist_sq);
        row(DMS_ROW_PULLBACK, -game * dist, -out * dist, dist, k);
    }
    return out;
}

/* ---- the wrappers ---- */
static ABI void w_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    const TickFn f = (TickFn)original[DMS_WRAP_TICK];
    if (!is_dan(self)) {
        f(self, dt, a, b);
        return;
    }
    if (self != dan_cmc) {
        /* A second component of Dan's class while his still ticks (a cutscene copy): left alone; it takes over
         * after 60 of its ticks without one of his (a level change made a new Dan). */
        if (dan_cmc && other_ticks < 60) {
            ++other_ticks;
            f(self, dt, a, b);
            return;
        }
        dan_cmc = self;
    }
    other_ticks = 0;
    in_tick = 1;
    tick_dt = dt;
    resolve_depth = walk_depth = modified = 0;
    along.active = 0;
    retry_won = 0;
    f(self, dt, a, b);
    in_tick = 0;
}

static ABI uint32_t w_move(uintptr_t self, const float *delta, const void *rotation, uint32_t sweep,
                           unsigned char *hit, uint32_t teleport) {
    const MoveFn f = (MoveFn)original[DMS_WRAP_MOVE];
    if (self != dan_cmc || !in_tick || !(mask & DMS_PULLBACK)) return f(self, delta, rotation, sweep, hit, teleport);
    float k = 0.0f;
    if ((sweep & 0xff) && !resolve_depth && !modified && runtime_dan_min_step_gate(tick_dt)) {
        const V3 d = rdv((uintptr_t)delta);
        if (len2(d) >= fabsf(d.z) && len2(d) > 0.0f) k = (1.0f / DMS_FRAME_RATE) / tick_dt;
    }
    const float saved = pull_k;
    pull_k = k;
    const uint32_t r = f(self, delta, rotation, sweep, hit, teleport);
    pull_k = saved;
    return r;
}

static ABI uint32_t w_resolve(uintptr_t self, const float *adjustment, const unsigned char *hit, const void *rotation) {
    const ResolveFn f = (ResolveFn)original[DMS_WRAP_RESOLVE];
    if (self != dan_cmc || !in_tick) return f(self, adjustment, hit, rotation);
    ++resolve_depth;
    const uint32_t r = f(self, adjustment, hit, rotation);
    --resolve_depth;
    return r;
}

static ABI uint32_t w_stepup(uintptr_t self, const float *grav, const float *delta, const unsigned char *in_hit,
                             void *out) {
    const StepUpFn f = (StepUpFn)original[DMS_WRAP_STEPUP];
    if (self != dan_cmc || !in_tick || !along.active || !(mask & DMS_PROBE) || resolve_depth)
        return f(self, grav, delta, in_hit, out);
    /* The game's step-up first, as it is: a step-up it takes stays bit for bit the stock one. */
    const V3 at = location(self);
    const uint32_t stock = f(self, grav, delta, in_hit, out);
    if (stock & 0xff) return stock;
    /* Rejected: retry only if StepUp put Dan back and he is still walking. */
    if (dist3(location(self), at) > 1e-4f || *(const uint8_t *)(self + CMC_MODE) != 1) return stock;
    const V3 d = rdv((uintptr_t)delta);
    const float probe = len2(d);
    const V3 dir = probe >= 0.05f ? (V3){d.x / probe, d.y / probe, 0} : along.dir;
    if (!(len2(dir) > 0.5f)) return stock;
    unsigned tries = 0;
    for (unsigned i = 0; i < DMS_RETRIES; ++i) {
        const float length = runtime_dan_min_step_retries[i];
        if (!(length > probe + DMS_MIN_GAIN_CM)) continue;
        const float longer[3] = {dir.x * length, dir.y * length, d.z};
        const V3 velocity = rdv(self + CMC_VELOCITY);
        ++tries;
        bump(DMS_ROW_PROBE);
        ++modified;
        const uint32_t r = f(self, grav, longer, in_hit, out);
        --modified;
        if (r & 0xff) {
            __atomic_store_n(&probe_taken, probe_taken + 1, __ATOMIC_RELAXED);
            retry_won = 1;
            retry_velocity = velocity;
            row(DMS_ROW_PROBE, probe, length, (float)tries, 1.0f);
            return r;
        }
        if (dist3(location(self), at) > 1e-4f || *(const uint8_t *)(self + CMC_MODE) != 1) break;
    }
    if (tries) row(DMS_ROW_PROBE, probe, 0.0f, (float)tries, 0.0f);
    return stock;
}

static ABI void w_walk(uintptr_t self, float dt, uint32_t iterations) {
    const WalkFn f = (WalkFn)original[DMS_WRAP_WALK];
    if (self != dan_cmc || !in_tick) {
        f(self, dt, iterations);
        return;
    }
    walk_v0 = rdv(self + CMC_VELOCITY);
    walk_slide = rdv(self + UOB_SLIDE);
    ++walk_depth;
    retry_won = 0;
    f(self, dt, iterations);
    --walk_depth;
    /* After a successful b1 retry: PhysWalking made Velocity = displacement / dt, extra few cm included; the
     * horizontal velocity goes back to the tick's own (CalcVelocity's) when the recompute made it faster. */
    if (retry_won && *(const uint8_t *)(self + CMC_MODE) == 1) {
        V3 v = rdv(self + CMC_VELOCITY);
        if (len2(v) > len2(retry_velocity)) {
            v.x = retry_velocity.x;
            v.y = retry_velocity.y;
            memcpy((void *)(self + CMC_VELOCITY), &v, sizeof(v));
        }
    }
    retry_won = 0;
}

static ABI void w_along(uintptr_t self, const float *in_velocity, float dt, void *step_down) {
    const AlongFn f = (AlongFn)original[DMS_WRAP_ALONG];
    if (self != dan_cmc || !in_tick || !walk_depth || !(mask & (DMS_PROBE | DMS_FROM_REST)) ||
        !runtime_dan_min_step_gate(tick_dt) || along.active) {
        f(self, in_velocity, dt, step_down);
        return;
    }
    const V3 stock = rdv((uintptr_t)in_velocity);
    const V3 accel = rdv(self + CMC_ACCEL);
    const float speed = len2(stock), a = len2(accel), stock_full = speed * dt;
    const int held = a > DMS_STICK_MIN;
    const int from_rest = held && len2(walk_v0) < DMS_REST_CMS && len3(walk_slide) < DMS_REST_CMS &&
                          speed <= 2.0f * a * dt + 1.0f;
    V3 dir = speed > 0.0f ? (V3){stock.x / speed, stock.y / speed, 0}
                          : (a > 0.0f ? (V3){accel.x / a, accel.y / a, 0} : (V3){0, 0, 0});
    V3 v = stock;
    float full = stock_full;
    int boosted = 0;
    if ((mask & DMS_FROM_REST) && from_rest && dt > 0.0f) {
        const float m = runtime_dan_min_step_rest_move(a);
        if (m > stock_full + DMS_MIN_GAIN_CM && len2(dir) > 0.5f) {
            v.x = dir.x * (m / dt);
            v.y = dir.y * (m / dt);
            full = m;
            boosted = 1;
        }
    }
    along.active = 1;
    along.from_rest = from_rest;
    along.speed = speed;
    along.full = full;
    along.accel = a;
    along.dir = dir;
    const V3 before = location(self);
    const float vel[3] = {v.x, v.y, v.z};
    if (boosted) ++modified;
    f(self, vel, dt, step_down);
    if (boosted) --modified;
    along.active = 0;
    const float moved = dist3(location(self), before);
    if (boosted) {
        bump(DMS_ROW_FROM_REST);
        if (moved > stock_full + 0.001f) set_teleported(self); /* the stock rule would make this speed */
        row(DMS_ROW_FROM_REST, stock_full, full, moved, a);
    }
}

int runtime_dan_min_step_start(unsigned m) {
    m &= DMS_ALL;
    if (!m) return 0;
    __atomic_store_n(&mask, m, __ATOMIC_RELEASE);
    return 1;
}
unsigned runtime_dan_min_step_mask(void) { return __atomic_load_n(&mask, __ATOMIC_ACQUIRE); }
uintptr_t runtime_dan_min_step_wrap(unsigned which, uintptr_t function) {
    static const uintptr_t wrappers[DMS_WRAPS] = {(uintptr_t)w_tick, (uintptr_t)w_move, (uintptr_t)w_resolve,
                                                  (uintptr_t)w_stepup, (uintptr_t)w_walk, (uintptr_t)w_along};
    if (which >= DMS_WRAPS || !function) return 0;
    original[which] = function;
    return wrappers[which];
}
uint64_t runtime_dan_min_step_count(unsigned kind) {
    const unsigned i = kind == DMS_ROW_PROBE ? 0 : kind == DMS_ROW_PULLBACK ? 1 : 2;
    return __atomic_load_n(&counts[i], __ATOMIC_RELAXED);
}
uint64_t runtime_dan_min_step_probe_taken(void) { return __atomic_load_n(&probe_taken, __ATOMIC_RELAXED); }
void runtime_dan_min_step_test_k(float k) { pull_k = k; }
