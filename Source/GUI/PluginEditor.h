#pragma once
#include <juce_gui_extra/juce_gui_extra.h>
#include "../PluginProcessor.h"

struct NeonLook : juce::LookAndFeel_V4
{
    NeonLook();
    void drawRotarySlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider&) override;
};

// Todo se dibuja en 1536 x 1024 (como la referencia) y se escala.
class HarmonyCanvas : public juce::Component, private juce::Timer
{
public:
    explicit HarmonyCanvas (HarmonyProcessor&);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    juce::Slider& slider (const juce::String&, juce::Rectangle<int>, juce::Slider::SliderStyle);
    void combo (const juce::String&, juce::Rectangle<int>);
    void toggle (const juce::String&, const juce::String&, juce::Rectangle<int>);

    HarmonyProcessor& proc;
    juce::Image singer;
    juce::OwnedArray<juce::Slider> sliders;
    juce::OwnedArray<juce::ComboBox> combos;
    juce::OwnedArray<juce::TextButton> buttons;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::SliderAttachment> sa;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ComboBoxAttachment> ca;
    juce::OwnedArray<juce::AudioProcessorValueTreeState::ButtonAttachment> ba;
    float history[4][200] {}; int head = 0;
};

class HarmonyEditor : public juce::AudioProcessorEditor
{
public:
    explicit HarmonyEditor (HarmonyProcessor&);
    ~HarmonyEditor() override { setLookAndFeel (nullptr); }
    void resized() override;
private:
    NeonLook look;
    HarmonyCanvas canvas;
};
