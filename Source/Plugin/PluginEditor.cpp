#include "Plugin/PluginEditor.h"

namespace cray::blueprint
{

CrayLdrMixBlueprintEditor::CrayLdrMixBlueprintEditor(CrayLdrMixBlueprintProcessor& processor)
    : AudioProcessorEditor(&processor),
      processorRef(processor),
      advancedPanel(processor)
{
    setLookAndFeel(&lookAndFeel);

    setResizable(true, true);
    setResizeLimits(BusLayoutConfig::kMinEditorWidth,
                    BusLayoutConfig::kMinEditorHeight,
                    BusLayoutConfig::kMaxEditorWidth,
                    BusLayoutConfig::kMaxEditorHeight);

    const auto savedSize = processorRef.getEditorSize();
    setSize(savedSize.x, savedSize.y);

    titleLabel.setText("CRAY LDR MIX BLUEPRINT", juce::dontSendNotification);
    titleLabel.setFont(juce::FontOptions(19.0f, juce::Font::bold));
    titleLabel.setColour(juce::Label::textColourId, ui::Palette::cyan);
    addAndMakeVisible(titleLabel);

    presetBox.setTextWhenNothingSelected("Presets iniciales...");
    const auto& presets = balance::getFactoryPresets();
    for (int i = 0; i < static_cast<int>(presets.size()); ++i)
        presetBox.addItem(presets[static_cast<size_t>(i)].name, i + 1);
    presetBox.onChange = [this]
    {
        const int idx = presetBox.getSelectedItemIndex();
        if (idx >= 0)
            processorRef.applyFactoryPreset(idx);
    };
    addAndMakeVisible(presetBox);

    auto& apvts = processorRef.getAPVTS();
    genreBox.addItemList(getGenreDisplayNames(), 1);
    focusBox.addItemList(getFocusDisplayNames(), 1);
    sectionBox.addItemList(getSectionDisplayNames(), 1);
    addAndMakeVisible(genreBox);
    addAndMakeVisible(focusBox);
    addAndMakeVisible(sectionBox);

    genreAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::genre, genreBox);
    focusAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::focus, focusBox);
    sectionAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(apvts, ParamIDs::section, sectionBox);

    analyzeButton.setButtonText("ANALYZE");
    analyzeButton.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    analyzeButton.setTooltip("Start a fresh analysis. If Aux 1 is unavailable, the main plugin input is analyzed as feed 1.");
    analyzeButton.setColour(juce::TextButton::buttonColourId, ui::Palette::cyan.withAlpha(0.14f));
    analyzeButton.setColour(juce::TextButton::textColourOffId, ui::Palette::cyan);
    analyzeButton.onClick = [this]
    {
        processorRef.resetAnalysisMetrics();
        if (auto* p = processorRef.getAPVTS().getParameter(ParamIDs::analyzing))
            p->setValueNotifyingHost(1.0f);
    };
    stopButton.onClick = [this]
    {
        if (auto* p = processorRef.getAPVTS().getParameter(ParamIDs::analyzing))
            p->setValueNotifyingHost(0.0f);
    };
    resetButton.onClick = [this]
    {
        processorRef.resetAnalysisMetrics();
    };

    advancedToggleButton.setClickingTogglesState(true);
    advancedToggleButton.onClick = [this]
    {
        showingAdvanced = advancedToggleButton.getToggleState();
        balanceTableContainer.setVisible(!showingAdvanced);
        diagnosticsLabel.setVisible(!showingAdvanced);
        advancedPanel.setVisible(showingAdvanced);
        resized();
    };

    addAndMakeVisible(analyzeButton);
    addAndMakeVisible(stopButton);
    addAndMakeVisible(resetButton);
    addAndMakeVisible(advancedToggleButton);

    connectionStatusLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    confidenceLabel.setColour(juce::Label::textColourId, ui::Palette::green);
    clipAlertLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    clipAlertLabel.setText("Sin clipping", juce::dontSendNotification);

    addAndMakeVisible(connectionStatusLabel);
    addAndMakeVisible(progressBar);
    addAndMakeVisible(confidenceLabel);
    addAndMakeVisible(clipAlertLabel);

    addAndMakeVisible(balanceTableContainer);
    static constexpr std::array<const char*, 6> kColHeaders {
        "Elemento", "Funcion musical", "Nivel actual", "Objetivo", "Ajuste (dB)", "Estado"
    };
    for (int c = 0; c < 6; ++c)
    {
        auto& hdr = tableHeaders[static_cast<size_t>(c)];
        hdr.setText(kColHeaders[static_cast<size_t>(c)], juce::dontSendNotification);
        hdr.setFont(juce::FontOptions(12.5f, juce::Font::bold));
        hdr.setColour(juce::Label::textColourId, ui::Palette::textMuted);
        balanceTableContainer.addAndMakeVisible(hdr);
    }

    const auto roleNames = getMusicalRoleDisplayNames();
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        auto& row = balanceRows[static_cast<size_t>(i)];

        row.nameLabel.setText(processorRef.getFeedCustomLabel(i), juce::dontSendNotification);
        row.nameLabel.setEditable(false, true, false);
        row.nameLabel.onTextChange = [this, i]
        {
            processorRef.setFeedCustomLabel(i, balanceRows[static_cast<size_t>(i)].nameLabel.getText());
        };
        balanceTableContainer.addAndMakeVisible(row.nameLabel);

        row.roleBox.addItemList(roleNames, 1);
        balanceTableContainer.addAndMakeVisible(row.roleBox);
        row.roleAttachment = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment>(
            apvts, ParamIDs::busRole(i), row.roleBox);

        row.currentLevelLabel.setText("--", juce::dontSendNotification);
        row.targetLevelLabel.setText("--", juce::dontSendNotification);
        row.adjustmentLabel.setText("--", juce::dontSendNotification);
        row.statusLabel.setText("Inactivo", juce::dontSendNotification);
        row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);

        balanceTableContainer.addAndMakeVisible(row.currentLevelLabel);
        balanceTableContainer.addAndMakeVisible(row.targetLevelLabel);
        balanceTableContainer.addAndMakeVisible(row.adjustmentLabel);
        balanceTableContainer.addAndMakeVisible(row.statusLabel);
    }

    diagnosticsLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    diagnosticsLabel.setText("Conecta envios Aux al canal y pulsa ANALYZE para calcular el balance premezcla.", juce::dontSendNotification);
    addAndMakeVisible(diagnosticsLabel);

    advancedPanel.setVisible(false);
    addChildComponent(advancedPanel);

    startTimerHz(20);
}

