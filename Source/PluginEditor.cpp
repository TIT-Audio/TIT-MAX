#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kPink (0xffff2fb0), kBlue (0xff3aa0ff);

struct TitColourBox : public juce::Component, private juce::ChangeListener
{
    TitColourBox (juce::Colour c, std::function<void (juce::Colour)> cb) : sel (juce::ColourSelector::showColourspace | juce::ColourSelector::showSliders, 4, 4), onPick (std::move (cb))
    { sel.setCurrentColour (c, juce::dontSendNotification); sel.addChangeListener (this); addAndMakeVisible (sel); setSize (260, 280); }
    ~TitColourBox() override { sel.removeChangeListener (this); }
    void resized() override { sel.setBounds (getLocalBounds()); }
    void changeListenerCallback (juce::ChangeBroadcaster*) override { onPick (sel.getCurrentColour().withAlpha ((juce::uint8) 255)); }
    juce::ColourSelector sel; std::function<void (juce::Colour)> onPick;
};
struct TitPctBox : public juce::Component
{
    TitPctBox (int pct, const char* title, std::function<void (int)> cb) : onChange (std::move (cb))
    {
        lab.setText (title, juce::dontSendNotification); lab.setJustificationType (juce::Justification::centred); addAndMakeVisible (lab);
        sl.setSliderStyle (juce::Slider::LinearHorizontal); sl.setTextBoxStyle (juce::Slider::TextBoxRight, false, 48, 22); sl.setRange (5.0, 100.0, 1.0); sl.setValue (pct, juce::dontSendNotification);
        sl.onValueChange = [this] { onChange ((int) sl.getValue()); }; addAndMakeVisible (sl); setSize (300, 70);
    }
    void resized() override { auto r = getLocalBounds().reduced (10, 8); lab.setBounds (r.removeFromTop (20)); sl.setBounds (r.removeFromTop (30)); }
    juce::Label lab; juce::Slider sl; std::function<void (int)> onChange;
};

TitMaxEditor::TitMaxEditor (TitMaxProcessor& p) : AudioProcessorEditor (p), proc (p)
{
    laf.setColour (juce::Slider::textBoxTextColourId, juce::Colours::white);
    laf.setColour (juce::Slider::textBoxBackgroundColourId, juce::Colour (0xdd0c0c10));
    laf.setColour (juce::Slider::textBoxOutlineColourId, juce::Colour (0x66ffffff));
    laf.setColour (juce::ToggleButton::textColourId, juce::Colours::white);
    laf.setColour (juce::ToggleButton::tickColourId, kPink);
    laf.setColour (juce::ToggleButton::tickDisabledColourId, juce::Colour (0xff888890));
    laf.setColour (juce::ComboBox::backgroundColourId, juce::Colour (0xdd101014)); laf.setColour (juce::ComboBox::textColourId, juce::Colours::white);
    laf.setColour (juce::ComboBox::outlineColourId, juce::Colour (0x88ffffff)); laf.setColour (juce::ComboBox::arrowColourId, kPink);
    laf.setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xf0101014)); laf.setColour (juce::PopupMenu::textColourId, juce::Colours::white);
    laf.setColour (juce::PopupMenu::highlightedBackgroundColourId, kPink.withAlpha (0.6f));
    laf.setColour (juce::TextButton::buttonColourId, juce::Colour (0xcc101014)); laf.setColour (juce::TextButton::textColourOffId, juce::Colours::white);
    setLookAndFeel (&laf);
    modern = TitMaxProcessor::settingInt ("ui", 1) == 1;
    loadColours();
    waveAlpha = juce::jlimit (5, 100, TitMaxProcessor::settingInt ("mAlpha", 70)); dispMode = juce::jlimit (0, 3, TitMaxProcessor::settingInt ("mDisp", 0)); dispRange = juce::jlimit (12, 48, TitMaxProcessor::settingInt ("mRange", 36));
    setResizable (true, true); setResizeLimits (880, 560, 1500, 900); setSize (modern ? 1000 : 900, modern ? 640 : 580);
    addKnob (gain, "gain", "GAIN", " dB", 1, "GAIN: sube el nivel que entra al limitador. Cuanto mas subes, mas limita y mas fuerte suena.");
    addKnob (ceil, "ceiling", "CEILING", " dB", 2, "CEILING: nivel maximo de salida. Ningun pico pasa de aqui (se suele dejar en -0.1 o -1 dB).");
    addKnob (upward, "upward", "UPWARD", " dB", 1, "UPWARD: ademas de limitar los picos, sube las partes flojas. Da mas cuerpo sin subir los picos.");
    addKnob (look, "look", "LOOKAHEAD", " ms", 2, "LOOKAHEAD: el limitador mira hacia delante. Mas tiempo = mas suave y transparente, pero mas latencia.");
    addKnob (attack, "attack", "ATTACK", " ms", 2, "ATTACK: lo rapido que baja el nivel cuando llega un pico. 0 = lo mas rapido posible.");
    addKnob (release, "release", "RELEASE", " ms", 0, "RELEASE: lo rapido que el nivel vuelve a subir tras un pico. En 0 es el mas rapido. Corto = mas fuerte; largo = mas natural. Con AUTO RELEASE activado no se usa.");
    for (auto* c : { &style, &os, &dither }) addAndMakeVisible (*c);
    for (auto* l : { &lStyle, &lOs, &lDither }) { l->setJustificationType (juce::Justification::centredLeft); l->setColour (juce::Label::textColourId, juce::Colours::white); l->setFont (juce::FontOptions (12.f, juce::Font::bold)); addAndMakeVisible (*l); }
    lStyle.setText ("STYLE", juce::dontSendNotification); lOs.setText ("OVERSAMPLING", juce::dontSendNotification); lDither.setText ("DITHER", juce::dontSendNotification);
    dither.addItemList ({ "Off", "16 bit", "24 bit" }, 1);
    ditherA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "dither", dither);
    style.addItemList ({ "Clear", "Snap", "Flow", "Versatile", "Heavy", "Current" }, 1);
    os.addItemList ({ "Off", "2x", "4x", "8x", "16x" }, 1);
    styleA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "style", style);
    osA = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "os", os);
    for (auto* b : { &autoRel, &tp, &unity, &delta, &link }) addAndMakeVisible (*b);
    linkA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "link", link);
    autoA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "autorel", autoRel);
    tpA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "tp", tp);
    unityA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "unity", unity);
    deltaA = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "delta", delta);
    hints.push_back ({ &style, "STYLE: el caracter del limitador. Clear = transparente, Snap = con pegada, Flow = dinamico, Versatile = para todo, Heavy = agresivo, Current = moderno." });
    hints.push_back ({ &os, "OVERSAMPLING: mas sobremuestreo detecta mejor los picos entre muestras, pero gasta mas CPU." });
    hints.push_back ({ &autoRel, "AUTO RELEASE: el release se adapta solo a la musica. Si lo activas, el knob RELEASE no se usa; desactivado, el knob manda (0 = lo mas rapido)." });
    hints.push_back ({ &tp, "TRUE PEAK: vigila tambien los picos que aparecen al convertir a analogico o a MP3, para que no pasen del ceiling." });
    hints.push_back ({ &unity, "1:1: compensa la ganancia para que oigas el limitador al mismo volumen que la entrada y compares justo." });
    hints.push_back ({ &link, "CHANNEL LINK: encendido = los dos canales se limitan por igual (no se mueve la imagen estereo). Apagado = cada canal limita por separado. Por defecto en ajustes." });
    hints.push_back ({ &dither, "DITHER: ruido muy suave al final para pasar a 16 o 24 bits sin distorsion de cuantizacion. Dejalo en Off salvo que vayas a exportar a esa profundidad." });
    hints.push_back ({ &delta, "DELTA: escuchas solo lo que el limitador esta quitando. Util para ver si destroza algo." });
    for (auto* b : { &bUi, &bAB, &bCopy, &bPaste, &bPreset }) addAndMakeVisible (*b);
    bAB.setButtonText (proc.curSlot == 0 ? "A" : "B");
    bUi.onClick = [this] { modern = ! modern; TitMaxProcessor::setSettingInt ("ui", modern ? 1 : 0); applyUiMode(); if (modern && getWidth() < 960) setSize (1000, 640); else if (! modern && getWidth() > 960) setSize (900, 580); resized(); repaint(); };
    bAB.onClick = [this] { proc.switchAB(); bAB.setButtonText (proc.curSlot == 0 ? "A" : "B"); };
    bCopy.onClick = [this] { if (auto x = proc.apvts.copyState().createXml()) juce::SystemClipboard::copyTextToClipboard ("TITMAX\n" + x->toString()); };
    bPaste.onClick = [this] { const auto t = juce::SystemClipboard::getTextFromClipboard(); if (t.startsWith ("TITMAX")) if (auto x = juce::XmlDocument::parse (t.fromFirstOccurrenceOf ("\n", false, false))) proc.applyXml (*x); };
    bPreset.onClick = [this] { showPresetMenu(); };
    hints.push_back ({ &bUi, "I: cambia entre la interfaz moderna y la clasica." });
    hints.push_back ({ &bAB, "A/B: dos ajustes para comparar. Pincha para pasar de uno a otro; al empezar, B es una copia de A." });
    hints.push_back ({ &bCopy, "COPIAR: copia todos los ajustes (sirve para pegarlos en otra instancia de TIT MAX)." });
    hints.push_back ({ &bPaste, "PEGAR: pone los ajustes copiados en esta instancia." });
    hints.push_back ({ &bPreset, "PRESETS: cargar, guardar, borrar y elegir con cual arranca TIT MAX." });
    refreshPresetButton();
    addAndMakeVisible (settings); settings.onClick = [this] { showSettings(); };
    hints.push_back ({ &settings, "AJUSTES: fondo, true peak y channel link por defecto al abrir una instancia nueva, e idioma de las ayudas." });
    hints.push_back ({ &meterHit, "MEDIDORES: pincha y arrastra hacia arriba o abajo para subir o bajar a la vez el threshold y el ceiling (la misma limitacion, mas o menos nivel). Con Shift, mas fino." });
    addAndMakeVisible (meterHit); meterHit.setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
    addMouseListener (this, true);
    loadBackground(); applyUiMode(); startTimerHz (30);
}

