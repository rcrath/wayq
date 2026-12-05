#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include "GUIConstants.h"
#include "WayQSlider.h"
#include <BinaryData.h>

// Draws a button label so the capital height sits on the button's vertical
// centre: measures the capital H's outline and aligns its midpoint with the
// middle of the text area. Labels at the same size share a baseline even when
// one has a descender.
inline void drawCentredButtonLabel (juce::Graphics& g, const juce::Font& font,
                                    const juce::String& label,
                                    juce::Rectangle<float> bounds)
{
    juce::GlyphArrangement reference;
    reference.addLineOfText (font, "H", 0.0f, 0.0f);
    juce::Path referenceOutline;
    reference.createPath (referenceOutline);

    const float x = bounds.getCentreX() - font.getStringWidthFloat (label) * 0.5f;
    const float baselineY = bounds.getCentreY() - referenceOutline.getBounds().getCentreY();

    juce::GlyphArrangement glyphs;
    glyphs.addLineOfText (font, label, x, baselineY);
    glyphs.draw (g);
}

// The RhythmEcho look, carried over to WayQ: Barlow text, flat rounded
// buttons that show a border only when off, rounded dark popup menus.
class WayQLookAndFeel : public juce::LookAndFeel_V4
{
public:
    WayQLookAndFeel()
    {
        // Tooltips follow the button style sheet — without these the V4
        // defaults leak through as flat gray, off-palette.
        setColour (juce::TooltipWindow::backgroundColourId, juce::Colour (GC::BTN_BG));
        setColour (juce::TooltipWindow::outlineColourId,    juce::Colour (GC::BTN_BORDER));
        setColour (juce::TooltipWindow::textColourId,       juce::Colour (GC::BTN_OFF_TEXT));

        // Pre-load all Barlow weights
        barlowRegular_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::BarlowRegular_ttf,
            BinaryData::BarlowRegular_ttfSize);
        barlowMedium_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::BarlowMedium_ttf,
            BinaryData::BarlowMedium_ttfSize);
        barlowSemiBold_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::BarlowSemiBold_ttf,
            BinaryData::BarlowSemiBold_ttfSize);
        barlowBold_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::BarlowBold_ttf,
            BinaryData::BarlowBold_ttfSize);

        // Barlow Regular is the default sans-serif for ALL text
        setDefaultSansSerifTypeface (barlowRegular_);

        // Pre-load Amarna for the "WayQ" wordmark.
        amarna_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::AmarnaRegular_ttf,
            BinaryData::AmarnaRegular_ttfSize);

        // Pre-load GNU Unifont — full BMP coverage, used for glyphs that
        // Barlow doesn't include.
        unifont_ = juce::Typeface::createSystemTypefaceFor (
            BinaryData::unifont_otf,
            BinaryData::unifont_otfSize);

        // Popup menu colors — the window itself is transparent so the rounded
        // background drawn in drawPopupMenuBackground shows its corners.
        setColour (juce::PopupMenu::backgroundColourId, juce::Colours::transparentBlack);
        setColour (juce::PopupMenu::textColourId, juce::Colour (GC::MENU_TEXT));
        setColour (juce::PopupMenu::headerTextColourId, juce::Colour (GC::MENU_TEXT));
        setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colours::white.withAlpha (0.07f));
        setColour (juce::PopupMenu::highlightedTextColourId, juce::Colour (GC::MENU_TEXT));
    }

    juce::Typeface::Ptr getBarlowRegularTypeface()  const { return barlowRegular_; }
    juce::Typeface::Ptr getBarlowMediumTypeface()   const { return barlowMedium_; }
    juce::Typeface::Ptr getBarlowSemiBoldTypeface() const { return barlowSemiBold_; }
    juce::Typeface::Ptr getBarlowBoldTypeface()     const { return barlowBold_; }
    juce::Typeface::Ptr getAmarnaTypeface()         const { return amarna_; }
    juce::Typeface::Ptr getUnifontTypeface()        const { return unifont_; }

    juce::Typeface::Ptr getTypefaceForFont (const juce::Font& font) override
    {
        auto name = font.getTypefaceName();
        if (barlowRegular_  != nullptr && name == barlowRegular_ ->getName()) return barlowRegular_;
        if (barlowMedium_   != nullptr && name == barlowMedium_  ->getName()) return barlowMedium_;
        if (barlowSemiBold_ != nullptr && name == barlowSemiBold_->getName()) return barlowSemiBold_;
        if (barlowBold_     != nullptr && name == barlowBold_    ->getName()) return barlowBold_;
        if (unifont_ != nullptr && name == unifont_->getName()) return unifont_;
        if (amarna_  != nullptr && name == amarna_ ->getName()) return amarna_;
        // Unknown name — defer to base class instead of silently substituting
        // Barlow (which would force a Windows-level fallback to some random
        // system font for symbols it lacks).
        return juce::LookAndFeel_V4::getTypefaceForFont (font);
    }

    // Barlow Regular for standard button labels, at BTN_SIZE capped to the
    // button interior. Buttons whose componentID is "unifont" get GNU Unifont
    // so symbols outside Barlow's coverage render. Alert dialogs keep JUCE's
    // default sizing.
    juce::Font getTextButtonFont (juce::TextButton& b, int h) override
    {
        if (b.findParentComponentOfClass<juce::AlertWindow>() != nullptr)
            return juce::LookAndFeel_V4::getTextButtonFont (b, h);

        if (unifont_ != nullptr && b.getComponentID() == "unifont")
            return juce::Font (juce::FontOptions (unifont_).withHeight ((float) (h - 1)));

        constexpr int inset = 1;
        const float fontH  = (float) juce::jmax (8, juce::jmin (b.getWidth(), h) - inset * 2);
        const float height = juce::jmin (fontH, GF::BTN_SIZE);

        return barlowRegular_ != nullptr
            ? juce::Font (juce::FontOptions (barlowRegular_).withHeight (height))
            : juce::LookAndFeel_V4::getTextButtonFont (b, h).withHeight (height);
    }

    // Draws button text with a small fixed inset (rather than JUCE's default
    // cornerSize-derived margin, which eats most of a small square button's
    // width) and shrinks the font proportionally if it would overflow.
    void drawButtonText (juce::Graphics& g, juce::TextButton& b,
                         bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        if (b.findParentComponentOfClass<juce::AlertWindow>() != nullptr)
        {
            juce::LookAndFeel_V4::drawButtonText (g, b, shouldDrawButtonAsHighlighted, shouldDrawButtonAsDown);
            return;
        }

        constexpr int inset = 1;
        auto textArea = b.getLocalBounds().reduced (inset);
        if (textArea.getWidth() <= 0 || textArea.getHeight() <= 0)
            return;

        auto font = getTextButtonFont (b, b.getHeight());
        const float textW = font.getStringWidthFloat (b.getButtonText());
        if (textW > (float) textArea.getWidth() && textW > 0.0f)
            font = font.withHeight (font.getHeight() * (float) textArea.getWidth() / textW);

        g.setColour (b.findColour (b.getToggleState() ? juce::TextButton::textColourOnId
                                                       : juce::TextButton::textColourOffId)
                      .withMultipliedAlpha (b.isEnabled() ? 1.0f : 0.5f));

        drawCentredButtonLabel (g, font, b.getButtonText(), textArea.toFloat());
    }

    // Flat rounded button: solid fill, and a 1 px border only in the off state.
    void drawButtonBackground (juce::Graphics& g, juce::Button& button,
                               const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        constexpr float rad = GUIConstants::BTN_RAD;
        auto full  = button.getLocalBounds().toFloat();
        auto inset = full.reduced (0.5f);

        auto baseColour = backgroundColour.withMultipliedSaturation (button.hasKeyboardFocus (true) ? 1.3f : 1.0f)
                                          .withMultipliedAlpha (button.isEnabled() ? 1.0f : 0.5f);

        if (shouldDrawButtonAsDown || shouldDrawButtonAsHighlighted)
        {
            const auto overlay = shouldDrawButtonAsDown ? juce::Colours::black.withAlpha (0.10f)
                                                        : juce::Colours::white.withAlpha (0.05f);

            baseColour = baseColour.withAlpha (1.0f)
                                   .overlaidWith (overlay)
                                   .withAlpha (baseColour.getFloatAlpha());
        }

        auto flatOnLeft   = button.isConnectedOnLeft();
        auto flatOnRight  = button.isConnectedOnRight();
        auto flatOnTop    = button.isConnectedOnTop();
        auto flatOnBottom = button.isConnectedOnBottom();

        auto makeShape = [&] (juce::Rectangle<float> r, float radius)
        {
            juce::Path p;
            p.addRoundedRectangle (r.getX(), r.getY(), r.getWidth(), r.getHeight(),
                                   radius, radius,
                                   ! (flatOnLeft  || flatOnTop),
                                   ! (flatOnRight || flatOnTop),
                                   ! (flatOnLeft  || flatOnBottom),
                                   ! (flatOnRight || flatOnBottom));
            return p;
        };

        g.setColour (baseColour);
        g.fillPath (makeShape (full, rad));

        if (! button.getToggleState())
        {
            g.setColour (button.findColour (juce::ComboBox::outlineColourId));
            g.strokePath (makeShape (inset, rad - 0.5f), juce::PathStrokeType (1.0f));
        }
    }

    // Preset bar: rounded box, stroked chevron at the right end.
    void drawComboBox (juce::Graphics& g, int width, int height, bool,
                       int, int, int, int, juce::ComboBox& box) override
    {
        const auto cornerSize = GUIConstants::BTN_RAD;
        const juce::Rectangle<int> boxBounds (0, 0, width, height);

        g.setColour (box.findColour (juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle (boxBounds.toFloat(), cornerSize);
        g.setColour (box.findColour (juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle (boxBounds.toFloat().reduced (0.5f, 0.5f), cornerSize, 1.0f);

        const float scale       = (float) height / (float) GUIConstants::BTN_H;
        const float arrowWidth  = 10.0f * scale;
        const float arrowHeight = 5.0f * scale;
        const float centreX     = (float) width - 15.0f;
        const float centreY     = (float) height * 0.5f;

        juce::Path path;
        path.startNewSubPath (centreX - arrowWidth * 0.5f, centreY - arrowHeight * 0.5f);
        path.lineTo (centreX, centreY + arrowHeight * 0.5f);
        path.lineTo (centreX + arrowWidth * 0.5f, centreY - arrowHeight * 0.5f);

        g.setColour (box.findColour (juce::ComboBox::arrowColourId).withAlpha ((box.isEnabled() ? 0.9f : 0.2f)));
        g.strokePath (path, juce::PathStrokeType
            (GUIConstants::ICON_BTN_STROKE, juce::PathStrokeType::JointStyle::curved, juce::PathStrokeType::EndCapStyle::rounded));
    }

    juce::Font getComboBoxFont (juce::ComboBox& box) override
    {
        const float height = juce::jmin (GF::BTN_SIZE, (float) box.getHeight() * 0.85f);
        return barlowRegular_ != nullptr
            ? juce::Font (juce::FontOptions (barlowRegular_).withHeight (height))
            : juce::LookAndFeel_V4::getComboBoxFont (box).withHeight (height);
    }

    // JUCE greys an unavailable entry by halving its alpha, which lands well
    // under readable contrast on the menu fill; draw it solid in its own grey.
    // The tick is replaced by a small dot.
    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                            bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColour) override
    {
        const juce::Colour unavailableText (GC::MENU_TEXT_UNAVAIL);

        if (isTicked && ! isSeparator && ! (isHighlighted && isActive))
        {
            g.setColour (findColour (juce::PopupMenu::highlightedBackgroundColourId).withMultipliedAlpha (0.5f));
            g.fillRect (area.reduced (1));
        }

        juce::LookAndFeel_V4::drawPopupMenuItem (g, area, isSeparator, true, isHighlighted && isActive,
                                                 false, hasSubMenu, text, shortcutKeyText,
                                                 icon, isActive ? textColour : &unavailableText);

        if (isTicked && ! isSeparator && icon == nullptr)
        {
            auto r = area.reduced (1);
            r.reduce (juce::jmin (5, area.getWidth() / 20), 0);

            const float maxFontHeight = r.getHeight() / 1.3f;
            const auto iconArea = r.removeFromLeft (juce::roundToInt (maxFontHeight)).toFloat();
            const float dotSize = maxFontHeight * 0.3f;

            g.setColour (isActive ? juce::Colour (GC::MENU_TEXT) : unavailableText);
            const float cx = (area.getX() - getPopupMenuBorderSize() + iconArea.getRight()) * 0.5f + 1.0f;
            g.fillEllipse (juce::Rectangle<float> (dotSize, dotSize)
                               .withCentre ({ cx, iconArea.getCentreY() }));
        }
    }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        const auto b = juce::Rectangle<float> (0.0f, 0.0f, (float) width, (float) height);

        g.setColour (juce::Colour (GC::MENU_BG));
        g.fillRoundedRectangle (b, GUIConstants::BTN_RAD);

        g.setColour (juce::Colour (GC::MENU_BORDER));
        g.drawRoundedRectangle (b.reduced (0.5f), GUIConstants::BTN_RAD, 1.0f);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text,
                      int width, int height) override
    {
        juce::Rectangle<int> bounds (width, height);
        constexpr float cornerSize = GUIConstants::BTN_RAD;
        constexpr float tooltipFontSize = 20.0f;

        g.setColour (findColour (juce::TooltipWindow::backgroundColourId));
        g.fillRoundedRectangle (bounds.toFloat(), cornerSize);

        g.setColour (findColour (juce::TooltipWindow::outlineColourId));
        g.drawRoundedRectangle (bounds.toFloat().reduced (0.5f, 0.5f), cornerSize, 1.0f);

        g.setColour (findColour (juce::TooltipWindow::textColourId));
        g.setFont (juce::Font (juce::FontOptions (barlowRegular_).withHeight (tooltipFontSize)));
        g.drawFittedText (text, bounds.reduced (7, 3), juce::Justification::centred, 1);
    }

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText,
                                            juce::Point<int> screenPos,
                                            juce::Rectangle<int> parentArea) override
    {
        constexpr float tooltipFontSize = 20.0f;
        constexpr int maxTooltipWidth = 600;

        juce::AttributedString s;
        s.setJustification (juce::Justification::centred);
        s.append (tipText,
                  juce::Font (juce::FontOptions (barlowRegular_).withHeight (tooltipFontSize)),
                  findColour (juce::TooltipWindow::textColourId));

        juce::TextLayout tl;
        tl.createLayoutWithBalancedLineLengths (s, (float) maxTooltipWidth);

        auto w = (int) (tl.getWidth()  + 14.0f);
        auto h = (int) (tl.getHeight() +  6.0f);

        return juce::Rectangle<int> (
            screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 24,
            screenPos.y > parentArea.getCentreY() ? screenPos.y - (h +  6) : screenPos.y +  6,
            w, h
        ).constrainedWithin (parentArea);
    }

    // Rotary knob (the Mix knob): background arc, filled value arc, pointer,
    // and a fixed centre tick at noon — the halfway detent in both modes.
    void drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height,
                           float sliderPos, float rotaryStartAngle, float rotaryEndAngle,
                           juce::Slider& slider) override
    {
        const auto  bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (4.0f);
        const auto  centre = bounds.getCentre();
        const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const float angle  = rotaryStartAngle + sliderPos * (rotaryEndAngle - rotaryStartAngle);
        const float arcTh  = juce::jmax (3.0f, radius * 0.16f);
        const float arcR   = radius - arcTh * 0.5f;

        juce::Path bg;
        bg.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f,
                          rotaryStartAngle, rotaryEndAngle, true);
        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.strokePath (bg, juce::PathStrokeType (arcTh, juce::PathStrokeType::curved,
                                                juce::PathStrokeType::rounded));

        juce::Path val;
        val.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f,
                           rotaryStartAngle, angle, true);
        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.strokePath (val, juce::PathStrokeType (arcTh, juce::PathStrokeType::curved,
                                                 juce::PathStrokeType::rounded));

        // Centre tick at noon (the rotary range is symmetric, so the midpoint
        // of the sweep is straight up).
        const float noon = (rotaryStartAngle + rotaryEndAngle) * 0.5f;
        const auto  tickAt = [&] (float r) {
            return juce::Point<float> (centre.x + r * std::sin (noon),
                                       centre.y - r * std::cos (noon));
        };
        g.setColour (juce::Colour (GUIConstants::Color::SLIDER_NOTCH));
        g.drawLine ({ tickAt (arcR - arcTh), tickAt (arcR + arcTh * 0.5f) }, 2.0f);

        // Pointer from just inside the arc toward the centre.
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        juce::Path ptr;
        const float ptrTh = juce::jmax (2.5f, radius * 0.10f);
        ptr.addRoundedRectangle (-ptrTh * 0.5f, -(arcR - arcTh * 0.5f),
                                 ptrTh, (arcR - arcTh * 0.5f) * 0.65f, ptrTh * 0.5f);
        g.fillPath (ptr, juce::AffineTransform::rotation (angle)
                             .translated (centre.x, centre.y));
    }

    void drawLinearSlider (juce::Graphics& g,
                           int x, int y, int width, int height,
                           float sliderPos, float /*minPos*/, float /*maxPos*/,
                           juce::Slider::SliderStyle, juce::Slider& slider) override
    {
        const float trackH = height * 0.6f;
        const float trackY = y + (height - trackH) * 0.5f;
        const float thumbR = height * 0.4f;
        const float trackR = trackH * 0.5f;   // pill ends

        // Track background
        g.setColour (slider.findColour (juce::Slider::backgroundColourId));
        g.fillRoundedRectangle ((float)x, trackY, (float)width, trackH, trackR);

        // Notch at tick value — vertical line cut into the track
        if (auto* rs = dynamic_cast<WayQSlider*> (&slider))
        {
            if (rs->hasTickMark())
            {
                float tickX = (float) rs->getPositionOfValue (rs->getTickValue());
                g.setColour (juce::Colour (GUIConstants::Color::SLIDER_NOTCH));
                g.fillRect (tickX - 0.5f, trackY, 2.0f, trackH);
            }
        }

        // Filled portion
        g.setColour (slider.findColour (juce::Slider::trackColourId));
        g.fillRoundedRectangle ((float)x, trackY, sliderPos - x, trackH, trackR);

        // Thumb - clamp centre so the circle stays within the slider bounds
        const float thumbCx = juce::jlimit ((float)x + thumbR, (float)(x + width) - thumbR, sliderPos);
        g.setColour (slider.findColour (juce::Slider::thumbColourId));
        g.fillEllipse (thumbCx - thumbR, y + (height - thumbR * 2) * 0.5f,
                       thumbR * 2, thumbR * 2);
    }

