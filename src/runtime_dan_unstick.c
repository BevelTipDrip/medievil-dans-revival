/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_UNSTICK=1 (fix D, the unstick safety net; card research/patches/ue4/dan-unstick.md,
 * research/docs/study-dan-stuck-p19.md sections 9 and 11.3). Release and dev builds; off by default (nothing installed).
 * - Wrappers in UOBCharacterMovementComponent's vtable slots +0x320 (TickComponent) and +0x470
 *   (MoveUpdatedComponentImpl) (src/dan_unstick_hook.h). For components other than Dan's: one compare and the call.
 * - Each of Dan's moves inside his tick is classified (free, blocked at t = 0 / start-penetrating, neutral) and each
 *   tick ends with the decision of src/dan_unstick_logic.h: stage 1 (every move blocked for 0.5 s with the stick held,
 *   Dan within 1 cm, with penetration or "blocked while pointing out of the surface" evidence) or stage 2 (walking
 *   with no walkable floor in reach for 0.5 s within 1 cm).
 * - Then, on the game thread right after his tick: stage 2 first tries MOVE_Falling when the capsule is free 2 / 6 /
 *   12 cm below (not twice in a row at one spot), then straight down toward the floor its floor check reported
 *   (dus_find_down: 15-100 cm, at most to 2 cm above the floor); otherwise a free spot is searched (dus_find_spot:
 *   along the blocking normals, up, a ring up to 60 cm, then his Blueprint's LastSafeLocation), each candidate tested with the game's
 *   UMovementComponent::OverlapTest and his capsule inflated by 1 cm, and Dan is moved there with the component's own
 *   MoveComponentImpl (no sweep, TeleportPhysics), his velocity and the game's slide zeroed (stage 2: falling).
 * - At most one unstick a second; one log line per unstick (an event, not periodic); a spot with no free candidate is
 *   reported once and retried every second, after three failures there every 10 s. Dev build: each unstick is a U
 *   row in the Dan trace (runtime_dan_trace_unstick). */
#define _GNU_SOURCE
#include "runtime.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <windows.h>
#endif
#include "dan_unstick_logic.h"
#include "runtime_dan_unstick.h"
#if GOW3_DEV_TOOLS
#include "runtime_dan_trace.h"
#endif

/* gpu/shim/gow3_levels.cpp: 1 when the FName's text is `text` (the game's name table; 0 when unknown). */
int gow3_fname_equals(uint64_t fname, const char *text);

#define DAN_CLASS "BP_df_character_C"
#define INFLATION_CM 1.0f
#define FAIL_RETRY_S 10.0f
#define FALL_REPEAT_S 3.0f
#define REPEAT_S 3.0f        /* stuck again within 3 s and 30 cm of the last unstick: the next search starts further out */
#define REPEAT_CM 30.0f
enum { REJECTS = 256 };
enum {
    CMC_UPDATED = 0xf0, CMC_PRIMITIVE = 0xf8, CMC_FLAGS = 0x100, CMC_VELOCITY = 0x104, CMC_OWNER = 0x188,
    CMC_MODE = 0x1a8, CMC_ACCEL = 0x264, CMC_FLOOR_FLAGS = 0x318, CMC_FLOOR_DIST = 0x31c, UOB_PAUSED = 0x750,
    UOB_SLIDE = 0x780, COMP_OWNER = 0xe0, COMP_ROTATION = 0x180, COMP_LOCATION = 0x190,
    OBJ_CLASS = 0x10, OBJ_NAME = 0x18, FIELD_NEXT = 0x28, STRUCT_SUPER = 0x30, STRUCT_CHILDREN = 0x38,
    PROP_ELEMENT_SIZE = 0x34, PROP_OFFSET = 0x44,
    HIT_FLAGS = 0, HIT_TIME = 8, HIT_NORMAL = 0x28,
    SLOT_OVERLAP = 0x468, SLOT_SET_MODE = 0x588, PRIM_CHANNEL = 0x4d0, PRIM_SHAPE = 0x708, COMP_MOVE = 0x470,
    SHAPE_CAPSULE = 3
};

typedef struct { int32_t type; float a, b, c; } Shape; /* FCollisionShape: type, then the capsule's radius, half-height */
typedef ABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef ABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
typedef ABI uint32_t (*OverlapFn)(uintptr_t, const float *, const float *, uint32_t, const Shape *, uintptr_t);
typedef ABI uint32_t (*ChannelFn)(uintptr_t);
typedef ABI Shape (*ShapeFn)(uintptr_t, float);
typedef ABI uint32_t (*CompMoveFn)(uintptr_t, const float *, const float *, uint32_t, void *, uint32_t, uint32_t);
typedef ABI void (*SetModeFn)(uintptr_t, uint32_t, uint32_t);

static int active;
static DanUnstickGame game;
static uintptr_t original[DUS_WRAPS];
static uintptr_t dan_cmc;
static uint64_t dan_class, last_dan_ns, rejects[REJECTS];
static unsigned reject_count;
static __thread int in_dan_tick;
static DusState state;
static uint64_t safe_class;
static int32_t safe_offset = -1;
static unsigned unsticks, failures, component_warned;
static char last_line[640];
static DusVec fail_pos, fall_pos, moved_to;
static unsigned fail_count;
static float fail_age = 1e9f, fall_age = 1e9f, moved_age = 1e9f, moved_cm;
static int fall_valid;

static uint64_t now_ns(void) {
#ifdef _WIN32
    static LARGE_INTEGER frequency;
    LARGE_INTEGER counter;
    if (!frequency.QuadPart) QueryPerformanceFrequency(&frequency);
    QueryPerformanceCounter(&counter);
    return (uint64_t)((__int128)counter.QuadPart * 1000000000 / frequency.QuadPart);
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint64_t)t.tv_sec * 1000000000u + (uint64_t)t.tv_nsec;
#endif
}
static inline uint64_t rd64(uintptr_t p) {
    uint64_t v;
    memcpy(&v, (const void *)p, 8);
    return v;
}
static inline uint32_t rd32(uintptr_t p) {
    uint32_t v;
    memcpy(&v, (const void *)p, 4);
    return v;
}
static inline float rdf(uintptr_t p) {
    float v;
    memcpy(&v, (const void *)p, 4);
    return v;
}
static inline DusVec rdv(uintptr_t p) {
    DusVec v;
    memcpy(&v, (const void *)p, sizeof(v));
    return v;
}
static inline void wrv(uintptr_t p, DusVec v) { memcpy((void *)p, &v, sizeof(v)); }
static inline uintptr_t vfunc(uintptr_t object, unsigned slot) { return (uintptr_t)rd64((uintptr_t)rd64(object) + slot); }
static inline DusVec location(uintptr_t cmc) {
    const uintptr_t c = (uintptr_t)rd64(cmc + CMC_UPDATED);
    return c ? rdv(c + COMP_LOCATION) : (DusVec){0, 0, 0};
}

