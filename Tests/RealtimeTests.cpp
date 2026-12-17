// =============================================================================
//  OSHTRO — RealtimeTests.cpp
//  Real-time safety: no heap allocation in process(), CPU load, denormals,
//  long-run stability.
// =============================================================================
#include "TestUtilities.h"

#include <atomic>
#include <chrono>
#include <cstdlib>
#include <memory>
#include <new>

using namespace oshtro;
using namespace oshtro::test;

// Sanitizer builds (ASan/UBSan) run 4-8x slower: timing limits are scaled, all other checks stay identical.
#if defined(__SANITIZE_ADDRESS__)
constexpr double kTimingScale = 8.0;
#elif defined(__has_feature)
 #if __has_feature(address_sanitizer)
constexpr double kTimingScale = 8.0;
 #else
constexpr double kTimingScale = 1.0;
 #endif
#else
constexpr double kTimingScale = 1.0;
#endif

// ---- global allocation counter --------------------------------------------------------------------------------------
namespace
{
std::atomic<long> gAllocations { 0 };
std::atomic<bool> gCounting { false };
}

void* operator new (std::size_t size)
{
    if (gCounting.load (std::memory_order_relaxed)) gAllocations.fetch_add (1, std::memory_order_relaxed);
    if (void* p = std::malloc (size == 0 ? 1 : size)) return p;
    throw std::bad_alloc();
}
void* operator new[] (std::size_t size) { return ::operator new (size); }
void operator delete (void* p) noexcept { std::free (p); }
void operator delete[] (void* p) noexcept { std::free (p); }
void operator delete (void* p, std::size_t) noexcept { std::free (p); }
void operator delete[] (void* p, std::size_t) noexcept { std::free (p); }
void* operator new (std::size_t size, const std::nothrow_t&) noexcept
{
    if (gCounting.load (std::memory_order_relaxed)) gAllocations.fetch_add (1, std::memory_order_relaxed);
    return std::malloc (size == 0 ? 1 : size);
}
void* operator new[] (std::size_t size, const std::nothrow_t& t) noexcept { return ::operator new (size, t); }
void operator delete (void* p, const std::nothrow_t&) noexcept { std::free (p); }
void operator delete[] (void* p, const std::nothrow_t&) noexcept { std::free (p); }

TEST_CASE ("Realtime", "No heap allocation inside process() (notes, CCs, parameter changes, presets)")
{
    auto engine = std::make_unique<SynthEngine>();
    Patch p;
    p.set ("fx_mode", 1).set ("ring_mix", 0.5f).set ("lfo_pitch", 0.4f);
    engine->setParameters (p.values.data());
    engine->prepare (48000.0, 512);
    std::vector<float> l (512), r (512);
    std::vector<MidiEvent> ev;
    ev.reserve (64);

    gAllocations = 0;
    gCounting = true;
    for (int block = 0; block < 2000; ++block)
    {
        ev.clear();
        if (block % 10 == 0) ev.push_back (MidiEvent::noteOn (block % 512, 36 + (block / 10) % 48, 0.8f));
        if (block % 10 == 5) ev.push_back (MidiEvent::noteOff (3, 36 + (block / 10) % 48));
        if (block % 7 == 0) ev.push_back (MidiEvent::controller (100, 1, static_cast<float> (block % 128) / 127.0f));
        if (block % 13 == 0) ev.push_back (MidiEvent::pitchBend (200, static_cast<float> ((block % 20) - 10) / 10.0f));
        p.values[(size_t) findParameter ("u_lpf_cutoff")] = 200.0f + static_cast<float> (block % 100) * 50.0f;
        p.values[(size_t) findParameter ("voice_mode")] = static_cast<float> ((block / 400) % 3);
        p.values[(size_t) findParameter ("quality")] = static_cast<float> ((block / 700) % 3);
        engine->setParameters (p.values.data());
        engine->process (l.data(), r.data(), 512, ev.data(), static_cast<int> (ev.size()));
    }
    gCounting = false;
    CHECK (gAllocations.load() == 0, "heap allocations during 2000 audio blocks (~21 s) with notes/CC/bend/mode/quality changes: %ld",
           gAllocations.load());
}

