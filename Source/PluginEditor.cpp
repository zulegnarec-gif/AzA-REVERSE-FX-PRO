#include "PluginEditor.h"

// Las coordenadas son las de la imagen de referencia; el origen del plugin es (162,143).
namespace
{
constexpr int W = 829, H = 607, OX = 162, OY = 143;
const juce::Colour yellow (0xfffacc15), amber (0xffeab308), red (0xffef4444), grey (0xffd4d4d8), dim (0xffa1a1aa), back (0xff1d1d20);

juce::Rectangle<int> R (int x, int y, int w, int h) { return { x - OX, y - OY, w, h }; }
juce::Font font (float size, bool bold = false) { return juce::Font (juce::FontOptions (size, bold ? juce::Font::bold : juce::Font::plain)); }
void text (juce::Graphics& g, const juce::String& s, int cx, int y, float size = 12.0f, juce::Colour c = grey, bool bold = false)
{
    g.setColour (c); g.setFont (font (size, bold));
    g.drawText (s, R (cx - 90, y, 180, 14), juce::Justification::centred, false);
}
void waveIcon (juce::Graphics& g, float x, float cy, juce::Colour c)
{
    g.setColour (c);
    const int h[] = { 5, 10, 16, 9, 13, 6, 11 };
    for (int i = 0; i < 7; ++i) g.fillRect (x + i * 3.0f, cy - h[i] * 0.5f, 2.0f, (float) h[i]);
}
void playIcon (juce::Graphics& g, juce::Point<float> c, float s, juce::Colour col)
{
    juce::Path p; p.addTriangle (c.x - s * 0.4f, c.y - s * 0.55f, c.x - s * 0.4f, c.y + s * 0.55f, c.x + s * 0.6f, c.y);
    g.setColour (col); g.fillPath (p);
}
}

AzaLook::AzaLook()
{
    setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xff121215));
    setColour (juce::ComboBox::outlineColourId, juce::Colour (0xff45454c));
    setColour (juce::ComboBox::arrowColourId, grey);
    setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff18181b));
    setColour (juce::PopupMenu::highlightedBackgroundColourId, amber);
    setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::black);
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xff09090b));
    setColour (juce::BubbleComponent::outlineColourId, yellow);
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xfffde047));
}

void AzaLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float start, float end, juce::Slider& s)
{
    const auto area = juce::Rectangle<int> (x, y, w, h).toFloat();
    const auto c = area.getCentre();
    const float r = area.getWidth() * 0.5f - 5.0f, a = start + pos * (end - start);
    const bool isRed = s.getProperties().contains ("red");
    const auto ring = isRed ? red : yellow;
    auto arc = [&] (float to, juce::Colour col, float width)
    {
        juce::Path p; p.addCentredArc (c.x, c.y, r + 1, r + 1, 0, start, to, true);
        g.setColour (col); g.strokePath (p, { width, juce::PathStrokeType::curved, juce::PathStrokeType::rounded });
    };
    arc (end, juce::Colour (0xff0b0b0d), 4.0f);
    arc (a, ring.withAlpha (0.25f), 6.0f);
    arc (a, ring, 3.0f);
    const float body = r - 3;
    g.setGradientFill ({ juce::Colour (0xff77777f), c.x, c.y - body, juce::Colour (0xff19191c), c.x, c.y + body, false });
    g.fillEllipse (juce::Rectangle<float> (body * 2, body * 2).withCentre (c));
    g.setColour (isRed ? amber : juce::Colour (0xff2e2e33));
    g.fillEllipse (juce::Rectangle<float> ((body - 4) * 2, (body - 4) * 2).withCentre (c));
    g.setColour (isRed ? juce::Colour (0xffb91c1c) : yellow);
    g.drawLine ({ c.getPointOnCircumference (r * 0.3f, a), c.getPointOnCircumference (r * 0.72f, a) }, 2.5f);
}

void AzaLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool)
{
    auto a = b.getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (juce::Colour (over ? 0xff404047 : 0xff2b2b30)); g.fillRoundedRectangle (a, 5);
    g.setColour (juce::Colour (0xff4b4b52)); g.drawRoundedRectangle (a, 5, 1);
    g.setColour (grey); g.setFont (font (20, true));
    g.drawText (b.getButtonText(), a, juce::Justification::centred);
}

