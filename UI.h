#pragma once

#include <juce_gui_basics/juce_gui_basics.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include <functional>
#include <optional>
#include <vector>
#include "PluginProcessor.h"

// Componentes visuales de Raizer (by bvrco.flp). Todo se dibuja en código: sin imágenes ni fuentes externas.
namespace rz
{
    namespace col
    {
        inline const juce::Colour bg0   { 0xff070203 };
        inline const juce::Colour bg1   { 0xff1a0709 };
        inline const juce::Colour panel { 0xff240a0e };
        inline const juce::Colour edge  { 0xff4a161c };
        inline const juce::Colour red   { 0xffff2a2a };
        inline const juce::Colour ember { 0xffff5a36 };
        inline const juce::Colour deep  { 0xffa80f18 };
        inline const juce::Colour bone  { 0xfff6e7e1 };
        inline const juce::Colour mute  { 0xff9c7b79 };
        inline const juce::Colour track { 0xff3a1217 };
    }

    inline juce::Font display (float h) { return juce::Font ("Impact", h, juce::Font::plain); }
    inline juce::Font ui (float h)      { return juce::Font ("Segoe UI", h, juce::Font::bold); }
    inline juce::Font mono (float h)    { return juce::Font ("Consolas", h, juce::Font::bold); }

    // ComboBox que ya trae sus opciones (los attachments las necesitan antes de enlazarse)
    class Choice : public juce::ComboBox
    {
    public:
        explicit Choice (const juce::StringArray& items) { addItemList (items, 1); }
    };

    //==========================================================================
    // Perilla rotatoria con arco rojo luminoso, nombre y valor debajo.
    class Knob : public juce::Slider
    {
    public:
        Knob (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& label,
              std::optional<double> centreValue = std::nullopt)
            : juce::Slider (juce::Slider::RotaryVerticalDrag, juce::Slider::NoTextBox),
              name (label), centre (centreValue), attachment (state, paramId, *this)
        {
            setMouseDragSensitivity (220);
            setScrollWheelEnabled (true);
        }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();
            auto textArea = b.removeFromBottom (28.f);
            const float d = jmin (b.getWidth(), b.getHeight());
            auto k = b.withSizeKeepingCentre (d, d).reduced (1.f);
            const float cx = k.getCentreX(), cy = k.getCentreY(), R = k.getWidth() * 0.5f;

            const float a0 = -2.3561945f, a1 = 2.3561945f;
            const float prop = (float) valueToProportionOfLength (getValue());
            const float ang  = a0 + prop * (a1 - a0);
            const float from = centre.has_value() ? a0 + (float) valueToProportionOfLength (*centre) * (a1 - a0) : a0;
            const bool hot = isMouseOverOrDragging();

            Path trackPath;
            trackPath.addCentredArc (cx, cy, R - 3.f, R - 3.f, 0.f, a0, a1, true);
            g.setColour (col::track);
            g.strokePath (trackPath, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));

            if (std::abs (ang - from) > 0.01f)
            {
                Path v;
                v.addCentredArc (cx, cy, R - 3.f, R - 3.f, 0.f, jmin (ang, from), jmax (ang, from), true);
                g.setColour (col::red.withAlpha (0.28f));
                g.strokePath (v, PathStrokeType (9.f, PathStrokeType::curved, PathStrokeType::rounded));
                g.setColour (hot ? col::ember : col::red);
                g.strokePath (v, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
            }

            const float r = R * 0.66f;
            ColourGradient body (Colour (0xff4d3c3f), cx - r * 0.4f, cy - r * 0.6f,
                                 Colour (0xff0a0607), cx + r * 0.6f, cy + r * 0.9f, false);
            g.setGradientFill (body);
            g.fillEllipse (cx - r, cy - r, r * 2.f, r * 2.f);
            g.setColour (Colours::white.withAlpha (hot ? 0.22f : 0.10f));
            g.drawEllipse (cx - r, cy - r, r * 2.f, r * 2.f, 1.f);

            const float sx = std::sin (ang), sy = -std::cos (ang);
            g.setColour (col::bone);
            g.drawLine (cx + sx * r * 0.30f, cy + sy * r * 0.30f, cx + sx * r * 0.84f, cy + sy * r * 0.84f, 2.6f);
            g.setColour (col::red);
            g.fillEllipse (cx + sx * r * 0.84f - 2.2f, cy + sy * r * 0.84f - 2.2f, 4.4f, 4.4f);

            g.setColour (col::mute);
            g.setFont (ui (9.5f).withExtraKerningFactor (0.12f));
            g.drawText (name, textArea.removeFromTop (13.f), Justification::centred, false);
            g.setColour (hot ? Colours::white : col::bone);
            g.setFont (mono (11.5f));
            g.drawText (getTextFromValue (getValue()), textArea, Justification::centred, false);
        }

