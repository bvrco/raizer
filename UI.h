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
    // Pantalla de onda: toma grabada, onda ya procesada y cabezal de reproducción
    class WaveDisplay : public juce::Component, private juce::Timer
    {
    public:
        explicit WaveDisplay (RaizerProcessor& p) : proc (p)
        {
            clear.setButtonText ("X");
            clear.setColour (juce::TextButton::buttonColourId, juce::Colour (0xff2c0d11));
            clear.setColour (juce::TextButton::textColourOffId, col::bone);
            clear.setTooltip ("Borrar toma");
            clear.onClick = [this] { proc.clearAll(); };
            addChildComponent (clear);
            startTimerHz (30);
        }

        void resized() override { clear.setBounds (getWidth() - 44, 12, 28, 26); }

        void paint (juce::Graphics& g) override
        {
            using namespace juce;
            auto b = getLocalBounds().toFloat();

            g.setGradientFill (ColourGradient (Colour (0xff1a080a), b.getX(), b.getY(), Colour (0xff060203), b.getX(), b.getBottom(), false));
            g.fillRoundedRectangle (b, 18.f);

            Path rr; rr.addRoundedRectangle (b, 18.f);
            g.saveState();
            g.reduceClipRegion (rr);

            // rampa roja ascendente (la idea del riser)
            g.setGradientFill (ColourGradient (Colour (0x00ff2a2a), b.getX(), b.getBottom(), col::red.withAlpha (0.20f), b.getRight(), b.getY(), false));
            g.fillRect (b);
            g.setColour (Colours::white.withAlpha (0.04f));
            for (int i = 1; i < 16; ++i) g.drawVerticalLine ((int) (b.getX() + b.getWidth() * i / 16.f), b.getY(), b.getBottom());

            const float pad = 22.f;
            const float x0 = b.getX() + pad, W = b.getWidth() - 2.f * pad;
            const float mid = b.getCentreY() + 12.f, amp = (b.getHeight() - 84.f) * 0.5f;
            g.setColour (Colours::white.withAlpha (0.07f));
            g.drawHorizontalLine ((int) mid, x0, x0 + W);

            const int n = jmax (8, (int) (W / 4.f));
            const auto st = proc.getRecState();
            auto clip = proc.getClip();
            std::vector<float> amps ((size_t) n, 0.f);
            float progress = 0.f;
            bool live = false;
            juce::String chip;

            if (st != RaizerProcessor::RecState::Idle)
            {
                live = true;
                const int valid = proc.getRecordedSamples();
                std::vector<float> pk;
                RaizerProcessor::computePeaks (proc.getRecordBuffer(), valid, n, pk);
                for (int i = 0; i < n; ++i) amps[(size_t) i] = jmax (std::abs (pk[(size_t) i * 2]), std::abs (pk[(size_t) i * 2 + 1]));
                chip = st == RaizerProcessor::RecState::Armed ? juce::String::fromUTF8 ("ARMADO \xC2\xB7 ESPERANDO SE\xC3\x91" "AL")
                       : "REC  " + juce::String (valid / jmax (1.0, proc.getSampleRate()), 1) + " s";
            }
            else if (clip != nullptr && ! clip->peaks.empty())
            {
                const int B = (int) clip->peaks.size() / 2;
                float mx = 0.05f;
                for (int i = 0; i < n; ++i)
                {
                    const int s = i * B / n, e = jmax (s + 1, (i + 1) * B / n);
                    float m = 0.f;
                    for (int k = s; k < jmin (e, B); ++k) m = jmax (m, jmax (std::abs (clip->peaks[(size_t) k * 2]), std::abs (clip->peaks[(size_t) k * 2 + 1])));
                    amps[(size_t) i] = m; mx = jmax (mx, m);
                }
                for (auto& a : amps) a /= mx;
                progress = proc.getPlayProgress();
                chip = "TOMA " + juce::String (clip->audio.getNumSamples() / clip->sampleRate, 1) + " s";
            }
            else
            {
                chip = "SIN TOMA";
                const float pulse = 0.5f + 0.5f * std::sin ((float) Time::getMillisecondCounter() * 0.004f);
                g.setColour (col::red.withAlpha (0.25f + 0.5f * pulse));
                g.drawEllipse (b.getCentreX() - 26.f, b.getCentreY() - 30.f, 52.f, 52.f, 4.f);
                g.setColour (col::red);
                g.fillEllipse (b.getCentreX() - 9.f, b.getCentreY() - 13.f, 18.f, 18.f);
                g.setColour (col::mute);
                g.setFont (mono (11.f));
                g.drawText ("PULSA REC Y DALE PLAY EN TU DAW", b.withTop (b.getCentreY() + 32.f).withHeight (20.f), Justification::centred, false);
            }

            if (live || (clip != nullptr && ! clip->peaks.empty()))
            {
                for (int i = 0; i < n; ++i)
                {
                    const float h = jmax (2.f, amps[(size_t) i] * amp * 2.f);
                    const float x = x0 + (float) i * (W / (float) n);
                    const bool played = ! live && ((float) i / (float) n) <= progress;
                    const float t = (float) i / (float) n;
                    Colour c = live ? col::ember : (played ? col::red.interpolatedWith (col::ember, t) : Colour (0xff755155));
                    g.setColour (c);
                    g.fillRoundedRectangle (x, mid - h * 0.5f, 2.6f, h, 1.3f);
                }
                if (! live && proc.isPlaying())
                {
                    const float px = x0 + progress * W;
                    g.setColour (Colours::white);
                    g.fillRect (px - 0.75f, b.getY() + 46.f, 1.5f, b.getHeight() - 70.f);
                }
            }

            g.restoreState();

            // etiqueta de la toma
            auto pill = Rectangle<float> (b.getX() + 16.f, b.getY() + 14.f, jmax (110.f, 14.f + 7.6f * (float) chip.length()), 24.f);
            g.setColour (Colour (0xff2c0d11));
            g.fillRoundedRectangle (pill, 12.f);
            g.setColour (live ? col::red : col::ember);
            g.fillEllipse (pill.getX() + 10.f, pill.getCentreY() - 3.5f, 7.f, 7.f);
            g.setColour (col::bone);
            g.setFont (mono (10.5f));
            g.drawText (chip, pill.withTrimmedLeft (24.f), Justification::centredLeft, false);

            // info de efectos
            auto& a = proc.apvts;
            juce::String info;
            const bool rev = a.getRawParameterValue ("reverse")->load() > 0.5f;
            const bool swell = a.getRawParameterValue ("swell")->load() > 0.5f;
            const bool gate = a.getRawParameterValue ("gateOn")->load() > 0.5f;
            info = rev ? (swell ? juce::String::fromUTF8 ("SWELL \xC2\xB7 REVERSA") : juce::String ("REVERSA")) : juce::String ("NORMAL");
            if (gate) info += juce::String::fromUTF8 (" \xC2\xB7 GATE ") + a.getParameter ("gateRate")->getCurrentValueAsText();
            g.setColour (col::red);
            g.setFont (mono (10.f).withExtraKerningFactor (0.1f));
            g.drawText (info, b.withTrimmedRight (clear.isVisible() ? 56.f : 18.f).withHeight (50.f).withTrimmedTop (4.f), Justification::centredRight, false);

            // medidor de entrada
            auto m = Rectangle<float> (b.getRight() - 118.f, b.getBottom() - 20.f, 100.f, 6.f);
            g.setColour (Colour (0xff2c0d11)); g.fillRoundedRectangle (m, 3.f);
            g.setColour (level > 0.85f ? col::red : col::ember);
            g.fillRoundedRectangle (m.withWidth (jmax (0.f, jmin (1.f, level)) * m.getWidth()), 3.f);
            g.setColour (col::mute); g.setFont (mono (9.f));
            g.drawText ("IN", m.translated (-24.f, -4.f).withWidth (20.f).withHeight (14.f), Justification::centredRight, false);

            g.setColour (col::edge);
            g.drawRoundedRectangle (b.reduced (0.5f), 18.f, 1.f);
        }

    private:
        void timerCallback() override
        {
            level = juce::jmax (proc.getInputLevel(), level * 0.86f);
            clear.setVisible (proc.hasClip() && proc.getRecState() == RaizerProcessor::RecState::Idle);
            repaint();
        }

        RaizerProcessor& proc;
        juce::TextButton clear;
        float level = 0.f;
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