private:
    juce::Typeface::Ptr barlowRegular_;
    juce::Typeface::Ptr barlowMedium_;
    juce::Typeface::Ptr barlowSemiBold_;
    juce::Typeface::Ptr barlowBold_;
    juce::Typeface::Ptr amarna_;
    juce::Typeface::Ptr unifont_;
};

// Free helper: returns a Font that explicitly uses a loaded Barlow typeface.
// Use this anywhere you would otherwise call `g.setFont(SIZE)` so the Font is
// bound directly to our typeface instead of relying on the LookAndFeel default
// indirection (which JUCE 8 does not always honour). `style` picks the weight:
// "Medium", "SemiBold", "Bold"; anything else is Regular.
inline juce::Font getBarlowFont (float height, const juce::String& style = {})
{
    if (auto* lnf = dynamic_cast<WayQLookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel()))
    {
        // "semi" is checked before "bold" so "SemiBold" doesn't fall through to Bold.
        juce::Typeface::Ptr tf;

        if      (style.containsIgnoreCase ("semi"))   tf = lnf->getBarlowSemiBoldTypeface();
        else if (style.containsIgnoreCase ("bold"))   tf = lnf->getBarlowBoldTypeface();
        else if (style.containsIgnoreCase ("medium")) tf = lnf->getBarlowMediumTypeface();
        else                                          tf = lnf->getBarlowRegularTypeface();

        if (tf != nullptr)
            return juce::Font (juce::FontOptions (tf).withHeight (height));
    }
    return juce::Font (juce::FontOptions().withHeight (height));
}

