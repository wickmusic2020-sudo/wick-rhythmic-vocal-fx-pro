#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

namespace
{
    AudioBuffer<float> resampleBuffer (const AudioBuffer<float>& in, int len, double srcSR, double dstSR, int maxOut)
    {
        const double ratio = srcSR / dstSR;
        const int outLen = jmin (maxOut, (int) ((double) len / ratio) - 4);
        AudioBuffer<float> out (2, jmax (1, outLen));
        out.clear();
        if (outLen <= 0) return out;
        for (int ch = 0; ch < 2; ++ch)
        {
            LagrangeInterpolator li;
            li.process (ratio, in.getReadPointer (jmin (ch, in.getNumChannels() - 1)), out.getWritePointer (ch), outLen);
        }
        return out;
    }
}

AudioProcessorValueTreeState::ParameterLayout WickProcessor::createLayout()
{
    std::vector<std::unique_ptr<RangedAudioParameter>> p;

    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "repeats", 1 }, "Repeats", StringArray { "1", "2", "3", "4", "8" }, 3));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "rate", 1 }, "Rate", StringArray { "1/32", "1/16", "1/8", "1/4" }, 1));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "fade", 1 }, "Fade In",
                    NormalisableRange<float> (0.0f, 1.0f), 0.5f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "panMode", 1 }, "Pan", StringArray { "Off", "Ping-Pong", "Ramp" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "panWidth", 1 }, "Pan Width",
                    NormalisableRange<float> (0.0f, 1.0f), 0.7f,
                    AudioParameterFloatAttributes().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.0f)) + "%"; })));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "phone", 1 }, "Phone", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "chorus", 1 }, "Chorus", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "backverb", 1 }, "Backverb", false));

    return { p.begin(), p.end() };
}

WickProcessor::WickProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  AudioChannelSet::stereo(), true)
                        .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "WICK_STATE", createLayout())
{
    captureBuffer.setSize (2, (int) (captureSR * kMaxCaptureSeconds));
    captureBuffer.clear();
}

bool WickProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto out = l.getMainOutputChannelSet();
    if (out != AudioChannelSet::mono() && out != AudioChannelSet::stereo()) return false;
    return out == l.getMainInputChannelSet();
}

void WickProcessor::prepareToPlay (double sr, int)
{
    capturing = false;
    if (std::abs (sr - captureSR) > 0.5)
    {
        const int newCap = (int) (sr * kMaxCaptureSeconds);
        const int len = capturedLength.load();
        AudioBuffer<float> nb (2, newCap);
        nb.clear();
        int newLen = 0;
        if (len > 8)
        {
            auto rs = resampleBuffer (captureBuffer, len, captureSR, sr, newCap);
            newLen = jmin (newCap, rs.getNumSamples());
            for (int ch = 0; ch < 2; ++ch) nb.copyFrom (ch, 0, rs, ch, 0, newLen);
        }
        const SpinLock::ScopedLockType sl (captureLock);
        captureBuffer = std::move (nb);
        captureSR = sr;
        capturedLength = newLen;
        capturePos = newLen;
    }
}

void WickProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numIn = getTotalNumInputChannels();
    for (int ch = numIn; ch < getTotalNumOutputChannels(); ++ch) buffer.clear (ch, 0, n);

    if (auto* ph = getPlayHead())
    {
        auto pos = ph->getPosition();
        if (pos.hasValue())
        {
            auto bpm = pos->getBpm();
            if (bpm.hasValue() && *bpm > 20.0) hostBpm.store (*bpm);
        }
    }

    // Captura (el audio sigue pasando sin tocar)
    if (capturing.load() && numIn > 0)
    {
        int pos = capturePos.load();
        const int cap = captureBuffer.getNumSamples();
        const int toCopy = jmin (n, cap - pos);
        if (toCopy > 0)
        {
            for (int ch = 0; ch < 2; ++ch)
                captureBuffer.copyFrom (ch, pos, buffer, jmin (ch, numIn - 1), 0, toCopy);
            pos += toCopy;
            capturePos.store (pos);
            capturedLength.store (pos);
        }
        if (pos >= cap) capturing.store (false);
    }

    // Preview del stutter: sustituye a la entrada mientras suena
    if (previewing.load())
    {
        const SpinLock::ScopedTryLockType sl (previewLock);
        if (sl.isLocked())
        {
            buffer.clear();
            const int pos = previewPos.load();
            const int remaining = previewBuffer.getNumSamples() - pos;
            const int cnt = jmin (n, remaining);
            for (int ch = 0; ch < getTotalNumOutputChannels(); ++ch)
                if (cnt > 0) buffer.copyFrom (ch, 0, previewBuffer, jmin (ch, 1), pos, cnt);
            previewPos.store (pos + jmax (0, cnt));
            if (pos + cnt >= previewBuffer.getNumSamples()) previewing.store (false);
        }
    }
}

