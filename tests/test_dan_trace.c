/* SPDX-License-Identifier: GPL-2.0-or-later */
/* GOW3_DAN_TRACE (card tooling/dan-trace; a dev-build tool): the site table on a synthetic image (each check), the
 * real 01.00 and 01.02 images (--images <dir>), and the wrappers on simulated movement components: Dan found by his
 * owner's class (BP_df_character_C), an NPC component of the same vtable passed through untouched, a wedge
 * simulated tick by tick at 237 FPS (start-penetrating move, a resolve that runs (ii), (iii) and (iv) through the
 * real fix B helper, OnCharacterStuckInGeometry, a step-up, a slide, a SetInvoluntaryMove from a Blueprint frame
 * chain), the automatic dump after 0.5 s held within 2 cm, its 15 s limit, the F7 dump, the CSV rows and the
 * summary; the cost of a wrapper for a component that is not Dan's. ninja -C out/gpu dan-trace-test;
 * dan-trace-test [--images <dir>] [--keep] (leaves the dumps in %TEMP%\dan-trace-test for research/tools/dan_trace.py). */
#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>
#include "depen_min_move_hook.h"
#include "dan_trace_hook.h"
#include "runtime_dan_trace.h"
#include "runtime_depen_min_move.h"

static int failures;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); ++failures; } } while (0)
#define TABI __attribute__((sysv_abi))

/* FName texts (the runtime's from gow3_levels.cpp): numbers below. */
enum { N_DAN_CLASS = 1001, N_NPC_CLASS = 1002, N_DAN = 1003, N_NPC = 1004, N_WALL = 1005, N_WALL_CLASS = 1006,
       N_PIPE = 1007, N_SET_MOTION = 1008, N_UPDATE = 1009, N_GRINDER_CLASS = 1010, N_MESH = 1011 };
static const char *const texts[] = {"BP_df_character_C", "BP_Zombie_C", "BP_df_character_C_0", "BP_Zombie_C_3",
                                    "SV_DoorFrame_02", "StaticMeshActor", "SV_DrainPipe_01", "SetInvoluntaryMotion",
                                    "Update", "BP_GrainGrinder_C", "StaticMeshComponent0"};
static unsigned fname_lookups;
int gow3_fname_text(uint64_t fname, char *out, size_t size) {
    ++fname_lookups;
    if (fname >= 1001 && fname <= 1011) {
        snprintf(out, size, "%s", texts[fname - 1001]);
        return 1;
    }
    return 0;
}

