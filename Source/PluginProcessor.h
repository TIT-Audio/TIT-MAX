#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "TitMaxCore.h"

class TitMaxProcessor : public juce::AudioProcessor
{
public:
    TitMaxProcessor();
    void prepareToPlay (double sr, int bs) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    { return l.getMainOutputChannelSet() == l.getMainInputChannelSet() && (l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo() || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono()); }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "TIT MAX"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> grL { 0.f }, grR { 0.f }, grDb { 0.f }, inDb { -120.f }, outDb { -120.f };
    std::atomic<float> grAccL { 0.f }, grAccR { 0.f }, grAccM { 0.f };   // maximo de GR desde la ultima lectura del visor (se leen con exchange(0))
    // historial para la pantalla moderna: un valor cada 10 ms (maximo de entrada con ganancia, de salida y de reduccion de ganancia)
    static constexpr int kDisp = 4096; float dispIn[kDisp] = {}, dispOut[kDisp] = {}, dispGr[kDisp] = {}; std::atomic<int> dispW { 0 };
    static void atomicMax (std::atomic<float>& a, float v) { float o = a.load(); while (v > o && ! a.compare_exchange_weak (o, v)) {} }
    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    // Ajustes globales (fondo, true peak de arranque) en un archivo de texto del usuario
    static juce::File settingsFile();
    static juce::File presetDir(); static juce::StringArray listPresets();
    bool savePreset (const juce::String& name); bool loadPreset (const juce::String& name); static bool deletePreset (const juce::String& name);
    bool applyXml (const juce::XmlElement& x); static juce::String startupName(); static void setStartupName (const juce::String& n);
    void switchAB(); int curSlot = 0; juce::ValueTree slotState[2];
    static int  settingInt (const juce::String& key, int def);
    static void setSettingInt (const juce::String& key, int v);

private:
    titmax::Params readParams() const;
    titmax::Chain chain, chainL, chainR;   // chain = canales vinculados; chainL/R = independientes
    static constexpr int kHist = 8192; std::vector<float> histBuf[2] = { std::vector<float> (kHist), std::vector<float> (kHist) }; int histW = 0, histN = 0; bool ranLinked = true, ranIndep = true;
    bool lastLink = true; float mixLink = 1.f; std::vector<float> bufA, bufB, bufC, bufD, trA, trB, trC, inLv; int binLen = 480, binN = 0; float binIn = 0.f, binOut = 0.f, binGr = 0.f; uint32_t rs = 22222u;
    float rnd() { rs = rs * 1664525u + 1013904223u; return (float) (rs >> 8) * (1.f / 16777216.f); }
    double fs = 48000; int lastLat = -1;
};
