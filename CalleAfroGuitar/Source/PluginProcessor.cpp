#include "PluginProcessor.h"
#include "BinaryData.h"

namespace
{
    struct Preset { float tone, chorus, delay, reverb, vibrato, decay, damping, detune; };
    const juce::StringArray presetNames { "Lagos Clean", "Palm Mute Afro", "Highlife",
                                          "Amapiano Pluck", "Soul Guitar", "Detuned Vibe" };
    const Preset presets[] {
        { 12000.f, .20f, .15f, .20f, 0.0f, 0.00f, 1.00f,  0.f },
        {  3500.f, .05f, .10f, .10f, 0.0f, 0.18f, 0.20f,  0.f },
        { 15000.f, .35f, .25f, .18f, 0.0f, 0.90f, 1.00f,  0.f },
        {  8000.f, .15f, .30f, .30f, 0.0f, 0.30f, 0.60f,  0.f },
        {  5000.f, .25f, .12f, .35f, 4.5f, 0.00f, 0.55f,  0.f },
        {  7000.f, .55f, .22f, .30f, 2.0f, 0.00f, 0.70f, 14.f } };

    constexpr int pattern[8] { 1, 0, 1, 1, 0, 1, 0, 1 };
}

juce::AudioProcessorValueTreeState::ParameterLayout CalleAfroGuitarProcessor::createLayout()
{
    using F = juce::AudioParameterFloat;
    using C = juce::AudioParameterChoice;
    using ID = juce::ParameterID;
    juce::AudioProcessorValueTreeState::ParameterLayout p;

    auto unit = [&p] (const char* id, const char* name, float def)
    {
        p.add (std::make_unique<F> (ID { id, 1 }, name, juce::NormalisableRange<float> (0.f, 1.f), def));
    };

    p.add (std::make_unique<C> (ID { "preset", 1 }, "Preset", presetNames, 0));
    unit ("volume", "Volume", 0.8f);
    p.add (std::make_unique<F> (ID { "tone", 1 }, "Tone",
           juce::NormalisableRange<float> (200.f, 20000.f, 1.f, 0.3f), 12000.f));
    unit ("chorus", "Chorus Mix", 0.2f);
    unit ("delayMix", "Delay Mix", 0.15f);
    p.add (std::make_unique<C> (ID { "delayTime", 1 }, "Delay Time", juce::StringArray { "1/8", "1/8.", "1/4" }, 1));
    unit ("reverb", "Reverb Mix", 0.2f);
    p.add (std::make_unique<F> (ID { "vibrato", 1 }, "Vibrato Rate",
           juce::NormalisableRange<float> (0.f, 10.f, 0.01f), 0.f));
    p.add (std::make_unique<juce::AudioParameterBool> (ID { "afro", 1 }, "Afro Pattern", false));
    p.add (std::make_unique<C> (ID { "scale", 1 }, "Scale",
           juce::StringArray { "Off", "F#m", "C#m", "Am", "Gm", "Dm" }, 0));
    p.add (std::make_unique<C> (ID { "root", 1 }, "Root Note",
           juce::StringArray { "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 0));
    return p;
}

CalleAfroGuitarProcessor::CalleAfroGuitarProcessor()
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    for (int i = 0; i < 16; ++i)
        synth.addVoice (new AfroSamplerVoice (voiceSettings));

    loadSamples();
    apvts.addParameterListener ("preset", this);
}

CalleAfroGuitarProcessor::~CalleAfroGuitarProcessor()
{
    apvts.removeParameterListener ("preset", this);
    cancelPendingUpdate();
}

void CalleAfroGuitarProcessor::loadSamples()
{
    juce::WavAudioFormat wav;
    std::vector<AfroSamplerSound*> loaded;

    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        const juce::String file (BinaryData::originalFilenames[i]);
        if (! file.endsWithIgnoreCase (".wav")) continue;

        const auto parts = juce::StringArray::fromTokens (file.upToLastOccurrenceOf (".", false, false), "_", "");
        if (parts.size() != 3) continue;

        const int note  = parts[0].getIntValue();
        const int layer = juce::StringArray { "soft", "medium", "hard" }.indexOf (parts[1], true);
        const int rr    = parts[2].getIntValue() - 1;
        if (note < 36 || note > 84 || layer < 0 || rr < 0 || rr > 1) continue;

        int size = 0;
        const char* bytes = BinaryData::getNamedResource (BinaryData::namedResourceList[i], size);
        std::unique_ptr<juce::AudioFormatReader> reader (
            wav.createReaderFor (new juce::MemoryInputStream (bytes, (size_t) size, false), true));
        if (reader == nullptr) continue;

        const int length = (int) juce::jmin (reader->lengthInSamples, (juce::int64) (reader->sampleRate * 30.0));
        juce::AudioBuffer<float> data (juce::jmin (2, (int) reader->numChannels), length + 1);
        data.clear();
        reader->read (&data, 0, length, 0, true, true);

        loaded.push_back (new AfroSamplerSound (std::move (data), reader->sampleRate, note, layer, rr));
    }

    // Reparte las notas sin sample entre las raices mas cercanas
    for (int n = 36; n <= 84; ++n)
    {
        int nearest = -1;
        for (auto* s : loaded)
            if (nearest < 0 || std::abs (s->rootNote - n) < std::abs (nearest - n))
                nearest = s->rootNote;

        for (auto* s : loaded)
            if (s->rootNote == nearest)
            {
                s->lowNote  = juce::jmin (s->lowNote, n);
                s->highNote = juce::jmax (s->highNote, n);
            }
    }

    for (auto* s : loaded)
        synth.addSound (s);
}

void CalleAfroGuitarProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sr = sampleRate;
    synth.setCurrentPlaybackSampleRate (sr);
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) samplesPerBlock, 2 };

    toneFilter.prepare (spec);
    toneFilter.setType (juce::dsp::StateVariableTPTFilterType::lowpass);
    chorus.prepare (spec);
    chorus.setRate (0.8f);
    chorus.setDepth (0.25f);
    chorus.setCentreDelay (8.0f);
    chorus.setFeedback (0.0f);
    delay.prepare (spec);
    delay.setMaximumDelayInSamples ((int) (sr * 3.0));
    delaySamples.reset (sr, 0.1);
    delaySamples.setCurrentAndTargetValue ((float) (sr * 0.375));
    reverb.prepare (spec);
    master.prepare (spec);
    master.setRampDurationSeconds (0.02);
    held.fill (0);
    gateLeft = 0;
}

