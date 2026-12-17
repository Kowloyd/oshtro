// =============================================================================
//  OSHTRO — TestUtilities.cpp
// =============================================================================
#include "TestUtilities.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <memory>
#include <stdexcept>

namespace oshtro::test
{
constexpr double kPiD = 3.14159265358979323846;

Patch& Patch::set (const std::string& id, float plain)
{
    const int idx = findParameter (id);
    if (idx < 0) throw std::runtime_error ("unknown parameter id " + id);
    values[(size_t) idx] = parameterDefs()[(size_t) idx].snap (plain);
    return *this;
}

float Patch::get (const std::string& id) const
{
    const int idx = findParameter (id);
    if (idx < 0) throw std::runtime_error ("unknown parameter id " + id);
    return values[(size_t) idx];
}

std::vector<float> Stereo::mono() const
{
    std::vector<float> m (left.size());
    for (size_t i = 0; i < m.size(); ++i) m[i] = 0.5f * (left[i] + right[i]);
    return m;
}

Stereo render (const Patch& patch, const std::vector<Perf>& perf, double seconds, double sampleRate, int blockSize)
{
    auto engine = std::make_unique<SynthEngine>();
    engine->setParameters (patch.values.data());
    engine->prepare (sampleRate, blockSize);
    const size_t total = static_cast<size_t> (seconds * sampleRate);
    Stereo out;
    out.left.assign (total, 0.0f);
    out.right.assign (total, 0.0f);

    std::vector<Perf> sorted = perf;
    std::stable_sort (sorted.begin(), sorted.end(), [] (const Perf& a, const Perf& b) { return a.time < b.time; });

    size_t pos = 0, next = 0;
    std::vector<MidiEvent> events;
    while (pos < total)
    {
        const int n = static_cast<int> (std::min<size_t> ((size_t) blockSize, total - pos));
        events.clear();
        while (next < sorted.size())
        {
            const auto at = static_cast<size_t> (sorted[next].time * sampleRate);
            if (at >= pos + (size_t) n) break;
            MidiEvent e = sorted[next].event;
            e.sampleOffset = static_cast<int> (at >= pos ? at - pos : 0);
            events.push_back (e);
            ++next;
        }
        engine->setParameters (patch.values.data());
        engine->process (out.left.data() + pos, out.right.data() + pos, n, events.data(), static_cast<int> (events.size()));
        pos += (size_t) n;
    }
    return out;
}

std::vector<Perf> noteScript (int note, float velocity, double releaseAt)
{
    std::vector<Perf> p { { 0.0, MidiEvent::noteOn (0, note, velocity) } };
    if (releaseAt >= 0.0) p.push_back ({ releaseAt, MidiEvent::noteOff (0, note) });
    return p;
}

// -----------------------------------------------------------------------------------------------------------------------
double rms (const std::vector<float>& x, size_t start, size_t end)
{
    if (end == 0 || end > x.size()) end = x.size();
    if (start >= end) return 0.0;
    double s = 0.0;
    for (size_t i = start; i < end; ++i) s += static_cast<double> (x[i]) * x[i];
    return std::sqrt (s / static_cast<double> (end - start));
}

double peak (const std::vector<float>& x)
{
    double p = 0.0;
    for (float v : x) p = std::max (p, static_cast<double> (std::abs (v)));
    return p;
}

double rmsDifference (const std::vector<float>& a, const std::vector<float>& b)
{
    const size_t n = std::min (a.size(), b.size());
    double s = 0.0;
    for (size_t i = 0; i < n; ++i) { const double d = static_cast<double> (a[i]) - b[i]; s += d * d; }
    return n ? std::sqrt (s / static_cast<double> (n)) : 0.0;
}

bool allFinite (const std::vector<float>& x)
{
    for (float v : x) if (! std::isfinite (v)) return false;
    return true;
}

double toneMagnitude (const std::vector<float>& x, double freq, double sampleRate, size_t start, size_t length)
{
    if (length == 0 || start + length > x.size()) length = x.size() - start;
    const double w = 2.0 * kPiD * freq / sampleRate;
    std::complex<double> acc (0.0, 0.0);
    double wsum = 0.0;
    for (size_t i = 0; i < length; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * kPiD * static_cast<double> (i) / static_cast<double> (length - 1));
        acc += static_cast<double> (x[start + i]) * win * std::polar (1.0, -w * static_cast<double> (i));
        wsum += win;
    }
    return 2.0 * std::abs (acc) / wsum;
}

namespace
{
/** Plain radix-2 FFT magnitude spectrum of a Hann-windowed frame (power of two length). */
std::vector<double> magnitudeSpectrum (const std::vector<float>& x, size_t start, size_t length)
{
    size_t n = 1;
    while (n * 2 <= length) n *= 2;
    std::vector<std::complex<double>> a (n);
    for (size_t i = 0; i < n; ++i)
    {
        const double win = 0.5 - 0.5 * std::cos (2.0 * kPiD * static_cast<double> (i) / static_cast<double> (n - 1));
        a[i] = static_cast<double> (x[start + i]) * win;
    }
    for (size_t i = 1, j = 0; i < n; ++i)
    {
        size_t bit = n >> 1;
        for (; j & bit; bit >>= 1) j ^= bit;
        j ^= bit;
        if (i < j) std::swap (a[i], a[j]);
    }
    for (size_t len = 2; len <= n; len <<= 1)
    {
        const double ang = -2.0 * kPiD / static_cast<double> (len);
        const std::complex<double> wl (std::cos (ang), std::sin (ang));
        for (size_t i = 0; i < n; i += len)
        {
            std::complex<double> w (1.0, 0.0);
            for (size_t k = 0; k < len / 2; ++k)
            {
                const auto u = a[i + k], v = a[i + k + len / 2] * w;
                a[i + k] = u + v;
                a[i + k + len / 2] = u - v;
                w *= wl;
            }
        }
    }
    std::vector<double> mag (n / 2);
    for (size_t i = 0; i < n / 2; ++i) mag[i] = std::abs (a[i]);
    return mag;
}

void resolveRange (const std::vector<float>& x, size_t& start, size_t& length)
{
    if (start >= x.size()) start = 0;
    if (length == 0 || start + length > x.size()) length = x.size() - start;
}
} // namespace