    private:
        juce::String name;
        std::optional<double> centre;
        juce::AudioProcessorValueTreeState::SliderAttachment attachment;
    };

    //==========================================================================
    class Switch : public juce::ToggleButton
    {
    public:
        Switch (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text)
            : juce::ToggleButton (text), attachment (state, paramId, *this)
        {
            setClickingTogglesState (true);
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();
            auto track = b.removeFromLeft (36.f).withSizeKeepingCentre (36.f, 18.f);
            const bool on = getToggleState();

            g.setColour (on ? col::deep : Colour (0xff2b1114));
            g.fillRoundedRectangle (track, 9.f);
            g.setColour (on ? col::red.withAlpha (0.6f) : col::edge);
            g.drawRoundedRectangle (track.reduced (0.5f), 9.f, 1.f);
            const float kx = on ? track.getRight() - 16.f : track.getX() + 2.f;
            g.setColour (on ? col::bone : Colour (0xff8b6a6c));
            g.fillEllipse (kx, track.getY() + 2.f, 14.f, 14.f);

            g.setColour (over ? Colours::white : col::bone);
            g.setFont (ui (11.f).withExtraKerningFactor (0.1f));
            g.drawText (getButtonText().toUpperCase(), b.withTrimmedLeft (8.f), Justification::centredLeft, false);
        }

    private:
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    class ModeButton : public juce::ToggleButton
    {
    public:
        ModeButton (juce::AudioProcessorValueTreeState& state, const juce::String& paramId, const juce::String& text)
            : juce::ToggleButton (text), attachment (state, paramId, *this)
        {
            setClickingTogglesState (true);
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void paintButton (juce::Graphics& g, bool over, bool) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (3.f);
            const bool on = getToggleState();
            if (on)
            {
                g.setColour (col::red.withAlpha (0.30f));
                g.fillRoundedRectangle (b.expanded (3.f), 13.f);
                g.setGradientFill (ColourGradient (col::ember, b.getX(), b.getY(), col::deep, b.getX(), b.getBottom(), false));
                g.fillRoundedRectangle (b, 10.f);
            }
            else
            {
                g.setColour (over ? Colour (0xff2c0d11) : Colour (0xff1c080b));
                g.fillRoundedRectangle (b, 10.f);
                g.setColour (col::edge);
                g.drawRoundedRectangle (b.reduced (0.5f), 10.f, 1.f);
            }
            g.setColour (on ? Colours::white : col::mute);
            g.setFont (ui (12.f).withExtraKerningFactor (0.22f));
            g.drawText (getButtonText(), b, Justification::centred, false);
        }

    private:
        juce::AudioProcessorValueTreeState::ButtonAttachment attachment;
    };

    //==========================================================================
    // Botón grande de acción (REC / PREVIEW / ARRASTRAR)
    class Pad : public juce::Button
    {
    public:
        enum Icon { Rec, Play, Stop, Drag };

        explicit Pad (const juce::String& n) : juce::Button (n) { setMouseCursor (juce::MouseCursor::PointingHandCursor); }

        void setLook (const juce::String& t, Icon i, juce::Colour f, juce::Colour fg, bool outlined, bool pulsing)
        {
            text = t; icon = i; fill = f; fgCol = fg; outline = outlined; pulse = pulsing;
        }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (3.f);
            const float beat = pulse ? 0.5f + 0.5f * std::sin ((float) Time::getMillisecondCounter() * 0.006f) : 0.f;

            if (outline)
            {
                g.setColour (col::red.withAlpha (0.06f + 0.16f * beat + (over ? 0.08f : 0.f)));
                g.fillRoundedRectangle (b, 15.f);
                g.setColour (col::red.withAlpha (0.55f + 0.45f * beat));
                g.drawRoundedRectangle (b.reduced (0.75f), 15.f, 1.5f);
            }
            else
            {
                if (pulse) { g.setColour (fill.withAlpha (0.25f * beat)); g.fillRoundedRectangle (b.expanded (3.f), 18.f); }
                auto c = fill.brighter (over ? 0.12f : 0.f);
                g.setGradientFill (ColourGradient (c.brighter (0.18f), b.getX(), b.getY(), c.darker (0.28f), b.getX(), b.getBottom(), false));
                g.fillRoundedRectangle (b.translated (0.f, down ? 1.f : 0.f), 15.f);
                g.setColour (Colours::white.withAlpha (0.12f));
                g.drawRoundedRectangle (b.reduced (0.5f), 15.f, 1.f);
            }

            const float cy = b.getCentreY();
            const float ix = b.getX() + 26.f;
            g.setColour (outline ? col::red : fgCol);
            switch (icon)
            {
                case Rec:  g.fillEllipse (ix - 8.f, cy - 8.f, 16.f, 16.f); break;
                case Stop: g.fillRoundedRectangle (ix - 7.f, cy - 7.f, 14.f, 14.f, 2.f); break;
                case Play: { Path p; p.addTriangle (ix - 6.f, cy - 9.f, ix - 6.f, cy + 9.f, ix + 9.f, cy); g.fillPath (p); break; }
                case Drag: { Path p; p.startNewSubPath (ix, cy - 9.f); p.lineTo (ix, cy + 4.f);
                             p.startNewSubPath (ix - 7.f, cy - 2.f); p.lineTo (ix, cy + 6.f); p.lineTo (ix + 7.f, cy - 2.f);
                             p.startNewSubPath (ix - 9.f, cy + 10.f); p.lineTo (ix + 9.f, cy + 10.f);
                             g.strokePath (p, PathStrokeType (2.4f, PathStrokeType::curved, PathStrokeType::rounded)); break; }
            }

            g.setColour (outline ? col::bone : fgCol);
            g.setFont (ui (outline ? 12.f : 15.f).withExtraKerningFactor (0.16f));
            g.drawText (text, b.withTrimmedLeft (46.f).withTrimmedRight (8.f), Justification::centred, false);
        }

    private:
        juce::String text;
        Icon icon = Rec;
        juce::Colour fill { col::red }, fgCol { juce::Colours::white };
        bool outline = false, pulse = false;
    };

    // Pad que arranca un arrastre de archivo hacia el DAW (el playlist de FL Studio)
    class DragPad : public Pad
    {
    public:
        explicit DragPad (const juce::String& n) : Pad (n) {}
        std::function<void()> onBeginDrag;
        std::function<void()> onContext;

        void mouseDown (const juce::MouseEvent& e) override
        {
            dragged = false;
            if (e.mods.isPopupMenu()) { if (onContext) onContext(); return; }
            Pad::mouseDown (e);
        }
        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (e.mods.isPopupMenu()) return;
            Pad::mouseDrag (e);
            if (! dragged && e.getDistanceFromDragStart() > 6)
            {
                dragged = true;
                if (onBeginDrag) onBeginDrag();
            }
        }
        void mouseUp (const juce::MouseEvent& e) override
        {
            if (dragged || e.mods.isPopupMenu()) { dragged = false; setState (buttonNormal); return; }
            Pad::mouseUp (e);
        }

    private:
        bool dragged = false;
    };

    //==========================================================================
    // Botón pequeño de herramientas (barra de selección, RND, borrar toma)
    class ToolButton : public juce::Button
    {
    public:
        enum Kind { Normal, Accent };

        explicit ToolButton (const juce::String& text, Kind k = Normal) : juce::Button (text), kind (k)
        {
            setMouseCursor (juce::MouseCursor::PointingHandCursor);
        }

        void paintButton (juce::Graphics& g, bool over, bool down) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat().reduced (1.f);
            const bool en = isEnabled();
            const bool acc = kind == Accent;
            const float a = en ? 1.f : 0.38f;
            const float rad = b.getHeight() * 0.5f;

            Colour fill = acc ? col::deep : Colour (0xff2c0d11);
            if (en && over) fill = fill.brighter (0.15f);
            if (en && down) fill = fill.darker (0.20f);

            g.setColour (fill.withMultipliedAlpha (a));
            g.fillRoundedRectangle (b, rad);
            g.setColour ((acc ? col::red : col::edge).withMultipliedAlpha (a));
            g.drawRoundedRectangle (b.reduced (0.5f), rad, 1.f);

            g.setColour ((en && over ? Colours::white : col::bone).withMultipliedAlpha (a));
            g.setFont (ui (10.5f).withExtraKerningFactor (0.14f));
            g.drawText (getButtonText(), b, Justification::centred, false);
        }

    private:
        Kind kind;
    };

    //==========================================================================
    // Estilo de ComboBox, menús desplegables y tooltips con la paleta de Raizer
    class LookAndFeel : public juce::LookAndFeel_V4
    {
    public:
        LookAndFeel()
        {
            setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff1a0709));
            setColour (juce::PopupMenu::textColourId, col::bone);
            setColour (juce::PopupMenu::headerTextColourId, col::mute);
            setColour (juce::PopupMenu::highlightedBackgroundColourId, col::deep);
            setColour (juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
            setColour (juce::ComboBox::textColourId, col::bone);
            setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (0xff1a0709));
            setColour (juce::TooltipWindow::textColourId, col::bone);
            setColour (juce::TooltipWindow::outlineColourId, col::edge);
        }

        juce::Font getComboBoxFont (juce::ComboBox&) override { return ui (12.f); }
        juce::Font getPopupMenuFont() override { return ui (12.f); }

        void drawComboBox (juce::Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& box) override
        {
            using namespace juce;
            auto b = Rectangle<float> (0.f, 0.f, (float) w, (float) h).reduced (0.5f);
            g.setColour (Colour (0xff2c0d11));
            g.fillRoundedRectangle (b, 10.f);
            g.setColour (box.hasKeyboardFocus (true) ? col::red : col::edge);
            g.drawRoundedRectangle (b, 10.f, 1.f);

            const float cx = (float) w - 16.f, cy = (float) h * 0.5f;
            Path p;
            p.startNewSubPath (cx - 4.f, cy - 2.f);
            p.lineTo (cx, cy + 2.5f);
            p.lineTo (cx + 4.f, cy - 2.f);
            g.setColour (col::red);
            g.strokePath (p, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        }

        void positionComboBoxText (juce::ComboBox& box, juce::Label& label) override
        {
            label.setBounds (10, 1, box.getWidth() - 30, box.getHeight() - 2);
            label.setFont (getComboBoxFont (box));
        }
    };

    //==========================================================================
    // Pantalla de onda en dos carriles:
    //   - TOMA: lo grabado (crudo), con la selección arrastrable (manijas, mover, nueva)
    //   - RESULTADO: la parte seleccionada ya procesada, con el cabezal de reproducción
    class WaveDisplay : public juce::Component, private juce::Timer
    {
    public:
        explicit WaveDisplay (RaizerProcessor& p) : proc (p)
        {
            clear.setTooltip ("Borrar toma");
            clear.onClick = [this] { proc.clearAll(); };
            addChildComponent (clear);
            startTimerHz (30);
        }

        void resized() override { clear.setBounds (getWidth() - 46, 8, 30, 24); }

        //----------------------------------------------------------------------
        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();
            const auto geo = layout();

            g.setGradientFill (ColourGradient (Colour (0xff1a080a), b.getX(), b.getY(), Colour (0xff060203), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 18.f);

            Path rr; rr.addRoundedRectangle (b, 18.f);
            g.saveState();
            g.reduceClipRegion (rr);

            // rampa roja ascendente (la idea del riser)
            g.setGradientFill (ColourGradient (Colour (0x00ff2a2a), b.getX(), b.getBottom(), col::red.withAlpha (0.20f), b.getRight(), b.getY(), false));
            g.fillRect (b);
            g.setColour (Colours::white.withAlpha (0.035f));
            for (int i = 1; i < 16; ++i) g.drawVerticalLine ((int) (b.getX() + b.getWidth() * (float) i / 16.f), b.getY(), b.getBottom());

            const auto st = proc.getRecState();
            const bool live = st != RaizerProcessor::RecState::Idle;
            const int takeLen = proc.getTakeSamples();
            const bool hasTake = ! live && takeLen > 64;
            auto clip = proc.getClip();
            const bool hasClip = clip != nullptr && ! clip->peaks.empty();
            const double sr = jmax (1.0, proc.getSampleRate());
            const int recorded = proc.getRecordedSamples();

            juce::String chip;
            if (live)         chip = st == RaizerProcessor::RecState::Armed ? juce::String::fromUTF8 ("ARMADO \xC2\xB7 ESPERANDO SE\xC3\x91" "AL")
                                                                            : "REC  " + juce::String ((double) recorded / sr, 1) + " s";
            else if (hasTake) chip = "TOMA " + juce::String ((double) takeLen / sr, 1) + " s";
            else if (hasClip) chip = "RESULTADO";
            else              chip = "SIN TOMA";

            auto laneBg = [&] (Rectangle<float> r)
            {
                g.setColour (Colour (0xff050102).withAlpha (0.55f));
                g.fillRoundedRectangle (r, 10.f);
                g.setColour (Colours::white.withAlpha (0.05f));
                g.drawRoundedRectangle (r.reduced (0.5f), 10.f, 1.f);
                g.setColour (Colours::white.withAlpha (0.06f));
                g.drawHorizontalLine ((int) r.getCentreY(), r.getX() + 8.f, r.getRight() - 8.f);
            };
            auto laneLabel = [&] (Rectangle<float> r, const juce::String& t)
            {
                g.setColour (col::mute);
                g.setFont (mono (9.f).withExtraKerningFactor (0.12f));
                g.drawText (t, r.withTrimmedLeft (10.f).withHeight (14.f).translated (0.f, 3.f), Justification::centredLeft, false);
            };
            auto centred = [&] (Rectangle<float> r, const juce::String& t)
            {
                g.setColour (col::mute);
                g.setFont (mono (10.5f));
                g.drawText (t, r, Justification::centred, false);
            };

            if (! live && ! hasTake && ! hasClip)
            {
                // estado vacío
                const float pulse = 0.5f + 0.5f * std::sin ((float) Time::getMillisecondCounter() * 0.004f);
                g.setColour (col::red.withAlpha (0.25f + 0.5f * pulse));
                g.drawEllipse (b.getCentreX() - 26.f, b.getCentreY() - 30.f, 52.f, 52.f, 4.f);
                g.setColour (col::red);
                g.fillEllipse (b.getCentreX() - 9.f, b.getCentreY() - 13.f, 18.f, 18.f);
                g.setColour (col::mute);
                g.setFont (mono (11.f));
                g.drawText ("PULSA REC Y DALE PLAY EN TU DAW", b.withTop (b.getCentreY() + 32.f).withHeight (20.f), Justification::centred, false);
            }
            else
            {
                laneBg (geo.takeLane);
                laneBg (geo.resLane);
                laneLabel (geo.takeLane, "TOMA");
                laneLabel (geo.resLane, "RESULTADO");

                const int n = jmax (8, (int) (geo.takeLane.getWidth() / 4.f));

                // ---------------- carril TOMA ----------------
                if (live)
                {
                    std::vector<float> pk;
                    RaizerProcessor::computePeaks (proc.getRecordBuffer(), recorded, n, pk);
                    drawBars (g, geo.takeLane, columnsFromPeaks (pk, n), [] (int, float) { return col::ember; });
                    centred (geo.resLane, juce::String::fromUTF8 ("SE GENERA AL PARAR LA GRABACI\xC3\x93N"));
                }
                else if (hasTake)
                {
                    ensureRawPeaks (n, takeLen);
                    auto amps = columnsFromPeaks (rawPk, n);
                    normalise (amps);

                    const float sa = proc.getSelStart(), sb = proc.getSelEnd();
                    drawBars (g, geo.takeLane, amps, [sa, sb] (int, float t)
                    {
                        const bool inside = t >= sa - 0.0001f && t <= sb;
                        return inside ? col::red.interpolatedWith (col::ember, t) : Colour (0xff755155).withAlpha (0.55f);
                    });

                    drawSelection (g, geo, sa, sb);
                    drawRuler (g, geo, (double) takeLen / sr);
                }
                else
                {
                    centred (geo.takeLane, "SIN TOMA CRUDA (SOLO RESULTADO)");
                }

                // ---------------- carril RESULTADO ----------------
                if (! live)
                {
                    if (hasClip)
                    {
                        auto amps = columnsFromPeaks (clip->peaks, n);
                        normalise (amps);
                        const float progress = proc.getPlayProgress();
                        drawBars (g, geo.resLane, amps, [progress] (int, float t)
                        {
                            return t <= progress ? col::red.interpolatedWith (col::ember, t) : Colour (0xff755155);
                        });
                        if (proc.isPlaying())
                        {
                            const float px = geo.resLane.getX() + progress * geo.resLane.getWidth();
                            g.setColour (Colours::white);
                            g.fillRect (px - 0.75f, geo.resLane.getY() - 2.f, 1.5f, geo.resLane.getHeight() + 4.f);
                        }
                    }
                    else
                    {
                        centred (geo.resLane, "PROCESANDO...");
                    }
                }
            }

            g.restoreState();

            // etiqueta de estado
            auto pill = Rectangle<float> (b.getX() + 16.f, b.getY() + 8.f, jmax (110.f, 14.f + 7.6f * (float) chip.length()), 24.f);
            g.setColour (Colour (0xff2c0d11));
            g.fillRoundedRectangle (pill, 12.f);
            g.setColour (live ? col::red : col::ember);
            g.fillEllipse (pill.getX() + 10.f, pill.getCentreY() - 3.5f, 7.f, 7.f);
            g.setColour (col::bone);
            g.setFont (mono (10.5f));
            g.drawText (chip, pill.withTrimmedLeft (24.f), Justification::centredLeft, false);

            // info de efectos
            auto& a = proc.apvts;
            const bool rev = a.getRawParameterValue ("reverse")->load() > 0.5f;
            const bool swell = a.getRawParameterValue ("swell")->load() > 0.5f;
            const bool gate = a.getRawParameterValue ("gateOn")->load() > 0.5f;
            juce::String info = rev ? (swell ? juce::String::fromUTF8 ("SWELL \xC2\xB7 REVERSA") : juce::String ("REVERSA")) : juce::String ("NORMAL");
            if (gate) info += juce::String::fromUTF8 (" \xC2\xB7 GATE ") + a.getParameter ("gateRate")->getCurrentValueAsText();

            const float rx = b.getRight() - (clear.isVisible() ? 54.f : 16.f);
            auto infoR = Rectangle<float> (rx - 210.f, b.getY() + 8.f, 210.f, 24.f);
            g.setColour (col::red);
            g.setFont (mono (10.f).withExtraKerningFactor (0.1f));
            g.drawText (info, infoR, Justification::centredRight, false);

            // medidor de entrada
            auto m = Rectangle<float> (infoR.getX() - 14.f - 90.f, b.getY() + 17.f, 90.f, 6.f);
            g.setColour (Colour (0xff2c0d11)); g.fillRoundedRectangle (m, 3.f);
            g.setColour (level > 0.85f ? col::red : col::ember);
            g.fillRoundedRectangle (m.withWidth (jmax (0.f, jmin (1.f, level)) * m.getWidth()), 3.f);
            g.setColour (col::mute); g.setFont (mono (9.f));
            g.drawText ("IN", m.translated (-24.f, -4.f).withWidth (20.f).withHeight (14.f), Justification::centredRight, false);

            g.setColour (col::edge);
            g.drawRoundedRectangle (b.reduced (0.5f), 18.f, 1.f);
        }

        //----------------------------------------------------------------------
        // Interacción con la selección (solo con toma terminada)
        void mouseMove (const juce::MouseEvent& e) override
        {
            hover = hitTest (e.position);
            updateCursor (hover);
            repaint();
        }

        void mouseExit (const juce::MouseEvent&) override
        {
            hover = Hit::None;
            repaint();
        }

        void mouseDown (const juce::MouseEvent& e) override
        {
            drag = hitTest (e.position);
            if (drag == Hit::None) return;
            dragA = proc.getSelStart();
            dragB = proc.getSelEnd();
            anchor = xToNorm (e.position.x);
            repaint();
        }

        void mouseDrag (const juce::MouseEvent& e) override
        {
            if (drag == Hit::None) return;

            const float v = xToNorm (e.position.x);
            const float mg = juce::jmax (0.004f, 64.f / (float) juce::jmax (1, proc.getTakeSamples()));
            float a = dragA, b = dragB;

            switch (drag)
            {
                case Hit::Left:  a = juce::jlimit (0.f, b - mg, v); break;
                case Hit::Right: b = juce::jlimit (a + mg, 1.f, v); break;
                case Hit::Move:
                {
                    const float w = b - a;
                    a = juce::jlimit (0.f, 1.f - w, a + (v - anchor));
                    b = a + w;
                    break;
                }
                case Hit::New:
                    if (e.getDistanceFromDragStart() < 3) return;       // todavía es un clic
                    a = juce::jmin (anchor, v);
                    b = juce::jmax (anchor, v);
                    break;
                default: return;
            }

            proc.setSelection (a, b);
            repaint();
        }

        void mouseUp (const juce::MouseEvent& e) override
        {
            if (drag == Hit::None) return;

            if (drag == Hit::New && e.getDistanceFromDragStart() < 3)
                proc.setSelection (dragA, dragB);           // fue un simple clic: se conserva la selección anterior
            else if (std::abs (proc.getSelStart() - dragA) > 1.0e-5f || std::abs (proc.getSelEnd() - dragB) > 1.0e-5f)
                proc.commitSelection();                      // reprocesa solo al soltar

            drag = Hit::None;
            updateCursor (hitTest (e.position));
            repaint();
        }

        void mouseDoubleClick (const juce::MouseEvent& e) override
        {
            if (hitTest (e.position) != Hit::None)
                proc.selectAll();
        }

    private:
        enum class Hit { None, Left, Right, Move, New };

        struct Layout
        {
            juce::Rectangle<float> ruler, takeLane, resLane;
            float x0 = 0.f, W = 0.f;
        };

        Layout layout() const
        {
            Layout l;
            const float pad = 18.f;
            l.x0 = pad;
            l.W = (float) getWidth() - 2.f * pad;
            l.ruler    = { l.x0, 40.f,  l.W, 12.f };
            l.takeLane = { l.x0, 54.f,  l.W, 84.f };
            l.resLane  = { l.x0, 148.f, l.W, 56.f };
            return l;
        }

        bool canEdit() const { return proc.getRecState() == RaizerProcessor::RecState::Idle && proc.getTakeSamples() > 64; }

        float xToNorm (float x) const
        {
            const auto l = layout();
            return juce::jlimit (0.f, 1.f, (x - l.x0) / juce::jmax (1.f, l.W));
        }

        Hit hitTest (juce::Point<float> p) const
        {
            if (! canEdit()) return Hit::None;
            const auto l = layout();
            const auto area = l.takeLane.withTop (l.ruler.getY()).expanded (10.f, 4.f);
            if (! area.contains (p)) return Hit::None;

            const float xa = l.x0 + proc.getSelStart() * l.W;
            const float xb = l.x0 + proc.getSelEnd() * l.W;
            const float tol = 9.f;
            const bool nearA = std::abs (p.x - xa) <= tol, nearB = std::abs (p.x - xb) <= tol;

            if (nearA && nearB) return p.x < (xa + xb) * 0.5f ? Hit::Left : Hit::Right;
            if (nearA) return Hit::Left;
            if (nearB) return Hit::Right;
            if (proc.hasPartialSelection() && p.x > xa && p.x < xb) return Hit::Move;
            return Hit::New;
        }

        void updateCursor (Hit h)
        {
            switch (h)
            {
                case Hit::Left:
                case Hit::Right: setMouseCursor (juce::MouseCursor::LeftRightResizeCursor); break;
                case Hit::Move:  setMouseCursor (juce::MouseCursor::DraggingHandCursor);    break;
                case Hit::New:   setMouseCursor (juce::MouseCursor::CrosshairCursor);       break;
                default:         setMouseCursor (juce::MouseCursor::NormalCursor);          break;
            }
        }

        //----------------------------------------------------------------------
        void ensureRawPeaks (int bins, int len)
        {
            const int ver = proc.getTakeVersion();
            if (ver == cachedVer && len == cachedLen && bins == cachedBins) return;
            RaizerProcessor::computePeaks (proc.getRecordBuffer(), len, bins, rawPk);
            cachedVer = ver; cachedLen = len; cachedBins = bins;
        }

        static std::vector<float> columnsFromPeaks (const std::vector<float>& pk, int n)
        {
            std::vector<float> amps ((size_t) n, 0.f);
            const int B = (int) pk.size() / 2;
            if (B <= 0) return amps;
            for (int i = 0; i < n; ++i)
            {
                const int s = i * B / n, e = juce::jmax (s + 1, (i + 1) * B / n);
                float m = 0.f;
                for (int k = s; k < juce::jmin (e, B); ++k)
                    m = juce::jmax (m, juce::jmax (std::abs (pk[(size_t) k * 2]), std::abs (pk[(size_t) k * 2 + 1])));
                amps[(size_t) i] = m;
            }
            return amps;
        }

        static void normalise (std::vector<float>& a)
        {
            float mx = 0.05f;
            for (auto v : a) mx = juce::jmax (mx, v);
            for (auto& v : a) v /= mx;
        }

        template <typename F>
        static void drawBars (juce::Graphics& g, juce::Rectangle<float> lane, const std::vector<float>& amps, F colourFor)
        {
            const int n = (int) amps.size();
            if (n <= 0) return;
            const float step = lane.getWidth() / (float) n;
            const float mid = lane.getCentreY(), half = lane.getHeight() * 0.5f - 6.f;
            for (int i = 0; i < n; ++i)
            {
                const float h = juce::jmax (2.f, juce::jmin (1.f, amps[(size_t) i]) * half * 2.f);
                g.setColour (colourFor (i, (float) i / (float) n));
                g.fillRoundedRectangle (lane.getX() + (float) i * step, mid - h * 0.5f, 2.6f, h, 1.3f);
            }
        }

        void drawRuler (juce::Graphics& g, const Layout& l, double durationSeconds) const
        {
            using namespace juce;
            if (durationSeconds <= 0.0) return;

            const double targets[] = { 0.05, 0.1, 0.25, 0.5, 1.0, 2.0, 5.0, 10.0, 15.0, 30.0 };
            double step = 30.0;
            for (auto t : targets)
                if (t / durationSeconds * (double) l.W >= 56.0) { step = t; break; }

            const int dec = step >= 1.0 ? 0 : (std::abs (step * 10.0 - std::round (step * 10.0)) < 1.0e-6 ? 1 : 2);

            g.setFont (mono (9.f));
            for (double t = 0.0; t <= durationSeconds + 1.0e-6; t += step)
            {
                const float x = l.x0 + (float) (t / durationSeconds) * l.W;
                g.setColour (col::mute.withAlpha (0.7f));
                g.fillRect (x, l.ruler.getBottom() - 5.f, 1.f, 5.f);
                if (x + 44.f < l.x0 + l.W)
                {
                    g.setColour (col::mute);
                    g.drawText (juce::String (t, dec) + "s", Rectangle<float> (x + 3.f, l.ruler.getY() - 1.f, 40.f, 12.f), Justification::centredLeft, false);
                }
            }
        }

        void drawSelection (juce::Graphics& g, const Layout& l, float sa, float sb) const
        {
            using namespace juce;
            const auto lane = l.takeLane;
            const float xa = l.x0 + sa * l.W, xb = l.x0 + sb * l.W;

            // lo que queda fuera de la selección se atenúa
            g.setColour (Colour (0xff050102).withAlpha (0.62f));
            g.fillRect (Rectangle<float> (lane.getX(), lane.getY(), jmax (0.f, xa - lane.getX()), lane.getHeight()));
            g.fillRect (Rectangle<float> (xb, lane.getY(), jmax (0.f, lane.getRight() - xb), lane.getHeight()));

            // lo seleccionado
            g.setColour (col::red.withAlpha (0.10f));
            g.fillRect (Rectangle<float> (xa, lane.getY(), xb - xa, lane.getHeight()));
            g.setColour (col::red.withAlpha (0.85f));
            g.fillRect (xa, lane.getY(), xb - xa, 2.f);
            g.fillRect (xa, lane.getBottom() - 2.f, xb - xa, 2.f);

            const bool hotL = drag == Hit::Left  || (drag == Hit::None && hover == Hit::Left);
            const bool hotR = drag == Hit::Right || (drag == Hit::None && hover == Hit::Right);
            drawHandle (g, lane, xa, hotL);
            drawHandle (g, lane, xb, hotR);

            // al arrastrar se muestran los tiempos de cada manija en la regla
            if (drag != Hit::None)
            {
                const double sr = jmax (1.0, proc.getSampleRate());
                const double len = (double) proc.getTakeSamples() / sr;
                g.setFont (mono (9.5f));
                auto tag = [&] (float x, double seconds)
                {
                    auto r = Rectangle<float> (46.f, 14.f).withCentre ({ jlimit (l.x0 + 23.f, l.x0 + l.W - 23.f, x), l.ruler.getY() + 5.f });
                    g.setColour (col::deep);
                    g.fillRoundedRectangle (r, 7.f);
                    g.setColour (col::bone);
                    g.drawText (juce::String (seconds, 2) + "s", r, Justification::centred, false);
                };
                tag (xa, (double) sa * len);
                tag (xb, (double) sb * len);
            }
        }

        static void drawHandle (juce::Graphics& g, juce::Rectangle<float> lane, float x, bool hot)
        {
            using namespace juce;
            g.setColour (hot ? col::ember : col::red);
            g.fillRect (x - 1.f, lane.getY() - 2.f, 2.f, lane.getHeight() + 4.f);

            auto grip = Rectangle<float> (12.f, 30.f).withCentre ({ x, lane.getCentreY() });
            g.setColour (col::red.withAlpha (0.30f));
            g.fillRoundedRectangle (grip.expanded (3.f), 7.f);
            g.setGradientFill (ColourGradient (hot ? col::ember : col::red, grip.getX(), grip.getY(), col::deep, grip.getX(), grip.getBottom(), false));
            g.fillRoundedRectangle (grip, 5.f);
            g.setColour (col::bone.withAlpha (0.85f));
            g.drawVerticalLine ((int) (x - 2.f), grip.getY() + 8.f, grip.getBottom() - 8.f);
            g.drawVerticalLine ((int) (x + 1.f), grip.getY() + 8.f, grip.getBottom() - 8.f);
        }

        void timerCallback() override
        {
            level = juce::jmax (proc.getInputLevel(), level * 0.86f);
            clear.setVisible (proc.hasClip() && proc.getRecState() == RaizerProcessor::RecState::Idle);
            if (! canEdit() && drag != Hit::None) drag = Hit::None;
            repaint();
        }

        RaizerProcessor& proc;
        ToolButton clear { "X" };
        float level = 0.f;

        Hit hover = Hit::None, drag = Hit::None;
        float dragA = 0.f, dragB = 1.f, anchor = 0.f;

        std::vector<float> rawPk;
        int cachedVer = -1, cachedLen = -1, cachedBins = -1;
    };

    //==========================================================================
    // Los 16 pasos del patrón de gate
    class StepView : public juce::Component, private juce::Timer
    {
    public:
        explicit StepView (RaizerProcessor& p) : proc (p) { startTimerHz (12); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            bool pat[16];
            RaizerProcessor::getGatePattern ((int) proc.apvts.getRawParameterValue ("gatePattern")->load(),
                                             (int) proc.apvts.getRawParameterValue ("gateSeed")->load(), pat);
            const float duty = proc.apvts.getRawParameterValue ("gateDuty")->load();
            const float gap = 4.f, w = ((float) getWidth() - gap * 15.f) / 16.f;
            for (int i = 0; i < 16; ++i)
            {
                auto r = Rectangle<float> ((w + gap) * (float) i, 0.f, w, (float) getHeight());
                g.setColour (pat[i] ? Colour (0xff3b0f14) : Colour (0xff1c080b));
                g.fillRoundedRectangle (r, 4.f);
                if (pat[i])
                {
                    auto f = r.withTrimmedTop (r.getHeight() * (1.f - duty));
                    g.setGradientFill (ColourGradient (col::ember, f.getX(), f.getY(), col::deep, f.getX(), f.getBottom(), false));
                    g.fillRoundedRectangle (f, 4.f);
                }
                if (i % 4 == 0) { g.setColour (Colours::white.withAlpha (0.35f)); g.fillRect (r.getX(), r.getBottom() + 3.f, 2.f, 2.f); }
            }
        }

    private:
        void timerCallback() override { repaint(); }
        RaizerProcessor& proc;
    };
}