/* ---- the site table ---- */
static void put_sites(unsigned char *image, const MedievilDanTraceSites *s) {
    for (unsigned i = 0; i < DAN_SLOTS; ++i) {
        const uint64_t f = s->function[i];
        memcpy(image + s->vtable + medievil_dan_slot_offsets[i], &f, 8);
        memcpy(image + s->function[i], medievil_dan_heads[i].bytes, medievil_dan_heads[i].length);
    }
    const int32_t rel = (int32_t)((int64_t)s->super_resolve -
                                  ((int64_t)s->function[DAN_SLOT_RESOLVE] + sizeof(medievil_dan_head_resolve) + 4));
    memcpy(image + s->function[DAN_SLOT_RESOLVE] + sizeof(medievil_dan_head_resolve), &rel, 4);
    const uint64_t exec = s->native_exec, text = 0x3c5a57f;
    memcpy(image + s->native_slot, &exec, 8);
    memcpy(image + s->native_slot - 8, &text, 8);
    memcpy(image + text, medievil_dan_native_name, sizeof(medievil_dan_native_name));
    memcpy(image + s->native_exec, medievil_dan_exec_head, sizeof(medievil_dan_exec_head));
    const uint32_t call = s->function[DAN_SLOT_PENADJ] + MEDIEVIL_DAN_WEAK_CALL;
    image[call] = 0xe8;
    const int32_t wrel = (int32_t)((int64_t)s->weak_get - ((int64_t)call + 5));
    memcpy(image + call + 1, &wrel, 4);
    memcpy(image + s->weak_get, medievil_dan_weak_head, sizeof(medievil_dan_weak_head));
}
static void synthetic_sites(void) {
    const uint64_t size = 0x5000000;
    unsigned char *image = calloc(1, size);
    CHECK(image != NULL);
    if (!image) return;
    int reasons[MEDIEVIL_DAN_TRACE_BUILDS];
    unsigned slots[MEDIEVIL_DAN_TRACE_BUILDS];
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL);
    CHECK(reasons[1] == MEDIEVIL_DAN_SLOT_DIFFERS && slots[1] == DAN_SLOT_TICK);
    const MedievilDanTraceSites *s = &medievil_dan_trace_builds[1];
    put_sites(image, s);
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == s && reasons[1] == MEDIEVIL_DAN_MATCH);
    CHECK(medievil_dan_trace_find(image, size, 0x400000, reasons, slots) == NULL && reasons[1] == MEDIEVIL_DAN_SLOT_DIFFERS);
    image[s->function[DAN_SLOT_STEPUP] + 20] ^= 1;               /* sub rsp, 0x421 */
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL &&
          reasons[1] == MEDIEVIL_DAN_FUNCTION_DIFFERS && slots[1] == DAN_SLOT_STEPUP);
    image[s->function[DAN_SLOT_STEPUP] + 20] ^= 1;
    image[s->vtable + 0x838] ^= 0x10;                             /* OnCharacterStuckInGeometry's slot */
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL && slots[1] == DAN_SLOT_STUCK);
    image[s->vtable + 0x838] ^= 0x10;
    image[s->function[DAN_SLOT_RESOLVE] + 10] ^= 1;               /* Super elsewhere */
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL && slots[1] == DAN_SLOT_RESOLVE);
    image[s->function[DAN_SLOT_RESOLVE] + 10] ^= 1;
    image[0x3c5a57f + 3] = 'x';                                   /* another native's name */
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL && reasons[1] == MEDIEVIL_DAN_NATIVE_DIFFERS);
    image[0x3c5a57f + 3] = 'I';
    image[s->weak_get + 6] ^= 1;
    CHECK(medievil_dan_trace_find(image, size, 0, reasons, slots) == NULL && reasons[1] == MEDIEVIL_DAN_WEAK_DIFFERS);
    image[s->weak_get + 6] ^= 1;
    CHECK(medievil_dan_trace_find(image, size, 0, NULL, NULL) == s);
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
        int reasons[MEDIEVIL_DAN_TRACE_BUILDS];
        unsigned slots[MEDIEVIL_DAN_TRACE_BUILDS];
        const MedievilDanTraceSites *s = medievil_dan_trace_find(image, size, 0, reasons, slots);
        CHECK(s == &medievil_dan_trace_builds[b]);
        CHECK(reasons[1 - b] != MEDIEVIL_DAN_MATCH);
        /* Fix B's site in the same image (the trace observes (iv) through it). */
        int dmm[MEDIEVIL_DMM_BUILDS];
        CHECK(medievil_dmm_find(image, size, 0, dmm) == &medievil_dmm_builds[b]);
        printf("image_%s.bin: %s (vtable 0x%x: %u slots, SetInvoluntaryMove exec 0x%x, FWeakObjectPtr::Get 0x%x; "
               "other build: %s at %s)\n", tags[b], s ? s->build : "no match", s ? s->vtable : 0, (unsigned)DAN_SLOTS,
               s ? s->native_exec : 0, s ? s->weak_get : 0, medievil_dan_reasons[reasons[1 - b]],
               slots[1 - b] < DAN_SLOTS ? medievil_dan_slot_names[slots[1 - b]] : "-");
        free(image);
    }
}

