/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_TRACE=1 (dev build only; card research/patches/tooling/dan-trace.md, research/docs/study-dan-stuck-p19.md
 * section 6): Dan's movement state per tick and every movement event that decides whether he gets out of a wedge,
 * in memory, written to a CSV only when asked (F7) or when he looks stuck.
 * - Wrappers in ten slots of UOBCharacterMovementComponent's vtable (src/dan_trace_hook.h). Every call of any
 *   component using that class reaches them; for components other than Dan's they compare one pointer and forward.
 *   Dan's component: its owner's class is BP_df_character_C (FName text once, then the FName compared), re-found
 *   after a level load.
 * - Per tick (F rows): location, velocity, input acceleration, slide, pending impulse, floor, mode, and the tick's
 *   counts: moves, start-penetrating moves, resolves by the branch they ended in ((i) teleport by MTD, (ii) MTD sweep,
 *   (iii) combined MTD sweep, (iv) MTD + attempted move, (iv) skipped for a zero move), step-ups, stuck calls,
 *   slides, impulses, (iv) fallbacks and how many fix B lengthened (GOW3_DEPEN_MIN_MOVE).
 * - Per event (rows M move, R resolve, P penetration adjustment, S step-up, K stuck, L slide, I SetInvoluntaryMove
 *   with the Blueprint caller, B fallback (iv) as the fix B helper saw it).
 * - Two pairs of rings (8,192 ticks, 131,072 events each), written by the game thread only. A dump swaps in the other
 *   pair (no copy, no lock on the hot path) and a writer thread writes the full one to
 *   <user>/logs/dan-trace/<date-time>-<n>.csv, then prints one summary line in the run log. Nothing else is printed
 *   while the game runs.
 * - Dumps: F7 (src/../gpu/shim/gow3_overlay.cpp, runtime_dan_trace_hotkey; taken at Dan's next tick), and automatic:
 *   auto-stuck: the stick held 0.5 s of game time while Dan stayed within 2 cm, with penetration evidence in that
 *   time (a start-penetrating move, OnCharacterStuckInGeometry, a failed resolve, or falling with |dz| < 1 cm for
 *   0.3 s); auto-blocked: the same with every swept move blocked at t = 0 (no penetration needed) and auto-nofloor:
 *   walking with no walkable floor in reach for 0.5 s within 2 cm (both src/dan_unstick_logic.h); and 1 s after an
 *   event (the aftermath in the dump): event-stuck-call (OnCharacterStuckInGeometry), event-resolve-moved (a resolve
 *   that moved Dan 1 cm or more), event-teleport (Dan moved 1 cm or more outside his movement component between two
 *   ticks: J row), event-land-nofloor (a fall ended in walking with no walkable floor: W row), event-unstick (fix D:
 *   U row). Automatic dumps at most one per 15 s and 10 a run; 20 dumps a run in all. A dump's events are those of
 *   the ticks it has F rows for. */
#define _GNU_SOURCE
#include "runtime.h"
#if GOW3_DEV_TOOLS
#include <errno.h>
#include <inttypes.h>
#include <math.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <direct.h>
#include <windows.h>
#else
#include <sys/stat.h>
#endif
#include "dan_unstick_logic.h"
#include "runtime_dan_trace.h"
#include "runtime_depen_min_move.h"

/* gpu/shim/gow3_levels.cpp: an FName's text from the game's name table (0 when unknown). */
int gow3_fname_text(uint64_t fname, char *out, size_t size);

enum { FRAMES = 8192, EVENTS = 131072, REJECTS = 256, MAX_DUMPS = 20, MAX_AUTO = 10, RESOLVE_DEPTH = 4, NAME_CACHE = 4096 };
#define AUTO_GAP_NS 15000000000ull
#define EVENT_DELAY_S 1.0 /* an event dump waits 1 s of game time so the aftermath is in it */
#define EVENT_MOVED_CM 1.0f          /* a resolve or an outside move of at least this is an event */
#define HELD_S 0.5f
#define STILL_CM 2.0f
#define FALL_FLAT_S 0.3f
#define FALL_FLAT_CM 1.0f
#define STICK_MIN 1.0f /* |Acceleration| above this: the stick is held */
#define DAN_CLASS "BP_df_character_C"

/* Offsets (study 1.1; UCharacterMovementComponent / UOBCharacterMovementComponent, 4.21). */
enum {
    CMC_UPDATED = 0xf0, CMC_VELOCITY = 0x104, CMC_OWNER = 0x188, CMC_MODE = 0x1a8, CMC_ACCEL = 0x264,
    CMC_FLOOR_FLAGS = 0x318, CMC_FLOOR_DIST = 0x31c, CMC_FLOOR_HIT = 0x328, CMC_TELEPORTED = 0x3b3,
    UOB_ACTIVE = 0x74d, UOB_PENDING_FLAG = 0x74e, UOB_PAUSED = 0x750, UOB_DURATION = 0x770, UOB_PENDING = 0x774,
    UOB_SLIDE = 0x780,
    COMP_ROTATION = 0x180, COMP_LOCATION = 0x190,
    OBJ_CLASS = 0x10, OBJ_NAME = 0x18, OBJ_OUTER = 0x20,
    HIT_FLAGS = 0, HIT_TIME = 8, HIT_IMPACT_POINT = 0x1c, HIT_NORMAL = 0x28, HIT_IMPACT_NORMAL = 0x34,
    HIT_START = 0x40, HIT_END = 0x4c, HIT_DEPTH = 0x58, HIT_ACTOR = 0x68, HIT_COMPONENT = 0x70,
    FRAME_NODE = 0x10, FRAME_OBJECT = 0x18, FRAME_PREVIOUS = 0x70,
    MODE_WALKING = 1, MODE_FALLING = 3
};
/* Branches of ResolvePenetrationImpl a resolve ended in. */
enum { BRANCH_NONE, BRANCH_I, BRANCH_II, BRANCH_III, BRANCH_IV, BRANCH_IV_ZERO, BRANCHES };
/* F row flags. */
enum {
    F_TELEPORTED = 1, F_PAUSED = 2, F_IMPULSE_PENDING = 4, F_INVOLUNTARY = 8, F_HELD = 16, F_EVIDENCE = 32,
    F_TRIGGER = 64, F_NO_FLOOR = 128, F_JUMPED = 256, F_LANDED_NO_FLOOR = 512, F_UNSTUCK = 1024
};

typedef struct { float x, y, z; } V3;
typedef struct {
    uint16_t moves, start_pen, blocked, resolves, resolved, branch[BRANCHES], stepups, stepups_ok, stuck, slides,
        impulses, iterations[3], fallbacks, adjusted;
    float adjusted_max;
} Counts;
typedef struct {
    uint32_t tick, flags;
    uint64_t ns;
    float dt, yaw, duration, floor_dist, held, still;
    V3 loc0, loc1, vel0, vel1, accel, slide, pending, floor_normal;
    uint64_t floor_actor, floor_class;
    uint8_t mode, floor_flags, last_branch, evidence;
    Counts c;
    /* the shared stuck decision (src/dan_unstick_logic.h, 2 cm): this tick's free / stuck moves, the window */
    uint16_t moves_free, moves_stuck;
    float window_time;
    uint8_t window_state; /* 1 open, 2 stage 1 (stick held, every move blocked), 4 stage 2 (no floor), 8 evidence */
} FrameRow;
typedef struct {
    uint32_t tick;
    char type;
    uint8_t nest, branch, flags;
    float v[15];
    uint64_t name[3];
} EventRow;
typedef struct {
    uintptr_t self;
    unsigned moves;
    uint8_t branch, flags, iv;
    float iv_len, iv_before;
} Resolve;
enum { RING_FREE, RING_RECORDING, RING_PENDING };
typedef struct {
    int state;
    uint64_t frames_n, events_n;
    FrameRow *frames;
    EventRow *events;
    /* the dump's metadata (set by the game thread before the hand-over) */
    char reason[24];
    unsigned dump;
    uint32_t trigger_tick;
    uint64_t trigger_ns;
    V3 trigger_loc;
} Ring;

static int active, limits_off;
static DanWeakGet weak_get;
static const char *build_name = "?";
static char dump_dir[4096], last_file[4096];
static uint64_t start_ns;
static uintptr_t original[DAN_SLOTS];
static DanExec native_original;

static uintptr_t dan_cmc;
static uint64_t dan_class, last_dan_ns;
static uint64_t rejects[REJECTS];
static unsigned reject_count, dan_changes;
static __thread int trace_thread;

static uint32_t tick_n;
static int in_tick;
static FrameRow acc;
static Resolve resolves[RESOLVE_DEPTH];
static unsigned resolve_depth, stepup_depth, slide_depth;
static uint64_t floor_weak;
static uint64_t floor_names[2];

static int window_open, fall_track;
static float held_time, fall_flat, fall_z;
static uint8_t window_evidence;
static V3 window_loc;
static uint64_t last_auto_ns;
static unsigned auto_dumps, dumps_started, busy_skips;
static int hotkey_request;
static DusState decision;          /* the shared stuck decision with the trace's 2 cm */
static uint8_t prev_mode, prev_no_floor;
static V3 prev_loc;
static int have_prev, events_on = 1;
static char pending_reason[24];    /* an event dump waiting for its 1 s of aftermath */
static double pending_due, game_s; /* game time (sum of Dan's dt) */
static unsigned event_dumps, events_dropped;

static Ring rings[2];
static Ring *rec;
static pthread_mutex_t writer_lock = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t writer_cond = PTHREAD_COND_INITIALIZER;
static int writer_busy;
static unsigned dumps_written;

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
static inline float rdf(uintptr_t p) {
    float v;
    memcpy(&v, (const void *)p, 4);
    return v;
}
static inline uint8_t rd8(uintptr_t p) { return *(const uint8_t *)p; }
static inline V3 rdv(uintptr_t p) {
    V3 v;
    memcpy(&v, (const void *)p, sizeof(v));
    return v;
}
static inline float len3(V3 v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static inline float dist3(V3 a, V3 b) { return len3((V3){a.x - b.x, a.y - b.y, a.z - b.z}); }
static inline V3 location(uintptr_t cmc) {
    const uintptr_t c = (uintptr_t)rd64(cmc + CMC_UPDATED);
    return c ? rdv(c + COMP_LOCATION) : (V3){0, 0, 0};
}
static float yaw_of(uintptr_t cmc) {
    const uintptr_t c = (uintptr_t)rd64(cmc + CMC_UPDATED);
    if (!c) return 0;
    float q[4];
    memcpy(q, (const void *)(c + COMP_ROTATION), sizeof(q));
    return atan2f(2.0f * (q[3] * q[2] + q[0] * q[1]), 1.0f - 2.0f * (q[1] * q[1] + q[2] * q[2])) * 57.29578f;
}
static inline uintptr_t weak(uintptr_t p) { return weak_get ? weak_get((const void *)p) : 0; }
/* An object's FName and its class's FName. */
static void object_names(uintptr_t object, uint64_t *name, uint64_t *cls) {
    *name = *cls = 0;
    if (!object) return;
    *name = rd64(object + OBJ_NAME);
    const uintptr_t c = (uintptr_t)rd64(object + OBJ_CLASS);
    if (c) *cls = rd64(c + OBJ_NAME);
}
/* A hit's actor, the actor's class and the component (weak pointers resolved now, texts at dump time). */
static void hit_names(const unsigned char *hit, uint64_t names[3]) {
    uint64_t unused;
    object_names(weak((uintptr_t)(hit + HIT_ACTOR)), &names[0], &names[1]);
    object_names(weak((uintptr_t)(hit + HIT_COMPONENT)), &names[2], &unused);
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
    char text[64];
    if (gow3_fname_text(name, text, sizeof(text)) && !strcmp(text, DAN_CLASS)) {
        dan_class = name;
        return 1;
    }
    if (reject_count < REJECTS) rejects[reject_count++] = name;
    return 0;
}
static inline int recording(uintptr_t self) { return self == dan_cmc && trace_thread; }

static EventRow *event_row(char type) {
    EventRow *e = &rec->events[rec->events_n++ % EVENTS];
    memset(e, 0, sizeof(*e));
    e->tick = in_tick ? tick_n : tick_n + 1; /* between ticks: the next tick's */
    e->type = type;
    e->nest = (uint8_t)((resolve_depth ? 1 : 0) | (stepup_depth ? 2 : 0) | (slide_depth ? 4 : 0));
    return e;
}
static inline void put3(float *v, V3 a) {
    v[0] = a.x;
    v[1] = a.y;
    v[2] = a.z;
}
static inline Resolve *current_resolve(uintptr_t self) {
    if (!resolve_depth || resolve_depth > RESOLVE_DEPTH) return NULL;
    Resolve *r = &resolves[resolve_depth - 1];
    return r->self == self ? r : NULL;
}
static inline void bump(uint16_t *counter) {
    if (*counter < UINT16_MAX) ++*counter;
}

/* ---- dumps ---- */
static void trigger(const char *reason) {
    Ring *other = &rings[rec == &rings[0]];
    if (__atomic_load_n(&other->state, __ATOMIC_ACQUIRE) != RING_FREE) {
        ++busy_skips;
        return;
    }
    Ring *full = rec;
    snprintf(full->reason, sizeof(full->reason), "%s", reason);
    full->dump = ++dumps_started;
    full->trigger_tick = tick_n;
    full->trigger_ns = acc.ns;
    full->trigger_loc = acc.loc1;
    other->frames_n = other->events_n = 0;
    other->state = RING_RECORDING;
    rec = other;
    pthread_mutex_lock(&writer_lock);
    __atomic_store_n(&full->state, RING_PENDING, __ATOMIC_RELEASE);
    pthread_cond_broadcast(&writer_cond);
    pthread_mutex_unlock(&writer_lock);
}

/* An event that asks for a dump 1 s later (the aftermath in it), within the automatic dumps' limits; one at a time. */
static unsigned tick_extra;
static void event(const char *reason) {
    if (!events_on || pending_reason[0]) return;
    snprintf(pending_reason, sizeof(pending_reason), "%s", reason);
    pending_due = game_s + EVENT_DELAY_S;
}

/* ---- the wrappers (System V, called by the game) ---- */
typedef ABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef ABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
typedef ABI V3 (*PenAdjFn)(uintptr_t, const unsigned char *);
typedef ABI uint32_t (*ResolveFn)(uintptr_t, const float *, const unsigned char *, const void *);
typedef ABI float (*SlideFn)(uintptr_t, const float *, float, const float *, unsigned char *, uint32_t);
typedef ABI uint32_t (*StepUpFn)(uintptr_t, const float *, const float *, const unsigned char *, void *);
typedef ABI void (*StuckFn)(uintptr_t, const unsigned char *);
typedef ABI void (*PhysFn)(uintptr_t, float, uint32_t);

static void tick_begin(uintptr_t self, float dt) {
    ++tick_n;
    in_tick = 1;
    acc.tick = tick_n;
    acc.ns = now_ns() - start_ns;
    acc.dt = dt;
    if (dt > 0 && dt < 1.0f) game_s += dt;
    acc.loc0 = location(self);
    acc.vel0 = rdv(self + CMC_VELOCITY);
    resolve_depth = stepup_depth = slide_depth = 0;
    /* Moved outside his movement component since his last tick (a teleport: Blueprint, respawn, fix D)? */
    const float jump = have_prev ? dist3(acc.loc0, prev_loc) : 0.0f;
    if (jump > 0.01f) {
        EventRow *e = event_row('J');
        put3(e->v, prev_loc);
        put3(e->v + 3, acc.loc0);
        e->v[6] = jump;
        tick_extra |= F_JUMPED;
        if (jump >= EVENT_MOVED_CM) event("event-teleport");
    }
}
static void tick_end(uintptr_t self) {
    acc.loc1 = location(self);
    acc.vel1 = rdv(self + CMC_VELOCITY);
    acc.yaw = yaw_of(self);
    acc.accel = rdv(self + CMC_ACCEL);
    acc.slide = rdv(self + UOB_SLIDE);
    acc.pending = rdv(self + UOB_PENDING);
    acc.duration = rdf(self + UOB_DURATION);
    acc.mode = rd8(self + CMC_MODE);
    acc.floor_flags = rd8(self + CMC_FLOOR_FLAGS);
    acc.floor_dist = rdf(self + CMC_FLOOR_DIST);
    acc.floor_normal = rdv(self + CMC_FLOOR_HIT + HIT_IMPACT_NORMAL);
    const uint64_t floor = rd64(self + CMC_FLOOR_HIT + HIT_ACTOR);
    if (floor != floor_weak) {
        floor_weak = floor;
        object_names(weak(self + CMC_FLOOR_HIT + HIT_ACTOR), &floor_names[0], &floor_names[1]);
    }
    acc.floor_actor = floor_names[0];
    acc.floor_class = floor_names[1];
    const float stick = len3(acc.accel);
    const int held = stick > STICK_MIN;
    acc.flags = (rd8(self + CMC_TELEPORTED) & 0x20 ? F_TELEPORTED : 0) | (rd8(self + UOB_PAUSED) ? F_PAUSED : 0) |
                (rd8(self + UOB_PENDING_FLAG) ? F_IMPULSE_PENDING : 0) | (rd8(self + UOB_ACTIVE) ? F_INVOLUNTARY : 0) |
                (held ? F_HELD : 0);
    /* The stuck detector: the stick held 0.5 s of game time within 2 cm, with penetration evidence meanwhile. */
    if (acc.mode == MODE_FALLING) {
        if (!fall_track || fabsf(acc.loc1.z - fall_z) >= FALL_FLAT_CM) {
            fall_track = 1;
            fall_z = acc.loc1.z;
            fall_flat = 0;
        } else {
            fall_flat += acc.dt;
        }
    } else {
        fall_track = 0;
        fall_flat = 0;
    }
    const uint8_t evidence = (uint8_t)((acc.c.start_pen ? 1 : 0) | (acc.c.stuck ? 2 : 0) |
                                       (acc.c.resolves > acc.c.resolved ? 4 : 0) | (fall_flat >= FALL_FLAT_S ? 8 : 0));
    if (!held) {
        window_open = 0;
        held_time = 0;
    } else if (!window_open || dist3(acc.loc1, window_loc) >= STILL_CM) {
        window_open = 1;
        window_loc = acc.loc1;
        held_time = 0;
        window_evidence = evidence;
    } else {
        held_time += acc.dt;
        window_evidence |= evidence;
    }
    if (evidence) acc.flags |= F_EVIDENCE;
    acc.evidence = (uint8_t)(evidence | window_evidence << 4);
    acc.held = held_time;
    acc.still = window_open ? dist3(acc.loc1, window_loc) : -1.0f;
    /* Walking with no walkable floor in reach (stage 2); the tick it begins after a fall: a W row and an event. */
    const int no_floor = acc.mode == MODE_WALKING && (!(acc.floor_flags & 2) || !(acc.floor_dist <= DUS_FLOOR_FAR_CM));
    if (no_floor) {
        acc.flags |= F_NO_FLOOR;
        if (!prev_no_floor && (prev_mode == MODE_FALLING || acc.c.iterations[1])) {
            EventRow *e = event_row('W');
            put3(e->v, acc.loc1);
            put3(e->v + 3, acc.floor_normal);
            e->v[6] = acc.floor_dist;
            put3(e->v + 7, acc.vel0);
            e->flags = acc.floor_flags;
            e->name[0] = acc.floor_actor;
            e->name[1] = acc.floor_class;
            acc.flags |= F_LANDED_NO_FLOOR;
            event("event-land-nofloor");
        }
    }
    prev_no_floor = (uint8_t)no_floor;
    /* The shared decision (src/dan_unstick_logic.h) with 2 cm: every move blocked for 0.5 s with the stick held (no
     * penetration needed), or stage 2. */
    acc.moves_free = (uint16_t)(decision.t_free < UINT16_MAX ? decision.t_free : UINT16_MAX);
    acc.moves_stuck = (uint16_t)(decision.t_stuck < UINT16_MAX ? decision.t_stuck : UINT16_MAX);
    const DusTick dt_row = {acc.dt, acc.mode, held, (acc.flags & F_PAUSED) != 0, {acc.loc1.x, acc.loc1.y, acc.loc1.z},
                            (acc.floor_flags & 2) != 0, acc.floor_dist};
    const int decided = dus_tick(&decision, &dt_row);
    acc.window_time = decision.open ? decision.time : -1.0f;
    acc.window_state = (uint8_t)((decision.open ? 1 : 0) | (decision.open && decision.a_all ? 2 : 0) |
                                 (decision.open && decision.b_all ? 4 : 0) |
                                 (decision.startpen || decision.outward ? 8 : 0));
    if (decided) dus_fired(&decision);
    acc.flags |= tick_extra;
    tick_extra = 0;
    const int auto_ok = limits_off || (auto_dumps < MAX_AUTO && dumps_started < MAX_DUMPS &&
                                       (!last_auto_ns || acc.ns - last_auto_ns >= AUTO_GAP_NS));
    const char *reason = NULL;
    if (__atomic_exchange_n(&hotkey_request, 0, __ATOMIC_ACQ_REL) && (limits_off || dumps_started < MAX_DUMPS))
        reason = "hotkey";
    else if (window_open && held_time >= HELD_S && window_evidence && auto_ok) {
        reason = "auto-stuck";
        window_open = 0;
        held_time = 0;
    } else if ((decided & DUS_ALL_BLOCKED) && auto_ok) {
        reason = "auto-blocked";
    } else if ((decided & DUS_NOFLOOR_ALL) && auto_ok) {
        reason = "auto-nofloor";
    } else if (pending_reason[0] && game_s >= pending_due) {
        if (auto_ok) {
            reason = pending_reason;
            ++event_dumps;
        } else {
            ++events_dropped;
            pending_reason[0] = 0;
        }
    }
    if (reason && strcmp(reason, "hotkey")) {
        ++auto_dumps;
        last_auto_ns = acc.ns;
    }
    if (reason) acc.flags |= F_TRIGGER;
    rec->frames[rec->frames_n++ % FRAMES] = acc;
    memset(&acc.c, 0, sizeof(acc.c));
    acc.last_branch = 0;
    in_tick = 0;
    prev_loc = acc.loc1;
    prev_mode = acc.mode;
    have_prev = 1;
    if (reason) {
        char copy[24];
        snprintf(copy, sizeof(copy), "%s", reason);
        if (strcmp(copy, "hotkey")) pending_reason[0] = 0; /* an automatic dump covers a waiting event */
        trigger(copy);
    }
}

static ABI void w_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    const TickFn f = (TickFn)original[DAN_SLOT_TICK];
    if (!is_dan(self)) {
        f(self, dt, a, b);
        return;
    }
    const uint64_t now = now_ns();
    if (self != dan_cmc) {
        /* A second component of Dan's class while the first still ticks (a cutscene copy): not traced. */
        if (dan_cmc && now - last_dan_ns < 500000000u) {
            f(self, dt, a, b);
            return;
        }
        dan_cmc = self;
        ++dan_changes;
        window_open = fall_track = 0;
        floor_weak = ~0ull;
        dus_init(&decision, 2.0f, 0.0f);
        have_prev = 0;
        prev_mode = prev_no_floor = 0;
    }
    last_dan_ns = now;
    trace_thread = 1;
    tick_begin(self, dt);
    f(self, dt, a, b);
    tick_end(self);
}

static ABI uint32_t w_move(uintptr_t self, const float *delta, const void *rotation, uint32_t sweep,
                           unsigned char *hit, uint32_t teleport) {
    const MoveFn f = (MoveFn)original[DAN_SLOT_MOVE];
    if (!recording(self)) return f(self, delta, rotation, sweep, hit, teleport);
    const V3 before = location(self);
    const uint32_t result = f(self, delta, rotation, sweep, hit, teleport);
    const V3 after = location(self);
    Resolve *r = current_resolve(self);
    EventRow *e = event_row('M');
    if (r) {
        /* (i) teleports without a sweep; (ii) is the first sweep, (iii) the one after it, (iv) the one after the
         * fallback helper saw the attempted move. */
        e->branch = r->moves == 0 ? ((sweep & 0xff) ? BRANCH_II : BRANCH_I) : r->iv ? BRANCH_IV : BRANCH_III;
        r->branch = e->branch;
        ++r->moves;
    }
    put3(e->v, rdv((uintptr_t)delta));
    put3(e->v + 3, before);
    put3(e->v + 6, after);
    e->v[14] = len3(rdv((uintptr_t)delta));
    const uint8_t hf = hit ? hit[HIT_FLAGS] : 0;
    e->flags = (uint8_t)(((sweep & 0xff) ? 1 : 0) | ((result & 0xff) ? 2 : 0) | (hit ? 4 : 0) | (hf & 1 ? 8 : 0) |
                         (hf & 2 ? 16 : 0) | ((teleport & 0xff) ? 32 : 0));
    if (hit) {
        e->v[9] = rdf((uintptr_t)(hit + HIT_TIME));
        put3(e->v + 10, rdv((uintptr_t)(hit + HIT_NORMAL)));
        e->v[13] = rdf((uintptr_t)(hit + HIT_DEPTH));
        if (hf & 3) hit_names(hit, e->name);
    }
    bump(&acc.c.moves);
    if (hf & 2) bump(&acc.c.start_pen);
    if (hf & 1) bump(&acc.c.blocked);
    DusMove m;
    memset(&m, 0, sizeof(m));
    memcpy(&m.delta, delta, sizeof(m.delta));
    m.moved = dist3(after, before);
    m.sweep = (sweep & 0xff) != 0;
    if (hit) {
        m.has_hit = 1;
        m.blocking = hf & 1;
        m.start_pen = (hf & 2) != 0;
        m.time = e->v[9];
        m.normal = (DusVec){e->v[10], e->v[11], e->v[12]};
    }
    dus_note_move(&decision, &m);
    return result;
}

static ABI V3 w_penadj(uintptr_t self, const unsigned char *hit) {
    const V3 mtd = ((PenAdjFn)original[DAN_SLOT_PENADJ])(self, hit);
    if (recording(self)) {
        EventRow *e = event_row('P');
        put3(e->v, mtd);
        put3(e->v + 3, rdv((uintptr_t)(hit + HIT_NORMAL)));
        e->v[6] = rdf((uintptr_t)(hit + HIT_DEPTH));
        e->v[7] = len3(mtd);
        e->v[8] = rdf((uintptr_t)(hit + HIT_TIME));
        e->flags = hit[HIT_FLAGS];
        hit_names(hit, e->name);
    }
    return mtd;
}

static ABI uint32_t w_resolve(uintptr_t self, const float *adjustment, const unsigned char *hit, const void *rotation) {
    const ResolveFn f = (ResolveFn)original[DAN_SLOT_RESOLVE];
    if (!recording(self)) return f(self, adjustment, hit, rotation);
    if (resolve_depth < RESOLVE_DEPTH) resolves[resolve_depth] = (Resolve){self, 0, BRANCH_NONE, 0, 0, -1.0f, -1.0f};
    ++resolve_depth;
    const V3 before = location(self);
    const uint32_t result = f(self, adjustment, hit, rotation);
    const V3 after = location(self);
    const Resolve r = resolve_depth <= RESOLVE_DEPTH ? resolves[resolve_depth - 1] : (Resolve){0};
    --resolve_depth;
    EventRow *e = event_row('R');
    put3(e->v, rdv((uintptr_t)adjustment));
    const V3 start = rdv((uintptr_t)(hit + HIT_START)), end = rdv((uintptr_t)(hit + HIT_END));
    put3(e->v + 3, (V3){end.x - start.x, end.y - start.y, end.z - start.z});
    put3(e->v + 6, before);
    put3(e->v + 9, after);
    e->v[12] = rdf((uintptr_t)(hit + HIT_DEPTH));
    e->v[13] = r.iv_len;
    e->v[14] = r.iv_before;
    e->branch = r.branch;
    e->nest = (uint8_t)(r.moves > 255 ? 255 : r.moves);
    e->flags = (uint8_t)(((result & 0xff) ? 1 : 0) | (r.flags & DMM_ADJUSTED ? 2 : 0) |
                         (r.flags & DMM_VELOCITY_DIRECTION ? 4 : 0) | (hit[HIT_FLAGS] & 2 ? 8 : 0) |
                         (r.flags & 0x80 ? 16 : 0));
    hit_names(hit, e->name);
    bump(&acc.c.resolves);
    if (result & 0xff) bump(&acc.c.resolved);
    bump(&acc.c.branch[r.branch < BRANCHES ? r.branch : 0]);
    acc.last_branch = r.branch;
    if (dist3(before, after) >= EVENT_MOVED_CM) event("event-resolve-moved");
    return result;
}

static ABI float w_slide(uintptr_t self, const float *delta, float time, const float *normal, unsigned char *hit,
                         uint32_t handle) {
    const SlideFn f = (SlideFn)original[DAN_SLOT_SLIDE];
    if (!recording(self)) return f(self, delta, time, normal, hit, handle);
    ++slide_depth;
    const float result = f(self, delta, time, normal, hit, handle);
    --slide_depth;
    EventRow *e = event_row('L');
    put3(e->v, rdv((uintptr_t)delta));
    e->v[3] = time;
    put3(e->v + 4, rdv((uintptr_t)normal));
    e->v[7] = result;
    put3(e->v + 8, location(self));
    const uint8_t hf = hit ? hit[HIT_FLAGS] : 0;
    e->flags = (uint8_t)(((handle & 0xff) ? 1 : 0) | (hf & 1 ? 8 : 0) | (hf & 2 ? 16 : 0));
    if (hit && (hf & 3)) hit_names(hit, e->name);
    bump(&acc.c.slides);
    return result;
}

static ABI uint32_t w_stepup(uintptr_t self, const float *gravity, const float *delta, const unsigned char *hit,
                             void *out) {
    const StepUpFn f = (StepUpFn)original[DAN_SLOT_STEPUP];
    if (!recording(self)) return f(self, gravity, delta, hit, out);
    const V3 before = location(self);
    ++stepup_depth;
    const uint32_t result = f(self, gravity, delta, hit, out);
    --stepup_depth;
    const V3 after = location(self);
    EventRow *e = event_row('S');
    put3(e->v, rdv((uintptr_t)delta));
    put3(e->v + 3, before);
    put3(e->v + 6, after);
    const V3 impact = rdv((uintptr_t)(hit + HIT_IMPACT_POINT));
    e->v[9] = impact.z;
    put3(e->v + 10, rdv((uintptr_t)(hit + HIT_IMPACT_NORMAL)));
    e->v[13] = after.z - before.z;
    e->v[14] = impact.z - before.z;
    e->flags = (uint8_t)((result & 0xff) ? 1 : 0);
    hit_names(hit, e->name);
    bump(&acc.c.stepups);
    if (result & 0xff) bump(&acc.c.stepups_ok);
    return result;
}

static ABI void w_stuck(uintptr_t self, const unsigned char *hit) {
    ((StuckFn)original[DAN_SLOT_STUCK])(self, hit);
    if (!recording(self)) return;
    EventRow *e = event_row('K');
    put3(e->v, location(self));
    if (hit) {
        put3(e->v + 3, rdv((uintptr_t)(hit + HIT_NORMAL)));
        e->v[6] = rdf((uintptr_t)(hit + HIT_DEPTH));
        e->v[7] = rdf((uintptr_t)(hit + HIT_TIME));
        e->flags = hit[HIT_FLAGS];
        hit_names(hit, e->name);
    }
    bump(&acc.c.stuck);
    event("event-stuck-call");
}

static inline void phys(unsigned slot, unsigned mode, uintptr_t self, float dt, uint32_t iterations) {
    if (recording(self)) bump(&acc.c.iterations[mode]);
    ((PhysFn)original[slot])(self, dt, iterations);
}
static ABI void w_walk(uintptr_t self, float dt, uint32_t iterations) { phys(DAN_SLOT_WALK, 0, self, dt, iterations); }
static ABI void w_fall(uintptr_t self, float dt, uint32_t iterations) { phys(DAN_SLOT_FALL, 1, self, dt, iterations); }
static ABI void w_fly(uintptr_t self, float dt, uint32_t iterations) { phys(DAN_SLOT_FLY, 2, self, dt, iterations); }

/* SetInvoluntaryMove(Impulse, Duration, bForce, ...) exec: context = the movement component; Stack = the Blueprint
 * frame that called it (BP_EntBase.SetInvoluntaryMotion), Stack.PreviousFrame = its caller (who pushed Dan). */
static ABI void w_native(void *context, void *stack, void *result) {
    const uintptr_t self = (uintptr_t)context;
    if (!recording(self)) {
        native_original(context, stack, result);
        return;
    }
    const uint8_t active_before = rd8(self + UOB_ACTIVE);
    const V3 slide_before = rdv(self + UOB_SLIDE);
    native_original(context, stack, result);
    EventRow *e = event_row('I');
    put3(e->v, rdv(self + UOB_PENDING));
    e->v[3] = rdf(self + UOB_DURATION);
    put3(e->v + 4, slide_before);
    e->flags = (uint8_t)((result && *(const uint8_t *)result ? 1 : 0) | (active_before ? 2 : 0) |
                         (rd8(self + UOB_PENDING_FLAG) ? 4 : 0));
    if (stack) {
        const uintptr_t frame = (uintptr_t)stack, node = (uintptr_t)rd64(frame + FRAME_NODE);
        if (node) e->name[0] = rd64(node + OBJ_NAME);
        /* The caller's frame is a stack FFrame above this one (checked before it is read). */
        const uintptr_t previous = (uintptr_t)rd64(frame + FRAME_PREVIOUS);
        if (previous > frame && previous - frame < (1u << 20) && !(previous & 7)) {
            const uintptr_t caller = (uintptr_t)rd64(previous + FRAME_NODE);
            if (caller) {
                e->name[1] = rd64(caller + OBJ_NAME);
                const uintptr_t owner = (uintptr_t)rd64(caller + OBJ_OUTER);
                if (owner) e->name[2] = rd64(owner + OBJ_NAME);
            }
        }
    }
    bump(&acc.c.impulses);
}

void runtime_dan_trace_fallback(uintptr_t component, const float raw[3], const float constrained[3],
                                const float out[3], float speed, float minimum, unsigned flags, int adjust) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || !recording(component)) return;
    const float out_len = len3((V3){out[0], out[1], out[2]});
    const float before_len = len3((V3){constrained[0], constrained[1], constrained[2]});
    Resolve *r = current_resolve(component);
    if (r) {
        r->iv = 1;
        r->branch = BRANCH_IV_ZERO; /* the (iv) move follows unless the move is zero */
        r->flags = (uint8_t)(flags | (adjust ? 0x80 : 0));
        r->iv_len = out_len;
        r->iv_before = before_len;
    }
    EventRow *e = event_row('B');
    memcpy(e->v, raw, 3 * sizeof(float));
    memcpy(e->v + 3, constrained, 3 * sizeof(float));
    memcpy(e->v + 6, out, 3 * sizeof(float));
    e->v[9] = speed;
    e->v[10] = minimum;
    e->v[11] = before_len;
    e->v[12] = out_len;
    e->flags = (uint8_t)(flags | (adjust ? 4 : 0));
    bump(&acc.c.fallbacks);
    if (flags & DMM_ADJUSTED) {
        bump(&acc.c.adjusted);
        if (out_len > acc.c.adjusted_max) acc.c.adjusted_max = out_len;
    }
}

