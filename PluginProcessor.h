#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>
#include <atomic>
#include <memory>
#include <vector>

// Resultado ya procesado (lo que se oye / se arrastra a la playlist)
struct Clip
{
    juce::AudioBuffer<float> audio;     // estéreo
    std::vector<float> peaks;           // pares min/max para dibujar la onda
    double sampleRate = 44100.0;
};

class RaizerProcessor : public juce::AudioProcessor,
                            private juce::Timer,
                            private juce::AudioProcessorValueTreeState::Listener
{
public:
    enum class RecState { Idle, Armed, Recording };

    RaizerProcessor();
    ~RaizerProcessor() override;

    // ---- AudioProcessor ----
    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Raizer"; }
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

    // ---- Control desde la interfaz (hilo de mensajes) ----
    void startRecording();
    void stopRecording();
    void toggleRecord();
    void startPlayback();
    void stopPlayback();
    void togglePlayback();
    void clearAll();

    RecState getRecState() const { return recState.load(); }
    bool isPlaying() const { return playing.load(); }
    bool hasClip() const { return clipLength.load() > 0; }
    float getPlayProgress() const;
    int getRecordedSamples() const { return recWritePos.load(); }
    const juce::AudioBuffer<float>& getRecordBuffer() const { return recBuffer; }
    float getInputLevel() const { return inputLevel.load(); }
    double getHostBpm() const { return hostBpm.load(); }

    std::shared_ptr<const Clip> getClip() const;
    juce::File exportClipToFile();                 // escribe el WAV (si hace falta) y devuelve el archivo
    bool saveClipTo (const juce::File& destination);

    static void computePeaks (const juce::AudioBuffer<float>&, int numValid, int bins, std::vector<float>& out);
    static void getGatePattern (int patternIndex, int seed, bool* out16);
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    juce::AudioProcessorValueTreeState apvts;

private:
    void timerCallback() override;
    void parameterChanged (const juce::String&, float) override { renderRequested = true; }
    void renderClip();
    void publish (std::shared_ptr<const Clip>);
    static bool writeWav (const Clip&, const juce::File&);

    // Grabación
    juce::AudioBuffer<float> recBuffer;
    std::atomic<int> recWritePos { 0 };
    std::atomic<RecState> recState { RecState::Idle };

    // Reproducción
    std::atomic<bool> playing { false };
    std::atomic<int> playPos { 0 };
    std::atomic<int> clipLength { 0 };

    std::atomic<bool> renderRequested { false };
    std::atomic<float> inputLevel { 0.f };
    std::atomic<double> hostBpm { 120.0 };

    double currentSampleRate = 44100.0;
    double lastRenderBpm = 120.0;
    double lastPreparedRate = 0.0;
    bool lastHostPlaying = false;

    mutable juce::SpinLock clipLock;
    std::shared_ptr<const Clip> currentClip;   // publicado por el hilo de mensajes
    std::shared_ptr<const Clip> audioClip;     // copia local del hilo de audio
    std::vector<std::shared_ptr<const Clip>> retired;

    juce::File exportFile;
    bool exportDirty = true;

    std::atomic<float>* pThru = nullptr;
    std::atomic<float>* pLoop = nullptr;
    std::atomic<float>* pSync = nullptr;
    std::atomic<float>* pRecBars = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RaizerProcessor)
};
