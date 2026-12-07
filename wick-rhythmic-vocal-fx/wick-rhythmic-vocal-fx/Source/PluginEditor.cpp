#include "PluginEditor.h"
#include "BinaryData.h"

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
    const float rad = b.getHeight() * 0.5f;
    g.setColour (Theme::field.withAlpha (0.85f));
    g.fillRoundedRectangle (b, rad);
    g.setColour (Colours::white.withAlpha (0.10f));
    g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.0f);

    const float w = b.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto r = Rectangle<float> (b.getX() + (float) i * w, b.getY(), w, b.getHeight()).reduced (4.0f);
        const bool on = (i == index);
        if (on) Theme::drawPill (g, r, true);
        g.setColour (on ? Colours::white : Theme::dim);
        g.setFont (Theme::font (14.0f));
        g.drawText (labels[i], r, Justification::centred);
    }
}

void SegmentSelector::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, labels.size() - 1, (int) (e.position.x / ((float) getWidth() / (float) labels.size())));
    attachment.setValueAsCompleteGesture ((float) i);
}

// ====================================================== CaptureButton
void CaptureButton::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (2.0f);
    const auto base = active ? Theme::rec : Theme::accent;

    g.setColour (base.withAlpha (0.35f));
    g.fillEllipse (r.expanded (2.0f));
    g.setGradientFill (ColourGradient (base.brighter (0.3f), r.getX(), r.getY(), base.darker (0.5f), r.getX(), r.getBottom(), false));
    g.fillEllipse (r);
    g.setColour (Colours::white.withAlpha (0.25f));
    g.drawEllipse (r.reduced (0.5f), 1.0f);

    g.setColour (Colours::white);
    if (active)
        g.fillRoundedRectangle (Rectangle<float> (9.0f, 9.0f).withCentre (r.getCentre()), 2.0f);
    else
        g.fillRoundedRectangle (Rectangle<float> (3.0f, 11.0f).withCentre (r.getCentre()), 1.5f);
}

// ====================================================== WaveformView
WaveformView::WaveformView (WickProcessor& p) : proc (p) { startTimerHz (30); }

float WaveformView::xToNorm (float x) const
{
    return jlimit (0.0f, 1.0f, x / (float) jmax (1, getWidth()));
}

void WaveformView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    const float midY = b.getCentreY();
    const bool rec = proc.isCapturing();
    const int len = proc.getCapturedLength();

    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillRect (b.getX(), midY, b.getWidth(), 1.0f);

    if (len < 16)
    {
        g.setColour (rec ? Theme::rec : Theme::dim);
        g.setFont (Theme::font (14.0f));
        g.drawText (rec ? "Listening...  play your vocal" : "Press the round button, then play your vocal in the DAW",
                    getLocalBounds(), Justification::centred);
        return;
    }

    const float selS = proc.getSelStart(), selE = proc.getSelEnd();
    const int w = jmax (1, getWidth());
    const float halfH = b.getHeight() * 0.5f - 6.0f;

    {
        const SpinLock::ScopedLockType sl (proc.getCaptureLock());
        const auto& buf = proc.getCaptureBuffer();
        const int avail = jmin (len, buf.getNumSamples());
        for (int x = 0; x < w; x += 2)
        {
            const int s0 = (int) ((int64) x * avail / w);
            const int s1 = jmax (s0 + 1, (int) ((int64) (x + 2) * avail / w));
            const int stride = jmax (1, (s1 - s0) / 24);
            float mx = 0.0f;
            for (int i = s0; i < s1 && i < avail; i += stride)
                mx = jmax (mx, std::abs (buf.getSample (0, i)), std::abs (buf.getSample (1, i)));

            const float xn = (float) x / (float) w;
            const bool inSel = xn >= selS && xn <= selE;
            g.setColour (inSel ? Theme::accent.brighter (0.2f) : Theme::accent.withAlpha (0.28f));
            const float hh = jmax (1.0f, jmin (1.0f, mx) * halfH);
            g.fillRect ((float) x, midY - hh, 1.4f, hh * 2.0f);
        }
    }

    const float xs = selS * (float) w, xe = selE * (float) w;
    g.setColour (Theme::accent.withAlpha (0.10f));
    g.fillRect (xs, b.getY(), xe - xs, b.getHeight());
    for (float hx : { xs, xe })
    {
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillRect (hx - 1.0f, b.getY(), 2.0f, b.getHeight());
        g.setColour (Colours::white);
        g.fillRoundedRectangle (hx - 3.5f, midY - 14.0f, 7.0f, 28.0f, 3.5f);
        g.setColour (Theme::accent.withAlpha (0.8f));
        g.fillEllipse (hx - 2.0f, midY - 2.0f, 4.0f, 4.0f);
    }

    g.setColour (Theme::dim);
    g.setFont (Theme::font (11.0f));
    g.drawText ("drag to select the word  -  double-click = auto trim", getLocalBounds().reduced (6, 2), Justification::bottomRight);
}