TEST_CASE ("Realtime", "CPU load: 16 voices x 2 layers at every quality setting")
{
    for (int quality = 0; quality < 3; ++quality)
    {
        auto engine = std::make_unique<SynthEngine>();
        Patch p;
        p.set ("voices", 16).set ("quality", static_cast<float> (quality)).set ("fx_mode", 1).set ("ring_mix", 0.3f);
        for (const char* s : { "u_", "l_" })
            p.set (std::string (s) + "square", 0.5f).set (std::string (s) + "pulse", 0.5f).set (std::string (s) + "sub", 0.5f)
             .set (std::string (s) + "aeg_sustain", 1.0f);
        engine->setParameters (p.values.data());
        engine->prepare (48000.0, 512);
        for (int n = 0; n < 16; ++n) engine->noteOn (36 + n * 2, 0.8f);
        std::vector<float> l (512), r (512);
        const int blocks = 48000 * 5 / 512;
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < blocks; ++b) engine->process (l.data(), r.data(), 512, nullptr, 0);
        const double secs = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        const double audio = blocks * 512 / 48000.0;
        const double load = 100.0 * secs / audio;
        const char* names[] = { "ECO 1x", "HQ 2x", "ULTRA 4x" };
        CHECK (engine->getActiveVoices() == 16 && load < 100.0 * kTimingScale,
               "%-8s: %d voices (32 layer voices) -> %.1f %% of one CPU core (%.2f s for %.1f s audio)",
               names[quality], engine->getActiveVoices(), load, secs, audio);
    }
}

TEST_CASE ("Realtime", "Denormal protection and long-run stability")
{
    auto engine = std::make_unique<SynthEngine>();
    Patch p;
    p.set ("u_lpf_res", 0.95f).set ("l_lpf_res", 0.95f).set ("fx_mode", 1);
    engine->setParameters (p.values.data());
    engine->prepare (48000.0, 256);
    std::vector<float> l (256), r (256);
    for (int n = 0; n < 8; ++n) engine->noteOn (40 + n * 5, 1.0f);
    for (int b = 0; b < 200; ++b) engine->process (l.data(), r.data(), 256, nullptr, 0);
    engine->allNotesOff();

    // measure block time right after release vs 30 s later (denormals would slow the tail down)
    auto timeBlocks = [&] (int count)
    {
        const auto t0 = std::chrono::steady_clock::now();
        for (int b = 0; b < count; ++b) engine->process (l.data(), r.data(), 256, nullptr, 0);
        return std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / count;
    };
    timeBlocks (48000 * 3 / 256);    // release tail
    const double tailPeak = peak (l);
    const double later = timeBlocks (48000 * 30 / 256);
    double out = 0.0;
    for (float v : l) out = std::max (out, static_cast<double> (std::abs (v)));
    CHECK (engine->getActiveVoices() == 0 && out < 1.0e-6, "30 s after release: %d active voices, output peak %.1e (tail peak %.1e)",
           engine->getActiveVoices(), out, tailPeak);
    // reference: an engine that never played a note (no tails, no possible denormals)
    auto fresh = std::make_unique<SynthEngine>();
    fresh->setParameters (p.values.data());
    fresh->prepare (48000.0, 256);
    const auto t0 = std::chrono::steady_clock::now();
    for (int b = 0; b < 48000 * 30 / 256; ++b) fresh->process (l.data(), r.data(), 256, nullptr, 0);
    const double baseline = std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count() / (48000 * 30 / 256);
    CHECK (later < baseline * 1.5 + 2.0e-6, "idle block cost after a resonant release tail %.2f us vs never-played engine %.2f us "
           "(no denormal slow-down)", later * 1.0e6, baseline * 1.0e6);

    // 2 minutes of continuous playing with random notes: finite, bounded
    Patch q;
    q.set ("u_lpf_res", 1.0f).set ("resonance", 1.0f).set ("ring_mix", 1.0f).set ("u_noise", 1.0f);
    auto e2 = std::make_unique<SynthEngine>();
    e2->setParameters (q.values.data());
    e2->prepare (48000.0, 512);
    dsp::Random rng;
    std::vector<float> L (512), R (512);
    double pk = 0.0;
    bool finite = true;
    for (int b = 0; b < 48000 * 120 / 512; ++b)
    {
        MidiEvent ev = rng.nextUnipolar() < 0.5f ? MidiEvent::noteOn (0, 24 + static_cast<int> (rng.nextUnipolar() * 84.0f), 1.0f)
                                                 : MidiEvent::noteOff (0, 24 + static_cast<int> (rng.nextUnipolar() * 84.0f));
        e2->process (L.data(), R.data(), 512, &ev, 1);
        for (float v : L) { finite = finite && std::isfinite (v); pk = std::max (pk, static_cast<double> (std::abs (v))); }
    }
    CHECK (finite && pk < 4.0, "2 min random notes, max resonance + ring mod + noise: finite, peak %.2f", pk);
}
