#pragma once
#include "PluginProcessor.h"
#include "WickLookAndFeel.h"

// ---- Selector segmentado (pastilla) ligado a un parametro Choice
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

// ---- Boton redondo de captura (morado; rojo mientras graba)
class CaptureButton : public juce::Component
{
public:
    std::function<void()> onClick;
    void setActive (bool a) { if (a != active) { active = a; repaint(); } }
    void paint (juce::Graphics&) override;
    void mouseUp (const juce::MouseEvent& e) override { if (contains (e.getPosition()) && onClick) onClick(); }
private:
    bool active = false;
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

// ---- Patron (barras de repeticiones + palabra)
class PatternView : public juce::Component, private juce::Timer
{
public:
    explicit PatternView (WickProcessor& p) : proc (p) { startTimerHz (20); }
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override { repaint(); }
    WickProcessor& proc;
};

// ---- Barra inferior para arrastrar el audio al DAW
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
    CaptureButton captureBtn;

    juce::TextButton previewBtn { "Preview" }, saveBtn { "Save WAV" };

    SegmentSelector repeatsSel, rateSel, panSel;
    juce::Slider fadeKnob, widthKnob;
    juce::ToggleButton phoneBtn { "Phone" }, chorusBtn { "Chorus" }, backverbBtn { "Backverb" };

    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    using BA = juce::AudioProcessorValueTreeState::ButtonAttachment;
    std::unique_ptr<SA> fadeAtt, widthAtt;
    std::unique_ptr<BA> phoneAtt, chorusAtt, backverbAtt;

    juce::Image logoImage;
    juce::Rectangle<int> rLeft, rCenter, rRight, rBottom, rDrag, rBpm;
    std::shared_ptr<juce::FileChooser> chooser;
    bool wasCapturing = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WickEditor)
};
