#include "UI/AdvancedPanel.h"

namespace cray::blueprint::ui
{

AdvancedPanel::AdvancedPanel(CrayLdrMixBlueprintProcessor& processor)
    : processorRef(processor)
{
    bandDb.fill(-100.0f);
    bandDist.fill(0.0f);

    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
        feedSelector.addItem(BusLayoutConfig::getAuxBusName(i), i + 1);
    feedSelector.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(feedSelector);

    dspTitleLabel.setText("MEDICIONES DSP & ESPECTRO (6 BANDAS)", juce::dontSendNotification);
    dspTitleLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    dspTitleLabel.setColour(juce::Label::textColourId, Palette::cyan);
    addAndMakeVisible(dspTitleLabel);

    metricsLeftLabel.setJustificationType(juce::Justification::topLeft);
    metricsRightLabel.setJustificationType(juce::Justification::topLeft);
    metricsLeftLabel.setColour(juce::Label::textColourId, Palette::textPrimary);
    metricsRightLabel.setColour(juce::Label::textColourId, Palette::textPrimary);
    addAndMakeVisible(metricsLeftLabel);
    addAndMakeVisible(metricsRightLabel);

    profileTitleLabel.setText("PERFILES PERSONALIZADOS", juce::dontSendNotification);
    profileTitleLabel.setFont(juce::FontOptions(14.0f, juce::Font::bold));
    profileTitleLabel.setColour(juce::Label::textColourId, Palette::cyan);
    addAndMakeVisible(profileTitleLabel);

    profileNameEditor.setText(processorRef.getProfileManager().getActiveCustomProfile().name, juce::dontSendNotification);
    addAndMakeVisible(profileNameEditor);

    baseGenreBox.addItemList(getGenreDisplayNames(), 1);
    baseGenreBox.setSelectedId(1, juce::dontSendNotification);
    addAndMakeVisible(baseGenreBox);

    editRoleBox.addItemList(getMusicalRoleDisplayNames(), 1);
    editRoleBox.setSelectedId(2, juce::dontSendNotification); // Beat
    editRoleBox.onChange = [this] { refreshCustomProfileControls(); };
    addAndMakeVisible(editRoleBox);

    roleOffsetSlider.setRange(-18.0, 6.0, 0.1);
    roleOffsetSlider.setTextValueSuffix(" LU");
    roleOffsetSlider.onValueChange = [this]
    {
        auto prof = processorRef.getProfileManager().getActiveCustomProfile();
        const int roleIdx = editRoleBox.getSelectedItemIndex();
        if (roleIdx >= 0 && roleIdx < static_cast<int>(MusicalRole::Count))
        {
            prof.roleOffsetsLu[static_cast<size_t>(roleIdx)] = static_cast<float>(roleOffsetSlider.getValue());
            processorRef.getProfileManager().setActiveCustomProfile(prof);
        }
    };
    addAndMakeVisible(roleOffsetSlider);

    createProfileButton.onClick = [this]
    {
        const int gIdx = juce::jmax(0, baseGenreBox.getSelectedItemIndex());
        const auto prof = balance::ProfileManager::createFromGenre(
            profileNameEditor.getText(),
            static_cast<MusicGenre>(gIdx));
        processorRef.getProfileManager().setActiveCustomProfile(prof);
        refreshCustomProfileControls();
    };

    saveProfileButton.onClick = [this]
    {
        auto prof = processorRef.getProfileManager().getActiveCustomProfile();
        prof.name = profileNameEditor.getText().isNotEmpty() ? profileNameEditor.getText() : "Mi Perfil";
        processorRef.getProfileManager().setActiveCustomProfile(prof);
        processorRef.getProfileManager().saveProfile(prof);
    };

    exportJsonButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Exportar perfil CRAY LDR MIX BLUEPRINT",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.json");

