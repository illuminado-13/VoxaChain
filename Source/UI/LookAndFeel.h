#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace voxachain::ui
{

// Modern dark studio console palette (obsidian + graphite + vibrant semantic LEDs)
struct Palette
{
    static inline const juce::Colour bgDark       { 0xFF0A0C12 };
    static inline const juce::Colour bgPanel      { 0xFF11151F };
    static inline const juce::Colour bgCard       { 0xFF161B28 };
    static inline const juce::Colour bgElevated   { 0xFF1F2638 };
    static inline const juce::Colour border       { 0xFF283147 };
    static inline const juce::Colour borderGlow   { 0xFF394769 };
    static inline const juce::Colour textPrimary  { 0xFFF4F7FC };
    static inline const juce::Colour textMuted    { 0xFF8C97B2 };
    static inline const juce::Colour accentCyan   { 0xFF26E5BE };
    static inline const juce::Colour accentBlue   { 0xFF4CA3FF };
    static inline const juce::Colour accentAmber  { 0xFFFFB84D };
    static inline const juce::Colour accentCoral  { 0xFFFF6178 };
    static inline const juce::Colour accentViolet { 0xFFA580F5 };
    static inline const juce::Colour meterGood    { 0xFF2AE69E };
    static inline const juce::Colour meterWarn    { 0xFFFFC547 };
    static inline const juce::Colour meterClip    { 0xFFFF475E };
};

class VoxaLookAndFeel : public juce::LookAndFeel_V4
{
public:
    VoxaLookAndFeel()
    {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgDark);
        setColour(juce::Label::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::backgroundColourId, Palette::bgElevated);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::outlineColourId, Palette::border);
        setColour(juce::ComboBox::arrowColourId, Palette::accentCyan);
        setColour(juce::PopupMenu::backgroundColourId, Palette::bgCard);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::accentCyan.withAlpha(0.24f));
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::textPrimary);
        setColour(juce::TextButton::buttonColourId, Palette::bgElevated);
        setColour(juce::TextButton::buttonOnColourId, Palette::accentCyan.withAlpha(0.26f));
        setColour(juce::TextButton::textColourOffId, Palette::textMuted);
        setColour(juce::TextButton::textColourOnId, Palette::textPrimary);
        setColour(juce::Slider::textBoxTextColourId, Palette::textPrimary);
        setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
        setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    }

    void drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h,
                          float sliderPos, float startAngle, float endAngle,
                          juce::Slider& slider) override
    {
        const auto bounds = juce::Rectangle<int>(x, y, w, h).toFloat().reduced(3.0f);
        const float radius = std::min(bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto centre = bounds.getCentre();
        const float angle = startAngle + sliderPos * (endAngle - startAngle);
        const auto accent = slider.findColour(juce::Slider::rotarySliderFillColourId);
        const auto fillCol = accent.isTransparent() ? Palette::accentCyan : accent;

        // Subtle outer calibration ticks (11 ticks around dial)
        const float tickOuter = radius - 0.5f;
        const float tickInner = radius - std::max(3.0f, radius * 0.12f);
        for (int t = 0; t <= 10; ++t)
        {
            const float nt = static_cast<float>(t) / 10.0f;
            const float ta = startAngle + nt * (endAngle - startAngle) - juce::MathConstants<float>::halfPi;
            const bool lit = (nt <= sliderPos + 0.01f);
            g.setColour(lit ? fillCol.withAlpha(0.75f) : Palette::borderGlow.withAlpha(0.55f));
            g.drawLine(centre.x + std::cos(ta) * tickInner,
                       centre.y + std::sin(ta) * tickInner,
                       centre.x + std::cos(ta) * tickOuter,
                       centre.y + std::sin(ta) * tickOuter,
                       (t == 0 || t == 5 || t == 10) ? 1.5f : 0.9f);
        }

        const float trackW = std::max(2.6f, radius * 0.12f);
        const float arcR = tickInner - trackW * 0.7f - 1.0f;

        // Recessed background track
        juce::Path bgArc;
        bgArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour(Palette::bgDark.brighter(0.08f));
        g.strokePath(bgArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

        // Glowing active arc
        if (sliderPos > 0.002f)
        {
            juce::Path valArc;
            valArc.addCentredArc(centre.x, centre.y, arcR, arcR, 0.0f, startAngle, angle, true);
            g.setColour(fillCol.withAlpha(0.22f));
            g.strokePath(valArc, juce::PathStrokeType(trackW + 3.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            g.setColour(fillCol);
            g.strokePath(valArc, juce::PathStrokeType(trackW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        }

        // Soft drop shadow beneath machined dial cap
        const float capR = std::max(8.0f, arcR * 0.74f);
        g.setColour(juce::Colours::black.withAlpha(0.45f));
        g.fillEllipse(centre.x - capR, centre.y - capR + 1.8f, capR * 2.0f, capR * 2.0f);

        // Brushed dark metallic cap
        juce::ColourGradient grad(Palette::bgElevated.brighter(0.28f), centre.x - capR * 0.3f, centre.y - capR,
                                  Palette::bgDark.brighter(0.05f), centre.x + capR * 0.3f, centre.y + capR, false);
        g.setGradientFill(grad);
        g.fillEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f);

        // Crisp specular rim
        g.setColour(Palette::borderGlow.brighter(0.2f).withAlpha(0.75f));
        g.drawEllipse(centre.x - capR, centre.y - capR, capR * 2.0f, capR * 2.0f, 1.0f);
        g.setColour(juce::Colours::white.withAlpha(0.06f));
        g.drawEllipse(centre.x - capR + 1.3f, centre.y - capR + 1.3f, (capR - 1.3f) * 2.0f, (capR - 1.3f) * 2.0f, 0.8f);

        // Luminous indicator line
        juce::Path pointer;
        const float pLen = capR * 0.62f;
        const float pW = std::max(2.0f, capR * 0.14f);
        pointer.addRoundedRectangle(-pW * 0.5f, -capR + 2.2f, pW, pLen * 0.62f, pW * 0.5f);
        g.setColour(fillCol.brighter(0.25f));
        g.fillPath(pointer, juce::AffineTransform::rotation(angle).translated(centre.x, centre.y));
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                              bool isHighlighted, bool isDown) override
    {
        const auto r = b.getLocalBounds().toFloat().reduced(0.8f);
        const bool on = b.getToggleState();
        const auto accent = b.findColour(juce::TextButton::buttonOnColourId).withAlpha(1.0f);
        const auto activeCol = accent.getBrightness() > 0.25f ? accent : Palette::accentCyan;

        if (on)
        {
            juce::ColourGradient grad(activeCol.withAlpha(0.30f), r.getX(), r.getY(),
                                      activeCol.withAlpha(0.14f), r.getX(), r.getBottom(), false);
            g.setGradientFill(grad);
        }
        else
        {
            auto col = isDown ? bg.brighter(0.20f) : (isHighlighted ? bg.brighter(0.12f) : bg);
            g.setColour(col);
        }
        g.fillRoundedRectangle(r, 5.5f);

        // Top subtle highlight bevel
        g.setColour(juce::Colours::white.withAlpha(on ? 0.14f : 0.05f));
        g.drawHorizontalLine(static_cast<int>(r.getY()) + 1, r.getX() + 4.0f, r.getRight() - 4.0f);

        g.setColour(on ? activeCol.withAlpha(0.88f) : (isHighlighted ? Palette::borderGlow : Palette::border));
        g.drawRoundedRectangle(r, 5.5f, 1.0f);

        // Small glowing LED dot on toggleable buttons ("ON", "AIR", "LOW LAT", etc.)
        if (b.getClickingTogglesState() && r.getWidth() >= 48.0f)
        {
            const float dx = r.getX() + 8.5f;
            const float dy = r.getCentreY();
            if (on)
            {
                g.setColour(activeCol.withAlpha(0.35f));
                g.fillEllipse(dx - 5.0f, dy - 5.0f, 10.0f, 10.0f);
            }
            g.setColour(on ? activeCol.brighter(0.3f) : Palette::borderGlow);
            g.fillEllipse(dx - 2.4f, dy - 2.4f, 4.8f, 4.8f);
        }
    }

    void drawButtonText(juce::Graphics& g, juce::TextButton& b, bool, bool) override
    {
        auto r = b.getLocalBounds();
        if (b.getClickingTogglesState() && r.getWidth() >= 48)
            r = r.withTrimmedLeft(10);

        g.setFont(juce::FontOptions(10.5f, juce::Font::bold));
        g.setColour(b.getToggleState() ? Palette::textPrimary : Palette::textMuted.brighter(0.15f));
        g.drawFittedText(b.getButtonText(), r, juce::Justification::centred, 1);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool,
                      int, int, int, int, juce::ComboBox& box) override
    {
        const auto r = juce::Rectangle<float>(0, 0, (float)width, (float)height).reduced(0.8f);
        juce::ColourGradient grad(box.findColour(juce::ComboBox::backgroundColourId).brighter(0.08f), 0.0f, 0.0f,
                                  Palette::bgDark.brighter(0.07f), 0.0f, (float)height, false);
        g.setGradientFill(grad);
        g.fillRoundedRectangle(r, 5.5f);
        g.setColour(Palette::borderGlow.withAlpha(0.85f));
        g.drawRoundedRectangle(r, 5.5f, 1.0f);

        juce::Path arrow;
        const float cx = (float)width - 12.0f;
        const float cy = (float)height * 0.5f;
        arrow.addTriangle(cx - 3.6f, cy - 1.8f, cx + 3.6f, cy - 1.8f, cx, cy + 2.8f);
        g.setColour(Palette::accentCyan.withAlpha(0.85f));
        g.fillPath(arrow);
    }
};

} // namespace voxachain::ui
