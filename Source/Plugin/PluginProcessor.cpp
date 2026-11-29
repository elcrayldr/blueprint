#include "Plugin/PluginProcessor.h"
#include "Plugin/PluginEditor.h"
#include <cmath>

namespace cray::blueprint
{

namespace
{
constexpr float kSilenceDbFloor = -100.0f;
constexpr float kActivityThresholdDb = -60.0f;
constexpr float kClipThresholdLinear = 0.999f;

float linearToDbClamped(float linear) noexcept
{
    if (linear <= 1.0e-5f)
        return kSilenceDbFloor;
    return juce::jmax(kSilenceDbFloor, 20.0f * std::log10(linear));
}
} // namespace

CrayLdrMixBlueprintProcessor::CrayLdrMixBlueprintProcessor()
    : AudioProcessor(createBusesProperties()),
      apvts(*this, nullptr, "CrayLdrMixBlueprintState", createParameterLayout())
{
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
        customLabels[static_cast<size_t>(i)] = BusLayoutConfig::getDefaultFeedLabel(i);
}

juce::AudioProcessor::BusesProperties CrayLdrMixBlueprintProcessor::createBusesProperties()
{
    auto props = BusesProperties()
        .withInput("Main Input", juce::AudioChannelSet::stereo(), true)
        .withOutput("Main Output", juce::AudioChannelSet::stereo(), true);

    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
        props = props.withInput(BusLayoutConfig::getAuxBusName(i), juce::AudioChannelSet::stereo(), false);

    return props;
}

juce::AudioProcessorValueTreeState::ParameterLayout CrayLdrMixBlueprintProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { ParamIDs::genre, 1 },
        "Genero",
        getGenreDisplayNames(),
        0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { ParamIDs::focus, 1 },
        "Enfoque",
        getFocusDisplayNames(),
        0));

    params.push_back(std::make_unique<juce::AudioParameterChoice>(
        juce::ParameterID { ParamIDs::section, 1 },
        "Seccion",
        getSectionDisplayNames(),
        0));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParamIDs::analyzing, 1 },
        "Analyzing",
        false));

    params.push_back(std::make_unique<juce::AudioParameterBool>(
        juce::ParameterID { ParamIDs::muteMainOut, 1 },
        "Mute Main Out",
        true));

    const auto roleNames = getMusicalRoleDisplayNames();
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        params.push_back(std::make_unique<juce::AudioParameterChoice>(
            juce::ParameterID { ParamIDs::busRole(i), 1 },
            "Funcion " + BusLayoutConfig::getAuxBusName(i),
            roleNames,
            0));
    }

    return { params.begin(), params.end() };
}

void CrayLdrMixBlueprintProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/)
{
    currentSampleRate.store(sampleRate, std::memory_order_relaxed);
    analysisEngine.prepare(sampleRate);
    resetAnalysisMetrics();
}

void CrayLdrMixBlueprintProcessor::releaseResources()
{
}

bool CrayLdrMixBlueprintProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const
{
    const auto mainOut = layouts.getMainOutputChannelSet();
    if (mainOut != juce::AudioChannelSet::mono() && mainOut != juce::AudioChannelSet::stereo())
        return false;

    const auto mainIn = layouts.getMainInputChannelSet();
    if (!mainIn.isDisabled() && mainIn != juce::AudioChannelSet::mono() && mainIn != juce::AudioChannelSet::stereo())
        return false;

    for (int i = 1; i < static_cast<int>(layouts.inputBuses.size()); ++i)
    {
        const auto& auxSet = layouts.inputBuses[i];
        if (!auxSet.isDisabled()
            && auxSet != juce::AudioChannelSet::mono()
            && auxSet != juce::AudioChannelSet::stereo())
        {
            return false;
        }
    }

    return true;
}

void CrayLdrMixBlueprintProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ignoreUnused(midiMessages);
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();
    if (numSamples <= 0)
        return;

    const bool isAnalyzing = apvts.getRawParameterValue(ParamIDs::analyzing)->load(std::memory_order_relaxed) >= 0.5f;
    const bool muteOut = apvts.getRawParameterValue(ParamIDs::muteMainOut)->load(std::memory_order_relaxed) >= 0.5f;
    const int sectionIdx = static_cast<int>(apvts.getRawParameterValue(ParamIDs::section)->load(std::memory_order_relaxed));
    if (sectionIdx >= 0 && sectionIdx < static_cast<int>(SongSection::Count))
        analysisEngine.setSelectedSection(static_cast<SongSection>(sectionIdx));

    analysisEngine.beginAudioBlock(isAnalyzing, numSamples);

    // Process each auxiliary bus independently without summing or mutating incoming audio.
    const int totalInputBuses = getBusCount(true);
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        const int busIndex = i + 1;
        auto& atomics = feedAtomics[static_cast<size_t>(i)];

        if (busIndex >= totalInputBuses)
        {
            atomics.connected.store(false, std::memory_order_relaxed);
            atomics.active.store(false, std::memory_order_relaxed);
            atomics.channelCount.store(0, std::memory_order_relaxed);
            analysisEngine.processFeedBlock(i, false, 0, nullptr, nullptr, 0);
            continue;
        }

        const auto* bus = getBus(true, busIndex);
        const bool auxEnabled = (bus != nullptr && bus->isEnabled());

        // FL Studio and some hosts do not expose VST3 auxiliary input buses
        // as routable mixer destinations. When Aux 1 is disabled, use the
        // plugin's ordinary Main Input as feed 1 so a normal insert can still
        // be analyzed. This is a fallback only; it is not source separation.
        const bool useMainInputFallback = (i == 0 && !auxEnabled);

        if (!auxEnabled && !useMainInputFallback)
        {
            atomics.connected.store(false, std::memory_order_relaxed);
            atomics.active.store(false, std::memory_order_relaxed);
            atomics.channelCount.store(0, std::memory_order_relaxed);
            analysisEngine.processFeedBlock(i, false, 0, nullptr, nullptr, 0);
            continue;
        }

        const auto auxBuffer = useMainInputFallback
            ? getBusBuffer(buffer, true, BusLayoutConfig::kMainBusIndex)
            : getBusBuffer(buffer, true, busIndex);
        const int chCount = auxBuffer.getNumChannels();
        if (chCount <= 0)
        {
            atomics.connected.store(false, std::memory_order_relaxed);
            atomics.active.store(false, std::memory_order_relaxed);
            atomics.channelCount.store(0, std::memory_order_relaxed);
            analysisEngine.processFeedBlock(i, false, 0, nullptr, nullptr, 0);
            continue;
        }

        atomics.connected.store(true, std::memory_order_relaxed);
        atomics.channelCount.store(chCount, std::memory_order_relaxed);

        const float* leftPtr = auxBuffer.getReadPointer(0);
        const float* rightPtr = (chCount > 1) ? auxBuffer.getReadPointer(1) : nullptr;
        analysisEngine.processFeedBlock(i, true, chCount, leftPtr, rightPtr, numSamples);

        if (!isAnalyzing)
            continue;

        double sumSquares = 0.0;
        float blockPeak = 0.0f;

        for (int ch = 0; ch < chCount; ++ch)
        {
            const float* samples = auxBuffer.getReadPointer(ch);
            for (int s = 0; s < numSamples; ++s)
            {
                const float v = samples[s];
                const float absV = std::abs(v);
                if (absV > blockPeak)
                    blockPeak = absV;
                sumSquares += static_cast<double>(v) * static_cast<double>(v);
            }
        }

        const double denom = static_cast<double>(numSamples) * static_cast<double>(chCount);
        const float rmsLinear = static_cast<float>(std::sqrt(sumSquares / denom));
        const float rmsDb = linearToDbClamped(rmsLinear);
        const float peakDb = linearToDbClamped(blockPeak);

        atomics.rmsDb.store(rmsDb, std::memory_order_relaxed);
        atomics.peakDb.store(peakDb, std::memory_order_relaxed);
        atomics.active.store(rmsDb > kActivityThresholdDb, std::memory_order_relaxed);

        if (blockPeak >= kClipThresholdLinear)
            atomics.clipping.store(true, std::memory_order_relaxed);
    }

    analysisEngine.endAudioBlock();

    // Prevent audio duplication onto Master when inserted on an analysis/group bus.
    if (muteOut)
    {
        auto mainOut = getBusBuffer(buffer, false, BusLayoutConfig::kMainBusIndex);
        mainOut.clear();
    }
}

juce::AudioProcessorEditor* CrayLdrMixBlueprintProcessor::createEditor()
{
    return new CrayLdrMixBlueprintEditor(*this);
}

void CrayLdrMixBlueprintProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    auto root = std::make_unique<juce::XmlElement>("CrayLdrMixBlueprintState");

    if (auto apvtsXml = state.createXml())
        root->addChildElement(apvtsXml.release());

    auto* uiXml = root->createNewChildElement("Editor");
    uiXml->setAttribute("width", editorWidth.load(std::memory_order_relaxed));
    uiXml->setAttribute("height", editorHeight.load(std::memory_order_relaxed));

    auto* profilesXml = root->createNewChildElement("Profiles");
    profilesXml->setAttribute("active",
        balance::ProfileManager::exportProfileToJson(profileManager.getActiveCustomProfile()));
    for (const auto& savedProfile : profileManager.getSavedProfiles())
    {
        auto* profileXml = profilesXml->createNewChildElement("Profile");
        profileXml->setAttribute("json", balance::ProfileManager::exportProfileToJson(savedProfile));
    }

    auto* labelsXml = root->createNewChildElement("FeedLabels");
    {
        const juce::ScopedLock sl(labelLock);
        for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
        {
            auto* item = labelsXml->createNewChildElement("Feed");
            item->setAttribute("index", i);
            item->setAttribute("label", customLabels[static_cast<size_t>(i)]);
        }
    }

    copyXmlToBinary(*root, destData);
}

void CrayLdrMixBlueprintProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    auto root = getXmlFromBinary(data, sizeInBytes);
    if (root == nullptr || !root->hasTagName("CrayLdrMixBlueprintState"))
        return;

    if (auto* apvtsXml = root->getChildByName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*apvtsXml));

    if (auto* uiXml = root->getChildByName("Editor"))
    {
        const int w = juce::jlimit(BusLayoutConfig::kMinEditorWidth,
                                   BusLayoutConfig::kMaxEditorWidth,
                                   uiXml->getIntAttribute("width", BusLayoutConfig::kDefaultEditorWidth));
        const int h = juce::jlimit(BusLayoutConfig::kMinEditorHeight,
                                   BusLayoutConfig::kMaxEditorHeight,
                                   uiXml->getIntAttribute("height", BusLayoutConfig::kDefaultEditorHeight));
        setEditorSize(w, h);
    }

    if (auto* profilesXml = root->getChildByName("Profiles"))
    {
        balance::CustomBalanceProfile activeProfile;
        const auto activeJson = profilesXml->getStringAttribute("active");
        if (activeJson.isNotEmpty()
            && balance::ProfileManager::importProfileFromJson(activeJson, activeProfile))
            profileManager.setActiveCustomProfile(activeProfile);

        for (auto* profileXml : profilesXml->getChildIterator())
        {
            if (!profileXml->hasTagName("Profile"))
                continue;
            balance::CustomBalanceProfile savedProfile;
            if (balance::ProfileManager::importProfileFromJson(profileXml->getStringAttribute("json"), savedProfile))
                profileManager.saveProfile(savedProfile);
        }
    }

    if (auto* labelsXml = root->getChildByName("FeedLabels"))
    {
        const juce::ScopedLock sl(labelLock);
        for (auto* item : labelsXml->getChildIterator())
        {
            const int idx = item->getIntAttribute("index", -1);
            if (idx >= 0 && idx < BusLayoutConfig::kMaxAuxBuses)
                customLabels[static_cast<size_t>(idx)] = item->getStringAttribute("label", BusLayoutConfig::getDefaultFeedLabel(idx));
        }
    }
}

FeedSnapshot CrayLdrMixBlueprintProcessor::getFeedSnapshot(int auxIndex) const
{
    FeedSnapshot snap;
    if (auxIndex < 0 || auxIndex >= BusLayoutConfig::kMaxAuxBuses)
        return snap;

    const auto& atomics = feedAtomics[static_cast<size_t>(auxIndex)];
    snap.feedIndex = auxIndex;
    snap.connected = atomics.connected.load(std::memory_order_relaxed);
    snap.active = atomics.active.load(std::memory_order_relaxed);
    snap.channelCount = atomics.channelCount.load(std::memory_order_relaxed);
    snap.rmsDb = atomics.rmsDb.load(std::memory_order_relaxed);
    snap.peakDb = atomics.peakDb.load(std::memory_order_relaxed);
    snap.clipping = atomics.clipping.load(std::memory_order_relaxed);

    const int roleIndex = static_cast<int>(apvts.getRawParameterValue(ParamIDs::busRole(auxIndex))->load(std::memory_order_relaxed));
    snap.role = musicalRoleFromIndex(roleIndex);
    snap.customLabel = getFeedCustomLabel(auxIndex);

    return snap;
}

std::array<FeedSnapshot, BusLayoutConfig::kMaxAuxBuses> CrayLdrMixBlueprintProcessor::getAllFeedSnapshots() const
{
    std::array<FeedSnapshot, BusLayoutConfig::kMaxAuxBuses> snapshots;
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
        snapshots[static_cast<size_t>(i)] = getFeedSnapshot(i);
    return snapshots;
}

