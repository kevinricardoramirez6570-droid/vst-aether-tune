#pragma once

#include <JuceHeader.h>
#include <cmath>

class CyberSigilLookAndFeel : public juce::LookAndFeel_V4
{
public:
    CyberSigilLookAndFeel()
    {
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xff231724));
        setColour(juce::ComboBox::textColourId, juce::Colour(0xfffce8f0));
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0x88f4a4c0));
        setColour(juce::ComboBox::arrowColourId, juce::Colour(0xfff8bbd0));
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xff1e1420));
        setColour(juce::PopupMenu::textColourId, juce::Colour(0xfffce8f0));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xffec8fb4));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colour(0xff1a0f18));
    }

    void drawRotarySlider(juce::Graphics& g,
                          int x, int y, int width, int height,
                          float sliderPos,
                          const float rotaryStartAngle,
                          const float rotaryEndAngle,
                          juce::Slider& slider) override
    {
        juce::ignoreUnused(slider);

        const float boundsSize = static_cast<float>(juce::jmin(width, height));
        const float cx = static_cast<float>(x) + static_cast<float>(width) * 0.5f;
        const float cy = static_cast<float>(y) + static_cast<float>(height) * 0.5f;
        const float outerR = boundsSize * 0.44f;
        const float knobR = outerR * 0.72f;
        const float angle = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);

        // Segmented outer track ticks
        constexpr int tickCount = 28;
        for (int i = 0; i < tickCount; ++i)
        {
            const float norm = static_cast<float>(i) / static_cast<float>(tickCount - 1);
            const float tAngle = rotaryStartAngle + norm * (rotaryEndAngle - rotaryStartAngle);
            const bool active = norm <= sliderPos + 0.001f;

            const float r1 = outerR * 0.86f;
            const float r2 = active ? outerR * 1.03f : outerR * 0.96f;

            const float x1 = cx + std::sin(tAngle) * r1;
            const float y1 = cy - std::cos(tAngle) * r1;
            const float x2 = cx + std::sin(tAngle) * r2;
            const float y2 = cy - std::cos(tAngle) * r2;

            g.setColour(active ? juce::Colour(0xffd94d8c) : juce::Colour(0x452b1625));
            g.drawLine(x1, y1, x2, y2, active ? 2.4f : 1.4f);
        }

        // Glow arc underneath value
        juce::Path arcPath;
        arcPath.addCentredArc(cx, cy, outerR * 0.81f, outerR * 0.81f, 0.0f,
                              rotaryStartAngle, angle, true);
        g.setColour(juce::Colour(0xffec5c9b));
        g.strokePath(arcPath, juce::PathStrokeType(2.8f, juce::PathStrokeType::curved,
                                                   juce::PathStrokeType::rounded));

        // Drop shadow
        g.setColour(juce::Colour(0x55290d1f));
        g.fillEllipse(cx - knobR + 1.0f, cy - knobR + 6.0f, knobR * 2.0f, knobR * 2.0f);

        // Dark chrome metallic body
        juce::ColourGradient bodyGrad(juce::Colour(0xff3b2738), cx - knobR * 0.5f, cy - knobR * 0.7f,
                                      juce::Colour(0xff140c15), cx + knobR * 0.5f, cy + knobR * 0.8f,
                                      false);
        g.setGradientFill(bodyGrad);
        g.fillEllipse(cx - knobR, cy - knobR, knobR * 2.0f, knobR * 2.0f);

        // Outer beveled pastel ring
        g.setColour(juce::Colour(0x99fbd1e3));
        g.drawEllipse(cx - knobR + 1.2f, cy - knobR + 1.2f, (knobR - 1.2f) * 2.0f, (knobR - 1.2f) * 2.0f, 1.4f);

        // Inner machined cap
        const float innerR = knobR * 0.68f;
        juce::ColourGradient capGrad(juce::Colour(0xff231623), cx, cy - innerR,
                                     juce::Colour(0xff352235), cx, cy + innerR, false);
        g.setGradientFill(capGrad);
        g.fillEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f);

        g.setColour(juce::Colour(0x40f8bbd0));
        g.drawEllipse(cx - innerR, cy - innerR, innerR * 2.0f, innerR * 2.0f, 1.0f);

        // Cyber diamond indicator needle
        const float px = cx + std::sin(angle) * (knobR * 0.72f);
        const float py = cy - std::cos(angle) * (knobR * 0.72f);
        const float p0x = cx + std::sin(angle) * (knobR * 0.28f);
        const float p0y = cy - std::cos(angle) * (knobR * 0.28f);

        g.setColour(juce::Colour(0xffffcbe0));
        g.drawLine(p0x, p0y, px, py, 3.0f);
        g.setColour(juce::Colour(0xffff4d94));
        g.fillEllipse(px - 3.0f, py - 3.0f, 6.0f, 6.0f);
    }

    juce::Font getComboBoxFont(juce::ComboBox&) override
    {
        return juce::Font(juce::FontOptions(13.0f, juce::Font::bold));
    }
};