int CalleAfroGuitarProcessor::snapToScale (int note) const
{
    const int scale = (int) value ("scale");
    if (scale == 0) return note;

    static constexpr int tonics[] { 6, 1, 9, 7, 2 };            // F#, C#, A, G, D
    const int rootChoice = (int) value ("root");
    const int tonic = rootChoice == 0 ? tonics[scale - 1] : rootChoice - 1;
    static constexpr bool minorScale[12] { 1,0,1,1,0,1,0,1,1,0,1,0 };

    while (! minorScale[(note - tonic + 120) % 12]) --note;
    return note < 36 ? note + 12 : note;
}

void CalleAfroGuitarProcessor::runSequencer (const juce::MidiBuffer& in, juce::MidiBuffer& out, int numSamples)
{
    const bool afro = value ("afro") > 0.5f;
    if (afro != afroWasOn)
    {
        synth.allNotesOff (0, true);
        held.fill (0);
        gateLeft = 0;
        afroWasOn = afro;
    }

    bool playing = false;
    double hostPpq = 0.0;
    if (auto* head = getPlayHead())
        if (auto pos = head->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = *b;
            if (auto p = pos->getPpqPosition(); p && pos->getIsPlaying()) { playing = true; hostPpq = *p; }
        }

    const double ppqPerSample = bpm / (60.0 * sr);
    auto anyHeld = [this] { return std::any_of (held.begin(), held.end(), [] (auto v) { return v > 0; }); };
    auto event = in.begin();

    for (int i = 0; i < numSamples; ++i)
    {
        for (; event != in.end() && (*event).samplePosition <= i; ++event)
        {
            auto m = (*event).getMessage();

            if (m.isNoteOn())
            {
                const int n = m.getNoteNumber();
                if (afro && ! playing && ! anyHeld())   // transporte parado: arranca ya
                {
                    internalPpq = -i * ppqPerSample;
                    lastStep = std::numeric_limits<juce::int64>::min();
                }
                mapped[(size_t) n] = snapToScale (n);
                if (afro) held[(size_t) mapped[(size_t) n]] = m.getVelocity();
                else      out.addEvent (juce::MidiMessage::noteOn (m.getChannel(), mapped[(size_t) n], m.getVelocity()), i);
            }
            else if (m.isNoteOff())
            {
                const int n = mapped[(size_t) m.getNoteNumber()];
                if (afro) held[(size_t) n] = 0;
                else      out.addEvent (juce::MidiMessage::noteOff (m.getChannel(), n), i);
            }
            else
            {
                if (m.isAllNotesOff() || m.isAllSoundOff()) held.fill (0);
                out.addEvent (m, i);
            }
        }

        if (! afro) continue;

        if (gateLeft > 0 && --gateLeft == 0)
            for (int n = 0; n < 128; ++n)
                out.addEvent (juce::MidiMessage::noteOff (1, n), i);

        const double ppq = (playing ? hostPpq : internalPpq) + i * ppqPerSample;
        const auto step = (juce::int64) std::floor (ppq * 4.0 + 1.0e-6);
        if (step == lastStep) continue;
        lastStep = step;

        if (pattern[((step % 8) + 8) % 8] == 0 || ! anyHeld()) continue;

        for (int n = 0; n < 128; ++n)
            if (held[(size_t) n] > 0)
                out.addEvent (juce::MidiMessage::noteOn (1, n, held[(size_t) n]), i);

        gateLeft = juce::jmax (1, (int) (0.15 / ppqPerSample));
    }

    internalPpq += numSamples * ppqPerSample;
}

void CalleAfroGuitarProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int num = buffer.getNumSamples();
    buffer.clear();
    keyboardState.processNextMidiBuffer (midi, 0, num, true);

    const auto& preset = presets[(int) value ("preset")];
    voiceSettings = { preset.decay, preset.damping, preset.detune, value ("vibrato"), value ("afro") > 0.5f };

    juce::MidiBuffer processed;
    runSequencer (midi, processed, num);

    // 1. Sampler
    synth.renderNextBlock (buffer, processed, 0, num);

    juce::dsp::AudioBlock<float> block (buffer);
    juce::dsp::ProcessContextReplacing<float> context (block);

    // 2. Tone  3. Chorus
    toneFilter.setCutoffFrequency (juce::jmin (value ("tone"), (float) sr * 0.45f));
    toneFilter.process (context);
    chorus.setMix (value ("chorus"));
    chorus.process (context);

    // 4. Delay ping pong
    static constexpr double beats[] { 0.5, 0.75, 1.0 };
    delaySamples.setTargetValue ((float) juce::jmin (sr * 2.99, beats[(int) value ("delayTime")] * 60.0 / bpm * sr));
    const float mix = value ("delayMix");
    auto* left  = buffer.getWritePointer (0);
    auto* right = buffer.getWritePointer (1);

    for (int i = 0; i < num; ++i)
    {
        const float time = delaySamples.getNextValue();
        const float dl = delay.popSample (0, time);
        const float dr = delay.popSample (1, time);
        delay.pushSample (0, 0.5f * (left[i] + right[i]) + 0.4f * dr);
        delay.pushSample (1, 0.4f * dl);
        left[i]  += mix * dl;
        right[i] += mix * dr;
    }

    // 5. Reverb  6. Master
    const float wet = value ("reverb");
    reverb.setParameters ({ 0.6f, 0.4f, wet * 0.4f, 0.5f * (1.0f - 0.5f * wet), 1.0f });
    reverb.process (context);
    master.setGainLinear (value ("volume"));
    master.process (context);
}

void CalleAfroGuitarProcessor::handleAsyncUpdate()
{
    const int index = (int) value ("preset");
    if (index == lastPreset) return;
    lastPreset = index;

    const auto& p = presets[index];
    auto set = [this] (const char* id, float v)
    {
        auto* param = apvts.getParameter (id);
        param->setValueNotifyingHost (param->convertTo0to1 (v));
    };
    set ("tone", p.tone);
    set ("chorus", p.chorus);
    set ("delayMix", p.delay);
    set ("reverb", p.reverb);
    set ("vibrato", p.vibrato);
}

void CalleAfroGuitarProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, dest);
}

void CalleAfroGuitarProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
            lastPreset = (int) value ("preset");   // no pisar los knobs guardados
        }
}


juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new CalleAfroGuitarProcessor();
}