/* Dan's component: its CharacterOwner's class is BP_df_character_C. */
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

/* BP_df_character's LastSafeLocation (the pit / water respawn point): the property's offset from the class's
 * reflection data (UStruct Children +0x38, UField Next +0x28, UProperty ElementSize +0x34 / Offset_Internal +0x44),
 * searched once per class. */
static int last_safe(uintptr_t cmc, DusVec origin, DusVec *out) {
    const uintptr_t owner = (uintptr_t)rd64(cmc + CMC_OWNER);
    const uintptr_t cls = owner ? (uintptr_t)rd64(owner + OBJ_CLASS) : 0;
    if (!cls) return 0;
    const uint64_t name = rd64(cls + OBJ_NAME);
    if (name != safe_class) {
        safe_class = name;
        safe_offset = -1;
        unsigned depth = 0;
        for (uintptr_t s = cls; s && depth < 6 && safe_offset < 0; s = (uintptr_t)rd64(s + STRUCT_SUPER), ++depth) {
            unsigned fields = 0;
            for (uintptr_t f = (uintptr_t)rd64(s + STRUCT_CHILDREN); f && fields < 8192;
                 f = (uintptr_t)rd64(f + FIELD_NEXT), ++fields)
                if (gow3_fname_equals(rd64(f + OBJ_NAME), "LastSafeLocation") && rd32(f + PROP_ELEMENT_SIZE) == 12) {
                    const int32_t offset = (int32_t)rd32(f + PROP_OFFSET);
                    if (offset >= 0x30 && offset < 0x10000) safe_offset = offset;
                    break;
                }
        }
    }
    if (safe_offset < 0) return 0;
    const DusVec v = rdv(owner + (uintptr_t)safe_offset);
    if (!dus_finite(v) || dus_len(v) == 0.0f || dus_dist(v, origin) > 3000.0f) return 0;
    *out = v;
    return 1;
}

