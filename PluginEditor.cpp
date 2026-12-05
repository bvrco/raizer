#include "PluginEditor.h"

using namespace juce;
namespace c = rz::col;

namespace
{
    struct KV { const char* id; float value; };

    // Parámetros que cada preset reinicia antes de aplicar sus valores
    const char* kResetIds[] = { "reverse", "swell", "gateOn", "gatePattern", "gateRate", "gateSeed", "revMix", "revSize",
                                "revDamp", "gateDuty", "gateDepth", "gateAccel", "gateSmooth", "pitch", "filter", "fade", "curve" };

    const char* kPresetNames[] = { "Riser clasico", "Chop trance", "Stutter acelerado", "Reverse crash" };

    const std::vector<std::vector<KV>>& presets()
    {
        static const std::vector<std::vector<KV>> p = {
            { { "revMix", .35f }, { "revSize", .7f }, { "pitch", 6.f }, { "filter", .6f }, { "fade", .6f }, { "curve", .2f } },
            { { "gateOn", 1.f }, { "gatePattern", 2.f }, { "gateRate", 2.f }, { "gateDuty", .55f }, { "gateAccel", .45f },
              { "filter", .5f }, { "fade", .5f }, { "revMix", .25f } },
            { { "swell", 0.f }, { "gateOn", 1.f }, { "gatePattern", 6.f }, { "gateRate", 3.f }, { "gateDepth", .95f },
              { "gateAccel", .85f }, { "pitch", 12.f }, { "fade", .3f }, { "revMix", .15f } },
            { { "revMix", .65f }, { "revSize", .9f }, { "revDamp", .3f }, { "fade", .2f }, { "filter", -.4f }, { "curve", -.2f } }
        };
        return p;
    }

    StringArray choicesOf (AudioProcessorValueTreeState& s, const char* id)
    {
        if (auto* p = dynamic_cast<AudioParameterChoice*> (s.getParameter (id))) return p->choices;
        return {};
    }

    void styleCombo (ComboBox& cb)
    {
        cb.setColour (ComboBox::backgroundColourId, Colour (0xff2c0d11));
        cb.setColour (ComboBox::textColourId, c::bone);
        cb.setColour (ComboBox::outlineColourId, c::edge);
        cb.setColour (ComboBox::arrowColourId, c::red);
        cb.setColour (ComboBox::focusedOutlineColourId, c::red);
        cb.setMouseCursor (MouseCursor::PointingHandCursor);
    }
}

