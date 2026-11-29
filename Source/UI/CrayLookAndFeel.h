#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace cray::blueprint::ui
{

namespace Palette
{
inline const juce::Colour bgMain       { 0xff0e1015 };
inline const juce::Colour bgCard       { 0xff161a23 };
inline const juce::Colour bgElevated   { 0xff1e2430 };
inline const juce::Colour border       { 0xff2a3142 };
inline const juce::Colour textPrimary  { 0xfff0f4f8 };
inline const juce::Colour textMuted    { 0xff8b95a8 };
inline const juce::Colour cyan         { 0xff00e5ff };
inline const juce::Colour green        { 0xff2ceaa3 };
inline const juce::Colour amber        { 0xffffb74d };
inline const juce::Colour red          { 0xffff5252 };
} // namespace Palette

class CrayLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CrayLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgMain);
        setColour(juce::ComboBox::backgroundColourId, Palette::bgElevated);
        setColour(juce::ComboBox::outlineColourId, Palette::border);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Palette::cyan);
        setColour(juce::PopupMenu::backgroundColourId, Palette::bgElevated);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::cyan.withAlpha(0.22f));
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::textPrimary);
        setColour(juce::TextButton::buttonColourId, Palette::bgElevated);
        setColour(juce::TextButton::buttonOnColourId, Palette::cyan.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, Palette::textPrimary);
        setColour(juce::TextButton::textColourOnId, Palette::cyan);
        setColour(juce::Label::textColourId, Palette::textPrimary);
        setColour(juce::TextEditor::backgroundColourId, Palette::bgElevated);
        setColour(juce::TextEditor::outlineColourId, Palette::border);
        setColour(juce::TextEditor::textColourId, Palette::textPrimary);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool shouldDrawButtonAsHighlighted,
                              bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat().reduced(0.5f);
        auto base = backgroundColour;
        if (shouldDrawButtonAsDown)
            base = base.brighter(0.18f);
        else if (shouldDrawButtonAsHighlighted)
            base = base.brighter(0.08f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, 5.0f);
        g.setColour(Palette::border);
        g.drawRoundedRectangle(bounds, 5.0f, 1.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override
    {
        auto bounds = juce::Rectangle<float>(0.5f, 0.5f, static_cast<float>(width) - 1.0f, static_cast<float>(height) - 1.0f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 5.0f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 5.0f, 1.0f);

        juce::Path arrow;
        const float cx = static_cast<float>(width) - 14.0f;
        const float cy = static_cast<float>(height) * 0.5f;
        arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }
};

} // namespace cray::blueprint::ui
