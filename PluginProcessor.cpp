#include "PluginProcessor.h"
#include "PluginEditor.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>

using namespace juce;

namespace
{
    // Parámetros que, al cambiar, vuelven a procesar la toma
    const char* kRenderParams[] = { "reverse", "revMix", "revSize", "revDamp", "swell", "gateOn", "gatePattern",
                                    "gateRate", "gateDuty", "gateDepth", "gateSmooth", "gateAccel", "gateSeed",
                                    "pitch", "filter", "fade", "curve", "gain" };

    // 16 pasos por patrón (el 8º, "Aleatorio", se genera con la semilla)
    const char* kPatterns[7] = { "1111111111111111", "0011001100110011", "1011101110111011", "1001001001001001",
                                 "1101001011010010", "1111000011110000", "1111101011111011" };

    const double kBeatsPerStep[6] = { 1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0 };
    const int kBarsTable[5] = { 0, 1, 2, 4, 8 };
}

//==============================================================================
AudioProcessorValueTreeState::ParameterLayout RaizerProcessor::createLayout()
{
    AudioProcessorValueTreeState::ParameterLayout l;
    using Attr = AudioParameterFloatAttributes;

    auto pctTo   = [] (float v, int) { return String (roundToInt (v * 100.f)) + " %"; };
    auto pctFrom = [] (const String& t) { return t.getFloatValue() / 100.f; };

    auto addPct = [&] (const char* id, const char* name, float def, float lo = 0.f)
    {
        l.add (std::make_unique<AudioParameterFloat> (ParameterID { id, 1 }, name, NormalisableRange<float> (lo, 1.f), def,
                                                      Attr().withStringFromValueFunction (pctTo).withValueFromStringFunction (pctFrom)));
    };

    // Toggles
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "reverse", 1 }, "Reverse", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "swell", 1 }, "Swell", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "gateOn", 1 }, "Gate", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "thru", 1 }, "Thru", true));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "loop", 1 }, "Loop", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "syncHost", 1 }, "Sync Host", false));
    l.add (std::make_unique<AudioParameterBool> (ParameterID { "waitSignal", 1 }, "Auto-start", true));

    // Choices
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "recBars", 1 }, "Rec Length",
           StringArray { "Rec: Manual", "Rec: 1 compas", "Rec: 2 compases", "Rec: 4 compases", "Rec: 8 compases" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "gatePattern", 1 }, "Gate Pattern",
           StringArray { "Recto", "Contratiempo", "Trance", "Tresillo", "Roto", "Mitades", "Stutter", "Aleatorio" }, 0));
    l.add (std::make_unique<AudioParameterChoice> (ParameterID { "gateRate", 1 }, "Gate Rate",
           StringArray { "1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T" }, 2));
    l.add (std::make_unique<AudioParameterInt> (ParameterID { "gateSeed", 1 }, "Gate Seed", 0, 9999, 1));

    // Reverb
    addPct ("revMix",  "Reverb Mix",  0.30f);
    addPct ("revSize", "Reverb Size", 0.60f);
    addPct ("revDamp", "Reverb Damp", 0.40f);

    // Gate
    addPct ("gateDuty",  "Gate Duty",  0.50f, 0.05f);
    addPct ("gateDepth", "Gate Depth", 1.00f);
    addPct ("gateAccel", "Gate Accel", 0.00f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gateSmooth", 1 }, "Gate Smooth", NormalisableRange<float> (0.f, 1.f), 0.2f,
           Attr().withStringFromValueFunction ([] (float v, int) { return String (0.3f + v * v * 30.f, 1) + " ms"; })));

    // Riser
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "pitch", 1 }, "Pitch Rise", NormalisableRange<float> (-12.f, 24.f, 0.1f), 0.f,
           Attr().withStringFromValueFunction ([] (float v, int) { return String (v > 0.05f ? "+" : "") + String (v, 1) + " st"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "filter", 1 }, "Filter Sweep", NormalisableRange<float> (-1.f, 1.f), 0.f,
           Attr().withStringFromValueFunction ([] (float v, int)
                  { if (std::abs (v) < 0.02f) return String ("OFF");
                    return String (v > 0.f ? "LP " : "HP ") + String (roundToInt (std::abs (v) * 100.f)) + "%"; })
                 .withValueFromStringFunction ([] (const String& t)
                  { const float a = t.retainCharacters ("0123456789.").getFloatValue() / 100.f;
                    return t.containsIgnoreCase ("hp") || t.startsWithChar ('-') ? -a : a; })));
    addPct ("fade", "Fade In", 0.40f);
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "curve", 1 }, "Curve", NormalisableRange<float> (-1.f, 1.f), 0.f,
           Attr().withStringFromValueFunction ([] (float v, int) { return String (roundToInt (v * 100.f)) + " %"; })));
    l.add (std::make_unique<AudioParameterFloat> (ParameterID { "gain", 1 }, "Output", NormalisableRange<float> (-24.f, 6.f, 0.1f), 0.f,
           Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 1) + " dB"; })));

    return l;
}