        fileChooser->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc)
                                 {
                                     const auto file = fc.getResult();
                                     if (file != juce::File())
                                     {
                                         const auto json = balance::ProfileManager::exportProfileToJson(
                                             processorRef.getProfileManager().getActiveCustomProfile());
                                         file.replaceWithText(json);
                                     }
                                 });
    };

    importJsonButton.onClick = [this]
    {
        fileChooser = std::make_unique<juce::FileChooser>(
            "Importar perfil CRAY LDR MIX BLUEPRINT",
            juce::File::getSpecialLocation(juce::File::userDocumentsDirectory),
            "*.json");

        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                                 [this](const juce::FileChooser& fc)
                                 {
                                     const auto file = fc.getResult();
                                     if (file.existsAsFile())
                                     {
                                         balance::CustomBalanceProfile imported;
                                         if (balance::ProfileManager::importProfileFromJson(file.loadFileAsString(), imported))
                                         {
                                             processorRef.getProfileManager().setActiveCustomProfile(imported);
                                             profileNameEditor.setText(imported.name, juce::dontSendNotification);
                                             refreshCustomProfileControls();
                                         }
                                     }
                                 });
    };

    addAndMakeVisible(createProfileButton);
    addAndMakeVisible(saveProfileButton);
    addAndMakeVisible(exportJsonButton);
    addAndMakeVisible(importJsonButton);

    refreshCustomProfileControls();
}

void AdvancedPanel::refreshCustomProfileControls()
{
    const auto& prof = processorRef.getProfileManager().getActiveCustomProfile();
    const int roleIdx = editRoleBox.getSelectedItemIndex();
    if (roleIdx >= 0 && roleIdx < static_cast<int>(MusicalRole::Count))
        roleOffsetSlider.setValue(prof.roleOffsetsLu[static_cast<size_t>(roleIdx)], juce::dontSendNotification);
}

void AdvancedPanel::updateFromSnapshot(const engine::EngineAnalysisSnapshot& snapshot)
{
    const int idx = juce::jlimit(0, BusLayoutConfig::kMaxAuxBuses - 1, feedSelector.getSelectedItemIndex());
    const auto& f = snapshot.feeds[static_cast<size_t>(idx)];
    const auto& m = f.metrics;

    bandDb = m.bandEnergyDb;
    bandDist = m.bandDistribution;

    juce::String leftText;
    leftText << "RMS Activo: " << juce::String(m.activeRmsDb, 1) << " dBFS\n"
             << "Sample Peak: " << juce::String(m.peakDb, 1) << " dBFS\n"
             << "Pico inter-sample estimado: " << juce::String(m.truePeakDb, 1) << " dBFS (estimacion)\n"
             << "Short-Term LUFS: " << (m.shortTermValid ? juce::String(m.shortTermLufs, 1) + " LUFS" : juce::String("N/D (<3 s)")) << "\n"
             << "Integrated LUFS: " << (m.integratedValid ? juce::String(m.integratedLufs, 1) + " LUFS" : juce::String("N/D (sin bloques validos)")) << "\n"
             << "Crest Factor estimado: " << juce::String(m.crestFactorDb, 1) << " dB\n"
             << "Spread LUFS (P95-P10): " << juce::String(m.dynamicRangeDb, 1) << " LU";

    juce::String rightText;
    rightText << "Densidad Temporal: " << juce::String(m.temporalDensity * 100.0f, 0) << " %\n"
              << "Transitorios/s: " << juce::String(m.transientDensityPerSec, 1) << "\n"
              << "Variacion Frases: " << juce::String(m.phraseVariationDb, 1) << " dB\n"
              << "Estabilidad: " << juce::String(m.signalStability * 100.0f, 0) << " %\n"
              << "Correlacion Estereo: " << juce::String(m.stereoCorrelation, 2) << "\n"
              << "Anchura M/S: " << juce::String(m.stereoWidth * 100.0f, 0) << " %\n"
              << "Compatibilidad Mono: " << juce::String(m.monoCompatibilityDb, 1) << " dB";

    metricsLeftLabel.setText(leftText, juce::dontSendNotification);
    metricsRightLabel.setText(rightText, juce::dontSendNotification);
    repaint();
}