/* Fix D moved Dan (src/runtime_dan_unstick.c, on the game thread right after his tick): a U row, an event dump. */
void runtime_dan_trace_unstick(int stage, const float from[3], const float to[3], int method, int kind, unsigned tested,
                               unsigned occupied) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || !trace_thread) return;
    EventRow *e = event_row('U');
    memcpy(e->v, from, 3 * sizeof(float));
    memcpy(e->v + 3, to, 3 * sizeof(float));
    e->v[6] = dist3((V3){from[0], from[1], from[2]}, (V3){to[0], to[1], to[2]});
    e->v[7] = (float)tested;
    e->v[8] = (float)occupied;
    e->branch = (uint8_t)stage;
    e->flags = (uint8_t)method;
    e->nest = (uint8_t)(kind + 1);
    tick_extra |= F_UNSTUCK;
    event("event-unstick");
}
/* Fix (b) changed one of Dan's moves (src/runtime_dan_min_step.c, inside his tick): an N row. kind DMS_ROW_*: 1 b1's
 * retries after a rejected stock step-up (the stock probe, the retry length that stepped up or 0, the retries made,
 * 1 if one was taken), 2 a stand-off (the game's, the new one in cm, the sweep's length, k), 4 a move from rest
 * (stock, used, moved, |acceleration|). (Kind 8, the debt of 16b1d36, is gone.) */
