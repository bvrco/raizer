#pragma once

#include "PluginProcessor.h"
#include "UI.h"

class RaizerEditor : public juce::AudioProcessorEditor,
                     private juce::Timer
{
public:
    explicit RaizerEditor (RaizerProcessor&);
    ~RaizerEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void applyPreset (int index);
    void setParam (const char* id, float plainValue);
    void say (const juce::String& message);
    void beginFileDrag();
    void showExportMenu();
    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title, bool active = true);
    void drawDock (juce::Graphics&);

    // Primero: el estilo se destruye el último (después de todos los componentes que lo usan)
    rz::LookAndFeel laf;
    juce::TooltipWindow tooltipWindow { this, 450 };

    RaizerProcessor& proc;

    rz::WaveDisplay wave;
    rz::Pad recPad  { "rec" };
    rz::Pad playPad { "play" };
    rz::DragPad dragPad { "drag" };

    rz::ModeButton modeReverse, modeGate;
    juce::ComboBox presetBox;
    rz::Choice patternBox, rateBox, recLenBox;
    rz::ToolButton diceButton { "RND" };

    // Barra de selección / recorte (bajo la onda)
    rz::ToolButton selAllBtn { "SELECCIONAR TODO" };
    rz::ToolButton trimBtn   { "RECORTAR", rz::ToolButton::Accent };
    rz::ToolButton undoBtn   { "DESHACER" };

    rz::StepView steps;

    rz::Knob revMix, revSize, revDamp;
    rz::Knob pitch, filter, fade, curve;
    rz::Knob gateDuty, gateDepth, gateSmooth, gateAccel;
    rz::Knob gain;
    rz::Switch swell, thru, loop, syncHost, autoStart;

    juce::AudioProcessorValueTreeState::ComboBoxAttachment patternAtt, rateAtt, recLenAtt;

    juce::Rectangle<int> rDock, rReverb, rRiser, rGate, rOutput;
    juce::String status;
    juce::uint32 statusUntil = 0;
    std::unique_ptr<juce::FileChooser> chooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RaizerEditor)
};