static bool isEn() { return TitMaxProcessor::settingInt ("lang", 1) == 1; }
static juce::String tr (const char* es, const char* en) { return juce::String::fromUTF8 (isEn() ? en : es); }

// textos de ayuda en ingles (clave = lo que va antes de ": " en el texto en espanol)
static juce::String enHint (const juce::String& es)
{
    static const struct { const char* key; const char* en; } T[] = {
        { "GAIN", "GAIN: raises the level going into the limiter. The more you push, the more it limits and the louder it sounds." },
        { "CEILING", "CEILING: maximum output level. No peak goes above it (usually left at -0.1 or -1 dB)." },
        { "UPWARD", "UPWARD: besides limiting the peaks, it raises the quiet parts. Adds body without raising the peaks." },
        { "LOOKAHEAD", "LOOKAHEAD: the limiter looks ahead. More time = smoother and more transparent, but more latency." },
        { "ATTACK", "ATTACK: how fast the level comes down when a peak arrives. 0 = as fast as possible." },
        { "RELEASE", "RELEASE: how fast the level comes back up after a peak. 0 is the fastest. Short = louder; long = more natural. Not used when AUTO RELEASE is on." },
        { "STYLE", "STYLE: the limiter's character. Clear = transparent, Snap = punchy, Flow = dynamic, Versatile = all-round, Heavy = aggressive, Current = modern." },
        { "OVERSAMPLING", "OVERSAMPLING: more oversampling catches inter-sample peaks better, but uses more CPU." },
        { "AUTO RELEASE", "AUTO RELEASE: the release adapts to the music by itself. When on, the RELEASE knob is not used; when off, the knob decides (0 = fastest)." },
        { "TRUE PEAK", "TRUE PEAK: also catches the peaks that appear when converting to analog or MP3, so they do not go over the ceiling." },
        { "1:1", "1:1: compensates the gain so you hear the limiter at the same volume as the input and can compare fairly." },
        { "CHANNEL LINK", "CHANNEL LINK: on = both channels are limited equally (the stereo image does not move). Off = each channel limits on its own. The default for new instances is set in Settings." },
        { "DITHER", "DITHER: very soft noise at the end to convert to 16 or 24 bits without quantization distortion. Leave it Off unless you are exporting at that depth." },
        { "DELTA", "DELTA: you hear only what the limiter is removing. Useful to check whether it is wrecking something." },
        { "A/B", "A/B: two settings to compare. Click to switch between them; at the start, B is a copy of A." },
        { "COPIAR", "COPY: copies all settings (you can paste them into another TIT MAX instance)." },
        { "PEGAR", "PASTE: applies the copied settings to this instance." },
        { "PRESETS", "PRESETS: load, save, delete and choose which one TIT MAX starts with." },
        { "AJUSTES", "SETTINGS: background, default true peak and channel link for new instances, and help language." },
        { "MEDIDORES", "METERS: click and drag up or down to raise or lower the threshold and the ceiling together (the same limiting, more or less level). With Shift, finer." },
    };
    const juce::String key = es.upToFirstOccurrenceOf (": ", false, false);
    for (auto& e : T) if (key == e.key) return juce::String::fromUTF8 (e.en);
    return es;
}