//==============================================================================
RaizerProcessor::RaizerProcessor()
    : AudioProcessor (BusesProperties().withInput  ("Input",  AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pThru    = apvts.getRawParameterValue ("thru");
    pLoop    = apvts.getRawParameterValue ("loop");
    pSync    = apvts.getRawParameterValue ("syncHost");
    pRecBars = apvts.getRawParameterValue ("recBars");

    for (auto* id : kRenderParams)
        apvts.addParameterListener (id, this);

    startTimerHz (30);
}

RaizerProcessor::~RaizerProcessor()
{
    stopTimer();
    for (auto* id : kRenderParams)
        apvts.removeParameterListener (id, this);
}

bool RaizerProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void RaizerProcessor::prepareToPlay (double sampleRate, int)
{
    currentSampleRate = sampleRate;

    // Solo reasignamos si cambia la frecuencia: así la toma sobrevive a las llamadas repetidas del DAW
    if (sampleRate != lastPreparedRate)
    {
        recState.store (RecState::Idle);
        recWritePos.store (0);
        recBuffer.setSize (2, (int) (sampleRate * 60.0), false, true, false);   // hasta 60 s de toma
        backupLen.store (0);
        selA.store (0.f); selB.store (1.f);
        ++takeVersion;
        lastPreparedRate = sampleRate;
    }
}

//==============================================================================
void RaizerProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = buffer.getNumChannels();

    // Información del host
    bool hostPlaying = false;
    double bpm = hostBpm.load();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) { bpm = *b; hostBpm.store (bpm); }
            hostPlaying = pos->getIsPlaying();
        }

    const float inLevel = buffer.getMagnitude (0, n);
    inputLevel.store (inLevel);

    // Copia local (sin bloquear) del clip publicado
    {
        const SpinLock::ScopedTryLockType tl (clipLock);
        if (tl.isLocked()) audioClip = currentClip;
    }

    // ---------------- GRABACIÓN ----------------
    auto st = recState.load();
    if (st == RecState::Armed && inLevel > 0.003f)
    {
        recState.store (RecState::Recording);
        st = RecState::Recording;
    }

    if (st == RecState::Recording && recBuffer.getNumSamples() > 0)
    {
        int pos = recWritePos.load();
        const int cap = recBuffer.getNumSamples();
        const int barsIdx = jlimit (0, 4, (int) pRecBars->load());
        int limit = cap;
        if (kBarsTable[barsIdx] > 0)
            limit = jmin (cap, (int) (kBarsTable[barsIdx] * 4.0 * 60.0 / jlimit (30.0, 300.0, bpm) * currentSampleRate));

        const int toCopy = jmax (0, jmin (n, limit - pos));
        for (int ch = 0; ch < 2; ++ch)
            recBuffer.copyFrom (ch, pos, buffer, jmin (ch, numCh - 1), 0, toCopy);

        pos += toCopy;
        recWritePos.store (pos);

        if (pos >= limit)
        {
            ++takeVersion;
            recState.store (RecState::Idle);
            renderRequested.store (true);
        }
    }

    // ---------------- SYNC CON EL TRANSPORTE ----------------
    if (pSync->load() > 0.5f && audioClip != nullptr)
    {
        if (hostPlaying && ! lastHostPlaying)       { playPos.store (0); playing.store (true); }
        else if (! hostPlaying && lastHostPlaying)  { playing.store (false); }
    }
    lastHostPlaying = hostPlaying;

    // ---------------- REPRODUCCIÓN DEL CLIP ----------------
    if (playing.load() && audioClip != nullptr && audioClip->audio.getNumSamples() > 0)
    {
        const int len = audioClip->audio.getNumSamples();
        const bool loop = pLoop->load() > 0.5f;
        int pos = playPos.load();

        auto* L = buffer.getWritePointer (0);
        auto* R = numCh > 1 ? buffer.getWritePointer (1) : nullptr;
        const float* cl = audioClip->audio.getReadPointer (0);
        const float* cr = audioClip->audio.getReadPointer (1);

        for (int i = 0; i < n; ++i)
        {
            if (pos >= len)
            {
                if (loop) pos = 0;
                else
                {
                    playing.store (false);
                    for (; i < n; ++i) { L[i] = 0.f; if (R != nullptr) R[i] = 0.f; }
                    break;
                }
            }
            L[i] = cl[pos];
            if (R != nullptr) R[i] = cr[pos];
            ++pos;
        }
        playPos.store (pos);
    }
    else if (pThru->load() < 0.5f)
    {
        buffer.clear();
    }
}

