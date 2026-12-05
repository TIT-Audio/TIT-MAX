#pragma once
#include "PluginProcessor.h"

class TitMaxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit TitMaxEditor (TitMaxProcessor&);
    ~TitMaxEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override { repaint (meterArea); }
    void loadBackground();
    void showSettings();
    struct Knob { juce::Slider s; juce::Label l; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> a; };
    void addKnob (Knob&, const char* id, const char* text, const char* suffix, int decimals);
    TitMaxProcessor& proc;
    juce::LookAndFeel_V4 laf;
    juce::Image bg;
    Knob gain, ceil, look, attack, release, upward;
    juce::ComboBox style, os;
    juce::ToggleButton autoRel { "Auto release" }, tp { "True peak" }, unity { "1:1" }, delta { "Delta" };
    juce::TextButton settings { "..." };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> styleA, osA;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoA, tpA, unityA, deltaA;
    juce::Rectangle<int> meterArea, panelTop, panelMid, panelBot;
    juce::Label lStyle, lOs;
    float smIn = -120.f, smOut = -120.f, smGr = 0.f;
};