void TitMaxEditor::refreshPresetButton()
{ bPreset.setButtonText (presetName.isNotEmpty() ? presetName : "Preset"); resized(); }

void TitMaxEditor::showPresetMenu()
{
    juce::PopupMenu m; const juce::StringArray names = TitMaxProcessor::listPresets(); const juce::String sp = TitMaxProcessor::startupName();
    m.addItem (1, tr ("Guardar como...", "Save as..."));
    m.addSeparator();
    for (int i = 0; i < names.size(); ++i) m.addItem (100 + i, names[i], true, names[i] == presetName);
    juce::PopupMenu del, st;
    for (int i = 0; i < names.size(); ++i) { del.addItem (300 + i, names[i]); st.addItem (500 + i, names[i], true, names[i] == sp); }
    m.addSeparator(); m.addSubMenu (tr ("Borrar", "Delete"), del, names.size() > 0); st.addSeparator (); st.addItem (2, tr ("Valores de fabrica", "Factory settings"), true, sp.isEmpty()); m.addSubMenu (tr ("Arrancar con", "Start with"), st);
    juce::Component::SafePointer<TitMaxEditor> sf (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&bPreset), [sf, names] (int r)
    {
        if (sf == nullptr || r == 0) return;
        if (r == 1)
        {
            auto* w = new juce::AlertWindow (tr ("Guardar preset", "Save preset"), tr ("Nombre:", "Name:"), juce::MessageBoxIconType::NoIcon);
            w->addTextEditor ("n", sf->presetName); w->addButton (tr ("Guardar", "Save"), 1, juce::KeyPress (juce::KeyPress::returnKey)); w->addButton (tr ("Cancelar", "Cancel"), 0, juce::KeyPress (juce::KeyPress::escapeKey));
            w->enterModalState (true, juce::ModalCallbackFunction::create ([sf, w] (int res) { if (res == 1 && sf != nullptr) { auto n = w->getTextEditorContents ("n").trim(); if (sf->proc.savePreset (n)) { sf->presetName = n; sf->refreshPresetButton(); } } }), true);
        }
        else if (r >= 100 && r < 300) { if (sf->proc.loadPreset (names[r - 100])) { sf->presetName = names[r - 100]; sf->refreshPresetButton(); } }
        else if (r >= 300 && r < 500) { TitMaxProcessor::deletePreset (names[r - 300]); if (sf->presetName == names[r - 300]) { sf->presetName = {}; sf->refreshPresetButton(); } if (TitMaxProcessor::startupName() == names[r - 300]) TitMaxProcessor::setStartupName ({}); }
        else if (r >= 500) TitMaxProcessor::setStartupName (names[r - 500]);
        else if (r == 2) TitMaxProcessor::setStartupName ({});
    });
}

void TitMaxEditor::setHint (juce::Component* c)
{
    juce::String t;
    for (; c != nullptr && c != this && t.isEmpty(); c = c->getParentComponent())
        for (auto& h : hints) if (h.first == c) { t = h.second; break; }
    if (isEn() && t.isNotEmpty()) t = enHint (t);
    if (t != hintText) { hintText = t; repaint (hintArea); }
}

void TitMaxEditor::addKnob (Knob& k, const char* id, const char* text, const char* suffix, int dec, const char* hint)
{
    k.s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 20);
    k.s.setTextValueSuffix (suffix); k.s.setNumDecimalPlacesToDisplay (dec);
    k.s.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    k.l.setText (text, juce::dontSendNotification); k.l.setJustificationType (juce::Justification::centred);
    k.l.setColour (juce::Label::textColourId, juce::Colours::white); k.l.setFont (juce::FontOptions (14.f, juce::Font::bold));
    addAndMakeVisible (k.s); addAndMakeVisible (k.l);
    k.a = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
    hints.push_back ({ &k.s, hint }); hints.push_back ({ &k.l, hint });
}

void TitMaxEditor::loadBackground()
{
    const int v = TitMaxProcessor::settingInt ("background", 1); bgVer = v;
    bg = v == 1 ? juce::ImageCache::getFromMemory (BinaryData::bg_v1_jpg, BinaryData::bg_v1_jpgSize)
                : juce::ImageCache::getFromMemory (BinaryData::bg_v2_jpg, BinaryData::bg_v2_jpgSize);
    repaint();
}

static const char* kColKey[5] = { "cWave", "cPeak", "cGr", "cIn", "cOut" }, *kColLegacy[5] = { "mWave", "mPeak", nullptr, nullptr, "mBars" };

juce::Colour TitMaxEditor::defCol (int k) const   // lo que habia hasta ahora
{
    switch (k) { case 0: return juce::Colour (0xff3aa0ff); case 1: return juce::Colour (0xffff2fb0);
                 case 2: return modern ? colOf (1) : kPink; case 3: return kBlue; default: return modern ? juce::Colour (0xff3aa0ff) : juce::Colours::white; }
}
juce::Colour TitMaxEditor::colOf (int k) const { return cSet[k] ? cVal[k] : defCol (k); }
void TitMaxEditor::loadColours()
{
    for (int k = 0; k < 5; ++k)
    {
        int v = TitMaxProcessor::settingInt (kColKey[k], 0);                       // 0 = sin tocar, 1 = "Default" elegido
        if (v == 0 && kColLegacy[k] != nullptr) v = TitMaxProcessor::settingInt (kColLegacy[k], 0);   // ajustes de la version anterior
        cSet[k] = (v != 0 && v != 1); if (cSet[k]) cVal[k] = juce::Colour ((juce::uint32) v).withAlpha ((juce::uint8) 255);
    }
    waveCol = colOf (0); peakCol = colOf (1); barsCol = colOf (4);
}
void TitMaxEditor::setColour (int k, juce::Colour c) { cSet[k] = true; cVal[k] = c.withAlpha ((juce::uint8) 255); TitMaxProcessor::setSettingInt (kColKey[k], (int) cVal[k].getARGB()); waveCol = colOf (0); peakCol = colOf (1); barsCol = colOf (4); repaint(); }
void TitMaxEditor::resetColour (int k) { cSet[k] = false; TitMaxProcessor::setSettingInt (kColKey[k], 1); waveCol = colOf (0); peakCol = colOf (1); barsCol = colOf (4); repaint(); }

