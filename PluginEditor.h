#pragma once
#include "PluginProcessor.h"

struct CalleLook : juce::LookAndFeel_V4
{
    CalleLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool, bool) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool, bool) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
};

class CalleEditor : public juce::AudioProcessorEditor
{
public:
    explicit CalleEditor (CalleAfroGuitarProcessor&);
    ~CalleEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    using Apvts = juce::AudioProcessorValueTreeState;
    CalleLook look;
    juce::Image background;
    juce::Slider knobs[6], master;
    juce::TextButton presetButtons[6], prev, next;
    juce::ToggleButton afro { "AFRO PATTERN" };
    juce::ComboBox scale, root, delayTime;
    juce::Label title;
    juce::MidiKeyboardComponent keyboard;

    std::unique_ptr<Apvts::SliderAttachment> knobLinks[6], masterLink;
    std::unique_ptr<Apvts::ButtonAttachment> afroLink;
    std::unique_ptr<Apvts::ComboBoxAttachment> scaleLink, rootLink, delayLink;
    std::unique_ptr<juce::ParameterAttachment> presetLink;
    int currentPreset = 0;
};