//==============================================================================
void RaizerProcessor::getGatePattern (int idx, int seed, bool* out)
{
    idx = jlimit (0, 7, idx);
    if (idx == 7)
    {
        Random r (seed);
        for (int i = 0; i < 16; ++i) out[i] = r.nextFloat() < 0.62f;
        out[0] = true;
    }
    else
    {
        for (int i = 0; i < 16; ++i) out[i] = kPatterns[idx][i] == '1';
    }
}

void RaizerProcessor::computePeaks (const AudioBuffer<float>& b, int numValid, int bins, std::vector<float>& out)
{
    out.assign ((size_t) jmax (1, bins) * 2, 0.f);
    numValid = jmin (numValid, b.getNumSamples());
    if (numValid <= 0) return;

    for (int i = 0; i < bins; ++i)
    {
        int s = (int) ((int64) i * numValid / bins);
        int e = (int) ((int64) (i + 1) * numValid / bins);
        e = jmin (jmax (e, s + 1), numValid);
        const int step = jmax (1, (e - s) / 48);
        float mn = 0.f, mx = 0.f;
        for (int ch = 0; ch < b.getNumChannels(); ++ch)
        {
            const float* d = b.getReadPointer (ch);
            for (int k = s; k < e; k += step) { mn = jmin (mn, d[k]); mx = jmax (mx, d[k]); }
        }
        out[(size_t) i * 2]     = mn;
        out[(size_t) i * 2 + 1] = mx;
    }
}

