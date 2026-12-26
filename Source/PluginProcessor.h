#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>
#include "Engine/HarmonyEngine.h"

class HarmonyProcessor : public juce::AudioProcessor
{
public:
    HarmonyProcessor();
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Harmony Studio"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 3.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;
    juce::AudioProcessorParameter* getBypassParameter() const override { return apvts.getParameter ("bypass"); }

    static juce::AudioProcessorValueTreeState::ParameterLayout layout();
    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> meter[4] {}, outPeak { 0 }, f0 { 0 };
    std::atomic<int> detectedKey { 0 }; std::atomic<bool> detectedMinor { false };

private:
    float v (juce::StringRef id) const { return apvts.getRawParameterValue (id)->load(); }
    hs::Settings readSettings() const;
    hs::HarmonyEngine engine;
    juce::AudioBuffer<float> mono, wet;
    juce::Reverb reverb;
    juce::dsp::DelayLine<float, juce::dsp::DelayLineInterpolationTypes::None> echo { 192000 }, bypassLine { 16384 };
    double rate = 48000;
};
