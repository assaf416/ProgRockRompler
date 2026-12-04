#include "FarfisaInstrument.h"
#include <cmath>

namespace
{
    constexpr double twoPi = 6.283185307179586;

    // PolyBLEP: removes the aliasing step of a naive saw / pulse edge.
    inline float polyBlep (double t, double dt)
    {
        if (t < dt)       { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }
    inline float saw (double p, double dt)   { return (float) (2.0 * p - 1.0) - polyBlep (p, dt); }
    inline float pulse (double p, double dt, double width)
    {
        float v = p < width ? 1.0f : -1.0f;
        v += polyBlep (p, dt);
        double q = p - width; if (q < 0.0) q += 1.0;
        v -= polyBlep (q, dt);
        return v;
    }
    inline float triangle (double p) { return (float) (4.0 * std::abs (p - 0.5) - 1.0); }
}

void FarfisaInstrument::Svf::set (double sr, double hz, double q)
{
    g = (float) std::tan (3.141592653589793 * hz / sr);
    k = (float) (1.0 / q);
    a1 = 1.0f / (1.0f + g * (g + k));
    a2 = g * a1;
    a3 = g * a2;
}

float FarfisaInstrument::Svf::bandpass (float x)
{
    const float v3 = x - ic2;
    const float v1 = a1 * ic1 + a2 * v3;
    const float v2 = ic2 + a2 * ic1 + a3 * v3;
    ic1 = 2.0f * v1 - ic1;
    ic2 = 2.0f * v2 - ic2;
    return v1;
}

FarfisaInstrument::FarfisaInstrument()
{
    // flute 8' and oboe on, vibrato on: the classic combo-organ sound
    const float defaults[numTabs] = { 0, 1, 0, 0, 0, 1 };
    for (int i = 0; i < numTabs; ++i) tabs[(size_t) i] = defaults[i];
}

void FarfisaInstrument::prepare (double sr, int maxBlock)
{
    sampleRate = sr;
    scratch.assign ((size_t) juce::jmax (1, maxBlock), 0.0f);
    trumpetFilter.set (sr, 1300.0, 0.8);
    oboeFilter.set (sr, 2000.0, 1.2);
    for (auto& v : voices) v = {};
    sustain = false;
}

void FarfisaInstrument::setParameter (const juce::String& id, float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    static const char* const names[numTabs] = { "flute16", "flute8", "flute4", "strings", "trumpet", "oboe" };
    for (int i = 0; i < numTabs; ++i)
        if (id == names[i]) { tabs[(size_t) i] = v >= 0.5f ? 1.0f : 0.0f; return; }

    if (id == "vibrato")         vibrato = v >= 0.5f ? 1.0f : 0.0f;
    else if (id == "brilliance") brilliance = v;
    else if (id == "level")      level = v;
}

void FarfisaInstrument::noteOn (int note)
{
    Voice* free = nullptr;
    for (auto& v : voices)
    {
        if (v.note == note) { v.gate = true; v.held = false; return; }       // retrigger the same key
        if (! v.active() && free == nullptr) free = &v;
    }
    if (free == nullptr)                                                       // steal the quietest voice
    {
        free = &voices[0];
        for (auto& v : voices) if (v.env < free->env) free = &v;
    }
    *free = {};
    free->note = note;
    free->gate = true;
    free->baseDt = 440.0 * std::pow (2.0, (note - 69) / 12.0) / sampleRate;
}

void FarfisaInstrument::noteOff (int note)
{
    for (auto& v : voices)
        if (v.note == note && v.gate)
        {
            v.gate = false;
            v.held = sustain;
        }
}

void FarfisaInstrument::allOff()
{
    for (auto& v : voices) { v.gate = false; v.held = false; }
}

void FarfisaInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    std::vector<float>& tmp = scratch;
    if ((int) tmp.size() < n) tmp.resize ((size_t) n);     // normally sized in prepare()

    // one tone-control coefficient per block (brilliance: 800 Hz .. 9.8 kHz)
    const float b = brilliance.load();
    const double cutoff = 800.0 + (double) (b * b) * 9000.0;
    brightCoef = (float) (1.0 - std::exp (-twoPi * cutoff / sampleRate));

