#include "PluginEditor.h"

using namespace juce;

// ====================================================== SegmentSelector
SegmentSelector::SegmentSelector (RangedAudioParameter& p, StringArray l)
    : labels (std::move (l)),
      attachment (p, [this] (float v) { index = (int) std::round (v); repaint(); }, nullptr)
{
    attachment.sendInitialUpdate();
}

void SegmentSelector::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Theme::field);
    g.fillRoundedRectangle (b, 9.0f);
    g.setColour (Theme::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 9.0f, 1.2f);

    const float w = b.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto r = Rectangle<float> (b.getX() + (float) i * w, b.getY(), w, b.getHeight()).reduced (3.0f);
        const bool on = (i == index);
        if (on)
        {
            g.setColour (Theme::accent.withAlpha (0.25f));
            g.fillRoundedRectangle (r.expanded (1.5f), 8.0f);
            g.setGradientFill (ColourGradient (Theme::accent, r.getX(), r.getY(), Theme::accent2, r.getRight(), r.getBottom(), false));
            g.fillRoundedRectangle (r, 7.0f);
        }
        g.setColour (on ? Colours::white : Theme::dim);
        g.setFont (Theme::font (13.0f));
        g.drawText (labels[i], r, Justification::centred);
    }
}

void SegmentSelector::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) labels.size())));
    attachment.setValueAsCompleteGesture ((float) i);
}

// ====================================================== WaveformView
WaveformView::WaveformView (WickProcessor& p) : proc (p) { startTimerHz (30); }

float WaveformView::xToNorm (float x) const
{
    return jlimit (0.0f, 1.0f, (x - 10.0f) / (float) jmax (1, getWidth() - 20));
}

void WaveformView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Theme::field);
    g.fillRoundedRectangle (b, 12.0f);

    const bool rec = proc.isCapturing();
    g.setColour (rec ? Theme::rec.withAlpha (0.8f) : Theme::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 12.0f, rec ? 2.0f : 1.2f);

    const int len = proc.getCapturedLength();
    const float midY = b.getCentreY();

    g.setColour (Theme::edge);
    g.drawHorizontalLine ((int) midY, b.getX() + 10.0f, b.getRight() - 10.0f);

    if (len < 16)
    {
        g.setColour (rec ? Theme::rec : Theme::dim);
        g.setFont (Theme::font (14.0f));
        g.drawText (rec ? "LISTENING...  PLAY YOUR VOCAL" : "PRESS CAPTURE, THEN PLAY YOUR VOCAL IN THE DAW",
                    getLocalBounds(), Justification::centred);
        return;
    }

    const float selS = proc.getSelStart(), selE = proc.getSelEnd();
    const int w = jmax (1, getWidth() - 20);
    const float halfH = b.getHeight() * 0.5f - 14.0f;

    {
        const SpinLock::ScopedLockType sl (proc.getCaptureLock());
        const auto& buf = proc.getCaptureBuffer();
        const int avail = jmin (len, buf.getNumSamples());
        for (int x = 0; x < w; ++x)
        {
            const int s0 = (int) ((int64) x * avail / w);
            const int s1 = jmax (s0 + 1, (int) ((int64) (x + 1) * avail / w));
            const int stride = jmax (1, (s1 - s0) / 24);
            float mx = 0.0f;
            for (int i = s0; i < s1 && i < avail; i += stride)
                mx = jmax (mx, std::abs (buf.getSample (0, i)), std::abs (buf.getSample (1, i)));

            const float xn = (float) x / (float) w;
            const bool inSel = xn >= selS && xn <= selE;
            g.setColour (inSel ? Theme::accent : Theme::dim.withAlpha (0.45f));
            const float hh = jmax (1.0f, jmin (1.0f, mx) * halfH);
            g.fillRect (10.0f + (float) x, midY - hh, 1.0f, hh * 2.0f);
        }
    }

    // seleccion + asas
    const float xs = 10.0f + selS * (float) w, xe = 10.0f + selE * (float) w;
    g.setColour (Theme::accent.withAlpha (0.10f));
    g.fillRect (xs, b.getY() + 4.0f, xe - xs, b.getHeight() - 8.0f);
    for (float hx : { xs, xe })
    {
        g.setColour (Theme::accent2);
        g.fillRect (hx - 1.0f, b.getY() + 4.0f, 2.0f, b.getHeight() - 8.0f);
        g.fillEllipse (hx - 5.0f, b.getY() + 3.0f, 10.0f, 10.0f);
    }

    g.setColour (Theme::dim);
    g.setFont (Theme::font (11.0f, false));
    g.drawText ("drag to select the word  -  double-click = auto trim", getLocalBounds().reduced (14, 6), Justification::bottomRight);
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    if (proc.getCapturedLength() < 16 || proc.isCapturing()) return;
    const float n = xToNorm (e.position.x);
    const float s = proc.getSelStart(), t = proc.getSelEnd();
    const float thr = 14.0f / (float) jmax (1, getWidth() - 20);
    const float ds = std::abs (n - s), dt = std::abs (n - t);

    if (ds < thr && ds <= dt)      drag = Drag::start;
    else if (dt < thr)             drag = Drag::end;
    else { drag = Drag::fresh; anchor = n; proc.setSelection (n, n); }
}