CrayLdrMixBlueprintEditor::~CrayLdrMixBlueprintEditor()
{
    stopTimer();
    setLookAndFeel(nullptr);
}

void CrayLdrMixBlueprintEditor::paint(juce::Graphics& g)
{
    g.fillAll(ui::Palette::bgMain);

    auto area = getLocalBounds().toFloat().reduced(12.0f);
    auto headerCard = area.removeFromTop(86.0f);
    g.setColour(ui::Palette::bgCard);
    g.fillRoundedRectangle(headerCard, 8.0f);
    g.setColour(ui::Palette::border);
    g.drawRoundedRectangle(headerCard, 8.0f, 1.0f);

    if (!showingAdvanced)
    {
        area.removeFromTop(10.0f);
        auto tableCard = area;
        g.setColour(ui::Palette::bgCard);
        g.fillRoundedRectangle(tableCard, 8.0f);
        g.setColour(ui::Palette::border);
        g.drawRoundedRectangle(tableCard, 8.0f, 1.0f);
    }
}

void CrayLdrMixBlueprintEditor::resized()
{
    processorRef.setEditorSize(getWidth(), getHeight());

    auto area = getLocalBounds().reduced(20);

    // Header row 1: Title, Preset, Transport, Advanced toggle
    auto headerRow1 = area.removeFromTop(36);
    titleLabel.setBounds(headerRow1.removeFromLeft(250));
    presetBox.setBounds(headerRow1.removeFromLeft(210).reduced(3));

    advancedToggleButton.setBounds(headerRow1.removeFromRight(115).reduced(3));
    resetButton.setBounds(headerRow1.removeFromRight(72).reduced(3));
    stopButton.setBounds(headerRow1.removeFromRight(72).reduced(3));
    analyzeButton.setBounds(headerRow1.removeFromRight(76).reduced(4));

    // Header row 2: Genre, Focus, Section, Status, Progress, Confidence, Clip
    area.removeFromTop(6);
    auto headerRow2 = area.removeFromTop(32);
    genreBox.setBounds(headerRow2.removeFromLeft(170).reduced(2));
    focusBox.setBounds(headerRow2.removeFromLeft(165).reduced(2));
    sectionBox.setBounds(headerRow2.removeFromLeft(145).reduced(2));

    clipAlertLabel.setBounds(headerRow2.removeFromRight(105).reduced(2));
    confidenceLabel.setBounds(headerRow2.removeFromRight(115).reduced(2));
    progressBar.setBounds(headerRow2.removeFromRight(110).reduced(6));
    connectionStatusLabel.setBounds(headerRow2.reduced(2));

    area.removeFromTop(18);

    if (showingAdvanced)
    {
        advancedPanel.setBounds(area);
        return;
    }

    diagnosticsLabel.setBounds(area.removeFromBottom(28));
    area.removeFromBottom(6);
    balanceTableContainer.setBounds(area);

    auto tableArea = balanceTableContainer.getLocalBounds().reduced(8);
    auto hdrRow = tableArea.removeFromTop(24);
    const int w = hdrRow.getWidth();
    const std::array<int, 6> colWidths {
        static_cast<int>(w * 0.17f),
        static_cast<int>(w * 0.22f),
        static_cast<int>(w * 0.14f),
        static_cast<int>(w * 0.14f),
        static_cast<int>(w * 0.15f),
        w - static_cast<int>(w * 0.82f)
    };

    for (int c = 0; c < 6; ++c)
        tableHeaders[static_cast<size_t>(c)].setBounds(hdrRow.removeFromLeft(colWidths[static_cast<size_t>(c)]));

    const int rowH = juce::jmax(22, tableArea.getHeight() / BusLayoutConfig::kMaxAuxBuses);
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        auto r = tableArea.removeFromTop(rowH).reduced(0, 1);
        auto& row = balanceRows[static_cast<size_t>(i)];
        row.nameLabel.setBounds(r.removeFromLeft(colWidths[0]));
        row.roleBox.setBounds(r.removeFromLeft(colWidths[1]).reduced(3, 1));
        row.currentLevelLabel.setBounds(r.removeFromLeft(colWidths[2]));
        row.targetLevelLabel.setBounds(r.removeFromLeft(colWidths[3]));
        row.adjustmentLabel.setBounds(r.removeFromLeft(colWidths[4]));
        row.statusLabel.setBounds(r);
    }
}