/* ---- simulated components ---- */
typedef struct { _Alignas(16) unsigned char b[0x800]; } Obj;
static Obj dan, npc, dan_copy, dan_owner, npc_owner, dan_class_obj, npc_class_obj, capsule, npc_capsule;
static Obj wall_actor, wall_class, wall_component, pipe_actor;
static Obj fn_set_motion, fn_update, grinder_class;
static uintptr_t dan_vtable[0x500 / 8 + 1];
static void put64(Obj *o, unsigned at, uint64_t v) { memcpy(o->b + at, &v, 8); }
static void putv(Obj *o, unsigned at, float x, float y, float z) {
    const float v[3] = {x, y, z};
    memcpy(o->b + at, v, sizeof(v));
}
static TABI DmmVec identity_constrain(uintptr_t component, DmmVec d) { (void)component; return d; }
/* FWeakObjectPtr::Get: weak {index, serial}; index 1 = the wall, 2 = its component, 3 = the pipe. */
static TABI uintptr_t weak_get(const void *weak) {
    int32_t index;
    memcpy(&index, weak, 4);
    return index == 1 ? (uintptr_t)&wall_actor : index == 2 ? (uintptr_t)&wall_component
         : index == 3 ? (uintptr_t)&pipe_actor : 0;
}
static void setup_objects(void) {
    /* Dan's CMC: vtable (ConstrainDirectionToPlane for the fix B helper), UpdatedComponent, CharacterOwner. */
    dan_vtable[0x4d8 / 8] = (uintptr_t)identity_constrain;
    put64(&dan, 0, (uintptr_t)dan_vtable);
    put64(&dan, 0xf0, (uintptr_t)&capsule);
    put64(&dan, 0x188, (uintptr_t)&dan_owner);
    put64(&dan_owner, 0x10, (uintptr_t)&dan_class_obj);
    put64(&dan_owner, 0x18, N_DAN);
    put64(&dan_class_obj, 0x18, N_DAN_CLASS);
    putv(&capsule, 0x190, 53481.0f, 9539.0f, 47.0f);
    const float quat[4] = {0, 0, 0.7071068f, 0.7071068f}; /* yaw 90 */
    memcpy(capsule.b + 0x180, quat, sizeof(quat));
    dan_copy = dan;
    put64(&npc, 0, (uintptr_t)dan_vtable);
    put64(&npc, 0xf0, (uintptr_t)&npc_capsule);
    put64(&npc, 0x188, (uintptr_t)&npc_owner);
    put64(&npc_owner, 0x10, (uintptr_t)&npc_class_obj);
    put64(&npc_owner, 0x18, N_NPC);
    put64(&npc_class_obj, 0x18, N_NPC_CLASS);
    put64(&wall_actor, 0x10, (uintptr_t)&wall_class);
    put64(&wall_actor, 0x18, N_WALL);
    put64(&wall_class, 0x18, N_WALL_CLASS);
    put64(&wall_component, 0x18, N_MESH);
    put64(&wall_component, 0x10, (uintptr_t)&wall_class);
    put64(&pipe_actor, 0x10, (uintptr_t)&wall_class);
    put64(&pipe_actor, 0x18, N_PIPE);
    put64(&fn_set_motion, 0x18, N_SET_MOTION);
    put64(&fn_update, 0x18, N_UPDATE);
    put64(&fn_update, 0x20, (uintptr_t)&grinder_class);
    put64(&grinder_class, 0x18, N_GRINDER_CLASS);
}

/* The wrapped slots (what the vtable would hold) and the fake originals behind them. */
typedef TABI void (*TickFn)(uintptr_t, float, uint64_t, uint64_t);
typedef TABI uint32_t (*MoveFn)(uintptr_t, const float *, const void *, uint32_t, unsigned char *, uint32_t);
typedef struct { float x, y, z; } V3;
typedef TABI V3 (*PenAdjFn)(uintptr_t, const unsigned char *);
typedef TABI uint32_t (*ResolveFn)(uintptr_t, const float *, const unsigned char *, const void *);
typedef TABI float (*SlideFn)(uintptr_t, const float *, float, const float *, unsigned char *, uint32_t);
typedef TABI uint32_t (*StepUpFn)(uintptr_t, const float *, const float *, const unsigned char *, void *);
typedef TABI void (*StuckFn)(uintptr_t, const unsigned char *);
typedef TABI void (*PhysFn)(uintptr_t, float, uint32_t);
static uintptr_t wrapped[DAN_SLOTS];
static DanExec wrapped_native;
static unsigned original_calls[DAN_SLOTS + 1];