void WaveformView::mouseDrag (const MouseEvent& e)
{
    const int len = proc.getCapturedLength();
    if (drag == Drag::none || len < 16) return;
    const float n = xToNorm (e.position.x);
    const float gap = 256.0f / (float) len;

    if (drag == Drag::start)      proc.setSelection (jmin (n, proc.getSelEnd() - gap), proc.getSelEnd());
    else if (drag == Drag::end)   proc.setSelection (proc.getSelStart(), jmax (n, proc.getSelStart() + gap));
    else                          proc.setSelection (jmin (anchor, n), jmax (anchor, n));
}

void WaveformView::mouseDoubleClick (const MouseEvent&)
{
    if (! proc.isCapturing()) proc.autoTrim();
}

// ====================================================== PatternView
void PatternView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (Theme::field);
    g.fillRoundedRectangle (b, 10.0f);
    g.setColour (Theme::edge);
    g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.2f);

    const auto s = proc.getSettings();
    const int step = StutterEngine::stepSamples (s);
    const int wordLen = proc.getSelectedSamples();
    float wordSteps = wordLen > 0 ? (float) wordLen / (float) step : 2.0f;
    wordSteps = jlimit (1.5f, 4.0f, wordSteps);

    auto area = b.reduced (12.0f, 8.0f);
    const float unit = area.getWidth() / ((float) s.repeats + wordSteps);

    for (int i = 0; i < s.repeats; ++i)
    {
        const float gain = StutterEngine::repeatGain (i, s.repeats, s.fadeIn);
        const float pan  = StutterEngine::repeatPan (i, s.repeats, s.panMode, s.panWidth);
        const float h = jmax (3.0f, (area.getHeight() - 8.0f) * gain);
        Rectangle<float> r (area.getX() + (float) i * unit, area.getBottom() - 6.0f - h, unit * 0.82f, h);
        g.setGradientFill (ColourGradient (Theme::accent2, r.getX(), r.getY(), Theme::accent, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 3.0f);

        // punto de pan
        const float px = r.getCentreX() + pan * (r.getWidth() * 0.5f - 3.0f);
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (px - 2.0f, area.getBottom() - 5.0f, 4.0f, 4.0f);
    }

    Rectangle<float> w (area.getX() + (float) s.repeats * unit, area.getY() + 2.0f, wordSteps * unit - 2.0f, area.getHeight() - 8.0f);
    g.setColour (Theme::accent.withAlpha (0.30f));
    g.fillRoundedRectangle (w, 4.0f);
    g.setColour (Theme::accent);
    g.drawRoundedRectangle (w, 4.0f, 1.5f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (12.0f));
    g.drawText ("WORD", w.toNearestInt(), Justification::centred);
}