void TitMaxEditor::showSettings()
{
    juce::PopupMenu m;
    const int v = TitMaxProcessor::settingInt ("background", 1), tpOn = TitMaxProcessor::settingInt ("truepeak", 1), lang = TitMaxProcessor::settingInt ("lang", 1);
    {   juce::PopupMenu s;   // Interfaz
        s.addItem (200, tr ("Clasica", "Classic"), true, ! modern); s.addItem (201, tr ("Moderna (pantalla de ondas)", "Modern (waveform display)"), true, modern);
        m.addSubMenu (tr ("Interfaz", "Interface"), s); }
    {   juce::PopupMenu s;   // Fondo
        s.addItem (1, tr ("v1 (clasico)", "v1 (classic)"), true, v == 1); s.addItem (2, tr ("v2 (neon)", "v2 (neon)"), true, v == 2);
        m.addSubMenu (tr ("Fondo", "Background"), s); }
    {   static const struct { const char* n; juce::uint32 c; } cols[] = { { "Azul", 0xff3aa0ff }, { "Cian", 0xff22d3ee }, { "Verde", 0xff3ddc84 }, { "Amarillo", 0xffffd23f }, { "Naranja", 0xffff8c2a }, { "Rojo", 0xffff4d4d }, { "Rosa", 0xffff2fb0 }, { "Blanco", 0xffe8e8e8 } };
        const char* hd[5][2] = { { "Ondas", "Waveform" }, { "Picos", "Peaks" }, { "Barra de reduccion (GR)", "GR bar" }, { "Medidor IN", "IN meter" }, { "Medidor OUT", "OUT meter" } };
        juce::PopupMenu col;   // Colores y opacidad (ambas interfaces)
        for (int k = 0; k < 5; ++k) { juce::PopupMenu s;
            s.addItem (500 + k * 20 + 9, "Default", true, ! cSet[k]);
            for (int i = 0; i < 8; ++i) s.addColouredItem (500 + k * 20 + i, cols[i].n, juce::Colour (cols[i].c), true, cSet[k] && cVal[k].getARGB() == juce::Colour (cols[i].c).getARGB());
            s.addItem (500 + k * 20 + 8, tr ("Otro color...", "Other colour...")); col.addSubMenu (tr (hd[k][0], hd[k][1]), s); }
        { juce::PopupMenu s; for (int i = 0; i < 5; ++i) { static const int pc[5] = { 25, 40, 55, 70, 100 }; s.addItem (300 + i, juce::String (pc[i]) + " %" + (pc[i] == 70 ? tr ("  (por defecto)", "  (default)") : juce::String()), true, waveAlpha == pc[i]); }
          s.addItem (305, tr ("Ajustar con deslizador...", "Adjust with slider...")); col.addSubMenu (tr ("Opacidad de las ondas", "Wave opacity"), s); }
        m.addSubMenu (tr ("Colores y opacidad", "Colours and opacity"), col);
        juce::PopupMenu dp;   // Pantalla (moderna)
        { juce::PopupMenu s; s.addItem (310, tr ("Rapida (5 s)", "Fast (5 s)"), true, dispMode == 0); s.addItem (311, tr ("Lenta (10 s)", "Slow (10 s)"), true, dispMode == 1); s.addItem (312, tr ("Larga (20 s)", "Long (20 s)"), true, dispMode == 2); s.addItem (313, tr ("Sin ondas", "No waveform"), true, dispMode == 3); dp.addSubMenu (tr ("Velocidad", "Speed"), s); }
        { juce::PopupMenu s; for (int i = 0; i < 4; ++i) { static const int rg[4] = { 12, 24, 36, 48 }; s.addItem (320 + i, juce::String (rg[i]) + " dB", true, dispRange == rg[i]); } dp.addSubMenu (tr ("Rango", "Range"), s); }
        m.addSubMenu (tr ("Pantalla de ondas (moderna)", "Waveform display (modern)"), dp); }
    {   juce::PopupMenu s;   // Visor GR clasico
        const int gr0 = juce::jlimit (1, 24, TitMaxProcessor::settingInt ("grRange", 24)); const int rv[] = { 1, 2, 3, 4, 6, 9, 12, 18, 24 };
        for (int i = 0; i < 9; ++i) s.addItem (100 + rv[i], juce::String (-rv[i]) + " dB" + (rv[i] == 24 ? tr (" (por defecto)", " (default)") : juce::String()), true, gr0 == rv[i]);
        m.addSubMenu (tr ("Maximo del visor GR (solo escala)", "GR meter maximum (scale only)"), s); }
    {   juce::PopupMenu s;   // Arranque
        s.addItem (3, tr ("True peak encendido", "True peak on"), true, tpOn != 0); s.addItem (4, tr ("True peak apagado", "True peak off"), true, tpOn == 0);
        const int lk = TitMaxProcessor::settingInt ("chlink", 1); s.addItem (5, tr ("Channel link encendido", "Channel link on"), true, lk != 0); s.addItem (6, tr ("Channel link apagado", "Channel link off"), true, lk == 0);
        juce::PopupMenu c; const int cur = TitMaxProcessor::settingInt ("defCeil", 0);
        for (int i = 0; i < 8; ++i) { static const int cv[8] = { 0, -10, -30, -50, -100, -200, -300, -600 }; c.addItem (400 + i, juce::String (cv[i] / 100.0, 1) + " dB" + (cv[i] == 0 ? tr ("  (por defecto)", "  (default)") : juce::String()), true, cur == cv[i]); }
        s.addSubMenu (tr ("Ceiling", "Ceiling"), c);
        juce::PopupMenu o; const int curOs = TitMaxProcessor::settingInt ("defOs", 2); static const char* osn[5] = { "Off", "2x", "4x", "8x", "16x" };
        for (int i = 0; i < 5; ++i) o.addItem (410 + i, juce::String (osn[i]) + (i == 2 ? tr ("  (por defecto)", "  (default)") : juce::String()), true, curOs == i);
        s.addSubMenu (tr ("Oversampling", "Oversampling"), o);
        m.addSubMenu (tr ("Al abrir una instancia nueva", "When opening a new instance"), s); }
    {   juce::PopupMenu s;   // Idioma
        s.addItem (7, juce::String::fromUTF8 ("Espa\xC3\xB1ol"), true, lang == 0); s.addItem (8, "English", true, lang == 1);
        m.addSubMenu (tr ("Idioma", "Language"), s); }
    m.showMenuAsync ({}, [this] (int r)
    {
        if (r == 1 || r == 2) { TitMaxProcessor::setSettingInt ("background", r); loadBackground(); }
        if (r == 3) TitMaxProcessor::setSettingInt ("truepeak", 1);
        if (r == 4) TitMaxProcessor::setSettingInt ("truepeak", 0);
        if (r == 5) TitMaxProcessor::setSettingInt ("chlink", 1);
        if (r == 6) TitMaxProcessor::setSettingInt ("chlink", 0);
        if (r >= 101 && r <= 124) { TitMaxProcessor::setSettingInt ("grRange", r - 100); grRangeDb = r - 100; repaint(); }
        if (r == 200 || r == 201) { modern = (r == 201); TitMaxProcessor::setSettingInt ("ui", modern ? 1 : 0); applyUiMode(); if (modern && getWidth() < 960) setSize (1000, 640); else if (! modern && getWidth() > 960) setSize (900, 580); resized(); repaint(); }
        if (r >= 500 && r < 600)
        {
            static const juce::uint32 pal[8] = { 0xff3aa0ff, 0xff22d3ee, 0xff3ddc84, 0xffffd23f, 0xffff8c2a, 0xffff4d4d, 0xffff2fb0, 0xffe8e8e8 };
            const int k = (r - 500) / 20, i = (r - 500) % 20;
            if (k < 5 && i < 8) setColour (k, juce::Colour (pal[i]));
            else if (k < 5 && i == 9) resetColour (k);
            else if (k < 5 && i == 8)
            {
                juce::Component::SafePointer<TitMaxEditor> sp (this);
                auto box = std::make_unique<TitColourBox> (colOf (k), [sp, k] (juce::Colour c) { if (sp != nullptr) sp->setColour (k, c); });
                juce::CallOutBox::launchAsynchronously (std::move (box), settings.getScreenBounds(), nullptr);
            }
        }
        if (r >= 300 && r < 305) { static const int pc[5] = { 25, 40, 55, 70, 100 }; waveAlpha = pc[r - 300]; TitMaxProcessor::setSettingInt ("mAlpha", waveAlpha); repaint(); }
        if (r == 305)
        {
            juce::Component::SafePointer<TitMaxEditor> sp (this);
            auto box = std::make_unique<TitPctBox> (waveAlpha, "Opacidad de las ondas (%)", [sp] (int v) { if (sp != nullptr) { sp->waveAlpha = v; TitMaxProcessor::setSettingInt ("mAlpha", v); sp->repaint(); } });
            juce::CallOutBox::launchAsynchronously (std::move (box), settings.getScreenBounds(), nullptr);
        }
        if (r >= 310 && r < 314) { dispMode = r - 310; TitMaxProcessor::setSettingInt ("mDisp", dispMode); repaint(); }
        if (r >= 400 && r < 408) { static const int cv[8] = { 0, -10, -30, -50, -100, -200, -300, -600 }; TitMaxProcessor::setSettingInt ("defCeil", cv[r - 400]); }
        if (r >= 410 && r < 415) TitMaxProcessor::setSettingInt ("defOs", r - 410);
        if (r >= 320 && r < 324) { static const int rg[4] = { 12, 24, 36, 48 }; dispRange = rg[r - 320]; TitMaxProcessor::setSettingInt ("mRange", dispRange); repaint(); }
        if (r == 7 || r == 8) { TitMaxProcessor::setSettingInt ("lang", r - 7); hintText = {}; repaint(); }
    });
}

