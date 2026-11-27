/* SPDX-License-Identifier: GPL-2.0-or-later */
#ifndef MEDIEVIL_DAN_UNSTICK_LOGIC_H
#define MEDIEVIL_DAN_UNSTICK_LOGIC_H
/* Dan stuck in level geometry (P19): the decision "Dan is stuck" and the free-spot search, pure (no game memory).
 * Used by fix D (src/runtime_dan_unstick.c, GOW3_DAN_UNSTICK, release and dev builds; card ue4/dan-unstick) and by
 * the dev build's Dan trace triggers (src/runtime_dan_trace.c, card tooling/dan-trace); tests/test_dan_unstick.c
 * runs both on synthetic histories and a synthetic occupancy function. Study: research/docs/study-dan-stuck-p19.md
 * section 9.
 *
 * The two stuck states seen in the 2026-11-26 dumps (Sleeping Village, the drain pipe SV_RainDrain_12 at the
 * farmhouse corner):
 * - stage 1 (DUS_BLOCKED): walking, the stick held, every swept move of Dan blocked at t = 0 or start-penetrating,
 *   for 0.5 s, Dan within 1 cm. The game's depenetration "succeeds" ((i) teleport by MTD, (ii) MTD sweep) but does not
 *   move him: his non-sweep moves are dropped by the game's custom-collider move, the (ii) sweeps are blocked at
 *   t = 0. Guard against an ordinary push into a wall or a corner (every move then points into its surface): the
 *   window also needs a start-penetrating move or a move blocked at t = 0 by a surface it does not point into
 *   (direction . normal >= -0.02: impossible unless Dan is already in contact inside it).
 * - stage 2 (DUS_NOFLOOR): walking with no walkable floor in reach (CurrentFloor not walkable, or more than 10 cm
 *   below), Dan within 1 cm for 0.5 s, every swept move blocked: PhysFalling's two-wall rule "side step blocked at
 *   Hit.Time == 0 -> ProcessLanded" puts him back in walking mode every tick, in mid-air. No stick needed.
 * A move is "free" when the component moved more than 2% of it (+ 0.002 cm): any free move closes the window. Moves
 * shorter than 0.01 cm and non-sweep moves (teleports) count neither way.
 * Fix D's rules need, while the stick is held, at least 5% of the window's stuck moves as evidence (start-penetrating
 * or pointing out of their surface), stage 2 too (2026-11-27, the T8 run: at (68192.5, -8387.4, 989.4) Dan walked
 * 1 m up between the farmhouse, Building_25 and a roof with every move pointing into a surface, 0 of ~520 out of
 * one; turning the stick freed him each time, so that state is left to the player). Every successful stage 1
 * unstick of that run had 30-100% evidence. DUS_ALL_BLOCKED / DUS_NOFLOOR_ALL are the literal rules (the trace). */
#include <math.h>
#include <stdint.h>
#include <string.h>

typedef struct { float x, y, z; } DusVec;

#define DUS_HELD_S 0.5f          /* the stuck state must last this long (game time) */
#define DUS_STILL_CM 1.0f        /* ... with Dan within this distance of where it began (fix D; the trace: 2 cm) */
#define DUS_COOLDOWN_S 1.0f      /* fix D: at most one unstick per second */
#define DUS_MIN_MOVE_CM 0.01f    /* moves shorter than this are neutral */
#define DUS_OUTWARD_DOT -0.02f   /* a blocked move with direction . normal at least this does not point into it */
#define DUS_FLOOR_FAR_CM 10.0f   /* walking with the floor further than this below: no floor in reach */
#define DUS_STICK_MIN 1.0f       /* |Acceleration| above this: the stick is held */
#define DUS_MIN_STUCK_MOVES 10   /* stage 1 needs at least this many stuck moves in the window */
#define DUS_EVIDENCE_SHARE 0.05f /* with the stick held: evidence on at least this share of the stuck moves */

