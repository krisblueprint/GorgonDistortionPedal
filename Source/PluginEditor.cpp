#include "PluginEditor.h"
using namespace juce;

namespace
{
const Colour ink (0xff10191c), body (0xff1d3338), scaleLine (0xff2a474c), bone (0xffece4d0),
             dim (0xff9db0ab), coral (0xffff6b4a), knobFace (0xff0c1214);
constexpr int W = 560, H = 664;

Font font (float size, bool bold = false)
{
    return Font (FontOptions (size, bold ? Font::bold : Font::plain));
}

struct Preset { const char* name; float v[10]; int modern; };
// gain, level, cut, blend, gate, low, grind, mid, midfreq, presence
const Preset presetList[] = {
    { "Swedish Chainsaw",  { 10, -8, 20, 0, 2.5f, 16, 16, 0, 400, 0 }, 0 },
    { "Tight Modern",      { 6.5f, -6, 190, 0, 4, 5, 6, 3, 500, 2 }, 1 },
    { "Scooped Grave",     { 8, -4, 60, 0, 3, 11, 10, -8, 450, 3 }, 0 },
    { "Boost into Amp",    { 1.5f, 3, 240, 0, 2, -2, 5, 3, 600, 0 }, 1 },
    { "Bass, Clean Blend", { 7, -3, 130, 50, 1.5f, 5, 8, 0, 350, -3 }, 0 },
};
const char* const presetIds[] = { "gain", "level", "cut", "blend", "gate", "low", "grind", "mid", "midfreq", "presence" };
}

GorgonLook::GorgonLook()
{
    setColour (ComboBox::backgroundColourId, ink);
    setColour (ComboBox::outlineColourId, scaleLine);
    setColour (ComboBox::textColourId, bone);
    setColour (ComboBox::arrowColourId, dim);
    setColour (PopupMenu::backgroundColourId, ink);
    setColour (PopupMenu::textColourId, bone);
    setColour (PopupMenu::highlightedBackgroundColourId, coral);
    setColour (PopupMenu::highlightedTextColourId, ink);
}

void GorgonLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    const auto area = Rectangle<int> (x, y, w, h).toFloat().reduced (3);
    const float r = jmin (area.getWidth(), area.getHeight()) / 2;
    const auto c = area.getCentre();
    const float angle = a0 + pos * (a1 - a0), arcR = r - 2, kr = r * 0.76f;
    const float from = s.getProperties()["bipolar"] ? (a0 + a1) / 2 : a0;

    Path track, value;
    track.addCentredArc (c.x, c.y, arcR, arcR, 0, a0, a1, true);
    g.setColour (ink);
    g.strokePath (track, PathStrokeType (4, PathStrokeType::curved, PathStrokeType::rounded));
    value.addCentredArc (c.x, c.y, arcR, arcR, 0, jmin (from, angle), jmax (from, angle), true);
    g.setColour (coral);
    g.strokePath (value, PathStrokeType (4, PathStrokeType::curved, PathStrokeType::rounded));

    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (kr * 2, kr * 2).withCentre (c.translated (0, 3)));
    g.setColour (knobFace);
    g.fillEllipse (Rectangle<float> (kr * 2, kr * 2).withCentre (c));
    g.setColour (scaleLine);
    g.drawEllipse (Rectangle<float> (kr * 2 - 2, kr * 2 - 2).withCentre (c), 1.5f);

    Path pointer;
    pointer.addRoundedRectangle (-1.75f, -kr + 4, 3.5f, kr * 0.5f, 1.75f);
    g.setColour (bone);
    g.fillPath (pointer, AffineTransform::rotation (angle).translated (c));
}

Knob::Knob (AudioProcessorValueTreeState& s, const String& id, const String& name, bool bipolar)
    : title (name), attachment (s, id, slider)
{
    slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    slider.getProperties().set ("bipolar", bipolar);
    slider.setTitle (name);
    auto* p = s.getParameter (id);
    slider.setDoubleClickReturnValue (true, p->convertFrom0to1 (p->getDefaultValue()));
    slider.onDragStart = slider.onDragEnd = slider.onValueChange = [this] { repaint(); };
    addAndMakeVisible (slider);
}

void Knob::paint (Graphics& g)
{
    const bool busy = slider.isMouseButtonDown();
    g.setColour (busy ? coral : bone);
    g.setFont (font (15, true));
    g.drawText (busy ? slider.getTextFromValue (slider.getValue()) : title,
                getLocalBounds().removeFromBottom (20), Justification::centred, false);
}

void Knob::resized() { slider.setBounds (getLocalBounds().withTrimmedBottom (20)); }

Toggle::Toggle (RangedAudioParameter& p, const String& a, const String& b)
    : labels { a, b }, attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
{
    setTitle (p.getName (32));
    attachment.sendInitialUpdate();
}

void Toggle::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1);
    g.setColour (ink);
    g.fillRoundedRectangle (r, 6);
    auto left = r.removeFromLeft (r.getWidth() / 2);
    g.setColour (coral);
    g.fillRoundedRectangle ((on ? r : left).reduced (3), 4);
    g.setFont (font (14, true));
    g.setColour (on ? dim : ink);
    g.drawText (labels[0], left, Justification::centred, false);
    g.setColour (on ? ink : dim);
    g.drawText (labels[1], r, Justification::centred, false);
}

