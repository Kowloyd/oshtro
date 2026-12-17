// =============================================================================
//  OSHTRO — TestUtilities.h
//  Rendering + measurement helpers shared by the test suites.
// =============================================================================
#pragma once

#include "Core/SynthEngine.h"
#include "Parameters/ParameterDefs.h"
#include "TestFramework.h"

#include <array>
#include <string>
#include <vector>

namespace oshtro::test
{
using ParamArray = std::array<float, kNumParams>;

/** A parameter set with id-based setters. */
struct Patch
{
    ParamArray values = defaultParameterValues();
    Patch& set (const std::string& id, float plain);
    float get (const std::string& id) const;
};

struct Stereo
{
    std::vector<float> left, right;
    size_t size() const { return left.size(); }
    std::vector<float> mono() const;
};

/** A timed performance event used by render(). */
struct Perf
{
    double time;        // seconds
    MidiEvent event;
};

/** Render `seconds` of audio with a fresh engine. Deterministic for identical input. */
Stereo render (const Patch& patch, const std::vector<Perf>& perf, double seconds, double sampleRate = 48000.0,
               int blockSize = 256);

/** Single held note (released at releaseAt seconds, <0 = never). */
std::vector<Perf> noteScript (int note, float velocity, double releaseAt);

// ---- analysis ---------------------------------------------------------------------------------------------------------
double rms (const std::vector<float>& x, size_t start = 0, size_t end = 0);
double peak (const std::vector<float>& x);
double rmsDifference (const std::vector<float>& a, const std::vector<float>& b);
bool allFinite (const std::vector<float>& x);
/** Goertzel magnitude (normalised so a full-scale sine reads ~1.0). */
double toneMagnitude (const std::vector<float>& x, double freq, double sampleRate, size_t start = 0, size_t length = 0);
/** Fundamental estimate from a Hann-windowed DFT peak with parabolic interpolation, in [fmin, fmax]. */
double estimateFrequency (const std::vector<float>& x, double sampleRate, double fmin, double fmax, size_t start = 0, size_t length = 0);
/** Energy fraction above a frequency (DFT based). */
double energyAbove (const std::vector<float>& x, double freq, double sampleRate, size_t start = 0, size_t length = 0);
/** Energy NOT on harmonics of f0 (aliasing / inharmonic), in dB relative to total, band 50 Hz .. maxHz. */
double inharmonicDb (const std::vector<float>& x, double f0, double sampleRate, double maxHz, size_t start = 0, size_t length = 0);
/** Spectral centroid in Hz. */
double spectralCentroid (const std::vector<float>& x, double sampleRate, size_t start = 0, size_t length = 0);
/** Largest absolute sample-to-sample step. */
double maxStep (const std::vector<float>& x, size_t start = 0, size_t end = 0);

bool writeWav (const std::string& path, const Stereo& s, int sampleRate);

/** Directory for generated artefacts (WAV files, logs). */
std::string outputDirectory();

} // namespace oshtro::test