/* The free-spot test: the game's OverlapTest with Dan's capsule + 1 cm, his rotation, channel and IgnoreActor. */
typedef struct {
    uintptr_t cmc;
    _Alignas(16) float quat[4];
    uint32_t channel;
    Shape shape;
    uintptr_t ignore;
} Query;
static int occupied(void *context, DusVec centre) {
    const Query *q = context;
    const float at[3] = {centre.x, centre.y, centre.z};
    const OverlapFn f = (OverlapFn)vfunc(q->cmc, SLOT_OVERLAP);
    return (f(q->cmc, at, q->quat, q->channel, &q->shape, q->ignore) & 0xff) ? 1 : 0;
}
static int prepare(uintptr_t cmc, Query *q, const char **why) {
    const uintptr_t comp = (uintptr_t)rd64(cmc + CMC_UPDATED), prim = (uintptr_t)rd64(cmc + CMC_PRIMITIVE);
    if (!comp || !prim) {
        *why = "no updated component";
        return 0;
    }
    if (vfunc(comp, COMP_MOVE) != game.move_component) {
        *why = "his component's MoveComponentImpl differs";
        return 0;
    }
    q->cmc = cmc;
    memcpy(q->quat, (const void *)(comp + COMP_ROTATION), sizeof(q->quat));
    q->channel = ((ChannelFn)vfunc(prim, PRIM_CHANNEL))(prim) & 0xff;
    q->shape = ((ShapeFn)vfunc(prim, PRIM_SHAPE))(prim, INFLATION_CM);
    q->ignore = (uintptr_t)rd64(comp + COMP_OWNER);
    if (q->shape.type != SHAPE_CAPSULE || !(q->shape.a > 1.0f && q->shape.a < 500.0f) ||
        !(q->shape.b >= q->shape.a && q->shape.b < 1000.0f)) {
        *why = "his collision shape is not a capsule";
        return 0;
    }
    return 1;
}

static void report(int stage, DusVec from, DusVec to, int method, const DusSpot *spot, unsigned tested) {
#if GOW3_DEV_TOOLS
    const float a[3] = {from.x, from.y, from.z}, b[3] = {to.x, to.y, to.z};
    runtime_dan_trace_unstick(stage, a, b, method, spot ? spot->kind : -1, tested, spot ? spot->occupied : 0);
#else
    (void)stage; (void)from; (void)to; (void)method; (void)spot; (void)tested;
#endif
}