void Toggle::mouseDown (const MouseEvent&) { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

Footswitch::Footswitch (RangedAudioParameter& p)
    : attachment (p, [this] (float v) { bypassed = v > 0.5f; repaint(); })
{
    setTitle ("Bypass");
    attachment.sendInitialUpdate();
}

void Footswitch::paint (Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    const auto led = r.removeFromTop (22).withSizeKeepingCentre (12, 12);
    if (! bypassed)
    {
        g.setGradientFill (ColourGradient (coral.withAlpha (0.55f), led.getCentre(), coral.withAlpha (0.0f),
                                           led.getCentre().translated (11, 0), true));
        g.fillEllipse (led.expanded (5));
    }
    g.setColour (bypassed ? ink : coral);
    g.fillEllipse (led);

    const auto c = r.withSizeKeepingCentre (62, 62);
    g.setColour (ink);
    g.fillEllipse (c);
    g.setGradientFill (ColourGradient (Colour (0xffd5d8d4), c.getX(), c.getY(), Colour (0xff75807f), c.getRight(), c.getBottom(), false));
    g.fillEllipse (c.reduced (5));
    g.setColour (Colour (0xffb2b9b6));
    g.fillEllipse (c.reduced (13));
}

void Footswitch::mouseDown (const MouseEvent&) { attachment.setValueAsCompleteGesture (bypassed ? 0.0f : 1.0f); }

GorgonEditor::GorgonEditor (GorgonProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      gain (p.apvts, "gain", "Gain", false), level (p.apvts, "level", "Level", false), cut (p.apvts, "cut", "Cut", false),
      blend (p.apvts, "blend", "Blend", false), gate (p.apvts, "gate", "Gate", false), low (p.apvts, "low", "Low", true),
      grind (p.apvts, "grind", "Grind", true), mid (p.apvts, "mid", "Mid", true),
      midFreq (p.apvts, "midfreq", "Mid Freq", false), presence (p.apvts, "presence", "Presence", true),
      mode (*p.apvts.getParameter ("mode"), "Classic", "Modern"),
      polarity (*p.apvts.getParameter ("polarity"), "+", "-"),
      loop (*p.apvts.getParameter ("loop"), "Clean", "Return"),
      foot (*p.apvts.getParameter ("bypass"))
{
    setLookAndFeel (&look);
    addAndMakeVisible (panel);
    for (Component* c : std::initializer_list<Component*> { &gain, &level, &cut, &blend, &gate, &low, &grind, &mid,
                                                             &midFreq, &presence, &mode, &polarity, &loop, &foot, &presets })
        panel.addAndMakeVisible (c);

    for (int i = 0; i < numElementsInArray (presetList); ++i)
        presets.addItem (presetList[i].name, i + 1);
    presets.setTextWhenNothingSelected ("Presets");
    presets.onChange = [this] { if (presets.getSelectedId() > 0) loadPreset (presets.getSelectedId() - 1); };

    panel.setSize (W, H);
    gain.setBounds (40, 88, 144, 160);
    mode.setBounds (205, 118, 150, 32);
    cut.setBounds (228, 160, 104, 108);
    level.setBounds (376, 88, 144, 160);
    int x = 24;
    for (auto* k : { &low, &grind, &mid, &midFreq, &presence }) { k->setBounds (x, 300, 96, 108); x += 104; }
    gate.setBounds (40, 456, 104, 112);
    foot.setBounds (230, 532, 100, 100);
    loop.setBounds (205, 482, 150, 32);
    blend.setBounds (416, 456, 104, 112);
    polarity.setBounds (428, 598, 80, 30);
    presets.setBounds (370, 28, 162, 28);

    setResizable (true, true);
    getConstrainer()->setFixedAspectRatio ((double) W / H);
    setResizeLimits (W * 6 / 10, H * 6 / 10, W * 2, H * 2);
    setSize (W, H);
}

GorgonEditor::~GorgonEditor() { setLookAndFeel (nullptr); }

void GorgonEditor::loadPreset (int i)
{
    auto set = [this] (const char* id, float v)
    {
        auto* p = proc.apvts.getParameter (id);
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (v));
        p->endChangeGesture();
    };
    for (int k = 0; k < 10; ++k) set (presetIds[k], presetList[i].v[k]);
    set ("mode", (float) presetList[i].modern);
}

void GorgonEditor::paint (Graphics& g) { g.fillAll (body); }
void GorgonEditor::resized() { panel.setTransform (AffineTransform::scale ((float) getWidth() / W)); }

void GorgonEditor::Panel::paint (Graphics& g)
{
    g.fillAll (body);

    // Slangenschubben die naar onderen toe duidelijker worden
    for (int row = 0; row < 24; ++row)
    {
        g.setColour (scaleLine.withAlpha (jlimit (0.0f, 1.0f, (float) row / 20)));
        for (int col = -1; col < 15; ++col)
        {
            const float cx = (float) col * 40 + (row % 2 ? 20.0f : 0.0f), cy = (float) row * 30;
            Path p;
            p.startNewSubPath (cx, cy);
            p.quadraticTo (cx + 2, cy + 22, cx + 20, cy + 30);
            p.quadraticTo (cx + 38, cy + 22, cx + 40, cy);
            g.strokePath (p, PathStrokeType (1.2f));
        }
    }

    auto plate = [&g] (Rectangle<float> r) { g.setColour (body.darker (0.35f)); g.fillRoundedRectangle (r, 10); };
    plate ({ 16, 288, 528, 132 });
    plate ({ 16, 440, 528, 204 });

    g.setColour (bone);
    g.setFont (font (38, true).withExtraKerningFactor (0.12f));
    g.drawText ("GORGON", 28, 20, 330, 44, Justification::centredLeft, false);

    g.setColour (dim);
    g.setFont (font (14));
    g.drawText ("Loop", 205, 460, 150, 18, Justification::centred, false);
    g.drawText ("Polarity", 416, 578, 104, 18, Justification::centred, false);
}