void TitMaxEditor::drawMeter (juce::Graphics& g, juce::Rectangle<int> r, float v, bool gr, juce::Colour c, const char* name, float v2)
{
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (12.f, juce::Font::bold));
    g.drawText (name, r.removeFromBottom (18), juce::Justification::centred);
    g.setFont (juce::FontOptions (11.f)); g.setColour (juce::Colours::white.withAlpha (0.9f));
    const float vt = (gr && v2 > -999.f) ? juce::jmax (v, v2) : v;
    g.drawText (vt > -99.f || gr ? juce::String (gr ? -vt : vt, 1) : "-inf", r.removeFromTop (16), juce::Justification::centred);
    auto bar = r.withSizeKeepingCentre (26, r.getHeight()).translated (10, 0).reduced (0, 2);
    g.setColour (juce::Colour (0xff0b0b10)); g.fillRoundedRectangle (bar.toFloat(), 4.f);
    const float grRange = (float) grRangeDb;
    const float lo = gr ? 0.f : -40.f, hi = gr ? grRange : 0.f;
    const bool dual = gr && v2 > -999.f;     // GR: dos barras (L y R) para ver el channel link
    auto fillBar = [&] (juce::Rectangle<int> b, float val)
    {
        const float f = juce::jlimit (0.f, 1.f, ((gr ? val : juce::jlimit (lo, hi, val)) - lo) / (hi - lo));
        const int hh = (int) ((b.getHeight() - 2) * f);
        g.setColour (c);
        if (gr) g.fillRoundedRectangle ((float) b.getX() + 1, (float) b.getY() + 1, (float) b.getWidth() - 2, (float) hh, 2.f);
        else    g.fillRoundedRectangle ((float) b.getX() + 1, (float) b.getBottom() - 1 - hh, (float) b.getWidth() - 2, (float) hh, 3.f);
    };
    if (dual) { auto a = bar; auto bl = a.removeFromLeft (bar.getWidth() / 2); fillBar (bl, v); fillBar (a, v2);
                g.setColour (juce::Colours::white.withAlpha (0.5f)); g.setFont (juce::FontOptions (9.f)); g.drawText ("L", bl.getX(), bar.getBottom() + 0, bl.getWidth(), 10, juce::Justification::centred); g.drawText ("R", a.getX(), bar.getBottom() + 0, a.getWidth(), 10, juce::Justification::centred); }
    else fillBar (bar, v);
    g.setColour (juce::Colour (0x55ffffff)); g.drawRoundedRectangle (bar.toFloat().reduced (0.5f), 4.f, 1.f);
    // escala
    g.setFont (juce::FontOptions (10.f));
    const float marks[] = { 0.f, -6.f, -12.f, -24.f, -40.f }, gmarks[] = { 0.f, grRange * 0.125f, grRange * 0.25f, grRange * 0.5f, grRange };
    for (int i = 0; i < 5; ++i)
    {
        const float m = gr ? gmarks[i] : marks[i]; const float t = (m - lo) / (hi - lo);
        const float y = gr ? (float) bar.getY() + 1 + t * (bar.getHeight() - 2) : (float) bar.getBottom() - 1 - t * (bar.getHeight() - 2);
        g.setColour (juce::Colour (0x44ffffff)); g.drawHorizontalLine ((int) y, (float) bar.getX(), (float) bar.getRight());
        g.setColour (juce::Colours::white.withAlpha (0.75f)); g.drawText (gr && grRange < 8.f ? juce::String (m, 1) : juce::String ((int) std::lround (m)), bar.getX() - 28, (int) y - 6, 25, 12, juce::Justification::right);
    }
}

void TitMaxEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    if (bg.isValid())
    {   // cubre toda la ventana sin deformar: se recorta lo que sobra, centrado
        const int W = getWidth(), H = getHeight(), iw = bg.getWidth(), ih = bg.getHeight();
        const double sc = juce::jmax ((double) W / iw, (double) H / ih); const int sw = juce::jmin (iw, (int) std::ceil (W / sc)), sh = juce::jmin (ih, (int) std::ceil (H / sc));
        g.drawImage (bg, 0, 0, W, H, (iw - sw) / 2, (ih - sh) / 2, sw, sh);
    }
    g.setColour (juce::Colour (0x00000000)); g.fillAll();
    if (modern) { paintModern (g); return; }
    auto box = [&] (juce::Rectangle<int> r, const char* title)
    {
        if (bgVer != 2) { g.setColour (juce::Colour (0x42000000)); g.fillRoundedRectangle (r.toFloat(), 10.f); }   // v1 igual que siempre; v2 con cajones transparentes (solo borde)
        g.setColour (juce::Colour (0x55ffffff)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.f, 1.f);
        if (title[0] != 0 && bgVer == 2) { g.setColour (juce::Colour (0x88000000)); g.fillRoundedRectangle ((float) r.getX() + 10.f, (float) r.getY() + 4.f, (float) juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (12.f, juce::Font::bold)), title) + 12.f, 18.f, 6.f); }
        if (title[0] != 0) { g.setColour (kPink); g.setFont (juce::FontOptions (12.f, juce::Font::bold)); g.drawText (title, r.getX() + 14, r.getY() + 6, r.getWidth() - 28, 16, juce::Justification::centredLeft); }
    };
    box (headerArea, ""); box (panelLevel, "LEVEL"); box (panelTime, "TIMING"); box (panelChar, "CHARACTER"); box (meterArea, "METERS"); box (hintArea, "");
    if (bgVer == 2)   // fondo v2: una sombra suave detras de cada texto para que se lea sobre la imagen (el resto de la imagen queda a la vista)
    {
        g.setColour (juce::Colour (0x88000000));
        auto pill = [&] (juce::Rectangle<int> r) { g.fillRoundedRectangle (r.toFloat().expanded (2.f, 1.f), 6.f); };
        auto lab = [&] (juce::Label& l) { const int w = juce::GlyphArrangement::getStringWidthInt (l.getFont(), l.getText()) + 14; auto b = l.getBounds();
            pill (l.getJustificationType().testFlags (juce::Justification::horizontallyCentred) ? b.withSizeKeepingCentre (w, b.getHeight()) : b.withWidth (w)); };
        for (auto* k : { &gain, &ceil, &upward, &look, &attack, &release }) lab (k->l);
        for (auto* l : { &lStyle, &lOs, &lDither }) lab (*l);
        for (auto* t : { &autoRel, &tp, &unity, &delta, &link }) pill (t->getBounds().withWidth (juce::jmin (t->getWidth(), juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (14.f)), t->getButtonText()) + 40)));
        pill (juce::Rectangle<int> (headerArea.getX() + 8, headerArea.getY() + 6, 270, headerArea.getHeight() - 12));
        g.setColour (juce::Colour (0x66000000)); g.fillRoundedRectangle (meterArea.toFloat(), 10.f); g.fillRoundedRectangle (hintArea.toFloat(), 10.f);
    }
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (24.f, juce::Font::bold)); g.drawText ("TIT MAX", headerArea.getX() + 16, headerArea.getY(), 160, headerArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.setFont (juce::FontOptions (13.f)); g.drawText ("True peak limiter", headerArea.getX() + 130, headerArea.getY() + 4, 220, headerArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (hintText.isEmpty() ? 0.55f : 0.95f)); g.setFont (juce::FontOptions (13.f));
    g.drawFittedText (hintText.isEmpty() ? tr ("Pasa el raton por un control para ver que hace.", "Hover over a control to see what it does.") : hintText, hintArea.reduced (12, 2), juce::Justification::centredLeft, 2);
    smIn = juce::jmax (proc.inDb.load(), smIn - 1.2f); smOut = juce::jmax (proc.outDb.load(), smOut - 1.2f); smGr = juce::jmax (proc.grAccM.exchange (0.f), smGr - 0.8f); smGrL = juce::jmax (proc.grAccL.exchange (0.f), smGrL - 0.8f); smGrR = juce::jmax (proc.grAccR.exchange (0.f), smGrR - 0.8f);
    auto m = meterArea.reduced (8, 4); m.removeFromTop (18); const int w = m.getWidth() / 3;
    drawMeter (g, m.removeFromLeft (w), smIn, false, colOf (3), "IN");
    drawMeter (g, m.removeFromLeft (w), smGrL, true, colOf (2), "GR", smGrR);
    drawMeter (g, m, smOut, false, colOf (4), "OUT");
}

void TitMaxEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    headerArea = r.removeFromTop (44); r.removeFromTop (8);
    settings.setBounds (headerArea.removeFromRight (50).reduced (6, 8));
    { auto hb = headerArea.withTrimmedLeft (320).reduced (0, 9); const int pw = juce::jlimit (60, 160, juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (13.f)), bPreset.getButtonText()) + 22);
      bPreset.setBounds (hb.removeFromRight (pw)); hb.removeFromRight (6); bPaste.setBounds (hb.removeFromRight (56)); hb.removeFromRight (6); bCopy.setBounds (hb.removeFromRight (62)); hb.removeFromRight (6); bAB.setBounds (hb.removeFromRight (36)); hb.removeFromRight (6); bUi.setBounds (hb.removeFromRight (36)); }
    headerArea.setWidth (getWidth() - 28);
    hintArea = r.removeFromBottom (36); r.removeFromBottom (8);
    if (modern) { layoutModern (r); return; }
    meterArea = r.removeFromRight (190); r.removeFromRight (10);
    meterHit.setBounds (meterArea);
    panelChar = r.removeFromBottom (96); r.removeFromBottom (8);
    panelLevel = r.removeFromTop ((r.getHeight() - 8) / 2); r.removeFromTop (8); panelTime = r;
    auto cols = [] (juce::Rectangle<int> panel, std::initializer_list<Knob*> ks, Knob* autoKnob, juce::ToggleButton* autoBtn)
    {
        auto a = panel.reduced (10, 6).withTrimmedTop (18); const int w = a.getWidth() / (int) ks.size();
        for (auto* k : ks)
        {
            auto c = a.removeFromLeft (w); k->l.setBounds (c.removeFromTop (20));
            if (k == autoKnob && autoBtn != nullptr) autoBtn->setBounds (c.removeFromBottom (26).withSizeKeepingCentre (juce::jmin (c.getWidth(), 140), 24));
            k->s.setBounds (c);
        }
    };
    cols (panelLevel, { &gain, &ceil, &upward }, nullptr, nullptr);
    cols (panelTime, { &look, &attack, &release }, &release, &autoRel);
    auto b = panelChar.reduced (14, 8).withTrimmedTop (20);
    auto s1 = b.removeFromLeft (170); lStyle.setBounds (s1.removeFromTop (16)); style.setBounds (s1.removeFromTop (30).reduced (0, 2));
    b.removeFromLeft (12); auto s2 = b.removeFromLeft (130); lOs.setBounds (s2.removeFromTop (16)); os.setBounds (s2.removeFromTop (30).reduced (0, 2));
    b.removeFromLeft (12); auto s3 = b.removeFromLeft (100); lDither.setBounds (s3.removeFromTop (16)); dither.setBounds (s3.removeFromTop (30).reduced (0, 2));
    b.removeFromLeft (16); const int tw = b.getWidth() / 2; auto r1 = b.removeFromTop (b.getHeight() / 2);
    tp.setBounds (r1.removeFromLeft (tw)); unity.setBounds (r1);
    link.setBounds (b.removeFromLeft (tw)); delta.setBounds (b);
}