//==============================================================================
juce::Slider& Canvas::knob (const char* id, int cx, int cy, int r, const char* suffix, int decimals, bool isRed)
{
    auto* s = sliders.add (new juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox));
    addAndMakeVisible (s);
    s->setBounds (R (cx - r - 5, cy - r - 5, (r + 5) * 2, (r + 5) * 2));
    s->setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    if (isRed) s->getProperties().set ("red", true);
    sliderLinks.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
    const juce::String unit (suffix), key (id);
    s->textFromValueFunction = [unit, decimals, key, this] (double v) -> juce::String
    {
        if (key == "rate" && proc.apvts.getRawParameterValue ("sync")->load() > 0.5f)
        {
            const char* n[] = { "1/2", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/64" };
            return n[juce::jlimit (0, 7, juce::roundToInt (v))];
        }
        if (key == "rate") return juce::String (1.0 + v / 7.0 * 31.0, 1) + " Hz";
        if (unit == "%") return juce::String (juce::roundToInt (v * 100)) + " %";
        return juce::String (v, decimals) + unit;
    };
    s->setPopupDisplayEnabled (true, false, this);
    s->updateText();
    return *s;
}

PaintButton& Canvas::button (juce::Rectangle<int> bounds, const juce::String& tip)
{
    auto* b = buttons.add (new PaintButton());
    addAndMakeVisible (b); b->setBounds (bounds); b->setTooltip (tip);
    return *b;
}

PaintButton& Canvas::toggle (const char* id, juce::Rectangle<int> bounds, const juce::String& tip, bool isSwitch)
{
    auto& b = button (bounds, tip);
    b.setClickingTogglesState (true);
    buttonLinks.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, id, b));
    if (isSwitch)
        b.painter = [&b] (juce::Graphics& g, juce::Rectangle<float> a, bool)
        {
            g.setColour (juce::Colour (0xff131316)); g.fillRoundedRectangle (a, a.getHeight() / 2);
            g.setColour (juce::Colour (0xff4b4b52)); g.drawRoundedRectangle (a.reduced (0.5f), a.getHeight() / 2, 1);
            const float d = a.getHeight() - 4;
            g.setColour (b.getToggleState() ? yellow : juce::Colour (0xff71717a));
            g.fillEllipse (b.getToggleState() ? a.getRight() - d - 2 : 2.0f, 2.0f, d, d);
        };
    return b;
}

PaintButton& Canvas::led (const char* id, int x, int y, juce::Colour col, const juce::String& tip)
{
    auto& b = toggle (id, R (x - 2, y - 2, 16, 16), tip, false);
    b.painter = [&b, col] (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const bool on = b.getToggleState();
        if (on) { g.setColour (col.withAlpha (0.3f)); g.fillEllipse (a); }
        g.setColour (on ? col : juce::Colour (0xff55555c)); g.fillEllipse (a.reduced (2));
    };
    return b;
}