void WaveformView::mouseDown (const MouseEvent& e)
{
    if (proc.getCapturedLength() < 16 || proc.isCapturing()) return;
    const float n = xToNorm (e.position.x);
    const float s = proc.getSelStart(), t = proc.getSelEnd();
    const float thr = 14.0f / (float) jmax (1, getWidth());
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
    g.setColour (Colours::white.withAlpha (0.07f));
    g.fillRect (b.getX(), b.getBottom() - 1.0f, b.getWidth(), 1.0f);

    const auto s = proc.getSettings();
    const int step = StutterEngine::stepSamples (s);
    const int wordLen = proc.getSelectedSamples();
    float wordSteps = wordLen > 0 ? (float) wordLen / (float) step : 2.0f;
    wordSteps = jlimit (1.5f, 4.0f, wordSteps);

    auto area = b.reduced (2.0f, 4.0f);
    const float unit = area.getWidth() / ((float) s.repeats + wordSteps);

    for (int i = 0; i < s.repeats; ++i)
    {
        const float gain = StutterEngine::repeatGain (i, s.repeats, s.fadeIn);
        const float pan  = StutterEngine::repeatPan (i, s.repeats, s.panMode, s.panWidth);
        const float h = jmax (4.0f, (area.getHeight() - 12.0f) * gain);
        Rectangle<float> r (area.getX() + (float) i * unit, area.getBottom() - 8.0f - h, unit * 0.80f, h);
        g.setColour (Theme::accent.withAlpha (0.25f));
        g.fillRoundedRectangle (r.expanded (2.0f), 6.0f);
        g.setGradientFill (ColourGradient (Theme::accent2, r.getX(), r.getY(), Theme::accentDeep, r.getX(), r.getBottom(), false));
        g.fillRoundedRectangle (r, 4.0f);

        const float px = r.getCentreX() + pan * (r.getWidth() * 0.5f - 3.0f);
        g.setColour (Colours::white.withAlpha (0.9f));
        g.fillEllipse (px - 2.0f, area.getBottom() - 6.0f, 4.0f, 4.0f);
    }

    Rectangle<float> w (area.getX() + (float) s.repeats * unit, area.getY() + 2.0f, wordSteps * unit - 2.0f, area.getHeight() - 14.0f);
    g.setColour (Theme::accent.withAlpha (0.18f));
    g.fillRoundedRectangle (w, 6.0f);
    g.setColour (Theme::accent.brighter (0.2f));
    g.drawRoundedRectangle (w, 6.0f, 1.3f);
    g.setColour (Theme::text);
    g.setFont (Theme::font (12.0f, true));
    g.drawText ("WORD", w.toNearestInt(), Justification::centred);
}