    int pos = 0;
    for (const auto meta : midi)
    {
        const int t = juce::jlimit (pos, n, meta.samplePosition);
        if (t > pos) { render (tmp.data(), pos, t); pos = t; }

        const auto m = meta.getMessage();
        if (m.isNoteOn())              noteOn (m.getNoteNumber());
        else if (m.isNoteOff())        noteOff (m.getNoteNumber());
        else if (m.isController())
        {
            const int cc = m.getControllerNumber();
            if (cc == 64)
            {
                sustain = m.getControllerValue() >= 64;
                if (! sustain) for (auto& v : voices) if (v.held) { v.held = false; }
            }
            else if (cc == 123 || cc == 120) allOff();
        }
    }
    if (pos < n) render (tmp.data(), pos, n);

    const float g = level.load();
    for (int c = 0; c < buffer.getNumChannels(); ++c)       // mono organ, same signal on every channel
    {
        float* dest = buffer.getWritePointer (c);
        for (int i = 0; i < n; ++i) dest[i] += tmp[(size_t) i] * g;
    }
}

void FarfisaInstrument::render (float* out, int start, int end)
{
    const bool tab[numTabs] = { tabs[0] >= 0.5f, tabs[1] >= 0.5f, tabs[2] >= 0.5f,
                                tabs[3] >= 0.5f, tabs[4] >= 0.5f, tabs[5] >= 0.5f };
    const float vibTarget = vibrato.load();
    const double lfoInc = 6.3 / sampleRate;
    const float attack = (float) (1.0 - std::exp (-1.0 / (0.003 * sampleRate)));
    const float release = (float) std::exp (-1.0 / (0.05 * sampleRate));

    for (int i = start; i < end; ++i)
    {
        vibDepth += (vibTarget - vibDepth) * 0.0005f;
        lfoPhase += lfoInc; if (lfoPhase >= 1.0) lfoPhase -= 1.0;
        const double bend = 1.0 + (double) vibDepth * 0.0045 * std::sin (twoPi * lfoPhase);

        float flute = 0, sub = 0, strings = 0, trumpet = 0, oboe = 0;

        for (auto& v : voices)
        {
            if (! v.active()) continue;

            if (v.gate || v.held) v.env += (1.0f - v.env) * attack;
            else
            {
                v.env *= release;
                if (v.env < 1.0e-4f) { v = {}; continue; }
            }

            const double dt = v.baseDt * bend;
            v.phase += dt;             if (v.phase >= 1.0)       v.phase -= 1.0;
            v.phaseSub += dt * 0.5;    if (v.phaseSub >= 1.0)    v.phaseSub -= 1.0;
            v.phaseDetune += dt * 1.006; if (v.phaseDetune >= 1.0) v.phaseDetune -= 1.0;

            const float e = v.env;
            if (tab[0]) sub += e * triangle (v.phaseSub);
            if (tab[1] || tab[2])
            {
                const float s1 = (float) std::sin (twoPi * v.phase);
                if (tab[1]) flute += e * (s1 + 0.12f * (float) std::sin (2.0 * twoPi * v.phase));
                if (tab[2]) flute += e * 0.8f * (float) std::sin (2.0 * twoPi * v.phase);
            }
            if (tab[3]) strings += e * 0.5f * (saw (v.phase, dt) + saw (v.phaseDetune, dt * 1.006));
            if (tab[4]) trumpet += e * pulse (v.phase, dt, 0.35);
            if (tab[5]) oboe    += e * pulse (v.phase, dt, 0.14);
        }

        stringsLp += 0.35f * (strings - stringsLp);
        float mix = 0.45f * sub + 0.45f * flute + 0.30f * stringsLp
                  + 0.55f * trumpetFilter.bandpass (trumpet) + 0.45f * oboeFilter.bandpass (oboe);
        mix *= 0.5f;
        brightLp += brightCoef * (mix - brightLp);
        out[i] = brightLp;
    }
}