/* Simulated state of the wedge: the hit Dan starts each move in (start penetrating the wall), the stick. */
static unsigned char wedge_hit[0x88];
static int stuck_mode = 1;      /* 1: every move start-penetrates and every resolve fails; 2: blocked at t = 0 */
static int walk_idle;           /* PhysWalking makes no move (Dan standing still) */
static float dt_now = 1.0f / 237.0f;
static void make_hit(unsigned char *hit, int start_pen, int32_t actor, int32_t component) {
    memset(hit, 0, 0x88);
    hit[0] = (unsigned char)(start_pen ? 3 : 1);
    const float time = start_pen ? 0.0f : 0.5f;
    memcpy(hit + 8, &time, 4);
    const float normal[3] = {-1, 0, 0}, start[3] = {53481.0f, 9539.0f, 47.0f};
    const float end[3] = {start[0] + 812.0f * dt_now, start[1], start[2]};
    const float depth = 0.6f;
    memcpy(hit + 0x28, normal, sizeof(normal));
    memcpy(hit + 0x34, normal, sizeof(normal));
    memcpy(hit + 0x40, start, sizeof(start));
    memcpy(hit + 0x4c, end, sizeof(end));
    memcpy(hit + 0x58, &depth, 4);
    const int32_t weak_actor[2] = {actor, 1}, weak_component[2] = {component, 1};
    memcpy(hit + 0x68, weak_actor, 8);
    memcpy(hit + 0x70, weak_component, 8);
}
static TABI uint32_t o_move(uintptr_t self, const float *delta, const void *rot, uint32_t sweep, unsigned char *hit,
                            uint32_t teleport) {
    (void)rot; (void)teleport;
    ++original_calls[DAN_SLOT_MOVE];
    Obj *cap = (Obj *)(uintptr_t)*(uint64_t *)((unsigned char *)self + 0xf0);
    if (stuck_mode == 2) {
        if (hit) {
            make_hit(hit, 0, 3, 2);
            const float zero = 0.0f;
            memcpy(hit + 8, &zero, 4); /* blocked at t = 0, not penetrating */
        }
        return 1;
    }
    if (stuck_mode) {
        if (hit) make_hit(hit, 1, 1, 2);
        return 0;
    }
    float loc[3];
    memcpy(loc, cap->b + 0x190, sizeof(loc));
    for (int i = 0; i < 3; ++i) loc[i] += delta[i];
    memcpy(cap->b + 0x190, loc, sizeof(loc));
    if (hit) memset(hit, 0, 0x88);
    (void)sweep;
    return 1;
}
static TABI V3 o_penadj(uintptr_t self, const unsigned char *hit) {
    (void)self; (void)hit;
    ++original_calls[DAN_SLOT_PENADJ];
    return (V3){0.725f, 0, 0};
}
static TABI uint32_t o_resolve(uintptr_t self, const float *adj, const unsigned char *hit, const void *rot) {
    ++original_calls[DAN_SLOT_RESOLVE];
    /* UMovementComponent::ResolvePenetrationImpl's shape when the overlap test finds an overlap: (ii) sweep with a
     * hit, (iii) the combined MTD, (iv) through the fix B helper, then the MTD + move sweep. */
    unsigned char sweep_hit[0x88];
    const MoveFn move = (MoveFn)wrapped[DAN_SLOT_MOVE];
    if (move(self, adj, rot, 1, sweep_hit, 1) & 0xff) return 1;
    const V3 second = ((PenAdjFn)wrapped[DAN_SLOT_PENADJ])(self, sweep_hit);
    const float combined[3] = {adj[0] + second.x, adj[1] + second.y, adj[2] + second.z};
    if (move(self, combined, rot, 1, NULL, 1) & 0xff) return 1;
    float s[3], e[3];
    memcpy(s, hit + 0x40, 12);
    memcpy(e, hit + 0x4c, 12);
    const DmmVec d = runtime_depen_min_move(self, (DmmVec){e[0] - s[0], e[1] - s[1], e[2] - s[2]});
    if (d.x == 0 && d.y == 0 && d.z == 0) return 0;
    const float iv[3] = {adj[0] + d.x, adj[1] + d.y, adj[2] + d.z};
    return move(self, iv, rot, 1, NULL, 1);
}
static TABI float o_slide(uintptr_t self, const float *delta, float time, const float *normal, unsigned char *hit,
                          uint32_t handle) {
    (void)self; (void)delta; (void)normal; (void)hit; (void)handle;
    ++original_calls[DAN_SLOT_SLIDE];
    return time * 0.25f;
}
static TABI uint32_t o_stepup(uintptr_t self, const float *g, const float *delta, const unsigned char *hit, void *out) {
    (void)self; (void)g; (void)delta; (void)hit; (void)out;
    ++original_calls[DAN_SLOT_STEPUP];
    return 0;
}
static TABI void o_stuck(uintptr_t self, const unsigned char *hit) {
    (void)hit;
    ++original_calls[DAN_SLOT_STUCK];
    ((unsigned char *)self)[0x3b3] |= 0x20; /* bJustTeleported */
}
static TABI void o_walk(uintptr_t self, float dt, uint32_t it) {
    (void)dt; (void)it;
    ++original_calls[DAN_SLOT_WALK];
    if (walk_idle) return;
    /* MoveAlongFloor's shape: SafeMove (start penetrating) -> ResolvePenetration -> SlideAlongSurface -> stuck. */
    const float delta[3] = {812.0f * dt_now, 0, 0}, rot[4] = {0, 0, 0, 1};
    unsigned char hit[0x88];
    const MoveFn move = (MoveFn)wrapped[DAN_SLOT_MOVE];
    move(self, delta, rot, 1, hit, 0);
    if (hit[0] & 2) {
        make_hit(wedge_hit, 1, 1, 2);
        const V3 mtd = ((PenAdjFn)wrapped[DAN_SLOT_PENADJ])(self, wedge_hit);
        const float adj[3] = {mtd.x, mtd.y, mtd.z};
        ((ResolveFn)wrapped[DAN_SLOT_RESOLVE])(self, adj, wedge_hit, rot);
        const float normal[3] = {-1, 0, 0};
        ((SlideFn)wrapped[DAN_SLOT_SLIDE])(self, delta, 1.0f, normal, hit, 1);
        ((StuckFn)wrapped[DAN_SLOT_STUCK])(self, wedge_hit);
    } else if (hit[0] & 1) {
        const float grav[3] = {0, 0, -1};
        ((StepUpFn)wrapped[DAN_SLOT_STEPUP])(self, grav, delta, hit, NULL);
    }
}
static TABI void o_fall(uintptr_t self, float dt, uint32_t it) { (void)self; (void)dt; (void)it; ++original_calls[DAN_SLOT_FALL]; }
static TABI void o_fly(uintptr_t self, float dt, uint32_t it) { (void)self; (void)dt; (void)it; ++original_calls[DAN_SLOT_FLY]; }
static int min_step_rows; /* fix (b)'s report from inside the tick (src/runtime_dan_min_step.c): N rows */
static TABI void o_tick(uintptr_t self, float dt, uint64_t a, uint64_t b) {
    (void)a; (void)b;
    ++original_calls[DAN_SLOT_TICK];
    ((PhysFn)wrapped[DAN_SLOT_WALK])(self, dt, 0);
    if (min_step_rows) {
        --min_step_rows;
        runtime_dan_trace_min_step(1, 3.43f, 15.0f, 15.0f, 1.0f);
        runtime_dan_trace_min_step(2, 0.346f, 1.003f, 3.43f, 7.9f);
        runtime_dan_trace_min_step(4, 0.091f, 5.689f, 5.689f, 5120.0f);
    }
}
/* SetInvoluntaryMove's exec: stores the impulse (+0x774), duration (+0x770), pending (+0x74e); result true. */
static TABI void o_native(void *context, void *stack, void *result) {
    (void)stack;
    ++original_calls[DAN_SLOTS];
    Obj *o = context;
    putv(o, 0x774, -285.75f, 0, 0);
    const float duration = 0.0f;
    memcpy(o->b + 0x770, &duration, 4);
    o->b[0x74e] = 1;
    *(unsigned char *)result = 1;
}