// ---------------------------------------------------------------- captura
void WickProcessor::startCapture()
{
    previewing = false;
    capturePos = 0;
    capturedLength = 0;
    selStart = 0.0f;
    selEnd = 1.0f;
    capturing = true;
}

void WickProcessor::stopCapture() { capturing = false; }

int WickProcessor::getSelectedSamples() const noexcept
{
    const int len = capturedLength.load();
    return (int) ((selEnd.load() - selStart.load()) * (float) len);
}

void WickProcessor::autoTrim()
{
    const int len = capturedLength.load();
    if (len < 512) return;

    const SpinLock::ScopedLockType sl (captureLock);
    const int win = jmax (32, (int) (0.005 * captureSR));
    const int nWin = len / win;
    std::vector<float> rms ((size_t) nWin, 0.0f);
    float peak = 0.0f;
    for (int w = 0; w < nWin; ++w)
    {
        float acc = 0.0f;
        for (int i = 0; i < win; ++i)
        {
            const float v = 0.5f * (captureBuffer.getSample (0, w * win + i) + captureBuffer.getSample (1, w * win + i));
            acc += v * v;
        }
        rms[(size_t) w] = std::sqrt (acc / (float) win);
        peak = jmax (peak, rms[(size_t) w]);
    }
    if (peak < 1.0e-4f) return;

    const float thr = jmax (peak * 0.06f, Decibels::decibelsToGain (-50.0f));
    int first = 0, last = nWin - 1;
    while (first < nWin && rms[(size_t) first] < thr) ++first;
    while (last > first && rms[(size_t) last] < thr) --last;
    if (first >= nWin) return;

    const int pad = (int) (0.010 * captureSR);
    const int s = jmax (0, first * win - pad);
    const int e = jmin (len, (last + 1) * win + pad);
    setSelection ((float) s / (float) len, (float) e / (float) len);
}

// ---------------------------------------------------------------- stutter
StutterSettings WickProcessor::getSettings() const
{
    static constexpr int    reps[]  = { 1, 2, 3, 4, 8 };
    static constexpr double fracs[] = { 0.125, 0.25, 0.5, 1.0 };

    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    StutterSettings s;
    s.repeats      = reps[jlimit (0, 4, (int) get ("repeats"))];
    s.noteFraction = fracs[jlimit (0, 3, (int) get ("rate"))];
    s.fadeIn       = get ("fade");
    s.panMode      = jlimit (0, 2, (int) get ("panMode"));
    s.panWidth     = get ("panWidth");
    s.phone        = get ("phone")    > 0.5f;
    s.chorus       = get ("chorus")   > 0.5f;
    s.backverb     = get ("backverb") > 0.5f;
    s.bpm          = hostBpm.load();
    s.sampleRate   = captureSR;
    return s;
}

AudioBuffer<float> WickProcessor::renderStutter() const
{
    const int len = capturedLength.load();
    const int a = (int) (selStart.load() * (float) len);
    const int b = (int) (selEnd.load() * (float) len);
    if (len <= 0 || b - a < 256) return {};

    AudioBuffer<float> word (2, b - a);
    {
        const SpinLock::ScopedLockType sl (const_cast<SpinLock&> (captureLock));
        for (int ch = 0; ch < 2; ++ch) word.copyFrom (ch, 0, captureBuffer, ch, a, b - a);
    }
    return StutterEngine::render (word, getSettings());
}

void WickProcessor::startPreview()
{
    if (capturing.load()) return;
    auto r = renderStutter();
    if (r.getNumSamples() == 0) return;
    {
        const SpinLock::ScopedLockType sl (previewLock);
        previewBuffer = std::move (r);
    }
    previewPos = 0;
    previewing = true;
}

void WickProcessor::stopPreview() { previewing = false; }