// =================== interfaz moderna ===================
void TitMaxEditor::applyUiMode()
{
    for (auto* k : { &gain, &upward })
    {
        if (modern) { k->s.setSliderStyle (juce::Slider::LinearVertical); k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 70, 20); }
        else        { k->s.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag); k->s.setTextBoxStyle (juce::Slider::TextBoxBelow, false, 86, 20); }
    }
    setResizeLimits (modern ? 960 : 880, modern ? 600 : 560, 1600, 1000);
    resized(); repaint();
}

void TitMaxEditor::layoutModern (juce::Rectangle<int> r)
{
    // abajo: controles; arriba: GAIN | pantalla | UPWARD | medidores
    panelChar = r.removeFromBottom (122); r.removeFromBottom (8);
    meterArea = r.removeFromRight (150); r.removeFromRight (8); meterHit.setBounds (meterArea);
    auto g0 = r.removeFromLeft (84); r.removeFromLeft (6); auto u0 = r.removeFromRight (84); r.removeFromRight (6);
    dispArea = r;
    gain.l.setBounds (g0.removeFromTop (22)); gain.s.setBounds (g0);
    upward.l.setBounds (u0.removeFromTop (22)); upward.s.setBounds (u0);
    panelLevel = g0.getUnion (u0); panelTime = {};
    auto b = panelChar.reduced (12, 6);
    auto cK = b.removeFromRight (meterArea.getWidth() - 8); ceil.l.setBounds (cK.removeFromTop (20)); ceil.s.setBounds (cK);
    b.removeFromRight (10);
    auto tg = b.removeFromRight (170); const int th = tg.getHeight() / 4; tp.setBounds (tg.removeFromTop (th)); unity.setBounds (tg.removeFromTop (th)); delta.setBounds (tg.removeFromTop (th)); link.setBounds (tg);
    b.removeFromRight (8);
    auto left = b.removeFromLeft (150); lStyle.setBounds (left.removeFromTop (16)); style.setBounds (left.removeFromTop (28).reduced (0, 1));
    lOs.setBounds (left.removeFromTop (16)); os.setBounds (left.removeFromTop (28).reduced (0, 1));
    b.removeFromLeft (6);
    auto dcol = b.removeFromRight (86); lDither.setBounds (dcol.removeFromTop (16)); dither.setBounds (dcol.removeFromTop (28).reduced (0, 1)); autoRel.setBounds (dcol.removeFromTop (30).withTrimmedTop (4));
    const int kw = b.getWidth() / 3;
    for (auto* k : { &look, &attack, &release }) { auto c = b.removeFromLeft (kw); k->l.setBounds (c.removeFromTop (18)); k->s.setBounds (c); }
}

void TitMaxEditor::paintModern (juce::Graphics& g)
{
    auto panel = [&] (juce::Rectangle<int> r, float a) { g.setColour (juce::Colour (0xff000000).withAlpha (a)); g.fillRoundedRectangle (r.toFloat(), 10.f); g.setColour (juce::Colour (0x55ffffff)); g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 10.f, 1.f); };
    panel (headerArea, 0.40f); panel (hintArea, 0.40f); panel (panelChar, 0.45f); panel (meterArea, 0.45f); panel (dispArea.getUnion (panelLevel), 0.20f);
    g.setColour (juce::Colours::white); g.setFont (juce::FontOptions (24.f, juce::Font::bold)); g.drawText ("TIT MAX", headerArea.getX() + 16, headerArea.getY(), 160, headerArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (0.7f)); g.setFont (juce::FontOptions (13.f)); g.drawText ("True peak limiter", headerArea.getX() + 130, headerArea.getY() + 4, 220, headerArea.getHeight(), juce::Justification::centredLeft);
    g.setColour (juce::Colours::white.withAlpha (hintText.isEmpty() ? 0.55f : 0.95f)); g.setFont (juce::FontOptions (13.f));
    g.drawFittedText (hintText.isEmpty() ? tr ("Pasa el raton por un control para ver que hace.", "Hover over a control to see what it does.") : hintText, hintArea.reduced (12, 2), juce::Justification::centredLeft, 2);
    drawDisplay (g, dispArea);
    smIn = juce::jmax (proc.inDb.load(), smIn - 1.2f); smOut = juce::jmax (proc.outDb.load(), smOut - 1.2f); smGr = juce::jmax (proc.grAccM.exchange (0.f), smGr - 0.8f); smGrL = juce::jmax (proc.grAccL.exchange (0.f), smGrL - 0.8f); smGrR = juce::jmax (proc.grAccR.exchange (0.f), smGrR - 0.8f);
    auto m = meterArea.reduced (8, 4); m.removeFromTop (6); const int w = m.getWidth() / 2;
    drawMeter (g, m.removeFromLeft (w), smGrL, true, colOf (2), "GR", smGrR);
    drawMeter (g, m, smOut, false, colOf (4), "OUT");
}