static void tick(Obj *cmc) { ((TickFn)wrapped[DAN_SLOT_TICK])((uintptr_t)cmc, dt_now, 0, 0); }
static unsigned count_lines(const char *path, char type) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[4096];
    unsigned n = 0;
    while (fgets(line, sizeof(line), f)) n += line[0] == type && line[1] == ',';
    fclose(f);
    return n;
}
static int file_has(const char *path, const char *text) {
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char line[4096];
    int found = 0;
    while (!found && fgets(line, sizeof(line), f)) found = strstr(line, text) != NULL;
    fclose(f);
    return found;
}

static void trace_tests(const char *dir) {
    setup_objects();
    CHECK(!runtime_dan_trace_active() && !runtime_dan_trace_hotkey());
    CHECK(runtime_dan_trace_start("unused", "01.02", weak_get, dir));
    CHECK(runtime_dan_trace_active());
    runtime_dan_trace_test_events(0); /* the event dumps are tested at the end (new_trigger_tests) */
    static const uintptr_t originals[DAN_SLOTS] = {
        (uintptr_t)o_tick, (uintptr_t)o_move, (uintptr_t)o_penadj, (uintptr_t)o_resolve, (uintptr_t)o_slide,
        (uintptr_t)o_stepup, (uintptr_t)o_stuck, (uintptr_t)o_walk, (uintptr_t)o_fall, (uintptr_t)o_fly
    };
    for (unsigned i = 0; i < DAN_SLOTS; ++i) {
        wrapped[i] = runtime_dan_trace_wrap(i, originals[i]);
        CHECK(wrapped[i] && wrapped[i] != originals[i]);
        CHECK(runtime_dan_trace_wrapper(i) == wrapped[i]);
    }
    CHECK(runtime_dan_trace_wrapper(DAN_SLOTS) == 0);
    CHECK(runtime_dan_trace_wrap(DAN_SLOTS, originals[0]) == 0);
    wrapped_native = runtime_dan_trace_wrap_native(o_native);
    CHECK(wrapped_native != NULL);
    runtime_depen_min_move_start(1); /* fix B on: (iv) lengthened, the trace shows it */

    /* An NPC's component: every call reaches its original, nothing is recorded. */
    memset(original_calls, 0, sizeof(original_calls));
    stuck_mode = 0;
    const unsigned lookups0 = fname_lookups;
    for (int i = 0; i < 5; ++i) tick(&npc);
    CHECK(original_calls[DAN_SLOT_TICK] == 5 && original_calls[DAN_SLOT_WALK] == 5 && original_calls[DAN_SLOT_MOVE] == 5);
    CHECK(fname_lookups == lookups0 + 1); /* the NPC's class text once, then the reject list */

    /* Dan in the wedge at 237 FPS with the stick held: after 0.5 s an automatic dump. */
    putv(&dan, 0x264, 5120.0f, 0, 0);  /* input acceleration */
    putv(&dan, 0x104, 812.0f, 0, 0);   /* velocity (kept while stuck: bJustTeleported) */
    stuck_mode = 1;
    memset(original_calls, 0, sizeof(original_calls));
    const uint64_t adjusted0 = runtime_depen_min_move_adjusted();
    unsigned ticks = 0;
    while (runtime_dan_trace_dumps() == 0 && ticks < 400) {
        tick(&dan);
        tick(&npc); /* interleaved: not traced */
        ++ticks;
        if (ticks == 20) {
            /* A Blueprint push: SetInvoluntaryMotion's frame, called from BP_GrainGrinder_C.Update. */
            unsigned char frames[2][0x100];
            memset(frames, 0, sizeof(frames));
            const uint64_t set_motion = (uintptr_t)&fn_set_motion, update = (uintptr_t)&fn_update;
            memcpy(frames[0] + 0x10, &set_motion, 8);
            memcpy(frames[1] + 0x10, &update, 8);
            const uint64_t previous = (uintptr_t)frames[1];
            memcpy(frames[0] + 0x70, &previous, 8);
            unsigned char result = 0;
            wrapped_native(&dan, frames[0], &result);
            CHECK(result == 1);
            wrapped_native(&npc, frames[0], &result); /* the NPC's: forwarded only */
        }
        if (ticks > 2) runtime_dan_trace_wait_idle(); /* returns at once unless a dump is being written */
    }
    runtime_dan_trace_wait_idle();
    printf("auto dump after %u ticks at 237 FPS (%.3f s): %s\n", ticks, ticks * (double)dt_now, runtime_dan_trace_last_file());
    CHECK(runtime_dan_trace_dumps() == 1);
    CHECK(ticks >= 119 && ticks <= 121); /* 0.5 s / (1/237 s) + the first tick of the window */
    CHECK(original_calls[DAN_SLOTS] == 2);
    CHECK(runtime_depen_min_move_adjusted() > adjusted0);
    char first[4096];
    snprintf(first, sizeof(first), "%s", runtime_dan_trace_last_file());
    CHECK(strstr(first, "-1.csv") != NULL);
    CHECK(file_has(first, "# dan-trace v2 build=01.02 reason=auto-stuck"));
    const unsigned f_rows = count_lines(first, 'F');
    CHECK(f_rows == ticks);                      /* Dan's ticks only */
    CHECK(count_lines(first, 'R') == ticks);     /* one resolve a tick */
    CHECK(count_lines(first, 'B') == ticks);     /* each reached (iv) */
    CHECK(count_lines(first, 'M') == 4 * ticks); /* the move, (ii), (iii), (iv) */
    CHECK(count_lines(first, 'K') == ticks && count_lines(first, 'L') == ticks && count_lines(first, 'P') == 2 * ticks);
    CHECK(count_lines(first, 'I') == 1);
    CHECK(file_has(first, ",SetInvoluntaryMotion,Update,BP_GrainGrinder_C"));
    CHECK(file_has(first, ",SV_DoorFrame_02,StaticMeshActor,StaticMeshComponent0"));
    /* The R rows: 3 moves inside, branch 4 ((iv) reached and swept), flags: fix B lengthened (2) + the hit started
     * penetrating (8) + fix B on (16), failed (no 1). */
    CHECK(file_has(first, "R,1,3,4,26,"));
    /* An F row's counts: 4 moves, 2 start-penetrating and 2 blocked (the ones with a hit result), 1 resolve,
     * 0 resolved, branch iv once, last iv, no step-up, 1 stuck call, 1 slide. */
    CHECK(file_has(first, ",4,2,2,1,0,0,0,0,0,1,0,iv,0,0,1,1,"));

    /* The 15 s limit: still stuck for another 0.6 s: no second automatic dump. */
    for (unsigned i = 0; i < 150; ++i) tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(runtime_dan_trace_dumps() == 1);
    /* F7: the next tick dumps. */
    CHECK(runtime_dan_trace_hotkey());
    tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(runtime_dan_trace_dumps() == 2);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=hotkey"));
    CHECK(count_lines(runtime_dan_trace_last_file(), 'F') == 151); /* the second ring: since the first dump */

    /* Walking free (moves succeed): no evidence, no automatic dump, even with the limit off. */
    runtime_dan_trace_test_limits(1);
    stuck_mode = 0;
    for (unsigned i = 0; i < 300; ++i) tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(runtime_dan_trace_dumps() == 2);
    /* Held still against nothing (moves succeed but Dan stays: zero delta): no evidence either. */
    putv(&dan, 0x104, 0, 0, 0);
    /* Stuck again with the limit off: a dump after another 0.5 s. */
    stuck_mode = 1;
    putv(&dan, 0x104, 812.0f, 0, 0);
    for (unsigned i = 0; i < 125 && runtime_dan_trace_dumps() == 2; ++i) {
        tick(&dan);
        runtime_dan_trace_wait_idle();
    }
    CHECK(runtime_dan_trace_dumps() == 3);
    /* Stick released: the window closes, no dump. */
    putv(&dan, 0x264, 0, 0, 0);
    for (unsigned i = 0; i < 200; ++i) tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(runtime_dan_trace_dumps() == 3);
    putv(&dan, 0x264, 5120.0f, 0, 0);

    /* A second component of Dan's class while his still ticks: forwarded, not traced. */
    memset(original_calls, 0, sizeof(original_calls));
    stuck_mode = 0;
    tick(&dan_copy);
    CHECK(original_calls[DAN_SLOT_TICK] == 1);
    CHECK(runtime_dan_trace_hotkey());
    tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(runtime_dan_trace_dumps() == 4);
    runtime_dan_trace_test_limits(0);

    /* Cost of a wrapper for a component that is not Dan's (hot caches): one compare and the forward. */
    enum { BENCH = 2000000 };
    LARGE_INTEGER f, t0, t1;
    QueryPerformanceFrequency(&f);
    const float delta[3] = {1, 0, 0}, rot[4] = {0, 0, 0, 1};
    unsigned char hit[0x88];
    stuck_mode = 0;
    QueryPerformanceCounter(&t0);
    for (int k = 0; k < BENCH; ++k) o_move((uintptr_t)&npc, delta, rot, 1, hit, 0);
    QueryPerformanceCounter(&t1);
    const double direct = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / BENCH;
    QueryPerformanceCounter(&t0);
    for (int k = 0; k < BENCH; ++k) ((MoveFn)wrapped[DAN_SLOT_MOVE])((uintptr_t)&npc, delta, rot, 1, hit, 0);
    QueryPerformanceCounter(&t1);
    const double through = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / BENCH;
    QueryPerformanceCounter(&t0);
    for (int k = 0; k < BENCH / 10; ++k) tick(&npc);
    QueryPerformanceCounter(&t1);
    const double npc_tick = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / (BENCH / 10);
    QueryPerformanceCounter(&t0);
    for (int k = 0; k < BENCH / 10; ++k) tick(&dan);
    QueryPerformanceCounter(&t1);
    const double dan_tick = (double)(t1.QuadPart - t0.QuadPart) * 1e9 / (double)f.QuadPart / (BENCH / 10);
    printf("cost: NPC move %.2f ns direct, %.2f ns through the wrapper; NPC tick (tick + walk + move wrappers) "
           "%.2f ns; Dan's tick recorded (F row + M row) %.2f ns\n", direct, through, npc_tick, dan_tick);
}

