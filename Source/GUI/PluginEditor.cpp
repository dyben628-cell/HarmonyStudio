#include "PluginEditor.h"
#include <BinaryData.h>
using juce::Colour;
using R = juce::Rectangle<int>;
static const Colour voiceColour[4] { Colour (0xff19c8ff), Colour (0xffc45cff), Colour (0xff35f07a), Colour (0xffffc21f) };

NeonLook::NeonLook()
{
    setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, Colour (0xff19a8ff));
    setColour (juce::Slider::thumbColourId, Colour (0xffe8eefc));
    setColour (juce::ComboBox::backgroundColourId, Colour (0xff0b1240));
    setColour (juce::PopupMenu::backgroundColourId, Colour (0xff0b1240));
    setColour (juce::TextButton::buttonColourId, Colour (0xff101848));
    setColour (juce::TextButton::buttonOnColourId, Colour (0xff1577ff));
}

void NeonLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&)
{
    const auto r = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (4);
    const float rad = juce::jmin (r.getWidth(), r.getHeight()) / 2, cx = r.getCentreX(), cy = r.getCentreY();
    const float ang = a0 + pos * (a1 - a0);
    juce::Path back, arc;
    back.addCentredArc (cx, cy, rad, rad, 0, a0, a1, true);
    arc.addCentredArc (cx, cy, rad, rad, 0, a0, ang, true);
    g.setColour (Colour (0xff1b2466)); g.strokePath (back, juce::PathStrokeType (5));
    g.setColour (Colour (0xff19c8ff)); g.strokePath (arc, juce::PathStrokeType (5));
    const float k = rad - 7;
    g.setGradientFill ({ Colour (0xffaab4d8), cx, cy - k, Colour (0xff1a2048), cx, cy + k, false });
    g.fillEllipse (cx - k, cy - k, 2 * k, 2 * k);
    g.setColour (juce::Colours::white);
    g.drawLine (cx + std::sin (ang) * k * 0.45f, cy - std::cos (ang) * k * 0.45f,
                cx + std::sin (ang) * k * 0.9f,  cy - std::cos (ang) * k * 0.9f, 3);
}

juce::Slider& HarmonyCanvas::slider (const juce::String& id, R b, juce::Slider::SliderStyle style)
{
    auto* s = sliders.add (new juce::Slider (style, juce::Slider::TextBoxBelow));
    s->setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 22);
    s->setBounds (b); addAndMakeVisible (s);
    sa.add (new juce::AudioProcessorValueTreeState::SliderAttachment (proc.apvts, id, *s));
    return *s;
}
void HarmonyCanvas::combo (const juce::String& id, R b)
{
    auto* c = combos.add (new juce::ComboBox());
    c->addItemList (dynamic_cast<juce::AudioParameterChoice*> (proc.apvts.getParameter (id))->choices, 1);
    c->setBounds (b); addAndMakeVisible (c);
    ca.add (new juce::AudioProcessorValueTreeState::ComboBoxAttachment (proc.apvts, id, *c));
}
void HarmonyCanvas::toggle (const juce::String& id, const juce::String& text, R b)
{
    auto* t = buttons.add (new juce::TextButton (text));
    t->setClickingTogglesState (true); t->setBounds (b); addAndMakeVisible (t);
    ba.add (new juce::AudioProcessorValueTreeState::ButtonAttachment (proc.apvts, id, *t));
}

HarmonyCanvas::HarmonyCanvas (HarmonyProcessor& p) : proc (p)
{
    singer = juce::ImageCache::getFromMemory (BinaryData::singer_jpg, BinaryData::singer_jpgSize);
    using S = juce::Slider;
    combo ("key", { 590, 242, 130, 40 });  combo ("scale", { 800, 242, 205, 40 });
    toggle ("auto", "Tonalidad auto", { 500, 300, 190, 40 });
    toggle ("choir", "Real Human Choir", { 700, 300, 200, 40 });
    combo ("layers", { 910, 300, 95, 40 });

    for (int i = 0; i < 4; ++i) {
        const auto n = juce::String (i + 1);
        const int y = 362 + i * 74, x = 1055 + i * 116;
        toggle ("on" + n, "ON", { 620, y + 14, 50, 36 });
        if (i > 0) combo ("int" + n, { 680, y + 14, 135, 36 });
        slider ("form" + n, { 825, y + 2, 175, 66 }, S::LinearHorizontal);   // formant
        slider ("gain" + n, { x + 12, 240, 80, 250 }, S::LinearVertical);
        slider ("pan" + n, { x + 12, 495, 80, 88 }, S::RotaryHorizontalVerticalDrag);
        toggle ("mute" + n, "Mute", { x + 4, 590, 46, 34 });
        toggle ("solo" + n, "Solo", { x + 54, 590, 46, 34 });
    }
    const char* ids[] { "intensity","natural","correct","reverb","delay","htime","vibrato","width","conson","drywet" };
    for (int i = 0; i < 10; ++i)
        slider (ids[i], { 28 + (i % 5) * 130, 724 + (i / 5) * 108, 110, 88 }, S::RotaryHorizontalVerticalDrag);
    slider ("output", { 1300, 750, 130, 150 }, S::RotaryHorizontalVerticalDrag);
    toggle ("bypass", "Bypass", { 1340, 955, 160, 48 });
    setSize (1536, 1024);
    startTimerHz (30);
}

void HarmonyCanvas::timerCallback()
{
    for (int i = 0; i < 4; ++i) history[i][head] = proc.meter[i];
    head = (head + 1) % 200;
    repaint();
}

