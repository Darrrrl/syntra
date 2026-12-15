#include "ui/EffectSpecs.h"

#include "fx/Effects.h"

#include <map>

namespace syntra
{
namespace
{
    using PresetMap = std::map<juce::String, std::vector<EffectPreset>>;
    using SectionMap = std::map<juce::String, std::vector<SectionSpec>>;

    ControlSpec createMixSpec() { return {"mix", "Mix", "How much of the effect you hear: 0% is only the original, 100% only the effect"}; }
    ControlSpec createWetSpec() { return {"wet", "Wet", "How loud the effect is"}; }
    ControlSpec createDrySpec() { return {"dry", "Dry", "How loud the original sound is"}; }

    std::vector<SectionSpec> createModulationSections (const juce::String& depthHint, bool hasCentre)
    {
        const ControlSpec place = hasCentre ? ControlSpec{"centre", "Centre", "The pitch region the sweep moves around"}
                                            : ControlSpec{"delay", "Delay", "How far the copy is behind the original"};
        return {{"Movement",
                 {{"rate", "Rate", "How fast it moves"},
                  {"depth", "Depth", depthHint},
                  place,
                  {"feedback", "Feedback", "Sends the effect back into itself for a stronger, more metallic sound"}}},
                {"Output", {createMixSpec()}}};
    }

    const SectionMap& getSectionMap()
    {
        static const SectionMap sections{
            {"filter",
             {{"Filter",
               {{"mode", "Mode", "Which part stays: low pass keeps the lows, high pass keeps the highs"},
                {"cutoff", "Cutoff", "Where the filter starts. With low pass, lower sounds darker, higher sounds brighter"},
                {"resonance", "Resonance", "Emphasises the sound around the cutoff, for a whistling or squelchy tone"},
                {"drive", "Drive", "Adds warm distortion"}}}}},
            {"compressor",
             {{"Amount",
               {{"threshold", "Threshold", "Everything louder than this is turned down. Lower means more compression"},
                {"ratio", "Ratio", "How strongly loud parts are turned down. 2 is gentle, 10 and more is strong"},
                {"knee", "Knee", "Higher values start more gradually around the threshold"}}},
              {"Timing",
               {{"attack", "Attack", "How long it waits before turning down. Longer keeps the punch of drums"},
                {"release", "Release", "How long it takes to return to normal volume"}}},
              {"Output", {{"makeup", "Makeup", "Turns everything up again after loud parts were turned down"}}}}},
            {"limiter",
             {{"Limiter",
               {{"gain", "Input gain", "Makes the sound louder. Peaks that get too loud are held back"},
                {"ceiling", "Ceiling", "The sound never gets louder than this"},
                {"release", "Release", "How long it takes to return to normal volume"}}}}},
            {"gate",
             {{"Amount",
               {{"threshold", "Threshold", "Everything quieter than this is turned down"},
                {"range", "Reduction", "How far quiet parts are turned down"}}},
              {"Timing",
               {{"attack", "Attack", "How quickly it opens when the sound gets loud"},
                {"hold", "Hold", "How long it stays open after the sound got quiet"},
                {"release", "Release", "How slowly it closes"}}}}},
            {"delay",
             {{"Time",
               {{"sync", "Sync", "Makes the echoes follow the tempo of your song"},
                {"division", "Note length", "The time between two echoes, when they follow the tempo"},
                {"time", "Time", "The time between two echoes, when they do not follow the tempo"}}},
              {"Echoes",
               {{"feedback", "Feedback", "How many echoes there are"},
                {"pingpong", "Ping-pong", "The echoes jump between left and right"},
                {"lowcut", "Low cut", "Removes the lows from the echoes, so that they sound less muddy"},
                {"highcut", "High cut", "Removes the highs from the echoes, so that they sound softer"}}},
              {"Output", {createWetSpec(), createDrySpec()}}}},
            {"reverb",
             {{"Room",
               {{"size", "Size", "How big the room is. Bigger rooms ring longer"},
                {"damping", "Damping", "Higher values make the room sound darker and softer"},
                {"predelay", "Pre-delay", "A short pause before the room answers. Keeps the original clear"},
                {"width", "Width", "How wide the room spreads between left and right"},
                {"freeze", "Freeze", "Holds the current sound endlessly"}}},
              {"Output", {createWetSpec(), createDrySpec()}}}},
            {"distortion",
             {{"Distortion",
               {{"mode", "Mode", "How the sound is bent: soft is warm, hard is harsh, foldback is wild"},
                {"drive", "Drive", "How strongly the sound is distorted"},
                {"tone", "Tone", "Lower values take away the sharp highs"}}},
              {"Output", {{"output", "Output", "Distortion makes things loud. Turn it down here"}}}}},
            {"chorus", createModulationSections ("How strong the movement is. More sounds wider and more out of tune", false)},
            {"flanger", createModulationSections ("How strong the movement is. More gives the typical jet sound", false)},
            {"phaser", createModulationSections ("How far the sweep moves", true)},
            {"bitcrusher",
             {{"Crush",
               {{"bits", "Bits", "Fewer bits sound rougher and noisier, like old games"},
                {"downsample", "Downsample", "Higher values sound duller and more digital, like an old sampler"}}},
              {"Output", {createMixSpec()}}}}};
        return sections;
    }

