#include "PluginProcessor.h"
#include "PluginEditor.h"

juce::AudioProcessorValueTreeState::ParameterLayout TitMaxProcessor::layout()
{
    using namespace juce;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    auto fl = [] (float a, float b, float step, float skew) { NormalisableRange<float> r (a, b, step); r.setSkewForCentre (skew); return r; };
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Gain", NormalisableRange<float> (0.f, 30.f, 0.01f), 0.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "ceiling", 1 }, "Ceiling", NormalisableRange<float> (-30.f, 0.f, 0.01f), juce::jlimit (-30.f, 0.f, (float) TitMaxProcessor::settingInt ("defCeil", 0) / 100.f)));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Clear", "Snap", "Flow", "Versatile", "Heavy", "Current" }, 0));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "look", 1 }, "Lookahead", fl (0.f, 5.f, 0.01f, 0.5f), 0.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attack", fl (0.f, 10000.f, 0.01f, 50.f), 0.f));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "release", 1 }, "Release", fl (0.f, 10000.f, 0.1f, 300.f), 0.f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "autorel", 1 }, "Auto release", false));
    p.push_back (std::make_unique<AudioParameterFloat> (ParameterID { "upward", 1 }, "Upward", NormalisableRange<float> (0.f, 10.f, 0.01f), 0.f));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "tp", 1 }, "True peak", TitMaxProcessor::settingInt ("truepeak", 1) != 0));
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "os", 1 }, "Oversampling", StringArray { "Off", "2x", "4x", "8x", "16x" }, juce::jlimit (0, 4, TitMaxProcessor::settingInt ("defOs", 2))));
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
      apvts (*this, nullptr, "TITMAX", layout())
{ const auto sp = startupName(); if (sp.isNotEmpty()) loadPreset (sp); }

juce::File TitMaxProcessor::presetDir()
{ auto d = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("TIT Audio").getChildFile ("TITMAX presets"); d.createDirectory(); return d; }
juce::StringArray TitMaxProcessor::listPresets()
{ juce::StringArray r; for (auto& f : presetDir().findChildFiles (juce::File::findFiles, false, "*.xml")) r.add (f.getFileNameWithoutExtension()); r.sort (true); return r; }
bool TitMaxProcessor::savePreset (const juce::String& name)
{
    const auto nm = juce::File::createLegalFileName (name.trim()); if (nm.isEmpty()) return false;
    auto x = apvts.copyState().createXml(); if (x == nullptr) return false;
    return presetDir().getChildFile (nm + ".xml").replaceWithText (x->toString());
}
bool TitMaxProcessor::loadPreset (const juce::String& name)
{
    auto f = presetDir().getChildFile (juce::File::createLegalFileName (name) + ".xml"); if (! f.existsAsFile()) return false;
    if (auto x = juce::XmlDocument::parse (f)) return applyXml (*x);
    return false;
}
bool TitMaxProcessor::deletePreset (const juce::String& name) { return presetDir().getChildFile (juce::File::createLegalFileName (name) + ".xml").deleteFile(); }
bool TitMaxProcessor::applyXml (const juce::XmlElement& x)
{ if (! x.hasTagName (apvts.state.getType())) return false; apvts.replaceState (juce::ValueTree::fromXml (x)); return true; }
juce::String TitMaxProcessor::startupName()
{ auto f = settingsFile().getSiblingFile ("TITMAX.startup"); return f.existsAsFile() ? f.loadFileAsString().trim() : juce::String(); }
void TitMaxProcessor::setStartupName (const juce::String& n)
{ auto f = settingsFile().getSiblingFile ("TITMAX.startup"); f.getParentDirectory().createDirectory(); if (n.isEmpty()) f.deleteFile(); else f.replaceWithText (n); }
void TitMaxProcessor::switchAB()
{ slotState[curSlot] = apvts.copyState(); curSlot ^= 1; if (slotState[curSlot].isValid()) apvts.replaceState (slotState[curSlot].createCopy()); else slotState[curSlot] = apvts.copyState(); }


