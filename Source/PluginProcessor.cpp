#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout TitMaxProcessor::layout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto fl = [] (float a, float b, float step, float skew) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (skew); return r; };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Gain", NormalisableRange<float> (0.f, 30.f, 0.01f), 0.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "ceiling", 1 }, "Ceiling", NormalisableRange<float> (-30.f, 0.f, 0.01f), -0.1f));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Clear", "Snap", "Flow", "Versatile", "Heavy", "Current" }, 4));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "look", 1 }, "Lookahead", fl (0.f, 5.f, 0.01f, 0.5f), 0.16f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack", fl (0.f, 10000.f, 0.01f, 50.f), 0.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release", fl (0.f, 10000.f, 0.1f, 300.f), 0.f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "autorel", 1 }, "Auto release", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "upward", 1 }, "Upward", NormalisableRange<float> (0.f, 10.f, 0.01f), 0.f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "tp", 1 }, "True peak", TitMaxProcessor::settingInt ("truepeak", 1) != 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Oversampling", StringArray { "Off", "2x", "4x", "8x", "16x" }, 2));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "unity", 1 }, "1:1", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "link", 1 }, "Channel link", TitMaxProcessor::settingInt ("chlink", 1) != 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "dither", 1 }, "Dither", StringArray { "Off", "16 bit", "24 bit" }, 0));
    return { p.begin(), p.end() };
}

juce::File TitMaxProcessor::settingsFile()
{ return juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TIT Audio").getChildFile ("TITMAX.settings"); }
int TitMaxProcessor::settingInt (const juce::String& key, int def)
{
    auto f = settingsFile(); if (! f.existsAsFile()) return def;
    for (auto& l : juce::StringArray::fromLines (f.loadFileAsString()))
        if (l.upToFirstOccurrenceOf ("=", false, false).trim().equalsIgnoreCase (key)) return l.fromFirstOccurrenceOf ("=", false, false).trim().getIntValue();
    return def;
}
void TitMaxProcessor::setSettingInt (const juce::String& key, int v)
{
    auto f = settingsFile(); f.getParentDirectory().createDirectory();
    juce::StringArray out; bool done = false;
    if (f.existsAsFile()) for (auto& l : juce::StringArray::fromLines (f.loadFileAsString()))
    { if (l.upToFirstOccurrenceOf ("=", false, false).trim().equalsIgnoreCase (key)) { out.add (key + " = " + juce::String (v)); done = true; } else if (l.isNotEmpty()) out.add (l); }
    if (! done) out.add (key + " = " + juce::String (v));
    f.replaceWithText (out.joinIntoString ("\n") + "\n");
}

TitMaxProcessor::TitMaxProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", juce::AudioChannelSet::stereo(), true).withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "TITMAX", layout()) {}

titmax::Params TitMaxProcessor::readParams() const
{
    titmax::Params p;
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    p.gainDb = g ("gain"); p.ceilingDb = g ("ceiling"); p.style = (int) g ("style"); p.lookMs = g ("look");
    p.attackMs = g ("attack"); p.releaseMs = g ("release"); p.autoRelease = g ("autorel") > 0.5f || p.releaseMs <= 0.f;
    p.upward = g ("upward"); p.truePeak = g ("tp") > 0.5f;
    static const int osv[] = { 1, 2, 4, 8, 16 }; p.osFactor = osv[juce::jlimit (0, 4, (int) g ("os"))];
    p.unity = g ("unity") > 0.5f; p.delta = g ("delta") > 0.5f;
    p.link = g ("link") > 0.5f; p.dither = (int) g ("dither");
    return p;
}

void TitMaxProcessor::prepareToPlay (double sr, int)
{
    fs = sr; const int nch = juce::jmin (2, getTotalNumInputChannels());
    chain.prepare (sr, nch); chainL.prepare (sr, 1); chainR.prepare (sr, 1);
    const auto pr = readParams(); chain.set (pr); chainL.set (pr); chainR.set (pr); chain.reset(); chainL.reset(); chainR.reset();
    lastLink = pr.link; mixLink = pr.link ? 1.f : 0.f; lastLat = chain.latency(); setLatencySamples (lastLat);
}

void TitMaxProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = b.getNumSamples(), nc = juce::jmin (2, b.getNumChannels());
    const auto pr = readParams(); chain.set (pr); chainL.set (pr); chainR.set (pr);
    if (chain.latency() != lastLat) { lastLat = chain.latency(); setLatencySamples (lastLat); }
    float pin = 0.f; for (int c = 0; c < nc; ++c) pin = juce::jmax (pin, b.getMagnitude (c, 0, n));
    float* ptr[2] = { b.getWritePointer (0), nc > 1 ? b.getWritePointer (1) : b.getWritePointer (0) };
    float gr = 0.f, gl = 0.f, gRr = 0.f;
    if (nc < 2) { chain.process (ptr, n); gr = gl = gRr = chain.grDb(); }
    else
    {   // los dos modos corren siempre (estado caliente): cambiar Channel link es un fundido de ~20 ms, sin saltos ni reinicios
        if ((int) bufA.size() < n) { bufA.resize ((size_t) n); bufB.resize ((size_t) n); bufC.resize ((size_t) n); bufD.resize ((size_t) n); }
        std::copy (ptr[0], ptr[0] + n, bufC.begin()); std::copy (ptr[1], ptr[1] + n, bufD.begin());      // copia para el modo independiente
        chain.process (ptr, n);                                              // vinculado (in-place)
        float* l[1] = { bufC.data() }; float* r[1] = { bufD.data() }; chainL.process (l, n); chainR.process (r, n);
        const float tgt = pr.link ? 1.f : 0.f, k = 1.f - std::exp (-1.f / (0.02f * (float) fs));
        for (int i = 0; i < n; ++i) { mixLink += (tgt - mixLink) * k; ptr[0][i] = mixLink * ptr[0][i] + (1.f - mixLink) * bufC[(size_t) i]; ptr[1][i] = mixLink * ptr[1][i] + (1.f - mixLink) * bufD[(size_t) i]; }
        gr = mixLink > 0.5f ? chain.grDb() : juce::jmax (chainL.grDb(), chainR.grDb());
        gl = mixLink * chain.grDb() + (1.f - mixLink) * chainL.grDb(); gRr = mixLink * chain.grDb() + (1.f - mixLink) * chainR.grDb();   // una barra por canal: con link on son iguales
    }
    if (pr.dither > 0)      // dither TPDF y redondeo a 16 o 24 bits (apagado por defecto)
    {
        const float lsb = 1.f / (float) (1 << (pr.dither == 1 ? 15 : 23));
        for (int c = 0; c < nc; ++c) { float* d = ptr[c]; for (int i = 0; i < n; ++i) { const float t = (rnd() - rnd()) * lsb; d[i] = std::round ((d[i] + t) / lsb) * lsb; } }
    }
    float pout = 0.f; for (int c = 0; c < nc; ++c) pout = juce::jmax (pout, b.getMagnitude (c, 0, n));
    inDb = juce::Decibels::gainToDecibels (pin, -120.f); outDb = juce::Decibels::gainToDecibels (pout, -120.f); grDb = gr; grL = gl; grR = gRr;
}

juce::AudioProcessorEditor* TitMaxProcessor::createEditor() { return new TitMaxEditor (*this); }
void TitMaxProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void TitMaxProcessor::setStateInformation (const void* d, int s) { if (auto x = getXmlFromBinary (d, s)) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TitMaxProcessor(); }
