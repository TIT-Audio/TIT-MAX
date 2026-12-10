#include "PluginEditor.h"
#include "BinaryData.h"

static const juce::Colour kPink (0xffff2fb0), kBlue (0xff3aa0ff);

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
    setResizable (true, true); setResizeLimits (880, 560, 1500, 900); setSize (900, 580);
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
    for (auto* b : { &bAB, &bCopy, &bPaste, &bPreset }) addAndMakeVisible (*b);
    bAB.setButtonText (proc.curSlot == 0 ? "A" : "B");
    bAB.onClick = [this] { proc.switchAB(); bAB.setButtonText (proc.curSlot == 0 ? "A" : "B"); };
    bCopy.onClick = [this] { if (auto x = proc.apvts.copyState().createXml()) juce::SystemClipboard::copyTextToClipboard ("TITMAX\n" + x->toString()); };
    bPaste.onClick = [this] { const auto t = juce::SystemClipboard::getTextFromClipboard(); if (t.startsWith ("TITMAX")) if (auto x = juce::XmlDocument::parse (t.fromFirstOccurrenceOf ("\n", false, false))) proc.applyXml (*x); };
    bPreset.onClick = [this] { showPresetMenu(); };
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
    loadBackground(); startTimerHz (30);
}

static bool isEn() { return TitMaxProcessor::settingInt ("lang", 0) == 1; }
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

void TitMaxEditor::showSettings()
{
    juce::PopupMenu m;
    const int v = TitMaxProcessor::settingInt ("background", 1), tpOn = TitMaxProcessor::settingInt ("truepeak", 1), lang = TitMaxProcessor::settingInt ("lang", 0);
    m.addSectionHeader (tr ("Fondo", "Background"));
    m.addItem (1, tr ("v1 (clasico)", "v1 (classic)"), true, v == 1); m.addItem (2, tr ("v2 (neon)", "v2 (neon)"), true, v == 2);
    m.addSeparator (); m.addSectionHeader (tr ("Al abrir una instancia nueva", "When opening a new instance"));
    m.addItem (3, tr ("True peak encendido", "True peak on"), true, tpOn != 0); m.addItem (4, tr ("True peak apagado", "True peak off"), true, tpOn == 0);
    const int lk = TitMaxProcessor::settingInt ("chlink", 1); m.addItem (5, tr ("Channel link encendido", "Channel link on"), true, lk != 0); m.addItem (6, tr ("Channel link apagado", "Channel link off"), true, lk == 0);
    m.addSeparator (); m.addSectionHeader (tr ("Maximo del visor GR (solo la escala, no cambia el limitador)", "GR meter maximum (display scale only, limiter unchanged)"));
    { const int gr0 = juce::jlimit (1, 24, TitMaxProcessor::settingInt ("grRange", 24)); const int rv[] = { 1, 2, 3, 4, 6, 9, 12, 18, 24 };
      for (int i = 0; i < 9; ++i) m.addItem (100 + rv[i], juce::String (-rv[i]) + " dB" + (rv[i] == 24 ? tr (" (por defecto)", " (default)") : juce::String()), true, gr0 == rv[i]); }
    m.addSeparator (); m.addSectionHeader (tr ("Idioma de las ayudas y menus", "Language of help texts and menus"));
    m.addItem (7, juce::String::fromUTF8 ("Espa\xC3\xB1ol"), true, lang == 0); m.addItem (8, "English", true, lang == 1);
    m.showMenuAsync ({}, [this] (int r)
    {
        if (r == 1 || r == 2) { TitMaxProcessor::setSettingInt ("background", r); loadBackground(); }
        if (r == 3) TitMaxProcessor::setSettingInt ("truepeak", 1);
        if (r == 4) TitMaxProcessor::setSettingInt ("truepeak", 0);
        if (r == 5) TitMaxProcessor::setSettingInt ("chlink", 1);
        if (r == 6) TitMaxProcessor::setSettingInt ("chlink", 0);
        if (r >= 101 && r <= 124) { TitMaxProcessor::setSettingInt ("grRange", r - 100); grRangeDb = r - 100; repaint(); }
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
    if (bg.isValid()) g.drawImage (bg, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit | juce::RectanglePlacement::doNotResize);
    g.setColour (juce::Colour (0x00000000)); g.fillAll();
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
    drawMeter (g, m.removeFromLeft (w), smIn, false, kBlue, "IN");
    drawMeter (g, m.removeFromLeft (w), smGrL, true, kPink, "GR", smGrR);
    drawMeter (g, m, smOut, false, juce::Colours::white, "OUT");
}

void TitMaxEditor::resized()
{
    auto r = getLocalBounds().reduced (14);
    headerArea = r.removeFromTop (44); r.removeFromTop (8);
    settings.setBounds (headerArea.removeFromRight (50).reduced (6, 8));
    { auto hb = headerArea.withTrimmedLeft (320).reduced (0, 9); const int pw = juce::jlimit (60, 160, juce::GlyphArrangement::getStringWidthInt (juce::Font (juce::FontOptions (13.f)), bPreset.getButtonText()) + 22);
      bPreset.setBounds (hb.removeFromRight (pw)); hb.removeFromRight (6); bPaste.setBounds (hb.removeFromRight (56)); hb.removeFromRight (6); bCopy.setBounds (hb.removeFromRight (62)); hb.removeFromRight (6); bAB.setBounds (hb.removeFromRight (36)); }
    headerArea.setWidth (getWidth() - 28);
    hintArea = r.removeFromBottom (36); r.removeFromBottom (8);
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
