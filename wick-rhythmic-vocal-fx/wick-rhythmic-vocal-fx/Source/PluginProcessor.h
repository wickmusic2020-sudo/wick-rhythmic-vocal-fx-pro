#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "StutterEngine.h"

class WickProcessor : public juce::AudioProcessor
{
public:
    static constexpr double kMaxCaptureSeconds = 10.0;

    WickProcessor();
    ~WickProcessor() override = default;

    // --- AudioProcessor
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    using juce::AudioProcessor::processBlock;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    // --- Captura de la voz
    void startCapture();
    void stopCapture();
    bool isCapturing() const noexcept          { return capturing.load(); }
    int  getCapturedLength() const noexcept    { return capturedLength.load(); }
    double getCaptureSampleRate() const noexcept { return captureSR; }
    const juce::AudioBuffer<float>& getCaptureBuffer() const noexcept { return captureBuffer; }
    juce::SpinLock& getCaptureLock() noexcept  { return captureLock; }

    // Seleccion de la palabra (0..1 sobre lo capturado)
    float getSelStart() const noexcept { return selStart.load(); }
    float getSelEnd()   const noexcept { return selEnd.load(); }
    void  setSelection (float s, float e) noexcept { selStart = juce::jlimit (0.0f, 1.0f, s); selEnd = juce::jlimit (0.0f, 1.0f, e); }
    void  autoTrim();   // recorta silencios al principio y al final
    int   getSelectedSamples() const noexcept;

    // --- Stutter
    StutterSettings getSettings() const;
    juce::AudioBuffer<float> renderStutter() const;
    void startPreview();
    void stopPreview();
    bool isPreviewing() const noexcept { return previewing.load(); }
    double getHostBpm() const noexcept { return hostBpm.load(); }

    juce::File writeStutterToTempFile() const;                         // WAV 24 bit para arrastrar al DAW
    bool       writeStutterToFile (const juce::File& f) const;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void loadCaptureFromInt16 (const int16_t* data, int numFrames, double srcSR);

    juce::AudioBuffer<float> captureBuffer;
    juce::SpinLock captureLock;
    double captureSR = 44100.0;
    std::atomic<bool> capturing { false };
    std::atomic<int>  capturePos { 0 };
    std::atomic<int>  capturedLength { 0 };
    std::atomic<float> selStart { 0.0f }, selEnd { 1.0f };
    std::atomic<double> hostBpm { 120.0 };

    juce::AudioBuffer<float> previewBuffer;
    juce::SpinLock previewLock;
    std::atomic<bool> previewing { false };
    std::atomic<int>  previewPos { 0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WickProcessor)
};