    const PresetMap& getPresetMap()
    {
        static const PresetMap presets{
            {"eq",
             {{"Default", {}},
              {"Remove rumble", {{"b1_type", 4.0f}, {"b1_freq", 80.0f}}},
              {"More bass", {{"b1_type", 2.0f}, {"b1_freq", 110.0f}, {"b1_gain", 5.0f}}},
              {"More sparkle", {{"b8_type", 3.0f}, {"b8_freq", 8000.0f}, {"b8_gain", 4.0f}}},
              {"Less mud", {{"b3_type", 1.0f}, {"b3_freq", 320.0f}, {"b3_gain", -4.0f}, {"b3_q", 1.1f}}},
              {"Clear vocals",
               {{"b1_type", 4.0f},
                {"b1_freq", 100.0f},
                {"b3_type", 1.0f},
                {"b3_freq", 300.0f},
                {"b3_gain", -3.0f},
                {"b5_type", 1.0f},
                {"b5_freq", 3200.0f},
                {"b5_gain", 3.0f},
                {"b8_type", 3.0f},
                {"b8_freq", 10000.0f},
                {"b8_gain", 2.5f}}},
              {"Punchy kick",
               {{"b2_type", 1.0f},
                {"b2_freq", 60.0f},
                {"b2_gain", 4.0f},
                {"b2_q", 1.2f},
                {"b3_type", 1.0f},
                {"b3_freq", 350.0f},
                {"b3_gain", -5.0f},
                {"b6_type", 1.0f},
                {"b6_freq", 4000.0f},
                {"b6_gain", 3.0f}}},
              {"Telephone",
               {{"b1_type", 4.0f},
                {"b1_freq", 400.0f},
                {"b4_type", 1.0f},
                {"b4_freq", 1500.0f},
                {"b4_gain", 6.0f},
                {"b8_type", 5.0f},
                {"b8_freq", 3200.0f}}}}},
            {"filter",
             {{"Default", {}},
              {"Muffled", {{"cutoff", 500.0f}}},
              {"Next door", {{"cutoff", 220.0f}, {"resonance", 1.1f}}},
              {"Thin radio", {{"mode", 2.0f}, {"cutoff", 1600.0f}, {"resonance", 1.5f}, {"drive", 6.0f}}},
              {"Cut the lows", {{"mode", 1.0f}, {"cutoff", 150.0f}}},
              {"Squelchy", {{"cutoff", 900.0f}, {"resonance", 6.0f}, {"drive", 9.0f}}}}},
            {"compressor",
             {{"Default", {}},
              {"Gentle",
               {{"threshold", -20.0f}, {"ratio", 2.0f}, {"attack", 20.0f}, {"release", 180.0f}, {"knee", 10.0f}, {"makeup", 2.0f}}},
              {"Punchy drums",
               {{"threshold", -18.0f}, {"ratio", 4.0f}, {"attack", 30.0f}, {"release", 90.0f}, {"knee", 4.0f}, {"makeup", 4.0f}}},
              {"Steady vocals",
               {{"threshold", -24.0f}, {"ratio", 3.5f}, {"attack", 6.0f}, {"release", 120.0f}, {"knee", 8.0f}, {"makeup", 5.0f}}},
              {"Steady bass", {{"threshold", -22.0f}, {"ratio", 5.0f}, {"attack", 12.0f}, {"release", 140.0f}, {"makeup", 5.0f}}},
              {"Squashed",
               {{"threshold", -36.0f}, {"ratio", 12.0f}, {"attack", 1.0f}, {"release", 60.0f}, {"knee", 2.0f}, {"makeup", 10.0f}}},
              {"Pumping", {{"threshold", -34.0f}, {"ratio", 10.0f}, {"attack", 1.0f}, {"release", 220.0f}, {"knee", 3.0f}}}}},
            {"limiter",
             {{"Default", {}},
              {"A bit louder", {{"gain", 4.0f}, {"ceiling", -1.0f}, {"release", 100.0f}}},
              {"Loud", {{"gain", 8.0f}, {"ceiling", -1.0f}, {"release", 80.0f}}},
              {"Only catch peaks", {{"ceiling", -1.0f}, {"release", 150.0f}}}}},
            {"gate",
             {{"Default", {}},
              {"Remove noise", {{"threshold", -50.0f}, {"range", -30.0f}, {"attack", 2.0f}, {"hold", 120.0f}, {"release", 300.0f}}},
              {"Tight drums", {{"threshold", -28.0f}, {"range", -80.0f}, {"attack", 0.3f}, {"hold", 40.0f}, {"release", 60.0f}}},
              {"Choppy", {{"threshold", -20.0f}, {"range", -80.0f}, {"attack", 0.1f}, {"hold", 10.0f}, {"release", 15.0f}}}}},
            {"delay",
             {{"Default", {}},
              {"Quick slap", {{"sync", 0.0f}, {"time", 95.0f}, {"feedback", 0.08f}, {"wet", 0.4f}, {"highcut", 6000.0f}}},
              {"Left and right", {{"division", 4.0f}, {"feedback", 0.5f}, {"pingpong", 1.0f}}},
              {"Soft echo", {{"division", 7.0f}, {"feedback", 0.35f}, {"wet", 0.22f}, {"lowcut", 300.0f}, {"highcut", 3500.0f}}},
              {"Endless space",
               {{"division", 8.0f}, {"feedback", 0.8f}, {"wet", 0.4f}, {"pingpong", 1.0f}, {"lowcut", 250.0f}, {"highcut", 4500.0f}}}}},
            {"reverb",
             {{"Default", {}},
              {"Small room", {{"size", 0.25f}, {"damping", 0.6f}, {"wet", 0.2f}, {"predelay", 2.0f}, {"width", 0.7f}}},
              {"Hall", {{"size", 0.75f}, {"damping", 0.4f}, {"wet", 0.3f}, {"predelay", 25.0f}}},
              {"Cathedral", {{"size", 0.95f}, {"damping", 0.25f}, {"wet", 0.4f}, {"predelay", 45.0f}}},
              {"Dark and soft", {{"size", 0.8f}, {"damping", 0.95f}, {"wet", 0.35f}, {"predelay", 20.0f}}},
              {"Dreamy", {{"size", 0.9f}, {"damping", 0.5f}, {"wet", 0.6f}, {"dry", 0.6f}, {"predelay", 60.0f}}}}},
            {"distortion",
             {{"Default", {}},
              {"A little warmth", {{"drive", 5.0f}, {"tone", 9000.0f}, {"output", -3.0f}}},
              {"Crunchy", {{"mode", 3.0f}, {"drive", 18.0f}, {"tone", 7000.0f}, {"output", -8.0f}}},
              {"Heavy", {{"mode", 1.0f}, {"drive", 32.0f}, {"tone", 5000.0f}, {"output", -12.0f}}},
              {"Broken", {{"mode", 2.0f}, {"drive", 24.0f}, {"tone", 8000.0f}, {"output", -12.0f}}}}},
            {"chorus",
             {{"Default", {}},
              {"Subtle and wide", {{"rate", 0.4f}, {"depth", 0.3f}, {"delay", 12.0f}, {"mix", 0.35f}}},
              {"Dreamy", {{"rate", 0.6f}, {"depth", 0.7f}, {"delay", 18.0f}, {"feedback", 0.2f}}},
              {"Seasick", {{"rate", 3.5f}, {"depth", 0.9f}, {"delay", 10.0f}, {"mix", 0.8f}}}}},
            {"flanger",
             {{"Default", {}},
              {"Slow jet", {{"rate", 0.1f}, {"depth", 0.9f}, {"delay", 3.0f}, {"feedback", 0.75f}}},
              {"Light shimmer", {{"rate", 0.5f}, {"depth", 0.4f}, {"delay", 1.5f}, {"feedback", 0.2f}, {"mix", 0.3f}}},
              {"Robot", {{"rate", 0.02f}, {"depth", 0.1f}, {"delay", 8.0f}, {"feedback", 0.9f}, {"mix", 0.6f}}}}},
            {"phaser",
             {{"Default", {}},
              {"Slow sweep", {{"rate", 0.12f}, {"depth", 0.9f}, {"centre", 900.0f}, {"feedback", 0.6f}}},
              {"Fast wobble", {{"rate", 4.0f}, {"depth", 0.6f}, {"centre", 1200.0f}, {"feedback", 0.3f}}},
              {"Gentle", {{"rate", 0.3f}, {"depth", 0.4f}, {"feedback", 0.2f}, {"mix", 0.35f}}}}},
            {"bitcrusher",
             {{"Default", {}},
              {"Old sampler", {{"bits", 12.0f}, {"downsample", 2.0f}}},
              {"Old game", {{"bits", 4.0f}, {"downsample", 6.0f}}},
              {"Destroyed", {{"bits", 2.0f}, {"downsample", 20.0f}}},
              {"Dusty", {{"bits", 9.0f}, {"downsample", 3.0f}, {"mix", 0.5f}}}}}};
        return presets;
    }

