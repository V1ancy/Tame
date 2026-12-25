#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
juce::String u8 (const char* s) { return juce::String::fromUTF8 (s); }

// French number format with a real minus sign: "−1,5"
juce::String num (float v, int decimals, bool plus = false)
{
    if (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals)) v = 0.0f;
    auto s = juce::String (std::abs (v), decimals).replaceCharacter ('.', ',');
    if (v < 0) return u8 ("\xe2\x88\x92") + s;
    return (plus && v > 0 ? "+" : "") + s;
}

float parseNum (const juce::String& t)
{
    auto s = t.replace (u8 ("\xe2\x88\x92"), "-").replaceCharacter (',', '.').retainCharacters ("+-.0123456789");
    return s.getFloatValue();
}
}

TameProcessor::TameProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

juce::AudioProcessorValueTreeState::ParameterLayout TameProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;

    auto thrAttr = AudioParameterFloatAttributes().withLabel ("dB")
                       .withStringFromValueFunction ([] (float v, int) { return num (v, 1) + " dB"; })
                       .withValueFromStringFunction ([] (const String& t) { return parseNum (t); });
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "threshold", 1 }, "Seuil", NormalisableRange<float> (-48.0f, 0.0f, 0.1f), -30.0f, thrAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "maxgr", 1 }, u8 ("R\xc3\xa9" "duction max"), NormalisableRange<float> (0.5f, 15.0f, 0.1f), 6.0f, thrAttr));

    auto freqAttr = AudioParameterFloatAttributes().withLabel ("Hz")
                        .withStringFromValueFunction ([] (float v, int) { return num (v / 1000.0f, 1) + " kHz"; })
                        .withValueFromStringFunction ([] (const String& t)
                        {
                            const float v = parseNum (t);
                            return t.containsIgnoreCase ("k") || v < 100.0f ? v * 1000.0f : v;
                        });
    NormalisableRange<float> freqRange (2000.0f, 16000.0f, 1.0f); freqRange.setSkewForCentre (5657.0f);   // log centre
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "freq", 1 }, u8 ("Fr\xc3\xa9quence"), freqRange, 6000.0f, freqAttr));

    auto attAttr = AudioParameterFloatAttributes().withLabel ("ms")
                       .withStringFromValueFunction ([] (float v, int) { return num (v, 1, true) + " ms"; })
                       .withValueFromStringFunction ([] (const String& t) { return parseNum (t); });
    NormalisableRange<float> attRange (-5.0f, 20.0f, 0.1f); attRange.setSkewForCentre (4.0f);
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { "attack", 1 }, "Attaque", attRange, 6.0f, attAttr));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "shape", 1 }, "Forme", StringArray { "Shelf", "Cloche" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { "stereo", 1 }, u8 ("St\xc3\xa9r\xc3\xa9o"), StringArray { u8 ("Li\xc3\xa9"), "M/S", "Side seul" }, 0));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "delta", 1 }, "Delta", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "bypass", 1 }, "Bypass", false));
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { "tips", 1 }, "Tips", true));
    return layout;
}

void TameProcessor::updateEngineParams()
{
    auto v = [this] (const char* id) { return (double) apvts.getRawParameterValue (id)->load(); };
    tame::Engine::Params p;
    p.threshold = v ("threshold");
    p.maxGrDb = v ("maxgr");
    p.freq = v ("freq");
    p.attackMs = v ("attack");
    p.shape = juce::jlimit (0, 1, (int) v ("shape"));
    p.stereo = juce::jlimit (0, 2, (int) v ("stereo"));
    p.delta = v ("delta") > 0.5;
    p.bypass = v ("bypass") > 0.5;
    engine.setParams (p);
}

void TameProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    updateEngineParams();
    setLatencySamples (engine.latency());
}

bool TameProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
        && layouts.getMainOutputChannelSet() == juce::AudioChannelSet::stereo();
}

void TameProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;
    updateEngineParams();
    // latency only exists with a negative attack (lookahead); tell the host when it changes
    if (engine.latency() != getLatencySamples()) setLatencySamples (engine.latency());
    engine.process (buffer.getWritePointer (0), buffer.getWritePointer (1), buffer.getNumSamples());
}

void TameProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("editorScale", uiScale, nullptr);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, dest);
}

void TameProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);
            uiScale = juce::jlimit (0.6f, 1.6f, (float) (double) state.getProperty ("editorScale", 1.0));
            // sessions saved before 1.2 had no maximum knob: they keep the 15 dB they were made with
            const bool old = ! state.getChildWithProperty ("id", "maxgr").isValid();
            apvts.replaceState (state);
            if (old) if (auto* m = apvts.getParameter ("maxgr")) m->setValueNotifyingHost (m->convertTo0to1 (15.0f));
        }
}

juce::StringArray TameProcessor::presetNames()
{
    return { u8 ("D\xc3\xa9" "faut"), "Master doux", "Sibilantes voix", "Hats et cymbales", "Vinyle (side)" };
}

void TameProcessor::applyPreset (int index)
{
    auto set = [this] (const juce::String& id, float value)
    {
        if (auto* prm = apvts.getParameter (id))
        {
            prm->beginChangeGesture();
            prm->setValueNotifyingHost (prm->convertTo0to1 (value));
            prm->endChangeGesture();
        }
    };

    // start from defaults (keeps Tips and Bypass as they are)
    for (auto* p : getParameters())
        if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (p))
            if (ranged->getParameterID() != "tips" && ranged->getParameterID() != "bypass")
            {
                ranged->beginChangeGesture();
                ranged->setValueNotifyingHost (ranged->getDefaultValue());
                ranged->endChangeGesture();
            }

    switch (index)
    {
        case 1: set ("threshold", -32.0f); set ("maxgr", 3.0f); set ("freq", 6000.0f); set ("attack", 8.0f); break;
        case 2: set ("threshold", -30.0f); set ("maxgr", 9.0f); set ("freq", 7000.0f); set ("attack", 0.0f); set ("shape", 1); break;
        case 3: set ("threshold", -34.0f); set ("maxgr", 6.0f); set ("freq", 8000.0f); set ("attack", 10.0f); break;
        case 4: set ("threshold", -36.0f); set ("maxgr", 9.0f); set ("freq", 5000.0f); set ("attack", -2.0f); set ("stereo", 2); break;
        default: break;
    }
}

void TameProcessor::selectAB (int slot)
{
    if (slot == currentAB) return;
    abState[currentAB] = apvts.copyState();
    if (abState[slot].isValid())
    {
        const bool tips = apvts.getRawParameterValue ("tips")->load() > 0.5f;
        apvts.replaceState (abState[slot].createCopy());
        if (auto* t = apvts.getParameter ("tips")) t->setValueNotifyingHost (tips ? 1.0f : 0.0f);
    }
    currentAB = slot;
}

void TameProcessor::copyToOtherSlot()
{
    abState[1 - currentAB] = apvts.copyState();
}

juce::AudioProcessorEditor* TameProcessor::createEditor() { return new TameEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new TameProcessor(); }