Canvas::Canvas (ReversaProcessor& p) : proc (p)
{
    setLookAndFeel (&look);
    setSize (W, H);

    knob ("revTime", 226, 326, 25, " s", 2);    knob ("preDelay", 306, 326, 23, " ms", 0);
    knob ("size", 845, 326, 25, "%", 0);        knob ("diffusion", 926, 326, 25, "%", 0);
    knob ("decay", 845, 414, 25, "%", 0);       knob ("damping", 926, 414, 25, "%", 0);
    knob ("threshold", 220, 556, 23, " dB", 1); knob ("release", 292, 556, 23, " ms", 0); knob ("hold", 363, 556, 23, " ms", 0);
    knob ("rate", 456, 556, 23, "", 0);         knob ("slices", 528, 556, 23, "", 0);     knob ("jitter", 601, 556, 23, "%", 0);
    knob ("stopSpeed", 698, 551, 23, " s", 2);
    knob ("lowCut", 220, 685, 24, " Hz", 0);    knob ("highCut", 292, 685, 24, " Hz", 0);
    knob ("revLen", 537, 684, 23, " s", 2);     knob ("speed", 608, 684, 23, " x", 2);    knob ("pitch", 680, 684, 23, " st", 0);
    knob ("input", 866, 532, 22, " dB", 1);     knob ("output", 866, 609, 22, " dB", 1);  knob ("mix", 866, 686, 22, "%", 0, true);

    auto& level = *sliders.add (new juce::Slider (juce::Slider::LinearHorizontal, juce::Slider::NoTextBox));
    addAndMakeVisible (level); level.setBounds (R (695, 425, 82, 18));
    level.setColour (juce::Slider::trackColourId, amber); level.setColour (juce::Slider::thumbColourId, yellow);
    sliderLinks.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, "level", level));

    // encabezado
    auto& folder = button (R (179, 214, 31, 29), "Cargar o guardar preset");
    folder.painter = [] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
    {
        g.setColour (juce::Colour (over ? 0xff404047 : 0xff2b2b30)); g.fillRoundedRectangle (a, 5);
        g.setColour (grey); g.fillRoundedRectangle (8, 8, 7, 4, 1); g.fillRoundedRectangle (8, 10, 16, 11, 1.5f);
    };
    folder.onClick = [this] { loadFile(); };

    addAndMakeVisible (presetBox); presetBox.setBounds (R (217, 214, 284, 29));
    for (int i = 0; i < proc.getNumPrograms(); ++i) presetBox.addItem (proc.getProgramName (i), i + 1);
    presetBox.setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
    presetBox.onChange = [this] { proc.setCurrentProgram (presetBox.getSelectedId() - 1); };

    for (int dir : { -1, 1 })
    {
        auto& b = button (R (dir < 0 ? 508 : 546, 214, 30, 29), dir < 0 ? "Preset anterior" : "Preset siguiente");
        b.painter = [dir] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
        {
            g.setColour (juce::Colour (over ? 0xff404047 : 0xff2b2b30)); g.fillRoundedRectangle (a, 5);
            g.setColour (grey); g.setFont (font (22, true)); g.drawText (dir < 0 ? "<" : ">", a, juce::Justification::centred);
        };
        b.onClick = [this, dir]
        {
            const int n = proc.getNumPrograms();
            presetBox.setSelectedId ((presetBox.getSelectedId() - 1 + dir + n) % n + 1);
        };
    }

    auto& capture = button (R (622, 181, 121, 39), "Graba la entrada (máx. 10 s). Pulsa otra vez para procesar.");
    capture.painter = [this] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
    {
        const bool on = proc.isCapturing();
        g.setColour (on ? red : (over ? juce::Colour (0xfffde047) : yellow)); g.fillRoundedRectangle (a, 5);
        const auto ink = on ? juce::Colours::white : juce::Colour (0xff1c1917);
        waveIcon (g, 12, a.getCentreY(), ink);
        g.setColour (ink); g.setFont (font (14, true));
        g.drawText (on ? "PARAR" : "CAPTURE", a.withTrimmedLeft (34), juce::Justification::centred);
    };
    capture.onClick = [this] { proc.toggleCapture(); };

    // motor
    led ("engineOn", 188, 280, yellow, "Motor de reversa");
    led ("spaceOn", 953, 280, yellow, "Size y Diffusion");
    auto& stopButton = button (R (214, 394, 38, 39), "Stop");
    stopButton.painter = [] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
    {
        g.setColour (juce::Colour (over ? 0xff404047 : 0xff2b2b30)); g.fillRoundedRectangle (a, 5);
        g.setColour (red); g.fillRoundedRectangle (a.withSizeKeepingCentre (15, 15), 2);
    };
    stopButton.onClick = [this] { proc.stop(); };
    auto& gateButton = toggle ("gateOn", R (277, 394, 38, 39), "Gate", false);
    gateButton.painter = [&gateButton] (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        const bool on = gateButton.getToggleState();
        g.setColour (juce::Colour (0xff2b2b30)); g.fillRoundedRectangle (a, 5);
        g.setColour (on ? yellow : juce::Colour (0xff4b4b52)); g.drawRoundedRectangle (a.reduced (0.5f), 5, 1);
        waveIcon (g, 9, a.getCentreY(), on ? yellow : dim);
    };

    auto& playButton = button (R (385, 399, 74, 37), "Play / Audition");
    playButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
    {
        g.setColour (over ? juce::Colour (0xfffde047) : yellow); g.fillRoundedRectangle (a, 5);
        const auto ink = juce::Colour (0xff1c1917);
        if (proc.isPlaying()) { g.setColour (ink); g.fillRect (a.getCentreX() - 7, a.getCentreY() - 8, 14.0f, 16.0f); }
        else playIcon (g, a.getCentre(), 16, ink);
    };
    playButton.onClick = [this] { proc.isPlaying() ? proc.stop() : proc.play (mode); };

    auto& monitor = toggle ("monitor", R (491, 407, 53, 23), "Monitor: escuchar la entrada durante la audicion", true);
    monitor.painter = [&monitor] (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        g.setColour (juce::Colour (0xff131316)); g.fillRoundedRectangle (a, a.getHeight() / 2);
        g.setColour (juce::Colour (0xff4b4b52)); g.drawRoundedRectangle (a.reduced (0.5f), a.getHeight() / 2, 1);
        g.setColour (monitor.getToggleState() ? yellow : juce::Colour (0xff71717a)); g.fillEllipse (2, 2, 19, 19);
        juce::Path p; p.addCentredArc (39, 11, 5.5f, 5.5f, 0, -1.57f, 1.57f, true);
        g.setColour (dim); g.strokePath (p, juce::PathStrokeType (2)); g.fillRect (33, 11, 3, 6); g.fillRect (43, 11, 3, 6);
    };

    auto& modeButton = button (R (606, 424, 36, 18), "Cambiar: Vocal Ref / Dry / Wet");
    modeButton.painter = [this] (juce::Graphics& g, juce::Rectangle<float>, bool)
    {
        g.setColour (juce::Colour (0xff131316)); g.fillRoundedRectangle (4, 3, 28, 13, 6.5f);
        g.setColour (yellow); g.fillEllipse (6.0f + mode * 7.5f, 5, 9, 9);
    };
    modeButton.onClick = [this] { mode = (mode + 1) % 3; if (proc.isPlaying()) proc.play (mode); repaint(); };

    for (auto bounds : { R (594, 283, 185, 48), R (610, 348, 46, 46) })
    {
        auto& b = button (bounds, "Audición previa del efecto (solo wet)");
        const bool round = bounds.getWidth() == 46;
        b.painter = [round] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
        {
            if (round)
            {
                g.setColour (juce::Colour (over ? 0xff404047 : 0xff26262a)); g.fillEllipse (a.reduced (3));
                g.setColour (juce::Colour (0xff7f1d1d)); g.drawEllipse (a.reduced (1), 2);
                g.setColour (yellow); g.drawEllipse (a.reduced (4), 3);
                playIcon (g, a.getCentre(), 15, red);
                return;
            }
            g.setColour (juce::Colour (over ? 0xff29292e : 0xff1c1c1f)); g.fillRoundedRectangle (a.reduced (1), 8);
            g.setColour (red); g.drawRoundedRectangle (a.reduced (1), 8, 2);
            juce::Path phones; phones.addCentredArc (26, 24, 11, 11, 0, -1.57f, 1.57f, true);
            g.setColour (yellow); g.strokePath (phones, juce::PathStrokeType (3));
            g.fillRoundedRectangle (13, 23, 6, 11, 2); g.fillRoundedRectangle (33, 23, 6, 11, 2);
            g.setColour (juce::Colours::white); g.setFont (font (14.5f, true)); g.drawText (juce::String::fromUTF8 ("AUDICIÓN PREVIA"), 46, 8, 135, 18, juce::Justification::left);
            g.setColour (grey); g.setFont (font (11)); g.drawText ("PREVIEW FX", 46, 27, 130, 14, juce::Justification::left);
        };
        b.onClick = [this] { proc.play (2); };
    }

    // efectos
    auto& power = toggle ("gateOn", R (186, 500, 18, 18), "Encender Gate", false);
    power.painter = [&power] (juce::Graphics& g, juce::Rectangle<float>, bool)
    {
        juce::Path arc; arc.addCentredArc (9, 9, 6.5f, 6.5f, 0, 0.6f, 5.68f, true);
        g.setColour (power.getToggleState() ? yellow : juce::Colour (0xff71717a));
        g.strokePath (arc, juce::PathStrokeType (2)); g.fillRect (8, 1, 2, 8);
    };
    led ("stutterOn", 426, 503, yellow, "Encender Stutter");
    toggle ("sync", R (565, 501, 29, 16), "Sincronizar al tempo del proyecto", true);
    led ("vinylOn", 665, 503, red, "Activar Vinyl Stop");
    auto& trigger = button (R (750, 536, 38, 39), "Trigger: frenado de vinilo");
    trigger.painter = [] (juce::Graphics& g, juce::Rectangle<float> a, bool over)
    {
        g.setColour (juce::Colour (over ? 0xff404047 : 0xff2b2b30)); g.fillRoundedRectangle (a, 5);
        g.setColour (juce::Colour (0xfff59e0b)); g.drawRoundedRectangle (a.reduced (1), 5, 2);
        g.setColour (red); g.fillRoundedRectangle (a.withSizeKeepingCentre (22, 22), 4);
        g.setColour (juce::Colour (0xfffee2e2)); g.fillEllipse (a.withSizeKeepingCentre (8, 8));
    };
    trigger.onClick = [this] { proc.vinylStop(); };
    led ("filtersOn", 188, 630, yellow, "Encender filtros");
    toggle ("steep", R (416, 629, 29, 15), "Pendiente de 12 o 24 dB", true);

    auto& mask = toggle ("mask", R (731, 674, 61, 23), "Ocultar la onda anterior mientras se recalcula", false);
    mask.painter = [&mask] (juce::Graphics& g, juce::Rectangle<float> a, bool)
    {
        g.setColour (juce::Colour (0xff141417)); g.fillRoundedRectangle (a, 4);
        g.setColour (juce::Colour (0xff4b4b52)); g.drawRoundedRectangle (a.reduced (0.5f), 4, 1);
        g.setColour (yellow); g.fillRoundedRectangle (mask.getToggleState() ? 31.0f : 2.0f, 2, 28, 19, 3);
    };

    startTimerHz (30);
}