//==============================================================================
// Procesado "offline" de la toma: reverb -> reversa -> pitch -> gate -> filtro -> fade -> normalizar
void RaizerProcessor::renderClip()
{
    const int total = jmin (recWritePos.load(), recBuffer.getNumSamples());
    if (total < 64) return;

    // Solo se procesa la parte seleccionada de la toma (por defecto, toda)
    int s0 = 0, s1 = total;
    getSelectionSamples (total, s0, s1);
    if (s1 - s0 < 64) { s0 = 0; s1 = total; }
    const int n = s1 - s0;

    const double sr = currentSampleRate;
    auto P = [this] (const char* id) { return apvts.getRawParameterValue (id)->load(); };

    const bool  doReverse = P ("reverse") > 0.5f;
    const bool  swell     = P ("swell") > 0.5f;
    const bool  gateOn    = P ("gateOn") > 0.5f;
    const float revMix = P ("revMix"), revSize = P ("revSize"), revDamp = P ("revDamp");
    const float duty = P ("gateDuty"), depth = P ("gateDepth"), smooth = P ("gateSmooth"), accel = P ("gateAccel");
    const int   patIdx = (int) P ("gatePattern"), rateIdx = jlimit (0, 5, (int) P ("gateRate")), seed = (int) P ("gateSeed");
    const float pitch = P ("pitch"), filt = P ("filter"), fade = P ("fade"), curve = P ("curve"), gainDb = P ("gain");
    const double bpm = jlimit (40.0, 300.0, hostBpm.load());

    using Chans = std::array<std::vector<float>, 2>;
    Chans c;
    for (int ch = 0; ch < 2; ++ch)
        c[(size_t) ch].assign (recBuffer.getReadPointer (ch) + s0, recBuffer.getReadPointer (ch) + s1);

    // ---- 1) Reverb + reversa (el orden da el efecto "swell") ----
    const bool useRev = revMix > 0.001f;
    const int tail = useRev ? (int) (sr * (0.4 + revSize * 5.0)) : 0;

    auto extend  = [&] { for (auto& v : c) v.resize (v.size() + (size_t) tail, 0.f); };
    auto reverse = [&] { for (auto& v : c) std::reverse (v.begin(), v.end()); };
    auto reverb  = [&]
    {
        if (! useRev) return;
        Reverb rv;
        rv.setSampleRate (sr);
        Reverb::Parameters p;
        p.roomSize = 0.3f + 0.69f * revSize;
        p.damping = revDamp;
        p.wetLevel = revMix * 0.7f;
        p.dryLevel = 1.f - revMix * 0.4f;
        p.width = 1.f;
        p.freezeMode = 0.f;
        rv.setParameters (p);
        rv.processStereo (c[0].data(), c[1].data(), (int) c[0].size());
    };

    if (doReverse && swell) { extend(); reverb(); reverse(); }      // la cola se invierte: sube hacia el golpe
    else                    { if (doReverse) reverse(); extend(); reverb(); }

    // ---- 2) Rampa de pitch (estilo cinta) ----
    if (std::abs (pitch) > 0.05f)
    {
        const int M = (int) c[0].size();
        Chans o;
        for (auto& v : o) v.reserve ((size_t) M + 1024);
        double pos = 0.0;
        const size_t cap = (size_t) M * 4;
        while (pos < (double) (M - 1) && o[0].size() < cap)
        {
            const double t = pos / (double) M;
            const int i = (int) pos;
            const float fr = (float) (pos - i);
            for (size_t ch = 0; ch < 2; ++ch)
                o[ch].push_back (c[ch][(size_t) i] * (1.f - fr) + c[ch][(size_t) i + 1] * fr);
            pos += std::pow (2.0, (double) pitch * t / 12.0);
        }
        c = std::move (o);
    }

    // ---- 3) Gate / troceado ----
    if (gateOn)
    {
        const int M = (int) c[0].size();
        bool pat[16];
        getGatePattern (patIdx, seed, pat);

        const double stepLen = 60.0 / bpm * kBeatsPerStep[rateIdx] * sr;
        const double ms = 0.3 + (double) smooth * smooth * 30.0;
        const float coeff = (float) (1.0 - std::exp (-1.0 / (ms * 0.001 * sr)));
        double stepPos = 0.0;
        float g = 1.f;

        for (int i = 0; i < M; ++i)
        {
            const double t = (double) i / (double) M;
            const double speed = 1.0 + (double) accel * 7.0 * t * t;     // acelera hacia el final
            const int stepIdx = (int) stepPos;
            const float frac = (float) (stepPos - (double) stepIdx);
            const bool open = pat[stepIdx & 15] && frac < duty;
            g += coeff * ((open ? 1.f : 0.f) - g);
            const float mul = 1.f - depth * (1.f - g);
            c[0][(size_t) i] *= mul;
            c[1][(size_t) i] *= mul;
            stepPos += speed / stepLen;
        }
    }

    // ---- 4) Barrido de filtro ----
    if (std::abs (filt) > 0.02f)
    {
        const int M = (int) c[0].size();
        dsp::StateVariableTPTFilter<float> f;
        dsp::ProcessSpec spec { sr, 512, 2 };
        f.prepare (spec);
        f.setType (filt > 0.f ? dsp::StateVariableTPTFilterType::lowpass : dsp::StateVariableTPTFilterType::highpass);
        f.setResonance (1.1f);
        f.reset();

        const float amt = std::abs (filt);
        const double lo = filt > 0.f ? 20000.0 * std::pow (150.0 / 20000.0, (double) amt) : 20.0;       // LP se abre / HP sube
        const double hi = filt > 0.f ? 20000.0 : 20.0 * std::pow (5000.0 / 20.0, (double) amt);

        for (int i = 0; i < M; ++i)
        {
            if ((i & 15) == 0)
            {
                const double t = (double) i / (double) M;
                f.setCutoffFrequency ((float) (lo * std::pow (hi / lo, t)));
            }
            c[0][(size_t) i] = f.processSample (0, c[0][(size_t) i]);
            c[1][(size_t) i] = f.processSample (1, c[1][(size_t) i]);
        }
    }

    // ---- 5) Fade-in, ganancia y normalización ----
    {
        const int M = (int) c[0].size();
        const float gainLin = Decibels::decibelsToGain (gainDb);
        const double expo = std::pow (4.0, (double) curve);
        float peak = 0.f;

        for (int i = 0; i < M; ++i)
        {
            const double t = (double) i / (double) M;
            float m = (float) ((1.0 - fade) + fade * std::pow (t, expo));
            const int fromEnd = M - 1 - i;
            if (fromEnd < 256) m *= (float) fromEnd / 256.f;
            if (i < 32)        m *= (float) i / 32.f;
            m *= gainLin;
            for (size_t ch = 0; ch < 2; ++ch)
            {
                c[ch][(size_t) i] *= m;
                peak = jmax (peak, std::abs (c[ch][(size_t) i]));
            }
        }

        if (peak > 0.98f)
        {
            const float s = 0.98f / peak;
            for (auto& v : c) for (auto& x : v) x *= s;
        }
    }

    // ---- 6) Publicar ----
    const int M = (int) c[0].size();
    auto clip = std::make_shared<Clip>();
    clip->sampleRate = sr;
    clip->audio.setSize (2, M);
    for (int ch = 0; ch < 2; ++ch)
        clip->audio.copyFrom (ch, 0, c[(size_t) ch].data(), M);
    computePeaks (clip->audio, M, 900, clip->peaks);

    lastRenderBpm = hostBpm.load();
    exportDirty = true;
    publish (clip);
}