//==============================================================================
RaizerEditor::RaizerEditor (RaizerProcessor& p)
    : AudioProcessorEditor (&p), proc (p), wave (p),
      modeReverse (p.apvts, "reverse", "REVERSE"), modeGate (p.apvts, "gateOn", "GATE"),
      patternBox (choicesOf (p.apvts, "gatePattern")), rateBox (choicesOf (p.apvts, "gateRate")), recLenBox (choicesOf (p.apvts, "recBars")),
      steps (p),
      revMix  (p.apvts, "revMix",  "MIX"),  revSize (p.apvts, "revSize", "SIZE"), revDamp (p.apvts, "revDamp", "DAMP"),
      pitch   (p.apvts, "pitch",   "PITCH", 0.0), filter (p.apvts, "filter", "FILTER", 0.0),
      fade    (p.apvts, "fade",    "FADE IN"),    curve  (p.apvts, "curve",  "CURVA", 0.0),
      gateDuty (p.apvts, "gateDuty", "DUTY"), gateDepth (p.apvts, "gateDepth", "DEPTH"),
      gateSmooth (p.apvts, "gateSmooth", "SMOOTH"), gateAccel (p.apvts, "gateAccel", "ACCEL"),
      gain (p.apvts, "gain", "OUTPUT"),
      swell (p.apvts, "swell", "Swell"), thru (p.apvts, "thru", "Thru"), loop (p.apvts, "loop", "Loop"),
      syncHost (p.apvts, "syncHost", "Sync host"), autoStart (p.apvts, "waitSignal", "Auto-start"),
      patternAtt (p.apvts, "gatePattern", patternBox), rateAtt (p.apvts, "gateRate", rateBox), recLenAtt (p.apvts, "recBars", recLenBox)
{
    setLookAndFeel (&laf);
    setSize (960, 658);

    for (auto* comp : std::initializer_list<Component*> {
            &wave, &recPad, &playPad, &dragPad, &modeReverse, &modeGate, &presetBox, &patternBox, &rateBox, &recLenBox,
            &diceButton, &selAllBtn, &trimBtn, &undoBtn, &steps, &revMix, &revSize, &revDamp, &pitch, &filter, &fade, &curve, &gateDuty, &gateDepth,
            &gateSmooth, &gateAccel, &gain, &swell, &thru, &loop, &syncHost, &autoStart })
        addAndMakeVisible (comp);

    for (auto* cb : std::initializer_list<ComboBox*> { &presetBox, &patternBox, &rateBox, &recLenBox }) styleCombo (*cb);

    presetBox.addItem ("Preset...", 1);
    for (int i = 0; i < 4; ++i) presetBox.addItem (kPresetNames[i], i + 2);
    presetBox.setSelectedId (1, dontSendNotification);
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id >= 2) applyPreset (id - 2); };

    diceButton.setTooltip ("Patron aleatorio nuevo");
    swell.setTooltip ("La cola de la reverb se invierte y sube hacia el golpe");
    selAllBtn.setTooltip ("Vuelve a seleccionar toda la toma (tambien: doble clic en la onda)");
    trimBtn.setTooltip ("Recorta la toma a la parte seleccionada (se puede deshacer)");
    undoBtn.setTooltip ("Deshace el ultimo recorte");
    recLenBox.setTooltip ("Largo de la grabacion: manual o automatico por compases");

    selAllBtn.onClick = [this] { proc.selectAll(); say ("Seleccion: toda la toma."); };
    trimBtn.onClick   = [this]
    {
        say (proc.trimToSelection() ? "Toma recortada a la seleccion. Puedes deshacerlo."
                                    : "Primero selecciona una parte de la toma.");
    };
    undoBtn.onClick   = [this] { say (proc.undoTrim() ? "Recorte deshecho." : "No hay recorte que deshacer."); };

    diceButton.onClick = [this]
    {
        setParam ("gateSeed", (float) Random::getSystemRandom().nextInt (10000));
        setParam ("gatePattern", 7.f);
        setParam ("gateOn", 1.f);
    };

    recPad.onClick = [this]
    {
        proc.toggleRecord();
        say (proc.getRecState() == RaizerProcessor::RecState::Idle ? "Toma procesada. Mueve las perillas para cambiar el efecto."
                                                                   : "Dale Play en FL: empieza a grabar cuando entre sonido.");
    };
    playPad.onClick = [this]
    {
        if (! proc.hasClip()) { say ("Primero graba una toma con REC."); return; }
        proc.togglePlayback();
    };

    dragPad.onBeginDrag = [this] { beginFileDrag(); };
    dragPad.onContext   = [this] { showExportMenu(); };
    dragPad.onClick     = [this] { say (proc.hasClip() ? "Manten pulsado y arrastra este boton hasta el playlist de FL." : "Primero graba una toma con REC."); };

    startTimerHz (20);
    timerCallback();
}

RaizerEditor::~RaizerEditor()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

//==============================================================================
void RaizerEditor::say (const String& m) { status = m; statusUntil = Time::getMillisecondCounter() + 4500; }

void RaizerEditor::setParam (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id))
        p->setValueNotifyingHost (p->convertTo0to1 (v));
}