Canvas::~Canvas() { setLookAndFeel (nullptr); }

void Canvas::loadFile()
{
    juce::PopupMenu m;
    m.addItem (1, "Cargar preset..."); m.addItem (2, "Guardar preset...");
    juce::Component::SafePointer<Canvas> self (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetScreenArea ({ localPointToGlobal (juce::Point<int> (17, 100)), localPointToGlobal (juce::Point<int> (48, 101)) }), [self] (int choice)
    {
        if (self == nullptr || choice == 0) return;
        self->chooser = std::make_unique<juce::FileChooser> ("Preset AzA-REVERSA",
            juce::File::getSpecialLocation (juce::File::userDocumentsDirectory), "*.azarev");
        const bool save = choice == 2;
        const int chooserFlags = juce::FileBrowserComponent::canSelectFiles
            | (save ? juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::warnAboutOverwriting
                    : juce::FileBrowserComponent::openMode);
        self->chooser->launchAsync (chooserFlags, [self, save] (const juce::FileChooser& fc)
        {
            const auto file = fc.getResult();
            if (self == nullptr || file == juce::File()) return;
            auto& state = self->proc.apvts;
            if (save) state.copyState().createXml()->writeTo (file.withFileExtension ("azarev"));
            else if (auto xml = juce::parseXML (file))
                if (xml->hasTagName (state.state.getType())) state.replaceState (juce::ValueTree::fromXml (*xml));
        });
    });
}