enum { DUS_MOVE_NEUTRAL, DUS_MOVE_FREE, DUS_MOVE_STUCK };
/* dus_tick's result bits. DUS_ALL_BLOCKED: every move blocked for 0.5 s with the stick held (no penetration evidence
 * needed: the trace's literal rule); DUS_BLOCKED: the same with the guard's evidence (fix D's rule); DUS_NOFLOOR:
 * stage 2 (fix D's: with the stick held, the evidence share too); DUS_NOFLOOR_ALL: stage 2 without it (the trace). */
enum { DUS_NONE = 0, DUS_ALL_BLOCKED = 1, DUS_BLOCKED = 2, DUS_NOFLOOR = 4, DUS_NOFLOOR_ALL = 8 };
enum { DUS_MODE_WALKING = 1, DUS_MODE_FALLING = 3 };
enum { DUS_MAX_NORMALS = 4 };

typedef struct {
    DusVec delta;      /* the move asked for */
    float moved;       /* how far the component moved */
    int sweep;
    int has_hit;       /* an FHitResult came back (OutHit not NULL) */
    int blocking, start_pen;
    float time;
    DusVec normal;
} DusMove;

typedef struct {
    float dt;
    int mode;              /* MovementMode at the end of the tick */
    int held;              /* the stick held */
    int paused;            /* the game's involuntary-move pause */
    DusVec location;       /* at the end of the tick */
    int floor_walkable;    /* CurrentFloor.bWalkableFloor */
    float floor_dist;      /* CurrentFloor.FloorDist */
} DusTick;

typedef struct {
    float still_cm, cooldown_s;
    /* this tick's moves */
    unsigned t_free, t_stuck, t_startpen, t_outward;
    DusVec t_normals[DUS_MAX_NORMALS];
    unsigned t_n_normals;
    /* the window */
    int open, a_all, b_all, held_any;
    float time;
    DusVec start;
    unsigned stuck, startpen, outward, ticks;
    DusVec normals[DUS_MAX_NORMALS];
    unsigned n_normals;
    float since_fire;
} DusState;

