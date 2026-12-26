#include "PluginProcessor.h"
#include "GUI/PluginEditor.h"
using APF = juce::AudioParameterFloat;
using APC = juce::AudioParameterChoice;
using APB = juce::AudioParameterBool;

juce::AudioProcessorValueTreeState::ParameterLayout HarmonyProcessor::layout()
{
    juce::AudioProcessorValueTreeState::ParameterLayout p;
    auto f = [&] (const juce::String& id, const juce::String& n, float lo, float hi, float def) {
        p.add (std::make_unique<APF> (juce::ParameterID { id, 1 }, n, juce::NormalisableRange<float> (lo, hi, 0.01f), def)); };
    auto b = [&] (const juce::String& id, const juce::String& n, bool def) {
        p.add (std::make_unique<APB> (juce::ParameterID { id, 1 }, n, def)); };
    auto c = [&] (const juce::String& id, const juce::String& n, juce::StringArray items, int def) {
        p.add (std::make_unique<APC> (juce::ParameterID { id, 1 }, n, items, def)); };

    const hs::Settings d;
    const juce::StringArray intervals { "Unisono", "3a arriba", "3a abajo", "5a arriba", "5a abajo", "6a arriba", "6a abajo", "8a arriba", "8a abajo" };
    for (int i = 0; i < 4; ++i) {
        const auto s = juce::String (i + 1), n = "Voz " + s + " ";
        b ("on" + s, n + "activa", true); b ("mute" + s, n + "mute", false); b ("solo" + s, n + "solo", false);
        f ("gain" + s, n + "volumen", -48, 12, d.part[i].gainDb);
        f ("pan" + s, n + "pan", -1, 1, d.part[i].pan);
        f ("form" + s, n + "formant", -4, 4, d.part[i].formant);
        if (i > 0) c ("int" + s, n + "intervalo", intervals, (int) d.part[i].interval);
    }
    c ("key", "Tonalidad", { "C","C#","D","Eb","E","F","F#","G","Ab","A","Bb","B" }, 0);
    c ("scale", "Escala", { "Mayor","Menor natural","Menor armonica","Menor melodica","Pentatonica mayor","Pentatonica menor","Blues","Cromatica" }, 0);
    b ("auto", "Tonalidad automatica", false); b ("choir", "Real Human Choir", false); b ("bypass", "Bypass", false);
    c ("layers", "Capas de coro", { "1", "2", "3" }, 1);
    f ("intensity", "Intensidad", 0, 1, 1);      f ("natural", "Naturalidad", 0, 1, 0.6f);
    f ("correct", "Correccion", 0, 1, 0.6f);     f ("htime", "Humanize Timing", 0, 1, 0.5f);
    f ("vibrato", "Vibrato", 0, 1, 0.4f);        f ("width", "Stereo Width", 0, 1.5f, 1);
    f ("conson", "Consonantes", 0, 1, 0.5f);     f ("reverb", "Reverb", 0, 1, 0.2f);
    f ("delay", "Delay", 0, 1, 0);               f ("drywet", "Dry/Wet", 0, 1, 1);
    f ("output", "Salida dB", -24, 12, 0);
    return p;
}

HarmonyProcessor::HarmonyProcessor()
    : AudioProcessor (BusesProperties().withInput ("In", juce::AudioChannelSet::stereo(), true)
                                       .withOutput ("Out", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "HS", layout()) {}

bool HarmonyProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    const auto in = l.getMainInputChannelSet();
    return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
        && (in == juce::AudioChannelSet::mono() || in == juce::AudioChannelSet::stereo());
}

void HarmonyProcessor::prepareToPlay (double sr, int block)
{
    rate = sr;
    engine.prepare (sr);
    setLatencySamples (engine.getLatency());
    const int n = juce::jmax (block, 8192);
    mono.setSize (1, n); wet.setSize (2, n);
    reverb.setSampleRate (sr); reverb.reset();
    const juce::dsp::ProcessSpec spec { sr, (juce::uint32) n, 2 };
    echo.prepare (spec); echo.reset();
    bypassLine.prepare (spec); bypassLine.reset();
    bypassLine.setDelay ((float) engine.getLatency());
}