static std::vector<float> peaks (const juce::AudioBuffer<float>& b, int bins)
{
    std::vector<float> v ((size_t) bins, 0.0f);
    const int n = b.getNumSamples();
    if (n == 0) return v;
    float top = 0.0001f;
    for (int i = 0; i < bins; ++i)
    {
        const int a = (int) ((juce::int64) n * i / bins), z = juce::jmax (a + 1, (int) ((juce::int64) n * (i + 1) / bins));
        v[(size_t) i] = b.getMagnitude (a, juce::jmin (z, n) - a);
        top = juce::jmax (top, v[(size_t) i]);
    }
    for (auto& x : v) x /= top;
    return v;
}

void Canvas::rebuildWaves()
{
    if (auto r = proc.getResult()) { mainWave = peaks (r->ref, 113); wetWave = peaks (r->wet, 44); }
}

void Canvas::timerCallback()
{
    if (seenVersion != proc.getResultVersion()) { seenVersion = proc.getResultVersion(); rebuildWaves(); }
    levelL = juce::jmax (proc.vuL.load(), levelL * 0.85f);
    levelR = juce::jmax (proc.vuR.load(), levelR * 0.85f);
    for (auto* b : buttons) b->repaint();
    repaint();
}

void Canvas::paint (juce::Graphics& g)
{
    g.fillAll (back);
    g.setColour (yellow); g.setFont (font (27, true));
    g.drawText ("AzA-REVERSA FX PRO", R (179, 155, 300, 30), juce::Justification::left, false);
    g.setColour (dim); g.drawRoundedRectangle (R (471, 161, 46, 20).toFloat(), 4, 1);
    text (g, "VST3", 494, 164, 12, grey, true);
    g.setColour (grey); g.setFont (font (13.5f));
    g.drawText ("REVERSE VOCAL REVERB FX", R (179, 187, 280, 16), juce::Justification::left, false);

    auto panel = [&g] (juce::Rectangle<int> a)
    {
        g.setGradientFill ({ juce::Colour (0xff29292d), 0, (float) a.getY(), juce::Colour (0xff222226), 0, (float) a.getBottom(), false });
        g.fillRoundedRectangle (a.toFloat(), 8);
        g.setColour (juce::Colour (0xff47474e)); g.drawRoundedRectangle (a.toFloat(), 8, 1);
    };
    for (auto a : { R (177, 269, 183, 200), R (360, 269, 432, 200), R (792, 269, 183, 200), R (177, 491, 229, 119), R (415, 491, 229, 119),
                    R (654, 491, 156, 119), R (819, 491, 156, 246), R (177, 619, 304, 118), R (490, 619, 320, 118), R (766, 159, 208, 84) })
        panel (a);

    // arrastrar al DAW
    g.setColour (yellow);
    { juce::Path p; p.startNewSubPath (804.0f - OX, 191.0f - OY); p.quadraticTo (804.0f - OX, 180.0f - OY, 815.0f - OX, 180.0f - OY); p.lineTo (826.0f - OX, 180.0f - OY);
      g.strokePath (p, juce::PathStrokeType (3)); juce::Path t; t.addTriangle (824.0f - OX, 173.0f - OY, 824.0f - OX, 187.0f - OY, 834.0f - OX, 180.0f - OY); g.fillPath (t); }
    text (g, "AUDIO", 819, 190, 11.5f, yellow, true); text (g, "DRAG", 819, 202, 11.5f, yellow, true);
    text (g, "DRAG TO DAW", 820, 221, 11); text (g, "->", 857, 193, 13, dim);
    auto drag = R (874, 167, 92, 67);
    g.setColour (juce::Colour (0xff27272a)); g.fillRoundedRectangle (drag.toFloat(), 5);
    g.setColour (juce::Colour (0xff71717a)); g.drawRoundedRectangle (drag.toFloat(), 5, 1);
    g.setColour (grey);
    for (size_t i = 0; i < wetWave.size(); ++i)
    {
        const float h = juce::jmax (1.0f, wetWave[i] * 52.0f);
        g.fillRect ((float) drag.getX() + 2 + (float) i * 2, (float) drag.getCentreY() - h / 2, 1.3f, h);
    }

    // visor
    g.setColour (juce::Colour (0xff0e0e10)); g.fillRoundedRectangle (R (361, 270, 430, 115).toFloat(), 4);
    const auto wave = R (364, 272, 426, 104).toFloat();
    const bool stale = proc.isRendering() && proc.apvts.getRawParameterValue ("mask")->load() > 0.5f;
    juce::ColourGradient grad (juce::Colour (0xffdc2626), 0, wave.getY(), juce::Colour (0xffdc2626), 0, wave.getBottom(), false);
    grad.addColour (0.3, juce::Colour (0xfff97316)); grad.addColour (0.5, yellow); grad.addColour (0.7, juce::Colour (0xfff97316));
    g.setGradientFill (grad);
    if (stale) g.setOpacity (0.2f);
    for (size_t i = 0; i < mainWave.size(); ++i)
    {
        const float h = juce::jmax (1.0f, mainWave[i] * 96.0f);
        g.fillRect (wave.getX() + (float) i * 2, wave.getCentreY() - h / 2, 1.3f, h);
    }
    g.setColour (yellow); g.fillRect (wave.getX(), wave.getCentreY(), wave.getWidth(), 1.0f);
    if (proc.isPlaying()) { g.setColour (juce::Colours::white); g.fillRect (wave.getX() + juce::jlimit (0.0f, 1.0f, proc.getProgress()) * 226.0f, wave.getY(), 1.5f, 90.0f); }
    if (mainWave.empty()) text (g, proc.isCapturing() ? "GRABANDO..." : "PULSA CAPTURE", 478, 296, 12, dim);
    g.setColour (juce::Colour (0xff52525b)); g.fillRect (R (372, 375, 30, 1)); g.fillRect (R (554, 375, 30, 1));
    text (g, "REVERSE REVERB ENGINE", 478, 369, 10.5f, dim);

    panel (R (594, 326, 185, 91));
    { juce::Path t; t.addTriangle (672.0f - OX, 330.0f - OY, 686.0f - OX, 330.0f - OY, 679.0f - OX, 338.0f - OY); g.setColour (red); g.fillPath (t); }
    text (g, "->", 674, 364, 13, dim);
    const auto mini = R (690, 348, 79, 45);
    g.setColour (juce::Colour (0xff111113)); g.fillRoundedRectangle (mini.toFloat(), 5);
    g.setColour (yellow);
    for (size_t i = 0; i < wetWave.size(); i += 1)
    {
        const float h = juce::jmax (1.0f, wetWave[i] * 36.0f);
        g.fillRect ((float) mini.getX() + 3 + (float) i * 1.65f, (float) mini.getCentreY() - h / 2, 1.1f, h);
    }
    text (g, "FX PREVIEW", 633, 396, 10.5f); text (g, "PREVIEW", 730, 396, 10.5f, dim);
    text (g, "PLAY / AUDITION", 422, 444, 11.5f); text (g, "MONITOR", 517, 444, 11.5f); text (g, "PREVIEW LEVEL", 736, 444, 10.5f);
    g.setFont (font (10.5f));
    const char* names[] = { "VOCAL REF", "DRY", "WET" };
    const int xs[] = { 562, 625, 656 }, ws[] = { 58, 26, 28 };
    for (int i = 0; i < 3; ++i)
    {
        g.setColour (i == mode ? yellow : grey);
        g.drawText (names[i], R (xs[i], 444, ws[i], 14), juce::Justification::centred, false);
    }
    g.setColour (dim); g.drawText ("/", R (619, 444, 8, 14), juce::Justification::centred); g.drawText ("/", R (649, 444, 8, 14), juce::Justification::centred);

    text (g, "REV TIME", 226, 356); text (g, "PRE-DELAY", 306, 356); text (g, "SIZE", 845, 356); text (g, "DIFFUSION", 926, 356);
    text (g, "DECAY", 845, 443); text (g, "DAMPING", 926, 443); text (g, "Stop", 233, 438); text (g, "Gate", 296, 438);

    auto title = [&g] (const char* s, int x, int y) { g.setColour (juce::Colours::white); g.setFont (font (14.5f, true)); g.drawText (s, R (x, y, 140, 16), juce::Justification::left, false); };
    title ("GATE", 209, 501); title ("STUTTER", 448, 501); title ("VINYL STOP", 683, 501); title ("FILTERS", 209, 628); title ("TIME & PITCH", 523, 628);
    g.setColour (grey); g.setFont (font (11)); g.drawText ("SYNC", R (599, 503, 40, 13), juce::Justification::left);
    text (g, "Threshold", 220, 584); text (g, "Release", 292, 584); text (g, "Hold", 363, 584);
    text (g, "Rate", 456, 584); text (g, "Slices", 528, 584); text (g, "Jitter", 601, 584);
    text (g, "Pitch bend /", 699, 579, 11); text (g, "stop speed", 699, 592, 11); text (g, "Trigger", 768, 580, 11);
    text (g, "Low Cut", 220, 712); text (g, "High Cut", 292, 712); text (g, "Reverse length", 537, 712, 11.5f);
    text (g, "Speed", 608, 712); text (g, "Pitch Shift", 680, 712, 11.5f); text (g, "Mask Stale", 761, 704, 11.5f);
    text (g, "Input", 866, 558); text (g, "Output", 866, 635); text (g, "Dry/Wet", 866, 713); text (g, "VU", 921, 712, 11, dim); text (g, "VU", 953, 712, 11, dim);

    g.setColour (grey);
    { juce::Path p; p.startNewSubPath (451.0f - OX, 641.0f - OY); p.lineTo (457.0f - OX, 641.0f - OY); p.lineTo (464.0f - OX, 632.0f - OY); p.lineTo (471.0f - OX, 632.0f - OY);
      g.strokePath (p, juce::PathStrokeType (1.5f)); }
    g.setColour (yellow); g.drawEllipse (R (503, 629, 14, 14).toFloat(), 1.8f);
    g.drawLine (510.0f - OX, 632.0f - OY, 510.0f - OX, 636.0f - OY, 1.8f); g.drawLine (510.0f - OX, 636.0f - OY, 514.0f - OX, 638.0f - OY, 1.8f);

    // medidor del gate
    g.setColour (juce::Colour (0xff0d0d0f)); g.fillRect (R (294, 502, 99, 14));
    const float in = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (levelL, -60.0f) / 60.0f);
    for (int i = 0; i < 19; ++i)
    {
        g.setColour ((float) i < in * 19 ? yellow : juce::Colour (0xff4a4012));
        g.fillRect (R (296 + i * 5, 504, 3, 10));
    }

    // vúmetros
    const float lv[] = { levelL, levelR };
    for (int c = 0; c < 2; ++c)
    {
        const int x = 916 + c * 30;
        const float v = juce::jlimit (0.0f, 1.0f, 1.0f + juce::Decibels::gainToDecibels (lv[c], -60.0f) / 40.0f);
        g.setColour (lv[c] >= 0.99f ? red : juce::Colour (0xff7f1d1d)); g.fillRect (R (x, 503, 11, 6));
        g.setColour (juce::Colour (0xff0b0b0d)); g.fillRect (R (x, 514, 11, 192));
        for (int i = 0; i < 48; ++i)
        {
            const float f = (float) i / 48.0f; const bool on = f < v;
            g.setColour (f > 0.86f ? (on ? red : juce::Colour (0xff451a1a)) : f > 0.72f ? (on ? juce::Colour (0xfff97316) : juce::Colour (0xff43260f))
                                                                             : (on ? yellow : juce::Colour (0xff3a340f)));
            g.fillRect (R (x + 2, 702 - i * 4, 7, 3));
        }
    }
    const char* marks[] = { "0", "-4", "-8", "-12", "-16", "-20", "-24", "-28", "-32", "-40" };
    for (int i = 0; i < 10; ++i) text (g, marks[i], 936, 512 + i * 20, 9, dim);

    // curva de filtros
    const auto fc = R (338, 656, 131, 69).toFloat();
    g.setColour (juce::Colour (0xff0c0c0e)); g.fillRoundedRectangle (fc, 4);
    g.setColour (juce::Colour (0xff2c2c31));
    for (int x = 13; x < 131; x += 13) g.drawVerticalLine ((int) fc.getX() + x, fc.getY(), fc.getBottom());
    for (int y = 7; y < 69; y += 11) g.drawHorizontalLine ((int) fc.getY() + y, fc.getX(), fc.getRight());
    auto val = [this] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const bool on = val ("filtersOn") > 0.5f; const double n = val ("steep") > 0.5f ? 2 : 1;
    juce::Path curve;
    for (int x = 0; x <= 131; ++x)
    {
        const double f = 20.0 * std::pow (1000.0, x / 131.0);
        const double m = on ? std::pow (1.0 / std::sqrt (1 + std::pow (val ("lowCut") / f, 4)) / std::sqrt (1 + std::pow (f / val ("highCut"), 4)), n) : 1.0;
        const float y = fc.getY() + juce::jmin (68.0f, 22.0f - 64.0f * (float) std::log10 (m));
        x == 0 ? curve.startNewSubPath (fc.getX(), y) : curve.lineTo (fc.getX() + (float) x, y);
    }
    g.setColour (yellow); g.strokePath (curve, juce::PathStrokeType (1.8f));
    g.setColour (juce::Colour (0xff3f3f46)); g.drawRoundedRectangle (fc, 4, 1);
}