engine::EngineAnalysisSnapshot CrayLdrMixBlueprintProcessor::getEngineSnapshot() const
{
    auto snap = analysisEngine.readSnapshot();
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        auto& f = snap.feeds[static_cast<size_t>(i)];
        const int roleIndex = static_cast<int>(apvts.getRawParameterValue(ParamIDs::busRole(i))->load(std::memory_order_relaxed));
        f.role = musicalRoleFromIndex(roleIndex);
        f.customLabel = getFeedCustomLabel(i);
    }
    return snap;
}

balance::BalanceReport CrayLdrMixBlueprintProcessor::getBalanceReport() const
{
    const auto snap = getEngineSnapshot();
    const int genreIdx = static_cast<int>(apvts.getRawParameterValue(ParamIDs::genre)->load(std::memory_order_relaxed));
    const int focusIdx = static_cast<int>(apvts.getRawParameterValue(ParamIDs::focus)->load(std::memory_order_relaxed));

    const auto genre = (genreIdx >= 0 && genreIdx < static_cast<int>(MusicGenre::Count))
        ? static_cast<MusicGenre>(genreIdx)
        : MusicGenre::ReggaetonComercial;
    const auto focus = (focusIdx >= 0 && focusIdx < static_cast<int>(BalanceFocus::Count))
        ? static_cast<BalanceFocus>(focusIdx)
        : BalanceFocus::Balanced;

    const auto activeProfile = profileManager.getActiveCustomProfile();
    return balance::BalanceEngine::computeBalance(snap, genre, focus, &activeProfile);
}

void CrayLdrMixBlueprintProcessor::applyFactoryPreset(int presetIndex)
{
    const auto& presets = balance::getFactoryPresets();
    if (presetIndex < 0 || presetIndex >= static_cast<int>(presets.size()))
        return;

    const auto& preset = presets[static_cast<size_t>(presetIndex)];
    if (auto* gParam = apvts.getParameter(ParamIDs::genre))
        gParam->setValueNotifyingHost(gParam->convertTo0to1(static_cast<float>(preset.genre)));
    if (auto* fParam = apvts.getParameter(ParamIDs::focus))
        fParam->setValueNotifyingHost(fParam->convertTo0to1(static_cast<float>(preset.focus)));
}

void CrayLdrMixBlueprintProcessor::setFeedCustomLabel(int auxIndex, const juce::String& label)
{
    if (auxIndex < 0 || auxIndex >= BusLayoutConfig::kMaxAuxBuses)
        return;

    const juce::ScopedLock sl(labelLock);
    customLabels[static_cast<size_t>(auxIndex)] = label.isNotEmpty() ? label : BusLayoutConfig::getDefaultFeedLabel(auxIndex);
}

juce::String CrayLdrMixBlueprintProcessor::getFeedCustomLabel(int auxIndex) const
{
    if (auxIndex < 0 || auxIndex >= BusLayoutConfig::kMaxAuxBuses)
        return {};

    const juce::ScopedLock sl(labelLock);
    return customLabels[static_cast<size_t>(auxIndex)];
}

void CrayLdrMixBlueprintProcessor::resetAnalysisMetrics()
{
    analysisEngine.resetAll();
    for (auto& atomics : feedAtomics)
    {
        atomics.active.store(false, std::memory_order_relaxed);
        atomics.rmsDb.store(kSilenceDbFloor, std::memory_order_relaxed);
        atomics.peakDb.store(kSilenceDbFloor, std::memory_order_relaxed);
        atomics.clipping.store(false, std::memory_order_relaxed);
    }
}

void CrayLdrMixBlueprintProcessor::setEditorSize(int width, int height)
{
    editorWidth.store(juce::jlimit(BusLayoutConfig::kMinEditorWidth, BusLayoutConfig::kMaxEditorWidth, width),
                      std::memory_order_relaxed);
    editorHeight.store(juce::jlimit(BusLayoutConfig::kMinEditorHeight, BusLayoutConfig::kMaxEditorHeight, height),
                       std::memory_order_relaxed);
}

juce::Point<int> CrayLdrMixBlueprintProcessor::getEditorSize() const
{
    return { editorWidth.load(std::memory_order_relaxed), editorHeight.load(std::memory_order_relaxed) };
}

} // namespace cray::blueprint

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new cray::blueprint::CrayLdrMixBlueprintProcessor();
}
