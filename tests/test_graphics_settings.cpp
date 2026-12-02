// gow3.ini graphics keys (gow3_settings.cpp, gow3_graphics.h).
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>
#include "gow3_display_grid.h"
#include "gow3_graphics.h"
#include "gow3_settings.h"

namespace G = Gow3Graphics;

// src/runtime_extra.c: the live console variables the settings request, as "name=value;".
static std::string requested;
extern "C" void runtime_ue4_request_cvar(const char* name, const char* value) {
    requested += std::string(name) + "=" + value + ";";
}

// Display lock: the refresh grid fitted from vblank wake-ups (gow3_display_grid.h).
static void TestDisplayGrid() {
    namespace DG = Gow3DisplayGrid;
    std::mt19937 rng(7);
    std::uniform_real_distribution<double> late(20000.0, 400000.0); // a wake-up 20-400 us after the vblank
    const double period = 16667502.0;                             // 59.997 Hz
    const double t0 = 1.0e12 + 123456.0;
    std::vector<std::int64_t> t;
    for (int i = 0; i < 512; ++i) {
        if (i % 97 == 50) {
            continue; // a missed wake-up: a gap of two periods
        }
        t.push_back(static_cast<std::int64_t>(t0 + i * period + late(rng)));
    }
    const DG::Grid g = DG::Fit(t.data(), t.size());
    assert(g.ok);
    assert(std::fabs(g.period_ns - period) < 100.0);              // within 0.1 us of the true period
    const double true_last = t0 + 511 * period;                   // the newest vblank itself
    assert(g.last_ns >= true_last && g.last_ns - true_last < 60000.0); // near the earliest wake-ups
    assert(g.spread_ns > 200000.0 && g.spread_ns < 400000.0);
    // The next vblank at or after a time: on the grid, never before it.
    const double x = g.last_ns + 3.4 * g.period_ns;
    const double v = DG::VblankAtOrAfter(g, x);
    assert(v >= x && v - x < g.period_ns && std::fabs(v - (g.last_ns + 4 * g.period_ns)) < 1.0);
    // Too few samples, or irregular intervals (variable refresh): no grid.
    assert(!DG::Fit(t.data(), 40).ok);
    std::vector<std::int64_t> vrr;
    double now = t0;
    for (int i = 0; i < 200; ++i) {
        now += (i % 3 == 0) ? 7.0e6 : (i % 3 == 1 ? 16.7e6 : 30.0e6);
        vrr.push_back(static_cast<std::int64_t>(now));
    }
    assert(!DG::Fit(vrr.data(), vrr.size()).ok);
    // A gap that is not a whole number of refreshes (a start-up stall) bends the line: rejected by the spread.
    std::vector<std::int64_t> bent;
    for (int i = 0; i < 200; ++i) {
        bent.push_back(static_cast<std::int64_t>(t0 + i * period + (i >= 100 ? 0.2 * period : 0.0) + late(rng)));
    }
    assert(!DG::Fit(bent.data(), bent.size()).ok);
}

