#include "StutterEngine.h"

namespace
{
    template <typename P>
    void runChunks (P& p, juce::AudioBuffer<float>& buf, size_t chunk = 512)
    {
        juce::dsp::AudioBlock<float> block (buf);
        for (size_t pos = 0; pos < block.getNumSamples(); pos += chunk)
        {
            const auto n = std::min (chunk, block.getNumSamples() - pos);
            auto sub = block.getSubBlock (pos, n);
            juce::dsp::ProcessContextReplacing<float> ctx (sub);
            p.process (ctx);
        }
    }

    float peakOf (const juce::AudioBuffer<float>& b) { return b.getMagnitude (0, b.getNumSamples()); }
}

int StutterEngine::stepSamples (const StutterSettings& s)
{
    const double bpm = s.bpm > 20.0 ? s.bpm : 120.0;
    return juce::jmax (64, (int) std::round (s.sampleRate * 60.0 / bpm * s.noteFraction));
}

juce::AudioBuffer<float> StutterEngine::render (const juce::AudioBuffer<float>& word, const StutterSettings& s)
{
    const int wordLen = word.getNumSamples();
    if (wordLen < 128 || word.getNumChannels() < 1)
        return {};

    const double sr       = s.sampleRate;
    const int    step     = stepSamples (s);
    const int    reps     = juce::jlimit (1, 16, s.repeats);
    const int    sliceLen = juce::jmin (step, wordLen);
    const int    stutLen  = step * reps;
    const int    total    = stutLen + wordLen;
    const int    fadeOut  = juce::jmin (sliceLen / 4, (int) (0.004 * sr));
    const int    fadeInS  = juce::jmin (sliceLen / 8, (int) (0.002 * sr));

    auto sample = [&] (int ch, int i)
    {
        return word.getSample (juce::jmin (ch, word.getNumChannels() - 1), i);
    };

    // 1) Repeticiones sobre la rejilla
    juce::AudioBuffer<float> stut (2, stutLen);
    stut.clear();

    for (int r = 0; r < reps; ++r)
    {
        const float g   = repeatGain (r, reps, s.fadeIn);
        const float pan = repeatPan (r, reps, s.panMode, s.panWidth);
        const float gL  = g * (pan > 0.0f ? 1.0f - pan : 1.0f);
        const float gR  = g * (pan < 0.0f ? 1.0f + pan : 1.0f);
        const int   off = r * step;

        for (int i = 0; i < sliceLen; ++i)
        {
            float env = 1.0f;
            if (i < fadeInS)             env = (float) i / (float) juce::jmax (1, fadeInS);
            if (i >= sliceLen - fadeOut) env = juce::jmin (env, (float) (sliceLen - 1 - i) / (float) juce::jmax (1, fadeOut));
            stut.setSample (0, off + i, sample (0, i) * gL * env);
            stut.setSample (1, off + i, sample (1, i) * gR * env);
        }
    }

    // 2) Efectos sobre el stutter
    const juce::dsp::ProcessSpec spec { sr, 512, 2 };

    if (s.phone)
    {
        using Dup = juce::dsp::ProcessorDuplicator<juce::dsp::IIR::Filter<float>, juce::dsp::IIR::Coefficients<float>>;
        Dup hp (juce::dsp::IIR::Coefficients<float>::makeHighPass (sr, 500.0f, 0.9f));
        Dup lp (juce::dsp::IIR::Coefficients<float>::makeLowPass  (sr, 3400.0f, 0.9f));
        hp.prepare (spec);
        lp.prepare (spec);
        runChunks (hp, stut);
        runChunks (lp, stut);
        stut.applyGain (1.5f);
    }

    if (s.chorus)
    {
        juce::dsp::Chorus<float> ch;
        ch.prepare (spec);
        ch.setRate (0.9f);
        ch.setDepth (0.5f);
        ch.setCentreDelay (8.0f);
        ch.setFeedback (0.0f);
        ch.setMix (0.5f);
        runChunks (ch, stut);
    }

    if (s.backverb)
    {
        // invertir -> reverb -> invertir: la cola crece hacia cada repeticion (y hacia la palabra)
        const int tail  = (int) (1.2 * sr);
        const int x2Len = stutLen + sliceLen;
        juce::AudioBuffer<float> x2 (2, x2Len + tail);
        x2.clear();
        for (int ch = 0; ch < 2; ++ch)
        {
            x2.copyFrom (ch, 0, stut, ch, 0, stutLen);
            for (int i = 0; i < sliceLen; ++i)
                x2.setSample (ch, stutLen + i, sample (ch, i) * 0.8f);
            std::reverse (x2.getWritePointer (ch), x2.getWritePointer (ch) + x2Len);
        }

        juce::Reverb rev;
        juce::Reverb::Parameters p;
        p.roomSize = 0.85f; p.damping = 0.45f; p.wetLevel = 1.0f; p.dryLevel = 0.0f; p.width = 1.0f; p.freezeMode = 0.0f;
        rev.setParameters (p);
        rev.setSampleRate (sr);
        rev.processStereo (x2.getWritePointer (0), x2.getWritePointer (1), x2.getNumSamples());

        for (int ch = 0; ch < 2; ++ch)
            std::reverse (x2.getWritePointer (ch), x2.getWritePointer (ch) + x2.getNumSamples());
        // ahora la cola esta en [0, tail) y la region del stutter en [tail, tail + stutLen)

        const float stutPeak = peakOf (stut);
        float wetPeak = 0.0f;
        for (int ch = 0; ch < 2; ++ch)
            wetPeak = juce::jmax (wetPeak, x2.getMagnitude (ch, tail, stutLen));

        if (wetPeak > 1.0e-6f)
        {
            const float wetGain = 0.55f * stutPeak / wetPeak;
            for (int ch = 0; ch < 2; ++ch)
                stut.addFrom (ch, 0, x2, ch, tail, stutLen, wetGain);
        }
    }

    // 3) Montaje final
    juce::AudioBuffer<float> out (2, total);
    out.clear();
    const int f = juce::jmin (wordLen / 8, (int) (0.002 * sr));
    for (int ch = 0; ch < 2; ++ch)
    {
        out.copyFrom (ch, 0, stut, ch, 0, stutLen);
        for (int i = 0; i < wordLen; ++i)
        {
            float env = 1.0f;
            if (i < f)            env = (float) i / (float) juce::jmax (1, f);
            if (i >= wordLen - f) env = juce::jmin (env, (float) (wordLen - 1 - i) / (float) juce::jmax (1, f));
            out.setSample (ch, stutLen + i, sample (ch, i) * env);
        }
    }

    const float pk = peakOf (out);
    if (pk > 0.98f)
        out.applyGain (0.98f / pk);

    return out;
}