hs::Settings HarmonyProcessor::readSettings() const
{
    hs::Settings s;
    static const char* const id[7][4] = {
        { "on1","on2","on3","on4" }, { "mute1","mute2","mute3","mute4" }, { "solo1","solo2","solo3","solo4" },
        { "gain1","gain2","gain3","gain4" }, { "pan1","pan2","pan3","pan4" },
        { "form1","form2","form3","form4" }, { "int1","int2","int3","int4" } };
    for (int i = 0; i < 4; ++i) {
        auto& q = s.part[i];
        q.on = v (id[0][i]) > 0.5f; q.mute = v (id[1][i]) > 0.5f; q.solo = v (id[2][i]) > 0.5f;
        q.gainDb = v (id[3][i]); q.pan = v (id[4][i]); q.formant = v (id[5][i]);
        if (i > 0) q.interval = (hs::Interval) (int) v (id[6][i]);
    }
    s.key = (int) v ("key"); s.scale = (hs::ScaleType) (int) v ("scale");
    s.autoKey = v ("auto") > 0.5f; s.choir = v ("choir") > 0.5f; s.layers = 1 + (int) v ("layers");
    s.intensity = v ("intensity"); s.humanPitch = v ("natural"); s.correction = v ("correct");
    s.humanTime = v ("htime"); s.vibrato = v ("vibrato"); s.width = v ("width");
    s.consonants = v ("conson"); s.dryWet = v ("drywet");
    return s;
}

void HarmonyProcessor::processBlock (juce::AudioBuffer<float>& buf, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int num = juce::jmin (buf.getNumSamples(), mono.getNumSamples());
    const int inCh = getTotalNumInputChannels();
    const bool bypass = v ("bypass") > 0.5f;

    mono.copyFrom (0, 0, buf, 0, 0, num);
    if (inCh > 1) { mono.addFrom (0, 0, buf, 1, 0, num); mono.applyGain (0, 0, num, 0.5f); }

    const auto s = readSettings();
    engine.process (mono.getReadPointer (0), wet.getWritePointer (0), wet.getWritePointer (1), num, s);

    juce::Reverb::Parameters rp;
    rp.wetLevel = v ("reverb") * 0.35f; rp.dryLevel = 0.5f; rp.roomSize = 0.55f; rp.damping = 0.5f;
    reverb.setParameters (rp);          // dryLevel 0.5 = ganancia unidad en juce::Reverb
    reverb.processStereo (wet.getWritePointer (0), wet.getWritePointer (1), num);

    const float amount = v ("delay") * 0.4f, out = juce::Decibels::decibelsToGain (v ("output"));
    echo.setDelay ((float) (0.32 * rate));
    float peak = 0;
    for (int ch = 0; ch < 2; ++ch) {
        auto* w = wet.getWritePointer (ch);
        auto* o = buf.getWritePointer (ch);
        const auto* src = buf.getReadPointer (ch < inCh ? ch : 0);
        for (int i = 0; i < num; ++i) {
            bypassLine.pushSample (ch, src[i]);
            const float original = bypassLine.popSample (ch);
            const float e = echo.popSample (ch);
            echo.pushSample (ch, w[i] + e * 0.3f);
            o[i] = bypass ? original : juce::jlimit (-1.0f, 1.0f, (w[i] + e * amount) * out);
            peak = juce::jmax (peak, std::abs (o[i]));
        }
    }
    for (int i = 0; i < 4; ++i) meter[i] = bypass ? 0.f : engine.level[i];
    outPeak = peak; f0 = engine.getF0();
    detectedKey = engine.getDetectedKey(); detectedMinor = engine.isDetectedMinor();
}

void HarmonyProcessor::getStateInformation (juce::MemoryBlock& m)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, m);
}
void HarmonyProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (juce::ValueTree::fromXml (*xml));
}
juce::AudioProcessorEditor* HarmonyProcessor::createEditor() { return new HarmonyEditor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HarmonyProcessor(); }
