#pragma once
#include <juce_audio_basics/juce_audio_basics.h>

struct VoiceSettings
{
    float decaySec = 0.0f;   // 0 = decaimiento natural del sample
    float damping  = 1.0f;   // coeficiente lowpass (1 = abierto)
    float detune   = 0.0f;   // en cents
    float vibRate  = 0.0f;   // Hz
    bool  palmMute = false;
};

class AfroSamplerSound : public juce::SynthesiserSound
{
public:
    AfroSamplerSound (juce::AudioBuffer<float>&& d, double sr, int root, int vel, int roundRobin)
        : data (std::move (d)), sourceRate (sr), rootNote (root), layer (vel), rr (roundRobin),
          lowNote (root), highNote (root) {}

    bool appliesToNote (int n) override    { return n >= lowNote && n <= highNote; }
    bool appliesToChannel (int) override   { return true; }

    juce::AudioBuffer<float> data;   // incluye 1 sample extra de guarda
    double sourceRate;
    int rootNote, layer, rr, lowNote, highNote;
};

class AfroSamplerVoice : public juce::SynthesiserVoice
{
public:
    explicit AfroSamplerVoice (const VoiceSettings& s) : settings (s) {}

    bool canPlaySound (juce::SynthesiserSound* s) override { return dynamic_cast<AfroSamplerSound*> (s) != nullptr; }

    void startNote (int note, float velocity, juce::SynthesiserSound* s, int wheel) override
    {
        const auto& snd = *static_cast<AfroSamplerSound*> (s);
        const double sr = getSampleRate();
        posA = posB = 0.0;
        baseRatio = std::pow (2.0, (note - snd.rootNote) / 12.0) * snd.sourceRate / sr;
        gain = 0.25f + 0.75f * velocity;
        amp = 1.0f;
        const float decay  = settings.palmMute ? 0.18f : settings.decaySec;
        decayCoef = decay > 0.0f ? (float) std::exp (-1.0 / (decay * sr)) : 1.0f;
        damping = settings.palmMute ? 0.18f : settings.damping;
        detune = settings.detune;
        lp[0] = lp[1] = 0.0f;
        lfoPhase = 0.0;
        pitchWheelMoved (wheel);
        adsr.setSampleRate (sr);
        adsr.setParameters ({ 0.002f, 0.0f, 1.0f, settings.palmMute ? 0.03f : 0.15f });
        adsr.noteOn();
    }

    void stopNote (float, bool allowTailOff) override
    {
        if (allowTailOff) adsr.noteOff();
        else { adsr.reset(); clearCurrentNote(); }
    }

    void pitchWheelMoved (int v) override { bend = std::pow (2.0, ((v - 8192) / 8192.0) * 2.0 / 12.0); }
    void controllerMoved (int, int) override {}

    using juce::SynthesiserVoice::renderNextBlock;

    void renderNextBlock (juce::AudioBuffer<float>& out, int start, int num) override
    {
        auto* snd = static_cast<AfroSamplerSound*> (getCurrentlyPlayingSound().get());
        if (snd == nullptr) return;

        const int length = snd->data.getNumSamples() - 1;
        const int srcChans = snd->data.getNumChannels();
        const bool doubled = detune > 0.0f;
        const double detuneRatio = std::pow (2.0, detune / 1200.0);
        const double lfoInc = settings.vibRate / getSampleRate();

        for (int i = start; i < start + num; ++i)
        {
            if (posA >= length) { adsr.reset(); clearCurrentNote(); return; }

            const float env = adsr.getNextSample() * amp * gain;

            for (int ch = 0; ch < out.getNumChannels(); ++ch)
            {
                const float* src = snd->data.getReadPointer (juce::jmin (ch, srcChans - 1));
                float x = read (src, posA);
                if (doubled) x = 0.7f * (x + (posB < length ? read (src, posB) : 0.0f));
                lp[ch & 1] += damping * (x - lp[ch & 1]);
                out.addSample (ch, i, lp[ch & 1] * env);
            }

            double vib = 1.0;
            if (settings.vibRate > 0.0f)   // profundidad +-15 cents
            {
                vib += 0.0087 * std::sin (juce::MathConstants<double>::twoPi * lfoPhase);
                lfoPhase = std::fmod (lfoPhase + lfoInc, 1.0);
            }

            const double step = baseRatio * bend * vib;
            posA += step;
            posB += step * detuneRatio;
            amp *= decayCoef;

            if (! adsr.isActive() || amp < 0.001f) { adsr.reset(); clearCurrentNote(); return; }
        }
    }

private:
    static float read (const float* d, double pos)
    {
        const int i = (int) pos;
        const float f = (float) (pos - i);
        return d[i] + f * (d[i + 1] - d[i]);
    }

    const VoiceSettings& settings;
    juce::ADSR adsr;
    double posA = 0, posB = 0, baseRatio = 1, bend = 1, lfoPhase = 0;
    float gain = 1, amp = 1, decayCoef = 1, damping = 1, detune = 0, lp[2] {};
};

// Elige UNA muestra por nota: capa de velocidad + round robin
class AfroSynth : public juce::Synthesiser
{
public:
    void noteOn (int channel, int note, float velocity) override
    {
        const juce::ScopedLock sl (lock);
        const int layer = velocity <= 0.4f ? 0 : (velocity <= 0.75f ? 1 : 2);
        const int wantedRR = nextRR[(size_t) note];
        AfroSamplerSound* best = nullptr;
        int bestScore = 1000;

        for (auto* s : sounds)
        {
            auto* a = static_cast<AfroSamplerSound*> (s);
            if (! a->appliesToNote (note)) continue;
            const int score = std::abs (a->layer - layer) * 10 + (a->rr != wantedRR ? 1 : 0);
            if (score < bestScore) { best = a; bestScore = score; }
        }

        if (best == nullptr) return;
        nextRR[(size_t) note] ^= 1;

        for (auto* v : voices)
            if (v->getCurrentlyPlayingNote() == note && v->isPlayingChannel (channel))
                stopVoice (v, 1.0f, true);

        startVoice (findFreeVoice (best, channel, note, true), best, channel, note, velocity);
    }

private:
    std::array<int, 128> nextRR {};
};