titmax::Params TitMaxProcessor::readParams() const
{
    titmax::Params p;
    auto g = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };
    p.gainDb = g ("gain"); p.ceilingDb = g ("ceiling"); p.style = (int) g ("style"); p.lookMs = g ("look");
    p.attackMs = g ("attack"); p.releaseMs = g ("release"); p.autoRelease = g ("autorel") > 0.5f; p.releaseMs = juce::jmax (0.1f, p.releaseMs);   // knob a 0 = el release mas rapido (0,1 ms); el automatico solo sale con el interruptor
    p.upward = g ("upward"); p.truePeak = g ("tp") > 0.5f;
    static const int osv[] = { 1, 2, 4, 8, 16 }; p.osFactor = osv[juce::jlimit (0, 4, (int) g ("os"))];
    p.unity = g ("unity") > 0.5f; p.delta = g ("delta") > 0.5f;
    p.link = g ("link") > 0.5f; p.dither = (int) g ("dither");
    return p;
}

void TitMaxProcessor::prepareToPlay (double sr, int)
{
    fs = sr; binLen = juce::jmax (1, (int) std::lround (sr / 100.0)); binN = 0; binIn = binOut = binGr = 0.f; const int nch = juce::jmin (2, getTotalNumInputChannels());
    chain.prepare (sr, nch); chainL.prepare (sr, 1); chainR.prepare (sr, 1);
    const auto pr = readParams(); chain.set (pr); chainL.set (pr); chainR.set (pr); chain.reset(); chainL.reset(); chainR.reset();
    lastLink = pr.link; mixLink = pr.link ? 1.f : 0.f; histN = 0; histW = 0; ranLinked = ranIndep = true; lastLat = chain.latency(); setLatencySamples (lastLat);
}

