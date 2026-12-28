#include "PluginEditor.h"
#include "BinaryData.h"

namespace
{
    const juce::Colour orange (0xffff8a2a), dark (0xff17110d), cream (0xfff5e6d0);
    // Coordenadas sobre la imagen original (2096 px de ancho) llevadas a 900 px
    juce::Rectangle<int> area (int x, int y, int w, int h)
    {
        constexpr float s = 900.0f / 2096.0f;
        return juce::Rectangle<float> (x * s, y * s, w * s, h * s).toNearestInt();
    }
}

CalleLook::CalleLook()
{
    setColour (juce::ComboBox::backgroundColourId, dark);
    setColour (juce::ComboBox::outlineColourId, orange.withAlpha (0.5f));
    setColour (juce::ComboBox::textColourId, cream);
    setColour (juce::ComboBox::arrowColourId, orange);
    setColour (juce::PopupMenu::backgroundColourId, dark);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, orange);
    setColour (juce::Slider::textBoxTextColourId, orange);
    setColour (juce::Slider::textBoxBackgroundColourId, dark);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::trackColourId, orange);
    setColour (juce::Slider::thumbColourId, orange);
    setColour (juce::Slider::backgroundColourId, juce::Colour (0xff3a2c20));
}

void CalleLook::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                  float start, float end, juce::Slider&)
{
    auto box = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float r = juce::jmin (box.getWidth(), box.getHeight()) * 0.5f;
    const auto c = box.getCentre();
    const float angle = start + pos * (end - start);
    g.setColour (dark);
    g.fillEllipse (c.x - r, c.y - r, r * 2, r * 2);
    juce::Path arc;
    arc.addCentredArc (c.x, c.y, r - 2, r - 2, 0, start, angle, true);
    g.setColour (orange);
    g.strokePath (arc, juce::PathStrokeType (3.0f));
    g.setColour (juce::Colour (0xff2b221b));
    g.fillEllipse (c.x - r + 6, c.y - r + 6, (r - 6) * 2, (r - 6) * 2);
    g.setColour (cream);
    g.drawLine ({ c.getPointOnCircumference (r * 0.3f, angle), c.getPointOnCircumference (r - 8, angle) }, 2.0f);
}

void CalleLook::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool, bool)
{
    if (b.getButtonText().isEmpty()) return;   // flechas: zona invisible
    g.setColour (b.getToggleState() ? orange.darker (0.2f) : dark);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 4.0f);
}

void CalleLook::drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool)
{
    const auto parts = juce::StringArray::fromTokens (b.getButtonText(), "|", "");
    if (parts.size() != 3) return;
    auto r = b.getLocalBounds().reduced (7, 0);
    g.setColour (cream);
    g.setFont (juce::FontOptions (11.0f));
    g.drawText (parts[0], r.removeFromLeft (22), juce::Justification::centredLeft);
    g.drawText (parts[1], r, juce::Justification::centredLeft);
    g.setFont (juce::FontOptions (8.0f));
    g.drawText (parts[2], r, juce::Justification::centredRight);
}

void CalleLook::drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    const bool on = b.getToggleState();
    g.setColour (on ? orange : dark);
    g.fillRoundedRectangle (b.getLocalBounds().toFloat(), 8.0f);
    g.setColour (orange);
    g.drawRoundedRectangle (b.getLocalBounds().toFloat().reduced (1), 8.0f, 1.5f);
    g.setColour (on ? juce::Colours::black : cream);
    g.setFont (juce::FontOptions (14.0f, juce::Font::bold));
    g.drawText (b.getButtonText() + (on ? "  ON" : "  OFF"), b.getLocalBounds(), juce::Justification::centred);
}