void RaizerProcessor::publish (std::shared_ptr<const Clip> c)
{
    const int len = c != nullptr ? c->audio.getNumSamples() : 0;
    std::shared_ptr<const Clip> old;
    {
        const SpinLock::ScopedLockType l (clipLock);
        old = currentClip;
        currentClip = std::move (c);
    }
    clipLength.store (len);
    if (old != nullptr) retired.push_back (std::move (old));   // se libera en el hilo de mensajes, nunca en el de audio
}

std::shared_ptr<const Clip> RaizerProcessor::getClip() const
{
    const SpinLock::ScopedLockType l (clipLock);
    return currentClip;
}

void RaizerProcessor::timerCallback()
{
    if (recState.load() == RecState::Idle)
    {
        if (apvts.getRawParameterValue ("gateOn")->load() > 0.5f
            && std::abs (hostBpm.load() - lastRenderBpm) > 0.5 && recWritePos.load() > 64)
            renderRequested = true;

        if (renderRequested.exchange (false))
            renderClip();
    }

    retired.erase (std::remove_if (retired.begin(), retired.end(),
                                   [] (const std::shared_ptr<const Clip>& p) { return p.use_count() == 1; }),
                   retired.end());
}

//==============================================================================
void RaizerProcessor::startRecording()
{
    stopPlayback();
    recWritePos.store (0);
    selA.store (0.f); selB.store (1.f);
    backupLen.store (0);
    ++takeVersion;
    const bool wait = apvts.getRawParameterValue ("waitSignal")->load() > 0.5f;
    recState.store (wait ? RecState::Armed : RecState::Recording);
}

void RaizerProcessor::stopRecording()
{
    if (recState.load() == RecState::Idle) return;
    recState.store (RecState::Idle);
    ++takeVersion;
    if (recWritePos.load() > 64) renderRequested = true;
}

void RaizerProcessor::toggleRecord()
{
    if (recState.load() == RecState::Idle) startRecording();
    else                                   stopRecording();
}

void RaizerProcessor::startPlayback()
{
    if (! hasClip()) return;
    playPos.store (0);
    playing.store (true);
}

void RaizerProcessor::stopPlayback()   { playing.store (false); }
void RaizerProcessor::togglePlayback() { if (playing.load()) stopPlayback(); else startPlayback(); }

void RaizerProcessor::clearAll()
{
    stopPlayback();
    recState.store (RecState::Idle);
    recWritePos.store (0);
    selA.store (0.f); selB.store (1.f);
    backupLen.store (0);
    ++takeVersion;
    renderRequested = false;
    publish (nullptr);
}

//==============================================================================
// Selección sobre la toma cruda
int RaizerProcessor::getTakeSamples() const
{
    if (recState.load() != RecState::Idle) return 0;
    return jmax (0, jmin (recWritePos.load(), recBuffer.getNumSamples()));
}

void RaizerProcessor::getSelectionSamples (int totalLen, int& s0, int& s1) const
{
    const float a = jlimit (0.f, 1.f, selA.load());
    const float b = jlimit (0.f, 1.f, selB.load());
    s0 = jlimit (0, jmax (0, totalLen - 1), roundToInt (a * (float) totalLen));
    s1 = jlimit (s0, totalLen, roundToInt (b * (float) totalLen));
}

