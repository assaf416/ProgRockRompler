#include "Part.h"
#include "SineInstrument.h"

Part::Part()
{
    instrument = std::make_unique<SineInstrument>();
    descriptor.kind = "sampler";
}

const char* Part::fxTypeName (int t)
{
    switch (t) {
        case kFxTremolo: return "TREM";
        case kFxChorus:  return "CHO";
        case kFxPhaser:  return "PHA";
        case kFxDelay:   return "DLY";
        case kFxReverb:  return "VERB";
        default:         return "---";
    }
}

void Part::prepare (double sr, int block)
{
    sampleRate = sr; blockSize = block;
    collector.reset (sr);
    partBuf.setSize (2, block);

    const int fxBufSize = (int)(sr * 2.0) + 64;
    for (auto& st : fxState)
    {
        st.bufL.assign ((size_t) fxBufSize, 0.0f);
        st.bufR.assign ((size_t) fxBufSize, 0.0f);
        st.writePos = 0;
        st.phase = 0.0;
        st.depthSmoothed = 0.0f;
        st.lastType = -1;
        st.reverb.setSampleRate (sr);
        st.reverb.reset();
    }

    std::lock_guard<std::mutex> g (lock);
    if (instrument) instrument->prepare (sr, block);
}

void Part::addMidi (const juce::MidiMessage& m)
{
    auto copy = m;
    copy.setTimeStamp (juce::Time::getMillisecondCounterHiRes() * 0.001);
    collector.addMessageToQueue (copy);
}

