#include "SfzInstrument.h"

#if ROMPLER_HAS_SFIZZ
 #include <sfizz.hpp>

struct SfzInstrument::Impl
{
    sfz::Sfizz synth;
    juce::AudioBuffer<float> scratch;
};

SfzInstrument::SfzInstrument (const juce::File& f) : impl (new Impl), file (f)
{
    impl->synth.loadSfzFile (f.getFullPathName().toStdString());
}

SfzInstrument::~SfzInstrument() = default;

void SfzInstrument::prepare (double sr, int maxBlock)
{
    sampleRate = sr;
    impl->synth.setSampleRate ((float) sr);
    impl->synth.setSamplesPerBlock (maxBlock);
    impl->scratch.setSize (2, maxBlock);
    leslieDelayL.fill (0.0f);
    leslieDelayR.fill (0.0f);
    leslieWritePos = 0;
}

void SfzInstrument::process (juce::AudioBuffer<float>& buffer, const juce::MidiBuffer& midi)
{
    const int n = buffer.getNumSamples();
    const int octaveShift = (juce::roundToInt (octave.load() * 4.0f) - 2) * 12;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const int  t = meta.samplePosition;
        if (m.isNoteOn())
        {
            const int k = m.getNoteNumber();
            const int shifted = juce::jlimit (0, 127, k + octaveShift);
            noteShift[k] = shifted - k;
            impl->synth.noteOn (t, shifted, (uint8_t) m.getVelocity());
        }
        else if (m.isNoteOff())
        {
            const int k = m.getNoteNumber();
            impl->synth.noteOff (t, juce::jlimit (0, 127, k + noteShift[k]), (uint8_t) m.getVelocity());
            noteShift[k] = 0;
        }
        else if (m.isController())   impl->synth.cc         (t, m.getControllerNumber(), (uint8_t) m.getControllerValue());
        else if (m.isPitchWheel())   impl->synth.pitchWheel (t, m.getPitchWheelValue() - 8192);
    }

    impl->scratch.setSize (2, n, false, false, true);
    float* out[2] = { impl->scratch.getWritePointer (0), impl->scratch.getWritePointer (1) };
    impl->synth.renderBlock (out, (size_t) n, 1);

    float* l = impl->scratch.getWritePointer (0);
    float* r = impl->scratch.getWritePointer (1);

    // ---- Drive + tremolo ------------------------------------------------
    const float driveTarget = drive.load(), depthTarget = tremDepth.load();
    if (driveTarget > 0.0f || depthTarget > 0.0f || driveSmoothed > 0.001f || depthSmoothed > 0.001f)
    {
        const double rateHz = 0.5 + (double) tremRate.load() * 7.5;
        const double inc = juce::MathConstants<double>::twoPi * rateHz / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            driveSmoothed += (driveTarget - driveSmoothed) * 0.002f;
            depthSmoothed += (depthTarget - depthSmoothed) * 0.002f;
            if (driveSmoothed > 0.001f)
            {
                const float pre  = 1.0f + driveSmoothed * 7.0f;
                const float norm = std::pow (pre, -0.7f);
                l[i] = std::tanh (l[i] * pre) * norm;
                r[i] = std::tanh (r[i] * pre) * norm;
            }
            const float lfo  = 0.5f * (1.0f + (float) std::sin (tremPhase));
            const float gain = 1.0f - depthSmoothed * 0.8f * lfo;
            l[i] *= gain;
            r[i] *= gain;
            tremPhase += inc;
            if (tremPhase > juce::MathConstants<double>::twoPi) tremPhase -= juce::MathConstants<double>::twoPi;
        }
    }

    // ---- Phaser ---------------------------------------------------------
    const float pdTarget = phaserDepth.load();
    phaserDepthSmoothed += (pdTarget - phaserDepthSmoothed) * 0.005f;
    if (phaserDepthSmoothed > 0.001f)
    {
        const double pRateHz = 0.1 + (double) phaserRate.load() * 3.9;
        const double pInc    = juce::MathConstants<double>::twoPi * pRateHz / sampleRate;

        // Compute all-pass coefficient once per block from current LFO phase
        const double lfoVal = 0.5 * (1.0 + std::sin (phaserPhase));
        const double fc = 200.0 + lfoVal * 1800.0;
        const double t  = std::tan (juce::MathConstants<double>::pi * fc / sampleRate);
        const float  a  = (float) ((t - 1.0) / (t + 1.0));
        for (auto& stage : phaserL) stage.a = a;
        for (auto& stage : phaserR) stage.a = a;

        const float d = phaserDepthSmoothed;
        for (int i = 0; i < n; ++i)
        {
            float pl = l[i], pr = r[i];
            for (auto& stage : phaserL) pl = stage.process (pl);
            for (auto& stage : phaserR) pr = stage.process (pr);
            l[i] += d * (pl - l[i]);
            r[i] += d * (pr - r[i]);
        }
        phaserPhase += pInc * n;
        if (phaserPhase > juce::MathConstants<double>::twoPi * 1000.0)
            phaserPhase -= juce::MathConstants<double>::twoPi * 1000.0;
    }

    // ---- Leslie (rotary speaker) ----------------------------------------
    const float lspd = leslieSpeed.load();
    const double leslieTargetHz  = lspd < 0.25f ? 0.0 : (lspd < 0.75f ? 0.8 : 7.0);
    const float  leslieTargetAmp = lspd < 0.1f  ? 0.0f : 1.0f;

    if (leslieTargetAmp > 0.0f || leslieSmoothed > 0.001f || leslieCurrentHz > 0.01)
    {
        for (int i = 0; i < n; ++i)
        {
            leslieCurrentHz += (leslieTargetHz - leslieCurrentHz) * 0.0005;
            leslieSmoothed  += (leslieTargetAmp - leslieSmoothed)  * 0.001f;

            leslieDelayL[leslieWritePos] = l[i];
            leslieDelayR[leslieWritePos] = r[i];

            if (leslieSmoothed > 0.001f)
            {
                const double baseSamples = sampleRate * 0.012;        // 12 ms
                const double modSamples  = sampleRate * 0.004;        // ± 4 ms
                const double modDelay    = baseSamples + modSamples * std::sin (lesliePhase + juce::MathConstants<double>::halfPi);
                const int    readIdx     = ((leslieWritePos - juce::roundToInt (modDelay) - 1) + kLeslieDelayBuf * 8) % kLeslieDelayBuf;

                const float trem   = 1.0f - 0.3f * (float) std::sin (lesliePhase) * leslieSmoothed;
                const float wet    = 0.5f * leslieSmoothed;
                const float dry    = 1.0f - wet;
                l[i] = l[i] * dry + leslieDelayL[readIdx] * wet * trem;
                r[i] = r[i] * dry + leslieDelayR[readIdx] * wet * trem;

                lesliePhase += juce::MathConstants<double>::twoPi * leslieCurrentHz / sampleRate;
                if (lesliePhase > juce::MathConstants<double>::twoPi) lesliePhase -= juce::MathConstants<double>::twoPi;
            }

            leslieWritePos = (leslieWritePos + 1) % kLeslieDelayBuf;
        }
    }

    // ---- Mix to output --------------------------------------------------
    const float g = level.load();
    for (int c = 0; c < buffer.getNumChannels(); ++c)
        buffer.addFrom (c, 0, impl->scratch, juce::jmin (c, 1), 0, n, g);
}

#else  // ---- fallback without sfizz --------------------------------------
 #include "SineInstrument.h"

struct SfzInstrument::Impl { SineInstrument sine; };

SfzInstrument::SfzInstrument (const juce::File& f) : impl (new Impl), file (f) {}
SfzInstrument::~SfzInstrument() = default;
void SfzInstrument::prepare (double sr, int b) { sampleRate = sr; impl->sine.prepare (sr, b); }
void SfzInstrument::process (juce::AudioBuffer<float>& b, const juce::MidiBuffer& m) { impl->sine.process (b, m); }
#endif

void SfzInstrument::setParameter (const juce::String& id, float v)
{
    if      (id == "level")       level       = v;
    else if (id == "octave")      octave      = v;
    else if (id == "drive")       drive       = v;
    else if (id == "tremDepth")   tremDepth   = v;
    else if (id == "tremRate")    tremRate    = v;
    else if (id == "phaserDepth") phaserDepth = v;
    else if (id == "phaserRate")  phaserRate  = v;
    else if (id == "leslie")      leslieSpeed = v;
   #if ! ROMPLER_HAS_SFIZZ
    impl->sine.setParameter (id, v);
   #endif
}
