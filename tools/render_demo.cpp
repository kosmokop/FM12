// FM12 Drums - offline renderer for listening tests (no JUCE needed)
//
// Usage: fm12_render [output_dir]
// Writes, for each factory kit: kitN_hits.wav (every sound on its own)
// and kitN_beat.wav (a 4-bar pattern played twice). 32-bit float WAV, 48 kHz.
#include "dsp/FMDrumEngine.h"

#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <string>
#include <vector>

#if defined(__SSE__) || defined(_M_X64)
 #include <xmmintrin.h>
#endif

namespace
{
struct Hit
{
    double time;  // seconds
    int note;
    float velocity;
};

void writeWavFloat (const std::string& path, const std::vector<float>& left, const std::vector<float>& right, int sampleRate)
{
    FILE* f = std::fopen (path.c_str(), "wb");
    if (f == nullptr)
    {
        std::fprintf (stderr, "can't write %s\n", path.c_str());
        return;
    }

    const uint32_t frames = (uint32_t) left.size();
    const uint16_t channels = 2, bits = 32, format = 3; // IEEE float
    const uint32_t dataBytes = frames * channels * (bits / 8);
    const uint32_t byteRate = (uint32_t) sampleRate * channels * (bits / 8);
    const uint16_t blockAlign = (uint16_t) (channels * (bits / 8));
    const uint32_t riffSize = 36 + dataBytes;
    const uint32_t fmtSize = 16;
    const uint32_t sr = (uint32_t) sampleRate;

    std::fwrite ("RIFF", 1, 4, f);  std::fwrite (&riffSize, 4, 1, f);
    std::fwrite ("WAVE", 1, 4, f);
    std::fwrite ("fmt ", 1, 4, f);  std::fwrite (&fmtSize, 4, 1, f);
    std::fwrite (&format, 2, 1, f); std::fwrite (&channels, 2, 1, f);
    std::fwrite (&sr, 4, 1, f);     std::fwrite (&byteRate, 4, 1, f);
    std::fwrite (&blockAlign, 2, 1, f); std::fwrite (&bits, 2, 1, f);
    std::fwrite ("data", 1, 4, f);  std::fwrite (&dataBytes, 4, 1, f);

    for (uint32_t i = 0; i < frames; ++i)
    {
        std::fwrite (&left[i], 4, 1, f);
        std::fwrite (&right[i], 4, 1, f);
    }

    std::fclose (f);
}

void render (fm12::FMDrumEngine& engine, std::vector<Hit> hits, double seconds, int sampleRate,
             std::vector<float>& left, std::vector<float>& right)
{
    std::sort (hits.begin(), hits.end(), [] (const Hit& a, const Hit& b) { return a.time < b.time; });

    const int total = (int) (seconds * sampleRate);
    left.assign ((size_t) total, 0.0f);
    right.assign ((size_t) total, 0.0f);

    int pos = 0;
    size_t next = 0;

    while (pos < total)
    {
        int end = total;
        if (next < hits.size())
            end = std::min (total, (int) (hits[next].time * sampleRate));

        if (end > pos)
        {
            engine.process (left.data() + pos, right.data() + pos, end - pos);
            pos = end;
        }

        while (next < hits.size() && (int) (hits[next].time * sampleRate) <= pos)
        {
            engine.noteOn (hits[next].note, hits[next].velocity);
            ++next;
        }

        if (next >= hits.size() && pos < total)
        {
            engine.process (left.data() + pos, right.data() + pos, total - pos);
            pos = total;
        }
    }
}

std::vector<Hit> soundCheck (double& lengthOut)
{
    // note, velocity, gap after
    const struct { int note; float vel; double gap; } list[] = {
        { 36, 1.0f, 0.8 }, { 36, 0.6f, 0.8 },   // kick loud / soft
        { 38, 1.0f, 0.7 }, { 39, 1.0f, 0.7 },   // snare, clap
        { 42, 1.0f, 0.4 }, { 46, 1.0f, 0.9 },   // closed hat, open hat
        { 41, 1.0f, 0.7 }, { 45, 1.0f, 0.7 }, { 48, 1.0f, 0.8 }, // toms low/mid/high
        { 56, 1.0f, 0.8 },                      // cowbell
        { 49, 1.0f, 2.2 },                      // cymbal
    };

    std::vector<Hit> hits;
    double t = 0.1;
    for (const auto& h : list)
    {
        hits.push_back ({ t, h.note, h.vel });
        t += h.gap;
    }

    lengthOut = t + 0.2;
    return hits;
}

std::vector<Hit> beat (double bpm, int repeats, double& lengthOut)
{
    const double step = 60.0 / bpm / 4.0;
    std::vector<Hit> hits;

    auto add = [&] (int bar, int s, int note, float vel) { hits.push_back ({ 0.05 + (bar * 16 + s) * step, note, vel }); };

    for (int r = 0; r < repeats; ++r)
    {
        for (int b = 0; b < 4; ++b)
        {
            const int bar = r * 4 + b;

            // hats: 8ths with ghosted 16ths, open hat on the last 8th
            for (int s = 0; s < 16; ++s)
            {
                if (s == 14)
                    add (bar, s, 46, 0.8f);
                else if (s % 2 == 0)
                    add (bar, s, 42, s % 4 == 0 ? 0.85f : 0.7f);
                else if (b != 3)
                    add (bar, s, 42, 0.35f);
            }

            // kick
            add (bar, 0, 36, 1.0f);
            add (bar, 6, 36, 0.85f);
            if (b == 1) add (bar, 10, 36, 0.9f);
            else        add (bar, 8, 36, 0.9f);

            // snare + clap on 2 and 4 (bar 4 ends in a tom fill)
            add (bar, 4, 38, 1.0f);
            if (b != 3)
            {
                add (bar, 12, 38, 1.0f);
                add (bar, 12, 39, 0.8f);
                add (bar, 15, 38, 0.3f); // ghost note
            }

            // cowbell
            add (bar, 3, 56, 0.45f);
            add (bar, 11, 56, 0.4f);

            if (b == 3)
            {
                add (bar, 10, 48, 0.9f); add (bar, 11, 48, 0.7f);
                add (bar, 12, 45, 0.9f); add (bar, 13, 45, 0.7f);
                add (bar, 14, 41, 1.0f); add (bar, 15, 41, 0.8f);
            }
        }

        add (r * 4, 0, 49, 0.9f); // crash at the top
    }

    lengthOut = 0.05 + repeats * 4 * 16 * step + 1.5;
    return hits;
}
} // namespace

int main (int argc, char** argv)
{
#if defined(__SSE__) || defined(_M_X64)
    _mm_setcsr (_mm_getcsr() | 0x8040); // flush denormals to zero, like a plugin host
#endif

    const std::string outDir = argc > 1 ? argv[1] : ".";
    const int sampleRate = 48000;

    for (int kit = 0; kit < fm12::kNumKits; ++kit)
    {
        fm12::FMDrumEngine engine;
        engine.prepare (sampleRate);
        engine.setParams (fm12::makeKit (kit));

        std::vector<float> left, right;
        double length = 0.0;

        auto hits = soundCheck (length);
        render (engine, hits, length, sampleRate, left, right);
        writeWavFloat (outDir + "/kit" + std::to_string (kit) + "_hits.wav", left, right, sampleRate);

        engine.reset();
        auto pattern = beat (112.0, 2, length);
        render (engine, pattern, length, sampleRate, left, right);
        writeWavFloat (outDir + "/kit" + std::to_string (kit) + "_beat.wav", left, right, sampleRate);

        std::printf ("%s: rendered\n", fm12::kitName (kit));
    }

    std::printf ("latency: %d samples\n", fm12::FMDrumEngine().getLatencySamples());
    return 0;
}