CalleEditor::CalleEditor (CalleAfroGuitarProcessor& p)
    : AudioProcessorEditor (p),
      keyboard (p.keyboardState, juce::MidiKeyboardComponent::horizontalKeyboard)
{
    setLookAndFeel (&look);
    background = juce::ImageCache::getFromMemory (BinaryData::fondo_jpg, BinaryData::fondo_jpgSize);

    const char* ids[] { "volume", "tone", "chorus", "delayMix", "reverb", "vibrato" };
    for (int i = 0; i < 6; ++i)
    {
        auto& k = knobs[i];
        k.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        k.setTextBoxStyle (juce::Slider::TextBoxBelow, true, 44, 14);
        addAndMakeVisible (k);
        knobLinks[i] = std::make_unique<Apvts::SliderAttachment> (p.apvts, ids[i], k);
        k.textFromValueFunction = [i] (double v)
        {
            if (i == 1) return juce::String (v / 1000.0, 1) + " k";
            if (i == 5) return juce::String (v, 1) + " Hz";
            return juce::String (juce::roundToInt (v * 100.0));
        };
        k.updateText();
    }

    master.setSliderStyle (juce::Slider::LinearHorizontal);
    master.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    addAndMakeVisible (master);
    masterLink = std::make_unique<Apvts::SliderAttachment> (p.apvts, "volume", master);

    const char* labels[] { "01|Lagos Clean|AFROBEATS", "02|Palm Mute Afro|PERCUSSIVE", "03|Highlife|MELODIC",
                           "04|Amapiano Pluck|PLUCK", "05|Soul Guitar|SOULFUL", "06|Detuned Vibe|LO-FI" };
    for (int i = 0; i < 6; ++i)
    {
        presetButtons[i].setButtonText (labels[i]);
        presetButtons[i].onClick = [this, i] { presetLink->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (presetButtons[i]);
    }
    prev.onClick = [this] { presetLink->setValueAsCompleteGesture ((float) ((currentPreset + 5) % 6)); };
    next.onClick = [this] { presetLink->setValueAsCompleteGesture ((float) ((currentPreset + 1) % 6)); };
    addAndMakeVisible (prev);
    addAndMakeVisible (next);

    title.setColour (juce::Label::backgroundColourId, dark);
    title.setColour (juce::Label::textColourId, cream);
    title.setFont (juce::FontOptions (19.0f, juce::Font::bold));
    addAndMakeVisible (title);

    scale.addItemList ({ "Scale: Off", "F# Minor", "C# Minor", "A Minor", "G Minor", "D Minor" }, 1);
    root.addItemList ({ "Auto", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }, 1);
    delayTime.addItemList ({ "Delay Time: 1/8", "Delay Time: 1/8.", "Delay Time: 1/4" }, 1);
    for (auto* c : { &scale, &root, &delayTime }) addAndMakeVisible (c);
    scaleLink = std::make_unique<Apvts::ComboBoxAttachment> (p.apvts, "scale", scale);
    rootLink  = std::make_unique<Apvts::ComboBoxAttachment> (p.apvts, "root", root);
    delayLink = std::make_unique<Apvts::ComboBoxAttachment> (p.apvts, "delayTime", delayTime);

    addAndMakeVisible (afro);
    afroLink = std::make_unique<Apvts::ButtonAttachment> (p.apvts, "afro", afro);

    presetLink = std::make_unique<juce::ParameterAttachment> (*p.apvts.getParameter ("preset"), [this] (float v)
    {
        currentPreset = juce::roundToInt (v);
        for (int i = 0; i < 6; ++i)
            presetButtons[i].setToggleState (i == currentPreset, juce::dontSendNotification);
        title.setText (juce::StringArray::fromTokens (presetButtons[currentPreset].getButtonText(), "|", "")[1],
                       juce::dontSendNotification);
    });
    presetLink->sendInitialUpdate();

    keyboard.setAvailableRange (36, 84);
    keyboard.setScrollButtonsVisible (false);
    keyboard.setKeyWidth (900.0f / 29.0f);
    addAndMakeVisible (keyboard);
    setSize (900, 550);
}

void CalleEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black);
    g.drawImage (background, juce::Rectangle<float> (0.0f, 0.0f, 900.0f, 508.0f));

    // Corrige "DIMMELO" en la imagen
    const auto credit = area (1652, 1056, 340, 26);
    g.setColour (dark);
    g.fillRect (credit);
    g.setColour (cream.withAlpha (0.7f));
    g.setFont (juce::FontOptions (8.0f));
    g.drawText (juce::String::fromUTF8 ("\xc2\xa9 DIMELO LEAL \xe2\x80\xa2 CALLE AFRO GUITAR"),
                credit, juce::Justification::centredLeft);
}

void CalleEditor::resized()
{
    const int centres[] { 685, 873, 1058, 1237, 1405, 1575 };
    for (int i = 0; i < 6; ++i)
    {
        knobs[i].setBounds (area (centres[i] - 60, 778, 120, 144));
        presetButtons[i].setBounds (area (109, 388 + i * 70, 420, 62));
    }
    prev.setBounds (area (105, 821, 40, 40));
    next.setBounds (area (425, 821, 40, 40));
    title.setBounds (area (596, 354, 370, 78));
    afro.setBounds (area (102, 991, 411, 73));
    scale.setBounds (area (560, 1015, 328, 46));
    delayTime.setBounds (area (932, 1015, 408, 45));
    root.setBounds (area (1382, 1015, 100, 45));
    master.setBounds (area (1650, 1018, 255, 30));
    keyboard.setBounds (0, 508, 900, 42);
}

juce::AudioProcessorEditor* CalleAfroGuitarProcessor::createEditor() { return new CalleEditor (*this); }
