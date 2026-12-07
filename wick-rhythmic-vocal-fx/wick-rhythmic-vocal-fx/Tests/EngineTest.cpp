#include "StutterEngine.h"
#include <cstdio>

static bool finiteAndBounded (const juce::AudioBuffer<float>& b)
{
    for (int ch = 0; ch < b.getNumChannels(); ++ch)
        for (int i = 0; i < b.getNumSamples(); ++i)
        {
            const float v = b.getSample (ch, i);
            if (! std::isfinite (v) || std::abs (v) > 1.0f) return false;
        }
    return true;
}

int main()
{
    const double sr = 48000.0;
    juce::AudioBuffer<float> word (2, (int) (0.6 * sr));
    for (int i = 0; i < word.getNumSamples(); ++i)
    {
        const float env = std::exp (-3.0f * (float) i / (float) word.getNumSamples());
        const float v = 0.8f * env * std::sin (2.0f * juce::MathConstants<float>::pi * 220.0f * (float) i / (float) sr);
        word.setSample (0, i, v); word.setSample (1, i, v);
    }

    int failures = 0, cases = 0;
    for (int reps : { 2, 4, 8 })
        for (double frac : { 0.125, 0.25, 0.5, 1.0 })
            for (int mask = 0; mask < 8; ++mask)
            {
                StutterSettings s;
                s.repeats = reps; s.noteFraction = frac; s.sampleRate = sr; s.bpm = 140.0;
                s.fadeIn = 0.6f; s.panMode = mask % 3; s.panWidth = 0.8f;
                s.phone = (mask & 1) != 0; s.chorus = (mask & 2) != 0; s.backverb = (mask & 4) != 0;

                auto out = StutterEngine::render (word, s);
                const int expected = StutterEngine::stepSamples (s) * reps + word.getNumSamples();
                const bool ok = out.getNumChannels() == 2 && out.getNumSamples() == expected && finiteAndBounded (out)
                                && out.getMagnitude (0, out.getNumSamples()) > 0.05f;
                ++cases;
                if (! ok) { ++failures; std::printf ("FAIL reps=%d frac=%.3f mask=%d len=%d expected=%d\n", reps, frac, mask, out.getNumSamples(), expected); }
            }

    juce::AudioBuffer<float> tiny (2, 16);
    StutterSettings s; s.sampleRate = sr;
    if (StutterEngine::render (tiny, s).getNumSamples() != 0) { ++failures; std::printf ("FAIL tiny\n"); }

    juce::AudioBuffer<float> mono (1, 20000);
    for (int i = 0; i < 20000; ++i) mono.setSample (0, i, 0.5f * std::sin (0.05f * (float) i));
    auto m = StutterEngine::render (mono, s);
    if (m.getNumChannels() != 2 || m.getNumSamples() == 0) { ++failures; std::printf ("FAIL mono\n"); }

    std::printf (failures == 0 ? "ALL OK (%d cases)\n" : "%d FAILURES\n", failures == 0 ? cases : failures);
    return failures == 0 ? 0 : 1;
}