double estimateFrequency (const std::vector<float>& x, double sampleRate, double fmin, double fmax, size_t start, size_t length)
{
    resolveRange (x, start, length);
    const auto mag = magnitudeSpectrum (x, start, length);
    const size_t n = mag.size() * 2;
    const double binHz = sampleRate / static_cast<double> (n);
    const size_t b0 = std::max<size_t> (1, static_cast<size_t> (fmin / binHz));
    const size_t b1 = std::min (mag.size() - 2, static_cast<size_t> (fmax / binHz) + 1);
    size_t best = b0;
    for (size_t b = b0; b <= b1; ++b) if (mag[b] > mag[best]) best = b;
    const double a = std::log (mag[best - 1] + 1e-30), b = std::log (mag[best] + 1e-30), c = std::log (mag[best + 1] + 1e-30);
    const double delta = 0.5 * (a - c) / (a - 2.0 * b + c);
    return (static_cast<double> (best) + delta) * binHz;
}

double energyAbove (const std::vector<float>& x, double freq, double sampleRate, size_t start, size_t length)
{
    resolveRange (x, start, length);
    const auto mag = magnitudeSpectrum (x, start, length);
    const double binHz = sampleRate / static_cast<double> (mag.size() * 2);
    double total = 0.0, above = 0.0;
    for (size_t b = 1; b < mag.size(); ++b)
    {
        const double e = mag[b] * mag[b];
        total += e;
        if (static_cast<double> (b) * binHz >= freq) above += e;
    }
    return total > 0.0 ? above / total : 0.0;
}

double inharmonicDb (const std::vector<float>& x, double f0, double sampleRate, double maxHz, size_t start, size_t length)
{
    resolveRange (x, start, length);
    const auto mag = magnitudeSpectrum (x, start, length);
    const double binHz = sampleRate / static_cast<double> (mag.size() * 2);
    double total = 0.0, inharmonic = 0.0;
    for (size_t b = 1; b < mag.size(); ++b)
    {
        const double f = static_cast<double> (b) * binHz;
        if (f < 50.0 || f > maxHz) continue;
        const double e = mag[b] * mag[b];
        total += e;
        const double k = std::round (f / f0);
        if (k < 1.0 || std::abs (f - k * f0) > 40.0) inharmonic += e;
    }
    return 10.0 * std::log10 (inharmonic / total + 1e-30);
}

double spectralCentroid (const std::vector<float>& x, double sampleRate, size_t start, size_t length)
{
    resolveRange (x, start, length);
    const auto mag = magnitudeSpectrum (x, start, length);
    const double binHz = sampleRate / static_cast<double> (mag.size() * 2);
    double num = 0.0, den = 0.0;
    for (size_t b = 1; b < mag.size(); ++b) { num += static_cast<double> (b) * binHz * mag[b]; den += mag[b]; }
    return den > 0.0 ? num / den : 0.0;
}

double maxStep (const std::vector<float>& x, size_t start, size_t end)
{
    if (end == 0 || end > x.size()) end = x.size();
    double m = 0.0;
    for (size_t i = std::max<size_t> (1, start); i < end; ++i) m = std::max (m, static_cast<double> (std::abs (x[i] - x[i - 1])));
    return m;
}

bool writeWav (const std::string& path, const Stereo& s, int sampleRate)
{
    std::ofstream f (path, std::ios::binary);
    if (! f) return false;
    const uint32_t frames = static_cast<uint32_t> (s.size());
    const uint32_t dataBytes = frames * 2u * 2u;
    auto w32 = [&] (uint32_t v) { f.write (reinterpret_cast<const char*> (&v), 4); };
    auto w16 = [&] (uint16_t v) { f.write (reinterpret_cast<const char*> (&v), 2); };
    f.write ("RIFF", 4); w32 (36u + dataBytes); f.write ("WAVE", 4);
    f.write ("fmt ", 4); w32 (16); w16 (1); w16 (2); w32 (static_cast<uint32_t> (sampleRate));
    w32 (static_cast<uint32_t> (sampleRate) * 4u); w16 (4); w16 (16);
    f.write ("data", 4); w32 (dataBytes);
    for (size_t i = 0; i < s.size(); ++i)
    {
        for (float v : { s.left[i], s.right[i] })
        {
            const float c = std::clamp (v, -1.0f, 1.0f);
            w16 (static_cast<uint16_t> (static_cast<int16_t> (std::lround (c * 32767.0f))));
        }
    }
    return static_cast<bool> (f);
}

std::string outputDirectory()
{
    const std::string dir = "test_output";
    std::error_code ec;
    std::filesystem::create_directories (dir, ec);
    return dir;
}

} // namespace oshtro::test