void runtime_dan_trace_min_step(unsigned kind, float before, float after, float target, float extra) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE) || !trace_thread || !in_tick) return;
    EventRow *e = event_row('N');
    e->branch = (uint8_t)kind;
    e->v[0] = before;
    e->v[1] = after;
    e->v[2] = target;
    e->v[3] = extra;
    e->v[4] = acc.dt;
}
void runtime_dan_trace_test_events(int on) { events_on = on; }

/* ---- the writer thread ---- */
typedef struct { uint64_t fname; char text[64]; } NameSlot;
static NameSlot *name_cache;
static const char *name_text(uint64_t fname) {
    if (!fname) return "";
    NameSlot *s = name_cache ? &name_cache[(fname * 0x9e3779b97f4a7c15ull) >> 52] : NULL;
    if (s && s->fname == fname) return s->text;
    static char local[64];
    char *text = s ? s->text : local;
    if (!gow3_fname_text(fname, text, 64)) snprintf(text, 64, "fname:%" PRIu64, fname);
    for (char *c = text; *c; ++c)
        if (*c == ',' || *c == '\n' || *c == '\r') *c = ' ';
    if (s) s->fname = fname;
    return text;
}
static void put_float(FILE *f, float v) {
    if (v == 0.0f) fputs(",0", f);
    else if (fabsf(v) < 1e6f) fprintf(f, ",%.4f", (double)v);
    else fprintf(f, ",%g", (double)v);
}
static void put_v3(FILE *f, V3 v) {
    put_float(f, v.x);
    put_float(f, v.y);
    put_float(f, v.z);
}
static void make_dirs(char *path) {
    for (char *c = path + 1; *c; ++c) {
        if (*c != '/' && *c != '\\') continue;
        const char saved = *c;
        *c = 0;
#ifdef _WIN32
        _mkdir(path);
#else
        mkdir(path, 0777);
#endif
        *c = saved;
    }
}
static const char *const branch_names[BRANCHES] = {"none", "i", "ii", "iii", "iv", "iv-zero"};
static void write_event(FILE *f, const EventRow *e) {
    fprintf(f, "%c,%u,%u,%u,%u", e->type, e->tick, e->nest, e->branch, e->flags);
    for (unsigned i = 0; i < 15; ++i) put_float(f, e->v[i]);
    fprintf(f, ",%s", name_text(e->name[0]));
    fprintf(f, ",%s", name_text(e->name[1]));
    fprintf(f, ",%s\n", name_text(e->name[2]));
}
static void write_frame(FILE *f, const FrameRow *r) {
    fprintf(f, "F,%u,%" PRIu64, r->tick, r->ns);
    put_float(f, r->dt);
    fprintf(f, ",%u", r->mode);
    put_v3(f, r->loc0);
    put_v3(f, r->loc1);
    put_float(f, r->yaw);
    put_v3(f, r->vel0);
    put_v3(f, r->vel1);
    put_v3(f, r->accel);
    put_v3(f, r->slide);
    put_v3(f, r->pending);
    put_float(f, r->duration);
    fprintf(f, ",%u,%u", r->flags, r->floor_flags);
    put_float(f, r->floor_dist);
    put_v3(f, r->floor_normal);
    fprintf(f, ",%s", name_text(r->floor_actor));
    fprintf(f, ",%s", name_text(r->floor_class));
    const Counts *c = &r->c;
    fprintf(f, ",%u,%u,%u,%u,%u", c->moves, c->start_pen, c->blocked, c->resolves, c->resolved);
    for (unsigned b = 0; b < BRANCHES; ++b) fprintf(f, ",%u", c->branch[b]);
    fprintf(f, ",%s,%u,%u,%u,%u,%u,%u,%u,%u,%u,%u", branch_names[r->last_branch < BRANCHES ? r->last_branch : 0],
            c->stepups, c->stepups_ok, c->stuck, c->slides, c->impulses, c->iterations[0], c->iterations[1],
            c->iterations[2], c->fallbacks, c->adjusted);
    put_float(f, c->adjusted_max);
    put_float(f, r->held);
    put_float(f, r->still);
    fprintf(f, ",%u,%u,%u", r->evidence, r->moves_free, r->moves_stuck);
    put_float(f, r->window_time);
    fprintf(f, ",%u\n", r->window_state);
}
static void write_ring(Ring *ring) {
    const uint64_t nf = ring->frames_n < FRAMES ? ring->frames_n : FRAMES;
    uint64_t ne = ring->events_n < EVENTS ? ring->events_n : EVENTS;
    const uint64_t f0 = ring->frames_n - nf;
    uint64_t e0 = ring->events_n - ne, ne_all = ne;
    /* The event ring holds more ticks than the frame ring when Dan is idle: only events of ticks with F rows. */
    if (nf) {
        const uint32_t first_tick = ring->frames[f0 % FRAMES].tick;
        uint64_t older = 0;
        while (older < ne && ring->events[(e0 + older) % EVENTS].tick < first_tick) ++older;
        e0 += older;
        ne -= older;
    }
    char stamp[32];
    const time_t now = time(NULL);
    struct tm local;
#ifdef _WIN32
    localtime_s(&local, &now);
#else
    localtime_r(&now, &local);
#endif
    strftime(stamp, sizeof(stamp), "%Y%m%d-%H%M%S", &local);
    char path[4200];
    snprintf(path, sizeof(path), "%s/%s-%u.csv", dump_dir, stamp, ring->dump);
    make_dirs(path);
    FILE *f = fopen(path, "w");
    if (!f) {
        printf("Dan trace: dump %u (%s) not written: %s (%s)\n", ring->dump, ring->reason, path, strerror(errno));
        fflush(stdout);
        return;
    }
    setvbuf(f, NULL, _IOFBF, 1 << 20);
    fprintf(f, "# dan-trace v2 build=%s reason=%s tick=%u dump=%u frames=%" PRIu64 " events=%" PRIu64
               " events_older_dropped=%" PRIu64 " fix_b_calls=%" PRIu64 " fix_b_lengthened=%" PRIu64
               " busy_skips=%u dan_changes=%u event_dumps=%u events_dropped=%u\n",
            build_name, ring->reason, ring->trigger_tick, ring->dump, nf, ne, ne_all - ne,
            runtime_depen_min_move_calls(), runtime_depen_min_move_adjusted(), busy_skips, dan_changes, event_dumps,
            events_dropped);
    fputs("# F,tick,ns,dt,mode,x0,y0,z0,x1,y1,z1,yaw,vx0,vy0,vz0,vx1,vy1,vz1,ax,ay,az,sx,sy,sz,px,py,pz,duration,"
          "flags,floor_flags,floor_dist,fnx,fny,fnz,floor_actor,floor_class,moves,start_pen,blocked,resolves,"
          "resolved,b_none,b_i,b_ii,b_iii,b_iv,b_iv_zero,last_branch,stepups,stepups_ok,stuck,slides,impulses,"
          "walk_it,fall_it,fly_it,fallbacks,lengthened,lengthened_max,held,still,evidence,moves_free,moves_stuck,"
          "window_time,window_state\n", f);
    fputs("# <type>,tick,nest,branch,flags,v0..v14,name0,name1,name2 (research/tools/dan_trace.py names the v "
          "columns per type: M move, R resolve, P penetration adjustment, S step-up, K stuck, L slide, "
          "I SetInvoluntaryMove, B fallback (iv), W landed with no walkable floor, J moved outside the movement "
          "component, U fix D unstick, N fix (b) minimum step)\n", f);
    uint64_t ei = 0;
    for (uint64_t i = 0; i < nf; ++i) {
        const FrameRow *r = &ring->frames[(f0 + i) % FRAMES];
        for (; ei < ne && ring->events[(e0 + ei) % EVENTS].tick <= r->tick; ++ei)
            write_event(f, &ring->events[(e0 + ei) % EVENTS]);
        write_frame(f, r);
    }
    for (; ei < ne; ++ei) write_event(f, &ring->events[(e0 + ei) % EVENTS]);
    const long size = ftell(f);
    const int failed = ferror(f);
    fclose(f);
    /* The summary: the last 2 s before the trigger. */
    unsigned frames2 = 0, start_pen = 0, resolves = 0, failed_resolves = 0, fallbacks = 0, lengthened = 0, stuck = 0,
             impulses = 0, stepups = 0, last_branch = 0;
    float moved = 0;
    V3 first = {0, 0, 0};
    for (uint64_t i = 0; i < nf; ++i) {
        const FrameRow *r = &ring->frames[(f0 + i) % FRAMES];
        if (r->ns + 2000000000ull < ring->trigger_ns) continue;
        if (!frames2++) first = r->loc0;
        start_pen += r->c.start_pen;
        resolves += r->c.resolves;
        failed_resolves += (unsigned)(r->c.resolves - r->c.resolved);
        fallbacks += r->c.fallbacks;
        lengthened += r->c.adjusted;
        stuck += r->c.stuck;
        impulses += r->c.impulses;
        stepups += r->c.stepups;
        if (r->c.resolves) last_branch = r->last_branch;
        moved = dist3(first, r->loc1);
    }
    snprintf(last_file, sizeof(last_file), "%s", path);
    printf("Dan trace: dump %u (%s)%s %s (%.1f MB): %" PRIu64 " ticks, %" PRIu64 " events; last 2 s: %u ticks, moved %.1f cm, "
           "%u start-penetrating moves, %u resolves (%u failed, last ended in %s), %u (iv) fallbacks (%u lengthened "
           "by fix B), %u step-ups, %u stuck calls, %u impulses; Dan at (%.0f, %.0f, %.0f)\n",
           ring->dump, ring->reason, failed ? " write FAILED" : "", path, size > 0 ? (double)size / 1048576.0 : 0.0, nf, ne, frames2, (double)moved, start_pen,
           resolves, failed_resolves, branch_names[last_branch < BRANCHES ? last_branch : 0], fallbacks, lengthened,
           stepups, stuck, impulses, (double)ring->trigger_loc.x, (double)ring->trigger_loc.y,
           (double)ring->trigger_loc.z);
    fflush(stdout);
}
static void *writer_main(void *unused) {
    (void)unused;
    for (;;) {
        pthread_mutex_lock(&writer_lock);
        Ring *ring = NULL;
        while (!ring) {
            for (unsigned i = 0; i < 2 && !ring; ++i)
                if (__atomic_load_n(&rings[i].state, __ATOMIC_ACQUIRE) == RING_PENDING) ring = &rings[i];
            if (!ring) pthread_cond_wait(&writer_cond, &writer_lock);
        }
        writer_busy = 1;
        pthread_mutex_unlock(&writer_lock);
        write_ring(ring);
        pthread_mutex_lock(&writer_lock);
        ++dumps_written;
        __atomic_store_n(&ring->state, RING_FREE, __ATOMIC_RELEASE);
        writer_busy = 0;
        pthread_cond_broadcast(&writer_cond);
        pthread_mutex_unlock(&writer_lock);
    }
    return NULL;
}