void TitMaxProcessor::processBlock (juce::AudioBuffer<float>& b, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals nd;
    const int n = b.getNumSamples(), nc = juce::jmin (2, b.getNumChannels());
    const auto pr = readParams(); chain.set (pr); chainL.set (pr); chainR.set (pr);
    if (chain.latency() != lastLat) { lastLat = chain.latency(); setLatencySamples (lastLat); }
    float pin = 0.f; for (int c = 0; c < nc; ++c) pin = juce::jmax (pin, b.getMagnitude (c, 0, n));
    float* ptr[2] = { b.getWritePointer (0), nc > 1 ? b.getWritePointer (1) : b.getWritePointer (0) };
    if ((int) inLv.size() < n) { inLv.resize ((size_t) n); trA.assign ((size_t) n, 0.f); trB.assign ((size_t) n, 0.f); trC.assign ((size_t) n, 0.f); }
    { const float gl = std::pow (10.f, pr.gainDb / 20.f); for (int i = 0; i < n; ++i) { float m = std::abs (ptr[0][i]); if (nc > 1) m = juce::jmax (m, std::abs (ptr[1][i])); inLv[(size_t) i] = m * gl; } }
    std::fill (trA.begin(), trA.begin() + n, 0.f); std::fill (trB.begin(), trB.begin() + n, 0.f); std::fill (trC.begin(), trC.begin() + n, 0.f);
    float gr = 0.f, gl = 0.f, gRr = 0.f;
    if (nc < 2) { chain.trace = trA.data(); chain.process (ptr, n); chain.trace = nullptr; gr = gl = gRr = chain.takeGrPeakDb(); }
    else
    {   // los dos modos (link / independiente) comparten un fundido de ~20 ms. Solo corre el que se oye (o los dos mientras dura el fundido):
        // al volver a necesitar el otro se le precarga el historial reciente, asi no hay saltos y el consumo de CPU no se duplica.
        if ((int) bufA.size() < n) { bufA.resize ((size_t) n); bufB.resize ((size_t) n); bufC.resize ((size_t) n); bufD.resize ((size_t) n); }
        const float tgt = pr.link ? 1.f : 0.f, k = 1.f - std::exp (-1.f / (0.02f * (float) fs));
        const bool needLinked = pr.link || mixLink > 0.002f, needIndep = ! pr.link || mixLink < 0.998f;
        auto preroll = [this] (auto&& run) { const int H = histN; if (H <= 0) return; std::vector<float> a ((size_t) H), b ((size_t) H);
            for (int i = 0; i < H; ++i) { const int j = (histW - H + i + kHist * 2) % kHist; a[(size_t) i] = histBuf[0][(size_t) j]; b[(size_t) i] = histBuf[1][(size_t) j]; } run (a.data(), b.data(), H); };
        if (needLinked && ! ranLinked) { chain.reset(); preroll ([this] (float* a, float* b, int H) { float* pp[2] = { a, b }; chain.process (pp, H); }); }
        if (needIndep && ! ranIndep) { chainL.reset(); chainR.reset(); preroll ([this] (float* a, float* b, int H) { float* l[1] = { a }; float* r[1] = { b }; chainL.process (l, H); chainR.process (r, H); }); }
        ranLinked = needLinked; ranIndep = needIndep;
        std::copy (ptr[0], ptr[0] + n, bufC.begin()); std::copy (ptr[1], ptr[1] + n, bufD.begin());      // entrada original (para el modo independiente y el historial)
        for (int i = 0; i < n; ++i) { histBuf[0][(size_t) histW] = bufC[(size_t) i]; histBuf[1][(size_t) histW] = bufD[(size_t) i]; histW = (histW + 1) % kHist; }
        histN = std::min (kHist - 1, histN + n);
        if (needLinked) { chain.trace = trA.data(); chain.process (ptr, n); chain.trace = nullptr; }
        if (needIndep) { float* l[1] = { bufC.data() }; float* r[1] = { bufD.data() }; chainL.trace = trB.data(); chainR.trace = trC.data(); chainL.process (l, n); chainR.process (r, n); chainL.trace = chainR.trace = nullptr; }
        for (int i = 0; i < n; ++i)
        {
            mixLink += (tgt - mixLink) * k;
            if (needLinked && needIndep) { ptr[0][i] = mixLink * ptr[0][i] + (1.f - mixLink) * bufC[(size_t) i]; ptr[1][i] = mixLink * ptr[1][i] + (1.f - mixLink) * bufD[(size_t) i]; }
            else if (needIndep) { ptr[0][i] = bufC[(size_t) i]; ptr[1][i] = bufD[(size_t) i]; }
        }
        // GR = maximo de reduccion de todo el bloque (no el ultimo instante): los picos cortos tambien se ven
        const float lg = needLinked ? chain.takeGrPeakDb() : 0.f, cl = needIndep ? chainL.takeGrPeakDb() : 0.f, cr = needIndep ? chainR.takeGrPeakDb() : 0.f, ig = juce::jmax (cl, cr);
        gr = mixLink > 0.5f ? lg : ig;
        gl = mixLink * lg + (1.f - mixLink) * cl; gRr = mixLink * lg + (1.f - mixLink) * cr;
    }
    if (pr.dither > 0)      // dither TPDF y redondeo a 16 o 24 bits (apagado por defecto)
    {
        const float lsb = 1.f / (float) (1 << (pr.dither == 1 ? 15 : 23));
        for (int c = 0; c < nc; ++c) { float* d = ptr[c]; for (int i = 0; i < n; ++i) { const float t = (rnd() - rnd()) * lsb; d[i] = std::round ((d[i] + t) / lsb) * lsb; } }
    }
    float pout = 0.f; for (int c = 0; c < nc; ++c) pout = juce::jmax (pout, b.getMagnitude (c, 0, n));
    inDb = juce::Decibels::gainToDecibels (pin, -120.f); outDb = juce::Decibels::gainToDecibels (pout, -120.f); grDb = gr; grL = gl; grR = gRr;
    {   // pantalla moderna: un valor cada 10 ms
        const bool useLinked = nc < 2 || mixLink > 0.5f;
        for (int i = 0; i < n; ++i)
        {
            float o = std::abs (ptr[0][i]); if (nc > 1) o = juce::jmax (o, std::abs (ptr[1][i]));
            const float g = useLinked ? trA[(size_t) i] : juce::jmax (trB[(size_t) i], trC[(size_t) i]);
            binIn = juce::jmax (binIn, inLv[(size_t) i]); binOut = juce::jmax (binOut, o); binGr = juce::jmax (binGr, g);
            if (++binN >= binLen)
            {
                const int w = dispW.load(); dispIn[w % kDisp] = binIn; dispOut[w % kDisp] = binOut; dispGr[w % kDisp] = binGr; dispW.store (w + 1);
                binN = 0; binIn = binOut = binGr = 0.f;
            }
        }
    }
    atomicMax (grAccM, gr); atomicMax (grAccL, gl); atomicMax (grAccR, gRr);   // acumulado entre dos repintados del visor
}

juce::AudioProcessorEditor* TitMaxProcessor::createEditor() { return new TitMaxEditor (*this); }
void TitMaxProcessor::getStateInformation (juce::MemoryBlock& d) { if (auto x = apvts.copyState().createXml()) copyXmlToBinary (*x, d); }
void TitMaxProcessor::setStateInformation (const void* d, int s) { if (auto x = getXmlFromBinary (d, s)) apvts.replaceState (juce::ValueTree::fromXml (*x)); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TitMaxProcessor(); }