// ====================================================== DragPad
void DragPad::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setGradientFill (ColourGradient (Theme::panelTop.withAlpha (0.85f), r.getX(), r.getY(),
                                       Theme::panelBottom.withAlpha (0.92f), r.getX(), r.getBottom(), false));
    g.fillRoundedRectangle (r, Theme::radius);
    g.setColour (Colours::white.withAlpha (0.09f));
    g.drawRoundedRectangle (r.reduced (0.5f), Theme::radius, 1.0f);

    // acentos inclinados a los lados
    for (int side = 0; side < 2; ++side)
    {
        auto mx = [&] (float x) { return side == 0 ? r.getX() + x : r.getRight() - x; };
        Path p;
        p.startNewSubPath (mx (8.0f),  r.getBottom() - 8.0f);
        p.lineTo          (mx (64.0f), r.getY() + 8.0f);
        p.lineTo          (mx (92.0f), r.getY() + 8.0f);
        p.lineTo          (mx (36.0f), r.getBottom() - 8.0f);
        p.closeSubPath();
        g.setColour (Theme::accent.withAlpha (0.28f));
        g.fillPath (p, AffineTransform::scale (1.0f, 1.0f));
        g.setGradientFill (ColourGradient (Theme::accent2, r.getX(), r.getY(), Theme::accentDeep, r.getX(), r.getBottom(), false));
        g.fillPath (p);
    }

    g.setColour (Colours::white);
    g.setFont (Theme::font (18.0f, true).withExtraKerningFactor (0.12f));
    g.drawText ("DRAG TO DAW", getLocalBounds().withTrimmedBottom (14), Justification::centred);
    g.setColour (Theme::dim);
    g.setFont (Theme::font (12.0f));
    g.drawText ("drop the stutter on a track or the playlist", getLocalBounds().withTrimmedTop (30), Justification::centred);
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
      repeatsSel (*p.apvts.getParameter ("repeats"), StringArray { "1", "2", "3", "4", "8" }),
      rateSel    (*p.apvts.getParameter ("rate"),    StringArray { "1/32", "1/16", "1/8", "1/4" }),
      panSel     (*p.apvts.getParameter ("panMode"), StringArray { "Off", "Ping", "Ramp" })
{
    setLookAndFeel (&laf);
    logoImage = ImageCache::getFromMemory (BinaryData::logo_png, BinaryData::logo_pngSize);
    setSize (1000, 610);

    for (auto* c : std::initializer_list<Component*> { &waveform, &pattern, &dragPad, &captureBtn,
                                                       &repeatsSel, &rateSel, &panSel, &fadeKnob, &widthKnob,
                                                       &phoneBtn, &chorusBtn, &backverbBtn, &previewBtn, &saveBtn })
        addAndMakeVisible (*c);

    for (auto* k : { &fadeKnob, &widthKnob })
    {
        k->setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
        k->setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
        k->setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    }
    fadeAtt  = std::make_unique<SA> (p.apvts, "fade", fadeKnob);
    widthAtt = std::make_unique<SA> (p.apvts, "panWidth", widthKnob);

    phoneAtt    = std::make_unique<BA> (p.apvts, "phone", phoneBtn);
    chorusAtt   = std::make_unique<BA> (p.apvts, "chorus", chorusBtn);
    backverbAtt = std::make_unique<BA> (p.apvts, "backverb", backverbBtn);

    previewBtn.setComponentID ("filled");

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

    captureBtn.setActive (cap);
    previewBtn.setButtonText (proc.isPreviewing() ? "Stop" : "Preview");

    repaint (rBpm);
    repaint (rLeft);
    repaint (rCenter.withHeight (40));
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
    const auto b = getLocalBounds().toFloat();
    g.fillAll (Theme::bg);

    // brillos iridiscentes de fondo (se ven a traves del cristal)
    auto blob = [&] (float cx, float cy, float rad, Colour c)
    {
        g.setGradientFill (ColourGradient (c, cx, cy, c.withAlpha (0.0f), cx + rad, cy, true));
        g.fillRect (b);
    };
    blob (110.0f,  30.0f, 520.0f, Theme::accent.withAlpha (0.42f));
    blob (900.0f, 130.0f, 460.0f, Colour (0xff2f46ff).withAlpha (0.30f));
    blob (520.0f, 650.0f, 560.0f, Colour (0xffb02cff).withAlpha (0.26f));
    blob (990.0f, 600.0f, 380.0f, Colour (0xff00b4ff).withAlpha (0.14f));
    blob (  0.0f, 430.0f, 300.0f, Colour (0xffff4f9a).withAlpha (0.12f));

    // ---------------- cabecera
    {
        if (logoImage.isValid())
        {
            g.setImageResamplingQuality (Graphics::highResamplingQuality);
            g.drawImageWithin (logoImage, 24, 14, 140, 48, RectanglePlacement::xLeft | RectanglePlacement::yMid);
        }

        g.setColour (Colours::white.withAlpha (0.18f));
        g.fillRect (186, 20, 1, 34);

        g.setColour (Theme::text.withAlpha (0.9f));
        g.setFont (Theme::font (16.0f).withExtraKerningFactor (0.16f));
        g.drawText ("RHYTHMIC VOCAL FX", 208, 20, 400, 34, Justification::left);

        auto pill = rBpm.toFloat();
        g.setColour (Theme::field.withAlpha (0.7f));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour (Colours::white.withAlpha (0.14f));
        g.drawRoundedRectangle (pill.reduced (0.5f), pill.getHeight() * 0.5f, 1.0f);
        g.setColour (Theme::text);
        g.setFont (Theme::font (16.0f));
        g.drawText (String (proc.getHostBpm(), 1) + " BPM", rBpm, Justification::centred);
    }

    // ---------------- paneles
    for (auto r : { rLeft, rCenter, rRight, rBottom })
        Theme::drawPanel (g, r.toFloat());

    auto headerLine = [&] (Rectangle<int> panel, int y)
    {
        g.setColour (Colours::black.withAlpha (0.35f));
        g.fillRect (panel.getX(), y, panel.getWidth(), 1);
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRect (panel.getX(), y + 1, panel.getWidth(), 1);
    };
    auto title = [&] (Rectangle<int> r, const String& t)
    {
        g.setColour (Theme::text);
        g.setFont (Theme::font (15.0f));
        g.drawText (t, r, Justification::centred);
    };

    // izquierda: Capture
    headerLine (rLeft, rLeft.getY() + 36);
    title (rLeft.withHeight (36), "Capture");
    {
        const bool cap = proc.isCapturing();
        const int len = proc.getCapturedLength();
        const double secs = len / jmax (1.0, proc.getCaptureSampleRate());

        g.setColour (cap ? Theme::rec : Theme::text);
        g.setFont (Theme::font (34.0f, true));
        g.drawText (String (secs, 2) + " s", rLeft.getX(), rLeft.getY() + 60, rLeft.getWidth(), 44, Justification::centred);

        g.setColour (cap ? Theme::rec : (len > 0 ? Theme::accent2 : Theme::dim));
        g.setFont (Theme::font (12.0f).withExtraKerningFactor (0.2f));
        g.drawText (cap ? "LISTENING" : (len > 0 ? "READY" : "IDLE"), rLeft.getX(), rLeft.getY() + 108, rLeft.getWidth(), 16, Justification::centred);
    }

    // centro: Word
    headerLine (rCenter, rCenter.getY() + 36);
    title (rCenter.withHeight (36), "Word");
    {
        const int sel = proc.getSelectedSamples();
        g.setColour (Theme::dim);
        g.setFont (Theme::font (13.0f));
        g.drawText (sel > 0 ? String ((double) sel / proc.getCaptureSampleRate(), 2) + " s" : String ("-"),
                    rCenter.withHeight (36).reduced (16, 0), Justification::centredRight);
    }

    // derecha: Effects + Pan
    headerLine (rRight, rRight.getY() + 34);
    title (rRight.withHeight (34), "Effects");
    headerLine (rRight, rRight.getY() + 164);
    title (Rectangle<int> (rRight.getX(), rRight.getY() + 165, rRight.getWidth(), 34), "Pan");

    // abajo: etiquetas de controles
    g.setColour (Theme::dim);
    g.setFont (Theme::font (12.0f).withExtraKerningFactor (0.2f));
    auto cap = [&] (Rectangle<int> r, const String& t) { g.drawText (t, r.getX(), rBottom.getY() + 14, r.getWidth(), 16, Justification::centred); };
    cap (repeatsSel.getBounds(), "REPEATS");
    cap (rateSel.getBounds(),    "RATE");
    cap (fadeKnob.getBounds(),   "FADE IN");
    cap (widthKnob.getBounds(),  "PAN WIDTH");
}