static void act(uintptr_t cmc, int result, const DusTick *t) {
    const int stage2 = (result & DUS_NOFLOOR) && !(result & DUS_BLOCKED);
    const DusVec from = t->location;
    char why[200];
    if (stage2)
        snprintf(why, sizeof(why), "walking with no walkable floor in reach (floor %.1f cm below, %s) for %.2f s",
                 (double)t->floor_dist, t->floor_walkable ? "walkable" : "not walkable", (double)state.time);
    else
        snprintf(why, sizeof(why), "every move blocked at t = 0 for %.2f s with the stick held (%u moves, %u "
                 "start-penetrating, %u pointing out of their surface)", (double)state.time, state.stuck,
                 state.startpen, state.outward);
    dus_fired(&state);
    if (fail_count >= 3 && dus_dist(from, fail_pos) < 2.0f && fail_age < FAIL_RETRY_S) return;
    Query q;
    const char *bad = NULL;
    if (!prepare(cmc, &q, &bad)) {
        if (!component_warned++) {
            snprintf(last_line, sizeof(last_line), "Dan unstick (fix D): %s at (%.1f, %.1f, %.1f): not done (%s); "
                     "fix D stays idle for this component", why, (double)from.x, (double)from.y, (double)from.z, bad);
            printf("%s\n", last_line);
            fflush(stdout);
        }
        ++failures;
        return;
    }
    unsigned tested = 0;
    /* Stage 2: falling first, when there is room below and the last fall at this spot is not recent. */
    if (stage2 && !(fall_valid && fall_age < FALL_REPEAT_S && dus_dist(from, fall_pos) < 5.0f) &&
        dus_path_down(from, occupied, &q, &tested) == 1) {
        ((SetModeFn)vfunc(cmc, SLOT_SET_MODE))(cmc, DUS_MODE_FALLING, 0);
        wrv(cmc + CMC_VELOCITY, (DusVec){0, 0, 0});
        fall_valid = 1;
        fall_pos = from;
        fall_age = 0;
        ++unsticks;
        snprintf(last_line, sizeof(last_line), "Dan unstick (fix D): %s at (%.1f, %.1f, %.1f): set falling (free 2-12 cm "
                 "below, %u tests), velocity zeroed", why, (double)from.x, (double)from.y, (double)from.z, tested);
        printf("%s\n", last_line);
        fflush(stdout);
        report(stage2 ? 2 : 1, from, from, 2, NULL, tested);
        return;
    }
    DusVec safe;
    const int have_safe = last_safe(cmc, from, &safe);
    DusSpot spot;
    int found = 0;
    unsigned down_tested = 0;
    /* Stage 2, no room right below: straight down toward the floor the floor check found (at most to 2 cm above it,
     * each spot verified free), before the search around him. */
    if (stage2) {
        DusSpot down;
        found = dus_find_down(from, t->floor_dist, occupied, &q, &down);
        down_tested = down.tested;
        tested += down.tested;
        if (found == 1) spot = down;
    }
    /* Stuck again near the spot of a recent unstick: skip candidates closer than twice that move (8-40 cm). */
    float min_cm = 0.0f;
    if (moved_age < REPEAT_S && dus_dist(from, moved_to) < REPEAT_CM) {
        min_cm = 2.0f * moved_cm;
        if (min_cm < 8.0f) min_cm = 8.0f;
        if (min_cm > 40.0f) min_cm = 40.0f;
    }
    if (found != 1) {
        found = dus_find_spot(from, state.normals, state.n_normals, have_safe ? &safe : NULL, min_cm, occupied, &q,
                              &spot);
        tested += spot.tested;
    }
    if (found != 1) {
        const int repeat = fail_count && dus_dist(from, fail_pos) < 2.0f;
        fail_count = repeat ? fail_count + 1 : 1;
        fail_pos = from;
        fail_age = 0;
        ++failures;
        if (!repeat) {
            char down_text[64] = "";
            if (down_tested)
                snprintf(down_text, sizeof(down_text), ", %u straight down toward the floor", down_tested);
            snprintf(last_line, sizeof(last_line), "Dan unstick (fix D): %s at (%.1f, %.1f, %.1f): no free spot (%u "
                     "candidates within 60 cm%s%s tested, %u occupied); left in place, retried every second (every 10 s "
                     "after 3 failures here)", why, (double)from.x, (double)from.y, (double)from.z, spot.tested,
                     have_safe ? " and LastSafeLocation" : "", down_text, spot.occupied + down_tested);
            printf("%s\n", last_line);
            fflush(stdout);
        }
        report(stage2 ? 2 : 1, from, from, 0, NULL, tested);
        return;
    }
    const DusVec delta = dus_sub(spot.pos, from);
    const float d[3] = {delta.x, delta.y, delta.z};
    const uintptr_t comp = (uintptr_t)rd64(cmc + CMC_UPDATED);
    ((CompMoveFn)game.move_component)(comp, d, q.quat, 0, NULL, rd32(cmc + CMC_FLAGS), 1 /* TeleportPhysics */);
    const DusVec to = location(cmc);
    const int moved = dus_dist(to, spot.pos) < 0.5f;
    wrv(cmc + CMC_VELOCITY, (DusVec){0, 0, 0});
    wrv(cmc + UOB_SLIDE, (DusVec){0, 0, 0});
    if (stage2) ((SetModeFn)vfunc(cmc, SLOT_SET_MODE))(cmc, DUS_MODE_FALLING, 0);
    fall_valid = 0;
    fail_count = 0;
    moved_to = to;
    moved_cm = spot.distance;
    moved_age = 0;
    ++unsticks;
    if (!moved) ++failures;
    char further[48] = "";
    if (min_cm > 0) snprintf(further, sizeof(further), ", again here: %.0f cm or more", (double)min_cm);
    snprintf(last_line, sizeof(last_line), "Dan unstick (fix D): %s at (%.1f, %.1f, %.1f): %s (%.1f, %.1f, %.1f), %.1f cm "
             "%s (candidate %u, %u occupied before it%s), velocity zeroed%s", why, (double)from.x, (double)from.y,
             (double)from.z, moved ? "moved to" : "move FAILED, still at", (double)to.x, (double)to.y, (double)to.z,
             (double)spot.distance, dus_spot_names[spot.kind], spot.tested, spot.occupied, further,
             stage2 ? ", set falling" : "");
    printf("%s\n", last_line);
    fflush(stdout);
    report(stage2 ? 2 : 1, from, to, moved ? 1 : 3, &spot, tested);
}