static std::string Read(const char* path) {
    std::ifstream in(path);
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

int main() {
    TestDisplayGrid();
    assert(G::ParseDisplayMode("borderless") == G::Borderless && G::ParseDisplayMode("bogus") == G::Windowed);
    assert(G::ParseFpsLimit(240) == 240 && G::ParseFpsLimit(75) == 75 && G::ParseFpsLimit(5) == 0);
    assert(G::ParseResolution("1440p") == 3 && G::ParseResolution("8K") == 0);
    assert(G::ParseEngineFps(240) == 240 && G::ParseEngineFps(90) == 60);
    assert(G::ParseFramesQueued(2) == 2 && G::ParseFramesQueued(0) == 0 && G::ParseFramesQueued(5) == 1);
    assert(G::ParseRcasStrength(100) == 100 && G::ParseRcasStrength(101) == 75 && G::ParseRcasStrength(-1) == 75);
    assert(G::RcasAttenuation(100) == 0.0f && G::RcasAttenuation(0) == 2.0f && G::RcasAttenuation(75) == 0.5f);
    assert(G::FsrPassRuns(true, false, 1280, 720, 2560, 1440) && !G::FsrPassRuns(false, false, 1280, 720, 2560, 1440));
    assert(G::FsrPassRuns(false, true, 1920, 1080, 1920, 1080) && !G::FsrPassRuns(true, false, 1920, 1080, 1920, 1080));
    assert(!G::FsrPassRuns(true, true, 2560, 1440, 1920, 1080));  // larger image: regular scaling
    assert(G::EffectiveFps(0, 120) == 120 && G::EffectiveFps(240, 120) == 120 && G::EffectiveFps(60, 240) == 60);
    // Issue #9: exact periods for fixed-refresh choices, rounded up to whole microseconds (just below the refresh).
    const double ntsc = 60000.0 / 1001.0; // 59.940 Hz
    assert(G::ParseFpsLimit(-4) == -4 && G::ResolveFpsLimit(-4, 60, true) == 60);
    assert(G::ResolveFpsPeriodNs(-4, 60.0, true) == 16667000ull);   // 59.9988 FPS
    assert(G::ResolveFpsPeriodNs(-4, ntsc, false) == 16684000ull);  // 1e6 / 59.94 = 16683.33 us
    assert(G::ResolveFpsPeriodNs(-1, ntsc, true) == 33367000ull);   // half: 33366.67 us
    assert(G::ResolveFpsPeriodNs(-2, ntsc, false) == 16684000ull);  // Auto refresh without VRR
    assert(G::ResolveFpsPeriodNs(-3, ntsc, false) == 33367000ull);  // Auto half without VRR
    assert(G::ResolveFpsPeriodNs(-2, ntsc, true) == 0 && G::ResolveFpsPeriodNs(-3, 240.0, true) == 0); // VRR: whole FPS
    assert(G::ResolveFpsPeriodNs(60, 60.0, false) == 0 && G::ResolveFpsPeriodNs(-4, 0.0, false) == 0);
    // Issue #5: VSync on and the refresh capping the game -> the display's exact period; else none.
    assert(G::VsyncPacePeriodNs(true, 0, 60, 59.997) == 16668000ull);    // uncapped: 1e6 / 59.997 = 16667.5 us
    assert(G::VsyncPacePeriodNs(true, 60, 60, ntsc) == 16684000ull);     // a cap at the refresh
    assert(G::VsyncPacePeriodNs(true, 237, 60, 60.0) == 16667000ull);    // a cap above it
    assert(G::VsyncPacePeriodNs(true, 59, 60, 60.0) == 16667000ull);     // refresh - 1 (issue #3's rule's range)
    assert(G::VsyncPacePeriodNs(true, 30, 60, 60.0) == 0);               // a cap below: its own pace
    assert(G::VsyncPacePeriodNs(false, 0, 60, 60.0) == 0);               // VSync off: the limiter as chosen
    assert(G::VsyncPacePeriodNs(true, 0, 60, 0.0) == 0);                 // refresh unknown: issue #3's rule

    const char* path = "graphics-settings-test.ini";
    {
        std::ofstream out(path);
        out << "display_mode=borderless\nvsync=0\nfps_limit=240\nasync_shaders=0\n"
               "render_resolution=1440p\nengine_fps=240\ndeferred_readback=0\nstale_readback=1\n"
               "fsr1=1\nrcas=0\nrcas_strength=40\nframes_queued=2\n";
    }
    _putenv_s("GOW3_CONFIG", path);
    _putenv_s("GOW3_ASYNC_SHADERS", "");
    auto& v = Gow3Settings::Get();
    Gow3Settings::Load();
    assert(v.display_mode == G::Borderless && !v.vsync && v.fps_limit == 240 && !v.async_shaders);
    assert(v.render_resolution == 3 && v.engine_fps == 240 && !v.deferred_readback && v.stale_readback);
    assert(v.fsr1 && !v.rcas && v.rcas_strength == 40 && v.frames_queued == 2);
    assert(!Gow3Settings::GraphicsNeedRestart());
    v.engine_fps = 120;
    assert(Gow3Settings::GraphicsNeedRestart());
    v.fps_limit = 60;  // live: no restart because of it
    v.engine_fps = 240;
    assert(!Gow3Settings::GraphicsNeedRestart());
    // The single particle pass is live (r.GPUParticle.FixDeltaSeconds, runtime_extra.c); the decal
    // prepass still needs a start.
    v.perf[Gow3Settings::PerfParticleSinglePass] = !v.perf[Gow3Settings::PerfParticleSinglePass];
    assert(!Gow3Settings::GraphicsNeedRestart());
    v.perf[Gow3Settings::PerfParticleSinglePass] = !v.perf[Gow3Settings::PerfParticleSinglePass];
    v.perf[Gow3Settings::PerfNoDecalPrepass] = !v.perf[Gow3Settings::PerfNoDecalPrepass];
    assert(Gow3Settings::GraphicsNeedRestart());
    v.perf[Gow3Settings::PerfNoDecalPrepass] = !v.perf[Gow3Settings::PerfNoDecalPrepass];

    Gow3Settings::Save();
    const std::string saved = Read(path);
    for (const char* line : {"display_mode=borderless\n", "vsync=0\n", "fps_limit=60\n", "async_shaders=0\n",
                             "render_resolution=1440p\n", "engine_fps=240\n", "deferred_readback=0\n",
                             "stale_readback=1\n", "fsr1=1\n", "rcas=0\n", "rcas_strength=40\n",
                             "frames_queued=2\n"}) {
        assert(saved.find(line) != std::string::npos);
    }

    {
        std::ofstream out(path);
        out << "display_mode=huge\nfps_limit=7\nrender_resolution=8K\nengine_fps=1\n"
               "rcas_strength=250\nframes_queued=9\n";
    }
    _putenv_s("GOW3_ASYNC_SHADERS", "1");  // the environment still wins at start
    v.async_shaders = false;
    Gow3Settings::Load();
    assert(v.display_mode == G::Windowed && v.fps_limit == 0 && v.render_resolution == 0 && v.engine_fps == 60);
    assert(v.rcas_strength == 75 && v.frames_queued == 1);
    assert(v.async_shaders);
    {
        std::ofstream out(path);
        out << "cheat_double_jumps=1\ncheat_very_hard=1\n";
    }
    Gow3Settings::Load();
    Gow3Settings::Save();
    const std::string cheats = Read(path);
    assert(cheats.find("cheat_double_jumps=1\n") != std::string::npos);
    assert(cheats.find("cheat_very_hard=1\n") != std::string::npos);

    // Only the settings changed in the menu are written: an environment override of a test
    // launch is not saved, the launcher's keys stay, and no other key is added.
    {
        std::ofstream out(path);
        out << "frames_queued=1\nfps_limit=240\nue4_quality=console\n";
    }
    _putenv_s("GOW3_FRAMES_AHEAD", "2");
    Gow3Settings::Load();
    assert(v.frames_queued == 2);
    v.fps_limit = 120;
    Gow3Settings::Save();
    const std::string partial = Read(path);
    assert(partial == "frames_queued=1\nfps_limit=120\nue4_quality=console\n");
    Gow3Settings::Save();  // nothing changed since: the file stays as it is
    assert(Read(path) == partial);
    _putenv_s("GOW3_FRAMES_AHEAD", "");

    // Render scale: any whole percent (graphics_options.parse_render_scale), live from 50% up to the
    // start value or 100%, with the upsampling switch when it crosses 100%; written back as a number.
    namespace S = Gow3Settings;
    assert(S::ParseRenderScale("72") == 72 && S::ParseRenderScale("66.7") == 66 && S::ParseRenderScale("25") == 25);
    assert(S::ParseRenderScale("24") == 100 && S::ParseRenderScale("201") == 100 && S::ParseRenderScale("x") == 100);
    assert(S::ParseRenderScale("67%") == 100 && S::ParseRenderScale("") == 100 && S::ParseRenderScale(" 58") == 58);
    {
        std::ofstream out(path);
        out << "render_scale=67\nue4_quality=console\n";
    }
    Gow3Settings::Load();
    assert(v.render_scale == 67 && v.startup_render_scale == 67 && v.live_render_scale == 67);
    assert(S::LiveRenderScaleMin() == 50 && S::LiveRenderScaleMax() == 100 && !Gow3Settings::GraphicsNeedRestart());
    requested.clear();
    v.render_scale = 72;
    assert(S::RequestRenderScale(v.render_scale) == 72 && requested == "r.ScreenPercentage=72;");
    assert(!Gow3Settings::GraphicsNeedRestart()); // live: no restart
    requested.clear();
    assert(S::RequestRenderScale(72) == 72 && requested.empty()); // unchanged: nothing requested
    v.render_scale = 100;
    assert(S::RequestRenderScale(100) == 100 && requested == "r.TemporalAA.Upsampling=0;r.ScreenPercentage=100;");
    requested.clear();
    v.render_scale = 150; // above what this start's memory was sized for: 100% now, 150% on restart
    assert(S::RequestRenderScale(150) == 100 && requested.empty() && Gow3Settings::GraphicsNeedRestart());
    v.render_scale = 51;
    assert(S::RequestRenderScale(51) == 51 && requested == "r.TemporalAA.Upsampling=1;r.ScreenPercentage=51;");
    assert(!Gow3Settings::GraphicsNeedRestart() && S::RequestRenderScale(20) == 50);
    v.render_scale = 51;
    Gow3Settings::Save();
    assert(Read(path) == "render_scale=51\nue4_quality=console\n");
    {
        std::ofstream out(path);
        out << "render_scale=133\nue4_aa=fxaa\n";
    }
    Gow3Settings::Load();
    assert(S::LiveRenderScaleMax() == 133 && !v.ue4_aa_temporal);
    v.render_scale = 120;
    assert(!Gow3Settings::GraphicsNeedRestart() && S::RequestRenderScale(120) == 120);
    v.render_scale = 90; // FXAA start: live without temporal AA, which a start below 100% would use
    assert(Gow3Settings::GraphicsNeedRestart());
    {
        std::ofstream out(path);
        out << "render_scale=bogus\n";
    }
    Gow3Settings::Load();
    assert(v.render_scale == 100 && v.startup_render_scale == 100);
    Gow3Settings::Save();
    assert(Read(path) == "render_scale=bogus\n"); // unchanged in the menu: kept as written
    std::remove(path);

    // Graphics quality and its settings (plan-graphics-settings.md): "preset" and missing keys follow
    // ue4_quality, old tokens are translated, the level shown is the one all settings match, else Custom.
    {
        namespace S = Gow3Settings;
        const auto index = [](const char* key) {
            for (int o = 0; o < S::UE4LiveCount; ++o) {
                if (std::strcmp(S::UE4LiveOptions[o].key, key) == 0) return o;
            }
            return -1;
        };
        const auto token = [&](const char* key) { return std::string(S::UE4LiveOptions[index(key)].tokens[v.ue4_live[index(key)]]); };
        {
            std::ofstream out(path);
            out << "ue4_quality=high\nshadow_resolution=preset\nshadow_distance=far\nlod_distance=high\n";
        }
        S::Load();
        assert(token("shadow_resolution") == "dynamic" && token("shadow_distance") == "ps4");
        assert(token("texture_filtering") == "16" && token("shadow_quality") == "4"); // missing: High's
        assert(S::UE4MatchedLevel(v, v.ue4_quality) == 1);                           // all of High's: High
        v.ue4_live[index("bloom")] = 1;                                                  // Low bloom by hand
        assert(S::UE4MatchedLevel(v, v.ue4_quality) == -1);                            // Custom
        S::UE4ApplyLevel(4);                                                             // Low picked
        assert(v.ue4_quality == 4 && S::UE4MatchedLevel(v, 4) == 4 && token("foliage_density") == "0.6");
        assert(S::RestartChanges() > 0); // the settings that are not live changed: a restart applies them
        for (int o = 0; o < S::UE4LiveCount; ++o) {
            v.ue4_live[o] = S::UE4LevelChoice(o, S::UE4DeckLevel);
        }
        assert(S::UE4MatchedLevel(v, 4) == S::UE4DeckLevel); // the launcher's Deck Optimized
        S::UE4ApplyLevel(1);
        S::UE4ApplyLevel(S::UE4DeckLevel); // picked in the menu: its settings, ue4_quality low as the launcher's
        assert(v.ue4_quality == 4 && S::UE4MatchedLevel(v, v.ue4_quality) == S::UE4DeckLevel);
        std::remove(path);
    }

    // The Steam Deck switches (medievil.ini deck_*) and the particle flip guard (a performance patch since
    // 2026-11-13): the launch's variables show what runs; a change is a restart change and is saved.
    {
        namespace S = Gow3Settings;
        {
            std::ofstream out(path);
            out << "deck_decode_pacing=1\ndeck_thread_nice=0\nperf_particle_flip_guard=1\n";
        }
        _putenv_s("GOW3_EARLY_FRAME_EOP", "1");   // run.py's (or a test's) variable wins over the ini
        _putenv_s("GOW3_DECODE_PACING", "");
        _putenv_s("GOW3_PARTICLE_FLIP_GUARD", "1");
        S::Load();
        assert(v.deck[0] && v.deck[1] && !v.deck[8] && v.perf[S::PerfParticleFlipGuard]);
        assert(S::RestartChanges() == 0);
        v.deck[8] = true;
        assert(S::RestartChanges() == 1);
        v.perf[S::PerfParticleFlipGuard] = false; // not live: another restart change
        assert(S::RestartChanges() == 2);
        S::Save();
        const std::string deck = Read(path);
        assert(deck.find("deck_thread_nice=1\n") != std::string::npos);
        assert(deck.find("perf_particle_flip_guard=0\n") != std::string::npos);
        assert(deck.find("deck_early_frame_eop") == std::string::npos); // unchanged in the menu: not written
        _putenv_s("GOW3_EARLY_FRAME_EOP", "");
        _putenv_s("GOW3_PARTICLE_FLIP_GUARD", "");
        S::Load();
        assert(!v.perf[S::PerfParticleFlipGuard]); // not set for this launch: not running
        std::remove(path);
    }

    // The output size is restart-only (the user, 2026-11-13): any change from the start's value, custom ones too.
    {
        namespace S = Gow3Settings;
        {
            std::ofstream out(path);
            out << "output_resolution=1920x1080\nrender_scale=100\n";
        }
        S::Load();
        assert(!S::OutputNeedsRestart() && S::RestartChanges() == 0 && S::OutputValue() == "1920x1080");
        v.output_resolution = 1; // 4K
        assert(S::OutputNeedsRestart() && S::RestartChanges() == 1 && S::OutputValue() == "3840x2160");
        v.output_resolution = 4; // back to the start's
        assert(!S::OutputNeedsRestart() && S::RestartChanges() == 0);
        {
            std::ofstream out(path);
            out << "output_resolution=2560x1080\n"; // custom: kept as written
        }
        S::Load();
        assert(v.output_resolution == -1 && S::OutputValue() == "2560x1080" && !S::OutputNeedsRestart());
        v.output_resolution = 0;
        assert(S::OutputNeedsRestart());
        std::remove(path);
    }
    std::puts("PASS: graphics settings");
}