void RaizerEditor::applyPreset (int index)
{
    if (index < 0 || index >= (int) presets().size()) return;
    for (auto* id : kResetIds)
        if (auto* p = proc.apvts.getParameter (id))
            p->setValueNotifyingHost (p->getDefaultValue());
    for (auto& kv : presets()[(size_t) index])
        setParam (kv.id, kv.value);
    say (String ("Preset: ") + kPresetNames[index]);
}

void RaizerEditor::beginFileDrag()
{
    if (! proc.hasClip()) { say ("Primero graba una toma con REC."); return; }
    auto f = proc.exportClipToFile();
    if (! f.existsAsFile()) { say ("No pude crear el WAV en Documentos/Raizer."); return; }
    say ("Suelta " + f.getFileName() + " en el playlist.");
    DragAndDropContainer::performExternalDragDropOfFiles (StringArray { f.getFullPathName() }, false, &dragPad);
}

void RaizerEditor::showExportMenu()
{
    PopupMenu m;
    m.addItem (1, "Guardar WAV como...", proc.hasClip());
    m.addItem (2, "Abrir carpeta Documentos/Raizer");
    m.showMenuAsync (PopupMenu::Options().withTargetComponent (&dragPad), [this] (int r)
    {
        if (r == 1)
        {
            chooser = std::make_unique<FileChooser> ("Guardar riser", File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Raizer.wav"), "*.wav");
            chooser->launchAsync (FileBrowserComponent::saveMode | FileBrowserComponent::canSelectFiles | FileBrowserComponent::warnAboutOverwriting,
                                  [this] (const FileChooser& fc)
                                  {
                                      auto f = fc.getResult();
                                      if (f != File()) say (proc.saveClipTo (f.withFileExtension ("wav")) ? "WAV guardado." : "No se pudo guardar.");
                                  });
        }
        else if (r == 2)
        {
            auto d = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Raizer");
            d.createDirectory();
            d.revealToUser();
        }
    });
}

//==============================================================================
void RaizerEditor::timerCallback()
{
    using RS = RaizerProcessor::RecState;
    const auto st = proc.getRecState();
    const bool has = proc.hasClip();

    if (st == RS::Idle)       recPad.setLook ("REC", rz::Pad::Rec, c::red, Colours::white, false, false);
    else if (st == RS::Armed) recPad.setLook ("ESPERANDO", rz::Pad::Rec, c::ember, Colours::white, false, true);
    else                      recPad.setLook ("STOP", rz::Pad::Stop, c::deep, Colours::white, false, true);

    if (proc.isPlaying()) playPad.setLook ("PARAR", rz::Pad::Stop, c::bone, Colour (0xff1a0709), false, false);
    else                  playPad.setLook ("PREVIEW", rz::Pad::Play, has ? Colour (0xff4a161c) : Colour (0xff2a1013), has ? c::bone : c::mute, false, false);

    dragPad.setLook ("ARRASTRAR AL PLAYLIST", rz::Pad::Drag, c::red, c::bone, true, has);
    dragPad.setAlpha (has ? 1.f : 0.55f);

    const bool gateOn = proc.apvts.getRawParameterValue ("gateOn")->load() > 0.5f;
    for (auto* comp : std::initializer_list<Component*> { &steps, &patternBox, &rateBox, &diceButton, &gateDuty, &gateDepth, &gateSmooth, &gateAccel })
        comp->setAlpha (gateOn ? 1.f : 0.38f);

    // barra de selección: activa solo con la toma terminada y una selección parcial
    const bool idle = st == RS::Idle;
    const bool take = idle && proc.getTakeSamples() > 64;
    const bool partial = take && proc.hasPartialSelection();
    selAllBtn.setEnabled (partial);
    trimBtn.setEnabled (partial);
    undoBtn.setEnabled (idle && proc.canUndoTrim());

    recPad.repaint(); playPad.repaint(); dragPad.repaint();
    repaint (rDock);
    repaint (0, 626, getWidth(), 32);
    repaint (350, 24, 120, 32);
}

//==============================================================================
void RaizerEditor::drawPanel (Graphics& g, Rectangle<int> r, const String& title, bool active)
{
    auto f = r.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff2c0c11), f.getX(), f.getY(), Colour (0xff1a0709), f.getX(), f.getBottom(), false));
    g.fillRoundedRectangle (f, 16.f);
    g.setColour (c::edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 16.f, 1.f);

    // brillo fino en el borde superior y línea bajo el título
    g.setColour (Colours::white.withAlpha (0.05f));
    g.drawHorizontalLine (r.getY() + 1, f.getX() + 18.f, f.getRight() - 18.f);
    g.drawHorizontalLine (r.getY() + 30, f.getX() + 16.f, f.getRight() - 16.f);

    // piloto del panel: encendido cuando la sección está activa
    auto led = Rectangle<float> (f.getX() + 16.f, f.getY() + 12.f, 6.f, 6.f);
    if (active)
    {
        g.setColour (c::red.withAlpha (0.30f));
        g.fillRoundedRectangle (led.expanded (3.f), 3.f);
    }
    g.setColour (active ? c::red : c::edge);
    g.fillRect (led);

    g.setColour (c::mute);
    g.setFont (rz::ui (10.f).withExtraKerningFactor (0.3f));
    g.drawText (title, f.withTrimmedLeft (30.f).withHeight (24.f).translated (0.f, 3.f), Justification::centredLeft, false);
}

