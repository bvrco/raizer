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
      swell (p.apvts, "swell", "Swell invertido"), thru (p.apvts, "thru", "Thru"), loop (p.apvts, "loop", "Loop"),
      syncHost (p.apvts, "syncHost", "Sync host"), autoStart (p.apvts, "waitSignal", "Auto-start"),
      patternAtt (p.apvts, "gatePattern", patternBox), rateAtt (p.apvts, "gateRate", rateBox), recLenAtt (p.apvts, "recBars", recLenBox)
{
    setSize (900, 600);

    for (auto* comp : std::initializer_list<Component*> {
            &wave, &recPad, &playPad, &dragPad, &modeReverse, &modeGate, &presetBox, &patternBox, &rateBox, &recLenBox,
            &diceButton, &steps, &revMix, &revSize, &revDamp, &pitch, &filter, &fade, &curve, &gateDuty, &gateDepth,
            &gateSmooth, &gateAccel, &gain, &swell, &thru, &loop, &syncHost, &autoStart })
        addAndMakeVisible (comp);

    for (auto* cb : std::initializer_list<ComboBox*> { &presetBox, &patternBox, &rateBox, &recLenBox }) styleCombo (*cb);

    presetBox.addItem ("Preset...", 1);
    for (int i = 0; i < 4; ++i) presetBox.addItem (kPresetNames[i], i + 2);
    presetBox.setSelectedId (1, dontSendNotification);
    presetBox.onChange = [this] { const int id = presetBox.getSelectedId(); if (id >= 2) applyPreset (id - 2); };

    diceButton.setTooltip ("Patron aleatorio nuevo");
    diceButton.setColour (TextButton::buttonColourId, Colour (0xff2c0d11));
    diceButton.setColour (TextButton::textColourOffId, c::red);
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

RaizerEditor::~RaizerEditor() { stopTimer(); }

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

    recPad.repaint(); playPad.repaint(); dragPad.repaint();
    repaint (0, 572, getWidth(), 28);
    repaint (24, 8, 440, 68);
}

//==============================================================================
void RaizerEditor::drawPanel (Graphics& g, Rectangle<int> r, const String& title)
{
    auto f = r.toFloat();
    g.setGradientFill (ColourGradient (Colour (0xff2c0c11), f.getX(), f.getY(), Colour (0xff1a0709), f.getX(), f.getBottom(), false));
    g.fillRoundedRectangle (f, 16.f);
    g.setColour (c::edge);
    g.drawRoundedRectangle (f.reduced (0.5f), 16.f, 1.f);

    g.setColour (c::red);
    g.fillRect (f.getX() + 16.f, f.getY() + 12.f, 6.f, 6.f);
    g.setColour (c::mute);
    g.setFont (rz::ui (10.f).withExtraKerningFactor (0.3f));
    g.drawText (title, f.withTrimmedLeft (30.f).withHeight (24.f).translated (0.f, 3.f), Justification::centredLeft, false);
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
    const int ticks = 72;
    for (int i = 0; i < ticks; ++i)
    {
        const float t = (float) i / (float) (ticks - 1);
        const float x = 24.f + t * 852.f;
        g.setColour (c::deep.interpolatedWith (c::red, t).withAlpha (0.25f + 0.75f * t));
        g.fillRect (x, 80.f - (2.f + 5.f * t), 1.5f, 2.f + 5.f * t);
    }

    drawPanel (g, rReverb, "REVERB");
    drawPanel (g, rRiser,  "RISER");
    drawPanel (g, rGate,   "GATE / TROCEADO");
    drawPanel (g, rOutput, "OUTPUT");

    // pie
    g.setFont (rz::mono (11.f));
    if (Time::getMillisecondCounter() < statusUntil)
    {
        g.setColour (c::bone);
        g.drawText (status, 24, 576, 640, 18, Justification::centredLeft, false);
    }
    else
    {
        g.setColour (c::mute);
        g.drawText ("Pon Raizer en un canal del mixer, pulsa REC y dale Play. Luego arrastra el resultado.", 24, 576, 640, 18, Justification::centredLeft, false);
    }
    g.setColour (c::red);
    g.drawText ("RAIZER  /  bvrco.flp", Rectangle<int> (676, 576, 200, 18), Justification::centredRight, false);
}

//==============================================================================
void RaizerEditor::resized()
{
    recPad.setBounds  (24, 88, 176, 60);
    playPad.setBounds (24, 156, 176, 60);
    dragPad.setBounds (24, 224, 176, 62);
    wave.setBounds (212, 88, 664, 198);

    presetBox.setBounds (476, 24, 160, 32);
    modeReverse.setBounds (648, 18, 112, 44);
    modeGate.setBounds (764, 18, 112, 44);

    rReverb = { 24, 298, 420, 126 };
    rRiser  = { 456, 298, 420, 126 };
    rGate   = { 24, 436, 560, 134 };
    rOutput = { 596, 436, 280, 134 };

    // Reverb
    revMix.setBounds  (rReverb.getX() + 14,  rReverb.getY() + 28, 82, 94);
    revSize.setBounds (rReverb.getX() + 100, rReverb.getY() + 28, 82, 94);
    revDamp.setBounds (rReverb.getX() + 186, rReverb.getY() + 28, 82, 94);
    swell.setBounds   (rReverb.getX() + 284, rReverb.getY() + 52, 128, 24);

    // Riser
    pitch.setBounds  (rRiser.getX() + 14,  rRiser.getY() + 28, 88, 94);
    filter.setBounds (rRiser.getX() + 108, rRiser.getY() + 28, 88, 94);
    fade.setBounds   (rRiser.getX() + 202, rRiser.getY() + 28, 88, 94);
    curve.setBounds  (rRiser.getX() + 296, rRiser.getY() + 28, 88, 94);

    // Gate
    steps.setBounds       (rGate.getX() + 16,  rGate.getY() + 36, 300, 30);
    patternBox.setBounds  (rGate.getX() + 16,  rGate.getY() + 84, 130, 28);
    rateBox.setBounds     (rGate.getX() + 154, rGate.getY() + 84, 84, 28);
    diceButton.setBounds  (rGate.getX() + 246, rGate.getY() + 84, 40, 28);
    gateDuty.setBounds    (rGate.getX() + 326, rGate.getY() + 34, 58, 94);
    gateDepth.setBounds   (rGate.getX() + 388, rGate.getY() + 34, 58, 94);
    gateSmooth.setBounds  (rGate.getX() + 450, rGate.getY() + 34, 58, 94);
    gateAccel.setBounds   (rGate.getX() + 512, rGate.getY() + 34, 44, 94);

    // Output
    thru.setBounds      (rOutput.getX() + 16, rOutput.getY() + 30, 130, 22);
    loop.setBounds      (rOutput.getX() + 16, rOutput.getY() + 54, 130, 22);
    syncHost.setBounds  (rOutput.getX() + 16, rOutput.getY() + 78, 130, 22);
    autoStart.setBounds (rOutput.getX() + 16, rOutput.getY() + 102, 130, 22);
    recLenBox.setBounds (rOutput.getX() + 150, rOutput.getY() + 32, 116, 26);
    gain.setBounds      (rOutput.getX() + 168, rOutput.getY() + 60, 90, 70);
}