    float findPresetValue (const juce::RangedAudioParameter& parameter, const EffectPreset& preset)
    {
        for (const std::pair<juce::String, float>& value : preset.values)
        {
            if (value.first == parameter.getParameterID())
                return parameter.convertTo0to1 (value.second);
        }

        return parameter.getDefaultValue();
    }

    bool matches (const BuiltinProcessor& processor, const EffectPreset& preset)
    {
        for (juce::AudioProcessorParameter* parameter : processor.getParameters())
        {
            const juce::RangedAudioParameter* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
            if (ranged != nullptr && ranged->getParameterID() != "sidechain" &&
                std::abs (ranged->getValue() - findPresetValue (*ranged, preset)) > 1.0e-3f)
                return false;
        }

        return true;
    }
} // namespace

juce::String getEqBandId (int band, const char* parameter) { return "b" + juce::String (band + 1) + "_" + parameter; }

std::vector<SectionSpec> getEffectSections (const juce::String& typeId, int eqBand)
{
    if (typeId == fx::ParametricEq::kTypeId)
    {
        return {{"Selected band",
                 {{getEqBandId (eqBand, "type"), "Type",
                   "What the band does: peak changes one area, shelves everything below or above, cuts remove it"},
                  {getEqBandId (eqBand, "freq"), "Frequency", "Where the band works. Left is bass, right is treble"},
                  {getEqBandId (eqBand, "gain"), "Gain", "How much louder or quieter the area gets"},
                  {getEqBandId (eqBand, "q"), "Narrowness", "Higher values change a narrower area"}}},
                {"Output", {{"output", "Output", "Overall loudness after the equaliser"}}}};
    }

    const SectionMap::const_iterator found = getSectionMap().find (typeId);
    return found != getSectionMap().end() ? found->second : std::vector<SectionSpec>();
}

const std::vector<EffectPreset>& getEffectPresets (const juce::String& typeId)
{
    static const std::vector<EffectPreset> none;
    const PresetMap::const_iterator found = getPresetMap().find (typeId);
    return found != getPresetMap().end() ? found->second : none;
}

void applyEffectPreset (BuiltinProcessor& processor, const EffectPreset& preset)
{
    for (juce::AudioProcessorParameter* parameter : processor.getParameters())
    {
        juce::RangedAudioParameter* ranged = dynamic_cast<juce::RangedAudioParameter*> (parameter);
        if (ranged != nullptr && ranged->getParameterID() != "sidechain")
        {
            ranged->setValueNotifyingHost (findPresetValue (*ranged, preset));
        }
    }
}

int findMatchingPreset (const BuiltinProcessor& processor, const std::vector<EffectPreset>& presets)
{
    for (size_t i = 0; i < presets.size(); ++i)
    {
        if (matches (processor, presets[i]))
            return static_cast<int> (i);
    }

    return -1;
}

float getPlainValue (BuiltinProcessor& processor, const juce::String& parameterId)
{
    const juce::RangedAudioParameter* parameter = processor.getParameterState().getParameter (parameterId);
    return parameter != nullptr ? parameter->convertFrom0to1 (parameter->getValue()) : 0.0f;
}

void setPlainValue (BuiltinProcessor& processor, const juce::String& parameterId, float value)
{
    juce::RangedAudioParameter* parameter = processor.getParameterState().getParameter (parameterId);
    if (parameter != nullptr)
    {
        parameter->setValueNotifyingHost (parameter->convertTo0to1 (value));
    }
}
} // namespace syntra