void WickEditor::resized()
{
    rLeft   = { 18,  76, 200, 280 };
    rCenter = { 228, 76, 554, 280 };
    rRight  = { 792, 76, 190, 280 };
    rBottom = { 18, 366, 964, 150 };
    rDrag   = { 18, 526, 964,  64 };
    rBpm    = { getWidth() - 24 - 150, 19, 150, 36 };

    captureBtn.setBounds (rLeft.getX() + 10, rLeft.getY() + 4, 28, 28);
    previewBtn.setBounds (rLeft.getX() + 16, rLeft.getY() + 146, 168, 44);
    saveBtn.setBounds    (rLeft.getX() + 16, rLeft.getY() + 196, 168, 44);

    waveform.setBounds (rCenter.getX() + 12, rCenter.getY() + 46, rCenter.getWidth() - 24, 150);
    pattern.setBounds  (rCenter.getX() + 12, rCenter.getY() + 204, rCenter.getWidth() - 24, 66);

    phoneBtn.setBounds    (rRight.getX() + 12, rRight.getY() + 40,  166, 36);
    chorusBtn.setBounds   (rRight.getX() + 12, rRight.getY() + 80,  166, 36);
    backverbBtn.setBounds (rRight.getX() + 12, rRight.getY() + 120, 166, 36);
    panSel.setBounds      (rRight.getX() + 16, rRight.getY() + 210, 158, 36);

    repeatsSel.setBounds (rBottom.getX() + 28,  rBottom.getY() + 56, 270, 46);
    rateSel.setBounds    (rBottom.getX() + 326, rBottom.getY() + 56, 290, 46);
    fadeKnob.setBounds   (rBottom.getX() + 644, rBottom.getY() + 28, 130, 116);
    widthKnob.setBounds  (rBottom.getX() + 802, rBottom.getY() + 28, 130, 116);

    dragPad.setBounds (rDrag);
}