void HarmonyCanvas::paint (juce::Graphics& g)
{
    g.setGradientFill ({ Colour (0xff101a66), 0, 0, Colour (0xff05061a), 1536, 1024, false }); g.fillAll();
    g.drawImage (singer, juce::Rectangle<float> (0, 120, 462, 552));
    auto text = [&] (const juce::String& t, R b, float size, Colour c, juce::Justification j = juce::Justification::centred) {
        g.setColour (c); g.setFont (juce::Font (juce::FontOptions (size, juce::Font::bold))); g.drawText (t, b, j); };
    auto panel = [&] (R b) {
        g.setColour (Colour (0xd0121c55)); g.fillRoundedRectangle (b.toFloat(), 18);
        g.setColour (Colour (0xff7f9cff)); g.drawRoundedRectangle (b.toFloat(), 18, 2); };
    const auto white = juce::Colours::white;
    const auto left = juce::Justification::centredLeft;

    text ("HARMONY STUDIO", { 250, 35, 420, 60 }, 46, white, left);
    text ("by Joseph Tineo", { 320, 92, 320, 45 }, 36, Colour (0xffffe23a), left);
    text ("Vocal Harmonizer & Choir Creator", { 690, 55, 520, 40 }, 24, white, left);

    panel ({ 466, 168, 560, 496 }); panel ({ 1045, 140, 475, 524 });
    panel ({ 12, 680, 660, 244 });  panel ({ 690, 686, 570, 238 }); panel ({ 1275, 686, 245, 238 });
    text (juce::String::fromUTF8 ("Armonías Inteligentes"), { 500, 185, 400, 35 }, 25, white, left);
    text ("Tonalidad", { 490, 242, 100, 40 }, 19, white, left);
    text ("Escala", { 730, 242, 70, 40 }, 19, white, left);
    text ("Mezclador de Voces", { 1070, 158, 400, 36 }, 25, white, left);
    text (juce::String::fromUTF8 ("Configuración Avanzada"), { 30, 690, 400, 30 }, 19, white, left);
    text (juce::String::fromUTF8 ("Vista de Armonías"), { 712, 694, 300, 30 }, 19, white, left);
    text ("Salida", { 1293, 696, 120, 30 }, 21, white, left);

    for (int i = 0; i < 4; ++i) {
        const int y = 362 + i * 74, x = 1055 + i * 116;
        g.setColour (voiceColour[i].withAlpha (0.18f)); g.fillRoundedRectangle (478.f, (float) y, 536.f, 68.f, 12);
        text ("Voz " + juce::String (i + 1), { 494, y + 8, 110, 28 }, 21, voiceColour[i], left);
        text (i == 0 ? "Principal" : "Formant ->", { 494, y + 36, 110, 22 }, 15, white, left);
        text ("Voz " + juce::String (i + 1), { x, 208, 104, 28 }, 19, voiceColour[i]);
        const float m = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (proc.meter[i].load()) + 48) / 48);
        g.setColour (voiceColour[i]); g.fillRect ((float) x + 6, 460 - 200 * m, 9.f, 200 * m);
    }
    const char* names[] { "Intensidad","Naturalidad","Corrección","Reverb","Delay","Timing","Vibrato","Anchura","Consonantes","Dry/Wet" };
    for (int i = 0; i < 10; ++i)
        text (juce::String::fromUTF8 (names[i]), { 28 + (i % 5) * 130, 810 + (i / 5) * 108 - 2, 110, 18 }, 14, white);

    for (int v = 0; v < 4; ++v) {           // historial real del nivel de cada voz
        g.setColour (voiceColour[v]);
        for (int n = 0; n < 200; ++n) {
            const float h = juce::jmin (1.f, history[v][(head + n) % 200]) * 80;
            g.fillRect (710.f + n * 2.65f, 735.f + v * 45 - h * 0.25f + 8, 1.8f, h * 0.5f + 1);
        }
    }
    const float o = juce::jlimit (0.f, 1.f, (juce::Decibels::gainToDecibels (proc.outPeak.load()) + 48) / 48);
    g.setGradientFill ({ juce::Colours::orange, 0, 710, juce::Colours::lime, 0, 905, false });
    g.fillRect (1460.f, 905 - 190 * o, 30.f, 190 * o);

    const float f = proc.f0;
    juce::String status = f > 0 ? "Voz: " + juce::MidiMessage::getMidiNoteName (juce::roundToInt (69 + 12 * std::log2 (f / 440.f)), true, true, 4)
                                : juce::String ("Esperando voz");
    if (proc.apvts.getRawParameterValue ("auto")->load() > 0.5f)
        status << "  |  Detectado: " << juce::MidiMessage::getMidiNoteName (proc.detectedKey, true, false, 4)
               << (proc.detectedMinor ? " menor" : " mayor");
    text (status, { 40, 955, 700, 48 }, 21, white, left);
}

HarmonyEditor::HarmonyEditor (HarmonyProcessor& p) : AudioProcessorEditor (p), canvas (p)
{
    setLookAndFeel (&look);
    addAndMakeVisible (canvas);
    setResizable (true, true);
    setResizeLimits (768, 512, 1920, 1280);
    getConstrainer()->setFixedAspectRatio (1.5);
    setSize (1152, 768);
}
void HarmonyEditor::resized() { canvas.setTransform (juce::AffineTransform::scale (getWidth() / 1536.f)); }
