#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kPink (0xffff2fb0), kBlue (0xff3aa0ff);

TitMaxEditor::TitMaxEditor (TitMaxProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    laf.setColour (juce::Slider::rotarySliderFillColourId, kPink);
    laf.setColour (juce::Slider::thumbColourId, juce::Colours::white);
    laf.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    laf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    laf.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    laf.setColour (juce::ToggleButton::tickColourId, kPink);
    setLookAndFeel (&laf);
    setResizable (true, true); setResizeLimits (760, 460, 1500, 900); setSize (900, 560);
    addKnob (gain, "gain", "GAIN", " dB", 1); addKnob (ceil, "ceiling", "CEILING", " dB", 2);
    addKnob (look, "look", "LOOKAHEAD", " ms", 2); addKnob (attack, "attack", "ATTACK", " ms", 2);
    addKnob (release, "release", "RELEASE", " ms", 0); addKnob (upward, "upward", "UPWARD", " dB", 1);
    for (auto* c : { &style, &os }) { addAndMakeVisible (*c); }
    style.addItemList ({ "Transparent", "Punchy", "Dynamic", "Allround", "Aggressive", "Modern" }, 1);
    os.addItemList ({ "Off", "2x", "4x", "8x", "16x" }, 1);
    styleA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "style", style);
    osA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "os", os);
    for (auto* b : { &autoRel, &tp, &unity, &delta }) addAndMakeVisible (*b);
    autoA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "autorel", autoRel);
    tpA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "tp", tp);
    unityA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "unity", unity);
    deltaA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "delta", delta);
    addAndMakeVisible (settings); settings.onClick = [this] { showSettings(); };
    loadBackground(); startTimerHz (30);
}

void TitMaxEditor::addKnob (Knob& k, const char* id, const char* text, const char* suffix, int dec)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 80, 18);
    k.s.setTextValueSuffix (suffix); k.s.setNumDecimalPlacesToDisplay (dec);
    k.l.setText (text, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred);
    k.l.setColour (juce::Label::textColourId, juce::Colours::white);
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
}

void TitMaxEditor::loadBackground()
{
    const int v = TitMaxProcessor::settingInt ("background", 2);
    bg = v == 1 ? juce::ImageCache::getFromMemory (BinaryData::bg_v1_jpg, BinaryData::bg_v1_jpgSize)
                : juce::ImageCache::getFromMemory (BinaryData::bg_v2_jpg, BinaryData::bg_v2_jpgSize);
    repaint();
}

void TitMaxEditor::showSettings()
{
    juce::PopupMenu m;
    const int v = TitMaxProcessor::settingInt ("background", 2), tpOn = TitMaxProcessor::settingInt ("truepeak", 1);
    m.addSectionHeader ("Fondo");
    m.addItem (1, "v1 (clasico)", true, v == 1); m.addItem (2, "v2 (neon)", true, v == 2);
    m.addSeparator (); m.addSectionHeader ("Al abrir una instancia nueva");
    m.addItem (3, "True peak encendido", true, tpOn != 0); m.addItem (4, "True peak apagado", true, tpOn == 0);
    m.showMenuAsync ({}, [this] (int r)
    {
        if (r == 1 || r == 2) { TitMaxProcessor::setSettingInt ("background", r); loadBackground(); }
        if (r == 3) TitMaxProcessor::setSettingInt ("truepeak", 1);
        if (r == 4) TitMaxProcessor::setSettingInt ("truepeak", 0);
    });
}

void TitMaxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (bg.isValid())
    {   // "cubrir": recorta el centro de la imagen para llenar la ventana
        const float ar = (float) getWidth() / (float) getHeight(), iar = (float) bg.getWidth() / (float) bg.getHeight();
        juce::Rectangle<float> src (0, 0, (float) bg.getWidth(), (float) bg.getHeight());
        if (ar > iar) { const float h = bg.getWidth() / ar; src = { 0.f, (bg.getHeight() - h) * 0.5f, (float) bg.getWidth(), h }; }
        else { const float w = bg.getHeight() * ar; src = { (bg.getWidth() - w) * 0.5f, 0.f, w, (float) bg.getHeight() }; }
        g.drawImage (bg, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit | juce::RectanglePlacement::doNotResize);
        juce::ignoreUnused (src);
    }
    g.setColour (juce::Colour (0x66000000)); g.fillRect (meterArea.expanded (6));
    auto draw = [&] (juce::Rectangle<int> r, float db, juce::Colour c, bool gr, const char* name)
    {
        g.setColour (juce::Colours::white.withAlpha (0.8f)); g.setFont (12.f); g.drawText (name, r.removeFromBottom (16), juce::Justification::centred);
        g.setColour (juce::Colour (0x44ffffff)); g.drawRect (r);
        const float lo = -40.f, hi = 0.f; float f = juce::jlimit (0.f, 1.f, (juce::jlimit (lo, hi, gr ? -db : db) - lo) / (hi - lo));
        if (gr) { f = juce::jlimit (0.f, 1.f, db / 24.f); g.setColour (c); g.fillRect (r.getX() + 1, r.getY() + 1, r.getWidth() - 2, (int) ((r.getHeight() - 2) * f)); }
        else { g.setColour (c); const int h = (int) ((r.getHeight() - 2) * f); g.fillRect (r.getX() + 1, r.getBottom() - 1 - h, r.getWidth() - 2, h); }
    };
    smIn = juce::jmax (proc.inDb.load(), smIn - 1.2f); smOut = juce::jmax (proc.outDb.load(), smOut - 1.2f); smGr = juce::jmax (proc.grDb.load(), smGr - 0.8f);
    auto m = meterArea.reduced (4); const int w = m.getWidth() / 3;
    draw (m.removeFromLeft (w).reduced (8, 0), smIn, kBlue, false, "IN");
    draw (m.removeFromLeft (w).reduced (8, 0), smGr, kPink, true, "GR");
    draw (m.reduced (8, 0), smOut, juce::Colours::white, false, "OUT");
}

void TitMaxEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    settings.setBounds (r.removeFromTop (24).removeFromRight (36));
    meterArea = r.removeFromRight (190).reduced (4, 10);
    auto top = r.removeFromTop (r.getHeight() / 2); auto bot = r;
    auto row = [] (juce::Rectangle<int> a, std::initializer_list<Knob*> ks)
    {
        const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks) { auto c = a.removeFromLeft (w); k->l.setBounds (c.removeFromTop (18)); k->s.setBounds (c); }
    };
    row (top, { &gain, &ceil, &upward }); row (bot.removeFromTop (bot.getHeight() - 70), { &look, &attack, &release });
    auto c = bot.reduced (0, 10); const int w = c.getWidth() / 4;
    style.setBounds (c.removeFromLeft (w).reduced (6, 4).withHeight (26)); os.setBounds (c.removeFromLeft (w).reduced (6, 4).withHeight (26));
    auto t = bot.reduced (0, 10).withTrimmedLeft (0);
    juce::ignoreUnused (t);
    autoRel.setBounds (c.removeFromLeft (w / 2 + 20).withHeight (26)); tp.setBounds (c.removeFromLeft (w).withHeight (26));
    unity.setBounds (getWidth() - 400, getHeight() - 52, 70, 26); delta.setBounds (getWidth() - 320, getHeight() - 52, 70, 26);
}
