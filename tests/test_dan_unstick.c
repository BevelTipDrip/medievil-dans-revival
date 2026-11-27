/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_UNSTICK (fix D; card ue4/dan-unstick): the site table on a synthetic image (each check) and the real
 * 01.00 / 01.02 images (--images <dir>); the stuck decision (src/dan_unstick_logic.h) on synthetic histories at 237
 * and 60 FPS (wall pushes, a corner, sliding along a wall, the stage 1 / stage 2 states of the 2026-11-26 dumps, the
 * cool-down); the free-spot search on synthetic occupancy functions; the wrappers on simulated components (Dan found
 * by his owner's class, an NPC forwarded untouched, an unstick through the game's OverlapTest / MoveComponentImpl /
 * SetMovementMode stand-ins, LastSafeLocation found by its property). ninja -C out/gpu dan-unstick-test (and
 * out/gpu-release); dan-unstick-test [--images <dir>]. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "dan_unstick_hook.h"
#include "dan_unstick_logic.h"
#include "runtime_dan_unstick.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
#define TABI __attribute__((sysv_abi))

/* FName texts (the runtime's from gow3_levels.cpp). */
enum { N_DAN_CLASS = 2001, N_NPC_CLASS, N_LAST_SAFE, N_OTHER_PROP };
int gow3_fname_equals(uint64_t fname, const char *text) {
    static const char *const texts[] = {"BP_df_character_C", "BP_Zombie_C", "LastSafeLocation", "SafeStartLocation"};
    return fname >= 2001 && fname <= 2004 && !strcmp(texts[fname - 2001], text);
}
#if GOW3_DEV_TOOLS
/* The dev build's trace hook (not linked here). */
static unsigned trace_rows;
void runtime_dan_trace_unstick(int stage, const float from[3], const float to[3], int method, int kind, unsigned tested,
                               unsigned occupied) {
    (void)stage; (void)from; (void)to; (void)method; (void)kind; (void)tested; (void)occupied;
    ++trace_rows;
}
#endif