void CrayLdrMixBlueprintEditor::timerCallback()
{
    const auto snap = processorRef.getEngineSnapshot();
    const auto report = processorRef.getBalanceReport();

    progressValue = static_cast<double>(snap.analysisProgress);
    connectionStatusLabel.setText(
        "Conectados: " + juce::String(snap.connectedFeedCount) + "/16 | Activos: " + juce::String(snap.activeFeedCount),
        juce::dontSendNotification);

    confidenceLabel.setText(
        "Confianza: " + juce::String(report.confidencePercent, 0) + "%",
        juce::dontSendNotification);
    confidenceLabel.setColour(juce::Label::textColourId,
                              report.confidencePercent >= 75.0f ? ui::Palette::green
                              : (report.confidencePercent >= 40.0f ? ui::Palette::amber : ui::Palette::textMuted));

    bool anyClip = false;
    for (int i = 0; i < BusLayoutConfig::kMaxAuxBuses; ++i)
    {
        const auto& rec = report.recommendations[static_cast<size_t>(i)];
        auto& row = balanceRows[static_cast<size_t>(i)];
        if (rec.clipping)
            anyClip = true;

        if (!rec.isConnected)
        {
            row.currentLevelLabel.setText("--", juce::dontSendNotification);
            row.targetLevelLabel.setText("--", juce::dontSendNotification);
            row.adjustmentLabel.setText("--", juce::dontSendNotification);
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
            row.statusLabel.setText("Desconectado", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
            continue;
        }

        if (!rec.isActive || rec.role == MusicalRole::Unassigned)
        {
            row.currentLevelLabel.setText(rec.isActive ? juce::String(rec.measuredLufs, 1) + " LUFS" : "Silencio", juce::dontSendNotification);
            row.targetLevelLabel.setText("--", juce::dontSendNotification);
            row.adjustmentLabel.setText("--", juce::dontSendNotification);
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
            row.statusLabel.setText(rec.role == MusicalRole::Unassigned ? "Sin funcion" : "En espera", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::cyan);
            continue;
        }

        row.currentLevelLabel.setText(juce::String(rec.measuredLufs, 1) + " LUFS", juce::dontSendNotification);
        row.targetLevelLabel.setText(juce::String(rec.targetLufs, 1) + " LUFS", juce::dontSendNotification);

        const juce::String sign = (rec.adjustmentDb >= 0.0f) ? "+" : "";
        row.adjustmentLabel.setText(sign + juce::String(rec.adjustmentDb, 1) + " dB", juce::dontSendNotification);

        if (rec.clipping)
        {
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::red);
            row.statusLabel.setText("CLIP!", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::red);
        }
        else if (rec.isAnchor)
        {
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::cyan);
            row.statusLabel.setText("Ancla (Ref)", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::cyan);
        }
        else if (rec.status == balance::BalanceStatus::TooHigh)
        {
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::amber);
            row.statusLabel.setText("Demasiado alto", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::amber);
        }
        else if (rec.status == balance::BalanceStatus::TooLow)
        {
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::amber);
            row.statusLabel.setText("Demasiado bajo", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::amber);
        }
        else
        {
            row.adjustmentLabel.setColour(juce::Label::textColourId, ui::Palette::green);
            row.statusLabel.setText("Equilibrado", juce::dontSendNotification);
            row.statusLabel.setColour(juce::Label::textColourId, ui::Palette::green);
        }
    }

    clipAlertLabel.setText(anyClip ? "CLIPPING!" : "Sin clipping", juce::dontSendNotification);
    clipAlertLabel.setColour(juce::Label::textColourId, anyClip ? ui::Palette::red : ui::Palette::textMuted);

    if (!report.imbalances.empty())
    {
        diagnosticsLabel.setText("Alerta: " + report.imbalances.front(), juce::dontSendNotification);
        diagnosticsLabel.setColour(juce::Label::textColourId, ui::Palette::amber);
    }
    else if (report.anchorFeedIndex >= 0)
    {
        diagnosticsLabel.setText(
            "Ancla actual: " + juce::String(getMusicalRoleInfo(report.anchorRole).displayName)
            + " (" + juce::String(report.anchorMeasuredLufs, 1) + " LUFS)  |  Tiempo analizado: "
            + juce::String(snap.elapsedAnalysisSec, 1) + " s",
            juce::dontSendNotification);
        diagnosticsLabel.setColour(juce::Label::textColourId, ui::Palette::textMuted);
    }

    if (showingAdvanced)
        advancedPanel.updateFromSnapshot(snap);
}

} // namespace cray::blueprint