// Free helper: apply the standard button color scheme to any TextButton —
// dark fill with a grey border when off, solid teal with dark text when on.
inline void applyStandardButtonStyle (juce::TextButton& b)
{
    b.setColour (juce::TextButton::buttonColourId,   juce::Colour (GC::BTN_BG));
    b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (GC::BTN_TEAL));
    b.setColour (juce::TextButton::textColourOffId,  juce::Colour (GC::BTN_OFF_TEXT));
    b.setColour (juce::TextButton::textColourOnId,   juce::Colour (GC::BTN_ON_TEXT));
    b.setColour (juce::ComboBox::outlineColourId,    juce::Colour (GC::BTN_BORDER));
}

// Free helper: returns a Font bound to Amarna — the "WayQ" wordmark face.
inline juce::Font getAmarnaFont (float height)
{
    if (auto* lnf = dynamic_cast<WayQLookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel()))
    {
        if (auto tf = lnf->getAmarnaTypeface())
            return juce::Font (juce::FontOptions (tf).withHeight (height));
    }
    return juce::Font (juce::FontOptions().withHeight (height));
}

// Free helper: returns a Font bound to GNU Unifont. Covers the full BMP
// (symbols not present in Barlow).
inline juce::Font getUnifontFont (float height)
{
    if (auto* lnf = dynamic_cast<WayQLookAndFeel*> (&juce::LookAndFeel::getDefaultLookAndFeel()))
    {
        if (auto tf = lnf->getUnifontTypeface())
            return juce::Font (juce::FontOptions (tf).withHeight (height));
    }
    return juce::Font (juce::FontOptions().withHeight (height));
}