// ====================================================== DragPad
void DragPad::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (Theme::accent.withAlpha (0.20f));
    g.fillRoundedRectangle (r.expanded (2.0f), 14.0f);
    g.setGradientFill (ColourGradient (Theme::accent, r.getX(), r.getY(), Theme::accent2, r.getRight(), r.getBottom(), false));
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (Colours::white);
    g.setFont (Theme::font (17.0f));
    g.drawText ("DRAG TO DAW", r.toNearestInt().withTrimmedBottom (8), Justification::centred);
    g.setColour (Colours::white.withAlpha (0.75f));
    g.setFont (Theme::font (11.0f, false));
    g.drawText ("drop it on a track or the playlist", r.toNearestInt().withTrimmedTop (30), Justification::centred);
}

void DragPad::mouseDrag (const MouseEvent& e)
{
    if (started || e.getDistanceFromDragStart() < 6) return;
    started = true;

    const auto f = proc.writeStutterToTempFile();
    if (f.existsAsFile())
        DragAndDropContainer::performExternalDragDropOfFiles (StringArray { f.getFullPathName() }, false, this);
}

// ====================================================== Editor
WickEditor::WickEditor (WickProcessor& p)
    : AudioProcessorEditor (&p), proc (p),
      waveform (p), pattern (p), dragPad (p),
      repeatsSel (*p.apvts.getParameter ("repeats"), StringArray { "2", "4", "8" }),
      rateSel    (*p.apvts.getParameter ("rate"),    StringArray { "1/32", "1/16", "1/8", "1/4" }),
      panSel     (*p.apvts.getParameter ("panMode"), StringArray { "OFF", "PING", "RAMP" })
{
    setLookAndFeel (&laf);
    setSize (820, 540);

    addAndMakeVisible (waveform);
    addAndMakeVisible (pattern);
    addAndMakeVisible (dragPad);
    addAndMakeVisible (repeatsSel);
    addAndMakeVisible (rateSel);
    addAndMakeVisible (panSel);

    for (auto* k : { &fadeKnob, &widthKnob })
    {
        k->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (Slider::TextBoxBelow, false, 70, 18);
        k->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
        addAndMakeVisible (*k);
    }
    fadeAtt  = std::make_unique<SA> (p.apvts, "fade", fadeKnob);
    widthAtt = std::make_unique<SA> (p.apvts, "panWidth", widthKnob);

    for (auto* t : { &phoneBtn, &chorusBtn, &backverbBtn }) addAndMakeVisible (*t);
    phoneAtt    = std::make_unique<BA> (p.apvts, "phone", phoneBtn);
    chorusAtt   = std::make_unique<BA> (p.apvts, "chorus", chorusBtn);
    backverbAtt = std::make_unique<BA> (p.apvts, "backverb", backverbBtn);

    captureBtn.setColour (TextButton::buttonColourId, Theme::rec);
    previewBtn.setColour (TextButton::buttonColourId, Theme::accent);
    saveBtn.setColour (TextButton::buttonColourId, Theme::edge);
    for (auto* b : { &captureBtn, &previewBtn, &saveBtn }) addAndMakeVisible (*b);

    captureBtn.onClick = [this]
    {
        if (proc.isCapturing()) proc.stopCapture();
        else                    proc.startCapture();
    };
    previewBtn.onClick = [this]
    {
        if (proc.isPreviewing()) proc.stopPreview(); else proc.startPreview();
    };
    saveBtn.onClick = [this] { saveWav(); };

    startTimerHz (15);
}

WickEditor::~WickEditor() { setLookAndFeel (nullptr); }

void WickEditor::timerCallback()
{
    const bool cap = proc.isCapturing();
    if (wasCapturing && ! cap && proc.getCapturedLength() > 512)
        proc.autoTrim();   // al terminar de capturar, recorta silencios
    wasCapturing = cap;

    captureBtn.setButtonText (cap ? "STOP" : "CAPTURE");
    captureBtn.setColour (TextButton::buttonColourId, cap ? Theme::rec.brighter (0.3f) : Theme::rec.darker (0.3f));
    previewBtn.setButtonText (proc.isPreviewing() ? "STOP" : "PREVIEW");
    repaint (getLocalBounds().removeFromTop (70));
}