void Canvas::mouseDown (const juce::MouseEvent& e)
{
    draggingOut = false;
    filterDrag = 0;
    const auto fc = R (338, 656, 131, 69);
    if (fc.contains (e.getPosition()))
    {
        filterDrag = e.x < fc.getCentreX() ? 1 : 2;
        proc.apvts.getParameter (filterDrag == 1 ? "lowCut" : "highCut")->beginChangeGesture();
        mouseDrag (e);
    }
}

void Canvas::mouseDrag (const juce::MouseEvent& e)
{
    const auto fc = R (338, 656, 131, 69);
    if (filterDrag != 0)
    {
        const float x = juce::jlimit (0.0f, 1.0f, (float) (e.x - fc.getX()) / (float) fc.getWidth());
        auto* p = proc.apvts.getParameter (filterDrag == 1 ? "lowCut" : "highCut");
        p->setValueNotifyingHost (p->convertTo0to1 (20.0f * std::pow (1000.0f, x)));
        return;
    }
    if (! draggingOut && R (874, 167, 92, 67).contains (e.getMouseDownPosition()) && e.getDistanceFromDragStart() > 6)
    {
        draggingOut = true;
        const auto file = proc.exportWav();
        if (file.existsAsFile())
            juce::DragAndDropContainer::performExternalDragDropOfFiles ({ file.getFullPathName() }, false, this);
    }
}

void Canvas::mouseUp (const juce::MouseEvent&)
{
    if (filterDrag != 0) proc.apvts.getParameter (filterDrag == 1 ? "lowCut" : "highCut")->endChangeGesture();
    filterDrag = 0;
}

//==============================================================================
ReversaEditor::ReversaEditor (ReversaProcessor& p) : AudioProcessorEditor (p), canvas (p)
{
    addAndMakeVisible (canvas);
    setResizable (true, true);
    setResizeLimits (W * 3 / 4, H * 3 / 4, W * 2, H * 2);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setSize (W, H);
}

void ReversaEditor::resized()
{
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / W));
}
