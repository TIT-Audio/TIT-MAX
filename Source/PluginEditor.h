#pragma once
#include "PluginProcessor.h"

// Aspecto propio: potenciometros con anillo de valor, caja de numero oscura
class TitMaxLook : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override
    {
        auto b = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.f);
        const float d = juce::jmin (b.getWidth(), b.getHeight()); b = b.withSizeKeepingCentre (d, d);
        const float cx = b.getCentreX(), cy = b.getCentreY(), r = d * 0.5f, th = juce::jmax (5.f, d * 0.09f), ar = r - th * 0.5f, ang = a0 + pos * (a1 - a0);
        juce::Path track; track.addCentredArc (cx, cy, ar, ar, 0.f, a0, a1, true);
        g.setColour (juce::Colour (0xff2c2c38)); g.strokePath (track, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        juce::Path val; val.addCentredArc (cx, cy, ar, ar, 0.f, a0, ang, true);
        g.setColour (juce::Colour (0xffff2fb0)); g.strokePath (val, juce::PathStrokeType (th, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float br = ar - th - 3.f;
        g.setColour (juce::Colour (0xf0101016)); g.fillEllipse (cx - br, cy - br, br * 2.f, br * 2.f);
        g.setColour (juce::Colour (0x55ffffff)); g.drawEllipse (cx - br, cy - br, br * 2.f, br * 2.f, 1.2f);
        juce::Path p; p.addRoundedRectangle (-2.f, -br + 3.f, 4.f, br * 0.5f, 2.f);
        g.setColour (juce::Colours::white); g.fillPath (p, juce::AffineTransform::rotation (ang).translated (cx, cy));
    }
};

// deslizador vertical (GAIN y UPWARD en el modo moderno)
class TitMaxLookV : public TitMaxLook
{
public:
    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider&) override
    {
        const float cx = (float) x + (float) w * 0.5f, tw = 8.f; auto tr = juce::Rectangle<float> (cx - tw * 0.5f, (float) y + 6.f, tw, (float) h - 12.f);
        g.setColour (juce::Colour (0xff2c2c38)); g.fillRoundedRectangle (tr, 4.f);
        g.setColour (juce::Colour (0xffff2fb0)); g.fillRoundedRectangle (tr.withTop (pos), 4.f);
        g.setColour (juce::Colour (0xf0101016)); g.fillEllipse (cx - 11.f, pos - 11.f, 22.f, 22.f);
        g.setColour (juce::Colours::white); g.drawEllipse (cx - 11.f, pos - 11.f, 22.f, 22.f, 1.6f);
    }
};

class TitMaxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TitMaxEditor (TitMaxProcessor&);
    ~TitMaxEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent& e) override { setHint (e.originalComponent); }
    void mouseExit (const juce::MouseEvent&) override { setHint (nullptr); }
    // arrastrar sobre los medidores: sube/baja threshold y ceiling a la vez (misma cantidad de limitacion)
    void mouseDown (const juce::MouseEvent& e) override
    {
        linkDrag = e.originalComponent == &meterHit; if (! linkDrag) return;
        for (auto* id : { "gain", "ceiling" }) if (auto* p = proc.apvts.getParameter (id)) p->beginChangeGesture();
        g0 = proc.apvts.getRawParameterValue ("gain")->load(); c0 = proc.apvts.getRawParameterValue ("ceiling")->load();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (! linkDrag) return;
        float d = (float) (-e.getDistanceFromDragStartY()) * (e.mods.isShiftDown() ? 0.01f : 0.05f);   // arriba = sube threshold y ceiling
        d = juce::jlimit (juce::jmax (g0 - 30.f, -30.f - c0), juce::jmin (g0, -c0), d);   // limite conjunto: los dos se mueven siempre lo mismo, esten donde esten
        auto setV = [this] (const char* id, float v) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v)); };
        setV ("gain", juce::jlimit (0.f, 30.f, g0 - d)); setV ("ceiling", juce::jlimit (-30.f, 0.f, c0 + d));
    }
    void mouseUp (const juce::MouseEvent&) override
    {
        if (! linkDrag) return; linkDrag = false;
        for (auto* id : { "gain", "ceiling" }) if (auto* p = proc.apvts.getParameter (id)) p->endChangeGesture();
    }
    juce::Component meterHit;   // zona transparente sobre los medidores
    bool linkDrag = false; float g0 = 0.f, c0 = 0.f;
private:
    void timerCallback() override { repaint ((modern ? meterArea.getUnion (dispArea) : meterArea).expanded (8)); }
    void loadBackground();
    // ---- interfaz moderna (pantalla grande con el nivel, GR encima y medidores a la derecha) ----
    bool modern = false; juce::Colour waveCol { 0xff3aa0ff }, peakCol { 0xffff2fb0 }, barsCol { 0xff3aa0ff };
    // colores personalizables: 0 ondas, 1 picos, 2 barra GR, 3 medidor IN, 4 medidor OUT (cSet = elegido a mano; si no, el de por defecto)
    bool cSet[5] = { false, false, false, false, false }; juce::Colour cVal[5];
    juce::Colour defCol (int k) const; juce::Colour colOf (int k) const; void loadColours(); void setColour (int k, juce::Colour c); void resetColour (int k);
    int waveAlpha = 70, dispMode = 0, dispRange = 36; juce::Rectangle<int> dispArea;
    void applyUiMode(); void layoutModern (juce::Rectangle<int> r); void paintModern (juce::Graphics&); void drawDisplay (juce::Graphics&, juce::Rectangle<int>);
    void showSettings();
    void setHint (juce::Component* c);
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    void addKnob (Knob&, const char* id, const char* text, const char* suffix, int decimals, const char* hint);
    void drawMeter (juce::Graphics&, juce::Rectangle<int> r, float v, bool gr, juce::Colour c, const char* name, float v2 = -1000.f);
    TitMaxProcessor& proc;
    TitMaxLookV laf;
    juce::Image bg; int bgVer = 1;
    Knob gain, ceil, look, attack, release, upward;
    juce::ComboBox style, os;
    juce::ToggleButton autoRel { "Auto release" }, tp { "True peak" }, unity { "1:1" }, delta { "Delta" }, link { "Channel link" };
    juce::TextButton settings { "..." }, bAB { "A" }, bUi { "I" }, bCopy { "Copiar" }, bPaste { "Pegar" }, bPreset { "Preset" };
    juce::String presetName; void showPresetMenu(); void refreshPresetButton();
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleA, osA, ditherA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoA, tpA, unityA, deltaA;
    juce::Rectangle<int> meterArea, panelLevel, panelTime, panelChar, headerArea, hintArea;
    juce::Label lStyle, lOs, lDither;
    juce::ComboBox dither;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> linkA;
    std::vector<std::pair<juce::Component*, juce::String>> hints;
    juce::String hintText;
    int grRangeDb = juce::jlimit (1, 24, TitMaxProcessor::settingInt ("grRange", 24));   // maximo del visor GR (dB), guardado en los ajustes
    float smIn = -120.f, smOut = -120.f, smGr = 0.f, smGrL = 0.f, smGrR = 0.f;
};
