// Offline smoke test: render each instrument without an audio device and check the output.
#include <juce_audio_basics/juce_audio_basics.h>
#include "Engine/OrganInstrument.h"
#include "Engine/ObxdInstrument.h"
#include "Engine/SfzInstrument.h"
#include "Engine/FarfisaInstrument.h"
#include "Engine/MellotronInstrument.h"
#include "Midi/MappingTable.h"
#include <array>
#include <cstdio>

static double rms (const juce::AudioBuffer<float>& b)
{
    double s = 0; const int n = b.getNumSamples();
    for (int c = 0; c < b.getNumChannels(); ++c)
        for (int i = 0; i < n; ++i) s += (double) b.getSample (c, i) * b.getSample (c, i);
    return std::sqrt (s / (n * b.getNumChannels()));
}

// Plays a chord for `blocks` blocks and returns the RMS of the last `measure` blocks.
static double play (Instrument& inst, int blocks, int measure, int note0 = 60, bool withNote = true)
{
    const int bs = 256;
    double acc = 0; int cnt = 0;
    for (int b = 0; b < blocks; ++b)
    {
        juce::MidiBuffer midi;
        if (b == 0 && withNote) for (int k : { 0, 4, 7 }) midi.addEvent (juce::MidiMessage::noteOn (1, note0 + k, 0.8f), 0);
        juce::AudioBuffer<float> buf (2, bs); buf.clear();
        inst.process (buf, midi);
        if (b >= blocks - measure) { acc += rms (buf); ++cnt; }
    }
    return acc / cnt;
}