void RaizerEditor::drawDock (Graphics& g)
{
    auto f = rDock.toFloat();
    g.setColour (Colour (0xff150608));
    g.fillRoundedRectangle (f, 15.f);
    g.setColour (c::edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 15.f, 1.f);

    const int len = proc.getTakeSamples();                  // 0 mientras se graba
    const bool take = len > 64;
    const bool recording = proc.getRecState() != RaizerProcessor::RecState::Idle;
    const int tx = rDock.getX() + 398;
    auto textR = Rectangle<int> (tx, rDock.getY(), recLenBox.getX() - 12 - tx, rDock.getHeight());

    g.setFont (rz::mono (11.f));
    if (take && proc.hasPartialSelection())
    {
        const double sr = jmax (1.0, proc.getSampleRate());
        const double a = (double) proc.getSelStart() * (double) len / sr;
        const double b = (double) proc.getSelEnd() * (double) len / sr;
        const int pct = roundToInt ((proc.getSelEnd() - proc.getSelStart()) * 100.f);

        const String dot = String::fromUTF8 ("\xC2\xB7");
        g.setColour (c::bone);
        g.drawText (String::fromUTF8 ("SELECCI\xC3\x93N  ") + String (a, 2) + " - " + String (b, 2) + " s  " + dot + "  "
                        + String (b - a, 2) + " s  " + dot + "  " + String (pct) + " % DE LA TOMA",
                    textR, Justification::centredLeft, false);
    }
    else
    {
        g.setColour (c::mute);
        g.drawText (recording ? String ("GRABANDO... AL PARAR PODRAS SELECCIONAR")
                              : take ? String ("ARRASTRA SOBRE LA TOMA PARA ELEGIR LA PARTE CON EFECTO")
                                     : String ("GRABA UNA TOMA PARA SELECCIONAR Y RECORTAR"),
                    textR, Justification::centredLeft, false);
    }
}

