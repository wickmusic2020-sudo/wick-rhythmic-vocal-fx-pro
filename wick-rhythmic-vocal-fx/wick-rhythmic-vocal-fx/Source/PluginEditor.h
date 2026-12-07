#pragma once
#include "PluginProcessor.h"
#include "WickLookAndFeel.h"

// ---- Selector segmentado ligado a un parametro de tipo Choice
class SegmentSelector : public juce::Component
{
public:
    SegmentSelector (juce::RangedAudioParameter& p, juce::StringArray labelsIn);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::StringArray labels;
    int index = 0;
    juce::ParameterAttachment attachment;
};

// ---- Forma de onda con seleccion arrastrable
class WaveformView : public juce::Component, private juce::Timer
{
public:
    explicit WaveformView (WickProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
private:
    void timerCallback() override { repaint(); }
    float xToNorm (float x) const;
    WickProcessor& proc;
    enum class Drag { none, start, end, fresh } drag = Drag::none;
    float anchor = 0.0f;
};

// ---- Vista del patron (barras de repeticiones + palabra)
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (WickProcessor& p) : proc (p) { startTimerHz (20); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    WickProcessor& proc;
};

// ---- Pad para arrastrar el audio al DAW
class DragPad : public juce::Component
{
public:
    explicit DragPad (WickProcessor& p) : proc (p) {}
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override { started = false; }
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override { started = false; }
private:
    WickProcessor& proc;
    bool started = false;
};

class WickEditor : public juce::AudioProcessorEditor,
                   public juce::DragAndDropContainer,
                   private juce::Timer
{
public:
    explicit WickEditor (WickProcessor&);
    ~WickEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void saveWav();

    WickProcessor& proc;
    WickLookAndFeel laf;

    WaveformView waveform;
    PatternView  pattern;
    DragPad      dragPad;

    juce::TextButton captureBtn { "CAPTURE" }, previewBtn { "PREVIEW" }, saveBtn { "SAVE WAV" };

    SegmentSelector repeatsSel, rateSel, panSel;
    juce::Slider fadeKnob, widthKnob;
    juce::ToggleButton phoneBtn { "PHONE" }, chorusBtn { "CHORUS" }, backverbBtn { "BACKVERB" };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> fadeAtt, widthAtt;
    std::unique_ptr<BA> phoneAtt, chorusAtt, backverbAtt;

    juce::Rectangle<int> rRepeats, rRate, rFade, rPan, rWidth, rFx;
    bool wasCapturing = false;
    std::shared_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WickEditor)
};