/* ---- the site table ---- */
static void put_sites(unsigned char *image, const MedievilDusSites *s) {
    const uint64_t slots[4][2] = {{MEDIEVIL_DUS_SLOT_TICK, s->tick}, {MEDIEVIL_DUS_SLOT_MOVE, s->move},
                                  {MEDIEVIL_DUS_SLOT_OVERLAP, s->overlap_test}, {MEDIEVIL_DUS_SLOT_SET_MODE, s->set_mode}};
    for (unsigned i = 0; i < 4; ++i) memcpy(image + s->vtable + slots[i][0], &slots[i][1], 8);
    memcpy(image + s->tick, medievil_dus_head_tick, sizeof(medievil_dus_head_tick));
    memcpy(image + s->move, medievil_dus_head_move, sizeof(medievil_dus_head_move));
    memcpy(image + s->overlap_test, medievil_dus_head_overlap, sizeof(medievil_dus_head_overlap));
    memcpy(image + s->set_mode, medievil_dus_head_set_mode, sizeof(medievil_dus_head_set_mode));
    memcpy(image + s->move_component, medievil_dus_head_move_component, sizeof(medievil_dus_head_move_component));
    memcpy(image + s->resolve + MEDIEVIL_DUS_RESOLVE_A, medievil_dus_resolve_a, sizeof(medievil_dus_resolve_a));
    memcpy(image + s->resolve + MEDIEVIL_DUS_RESOLVE_B, medievil_dus_resolve_b, sizeof(medievil_dus_resolve_b));
    memcpy(image + s->move + MEDIEVIL_DUS_MOVE_FALLBACK, medievil_dus_move_fallback, sizeof(medievil_dus_move_fallback));
}
static void synthetic_sites(void) {
    const uint64_t size = 0x5000000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    int reasons[MEDIEVIL_DUS_BUILDS];
    CHECK(medievil_dus_find(image, size, 0, 0, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DUS_SLOT_DIFFERS);
    const MedievilDusSites *s = &medievil_dus_builds[1];
    put_sites(image, s);
    CHECK(medievil_dus_find(image, size, 0, 0, 0, reasons) == s && reasons[1] == MEDIEVIL_DUS_MATCH &&
          reasons[0] != MEDIEVIL_DUS_MATCH);
    CHECK(medievil_dus_find(image, size, 0x400000, 0, 0, reasons) == NULL); /* slots hold base + offset */
    CHECK(medievil_dus_find(image, 0x1000000, 0, 0, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DUS_OUTSIDE);
    /* The trace's wrappers in +0x320 / +0x470: accepted only when passed. */
    const uint64_t trace_tick = 0x7ff612340000ull, trace_move = 0x7ff612340100ull;
    memcpy(image + s->vtable + MEDIEVIL_DUS_SLOT_TICK, &trace_tick, 8);
    memcpy(image + s->vtable + MEDIEVIL_DUS_SLOT_MOVE, &trace_move, 8);
    CHECK(medievil_dus_find(image, size, 0, 0, 0, reasons) == NULL && reasons[1] == MEDIEVIL_DUS_SLOT_DIFFERS);
    CHECK(medievil_dus_find(image, size, 0, trace_tick, trace_move, reasons) == s);
    CHECK(medievil_dus_find(image, size, 0, trace_move, trace_tick, reasons) == NULL);
    put_sites(image, s);
    /* Each check fails on a one-byte change. */
    const uint32_t bytes[] = {s->tick + 5, s->move + 16, s->overlap_test + 16, s->set_mode + 24, s->move_component + 16,
                              s->resolve + MEDIEVIL_DUS_RESOLVE_A + 3, s->resolve + MEDIEVIL_DUS_RESOLVE_B + 12,
                              s->move + MEDIEVIL_DUS_MOVE_FALLBACK + 60, s->vtable + MEDIEVIL_DUS_SLOT_OVERLAP,
                              s->vtable + MEDIEVIL_DUS_SLOT_SET_MODE + 1};
    const int expect[] = {MEDIEVIL_DUS_FUNCTION_DIFFERS, MEDIEVIL_DUS_FUNCTION_DIFFERS, MEDIEVIL_DUS_FUNCTION_DIFFERS,
                          MEDIEVIL_DUS_FUNCTION_DIFFERS, MEDIEVIL_DUS_FUNCTION_DIFFERS, MEDIEVIL_DUS_RESOLVE_DIFFERS,
                          MEDIEVIL_DUS_RESOLVE_DIFFERS, MEDIEVIL_DUS_FALLBACK_DIFFERS, MEDIEVIL_DUS_SLOT_DIFFERS,
                          MEDIEVIL_DUS_SLOT_DIFFERS};
    for (unsigned i = 0; i < sizeof(bytes) / sizeof(bytes[0]); ++i) {
        image[bytes[i]] ^= 0x10;
        CHECK(medievil_dus_find(image, size, 0, 0, 0, reasons) == NULL && reasons[1] == expect[i]);
        image[bytes[i]] ^= 0x10;
    }
    CHECK(medievil_dus_find(image, size, 0, 0, 0, NULL) == s);
    free(image);
}
static unsigned char *read_file(const char *path, uint64_t *size) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    _fseeki64(f, 0, SEEK_END);
    *size = (uint64_t)_ftelli64(f);
    _fseeki64(f, 0, SEEK_SET);
    unsigned char *data = malloc(*size);
    if (data && fread(data, 1, *size, f) != *size) { free(data); data = NULL; }
    fclose(f);
    return data;
}
static void real_images(const char *dir) {
    const char *tags[2] = {"0100", "0102"};
    for (unsigned b = 0; b < 2; ++b) {
        char path[1024];
        snprintf(path, sizeof(path), "%s/image_%s.bin", dir, tags[b]);
        uint64_t size = 0;
        unsigned char *image = read_file(path, &size);
        CHECK(image != NULL);
        if (!image) continue;
        int reasons[MEDIEVIL_DUS_BUILDS];
        const MedievilDusSites *s = medievil_dus_find(image, size, 0, 0, 0, reasons);
        CHECK(s == &medievil_dus_builds[b]);
        CHECK(reasons[1 - b] != MEDIEVIL_DUS_MATCH);
        /* The engine's MoveComponentImpl is the +0x470 slot of many component vtables (54 in each build). */
        unsigned vtables = 0;
        const uint64_t want = s ? s->move_component : 0;
        for (uint64_t at = 0x4e00000; s && at + 8 <= size && at < 0x5200000; at += 8) {
            uint64_t v;
            memcpy(&v, image + at, 8);
            vtables += v == want;
        }
        CHECK(vtables >= 40);
        printf("image_%s.bin: %s (vtable 0x%x; OverlapTest 0x%x, SetMovementMode 0x%x, MoveComponentImpl 0x%x in %u "
               "component vtables; other build: %s)\n", tags[b], s ? s->build : "no match", s ? s->vtable : 0,
               s ? s->overlap_test : 0, s ? s->set_mode : 0, want ? (unsigned)want : 0, vtables,
               medievil_dus_reasons[reasons[1 - b]]);
        free(image);
    }
}

/* ---- the decision on synthetic histories ---- */
typedef struct {
    float fps;
    int mode, held, floor_walkable;
    float floor_dist;
    DusVec loc;
} Sim;
static void add_move(DusState *s, DusVec delta, float moved, int start_pen, float time, DusVec normal) {
    const DusMove m = {delta, moved, 1, 1, 1, start_pen, time, normal};
    dus_note_move(s, &m);
}
/* Ticks until the first fire with any of `bits` (or 0 after `limit` ticks). kind: the move pattern per tick. */
enum { P_FREE_SLIDE, P_HEAD_ON, P_CORNER, P_STAGE1_PEN, P_PIPE_UP, P_NO_FLOOR, P_SLIDE_SAME_SURFACE, P_NO_FLOOR_INTO,
       P_NONE };
static void pattern(DusState *s, int kind, float dt) {
    const DusVec wall = {-1, 0, 0}, wall2 = {0, -1, 0};
    const float step = 812.0f * dt;
    switch (kind) {
    case P_FREE_SLIDE: /* pushing diagonally into a wall: the move is blocked, the slide moves */
        add_move(s, (DusVec){step, step, 0}, 0.0f, 0, 0.0f, wall);
        add_move(s, (DusVec){0, step, 0}, step, 0, 1.0f, (DusVec){0, 0, 0});
        break;
    case P_HEAD_ON: /* straight into a wall (and a 95 cm step-up blocked by the same wall's overhang) */
        add_move(s, (DusVec){0.09f, 0, 0}, 0.0f, 0, 0.0f, wall);
        add_move(s, (DusVec){0, 0, 94.9f}, 0.0f, 0, 0.0f, (DusVec){-0.7f, 0, -0.7f});
        break;
    case P_CORNER: /* into a corner: the slide along one wall is blocked by the other */
        add_move(s, (DusVec){0.09f, 0.09f, 0}, 0.0f, 0, 0.0f, wall);
        add_move(s, (DusVec){0, 0.09f, 0}, 0.0f, 0, 0.0f, wall2);
        break;
    case P_STAGE1_PEN: /* dump 3: every move start-penetrating (depth 0.002), resolves that do not move */
        add_move(s, (DusVec){3.4f, 0, 0}, 0.0f, 1, 0.0f, (DusVec){0.83f, -0.53f, 0.14f});
        add_move(s, (DusVec){2.4f, 0.5f, 0}, 0.0f, 1, 0.0f, (DusVec){0.83f, -0.53f, 0.14f});
        break;
    case P_PIPE_UP: /* dump 2: tiny moves into the pipe, the step-up's up-sweep blocked at t = 0 (normal z 0.11) */
        add_move(s, (DusVec){0, -0.08f, 0}, 0.0f, 0, 0.0f, (DusVec){0.66f, 0.74f, 0.11f});
        add_move(s, (DusVec){0, 0, 94.9f}, 0.0f, 0, 0.0f, (DusVec){0.66f, 0.74f, 0.11f});
        break;
    case P_NO_FLOOR: /* dump 4: walking in mid-air, every move blocked by the pipe, the 1 cm side step too */
        add_move(s, (DusVec){-2.0f, 0.5f, 0}, 0.0f, 0, 0.0f, (DusVec){0.32f, 0.95f, 0.07f});
        add_move(s, (DusVec){0.95f, -0.32f, 0}, 0.0f, 0, 0.0f, (DusVec){0.32f, 0.95f, 0.07f});
        break;
    case P_SLIDE_SAME_SURFACE: /* dump 9: the slide along a wall face blocked at t = 0 by that face */
        add_move(s, (DusVec){0.06f, -0.06f, 0}, 0.0f, 0, 0.0f, (DusVec){-0.93f, -0.35f, -0.12f});
        add_move(s, (DusVec){0.022f, -0.058f, 0}, 0.0f, 0, 0.0f, (DusVec){-0.93f, -0.35f, -0.12f});
        break;
    case P_NO_FLOOR_INTO: /* the T8 run at (68192.5, -8387.4, 989.4): walking 1 m up, every move into a surface */
        add_move(s, (DusVec){-2.0f, 0.5f, 0}, 0.0f, 0, 0.0f, (DusVec){0.32f, 0.95f, 0.07f});
        add_move(s, (DusVec){-1.0f, -0.5f, 0}, 0.0f, 0, 0.0f, (DusVec){0.10f, 0.92f, 0.37f});
        break;
    default:
        break;
    }
}
static unsigned run(int kind, const Sim *sim, unsigned limit, int bits, float still) {
    DusState s;
    dus_init(&s, still, DUS_COOLDOWN_S);
    const float dt = 1.0f / sim->fps;
    for (unsigned i = 1; i <= limit; ++i) {
        pattern(&s, kind, dt);
        DusVec loc = sim->loc;
        if (kind == P_FREE_SLIDE) loc.y += 812.0f * dt * (float)i;
        const DusTick t = {dt, sim->mode, sim->held, 0, loc, sim->floor_walkable, sim->floor_dist};
        if (dus_tick(&s, &t) & bits) return i;
    }
    return 0;
}
static void decision_tests(void) {
    const Sim walk237 = {237, DUS_MODE_WALKING, 1, 1, 2.1f, {68342.4f, -8460.2f, 817.6f}};
    Sim walk60 = walk237;
    walk60.fps = 60;
    Sim stage2 = walk237;
    stage2.held = 0;
    stage2.floor_walkable = 0;
    stage2.floor_dist = 102.4f;
    /* Ordinary blocking: sliding along a wall never fires; a head-on push and a corner are "all blocked" (the trace's
     * rule) but not fix D's (no penetration, every move points into its surface). */
    CHECK(run(P_FREE_SLIDE, &walk237, 1000, DUS_ALL_BLOCKED | DUS_BLOCKED | DUS_NOFLOOR, DUS_STILL_CM) == 0);
    const unsigned head_on_all = run(P_HEAD_ON, &walk237, 1000, DUS_ALL_BLOCKED, 2.0f);
    CHECK(head_on_all >= 118 && head_on_all <= 121);
    CHECK(run(P_HEAD_ON, &walk237, 1000, DUS_BLOCKED | DUS_NOFLOOR, DUS_STILL_CM) == 0);
    CHECK(run(P_CORNER, &walk237, 1000, DUS_BLOCKED | DUS_NOFLOOR, DUS_STILL_CM) == 0);
    /* The stuck states fire after 0.5 s at 237 and 60 FPS. */
    const unsigned stage1 = run(P_STAGE1_PEN, &walk237, 1000, DUS_BLOCKED, DUS_STILL_CM);
    CHECK(stage1 >= 118 && stage1 <= 121);
    const unsigned stage1_60 = run(P_STAGE1_PEN, &walk60, 1000, DUS_BLOCKED, DUS_STILL_CM);
    CHECK(stage1_60 >= 30 && stage1_60 <= 32);
    const unsigned pipe = run(P_PIPE_UP, &walk237, 1000, DUS_BLOCKED, DUS_STILL_CM);
    CHECK(pipe >= 118 && pipe <= 121);
    const unsigned same = run(P_SLIDE_SAME_SURFACE, &walk237, 1000, DUS_BLOCKED, DUS_STILL_CM);
    CHECK(same >= 118 && same <= 121);
    const unsigned nofloor = run(P_NO_FLOOR, &stage2, 1000, DUS_NOFLOOR, DUS_STILL_CM);
    CHECK(nofloor >= 118 && nofloor <= 121);
    /* Stage 2 with the stick pushing into the surfaces (no move pointing out of one): fix D waits (the player frees
     * him by turning the stick); the trace's literal rule still fires; with the stick released fix D fires. */
    Sim pushing = stage2;
    pushing.held = 1;
    CHECK(run(P_NO_FLOOR_INTO, &pushing, 1000, DUS_NOFLOOR | DUS_BLOCKED, DUS_STILL_CM) == 0);
    const unsigned literal = run(P_NO_FLOOR_INTO, &pushing, 1000, DUS_NOFLOOR_ALL, DUS_STILL_CM);
    CHECK(literal >= 118 && literal <= 121);
    const unsigned released2 = run(P_NO_FLOOR_INTO, &stage2, 1000, DUS_NOFLOOR, DUS_STILL_CM);
    CHECK(released2 >= 118 && released2 <= 121);
    const unsigned pushing_out = run(P_NO_FLOOR, &pushing, 1000, DUS_NOFLOOR, DUS_STILL_CM); /* side step: evidence */
    CHECK(pushing_out >= 118 && pushing_out <= 121);
    /* Not without the stick (stage 1), not with a walkable floor near (stage 2), not when no move is made. */
    Sim released = walk237;
    released.held = 0;
    CHECK(run(P_STAGE1_PEN, &released, 1000, DUS_BLOCKED | DUS_NOFLOOR, DUS_STILL_CM) == 0);
    CHECK(run(P_NO_FLOOR, &walk237, 1000, DUS_NOFLOOR, DUS_STILL_CM) == 0);
    CHECK(run(P_NONE, &walk237, 1000, DUS_BLOCKED | DUS_NOFLOOR | DUS_ALL_BLOCKED, DUS_STILL_CM) == 0);
    /* A move that goes through, once in a while, restarts the window (no fire while Dan makes progress). */
    {
        DusState s;
        dus_init(&s, DUS_STILL_CM, DUS_COOLDOWN_S);
        int fired = 0;
        for (unsigned i = 1; i <= 1000; ++i) {
            pattern(&s, P_STAGE1_PEN, 1.0f / 237);
            if (i % 100 == 0) add_move(&s, (DusVec){1, 0, 0}, 1.0f, 0, 1.0f, (DusVec){0, 0, 0});
            const DusTick t = {1.0f / 237, DUS_MODE_WALKING, 1, 0, walk237.loc, 1, 2.1f};
            fired |= dus_tick(&s, &t);
        }
        CHECK(!fired);
    }
    /* Drifting 0.6 cm per 0.1 s: 1.5 cm within 0.25 s restarts the window. */
    {
        DusState s;
        dus_init(&s, DUS_STILL_CM, DUS_COOLDOWN_S);
        int fired = 0;
        for (unsigned i = 1; i <= 1000; ++i) {
            pattern(&s, P_STAGE1_PEN, 1.0f / 237);
            DusVec loc = walk237.loc;
            loc.x += 0.06f * (float)i / 2.37f;
            const DusTick t = {1.0f / 237, DUS_MODE_WALKING, 1, 0, loc, 1, 2.1f};
            fired |= dus_tick(&s, &t) & DUS_BLOCKED;
        }
        CHECK(!fired);
    }
    /* The cool-down: stuck for 5 s with the caller acting on every fire: fires 1 s apart at most. */
    {
        DusState s;
        dus_init(&s, DUS_STILL_CM, DUS_COOLDOWN_S);
        unsigned fires = 0, last = 0, min_gap = 100000;
        for (unsigned i = 1; i <= 5 * 237; ++i) {
            pattern(&s, P_STAGE1_PEN, 1.0f / 237);
            const DusTick t = {1.0f / 237, DUS_MODE_WALKING, 1, 0, walk237.loc, 1, 2.1f};
            if (dus_tick(&s, &t) & DUS_BLOCKED) {
                if (last && i - last < min_gap) min_gap = i - last;
                last = i;
                ++fires;
                dus_fired(&s);
            }
        }
        CHECK(fires == 4 || fires == 5);
        CHECK(min_gap >= 237);
        printf("decision: head-on wall (trace rule only) %u ticks; stage 1 %u ticks at 237 FPS, %u at 60; pipe %u; "
               "slide on the same face %u; stage 2 %u; cool-down: %u fires in 5 s, %u ticks apart at least\n",
               head_on_all, stage1, stage1_60, pipe, same, nofloor, fires, min_gap);
    }
}

/* ---- the free-spot search ---- */
typedef struct { unsigned calls; int wall_x, pipe, fail_after, all, drop; DusVec safe; float min_z; } World;
/* A wall filling x < 0 (a capsule of radius 51 centred at x < 51 overlaps it) and optionally a pipe: a vertical
 * cylinder of radius 10 at (60, 0) (overlap when the centre is within 61 cm horizontally and below z 100). */
static int world_occupied(void *context, DusVec c) {
    World *w = context;
    ++w->calls;
    if (c.z < w->min_z) w->min_z = c.z;
    if (w->fail_after && w->calls > (unsigned)w->fail_after) return -1;
    if (w->all) return !(fabsf(c.x - w->safe.x) < 0.01f && fabsf(c.y - w->safe.y) < 0.01f && fabsf(c.z - w->safe.z) < 0.01f);
    if (w->drop) return c.z > 78.0f || c.z < 2.0f;
    if (w->wall_x && c.x < 51.0f) return 1;
    if (w->pipe && hypotf(c.x - 60.0f, c.y) < 61.0f && c.z < 100.0f) return 1;
    return 0;
}
static void search_tests(void) {
    DusSpot spot;
    const DusVec normal[1] = {{1, 0, 0}};
    World w = {0};
    w.wall_x = 1;
    /* Touching the wall (centre at x 50.5): 1 cm along the normal, 2 cm up. */
    CHECK(dus_find_spot((DusVec){50.5f, 0, 0}, normal, 1, NULL, 0.0f, world_occupied, &w, &spot) == 1);
    CHECK(spot.kind == DUS_SPOT_NORMAL && fabsf(spot.pos.x - 51.5f) < 1e-3f && fabsf(spot.pos.z - 2.0f) < 1e-3f &&
          spot.tested == 1 && spot.occupied == 0);
    /* 3 cm inside: the 1 and 2 cm steps occupied, 4 cm free. */
    w.calls = 0;
    CHECK(dus_find_spot((DusVec){48.0f, 0, 0}, normal, 1, NULL, 0.0f, world_occupied, &w, &spot) == 1);
    CHECK(spot.kind == DUS_SPOT_NORMAL && fabsf(spot.pos.x - 52.0f) < 1e-3f && spot.occupied == 2);
    /* Pinched between the wall and the pipe (centre x 50.5, y -61): the normals' sum points away from both. */
    w.pipe = 1;
    w.calls = 0;
    const DusVec two[2] = {{1, 0, 0}, {0, -1, 0}};
    CHECK(dus_find_spot((DusVec){50.5f, -60.5f, 0}, two, 2, NULL, 0.0f, world_occupied, &w, &spot) == 1);
    CHECK(spot.pos.x >= 51.0f && hypotf(spot.pos.x - 60.0f, spot.pos.y) >= 61.0f && spot.distance <= 61.0f);
    printf("search: pinched between wall and pipe -> %s, %.1f cm (%u tested, %u occupied)\n",
           dus_spot_names[spot.kind], (double)spot.distance, spot.tested, spot.occupied);
    /* A repeat: candidates closer than 8 cm skipped (touching the wall: the 8 cm step along the normal). */
    w.calls = 0;
    w.pipe = 0;
    CHECK(dus_find_spot((DusVec){50.5f, 0, 0}, normal, 1, NULL, 8.0f, world_occupied, &w, &spot) == 1);
    CHECK(spot.kind == DUS_SPOT_NORMAL && spot.distance >= 8.0f && spot.distance < 9.0f && spot.tested == 1);
    /* No normal: straight up first. */
    w.calls = 0;
    w.pipe = 0;
    CHECK(dus_find_spot((DusVec){100, 0, 0}, NULL, 0, NULL, 0.0f, world_occupied, &w, &spot) == 1 && spot.kind == DUS_SPOT_UP);
    /* Ring offsets into the surfaces are skipped: with the normal (1, 0, 0), no ring spot has x below the origin's
     * by more than half the radius. */
    {
        World all = {0};
        all.all = 1;
        all.safe = (DusVec){1e9f, 0, 0};
        DusSpot none;
        CHECK(dus_find_spot((DusVec){0, 0, 0}, normal, 1, NULL, 0.0f, world_occupied, &all, &none) == 0);
        CHECK(none.tested == all.calls && none.occupied == none.tested);
        CHECK(none.tested < DUS_MAX_TESTS);
        printf("search: everything occupied: %u candidates tested (of %u without the skipped directions)\n",
               none.tested, (unsigned)DUS_MAX_TESTS - 1);
        /* LastSafeLocation last. */
        all.calls = 0;
        all.safe = (DusVec){500, 500, 50};
        CHECK(dus_find_spot((DusVec){0, 0, 0}, normal, 1, &all.safe, 0.0f, world_occupied, &all, &none) == 1);
        CHECK(none.kind == DUS_SPOT_LAST_SAFE && none.tested == all.calls);
        /* A failing query stops the search. */
        World broken = {0};
        broken.wall_x = 1;
        broken.fail_after = 3;
        CHECK(dus_find_spot((DusVec){0, 0, 0}, normal, 1, NULL, 0.0f, world_occupied, &broken, &none) == -1 && broken.calls == 4);
    }
    /* Path down: free below a spot away from everything, not next to the pipe's base. */
    w.calls = 0;
    w.pipe = 1;
    CHECK(dus_path_down((DusVec){300, 0, 50}, world_occupied, &w, NULL) == 1);
    CHECK(dus_path_down((DusVec){60, -60, 101}, world_occupied, &w, NULL) == 0);
    /* Stage 2's downward search on a synthetic 1 m drop: Dan 100 cm up, pinched for 22 cm below him (z > 78), the
     * floor 102.4 cm below (centres below z 2 occupied). Room right below: none; straight down: 25 cm is free. */
    {
        World drop = {0};
        drop.drop = 1;
        const DusVec up_there = {300, 0, 100};
        CHECK(dus_path_down(up_there, world_occupied, &drop, NULL) == 0);
        DusSpot down;
        CHECK(dus_find_down(up_there, 102.4f, world_occupied, &drop, &down) == 1);
        CHECK(down.kind == DUS_SPOT_DOWN && fabsf(down.distance - 25.0f) < 1e-3f && down.tested == 2 &&
              down.occupied == 1 && down.pos.x == 300.0f && down.pos.y == 0.0f);
        printf("search: 1 m drop, pinched 22 cm below: %s %.1f cm (%u tested, %u occupied)\n",
               dus_spot_names[down.kind], (double)down.distance, down.tested, down.occupied);
        /* Everything occupied: no spot (the safety); never further than 2 cm above the floor (floor 30 cm below:
         * 15, 25, 28 cm); no floor distance: nothing tested. */
        World all = {0};
        all.all = 1;
        all.safe = (DusVec){1e9f, 0, 0};
        all.min_z = 1e9f;
        CHECK(dus_find_down(up_there, 30.0f, world_occupied, &all, &down) == 0 && down.tested == 3 &&
              fabsf(all.min_z - 72.0f) < 1e-3f);
        CHECK(dus_find_down(up_there, 102.4f, world_occupied, &all, &down) == 0 && down.tested == 6 && down.occupied == 6);
        CHECK(dus_find_down(up_there, 0.0f, world_occupied, &all, &down) == 0 && down.tested == 0);
        CHECK(dus_find_down(up_there, NAN, world_occupied, &all, &down) == 0 && down.tested == 0);
    }
}

/* ---- the wrappers on simulated components ---- */
typedef struct { _Alignas(16) unsigned char b[0x1000]; } Obj;
static Obj dan, npc, dan_owner, npc_owner, dan_class, npc_class, capsule, npc_capsule, prim_vt_holder;
static Obj prop_other, prop_safe;
static uintptr_t cmc_vtable[0x600 / 8 + 1], comp_vtable[0x800 / 8 + 1];
typedef struct { int32_t type; float a, b, c; } Shape;
static void put64(Obj *o, unsigned at, uint64_t v) { memcpy(o->b + at, &v, 8); }
static void putv(Obj *o, unsigned at, float x, float y, float z) {
    const float v[3] = {x, y, z};
    memcpy(o->b + at, v, sizeof(v));
}
static DusVec getv(const Obj *o, unsigned at) {
    DusVec v;
    memcpy(&v, o->b + at, sizeof(v));
    return v;
}
/* The world for the stand-ins: free unless the centre is within 0.5 cm of the stuck spot or below z = 0 ... */
static DusVec stuck_spot;
static unsigned overlap_calls, mode_calls, comp_moves, last_mode, overlap_bad_args;
static int below_free = 1;
static TABI uint32_t f_overlap(uintptr_t cmc, const float *loc, const float *quat, uint32_t channel, const Shape *shape,
                               uintptr_t ignore) {
    ++overlap_calls;
    if (cmc != (uintptr_t)&dan || channel != 2 || shape->type != 3 || fabsf(shape->a - 51.0f) > 1e-4f ||
        ignore != (uintptr_t)&dan_owner || fabsf(quat[3] - 1.0f) > 1e-6f || ((uintptr_t)quat & 15))
        ++overlap_bad_args;
    const DusVec c = {loc[0], loc[1], loc[2]};
    if (c.z < stuck_spot.z - 1.0f) return below_free ? 0 : 1;
    return dus_dist(c, stuck_spot) < 1.5f; /* the stuck spot and 1 cm around it are occupied */
}
static TABI void f_set_mode(uintptr_t cmc, uint32_t mode, uint32_t custom) {
    (void)custom;
    ++mode_calls;
    last_mode = mode;
    ((unsigned char *)cmc)[0x1a8] = (unsigned char)mode;
}
static TABI uint32_t f_comp_move(uintptr_t comp, const float *delta, const float *quat, uint32_t sweep, void *hit,
                                 uint32_t flags, uint32_t teleport) {
    (void)quat; (void)flags;
    ++comp_moves;
    if ((sweep & 0xff) || hit || (teleport & 0xff) != 1) return 0;
    float loc[3];
    memcpy(loc, (unsigned char *)comp + 0x190, 12);
    for (int i = 0; i < 3; ++i) loc[i] += delta[i];
    memcpy((unsigned char *)comp + 0x190, loc, 12);
    return 1;
}
static TABI uint32_t f_channel(uintptr_t prim) { (void)prim; return 2; }
static TABI Shape f_shape(uintptr_t prim, float inflation) { (void)prim; return (Shape){3, 50.0f + inflation, 96.0f + inflation, 0}; }
/* Original slots: the tick runs a stuck walking frame (or a moving one), the move never moves Dan. */
static int scenario; /* 0 stuck start-penetrating, 1 walking in mid-air with no floor, 2 walking free */
static unsigned tick_calls, move_calls;
static TABI uint32_t o_move(uintptr_t self, const float *delta, const void *rot, uint32_t sweep, unsigned char *hit,
                            uint32_t teleport) {
    (void)rot; (void)teleport;
    ++move_calls;
    if (scenario == 2) {
        float loc[3];
        Obj *cap = (Obj *)(uintptr_t)*(uint64_t *)((unsigned char *)self + 0xf0);
        memcpy(loc, cap->b + 0x190, 12);
        for (int i = 0; i < 3; ++i) loc[i] += delta[i];
        memcpy(cap->b + 0x190, loc, 12);
        if (hit) memset(hit, 0, 0x88);
        return 1;
    }
    if (hit) {
        memset(hit, 0, 0x88);
        hit[0] = scenario == 0 ? 3 : 1;
        const float normal[3] = {0.32f, 0.95f, 0.07f};
        memcpy(hit + 0x28, normal, 12);
    }
    (void)sweep;
    return 1;
}
typedef TABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef TABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
static uintptr_t w[DUS_WRAPS];
static TABI void o_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    (void)a; (void)b;
    ++tick_calls;
    const float delta[3] = {812.0f * dt, 0, 0}, rot[4] = {0, 0, 0, 1};
    unsigned char hit[0x88];
    ((MoveFn)w[DUS_WRAP_MOVE])(self, delta, rot, 1, hit, 0);
    const float side[3] = {0.95f, -0.32f, 0};
    ((MoveFn)w[DUS_WRAP_MOVE])(self, side, rot, 1, hit, 0);
    if (scenario == 1) ((unsigned char *)self)[0x1a8] = 1; /* PhysFalling's Hit.Time == 0 landing: walking again */
}
static void setup(void) {
    cmc_vtable[0x468 / 8] = (uintptr_t)f_overlap;
    cmc_vtable[0x588 / 8] = (uintptr_t)f_set_mode;
    comp_vtable[0x470 / 8] = (uintptr_t)f_comp_move;
    comp_vtable[0x4d0 / 8] = (uintptr_t)f_channel;
    comp_vtable[0x708 / 8] = (uintptr_t)f_shape;
    (void)prim_vt_holder;
    put64(&dan, 0, (uintptr_t)cmc_vtable);
    put64(&dan, 0xf0, (uintptr_t)&capsule);
    put64(&dan, 0xf8, (uintptr_t)&capsule);
    put64(&dan, 0x188, (uintptr_t)&dan_owner);
    put64(&capsule, 0, (uintptr_t)comp_vtable);
    put64(&capsule, 0xe0, (uintptr_t)&dan_owner);
    const float quat[4] = {0, 0, 0, 1};
    memcpy(capsule.b + 0x180, quat, sizeof(quat));
    put64(&dan_owner, 0x10, (uintptr_t)&dan_class);
    put64(&dan_class, 0x18, N_DAN_CLASS);
    /* The class's properties: SafeStartLocation, then LastSafeLocation (ElementSize 12, Offset_Internal 0x9d0). */
    put64(&dan_class, 0x38, (uintptr_t)&prop_other);
    put64(&prop_other, 0x18, N_OTHER_PROP);
    put64(&prop_other, 0x28, (uintptr_t)&prop_safe);
    put64(&prop_safe, 0x18, N_LAST_SAFE);
    const uint32_t twelve = 12, offset = 0x9d0;
    memcpy(prop_safe.b + 0x34, &twelve, 4);
    memcpy(prop_safe.b + 0x44, &offset, 4);
    put64(&npc, 0, (uintptr_t)cmc_vtable);
    put64(&npc, 0xf0, (uintptr_t)&npc_capsule);
    put64(&npc, 0x188, (uintptr_t)&npc_owner);
    put64(&npc_owner, 0x10, (uintptr_t)&npc_class);
    put64(&npc_class, 0x18, N_NPC_CLASS);
}
static void place_dan(float x, float y, float z) {
    putv(&capsule, 0x190, x, y, z);
    stuck_spot = (DusVec){x, y, z};
}
static void wrapper_tests(void) {
    setup();
    CHECK(!runtime_dan_unstick_active());
    const DanUnstickGame game = {"01.02", (uintptr_t)f_comp_move};
    CHECK(runtime_dan_unstick_start(&game) && runtime_dan_unstick_active());
    w[DUS_WRAP_TICK] = runtime_dan_unstick_wrap(DUS_WRAP_TICK, (uintptr_t)o_tick);
    w[DUS_WRAP_MOVE] = runtime_dan_unstick_wrap(DUS_WRAP_MOVE, (uintptr_t)o_move);
    CHECK(w[0] && w[1] && w[0] != (uintptr_t)o_tick && runtime_dan_unstick_wrap(DUS_WRAPS, (uintptr_t)o_tick) == 0);
    const float dt = 1.0f / 237;
    /* An NPC: forwarded, never acted on. */
    scenario = 0;
    for (int i = 0; i < 400; ++i) ((TickFn)w[0])((uintptr_t)&npc, dt, 0, 0);
    CHECK(tick_calls == 400 && move_calls == 800 && overlap_calls == 0 && runtime_dan_unstick_count() == 0);
    /* Dan, stage 1 at the drain pipe: walking, the stick held, every move start-penetrating. */
    dan.b[0x1a8] = 1;
    putv(&dan, 0x264, -4900.0f, 800.0f, 0);
    putv(&dan, 0x104, 760.0f, 0, 0);
    putv(&dan, 0x780, 120.0f, 0, 0);
    dan.b[0x318] = 0x1b; /* walkable floor */
    const float floor_dist = 2.1f;
    memcpy(dan.b + 0x31c, &floor_dist, 4);
    putv(&dan_owner, 0x9d0, 68100.0f, -8400.0f, 820.0f); /* LastSafeLocation */
    place_dan(68318.9f, -8442.8f, 815.5f);
    unsigned ticks = 0;
    while (runtime_dan_unstick_count() == 0 && ticks < 400) {
        ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
        ++ticks;
    }
    printf("stage 1: unstick after %u ticks (%.3f s): %s\n", ticks, ticks * (double)dt, runtime_dan_unstick_last_line());
    CHECK(runtime_dan_unstick_count() == 1 && ticks >= 118 && ticks <= 121);
    const DusVec after = getv(&capsule, 0x190);
    CHECK(dus_dist(after, stuck_spot) >= 1.5f && dus_dist(after, stuck_spot) < 3.0f); /* the first free normal step */
    CHECK(dus_len(getv(&dan, 0x104)) == 0.0f && dus_len(getv(&dan, 0x780)) == 0.0f);
    CHECK(comp_moves == 1 && mode_calls == 0 && overlap_bad_args == 0);
    CHECK(strstr(runtime_dan_unstick_last_line(), "every move blocked at t = 0") &&
          strstr(runtime_dan_unstick_last_line(), "moved to") &&
          strstr(runtime_dan_unstick_last_line(), "along the blocking normals"));
    /* Stuck again at once at the new spot: the cool-down holds the next unstick to 1 s after the first. */
    place_dan(after.x, after.y, after.z);
    putv(&dan, 0x104, 760.0f, 0, 0);
    unsigned more = 0;
    while (runtime_dan_unstick_count() == 1 && more < 600) {
        ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
        ++more;
    }
    CHECK(runtime_dan_unstick_count() == 2 && more >= 236 && more <= 240);
    CHECK(dus_dist(getv(&capsule, 0x190), after) >= 8.0f && strstr(runtime_dan_unstick_last_line(), "again here: 8 cm"));
    /* Stage 2: walking in mid-air, no stick, no walkable floor 102 cm below. First: falling (free below). */
    scenario = 1;
    putv(&dan, 0x264, 0, 0, 0);
    dan.b[0x318] = 0x81;
    const float far_cm = 102.4f;
    memcpy(dan.b + 0x31c, &far_cm, 4);
    place_dan(68297.8f, -8444.7f, 918.3f);
    const unsigned modes0 = mode_calls, moves0 = comp_moves;
    for (unsigned i = 0; i < 300 && runtime_dan_unstick_count() == 2; ++i) ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
    CHECK(runtime_dan_unstick_count() == 3 && mode_calls == modes0 + 1 && last_mode == 3 && comp_moves == moves0);
    CHECK(strstr(runtime_dan_unstick_last_line(), "no walkable floor") && strstr(runtime_dan_unstick_last_line(), "set falling"));
    printf("stage 2, first: %s\n", runtime_dan_unstick_last_line());
    /* Still there (the landing rule put him back): the second time at the same spot he is moved, then falling. */
    for (unsigned i = 0; i < 400 && runtime_dan_unstick_count() == 3; ++i) ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
    CHECK(runtime_dan_unstick_count() == 4 && comp_moves == moves0 + 1 && mode_calls == modes0 + 2 && last_mode == 3);
    CHECK(strstr(runtime_dan_unstick_last_line(), "moved to") && strstr(runtime_dan_unstick_last_line(), "set falling"));
    printf("stage 2, again: %s\n", runtime_dan_unstick_last_line());
    /* Nothing free anywhere: one line, Dan left in place, no move. */
    {
        scenario = 0;
        dan.b[0x318] = 0x1b;
        memcpy(dan.b + 0x31c, &floor_dist, 4);
        putv(&dan, 0x264, -4900.0f, 800.0f, 0);
        below_free = 0;
        place_dan(0, 0, 0);
        putv(&dan_owner, 0x9d0, 0, 0, 0); /* LastSafeLocation unset */
        /* every candidate within 1.5 cm of the stuck spot is occupied: make the world fully occupied instead */
        stuck_spot = (DusVec){0, 0, 1e9f};
        const unsigned moves1 = comp_moves, fails0 = runtime_dan_unstick_failures();
        /* f_overlap: z below stuck_spot.z - 1 and below_free = 0: occupied */
        for (unsigned i = 0; i < 300 && runtime_dan_unstick_failures() == fails0; ++i)
            ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
        CHECK(runtime_dan_unstick_failures() == fails0 + 1 && comp_moves == moves1);
        CHECK(strstr(runtime_dan_unstick_last_line(), "no free spot"));
        printf("nothing free: %s\n", runtime_dan_unstick_last_line());
        below_free = 1;
    }
    /* Walking free: no unstick. */
    scenario = 2;
    const unsigned count = runtime_dan_unstick_count(), fails = runtime_dan_unstick_failures();
    place_dan(1000, 0, 0);
    for (unsigned i = 0; i < 600; ++i) ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
    CHECK(runtime_dan_unstick_count() == count && runtime_dan_unstick_failures() == fails);
    /* A component whose MoveComponentImpl is not the engine's: not acted on, one line. */
    scenario = 0;
    comp_vtable[0x470 / 8] = (uintptr_t)o_move;
    place_dan(5000, 0, 0);
    for (unsigned i = 0; i < 300; ++i) ((TickFn)w[0])((uintptr_t)&dan, dt, 0, 0);
    CHECK(runtime_dan_unstick_count() == count && strstr(runtime_dan_unstick_last_line(), "MoveComponentImpl differs"));
    comp_vtable[0x470 / 8] = (uintptr_t)f_comp_move;
#if GOW3_DEV_TOOLS
    CHECK(trace_rows >= 5);
#endif
}

int main(int argc, char **argv) {
    const char *images = NULL;
    for (int i = 1; i < argc; ++i)
        if (!strcmp(argv[i], "--images") && i + 1 < argc) images = argv[++i];
    synthetic_sites();
    if (images) real_images(images);
    decision_tests();
    search_tests();
    wrapper_tests();
    if (failures) {
        printf("dan-unstick-test: %d FAILED\n", failures);
        return 1;
    }
    printf("dan-unstick-test: all passed\n");
    return 0;
}