void RaizerEditor::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setGradientFill (ColourGradient (c::bg1, 0.f, 0.f, c::bg0, 0.f, b.getBottom(), false));
    g.fillAll();
    g.setGradientFill (ColourGradient (c::red.withAlpha (0.28f), 60.f, -20.f, Colours::transparentBlack, 520.f, 260.f, true));
    g.fillRect (b);

    // ----- marca -----
    auto glyph = Rectangle<float> (24.f, 20.f, 40.f, 40.f);
    g.setColour (c::red.withAlpha (0.30f));
    g.fillRoundedRectangle (glyph.expanded (4.f), 14.f);
    g.setColour (Colour (0xff0b0405));
    g.fillRoundedRectangle (glyph, 11.f);
    Path st;
    st.startNewSubPath (glyph.getX() + 7.f, glyph.getBottom() - 8.f);
    st.lineTo (glyph.getX() + 16.f, glyph.getBottom() - 8.f);
    st.lineTo (glyph.getX() + 16.f, glyph.getBottom() - 17.f);
    st.lineTo (glyph.getX() + 25.f, glyph.getBottom() - 17.f);
    st.lineTo (glyph.getX() + 25.f, glyph.getBottom() - 26.f);
    st.lineTo (glyph.getX() + 34.f, glyph.getBottom() - 32.f);
    g.setColour (c::red);
    g.strokePath (st, PathStrokeType (4.f, PathStrokeType::mitered, PathStrokeType::butt));

    {
        Graphics::ScopedSaveState ss (g);
        const float y0 = 58.f;
        g.addTransform (AffineTransform::translation (0.f, -y0).followedBy (AffineTransform::shear (-0.2f, 0.f)).followedBy (AffineTransform::translation (0.f, y0)));
        g.setColour (c::bone);
        g.setFont (rz::display (46.f).withExtraKerningFactor (0.03f));
        g.drawText ("RAIZER", Rectangle<float> (76.f, 14.f, 190.f, 52.f), Justification::centredLeft, false);
    }

    auto badge = Rectangle<float> (250.f, 28.f, 96.f, 24.f);
    g.setColour (c::red);
    g.fillRoundedRectangle (badge, 12.f);
    g.setColour (Colour (0xff160506));
    g.setFont (rz::mono (12.5f));
    g.drawText ("bvrco.flp", badge, Justification::centred, false);

    auto chip = Rectangle<float> (358.f, 28.f, 100.f, 24.f);
    g.setColour (Colour (0xff2c0d11));
    g.fillRoundedRectangle (chip, 12.f);
    g.setColour (c::bone);
    g.setFont (rz::mono (11.5f));
    g.drawText (String (roundToInt (proc.getHostBpm())) + " BPM  4/4", chip, Justification::centred, false);

    // escala "riser": marcas que crecen hacia la derecha
    const int ticks = 76;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = (float) i / (float) (ticks - 1);
        const float x = 24.f + t * 910.f;
        g.setColour (c::deep.interpolatedWith (c::red, t).withAlpha (0.25f + 0.75f * t));
        g.fillRect (x, 74.f - (2.f + 5.f * t), 1.5f, 2.f + 5.f * t);
    }

    // ----- barra de selección y paneles -----
    drawDock (g);

    const bool gateOn = proc.apvts.getRawParameterValue ("gateOn")->load() > 0.5f;
    drawPanel (g, rReverb, "REVERB");
    drawPanel (g, rRiser,  "RISER");
    drawPanel (g, rGate,   "GATE / TROCEADO", gateOn);
    drawPanel (g, rOutput, "OUTPUT");

    // separadores internos
    g.setColour (Colours::white.withAlpha (0.06f));
    g.drawVerticalLine (rReverb.getX() + 304, (float) rReverb.getY() + 44.f, (float) rReverb.getBottom() - 18.f);
    g.drawVerticalLine (rGate.getX() + 332,   (float) rGate.getY() + 44.f,   (float) rGate.getBottom() - 18.f);

    // ----- pie -----
    g.setFont (rz::mono (11.f));
    if (Time::getMillisecondCounter() < statusUntil)
    {
        g.setColour (c::bone);
        g.drawText (status, 24, 632, 680, 18, Justification::centredLeft, false);
    }
    else
    {
        g.setColour (c::mute);
        g.drawText (proc.getTakeSamples() > 64
                        ? String ("Elige la parte de la toma que quieres, ajusta el efecto y arrastra el resultado al playlist.")
                        : String ("Pon Raizer en un canal del mixer, pulsa REC y dale Play. Luego arrastra el resultado."),
                    24, 632, 700, 18, Justification::centredLeft, false);
    }
    g.setColour (c::red);
    g.drawText ("RAIZER  /  bvrco.flp", Rectangle<int> (736, 632, 200, 18), Justification::centredRight, false);
}