static inline float dus_len(DusVec v) { return sqrtf(v.x * v.x + v.y * v.y + v.z * v.z); }
static inline float dus_dot(DusVec a, DusVec b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static inline DusVec dus_add(DusVec a, DusVec b) { return (DusVec){a.x + b.x, a.y + b.y, a.z + b.z}; }
static inline DusVec dus_sub(DusVec a, DusVec b) { return (DusVec){a.x - b.x, a.y - b.y, a.z - b.z}; }
static inline DusVec dus_scale(DusVec a, float s) { return (DusVec){a.x * s, a.y * s, a.z * s}; }
static inline float dus_dist(DusVec a, DusVec b) { return dus_len(dus_sub(a, b)); }
static inline int dus_finite(DusVec v) { return isfinite(v.x) && isfinite(v.y) && isfinite(v.z); }

static inline void dus_init(DusState *s, float still_cm, float cooldown_s) {
    memset(s, 0, sizeof(*s));
    s->still_cm = still_cm;
    s->cooldown_s = cooldown_s;
    s->since_fire = cooldown_s;
}
static inline void dus_add_normal(DusVec *list, unsigned *n, DusVec v) {
    const float l = dus_len(v);
    if (!(l > 0.5f) || !isfinite(l)) return;
    v = dus_scale(v, 1.0f / l);
    for (unsigned i = 0; i < *n; ++i)
        if (dus_dot(list[i], v) > 0.995f) return;
    if (*n < DUS_MAX_NORMALS) list[(*n)++] = v;
}
/* A move's class (and its evidence into the tick's counts). */
static inline int dus_note_move(DusState *s, const DusMove *m) {
    const float length = dus_len(m->delta);
    if (!m->sweep || !(length >= DUS_MIN_MOVE_CM) || !isfinite(length)) return DUS_MOVE_NEUTRAL;
    if (m->moved > 0.02f * length + 0.002f) {
        ++s->t_free;
        return DUS_MOVE_FREE;
    }
    ++s->t_stuck;
    if (m->has_hit && m->start_pen) ++s->t_startpen;
    if (m->has_hit && (m->blocking || m->start_pen)) {
        dus_add_normal(s->t_normals, &s->t_n_normals, m->normal);
        if (!m->start_pen && m->blocking && m->time <= 0.01f &&
            dus_dot(m->delta, m->normal) >= DUS_OUTWARD_DOT * length)
            ++s->t_outward;
    }
    return DUS_MOVE_STUCK;
}
/* After Dan's tick: DUS_* bits (0 most ticks). A fire closes the window and starts the cool-down. */
static inline int dus_tick(DusState *s, const DusTick *t) {
    s->since_fire += t->dt > 0 && t->dt < 1.0f ? t->dt : 0.0f;
    const int a_ok = t->held && (t->mode == DUS_MODE_WALKING || t->mode == DUS_MODE_FALLING) && !t->paused;
    const int b_ok = t->mode == DUS_MODE_WALKING && !t->paused &&
                     (!t->floor_walkable || !(t->floor_dist <= DUS_FLOOR_FAR_CM));
    int result = DUS_NONE;
    const int restart = !s->open || s->t_free || !(dus_dist(t->location, s->start) < s->still_cm) || (!a_ok && !b_ok);
    if (restart) {
        s->open = (a_ok || b_ok) && !s->t_free && dus_finite(t->location);
        s->start = t->location;
        s->time = 0;
        s->a_all = a_ok;
        s->b_all = b_ok;
        s->held_any = t->held;
        s->stuck = s->t_stuck;
        s->startpen = s->t_startpen;
        s->outward = s->t_outward;
        s->ticks = 1;
        s->n_normals = 0;
    } else {
        s->time += t->dt > 0 && t->dt < 1.0f ? t->dt : 0.0f;
        s->a_all &= a_ok;
        s->b_all &= b_ok;
        s->held_any |= t->held;
        s->stuck += s->t_stuck;
        s->startpen += s->t_startpen;
        s->outward += s->t_outward;
        ++s->ticks;
    }
    for (unsigned i = 0; s->open && i < s->t_n_normals; ++i) dus_add_normal(s->normals, &s->n_normals, s->t_normals[i]);
    if (s->open && s->time >= DUS_HELD_S && s->since_fire >= s->cooldown_s) {
        const int evidence = (float)(s->startpen + s->outward) >= DUS_EVIDENCE_SHARE * (float)s->stuck &&
                             (s->startpen || s->outward);
        if (s->a_all && s->stuck >= DUS_MIN_STUCK_MOVES) {
            result |= DUS_ALL_BLOCKED;
            if (evidence) result |= DUS_BLOCKED;
        }
        if (s->b_all) {
            result |= DUS_NOFLOOR_ALL;
            if (!s->held_any || evidence) result |= DUS_NOFLOOR;
        }
    }
    s->t_free = s->t_stuck = s->t_startpen = s->t_outward = s->t_n_normals = 0;
    return result;
}
/* The caller acted on a fire (or wants the window closed): restart the window, start the cool-down. */
static inline void dus_fired(DusState *s) {
    s->open = 0;
    s->since_fire = 0;
}

/* ---- the free-spot search ---- */
/* 1: the capsule at `centre` overlaps blocking geometry, 0: free, < 0: the query cannot be made (search stops). */
typedef int (*DusOccupied)(void *ctx, DusVec centre);
enum { DUS_SPOT_NORMAL, DUS_SPOT_NORMAL_UP, DUS_SPOT_UP, DUS_SPOT_RING, DUS_SPOT_LAST_SAFE, DUS_SPOT_DOWN,
       DUS_SPOT_KINDS };
static const char *const dus_spot_names[DUS_SPOT_KINDS] = {
    "along the blocking normals", "along the normals and up", "straight up", "ring", "LastSafeLocation",
    "straight down toward the floor"
};
typedef struct {
    DusVec pos;
    int kind;
    unsigned tested, occupied;
    float distance;
} DusSpot;
#define DUS_LIFT_CM 2.0f        /* horizontal candidates 2 cm up (walking snaps back to the floor) */
#define DUS_RING_AWAY_MIN -0.5f /* ring offsets pointing into the blocking surfaces are skipped */
static const float dus_normal_steps[] = {1, 2, 4, 8, 15, 25, 40, 60};
static const float dus_up_steps[] = {5, 10, 20, 35, 60};
static const float dus_ring_radii[] = {10, 20, 35, 60};
static const float dus_ring_lifts[] = {DUS_LIFT_CM, 20};
enum { DUS_RING_DIRECTIONS = 12, DUS_MAX_TESTS = 8 + 8 + 5 + 4 * 2 * DUS_RING_DIRECTIONS + 1 };

static inline int dus_try(DusOccupied f, void *ctx, DusSpot *out, DusVec origin, DusVec pos, int kind, float min_cm) {
    if (kind != DUS_SPOT_LAST_SAFE && dus_dist(pos, origin) < min_cm) return 0; /* closer than asked: skipped */
    ++out->tested;
    const int r = f(ctx, pos);
    if (r < 0) return -1;
    if (r) {
        ++out->occupied;
        return 0;
    }
    out->pos = pos;
    out->kind = kind;
    out->distance = dus_dist(pos, origin);
    return 1;
}
/* The first free spot in this order: along the sum of the blocking normals (1-60 cm), the same tilted 45 degrees up,
 * straight up (5-60 cm), a ring of 12 directions at 10 / 20 / 35 / 60 cm and 2 / 20 cm up (nearest first; directions
 * pointing into the blocking surfaces skipped), then last_safe (may be NULL). Offsets stay at or below 60 cm: less
 * than the capsule's diameter (100 cm), so a spot cannot lie behind a wall Dan is not already inside. Candidates
 * closer than min_cm are skipped (a repeat at the same place starts further out). Returns 1 with *out filled, 0 if
 * none is free, -1 if a query failed. */
static inline int dus_find_spot(DusVec origin, const DusVec *normals, unsigned n_normals, const DusVec *last_safe,
                                float min_cm, DusOccupied f, void *ctx, DusSpot *out) {
    memset(out, 0, sizeof(*out));
    DusVec away = {0, 0, 0};
    for (unsigned i = 0; i < n_normals; ++i) away = dus_add(away, normals[i]);
    const float away_len = dus_len(away);
    const int have_away = away_len > 0.1f && isfinite(away_len);
    DusVec h = {0, 0, 0};
    int have_h = 0;
    if (have_away) {
        away = dus_scale(away, 1.0f / away_len);
        const float hl = sqrtf(away.x * away.x + away.y * away.y);
        if (hl > 0.2f) {
            h = (DusVec){away.x / hl, away.y / hl, 0};
            have_h = 1;
        }
    }
    int r;
    const DusVec lift = {0, 0, DUS_LIFT_CM};
    if (have_away) {
        for (unsigned i = 0; i < sizeof(dus_normal_steps) / sizeof(dus_normal_steps[0]); ++i)
            if ((r = dus_try(f, ctx, out, origin, dus_add(dus_add(origin, dus_scale(away, dus_normal_steps[i])), lift),
                             DUS_SPOT_NORMAL, min_cm)))
                return r;
        DusVec up = dus_add(away, (DusVec){0, 0, 1});
        up = dus_scale(up, 1.0f / dus_len(up));
        for (unsigned i = 0; i < sizeof(dus_normal_steps) / sizeof(dus_normal_steps[0]); ++i)
            if ((r = dus_try(f, ctx, out, origin, dus_add(origin, dus_scale(up, dus_normal_steps[i])),
                             DUS_SPOT_NORMAL_UP, min_cm)))
                return r;
    }
    for (unsigned i = 0; i < sizeof(dus_up_steps) / sizeof(dus_up_steps[0]); ++i)
        if ((r = dus_try(f, ctx, out, origin, dus_add(origin, (DusVec){0, 0, dus_up_steps[i]}), DUS_SPOT_UP, min_cm))) return r;
    /* The ring: directions ordered by how far they point away from the surfaces (all equal without a normal). */
    unsigned order[DUS_RING_DIRECTIONS];
    float score[DUS_RING_DIRECTIONS];
    DusVec dirs[DUS_RING_DIRECTIONS];
    for (unsigned k = 0; k < DUS_RING_DIRECTIONS; ++k) {
        const float a = (float)k * (6.2831853f / DUS_RING_DIRECTIONS);
        dirs[k] = (DusVec){cosf(a), sinf(a), 0};
        score[k] = have_h ? dus_dot(dirs[k], h) : 0.0f;
        order[k] = k;
    }
    for (unsigned i = 1; i < DUS_RING_DIRECTIONS; ++i)
        for (unsigned j = i; j > 0 && score[order[j]] > score[order[j - 1]]; --j) {
            const unsigned t = order[j];
            order[j] = order[j - 1];
            order[j - 1] = t;
        }
    for (unsigned ri = 0; ri < sizeof(dus_ring_radii) / sizeof(dus_ring_radii[0]); ++ri)
        for (unsigned li = 0; li < sizeof(dus_ring_lifts) / sizeof(dus_ring_lifts[0]); ++li)
            for (unsigned k = 0; k < DUS_RING_DIRECTIONS; ++k) {
                const unsigned d = order[k];
                if (have_h && score[d] < DUS_RING_AWAY_MIN) continue;
                const DusVec pos = dus_add(origin, (DusVec){dirs[d].x * dus_ring_radii[ri], dirs[d].y * dus_ring_radii[ri],
                                                            dus_ring_lifts[li]});
                if ((r = dus_try(f, ctx, out, origin, pos, DUS_SPOT_RING, min_cm))) return r;
            }
    if (last_safe && dus_finite(*last_safe) && dus_len(*last_safe) > 0.0f)
        if ((r = dus_try(f, ctx, out, origin, *last_safe, DUS_SPOT_LAST_SAFE, min_cm))) return r;
    return 0;
}
/* Stage 2's downward search (after dus_path_down found no room right below): straight down, along the floor check's
 * own sweep (FindFloor sweeps straight down and found nothing before the floor at floor_dist), at 15 / 25 / 40 / 60 /
 * 80 / 100 cm and floor_dist - 2 cm, never further than floor_dist - 2 cm (so never into or below the floor); each
 * candidate verified free with the same test. The first free one (nearest first). 1 / 0 / -1; *out as
 * dus_find_spot's. */
static inline int dus_find_down(DusVec origin, float floor_dist, DusOccupied f, void *ctx, DusSpot *out) {
    static const float steps[] = {15, 25, 40, 60, 80, 100};
    memset(out, 0, sizeof(*out));
    if (!(floor_dist > 4.0f) || !isfinite(floor_dist)) return 0;
    const float limit = (floor_dist > 152.0f ? 152.0f : floor_dist) - 2.0f;
    float last = 0.0f;
    int r;
    for (unsigned i = 0; i < sizeof(steps) / sizeof(steps[0]) && steps[i] <= limit; ++i) {
        last = steps[i];
        if ((r = dus_try(f, ctx, out, origin, (DusVec){origin.x, origin.y, origin.z - steps[i]}, DUS_SPOT_DOWN, 0.0f)))
            return r;
    }
    if (limit > last + 1.0f &&
        (r = dus_try(f, ctx, out, origin, (DusVec){origin.x, origin.y, origin.z - limit}, DUS_SPOT_DOWN, 0.0f)))
        return r;
    return 0;
}
/* Stage 2's "fall first": the capsule free 2, 6 and 12 cm straight below (gravity has room). 1 / 0 / -1. */
static inline int dus_path_down(DusVec origin, DusOccupied f, void *ctx, unsigned *tested) {
    static const float steps[] = {2, 6, 12};
    for (unsigned i = 0; i < 3; ++i) {
        if (tested) ++*tested;
        const int r = f(ctx, (DusVec){origin.x, origin.y, origin.z - steps[i]});
        if (r) return r < 0 ? -1 : 0;
    }
    return 1;
}
#endif
