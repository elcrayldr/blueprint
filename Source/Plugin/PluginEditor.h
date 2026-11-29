#pragma once

#include "Plugin/PluginProcessor.h"
#include "UI/AdvancedPanel.h"
#include "UI/CrayLookAndFeel.h"
#include <juce_gui_basics/juce_gui_basics.h>
#include <array>
#include <memory>

namespace cray::blueprint
{

class CrayLdrMixBlueprintEditor : public juce::AudioProcessorEditor,
                                  private juce::Timer
{
public:
    explicit CrayLdrMixBlueprintEditor(CrayLdrMixBlueprintProcessor& processor);
    ~CrayLdrMixBlueprintEditor() override;

    void paint(juce::Graphics& g) override;
    void resized() override;

private:
    void timerCallback() override;

    CrayLdrMixBlueprintProcessor& processorRef;
    ui::CrayLookAndFeel lookAndFeel;

    // Header
    juce::Label titleLabel;
    juce::ComboBox presetBox;
    juce::ComboBox genreBox;
    juce::ComboBox focusBox;
    juce::ComboBox sectionBox;
    juce::TextButton analyzeButton { "ANALYZE" };
    juce::TextButton stopButton { "STOP" };
    juce::TextButton resetButton { "RESET" };
    juce::TextButton advancedToggleButton { "Avanzado DSP" };

    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> genreAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> focusAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> sectionAttachment;

    // Status bar
    juce::Label connectionStatusLabel;
    juce::Label confidenceLabel;
    juce::Label clipAlertLabel;
    double progressValue = 0.0;
    juce::ProgressBar progressBar { progressValue };

    // Balance table header + rows
    juce::Component balanceTableContainer;
    std::array<juce::Label, 6> tableHeaders;

    struct BalanceRowWidgets
    {
        juce::Label nameLabel;
        juce::ComboBox roleBox;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> roleAttachment;
        juce::Label currentLevelLabel;
        juce::Label targetLevelLabel;
        juce::Label adjustmentLabel;
        juce::Label statusLabel;
    };

    std::array<BalanceRowWidgets, BusLayoutConfig::kMaxAuxBuses> balanceRows;
    juce::Label diagnosticsLabel;

    // Advanced panel
    ui::AdvancedPanel advancedPanel;
    bool showingAdvanced = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(CrayLdrMixBlueprintEditor)
};

} // namespace cray::blueprint