void TitMaxEditor::drawDisplay (juce::Graphics& g, juce::Rectangle<int> area)
{
    auto a = area.reduced (1, 1);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x88000000), 0.f, (float) a.getY(), juce::Colour (0x44000000), 0.f, (float) a.getBottom(), false)); g.fillRoundedRectangle (area.toFloat(), 8.f);
    // el borde de arriba es el ceiling: la salida nunca lo pasa y la reduccion de ganancia "cuelga" hacia abajo desde ahi
    const float ceilDb = proc.apvts.getRawParameterValue ("ceiling")->load(), range = (float) dispRange, top = ceilDb;
    const float yTop = (float) a.getY(), yBot = (float) a.getBottom(), pxDb = (float) a.getHeight() / range;
    auto yOf = [&] (float db) { return yTop + juce::jlimit (0.f, 1.f, (top - db) / range) * (float) a.getHeight(); };
    g.saveState(); g.reduceClipRegion (a);
    const float stepDb = range <= 12.f ? 3.f : (range <= 24.f ? 6.f : 12.f);
    g.setFont (juce::FontOptions (10.f));
    for (float db = std::floor ((top - 0.001f) / stepDb) * stepDb; db > top - range; db -= stepDb)
    {
        const float y = yOf (db); g.setColour (juce::Colour (0x14ffffff)); g.fillRect ((float) a.getX(), y, (float) a.getWidth(), 1.f);
        g.setColour (juce::Colours::white.withAlpha (0.38f)); g.drawText (juce::String ((int) std::lround (db)), a.getX() + 4, (int) y + 1, 30, 12, juce::Justification::left);
    }
    if (dispMode != 3)
    {
        const int w = a.getWidth(); const int secs = dispMode == 0 ? 5 : (dispMode == 1 ? 10 : 20), bins = secs * 100; const int wi = proc.dispW.load();
        const float al = (float) waveAlpha / 100.f;
        // columnas ancladas a posiciones absolutas del historial: cada columna conserva su valor al desplazarse (nada tiembla)
        const int G = juce::jmax (1, (int) std::ceil ((double) bins / juce::jmax (1.0, w * 0.5))), nCols = bins / G, n = nCols + 2;
        const int wiQ = (wi / G) * G; const float colW = (float) w / (float) nCols, shift = (float) (wi - wiQ) / (float) G * colW;
        std::vector<float> yi ((size_t) n), yo ((size_t) n), gr ((size_t) n, 0.f);
        for (int k = 0; k < n; ++k)
        {
            const int b0 = wiQ - (nCols - k) * G, b1 = b0 + G - 1;
            float vi = 0.f, vo = 0.f, vg = 0.f;
            for (int b = b0; b <= b1; ++b) { if (b < 0 || b >= wi) continue; const int q = b % TitMaxProcessor::kDisp; vi = juce::jmax (vi, proc.dispIn[q]); vo = juce::jmax (vo, proc.dispOut[q]); vg = juce::jmax (vg, proc.dispGr[q]); }
            yi[(size_t) k] = yOf (vi > 1e-6f ? 20.f * std::log10 (vi) : -200.f); yo[(size_t) k] = yOf (vo > 1e-6f ? 20.f * std::log10 (vo) : -200.f); gr[(size_t) k] = vg * pxDb;
        }
        auto smooth = [n] (std::vector<float>& v) { std::vector<float> t = v; for (int k = 1; k + 1 < n; ++k) v[(size_t) k] = 0.25f * t[(size_t) k - 1] + 0.5f * t[(size_t) k] + 0.25f * t[(size_t) k + 1]; };
        smooth (yi); smooth (yo); smooth (gr);
        auto X = [&] (int k) { return (float) a.getX() + (float) k * colW - shift; };
        auto edge = [&] (const std::vector<float>& y, float add) { juce::Path p; p.startNewSubPath (X (0), y[0] + add); for (int k = 1; k < n; ++k) p.lineTo (X (k), y[(size_t) k] + add); return p; };
        // entrada (con la ganancia): linea fina y suave, solo como referencia
        g.setColour (juce::Colours::white.withAlpha (0.28f)); g.strokePath (edge (yi, 0.f), juce::PathStrokeType (1.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        {   // salida: relleno con degradado y contorno
            auto p = edge (yo, 0.f); p.lineTo (X (n - 1), yBot); p.lineTo (X (0), yBot); p.closeSubPath();
            g.setGradientFill (juce::ColourGradient (waveCol.brighter (0.15f).withAlpha (al * 0.90f), 0.f, yTop, waveCol.darker (0.5f).withAlpha (al * 0.25f), 0.f, yBot, false)); g.fillPath (p);
            g.setColour (waveCol.brighter (0.6f).withAlpha (juce::jmin (1.f, al + 0.2f))); g.strokePath (edge (yo, 0.f), juce::PathStrokeType (1.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        {   // reduccion de ganancia: cuelga hacia abajo desde el techo, con brillo
            juce::Path p; p.startNewSubPath (X (0), yTop); for (int k = 0; k < n; ++k) p.lineTo (X (k), yTop + gr[(size_t) k]); p.lineTo (X (n - 1), yTop); p.closeSubPath();
            const float deep = yTop + 10.f * pxDb;
            g.setGradientFill (juce::ColourGradient (peakCol.brighter (0.2f).withAlpha (juce::jmin (1.f, al + 0.25f)), 0.f, yTop, peakCol.darker (0.3f).withAlpha (juce::jmin (1.f, al)), 0.f, deep, false)); g.fillPath (p);
            g.setColour (peakCol.withAlpha (0.35f)); g.strokePath (edge (gr, yTop), juce::PathStrokeType (4.f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour (peakCol.brighter (0.7f).withAlpha (0.95f)); g.strokePath (edge (gr, yTop), juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }
        // etiquetas con la reduccion de los picos mas hondos (debajo de cada pico)
        std::vector<std::pair<float, int>> cand;
        const int hw = juce::jmax (4, (int) (16.f / colW)), sep = juce::jmax (8, (int) (32.f / colW));
        for (int k = 3; k < n - 3; ++k) { if (X (k) < (float) a.getX() + 20.f || X (k) > (float) a.getRight() - 20.f) continue; const float v = gr[(size_t) k]; if (v < 0.5f * pxDb) continue; bool mx = true; for (int d = -hw; d <= hw && mx; ++d) { const int kk = k + d; if (kk >= 0 && kk < n && gr[(size_t) kk] > v) mx = false; } if (mx) cand.push_back ({ v, k }); }
        std::sort (cand.begin(), cand.end(), [] (auto& p, auto& q) { return p.first > q.first; });
        std::vector<int> used; int tags = 0;
        for (auto& c : cand) { if (tags >= 5) break; bool ok = true; for (int u : used) if (std::abs (u - c.second) < sep) ok = false; if (! ok) continue; used.push_back (c.second); ++tags;
            const juce::String t = "-" + juce::String (c.first / pxDb, 1) + " dB"; g.setFont (juce::FontOptions (10.f, juce::Font::bold));
            const float tw = (float) juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (10.f, juce::Font::bold)), t) + 12.f, x = X (c.second), y = juce::jlimit (yTop + 3.f, yBot - 16.f, yTop + c.first + 6.f);
            juce::Rectangle<float> rc (juce::jlimit ((float) a.getX() + 2.f, (float) a.getRight() - tw - 2.f, x - tw * 0.5f), y, tw, 15.f); g.setColour (juce::Colour (0xd00a0a10)); g.fillRoundedRectangle (rc, 7.5f); g.setColour (peakCol.withAlpha (0.9f)); g.drawRoundedRectangle (rc, 7.5f, 1.f);
            g.setColour (juce::Colours::white); g.drawText (t, rc.toNearestInt(), juce::Justification::centred); }
    }
    g.restoreState();
    g.setColour (juce::Colour (0x44ffffff)); g.drawRoundedRectangle (area.toFloat().reduced (0.5f), 8.f, 1.f);
}