bool WickProcessor::writeStutterToFile (const File& f) const
{
    auto r = renderStutter();
    if (r.getNumSamples() == 0) return false;

    f.deleteFile();
    std::unique_ptr<FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return false;

    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (os.get(), captureSR, 2, 24, {}, 0));
    if (w == nullptr) return false;
    os.release();   // el writer es ahora el dueno del stream
    return w->writeFromAudioSampleBuffer (r, 0, r.getNumSamples());
}

File WickProcessor::writeStutterToTempFile() const
{
    static constexpr const char* rateNames[] = { "1-32", "1-16", "1-8", "1-4" };
    const auto s = getSettings();
    const int rateIdx = jlimit (0, 3, (int) apvts.getRawParameterValue ("rate")->load());

    auto dir = File::getSpecialLocation (File::tempDirectory).getChildFile ("WickRhythmicVocalFX");
    dir.createDirectory();
    auto f = dir.getChildFile ("WickStutter_" + String (s.repeats) + "x_" + rateNames[rateIdx] + "_"
                               + String (roundToInt (s.bpm)) + "bpm.wav");
    return writeStutterToFile (f) ? f : File();
}

// ---------------------------------------------------------------- estado
void WickProcessor::loadCaptureFromInt16 (const int16_t* d, int frames, double srcSR)
{
    if (frames <= 8 || srcSR < 8000.0) return;

    AudioBuffer<float> tmp (2, frames);
    for (int i = 0; i < frames; ++i)
        for (int ch = 0; ch < 2; ++ch)
            tmp.setSample (ch, i, (float) d[i * 2 + ch] / 32767.0f);

    const int cap = captureBuffer.getNumSamples();
    int newLen = 0;
    const SpinLock::ScopedLockType sl (captureLock);
    captureBuffer.clear();
    if (std::abs (srcSR - captureSR) > 0.5)
    {
        auto rs = resampleBuffer (tmp, frames, srcSR, captureSR, cap);
        newLen = jmin (cap, rs.getNumSamples());
        for (int ch = 0; ch < 2; ++ch) captureBuffer.copyFrom (ch, 0, rs, ch, 0, newLen);
    }
    else
    {
        newLen = jmin (cap, frames);
        for (int ch = 0; ch < 2; ++ch) captureBuffer.copyFrom (ch, 0, tmp, ch, 0, newLen);
    }
    capturePos = newLen;
    capturedLength = newLen;
}

void WickProcessor::getStateInformation (MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("selStart", (double) selStart.load(), nullptr);
    state.setProperty ("selEnd", (double) selEnd.load(), nullptr);

    const int len = capturedLength.load();
    if (len > 8 && ! capturing.load())
    {
        MemoryBlock mb ((size_t) len * 2 * sizeof (int16_t));
        auto* d = static_cast<int16_t*> (mb.getData());
        {
            const SpinLock::ScopedLockType sl (captureLock);
            for (int i = 0; i < len; ++i)
                for (int ch = 0; ch < 2; ++ch)
                    d[i * 2 + ch] = (int16_t) roundToInt (jlimit (-1.0f, 1.0f, captureBuffer.getSample (ch, i)) * 32767.0f);
        }
        state.setProperty ("capSR", captureSR, nullptr);
        state.setProperty ("capData", var (mb), nullptr);
    }

    MemoryOutputStream mos (dest, false);
    state.writeToStream (mos);
}

void WickProcessor::setStateInformation (const void* data, int size)
{
    auto tree = ValueTree::readFromData (data, (size_t) size);
    if (! tree.isValid() || ! tree.hasType (apvts.state.getType())) return;

    const double sr = (double) tree.getProperty ("capSR", 0.0);
    const float s = (float) (double) tree.getProperty ("selStart", 0.0);
    const float e = (float) (double) tree.getProperty ("selEnd", 1.0);

    if (auto* mb = tree.getProperty ("capData").getBinaryData())
        if (mb->getSize() >= 2 * sizeof (int16_t))
            loadCaptureFromInt16 (static_cast<const int16_t*> (mb->getData()), (int) (mb->getSize() / (2 * sizeof (int16_t))), sr);

    tree.removeProperty ("capData", nullptr);
    apvts.replaceState (tree);
    setSelection (s, e <= s ? 1.0f : e);
}

AudioProcessorEditor* WickProcessor::createEditor() { return new WickEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new WickProcessor(); }
