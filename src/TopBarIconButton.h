#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "GUIConstants.h"

class TopBarIconButton final : public juce::TextButton
{
public:
    enum class Icon
    {
        prev,
        next,
        presetMgmt,
        undo,
        redo,
        tooltips,
        bypass,
        menu
    };

    TopBarIconButton (Icon icon, const juce::String& label)
        : juce::TextButton (label), icon_ (icon)
    {
        setTitle (label);
    }

protected:
    void paintButton (juce::Graphics& g, bool isHighlighted, bool isDown) override
    {
        const bool isOn = getToggleState();

        getLookAndFeel().drawButtonBackground (
            g, *this, findColour (isOn ? buttonOnColourId : buttonColourId),
            isHighlighted, isDown);

        g.setColour (findColour (isOn ? textColourOnId : textColourOffId));
        drawIcon (g);
    }

private:
    void drawIcon (juce::Graphics& g) const
    {
        const auto bounds = getLocalBounds().toFloat();
        const auto centre = bounds.getCentre();

        constexpr float defaultButtonSize = GUIConstants::BTN_H;
        const float scale = juce::jmin (bounds.getWidth(), bounds.getHeight()) / defaultButtonSize;
        const float stroke = GUIConstants::ICON_BTN_STROKE * scale;
        const juce::PathStrokeType strokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::rounded); //rounded cap for terminal sections
        const juce::PathStrokeType jointStrokeType (stroke, juce::PathStrokeType::curved, juce::PathStrokeType::butt); //butt cap for overlapping sections

        switch (icon_)
        {
            // Prev/Next
            case Icon::prev:
            case Icon::next:
            {
                constexpr float halfWidth = 5.0f;
                constexpr float halfHeight = 2.5f;

                juce::Path arrow;
                arrow.startNewSubPath (-halfWidth, -halfHeight);
                arrow.lineTo (0.0f, halfHeight);
                arrow.lineTo (halfWidth, -halfHeight);

                constexpr float quarterTurn = juce::MathConstants<float>::halfPi;
                const float angle = icon_ == Icon::prev ? quarterTurn : -quarterTurn;
                const auto transform = juce::AffineTransform::rotation (angle)
                                           .scaled (scale)
                                           .translated (centre.x, centre.y);

                g.strokePath (arrow, strokeType, transform);
                break;
            }

            // Preset Mgmt
            case Icon::presetMgmt:
            {
                juce::Path folder;

                // back
                folder.startNewSubPath (-8.5f, 6.5f);
                folder.lineTo (-8.5f, -6.5f);
                folder.lineTo (-4.17f, -6.5f);
                folder.lineTo (-2.72f, -5.06f);
                folder.lineTo (7.39f, -5.06f);
                folder.lineTo (7.39f, -2.0f);

                // front
                folder.startNewSubPath (-8.5f, 6.5f);
                folder.lineTo (-6.39f, -2.0f);
                folder.lineTo (9.5f, -2.0f);
                folder.lineTo (7.39f, 6.5f);
                folder.closeSubPath();

                const auto transform = juce::AffineTransform::scale (scale).translated (centre.x, centre.y);
                g.strokePath (folder, jointStrokeType, transform);
                break;
            }

            // Undo/Redo
            case Icon::undo:
            case Icon::redo:
            {
                constexpr float radius = 5.57f;
                constexpr float startAngle = juce::degreesToRadians (35.0f);
                constexpr float endAngle = juce::degreesToRadians (300.0f);

                juce::Path arrow;
                arrow.addCentredArc (0.0f, 0.0f, radius, radius, 0.0f, startAngle, endAngle, true);

                // extend arc to tip of arrow, minus tipPullback to avoid cap overlap
                constexpr juce::Point<float> tip { 0.65f, -6.10f };
                const juce::Point<float> arcStart { radius * std::sin (startAngle),
                                  -radius * std::cos (startAngle) };
                constexpr float tipPullback = 0.5f; 
                const auto connectorEnd = tip + (arcStart - tip) * (tipPullback / tip.getDistanceFrom (arcStart));
                arrow.startNewSubPath (arcStart);
                arrow.lineTo (connectorEnd);

                arrow.startNewSubPath (3.55f, -6.10f);
                arrow.lineTo (tip);
                arrow.lineTo (2.05f, -3.52f);

                const float scaleX = icon_ == Icon::redo ? -scale : scale;
                const auto transform = juce::AffineTransform::scale (scaleX, scale).translated (centre.x, centre.y);
                g.strokePath (arrow, strokeType, transform);
                break;
            }

            // Tooltips
            case Icon::tooltips:
            {
                constexpr float ringRadius = 7.5f;
                constexpr float dotDiameter = 1.5f;

                juce::Path info;
                info.addEllipse (-ringRadius, -ringRadius, ringRadius * 2.0f, ringRadius * 2.0f);
                info.startNewSubPath (0.0f, -1.25f);
                info.lineTo (0.0f, 3.75f);

                const auto transform = juce::AffineTransform::scale (scale).translated (centre.x, centre.y);
                g.strokePath (info, strokeType, transform);

                const float dotSize = dotDiameter * scale;
                const float dotCentreY = centre.y - 3.75f * scale;
                g.fillEllipse (centre.x - dotSize * 0.5f, dotCentreY - dotSize * 0.5f, dotSize, dotSize);
                break;
            }

            // Bypass
            case Icon::bypass:
            {
                constexpr float radius = 5.81f;
                constexpr float ringCentreY = 0.93f;
                const float startAngle = juce::degreesToRadians (44.5f);
                const float endAngle = juce::degreesToRadians (315.5f);

                juce::Path power;
                power.addCentredArc (0.0f, ringCentreY, radius, radius, 0.0f, startAngle, endAngle, true);

                power.startNewSubPath (0.0f, -6.23f);
                power.lineTo (0.0f, -0.93f);

                const auto transform = juce::AffineTransform::scale (scale).translated (centre.x, centre.y);
                g.strokePath (power, strokeType, transform);
                break;
            }

            // Menu (Hamburger)
            case Icon::menu:
            {
                const float halfWidth = 6.0f * scale;
                const float lineSpacing = 4.5f * scale;

                juce::Path lines;
                for (const float offset : { -lineSpacing, 0.0f, lineSpacing })
                {
                    const float y = centre.y + offset;
                    lines.startNewSubPath (centre.x - halfWidth, y);
                    lines.lineTo (centre.x + halfWidth, y);
                }

                g.strokePath (lines, strokeType);
                break;
            }
        }
    }

    const Icon icon_;
};