void RaizerProcessor::setSelection (float a, float b)
{
    a = jlimit (0.f, 1.f, a);
    b = jlimit (0.f, 1.f, b);
    if (b < a) std::swap (a, b);

    // longitud mínima: 64 muestras (y nunca menos de un 0,4 % de la toma)
    const int len = getTakeSamples();
    const float minLen = jmin (1.f, jmax (0.004f, 64.f / (float) jmax (1, len)));
    if (b - a < minLen)
    {
        if (a + minLen <= 1.f) b = a + minLen;
        else                   { b = 1.f; a = 1.f - minLen; }
    }
    selA.store (a);
    selB.store (b);
}

void RaizerProcessor::commitSelection() { renderRequested = true; }

void RaizerProcessor::selectAll()
{
    selA.store (0.f);
    selB.store (1.f);
    renderRequested = true;
}

bool RaizerProcessor::trimToSelection()
{
    if (recState.load() != RecState::Idle) return false;
    const int len = getTakeSamples();
    if (len < 64) return false;

    int s0 = 0, s1 = len;
    getSelectionSamples (len, s0, s1);
    const int newLen = s1 - s0;
    if (newLen < 64 || newLen >= len) return false;      // nada que recortar

    // copia para poder deshacer
    trimBackup.setSize (2, len, false, false, true);
    for (int ch = 0; ch < 2; ++ch)
        trimBackup.copyFrom (ch, 0, recBuffer, ch, 0, len);
    backupSelA = selA.load();
    backupSelB = selB.load();

    // mueve la selección al principio del buffer (memmove: las zonas se solapan)
    for (int ch = 0; ch < 2; ++ch)
    {
        float* d = recBuffer.getWritePointer (ch);
        std::memmove (d, d + s0, sizeof (float) * (size_t) newLen);
    }

    recWritePos.store (newLen);
    backupLen.store (len);
    selA.store (0.f);
    selB.store (1.f);
    ++takeVersion;
    renderRequested = true;
    return true;
}

bool RaizerProcessor::undoTrim()
{
    const int len = backupLen.load();
    if (recState.load() != RecState::Idle || len <= 0 || len > recBuffer.getNumSamples()
        || trimBackup.getNumSamples() < len)
        return false;

    for (int ch = 0; ch < 2; ++ch)
        recBuffer.copyFrom (ch, 0, trimBackup, ch, 0, len);

    recWritePos.store (len);
    selA.store (backupSelA);
    selB.store (backupSelB);
    backupLen.store (0);
    ++takeVersion;
    renderRequested = true;
    return true;
}

float RaizerProcessor::getPlayProgress() const
{
    const int len = clipLength.load();
    return len > 0 ? jlimit (0.f, 1.f, (float) playPos.load() / (float) len) : 0.f;
}

//==============================================================================
bool RaizerProcessor::writeWav (const Clip& c, const File& f)
{
    f.deleteFile();
    std::unique_ptr<FileOutputStream> os (f.createOutputStream());
    if (os == nullptr) return false;

    WavAudioFormat wav;
    std::unique_ptr<AudioFormatWriter> w (wav.createWriterFor (os.get(), c.sampleRate, 2, 24, {}, 0));
    if (w == nullptr) return false;

    os.release();   // el writer es ahora dueño del stream
    return w->writeFromAudioSampleBuffer (c.audio, 0, c.audio.getNumSamples());
}

File RaizerProcessor::exportClipToFile()
{
    auto c = getClip();
    if (c == nullptr) return {};
    if (exportDirty == false && exportFile.existsAsFile()) return exportFile;

    auto dir = File::getSpecialLocation (File::userDocumentsDirectory).getChildFile ("Raizer");
    if (! dir.createDirectory().wasOk()) return {};

    auto f = dir.getChildFile ("Raizer_" + Time::getCurrentTime().formatted ("%Y%m%d_%H%M%S") + ".wav");
    if (! writeWav (*c, f)) return {};

    exportFile = f;
    exportDirty = false;
    return f;
}

bool RaizerProcessor::saveClipTo (const File& destination)
{
    auto c = getClip();
    return c != nullptr && writeWav (*c, destination);
}

//==============================================================================
AudioProcessorEditor* RaizerProcessor::createEditor() { return new RaizerEditor (*this); }

void RaizerProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void RaizerProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new RaizerProcessor(); }