void Part::process (juce::AudioBuffer<float>& buffer)
{
    juce::MidiBuffer midi;
    const int n = buffer.getNumSamples();
    collector.removeNextBlockOfMessages (midi, n);

    std::unique_lock<std::mutex> g (lock, std::try_to_lock);
    if (! g.owns_lock() || ! instrument) return;

    // Render instrument into an isolated buffer.
    partBuf.setSize (2, n, false, false, true);
    partBuf.clear();
    instrument->process (partBuf, midi);

    // Apply FX chain (in-place on partBuf, before pan).
    applyFx (0, partBuf, n);
    applyFx (1, partBuf, n);

    const float p = pan.load();
    const float lGain = std::cos (p * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
    const float rGain = std::sin (p * juce::MathConstants<float>::halfPi) * juce::MathConstants<float>::sqrt2;
    for (int c = 0; c < buffer.getNumChannels(); ++c)
    {
        const float gain = (c == 0) ? lGain : rGain;
        buffer.addFrom (c, 0, partBuf, juce::jmin (c, 1), 0, n, gain);
    }
}

void Part::setInstrument (std::unique_ptr<Instrument> inst, const PartDescriptor& d)
{
    if (inst) inst->prepare (sampleRate, blockSize);
    {
        std::lock_guard<std::mutex> g (lock);
        instrument = std::move (inst);
        descriptor = d;
    }
    {
        const juce::ScopedLock sl (paramLock);
        params.clear();
    }
    ++version;
}

void Part::setParameter (const juce::String& id, float v)
{
    {
        const juce::ScopedLock sl (paramLock);
        params[id] = v;
    }
    if (id == "pan")     { pan = v; return; }
    if (id == "fx0Type") { fxCtrl[0].type  = juce::roundToInt (v); return; }
    if (id == "fx0Depth"){ fxCtrl[0].depth = v; return; }
    if (id == "fx1Type") { fxCtrl[1].type  = juce::roundToInt (v); return; }
    if (id == "fx1Depth"){ fxCtrl[1].depth = v; return; }
    if (instrument) instrument->setParameter (id, v);
}

float Part::getParameter (const juce::String& id, float def) const
{
    const juce::ScopedLock sl (paramLock);
    auto it = params.find (id);
    return it != params.end() ? it->second : def;
}

void Part::forgetParameter (const juce::String& id)
{
    const juce::ScopedLock sl (paramLock);
    params.erase (id);
}

std::map<juce::String, float> Part::getAllParameters() const
{
    const juce::ScopedLock sl (paramLock);
    return params;
}

void Part::panic()
{
    for (int ch = 1; ch <= 16; ++ch)
    {
        addMidi (juce::MidiMessage::allNotesOff (ch));
        addMidi (juce::MidiMessage::allSoundOff (ch));
    }
}

PartDescriptor Part::getDescriptor() const
{
    std::lock_guard<std::mutex> g (lock);
    return descriptor;
}

juce::String Part::getInstrumentName() const
{
    std::lock_guard<std::mutex> g (lock);
    return instrument ? instrument->getName() : juce::String();
}

// --- FX DSP -------------------------------------------------------------------

void Part::applyFx (int slot, juce::AudioBuffer<float>& buf, int n)
{
    const int type = fxCtrl[slot].type.load();
    auto& st = fxState[slot];

    if (type != st.lastType)
    {
        st.phase = 0.0;
        st.depthSmoothed = 0.0f;
        st.writePos = 0;
        for (auto& a : st.apL) a.reset();
        for (auto& a : st.apR) a.reset();
        st.reverb.reset();
        st.lastType = type;
    }
    if (type == kFxNone) return;

    const float depthTarget = fxCtrl[slot].depth.load();
    const float smooth = 1.0f - std::exp (-1.0f / (float)(sampleRate * 0.005));

    float* l = buf.getWritePointer (0);
    float* r = buf.getNumChannels() > 1 ? buf.getWritePointer (1) : buf.getWritePointer (0);

    if (type == kFxTremolo)
    {
        const double inc = juce::MathConstants<double>::twoPi * 5.0 / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            st.depthSmoothed += (depthTarget - st.depthSmoothed) * smooth;
            const float lfo = 0.5f * (1.0f - (float) std::cos (st.phase));
            const float g = 1.0f - st.depthSmoothed * 0.9f * lfo;
            l[i] *= g;  r[i] *= g;
            st.phase += inc;
            if (st.phase >= juce::MathConstants<double>::twoPi)
                st.phase -= juce::MathConstants<double>::twoPi;
        }
    }
    else if (type == kFxChorus)
    {
        const int bufSize = (int) st.bufL.size();
        const double inc = juce::MathConstants<double>::twoPi * 0.5 / sampleRate;
        const float centre = (float)(sampleRate * 0.015);
        const float maxMod = (float)(sampleRate * 0.006);

        for (int i = 0; i < n; ++i)
        {
            st.depthSmoothed += (depthTarget - st.depthSmoothed) * smooth;
            st.bufL[st.writePos] = l[i];
            st.bufR[st.writePos] = r[i];

            const float lfoL = (float) std::sin (st.phase);
            const float lfoR = (float) std::cos (st.phase);
            st.phase += inc;
            if (st.phase >= juce::MathConstants<double>::twoPi)
                st.phase -= juce::MathConstants<double>::twoPi;

            auto readAt = [&](std::vector<float>& b, float delay) -> float
            {
                float rp = (float) st.writePos - delay;
                while (rp < 0.0f) rp += (float) bufSize;
                const int i0 = (int) rp % bufSize;
                const float frac = rp - (float)(int) rp;
                return b[i0] + frac * (b[(i0 + 1) % bufSize] - b[i0]);
            };
            const float dL = centre + lfoL * maxMod * st.depthSmoothed;
            const float dR = centre + lfoR * maxMod * st.depthSmoothed;
            const float mix = st.depthSmoothed * 0.6f;
            l[i] = l[i] * (1.0f - mix) + readAt (st.bufL, dL) * mix;
            r[i] = r[i] * (1.0f - mix) + readAt (st.bufR, dR) * mix;

            if (++st.writePos >= bufSize) st.writePos = 0;
        }
    }
    else if (type == kFxPhaser)
    {
        const double inc = juce::MathConstants<double>::twoPi * 0.7 / sampleRate;
        for (int i = 0; i < n; ++i)
        {
            st.depthSmoothed += (depthTarget - st.depthSmoothed) * smooth;
            const float lfo = 0.5f * (1.0f + (float) std::sin (st.phase));
            st.phase += inc;
            if (st.phase >= juce::MathConstants<double>::twoPi)
                st.phase -= juce::MathConstants<double>::twoPi;

            const float a = 0.1f + lfo * 0.85f * st.depthSmoothed;
            for (auto& ap : st.apL) ap.a = a;
            for (auto& ap : st.apR) ap.a = a;

            float xL = l[i], xR = r[i];
            for (auto& ap : st.apL) xL = ap.process (xL);
            for (auto& ap : st.apR) xR = ap.process (xR);

            const float mix = st.depthSmoothed * 0.7f;
            l[i] = l[i] * (1.0f - mix) + xL * mix;
            r[i] = r[i] * (1.0f - mix) + xR * mix;
        }
    }
    else if (type == kFxDelay)
    {
        const int bufSize = (int) st.bufL.size();
        const int delayTime = juce::jmin ((int)(sampleRate * 0.4), bufSize - 1);
        const float feedback = 0.4f + depthTarget * 0.3f;

        for (int i = 0; i < n; ++i)
        {
            st.depthSmoothed += (depthTarget - st.depthSmoothed) * smooth;
            int rp = st.writePos - delayTime;
            if (rp < 0) rp += bufSize;
            const float delL = st.bufL[rp];
            const float delR = st.bufR[rp];
            st.bufL[st.writePos] = l[i] + delL * feedback;
            st.bufR[st.writePos] = r[i] + delR * feedback;
            l[i] += delL * st.depthSmoothed * 0.5f;
            r[i] += delR * st.depthSmoothed * 0.5f;
            if (++st.writePos >= bufSize) st.writePos = 0;
        }
    }
    else if (type == kFxReverb)
    {
        juce::Reverb::Parameters p;
        p.roomSize   = 0.3f + depthTarget * 0.6f;
        p.damping    = 0.5f;
        p.wetLevel   = depthTarget * 0.5f;
        p.dryLevel   = 1.0f;
        p.width      = 1.0f;
        p.freezeMode = 0.0f;
        st.reverb.setParameters (p);
        if (buf.getNumChannels() >= 2)
            st.reverb.processStereo (l, r, n);
        else
            st.reverb.processMono (l, n);
    }
}