/* The triggers added 2026-11-26 (study 9): every move blocked at t = 0 with no penetration (auto-blocked), walking
 * with no walkable floor (auto-nofloor), event dumps 1 s after a stuck call / an outside move / a landing with no
 * floor / a fix D unstick, the W / J / U rows, and a dump's events limited to its F rows' ticks. */
static unsigned dumps_now(void) {
    runtime_dan_trace_wait_idle();
    return runtime_dan_trace_dumps();
}
static unsigned tick_until_dump(unsigned limit) {
    const unsigned before = dumps_now();
    for (unsigned i = 1; i <= limit; ++i) {
        tick(&dan);
        if (dumps_now() != before) return i;
    }
    return 0;
}
static void new_trigger_tests(void) {
    runtime_dan_trace_test_limits(1);
    runtime_dan_trace_test_events(0);
    walk_idle = 0;
    dan.b[0x1a8] = 1; /* walking */
    dan.b[0x318] = 0x1b; /* walkable floor 2 cm below */
    const float near_cm = 2.1f, far_cm = 102.4f;
    memcpy(dan.b + 0x31c, &near_cm, 4);
    putv(&dan, 0x264, 5120.0f, 0, 0);
    putv(&dan, 0x104, 812.0f, 0, 0);
    /* Every move blocked at t = 0, no penetration, the stick held: auto-blocked after 0.5 s. */
    stuck_mode = 2;
    unsigned n = tick_until_dump(400);
    CHECK(n >= 118 && n <= 122);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=auto-blocked"));
    CHECK(file_has(runtime_dan_trace_last_file(), "# dan-trace v2 build=01.02"));
    /* Walking with no walkable floor, the stick released: auto-nofloor. */
    putv(&dan, 0x264, 0, 0, 0);
    dan.b[0x318] = 0x81;
    memcpy(dan.b + 0x31c, &far_cm, 4);
    n = tick_until_dump(400);
    CHECK(n >= 118 && n <= 122);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=auto-nofloor"));
    /* A fall that ends walking with no walkable floor: a W row; with events on, a dump 1 s later. */
    runtime_dan_trace_test_events(1);
    stuck_mode = 0;
    dan.b[0x318] = 0x1b;
    memcpy(dan.b + 0x31c, &near_cm, 4);
    for (unsigned i = 0; i < 5; ++i) tick(&dan);
    dan.b[0x1a8] = 3; /* falling */
    tick(&dan);
    dan.b[0x1a8] = 1;
    dan.b[0x318] = 0x81;
    memcpy(dan.b + 0x31c, &far_cm, 4);
    putv(&dan, 0x264, 5120.0f, 0, 0); /* the stick held and moving: no auto dump meanwhile */
    n = tick_until_dump(400);
    CHECK(n >= 235 && n <= 240);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=event-land-nofloor"));
    CHECK(count_lines(runtime_dan_trace_last_file(), 'W') == 1);
    /* A stuck call: event-stuck-call 1 s later. */
    dan.b[0x318] = 0x1b;
    memcpy(dan.b + 0x31c, &near_cm, 4);
    stuck_mode = 1;
    tick(&dan);
    stuck_mode = 0;
    n = tick_until_dump(400);
    CHECK(n >= 234 && n <= 240);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=event-stuck-call"));
    /* Moved 50 cm between two ticks (a teleport): a J row and event-teleport. */
    float loc[3];
    memcpy(loc, capsule.b + 0x190, 12);
    loc[1] += 50.0f;
    memcpy(capsule.b + 0x190, loc, 12);
    n = tick_until_dump(400);
    CHECK(n >= 235 && n <= 240);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=event-teleport"));
    CHECK(count_lines(runtime_dan_trace_last_file(), 'J') == 1);
    /* Fix D's report: a U row and event-unstick. */
    const float from[3] = {1, 2, 3}, to[3] = {1, 4, 5};
    runtime_dan_trace_unstick(1, from, to, 1, 0, 3, 2);
    n = tick_until_dump(400);
    CHECK(n >= 235 && n <= 240);
    CHECK(file_has(runtime_dan_trace_last_file(), "reason=event-unstick"));
    CHECK(count_lines(runtime_dan_trace_last_file(), 'U') == 1);
    CHECK(file_has(runtime_dan_trace_last_file(), "U,"));
    /* Fix (b)'s N rows: written inside Dan's tick only (a call between ticks is dropped). */
    runtime_dan_trace_min_step(1, 1, 2, 3, 0);
    min_step_rows = 2;
    tick(&dan);
    tick(&dan);
    CHECK(runtime_dan_trace_hotkey());
    tick(&dan);
    runtime_dan_trace_wait_idle();
    CHECK(count_lines(runtime_dan_trace_last_file(), 'N') == 6);
    CHECK(file_has(runtime_dan_trace_last_file(), "N,") && file_has(runtime_dan_trace_last_file(), ",15.0000,"));
    /* Events older than the dump's first F row are left out: events, then more idle ticks than the frame ring. */
    runtime_dan_trace_test_events(0);
    for (unsigned i = 0; i < 50; ++i) tick(&dan);
    walk_idle = 1;
    putv(&dan, 0x264, 0, 0, 0);
    for (unsigned i = 0; i < 8300; ++i) tick(&dan);
    CHECK(runtime_dan_trace_hotkey());
    tick(&dan);
    runtime_dan_trace_wait_idle();
    const char *last = runtime_dan_trace_last_file();
    CHECK(count_lines(last, 'F') == 8192 && count_lines(last, 'M') == 0);
    CHECK(file_has(last, " events=0 events_older_dropped="));
    CHECK(!file_has(last, "events_older_dropped=0 "));
    walk_idle = 0;
    runtime_dan_trace_test_limits(0);
}

int main(int argc, char **argv) {
    int keep = 0;
    const char *images = NULL;
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--keep")) keep = 1;
        else if (!strcmp(argv[i], "--images") && i + 1 < argc) images = argv[++i];
    }
    synthetic_sites();
    if (images) real_images(images);
    char dir[MAX_PATH], temp[MAX_PATH];
    GetTempPathA(sizeof(temp), temp);
    snprintf(dir, sizeof(dir), "%sdan-trace-test", temp);
    char command[MAX_PATH + 32];
    snprintf(command, sizeof(command), "rmdir /s /q \"%s\" 2>nul", dir);
    system(command);
    trace_tests(dir);
    new_trigger_tests();
    if (!keep) system(command);
    else printf("dumps kept in %s\n", dir);
    if (failures) {
        printf("dan-trace-test: %d FAILED\n", failures);
        return 1;
    }
    printf("dan-trace-test: all passed\n");
    return 0;
}
