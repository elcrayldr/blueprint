#pragma once

#include "Plugin/PluginProcessor.h"
#include "UI/CrayLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

namespace cray::blueprint::ui
{

/**
 * Advanced DSP & Custom Profile Panel:
 * - Per-feed full DSP telemetry (LUFS, True Peak, Crest, Dynamic Range, Temporal, Stereo M/S)
 * - 6-band spectral energy & distribution bars
 * - Custom profile creation, editing, and JSON export/import
 */
class AdvancedPanel : public juce::Component
{
public:
    explicit AdvancedPanel(CrayLdrMixBlueprintProcessor& processor);

    void updateFromSnapshot(const engine::EngineAnalysisSnapshot& snapshot);
    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void refreshCustomProfileControls();

    CrayLdrMixBlueprintProcessor& processorRef;

    juce::ComboBox feedSelector;
    juce::Label dspTitleLabel;
    juce::Label metricsLeftLabel;
    juce::Label metricsRightLabel;

    std::array<float, dsp::SpectralBandAnalyzer::kNumBands> bandDb {};
    std::array<float, dsp::SpectralBandAnalyzer::kNumBands> bandDist {};

    // Custom profile controls
    juce::Label profileTitleLabel;
    juce::TextEditor profileNameEditor;
    juce::ComboBox baseGenreBox;
    juce::ComboBox editRoleBox;
    juce::Slider roleOffsetSlider;
    juce::TextButton createProfileButton { "Crear / Base" };
    juce::TextButton saveProfileButton { "Guardar" };
    juce::TextButton exportJsonButton { "Exportar JSON" };
    juce::TextButton importJsonButton { "Importar JSON" };

    std::unique_ptr<juce::FileChooser> fileChooser;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(AdvancedPanel)
};

} // namespace cray::blueprint::ui