void WickEditor::saveWav()
{
    if (proc.getSelectedSamples() < 256) return;
    chooser = std::make_shared<FileChooser> ("Save stutter as WAV",
                File::getSpecialLocation (File::userMusicDirectory).getChildFile ("WickStutter.wav"), "*.wav");
    chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                          [this] (const FileChooser& fc)
                          {
                              auto f = fc.getResult();
                              if (f != File()) proc.writeStutterToFile (f.withFileExtension ("wav"));
                          });
}

void WickEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (Theme::bgTop, 0.0f, 0.0f, Theme::bgBottom, 0.0f, b.getBottom(), false));
    g.fillAll();

    // halo
    g.setGradientFill (ColourGradient (Theme::accent.withAlpha (0.16f), b.getCentreX(), -40.0f, Colours::transparentBlack, b.getCentreX(), 260.0f, true));
    g.fillRect (b);

    // cabecera
    g.setColour (Theme::accent2);
    g.setFont (Theme::font (12.0f));
    g.drawText ("W I C K   M U S I C", 28, 16, 300, 16, Justification::left);
    g.setColour (Theme::text);
    g.setFont (Theme::font (26.0f));
    g.drawText ("RHYTHMIC VOCAL FX", 28, 32, 500, 32, Justification::left);

    g.setColour (Theme::dim);
    g.setFont (Theme::font (13.0f));
    g.drawText (String (proc.getHostBpm(), 1) + " BPM", getWidth() - 160, 24, 132, 20, Justification::right);

    // etiquetas de seccion
    g.setColour (Theme::dim);
    g.setFont (Theme::font (11.0f));
    auto label = [&] (Rectangle<int> r, const String& t) { g.drawText (t, r.getX(), r.getY() - 18, r.getWidth(), 14, Justification::centred); };
    label (rRepeats, "REPEATS");
    label (rRate, "RATE");
    label (rFade, "FADE IN");
    label (rPan, "PAN");
    label (rWidth, "WIDTH");
    label (rFx, "FX");
}

void WickEditor::resized()
{
    auto area = getLocalBounds().reduced (28, 0);
    area.removeFromTop (78);

    waveform.setBounds (area.removeFromTop (160));
    area.removeFromTop (10);
    pattern.setBounds (area.removeFromTop (54));
    area.removeFromTop (14);

    auto row = area.removeFromTop (56);
    captureBtn.setBounds (row.removeFromLeft (150));
    row.removeFromLeft (12);
    previewBtn.setBounds (row.removeFromLeft (130));
    row.removeFromLeft (12);
    saveBtn.setBounds (row.removeFromLeft (110));
    dragPad.setBounds (row.removeFromRight (250));

    area.removeFromTop (34);
    auto ctl = area.removeFromTop (110);

    rRepeats = ctl.removeFromLeft (120).withHeight (40).withY (ctl.getY() + 10);
    ctl.removeFromLeft (14);
    rRate = ctl.removeFromLeft (190).withHeight (40).withY (ctl.getY() + 10);
    ctl.removeFromLeft (14);
    rFade = ctl.removeFromLeft (92);
    ctl.removeFromLeft (14);
    rPan = ctl.removeFromLeft (150).withHeight (40).withY (ctl.getY() + 10);
    ctl.removeFromLeft (14);
    rWidth = ctl.removeFromLeft (92);
    ctl.removeFromLeft (14);
    rFx = ctl;

    repeatsSel.setBounds (rRepeats);
    rateSel.setBounds (rRate);
    panSel.setBounds (rPan);
    fadeKnob.setBounds (rFade);
    widthKnob.setBounds (rWidth);

    auto fx = rFx;
    const int bh = 32;
    phoneBtn.setBounds (fx.removeFromTop (bh));
    fx.removeFromTop (6);
    chorusBtn.setBounds (fx.removeFromTop (bh));
    fx.removeFromTop (6);
    backverbBtn.setBounds (fx.removeFromTop (bh));
}
