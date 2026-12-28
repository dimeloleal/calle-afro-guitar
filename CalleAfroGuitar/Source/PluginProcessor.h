#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <juce_dsp/juce_dsp.h>
#include "AfroSampler.h"

class CalleAfroGuitarProcessor : public juce::AudioProcessor,
                                 private juce::AudioProcessorValueTreeState::Listener,
                                 private juce::AsyncUpdater
{
public:
    CalleAfroGuitarProcessor();
    ~CalleAfroGuitarProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
    }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override               { return true; }
    const juce::String getName() const override   { return "CALLE AFRO GUITAR"; }
    bool acceptsMidi() const override             { return true; }
    bool producesMidi() const override            { return false; }
    double getTailLengthSeconds() const override  { return 4.0; }
    int getNumPrograms() override                 { return 1; }
    int getCurrentProgram() override              { return 0; }
    void setCurrentProgram (int) override         {}
    const juce::String getProgramName (int) override            { return {}; }
    void changeProgramName (int, const juce::String&) override  {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;
    juce::MidiKeyboardState keyboardState;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void loadSamples();
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override;
    void runSequencer (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples);
    int  snapToScale (int note) const;
    float value (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    AfroSynth synth;
    VoiceSettings voiceSettings;

    juce::dsp::StateVariableTPTFilter<float> toneFilter;
    juce::dsp::Chorus<float> chorus;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::Linear> delay;
    juce::dsp::Reverb reverb;
    juce::dsp::Gain<float> master;
    juce::SmoothedValue<float> delaySamples;

    std::array<juce::uint8, 128> held {};  // velocidad de notas sostenidas
    std::array<int, 128> mapped {};        // nota de entrada -> nota en escala
    double sr = 44100.0, internalPpq = 0.0, bpm = 120.0;
    juce::int64 lastStep = std::numeric_limits<juce::int64>::min();
    int gateLeft = 0, lastPreset = 0;
    bool afroWasOn = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (CalleAfroGuitarProcessor)
};