/* ---- start, wrappers, small API ---- */
int runtime_dan_trace_start(const char *user_dir, const char *build, DanWeakGet weak_function, const char *dir) {
    if (__atomic_load_n(&active, __ATOMIC_ACQUIRE)) return 1;
    for (unsigned i = 0; i < 2; ++i) {
        rings[i].frames = calloc(FRAMES, sizeof(FrameRow));
        rings[i].events = calloc(EVENTS, sizeof(EventRow));
        if (!rings[i].frames || !rings[i].events) return 0;
    }
    name_cache = calloc(NAME_CACHE, sizeof(NameSlot));
    rings[0].state = RING_RECORDING;
    rings[1].state = RING_FREE;
    rec = &rings[0];
    weak_get = weak_function;
    build_name = build ? build : "?";
    if (dir) snprintf(dump_dir, sizeof(dump_dir), "%s", dir);
    else snprintf(dump_dir, sizeof(dump_dir), "%s/logs/dan-trace", user_dir ? user_dir : "user");
    start_ns = now_ns();
    dus_init(&decision, 2.0f, 0.0f);
    pthread_t writer;
    if (pthread_create(&writer, NULL, writer_main, NULL)) return 0;
    pthread_detach(writer);
    __atomic_store_n(&active, 1, __ATOMIC_RELEASE);
    return 1;
}
uintptr_t runtime_dan_trace_wrap(unsigned slot, uintptr_t function) {
    static const uintptr_t wrappers[DAN_SLOTS] = {
        (uintptr_t)w_tick, (uintptr_t)w_move, (uintptr_t)w_penadj, (uintptr_t)w_resolve, (uintptr_t)w_slide,
        (uintptr_t)w_stepup, (uintptr_t)w_stuck, (uintptr_t)w_walk, (uintptr_t)w_fall, (uintptr_t)w_fly
    };
    if (slot >= DAN_SLOTS || !function) return 0;
    original[slot] = function;
    return wrappers[slot];
}
uintptr_t runtime_dan_trace_wrapper(unsigned slot) {
    static const uintptr_t wrappers[DAN_SLOTS] = {
        (uintptr_t)w_tick, (uintptr_t)w_move, (uintptr_t)w_penadj, (uintptr_t)w_resolve, (uintptr_t)w_slide,
        (uintptr_t)w_stepup, (uintptr_t)w_stuck, (uintptr_t)w_walk, (uintptr_t)w_fall, (uintptr_t)w_fly
    };
    return slot < DAN_SLOTS && __atomic_load_n(&active, __ATOMIC_ACQUIRE) ? wrappers[slot] : 0;
}
DanExec runtime_dan_trace_wrap_native(DanExec function) {
    if (!function) return NULL;
    native_original = function;
    return w_native;
}
int runtime_dan_trace_active(void) { return __atomic_load_n(&active, __ATOMIC_ACQUIRE); }
int runtime_dan_trace_hotkey(void) {
    if (!__atomic_load_n(&active, __ATOMIC_ACQUIRE)) return 0;
    __atomic_store_n(&hotkey_request, 1, __ATOMIC_RELEASE);
    return 1;
}
void runtime_dan_trace_wait_idle(void) {
    pthread_mutex_lock(&writer_lock);
    for (;;) {
        int pending = writer_busy;
        for (unsigned i = 0; i < 2; ++i) pending |= __atomic_load_n(&rings[i].state, __ATOMIC_ACQUIRE) == RING_PENDING;
        if (!pending) break;
        pthread_cond_wait(&writer_cond, &writer_lock);
    }
    pthread_mutex_unlock(&writer_lock);
}
const char *runtime_dan_trace_dir(void) { return dump_dir; }
unsigned runtime_dan_trace_dumps(void) {
    pthread_mutex_lock(&writer_lock);
    const unsigned n = dumps_written;
    pthread_mutex_unlock(&writer_lock);
    return n;
}
const char *runtime_dan_trace_last_file(void) { return last_file; }
uint64_t runtime_dan_trace_bytes(void) {
    return 2 * ((uint64_t)FRAMES * sizeof(FrameRow) + (uint64_t)EVENTS * sizeof(EventRow));
}
void runtime_dan_trace_test_limits(int off) { limits_off = off; }
#else
typedef int runtime_dan_trace_release_build; /* GOW3_DAN_TRACE is a dev-build tool */
#endif