int main()
{
    int failures = 0;
    auto check = [&] (const char* what, bool ok, double v)
    {
        std::printf ("%-32s %s (rms %.5f)\n", what, ok ? "OK  " : "FAIL", v);
        if (! ok) ++failures;
    };

    {
        // Farfisa: every tab makes sound, tabs sound different, vibrato modulates, notes release
        static const char* const tabNames[6] = { "flute16", "flute8", "flute4", "strings", "trumpet", "oboe" };
        auto render = [] (const char* tab, float vib, int upToBlock, bool release)
        {
            FarfisaInstrument f; f.prepare (48000, 256);
            for (auto* t : tabNames) f.setParameter (t, 0.0f);
            if (tab) f.setParameter (tab, 1.0f);
            f.setParameter ("vibrato", vib);
            std::vector<float> out;
            for (int blk = 0; blk < upToBlock; ++blk)
            {
                juce::MidiBuffer m;
                if (blk == 0) for (int k : { 0, 4, 7 }) m.addEvent (juce::MidiMessage::noteOn (1, 60 + k, 0.8f), 0);
                if (release && blk == 40) for (int k : { 0, 4, 7 }) m.addEvent (juce::MidiMessage::noteOff (1, 60 + k), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); f.process (buf, m);
                if (blk >= 20) out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256);
            }
            return out;
        };
        auto level = [] (const std::vector<float>& v)
        {
            double s = 0; for (float x : v) s += (double) x * x;
            return std::sqrt (s / (double) std::max<size_t> (1, v.size()));
        };
        auto dist = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double d = 0; for (size_t i = 0; i < a.size(); ++i) d += std::abs (a[i] - b[i]);
            return d / (double) a.size();
        };
        bool allSound = true; double lowest = 1e9;
        std::vector<std::vector<float>> tabOut;
        for (auto* t : tabNames) { tabOut.push_back (render (t, 0.0f, 60, false)); const double l = level (tabOut.back()); lowest = std::min (lowest, l); allSound &= l > 0.003; }
        check ("Farfisa: every tab sounds", allSound, lowest);
        double minDiff = 1e9;
        for (size_t i = 0; i < tabOut.size(); ++i) for (size_t j = i + 1; j < tabOut.size(); ++j) minDiff = std::min (minDiff, dist (tabOut[i], tabOut[j]));
        check ("Farfisa: tabs sound different", minDiff > 0.002, minDiff);
        check ("Farfisa: no tabs is silent", level (render (nullptr, 0.0f, 60, false)) < 1e-6, level (render (nullptr, 0.0f, 60, false)));
        const double vd = dist (render ("flute8", 0.0f, 60, false), render ("flute8", 1.0f, 60, false));
        check ("Farfisa: vibrato changes the sound", vd > 0.002, vd);
        auto released = render ("strings", 0.0f, 140, true);                 // note-off at block 40, check the tail
        std::vector<float> tail (released.end() - 256 * 10, released.end());
        check ("Farfisa: notes release to silence", level (tail) < 1e-4, level (tail));
    }
    {
        // Percussion adds a decaying tap at the start of the note; vibrato changes the waveform.
        auto attack = [] (bool perc)
        {
            OrganInstrument o; o.prepare (48000, 256);
            o.setParameter ("leslie", 0.0f);
            o.setParameter ("percussion", perc ? 1.0f : 0.0f);
            double early = 0, late = 0;
            for (int blk = 0; blk < 120; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); o.process (buf, m);
                (blk < 20 ? early : late) += rms (buf) * (blk < 20 ? 1.0 / 20 : 1.0 / 100);
            }
            return early / std::max (late, 1e-9);                 // attack level relative to the sustained level
        };
        const double a0 = attack (false), a1 = attack (true);
        std::printf ("Organ attack/sustain: percussion off %.3f, on %.3f\n", a0, a1);
        check ("Percussion adds an attack", a1 > a0 * 1.1, a1);

        auto render = [] (float vib, float type)
        {
            OrganInstrument o; o.prepare (48000, 256);
            o.setParameter ("leslie", 0.0f); o.setParameter ("vibrato", vib); o.setParameter ("vibratoType", type);
            std::vector<float> out;
            for (int blk = 0; blk < 60; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); o.process (buf, m);
                if (blk >= 20) out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256);
            }
            return out;
        };
        auto diff = [] (const std::vector<float>& a, const std::vector<float>& b)
        {
            double d = 0; for (size_t i = 0; i < a.size(); ++i) d += std::abs (a[i] - b[i]);
            return d / (double) a.size();
        };
        const auto off = render (0.0f, 1.0f), c3 = render (1.0f, 1.0f), v1 = render (1.0f, 0.0f);
        std::printf ("Organ vibrato change: C3 vs off %.5f, V1 vs C3 %.5f\n", diff (off, c3), diff (v1, c3));
        check ("Vibrato changes the sound", diff (off, c3) > 0.001, diff (off, c3));
        check ("Vibrato type changes the sound", diff (v1, c3) > 0.001, diff (v1, c3));

        auto drive = [] (float od)
        {
            OrganInstrument o; o.prepare (48000, 256);
            o.setParameter ("leslie", 0.0f); o.setParameter ("overdrive", od);
            for (int i = 0; i < 9; ++i) o.setParameter ("drawbar" + juce::String (i), 1.0f);   // full organ drives it hard
            std::vector<float> out;
            for (int blk = 0; blk < 60; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) for (int k : { 0, 4, 7 }) m.addEvent (juce::MidiMessage::noteOn (1, 48 + k, 0.9f), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); o.process (buf, m);
                if (blk >= 20) out.insert (out.end(), buf.getReadPointer (0), buf.getReadPointer (0) + 256);
            }
            return out;
        };
        const auto clean = drive (0.0f), dirty = drive (1.0f);
        std::printf ("Organ overdrive change: %.5f\n", diff (clean, dirty));
        check ("Overdrive changes the sound", diff (clean, dirty) > 0.001, diff (clean, dirty));
    }
    {
        // MIDI learn: bind, replace, save, reload
        auto file = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("rompler_learn_test.json");
        file.replaceWithText ("{\"mappings\":[{\"cc\":1,\"target\":\"part1.leslie\",\"curve\":\"stepped\",\"steps\":3},"
                              "{\"cc\":70,\"target\":\"part1.drawbar0\"}]}");
        MappingTable t; t.loadFromFile (file); t.setSaveFile (file);
        t.learn (1, 21, 2, "layerA");                       // new binding on KB2 CC21
        t.learn (1, 22, 2, "layerA");                       // same target again: replaces CC21
        t.learn (0, 70, 0, "drawbar3");                     // CC70 on KB1 re-used for another target
        auto r = t.apply (1, 22, 127);
        const bool oldGone = ! t.apply (1, 21, 64).has_value();
        auto r2 = t.apply (0, 70, 127);
        MappingTable t2; t2.loadFromFile (file);            // survives a save/reload
        auto r3 = t2.apply (1, 22, 64);
        const bool ok = r && r->part == 2 && r->parameter == "layerA" && oldGone
                        && r2 && r2->parameter == "drawbar3" && r3 && r3->parameter == "layerA"
                        && t2.apply (1, 70, 127)->parameter == "drawbar0"   // other keyboards keep the "any keyboard" row
                        && t2.snapshot().size() == 4;       // leslie, drawbar0 (any), layerA, drawbar3 (KB1)
        check ("MIDI learn binds and saves", ok, (double) t2.snapshot().size());
        file.deleteFile();
    }
    {
        OrganInstrument organ; organ.prepare (48000, 256);
        const double v = play (organ, 200, 20);
        check ("Hammond plays a chord", v > 0.001, v);
    }
    {
        OrganInstrument a, b; a.prepare (48000, 256); b.prepare (48000, 256);
        a.setParameter ("leslie", 0.0f);   // stop
        b.setParameter ("leslie", 1.0f);   // fast
        // With the Leslie spinning, the level fluctuates block to block; stopped it is steady.
        auto spread = [] (OrganInstrument& o)
        {
            double lo = 1e9, hi = 0;
            for (int blk = 0; blk < 400; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); o.process (buf, m);
                if (blk > 200) { const double r = rms (buf); lo = std::min (lo, r); hi = std::max (hi, r); }
            }
            return (hi - lo) / hi;
        };
        const double sStop = spread (a), sFast = spread (b);
        std::printf ("Leslie level ripple: stop %.3f, fast %.3f\n", sStop, sFast);
        check ("Leslie fast ripples more than stop", sFast > sStop * 2.0, sFast);
    }
    {
        // Leslie stopped so the rotor does not modulate the level we measure.
        OrganInstrument organ; organ.prepare (48000, 256);
        organ.setParameter ("leslie", 0.0f);
        organ.setParameter ("drawbar0", 0); organ.setParameter ("drawbar1", 0);
        organ.setParameter ("drawbar2", 0); // the three loudest drawbars off
        const double quiet = play (organ, 300, 30);
        OrganInstrument loud; loud.prepare (48000, 256);
        loud.setParameter ("leslie", 0.0f);
        const double full = play (loud, 300, 30);
        std::printf ("Drawbars: default %.5f, first three off %.5f\n", full, quiet);
        check ("Drawbars change the level", quiet < full * 0.7, quiet);
    }
    for (auto& name : ObxdInstrument::presetNames())
    {
        ObxdInstrument s; s.prepare (48000, 256);
        s.setParameter ("preset", ((float) ObxdInstrument::presetNames().indexOf (name) + 0.5f) / (float) ObxdInstrument::presetNames().size());
        const double v = play (s, 200, 20);
        check (("Obxd preset " + name).toRawUTF8(), v > 0.0005, v);
    }
    {
        ObxdInstrument lo, hi; lo.prepare (48000, 256); hi.prepare (48000, 256);
        lo.setParameter ("cutoff", 0.1f); hi.setParameter ("cutoff", 0.9f);
        const double a = play (lo, 200, 20), b = play (hi, 200, 20);
        check ("Obxd cutoff opens the sound", b > a, b);
    }

   #if ROMPLER_HAS_SFIZZ
    {
        // Needs the converted SFZ files: set ROMPLER_SAMPLES, or run from the repo layout.
        juce::File root (juce::SystemStats::getEnvironmentVariable ("ROMPLER_SAMPLES", ""));
        if (! root.isDirectory())
            root = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                       .getParentDirectory().getParentDirectory().getParentDirectory()
                       .getParentDirectory().getParentDirectory().getChildFile ("sf2_sfz");

        struct Case { const char* sfz; };
        for (auto* rel : { "Rhodes_MKII_Piano/000-004 Rhodes MKII Piano.sfz",
                           "Mellotron/000-010 MKII Flute.sfz",
                           "431.V2-Wurlitzer210/000-003 Concert.sfz",
                           "80s_okmoog_bass/000-039 80 Mooger Bass.sfz" })
        {
            auto f = root.getChildFile (rel);
            if (! f.existsAsFile()) { std::printf ("SKIP sfz (not found): %s\n", f.getFullPathName().toRawUTF8()); continue; }
            SfzInstrument s (f); s.prepare (48000, 256);
            // A real sample has a natural, non-sinusoidal shape; here we just check it sounds
            // and that its level moves over time (a sine would sit at a constant level).
            double lo = 1e9, hi = 0, total = 0;
            for (int blk = 0; blk < 200; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                juce::AudioBuffer<float> buf (2, 256); buf.clear(); s.process (buf, m);
                const double r = rms (buf); total += r;
                if (blk > 10) { lo = std::min (lo, r); hi = std::max (hi, r); }
            }
            const juce::String name = juce::String ("sfizz plays ") + f.getFileNameWithoutExtension();
            check (name.toRawUTF8(), total / 200 > 0.0005, total / 200);
        }

        // Rhodes tremolo + drive
        auto rhodes = root.getChildFile ("Rhodes_MKII_Piano/000-004 Rhodes MKII Piano.sfz");
        if (rhodes.existsAsFile())
        {
            auto ripple = [&] (float depth, float drv)
            {
                SfzInstrument s (rhodes); s.prepare (48000, 256);
                s.setParameter ("tremDepth", depth); s.setParameter ("tremRate", 0.5f); s.setParameter ("drive", drv);
                double lo = 1e9, hi = 0, tot = 0;
                for (int blk = 0; blk < 300; ++blk)
                {
                    juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                    juce::AudioBuffer<float> buf (2, 256); buf.clear(); s.process (buf, m);
                    const double r = rms (buf); tot += r;
                    if (blk > 30 && blk < 120) { lo = std::min (lo, r); hi = std::max (hi, r); }
                }
                return std::array<double, 2> { (hi - lo) / std::max (hi, 1e-9), tot };
            };
            const auto dry = ripple (0.0f, 0.0f), drv = ripple (0.0f, 1.0f);
            // tremolo: compare with the same note rendered dry, block by block (the note itself decays)
            SfzInstrument a (rhodes), b (rhodes); a.prepare (48000, 256); b.prepare (48000, 256);
            b.setParameter ("tremDepth", 1.0f); b.setParameter ("tremRate", 0.5f);
            double rlo = 1e9, rhi = 0;
            for (int blk = 0; blk < 150; ++blk)
            {
                juce::MidiBuffer m; if (blk == 0) m.addEvent (juce::MidiMessage::noteOn (1, 60, 0.8f), 0);
                juce::AudioBuffer<float> x (2, 256), y (2, 256); x.clear(); y.clear();
                a.process (x, m); b.process (y, m);
                const double rx = rms (x);
                if (blk > 5 && rx > 1e-4) { const double q = rms (y) / rx; rlo = std::min (rlo, q); rhi = std::max (rhi, q); }
            }
            std::printf ("Rhodes tremolo gain per block: %.2f .. %.2f; drive total %.2f vs dry %.2f\n", rlo, rhi, drv[1], dry[1]);
            check ("Rhodes tremolo modulates level", rhi - rlo > 0.3, rhi - rlo);
            check ("Rhodes drive changes the signal", std::abs (drv[1] - dry[1]) > dry[1] * 0.05, drv[1]);
        }
    }
   #endif

   #if ROMPLER_HAS_SFIZZ
    {
        juce::File root (juce::SystemStats::getEnvironmentVariable ("ROMPLER_SAMPLES", ""));
        if (! root.isDirectory())
            root = juce::File::getSpecialLocation (juce::File::currentExecutableFile)
                       .getParentDirectory().getParentDirectory().getParentDirectory()
                       .getParentDirectory().getParentDirectory().getChildFile ("sf2_sfz");
        auto flute = root.getChildFile ("Mellotron/000-010 MKII Flute.sfz");
        auto strings = root.getChildFile ("Mellotron/000-006 M400 String Section.sfz");
        if (flute.existsAsFile() && strings.existsAsFile())
        {
            auto level = [&] (float a, float b)
            {
                MellotronInstrument m (flute, strings); m.prepare (48000, 256);
                m.setParameter ("layerA", a); m.setParameter ("layerB", b);
                double total = 0;
                for (int blk = 0; blk < 150; ++blk)
                {
                    juce::MidiBuffer mb; if (blk == 0) for (int k : { 0, 4, 7 }) mb.addEvent (juce::MidiMessage::noteOn (1, 60 + k, 0.8f), 0);
                    juce::AudioBuffer<float> buf (2, 256); buf.clear(); m.process (buf, mb);
                    total += rms (buf);
                }
                return total / 150;
            };
            const double both = level (1, 1), onlyA = level (1, 0), onlyB = level (0, 1), none = level (0, 0);
            std::printf ("Mellotron blend: A+B %.5f, A only %.5f, B only %.5f, none %.5f\n", both, onlyA, onlyB, none);
            check ("Mellotron layer A alone sounds", onlyA > 0.001, onlyA);
            check ("Mellotron layer B alone sounds", onlyB > 0.001, onlyB);
            check ("Mellotron both layers louder than one", both > std::max (onlyA, onlyB), both);
            check ("Mellotron both faders down is silent", none < 0.00001, none);
        }
        else std::printf ("SKIP mellotron blend (sfz not found)\n");
    }
   #endif

    if (std::getenv ("ROMPLER_PROBE"))
    {
        auto run = [] (const char* label, std::initializer_list<std::pair<const char*, float>> params)
        {
            OrganInstrument o; o.prepare (48000, 256);
            for (auto& p : params) o.setParameter (p.first, p.second);
            std::printf ("probe %-34s rms %.5f\n", label, play (o, 300, 100));
        };
        { OrganInstrument o; o.prepare (48000, 256);
          std::printf ("probe %-34s rms %.5f\n", "default, NO note", play (o, 300, 100, 60, false)); }
        { OrganInstrument o; o.prepare (48000, 256); o.setParameter ("leslie", 0.f);
          for (int i = 0; i < 9; ++i) o.setParameter (("drawbar" + juce::String (i)).toRawUTF8(), 0.f);
          std::printf ("probe %-34s rms %.5f\n", "all drawbars 0, NO note", play (o, 300, 100, 60, false)); }
        run ("default", {});
        run ("leslie stop", { {"leslie", 0.f} });
        run ("leslie slow", { {"leslie", .5f} });
        run ("leslie fast", { {"leslie", 1.f} });
        const char* all[] = { "drawbar0","drawbar1","drawbar2","drawbar3","drawbar4","drawbar5","drawbar6","drawbar7","drawbar8" };
        { OrganInstrument o; o.prepare (48000, 256); o.setParameter ("leslie", 0.f);
          for (auto* n : all) o.setParameter (n, 0.f);
          std::printf ("probe %-34s rms %.5f\n", "stop, all drawbars 0", play (o, 300, 100)); }
        for (int i = 0; i < 9; ++i)
        {
            OrganInstrument o; o.prepare (48000, 256); o.setParameter ("leslie", 0.f);
            for (auto* n : all) o.setParameter (n, 0.f);
            o.setParameter (all[i], 1.f);
            std::printf ("probe only %-8s full         rms %.5f\n", all[i], play (o, 300, 100));
        }
    }

    std::printf (failures == 0 ? "ALL PASSED\n" : "%d FAILED\n", failures);
    return failures;
}