static ABI void w_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    const TickFn f = (TickFn)original[DUS_WRAP_TICK];
    if (!is_dan(self)) {
        f(self, dt, a, b);
        return;
    }
    const uint64_t now = now_ns();
    if (self != dan_cmc) {
        /* A second component of Dan's class while his still ticks (a cutscene copy): left alone. */
        if (dan_cmc && now - last_dan_ns < 500000000u) {
            f(self, dt, a, b);
            return;
        }
        dan_cmc = self;
        dus_init(&state, DUS_STILL_CM, DUS_COOLDOWN_S);
        fall_valid = 0;
        fail_count = 0;
    }
    last_dan_ns = now;
    in_dan_tick = 1;
    f(self, dt, a, b);
    in_dan_tick = 0;
    const DusVec accel = rdv(self + CMC_ACCEL);
    const DusTick t = {dt, *(const uint8_t *)(self + CMC_MODE), dus_len(accel) > DUS_STICK_MIN,
                       *(const uint8_t *)(self + UOB_PAUSED) != 0, location(self),
                       (*(const uint8_t *)(self + CMC_FLOOR_FLAGS) & 2) != 0, rdf(self + CMC_FLOOR_DIST)};
    if (dt > 0 && dt < 1.0f) {
        fail_age += dt;
        fall_age += dt;
        moved_age += dt;
    }
    const int result = dus_tick(&state, &t);
    if (result & (DUS_BLOCKED | DUS_NOFLOOR)) act(self, result, &t);
}

static ABI uint32_t w_move(uintptr_t self, const float *delta, const void *rotation, uint32_t sweep,
                           unsigned char *hit, uint32_t teleport) {
    const MoveFn f = (MoveFn)original[DUS_WRAP_MOVE];
    if (self != dan_cmc || !in_dan_tick) return f(self, delta, rotation, sweep, hit, teleport);
    const DusVec before = location(self);
    const uint32_t result = f(self, delta, rotation, sweep, hit, teleport);
    DusMove m;
    memset(&m, 0, sizeof(m));
    memcpy(&m.delta, delta, sizeof(m.delta));
    m.moved = dus_dist(location(self), before);
    m.sweep = (sweep & 0xff) != 0;
    if (hit) {
        m.has_hit = 1;
        m.blocking = hit[HIT_FLAGS] & 1;
        m.start_pen = (hit[HIT_FLAGS] & 2) != 0;
        m.time = rdf((uintptr_t)(hit + HIT_TIME));
        m.normal = rdv((uintptr_t)(hit + HIT_NORMAL));
    }
    dus_note_move(&state, &m);
    return result;
}

int runtime_dan_unstick_start(const DanUnstickGame *g) {
    if (!g || !g->move_component) return 0;
    game = *g;
    dus_init(&state, DUS_STILL_CM, DUS_COOLDOWN_S);
    __atomic_store_n(&active, 1, __ATOMIC_RELEASE);
    return 1;
}
uintptr_t runtime_dan_unstick_wrap(unsigned which, uintptr_t function) {
    static const uintptr_t wrappers[DUS_WRAPS] = {(uintptr_t)w_tick, (uintptr_t)w_move};
    if (which >= DUS_WRAPS || !function) return 0;
    original[which] = function;
    return wrappers[which];
}
int runtime_dan_unstick_active(void) { return __atomic_load_n(&active, __ATOMIC_ACQUIRE); }
unsigned runtime_dan_unstick_count(void) { return unsticks; }
unsigned runtime_dan_unstick_failures(void) { return failures; }
const char *runtime_dan_unstick_last_line(void) { return last_line; }