void AdvancedPanel::paint(juce::Graphics& g)
{
    auto area = getLocalBounds().toFloat();
    auto topCard = area.removeFromTop(area.getHeight() * 0.62f).reduced(4.0f);
    auto bottomCard = area.reduced(4.0f);

    g.setColour(Palette::bgCard);
    g.fillRoundedRectangle(topCard, 8.0f);
    g.fillRoundedRectangle(bottomCard, 8.0f);

    g.setColour(Palette::border);
    g.drawRoundedRectangle(topCard, 8.0f, 1.0f);
    g.drawRoundedRectangle(bottomCard, 8.0f, 1.0f);

    // Draw 6-band spectral bars on the right half of topCard
    auto specArea = topCard.reduced(14.0f);
    specArea.removeFromTop(36.0f);
    specArea.removeFromLeft(specArea.getWidth() * 0.54f);

    static constexpr std::array<const char*, 6> kBandNames { "Sub", "Graves", "LowMid", "Medios", "HighMid", "Agudos" };
    const float barW = specArea.getWidth() / 6.0f;

    for (int i = 0; i < 6; ++i)
    {
        auto slot = juce::Rectangle<float>(specArea.getX() + i * barW, specArea.getY(), barW, specArea.getHeight()).reduced(6.0f, 4.0f);
        auto labelRect = slot.removeFromBottom(18.0f);
        auto pctRect = slot.removeFromTop(16.0f);

        g.setColour(Palette::bgElevated);
        g.fillRoundedRectangle(slot, 4.0f);

        const float norm = juce::jlimit(0.0f, 1.0f, bandDist[static_cast<size_t>(i)] * 2.2f);
        auto fillRect = slot.withTop(slot.getBottom() - slot.getHeight() * norm);
        g.setColour(Palette::cyan.withAlpha(0.75f));
        g.fillRoundedRectangle(fillRect, 4.0f);

        g.setColour(Palette::textMuted);
        g.setFont(11.0f);
        g.drawText(kBandNames[static_cast<size_t>(i)], labelRect, juce::Justification::centred);
        g.drawText(juce::String(bandDist[static_cast<size_t>(i)] * 100.0f, 0) + "%", pctRect, juce::Justification::centred);
    }
}

void AdvancedPanel::resized()
{
    auto area = getLocalBounds();
    auto topCard = area.removeFromTop(static_cast<int>(area.getHeight() * 0.62f)).reduced(16);

    auto topHeader = topCard.removeFromTop(30);
    dspTitleLabel.setBounds(topHeader.removeFromLeft(340));
    feedSelector.setBounds(topHeader.removeFromLeft(130).reduced(2));

    topCard.removeFromTop(8);
    auto metricsArea = topCard.removeFromLeft(static_cast<int>(topCard.getWidth() * 0.52f));
    metricsLeftLabel.setBounds(metricsArea.removeFromLeft(metricsArea.getWidth() / 2));
    metricsRightLabel.setBounds(metricsArea);

    auto bottomCard = area.reduced(16);
    profileTitleLabel.setBounds(bottomCard.removeFromTop(24));
    bottomCard.removeFromTop(6);

    auto row1 = bottomCard.removeFromTop(30);
    profileNameEditor.setBounds(row1.removeFromLeft(180).reduced(2));
    baseGenreBox.setBounds(row1.removeFromLeft(180).reduced(2));
    createProfileButton.setBounds(row1.removeFromLeft(110).reduced(2));
    saveProfileButton.setBounds(row1.removeFromLeft(90).reduced(2));
    exportJsonButton.setBounds(row1.removeFromLeft(110).reduced(2));
    importJsonButton.setBounds(row1.removeFromLeft(110).reduced(2));

    bottomCard.removeFromTop(8);
    auto row2 = bottomCard.removeFromTop(30);
    editRoleBox.setBounds(row2.removeFromLeft(180).reduced(2));
    roleOffsetSlider.setBounds(row2.removeFromLeft(320).reduced(2));
}

} // namespace cray::blueprint::ui