//==============================================================================
void RaizerEditor::resized()
{
    // ---- escenario: pads a la izquierda, onda a la derecha ----
    recPad.setBounds  (24, 80, 180, 64);
    playPad.setBounds (24, 156, 180, 64);
    dragPad.setBounds (24, 232, 180, 64);
    wave.setBounds (216, 80, 720, 216);

    // ---- barra de selección / recorte ----
    rDock = { 24, 304, 912, 30 };
    selAllBtn.setBounds (rDock.getX() + 6,   rDock.getY() + 2, 148, 26);
    trimBtn.setBounds   (rDock.getX() + 162, rDock.getY() + 2, 104, 26);
    undoBtn.setBounds   (rDock.getX() + 274, rDock.getY() + 2, 104, 26);
    recLenBox.setBounds (rDock.getRight() - 6 - 148, rDock.getY() + 2, 148, 26);

    // ---- cabecera ----
    presetBox.setBounds   (536, 24, 160, 32);
    modeReverse.setBounds (708, 18, 112, 44);
    modeGate.setBounds    (824, 18, 112, 44);

    // ---- paneles ----
    rReverb = { 24,  346, 450, 128 };
    rRiser  = { 486, 346, 450, 128 };
    rGate   = { 24,  484, 600, 140 };
    rOutput = { 636, 484, 300, 140 };

    // Reverb
    revMix.setBounds  (rReverb.getX() + 20,  rReverb.getY() + 32, 88, 92);
    revSize.setBounds (rReverb.getX() + 116, rReverb.getY() + 32, 88, 92);
    revDamp.setBounds (rReverb.getX() + 212, rReverb.getY() + 32, 88, 92);
    swell.setBounds   (rReverb.getX() + 322, rReverb.getY() + 58, 110, 24);

    // Riser
    pitch.setBounds  (rRiser.getX() + 20,  rRiser.getY() + 32, 92, 92);
    filter.setBounds (rRiser.getX() + 118, rRiser.getY() + 32, 92, 92);
    fade.setBounds   (rRiser.getX() + 216, rRiser.getY() + 32, 92, 92);
    curve.setBounds  (rRiser.getX() + 314, rRiser.getY() + 32, 92, 92);

    // Gate
    steps.setBounds      (rGate.getX() + 20,  rGate.getY() + 44, 300, 32);
    patternBox.setBounds (rGate.getX() + 20,  rGate.getY() + 94, 140, 28);
    rateBox.setBounds    (rGate.getX() + 168, rGate.getY() + 94, 88, 28);
    diceButton.setBounds (rGate.getX() + 264, rGate.getY() + 94, 56, 28);
    gateDuty.setBounds   (rGate.getX() + 344, rGate.getY() + 36, 62, 98);
    gateDepth.setBounds  (rGate.getX() + 406, rGate.getY() + 36, 62, 98);
    gateSmooth.setBounds (rGate.getX() + 468, rGate.getY() + 36, 62, 98);
    gateAccel.setBounds  (rGate.getX() + 530, rGate.getY() + 36, 62, 98);

    // Output
    thru.setBounds      (rOutput.getX() + 20, rOutput.getY() + 38,  130, 22);
    loop.setBounds      (rOutput.getX() + 20, rOutput.getY() + 62,  130, 22);
    syncHost.setBounds  (rOutput.getX() + 20, rOutput.getY() + 86,  130, 22);
    autoStart.setBounds (rOutput.getX() + 20, rOutput.getY() + 110, 130, 22);
    gain.setBounds      (rOutput.getX() + 168, rOutput.getY() + 34, 112, 102);
}
