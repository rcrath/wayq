#include "OutFilterRow.h"
#include "WayQLookAndFeel.h"

namespace { constexpr int kTabWidth = 36; }

// Display constants — kept in one place so paint and hit-test stay consistent.
namespace
{
    constexpr float kDisplayDbRange  = 15.0f;   // ±dB visible vertical span
    constexpr int   kHandleHitPx     = 10;      // grab radius for HP/LP/bell dots
    constexpr int   kHandleDotR      = 10;      // radius of the gold grab dot (doubled 07/05)
    constexpr float kFreqEdgeInsetPx = 10.0f;   // inset of 20 Hz / 20 kHz from cell edges
                                                // — matches how slider thumbs travel
                                                // inside their tracks, not edge-to-edge.

    constexpr float kBracketArmGapPx     =  4.0f;   // min gap from bell dot centre to arm
    constexpr float kBracketArmEdgePadPx =  8.0f;   // min gap from arm tip to cell edge
    constexpr float kBracketHitH         = 26.0f;
    constexpr float kBracketCapH         = 32.0f;
    constexpr float kBracketQPxPerOctave = 70.0f;
    constexpr float kBracketTipSlopPx    = 10.0f;   // horizontal grab slop around a Q tip
    constexpr float kFineSensitivity     = 0.1f;   // shift-held fine-tune multiplier

    // Baxandall (modeX) tilt handles drawn from yinyang.svg.
    constexpr float kYinyangDispR        = 14.0f;   // SVG outer radius 95 → this many screen px

    // Response-curve dB cap. The curve is drawn UNCLAMPED so it exits the cell
    // at its true slope (the stroke is clipped to the cell instead); this cap
    // only keeps an extreme response from producing huge path coordinates.
    constexpr float kCurveDbCap          = 60.0f;

    // Branding watermarks behind the curves — as bright as they can be
    // without competing with the curves, handles, and spectrum (all of which
    // draw OVER them). Single numbers for later taste tweaks.
    constexpr float kWordmarkAlpha       = 0.8f;    // "WayQ" text, bottom-left quadrant
    constexpr float kLogoAlpha           = 0.7f;    // Way Music logo, top-right quadrant

    // Spectrum viewers, coloured from the top-bar button style sheet: input
    // (signal at rest, pre-EQ) = the buttons' rest-text pale teal-white;
    // output (the result) = the buttons' active bright teal.
    constexpr juce::uint32 kSpecInColour  = GC::BTN_TEXT;
    constexpr juce::uint32 kSpecOutColour = GC::BTN_ACTIVE;
    constexpr float kSpecFillAlpha        = 0.16f;
    constexpr float kSpecLineAlpha        = 0.55f;
    constexpr int   kSpecFps              = 30;     // GUI pull/repaint rate
    constexpr int   kSpecPxStep           = 2;      // horizontal path resolution

    // Hover readout (issue #4): freq/gain chip over non-control graph area,
    // self-expiring this many ms after the cursor stops moving.

    // User-visible channel letter: normal stereo shows L/R, M/S mode shows M/S.
    // channel 0 = A slot (L or M), channel 1 = B slot (R or S).
    juce::String channelModeLetter (bool msMode, int channel)
    {
        if (msMode) return channel == 0 ? "M" : "S";
        return channel == 0 ? "L" : "R";
    }
}

// Physical arm limits: from just outside the bell dot to just inside the cell edge.
static void bellArmLimits (float xF, juce::Rectangle<int> cell, float& armMin, float& armMax)
{
    armMin = (float) kHandleDotR + kBracketArmGapPx;
    const float distL = xF - (float) cell.getX();
    const float distR = (float) cell.getRight() - xF;
    const float fullSpan = std::min (distL, distR) - kBracketArmEdgePadPx;
    armMax = fullSpan / 3.0f;
    armMax = std::max (armMax, armMin + 1.0f);
}

// Q → arm length. Inverted: wide bell (low Q) → long arm; narrow (high Q) → short arm.
static float qToArmPx (float q, float qMin, float qMax, float armMin, float armMax)
{
    const float lo   = std::log10 (qMin);
    const float hi   = std::log10 (qMax);
    const float norm = juce::jlimit (0.0f, 1.0f, (std::log10 (q) - lo) / (hi - lo));
    return armMin + (1.0f - norm) * (armMax - armMin);
}

// Arm length → Q (inverse of qToArmPx).
static float armPxToQ (float arm, float qMin, float qMax, float armMin, float armMax)
{
    const float norm = juce::jlimit (0.0f, 1.0f, (arm - armMin) / (armMax - armMin));
    const float lo   = std::log10 (qMin);
    const float hi   = std::log10 (qMax);
    return std::pow (10.0f, hi + norm * (lo - hi));
}

// HP/LP Q → vertical dot y-position within cell. Default Q maps to cell centre.
static float hpLpQToY (float q, juce::Rectangle<int> cell)
{
    const float logDefault = std::log10 (OutputFilter::HP_LP_Q_DEFAULT);
    const float logQ       = std::log10 (std::max (q, OutputFilter::HP_LP_Q_MIN));
    const float logMin     = std::log10 (OutputFilter::HP_LP_Q_MIN);
    const float logMax     = std::log10 (OutputFilter::HP_LP_Q_MAX);
    const float maxRange   = std::max (logDefault - logMin, logMax - logDefault);
    const float cy         = (float) cell.getCentreY();
    const float halfH      = (float) cell.getHeight() * 0.5f;
    const float dy         = -(logQ - logDefault) / maxRange * halfH;
    return juce::jlimit ((float) cell.getY(), (float) cell.getBottom(), cy + dy);
}

OutFilterRow::OutFilterRow (const juce::String& labelText,
                            juce::AudioProcessorValueTreeState& apvts,
                            const juce::String& hpA,          const juce::String& hpB,
                            const juce::String& hpQA,         const juce::String& hpQB,
                            const juce::String& fA,            const juce::String& fB,
                            const juce::String& gA,            const juce::String& gB,
                            const juce::String& qA,            const juce::String& qB,
                            const juce::String& lpA,           const juce::String& lpB,
                            const juce::String& lpQA,          const juce::String& lpQB,
                            const juce::String& deltaA,        const juce::String& deltaB,
                            const juce::String& bassTiltFreqA, const juce::String& bassTiltFreqB,
                            const juce::String& bassTiltGainA, const juce::String& bassTiltGainB,
                            const juce::String& trebTiltFreqA, const juce::String& trebTiltFreqB,
                            const juce::String& trebTiltGainA, const juce::String& trebTiltGainB,
                            const juce::String& eqModeXA,     const juce::String& eqModeXB)
    : apvts_ (apvts), labelText_ (labelText)
{
    paramIds_[KHP]        [0] = hpA;          paramIds_[KHP]        [1] = hpB;
    paramIds_[KHpQ]       [0] = hpQA;         paramIds_[KHpQ]       [1] = hpQB;
    paramIds_[KMidF]      [0] = fA;           paramIds_[KMidF]      [1] = fB;
    paramIds_[KMidG]      [0] = gA;           paramIds_[KMidG]      [1] = gB;
    paramIds_[KMidQ]      [0] = qA;           paramIds_[KMidQ]      [1] = qB;
    paramIds_[KLP]        [0] = lpA;          paramIds_[KLP]        [1] = lpB;
    paramIds_[KLpQ]       [0] = lpQA;         paramIds_[KLpQ]       [1] = lpQB;
    paramIds_[KBassTiltF] [0] = bassTiltFreqA; paramIds_[KBassTiltF] [1] = bassTiltFreqB;
    paramIds_[KBassTiltG] [0] = bassTiltGainA; paramIds_[KBassTiltG] [1] = bassTiltGainB;
    paramIds_[KTrebTiltF] [0] = trebTiltFreqA; paramIds_[KTrebTiltF] [1] = trebTiltFreqB;
    paramIds_[KTrebTiltG] [0] = trebTiltGainA; paramIds_[KTrebTiltG] [1] = trebTiltGainB;
    deltaPid_[0]    = deltaA;     deltaPid_[1]    = deltaB;
    eqModeXPid_[0] = eqModeXA;   eqModeXPid_[1] = eqModeXB;

    static const char* labels[NumKnobs] = { "HP", "HpQ", "F", "G", "Q", "LP", "LpQ",
                                             "BassTiltF", "BassTiltG", "TrebTiltF", "TrebTiltG" };

    for (int k = 0; k < NumKnobs; ++k)
    {
        knobs_[k].setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knobs_[k].setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knobs_[k].setName (labels[k]);
        knobs_[k].setComponentID (labels[k]);

        // Default value used by WayQSlider's mouseDoubleClick = setValue(defaultVal_).
        // Read straight from APVTS so it stays in lockstep with createParameterLayout.
        if (auto* p = apvts_.getParameter (paramIds_[k][0]))
            knobs_[k].setDefaultValue (p->convertFrom0to1 (p->getDefaultValue()));

        // Plumbing-only: the row owns all mouse handling for the unified cell.
        knobs_[k].setInterceptsMouseClicks (false, false);

        // Make the slider invisible — it exists only to bridge APVTS values.
        knobs_[k].setColour (juce::Slider::backgroundColourId,         juce::Colours::transparentBlack);
        knobs_[k].setColour (juce::Slider::trackColourId,              juce::Colours::transparentBlack);
        knobs_[k].setColour (juce::Slider::thumbColourId,              juce::Colours::transparentBlack);
        knobs_[k].setColour (juce::Slider::rotarySliderFillColourId,   juce::Colours::transparentBlack);
        knobs_[k].setColour (juce::Slider::rotarySliderOutlineColourId,juce::Colours::transparentBlack);
        knobs_[k].setColour (juce::Slider::textBoxOutlineColourId,     juce::Colours::transparentBlack);

        knobs_[k].onValueChange = [this, k]
        {
            if (linked_)
            {
                // mirror to B in real time
                if (auto* p = apvts_.getParameter (paramIds_[k][1]))
                    p->setValueNotifyingHost (
                        p->convertTo0to1 ((float) knobs_[k].getValue()));
            }
            repaint();
        };
        // Child but never visible: the rotary painter always draws its noon
        // tick in solid SLIDER_NOTCH, so a "transparent" parked slider still
        // leaves a white scrap at the cell's top center if allowed to paint.
        addChildComponent (knobs_[k]);
    }

    // Channel tab buttons — real buttons in the left gutter (unlinked only),
    // modeled on the link button's scheme: Ch L lights teal (the channel A
    // curve color) when active, Ch R lights amber (the channel B curve color).
    auto styleTab = [] (DoubleClickTextButton& b, juce::uint32 activeBg)
    {
        // Lit state is owned by selectChannel() — never by the click itself,
        // so the two tabs can't drift into both-lit or neither-lit.
        b.setClickingTogglesState (false);
        b.setColour (juce::TextButton::buttonColourId,   juce::Colour (GC::LINK_BG));
        b.setColour (juce::TextButton::buttonOnColourId, juce::Colour (activeBg));
        b.setColour (juce::TextButton::textColourOffId,  juce::Colour (GC::LINK_TEXT));
        b.setColour (juce::TextButton::textColourOnId,   juce::Colour (GC::LINK_BG));
    };
    styleTab (tabA_, GC::TITLE_RHYTHM);   // teal when active
    styleTab (tabB_, GC::TITLE_ECHO);     // amber when active

    // Bell peak (mid freq+gain thumb) gets z-priority over the channel buttons:
    // when a click lands within the peak's grab radius, the button refuses the
    // hit and the click falls through to OutFilterRow::mouseDown for bell drag.
    auto onBellPeak = [this] (DoubleClickTextButton& btn, juce::Point<int> local) -> bool
    {
        const juce::Point<int> rowPt = local + btn.getBoundsInParent().getPosition();
        const auto cell = cellBounds();
        if (! cell.contains (rowPt)) return false;
        const float bellF = *apvts_.getRawParameterValue (paramIds_[KMidF][activeChan_]);
        const float bellG = *apvts_.getRawParameterValue (paramIds_[KMidG][activeChan_]);
        const int xB = (int) freqToX (bellF, cell);
        const int yB = (int) gainToY (bellG, cell);
        const int dx = rowPt.x - xB, dy = rowPt.y - yB;
        const int r  = kHandleHitPx + kHandleDotR;
        return (dx * dx + dy * dy) <= (r * r);
    };
    tabA_.shouldFallThrough = [this, onBellPeak] (juce::Point<int> p) { return onBellPeak (tabA_, p); };
    tabB_.shouldFallThrough = [this, onBellPeak] (juce::Point<int> p) { return onBellPeak (tabB_, p); };

    tabA_.setRadioGroupId (1001);
    tabB_.setRadioGroupId (1001);
    tabA_.setToggleState (true, juce::dontSendNotification);
    tabA_.onClick = [this] { selectChannel (0); };
    tabB_.onClick = [this] { if (! linked_) selectChannel (1); };
    tabA_.onDoubleClick = [this] { resetChannelDefaults (0); };
    tabB_.onDoubleClick = [this] { if (! linked_) resetChannelDefaults (1); };
    // Captions/tooltips (L/R normal, M/S in M/S mode) are set by
    // onMsModeChanged(), called once below at construction time.
    addAndMakeVisible (tabA_);
    addAndMakeVisible (tabB_);

    linkBtn_.setClickingTogglesState (true);
    linkBtn_.setToggleState (linked_, juce::dontSendNotification);
    applyLinkButtonStyle (linkBtn_);
    linkBtn_.setTooltip ("on: link channels. off: restore previous. double click reset just these to their default");
    linkBtn_.onClick = [this]
    {
        setLinked (linkBtn_.getToggleState());
    };
    linkBtn_.onDoubleClick = [this]
    {
        resetSectionToDefaults();
    };
    addAndMakeVisible (linkBtn_);

    // Combined delta/polarity button per channel: single click cycles 0 (off) → 1 (Δ) → 2 (Ø) → 0...
    // Double-click resets to state 0. Link semantics: linked = one control
    // (channel A's button) drives BOTH channels, B's button hidden — no
    // channel distinction while linked. Unlinked = both buttons, per-channel.
    // In M/S mode polarity (2) is unavailable — the cycle skips it.
    auto setupDeltaPolBtn = [&] (DoubleClickTextButton& btn)
    {
        btn.setColour (juce::TextButton::buttonColourId,   juce::Colour (GC::FAFO_TRACK_BG));
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (GC::TAB_ACTIVE));
        btn.setColour (juce::TextButton::textColourOffId,  juce::Colour (GC::TAB_ACTIVE));
        btn.setColour (juce::TextButton::textColourOnId,   juce::Colour (GC::BG));
        btn.setComponentID ("unifont");
        addAndMakeVisible (btn);
    };
    setupDeltaPolBtn (deltaPolarityBtn_);
    setupDeltaPolBtn (deltaPolarityBtn_B_);
    updateDeltaTooltips();

    deltaPolarityBtn_.onClick = [this]
    {
        const int cur  = (int) *apvts_.getRawParameterValue (deltaPid_[0]);
        const int next = msMode_ ? (cur == 0 ? 1 : 0)
                                 : (cur == 0) ? 1 : (cur == 1) ? 2 : 0;
        auto write = [this, next] (int chan)
        {
            if (auto* p = apvts_.getParameter (deltaPid_[chan]))
                p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
        };
        write (0);
        if (linked_) write (1);
    };
    deltaPolarityBtn_.onDoubleClick = [this]
    {
        auto write = [this] (int chan)
        {
            if (auto* p = apvts_.getParameter (deltaPid_[chan]))
                p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
        };
        write (0);
        if (linked_) write (1);
    };
    deltaPolarityBtn_B_.onClick = [this]
    {
        const int cur  = (int) *apvts_.getRawParameterValue (deltaPid_[1]);
        const int next = msMode_ ? (cur == 0 ? 1 : 0)
                                 : (cur == 0) ? 1 : (cur == 1) ? 2 : 0;
        if (auto* p = apvts_.getParameter (deltaPid_[1]))
            p->setValueNotifyingHost (p->convertTo0to1 ((float) next));
    };
    deltaPolarityBtn_B_.onDoubleClick = [this]
    {
        if (auto* p = apvts_.getParameter (deltaPid_[1]))
            p->setValueNotifyingHost (p->convertTo0to1 (0.0f));
    };

    // EQ mode X toggle (P = HP/LP pass mode, X = tilt mode) — per-channel A+B pair.
    auto setupModeXBtn = [&] (juce::TextButton& btn)
    {
        btn.setClickingTogglesState (true);
        btn.setColour (juce::TextButton::buttonColourId,   juce::Colour (GC::FAFO_TRACK_BG));
        btn.setColour (juce::TextButton::buttonOnColourId, juce::Colour (GC::TAB_ACTIVE));
        btn.setColour (juce::TextButton::textColourOffId,  juce::Colour (GC::TAB_ACTIVE));
        btn.setColour (juce::TextButton::textColourOnId,   juce::Colour (GC::BG));
        btn.setTooltip ("P=HP/LP Pass filters, X=tilt EQ");
        addAndMakeVisible (btn);
    };
    setupModeXBtn (eqModeXBtnA_);
    setupModeXBtn (eqModeXBtnB_);
    eqModeXBtnA_.onClick = [this]
    {
        const bool on = eqModeXBtnA_.getToggleState();
        if (auto* p = apvts_.getParameter (eqModeXPid_[0]))
            p->setValueNotifyingHost (on ? 1.0f : 0.0f);
        if (linked_)
            if (auto* p = apvts_.getParameter (eqModeXPid_[1]))
                p->setValueNotifyingHost (on ? 1.0f : 0.0f);
    };
    eqModeXBtnB_.onClick = [this]
    {
        const bool on = eqModeXBtnB_.getToggleState();
        if (auto* p = apvts_.getParameter (eqModeXPid_[1]))
            p->setValueNotifyingHost (on ? 1.0f : 0.0f);
    };

    // Listen for external changes (preset load, host automation) on both
    // channels' delta and EQ-mode params.
    apvts_.addParameterListener (deltaPid_[0], this);
    apvts_.addParameterListener (deltaPid_[1], this);
    apvts_.addParameterListener (eqModeXPid_[0], this);
    apvts_.addParameterListener (eqModeXPid_[1], this);
    apvts_.addParameterListener ("msMode", this);

    for (int k = 0; k < NumKnobs; ++k)
    {
        apvts_.addParameterListener (paramIds_[k][0], this);
        apvts_.addParameterListener (paramIds_[k][1], this);
    }

    // The non-obvious gesture (Q) gets a persistent painted chip in the cell;
    // see paintUnifiedFilterCell. No row-level tooltip — juce::Component isn't
    // a SettableTooltipClient and the chip is always visible, not hover-only.

    rebindAttachments();
    setLinked (true);
    syncDeltaButtonsFromParam();
    syncEqModeXButtonFromParam();

    // Pick up M/S mode as it stands right now (e.g. reopening the editor
    // with M/S already on) — unlinks + grays the link button and sets the
    // L/R vs. M/S captions to match. A rebuilt editor can't know the real
    // pre-M/S link state; the setLinked(true) above is only the startup
    // default, so it must not count as "was linked before M/S" — otherwise
    // the first M/S -> L/R switch would engage the link on its own.
    onMsModeChanged (*apvts_.getRawParameterValue ("msMode") > 0.5f);
    if (msMode_)
        preMsLinked_ = false;

    // L/R <-> M/S mode button — same look as the top bar's toggles; drives
    // the processor's msMode parameter. Caption/labels sync in onMsModeChanged.
    {
        const auto controlBg = juce::Colour (GC::BTN_BG);
        msModeBtn_.setColour (juce::TextButton::buttonColourId,   controlBg);
        msModeBtn_.setColour (juce::TextButton::buttonOnColourId, juce::Colour (GC::BTN_ACTIVE));
        msModeBtn_.setColour (juce::TextButton::textColourOffId,  juce::Colour (GC::BTN_TEXT));
        msModeBtn_.setColour (juce::TextButton::textColourOnId,   juce::Colour (GC::ZONE_BG));
        msModeBtn_.setClickingTogglesState (true);
        msModeBtn_.setTooltip ("L/R = normal stereo. M/S = left tab EQs the mid (center), right tab the side (stereo edges).");
        msModeBtn_.setToggleState (*apvts_.getRawParameterValue ("msMode") > 0.5f,
                                   juce::dontSendNotification);
        msModeBtn_.onClick = [this]
        {
            const bool on = msModeBtn_.getToggleState();
            if (auto* p = apvts_.getParameter ("msMode"))
            {
                p->beginChangeGesture();
                p->setValueNotifyingHost (on ? 1.0f : 0.0f);
                p->endChangeGesture();
            }
            // A user mode switch loads that mode's mix default: L/R = 100%
            // (fully EQ'd), M/S = 50% (neutral). Only on a click — preset
            // loads and host automation of the mode leave the mix alone.
            if (auto* m = apvts_.getParameter ("mix"))
            {
                m->beginChangeGesture();
                m->setValueNotifyingHost (on ? 0.5f : 1.0f);
                m->endChangeGesture();
            }
        };
        addAndMakeVisible (msModeBtn_);

        // Mix knob — rotary, centre tick at noon (see WayQLookAndFeel's
        // rotary painter), double-click default follows the mode.
        mixKnob_.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        mixKnob_.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        mixKnob_.setColour (juce::Slider::backgroundColourId, juce::Colour (GC::SLIDER_BG));
        mixKnob_.setColour (juce::Slider::trackColourId,      juce::Colour (GC::SLIDER_FILL));
        mixKnob_.setColour (juce::Slider::thumbColourId,      juce::Colour (GC::SLIDER_NOTCH));
        mixKnob_.setTooltip ("mix — L/R mode: dry against EQ'd, default 100%. M/S mode: mono (left end) to sides (right end), default 50% = neutral. Level stays flat across the travel.");
        addAndMakeVisible (mixKnob_);
        mixAttach_ = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
            apvts_, "mix", mixKnob_);

        auto setupEndLabel = [&] (juce::Label& l, juce::Justification j)
        {
            l.setJustificationType (j);
            l.setColour (juce::Label::textColourId, juce::Colour (GC::LABEL_DIM));
            l.setFont (getAveriaFont (12.0f));
            addAndMakeVisible (l);
        };
        setupEndLabel (mixLeftLabel_,  juce::Justification::centredLeft);
        setupEndLabel (mixRightLabel_, juce::Justification::centredRight);
    }

    yinyangDrawable_ = juce::Drawable::createFromImageData (
        BinaryData::yinyang_svg, (size_t) BinaryData::yinyang_svgSize);

    wayMusicLogo_ = juce::ImageCache::getFromMemory (
        BinaryData::WayMusicLight740x371_png,
        BinaryData::WayMusicLight740x371_pngSize);
}

juce::Rectangle<int> OutFilterRow::cellBounds() const
{
    // Graph cell: FRAME_MARGIN in from the left window edge, running up to
    // the control rail on the right (rail + gap + frame reserved).
    const int cellLeft  = GUIConstants::FRAME_MARGIN;
    const int cellRight = getWidth() - GUIConstants::FRAME_MARGIN
                        - GUIConstants::RAIL_W - GUIConstants::RAIL_GAP;

    return { cellLeft, 0, cellRight - cellLeft, getHeight() };
}

juce::Rectangle<int> OutFilterRow::railBounds() const
{
    // Control rail: right of the graph cell, FRAME_MARGIN from the window's
    // right edge, full row height. Holds every hand control in reading
    // order: delta pair, P/X pair, link (at the graph's centerline), the
    // L/R–M/S button, and the Mix dial with its end labels.
    return { getWidth() - GUIConstants::FRAME_MARGIN - GUIConstants::RAIL_W, 0,
             GUIConstants::RAIL_W, getHeight() };
}

void OutFilterRow::resized()
{
    const float kW = (float) getWidth() / 626.0f;

    // Channel tab buttons (unlinked only): in the left gutter, Ch L centered
    // in the upper half of the graph, Ch R in the lower half — each level
    // with the middle of its channel's home territory.
    {
        auto cb = cellBounds();
        const int tabW = 44;
        const int tabH = 28;
        const int tx   = (cb.getX() - tabW) / 2;

        if (! linked_)
        {
            tabA_.setVisible (true);
            tabB_.setVisible (true);
            tabA_.setBounds (tx, cb.getY() +     cb.getHeight() / 4 - tabH / 2, tabW, tabH);
            tabB_.setBounds (tx, cb.getY() + 3 * cb.getHeight() / 4 - tabH / 2, tabW, tabH);
        }
        else
        {
            tabA_.setVisible (false);
            tabB_.setVisible (false);
        }
    }

    // Control rail — one centered column (issue #9), top to bottom:
    //   Ch L delta, Ch L Pass/Bax, space, Link, Dial (centered on the
    //   graph's flat-EQ line), L/R–M/S button, space, Ch R delta,
    //   Ch R Pass/Bax (anchored to the bottom).
    {
        const auto rail   = railBounds();
        const int gap     = 6;
        const int pad     = 16;                          // rail top/bottom inner padding
        const int sz      = 44;                          // delta / P-X button size
        const int cx      = rail.getCentreX();
        const int bx      = cx - sz / 2;                 // single-column button x

        // Ch L block at the top.
        const int yLDelta = rail.getY() + pad;
        const int yLMode  = yLDelta + sz + gap;
        deltaPolarityBtn_.setBounds (bx, yLDelta, sz, sz);
        eqModeXBtnA_.setBounds      (bx, yLMode,  sz, sz);

        // Dial: centered on the rail's vertical middle — level with the
        // graph's flat-EQ (0 dB) line. End labels directly beneath, then the
        // L/R–M/S mode button.
        const int knobD  = 2 * sz + gap;
        const int labelH = 13;
        const int knobY  = rail.getCentreY() - knobD / 2;
        const int labelY = knobY + knobD;
        mixKnob_.setBounds (cx - knobD / 2, knobY, knobD, knobD);
        mixLeftLabel_ .setBounds (cx - knobD / 2, labelY, knobD / 2,         labelH);
        mixRightLabel_.setBounds (cx,             labelY, knobD - knobD / 2, labelH);

        const int msH = 28;
        msModeBtn_.setBounds (cx - knobD / 2, labelY + labelH + gap, knobD, msH);

        // Link: same width and height as the L/R–M/S button, sitting just
        // above the dial — mirror of the mode button below it — with open
        // space between it and the Ch L block.
        linkBtn_.setBounds (cx - knobD / 2, knobY - gap - msH, knobD, msH);

        // Ch R block anchored to the bottom: delta above Pass/Bax.
        const int yRMode  = rail.getBottom() - pad - sz;
        const int yRDelta = yRMode - gap - sz;
        deltaPolarityBtn_B_.setBounds (bx, yRDelta, sz, sz);
        eqModeXBtnB_.setBounds        (bx, yRMode,  sz, sz);

        deltaPolarityBtn_B_.setVisible (! linked_);
        eqModeXBtnB_.setVisible        (! linked_);
    }

    // The 5 sliders are plumbing only — interceptsMouseClicks is off — so
    // their bounds don't matter for input. Park them all on the cell so the
    // attachment value pipeline keeps working in any debug layout pass.
    auto cb = cellBounds();
    for (int k = 0; k < NumKnobs; ++k)
        knobs_[k].setBounds (cb);
}

// ---------------------------------------------------------------------------
// freq/gain mapping helpers (cell-relative)
// ---------------------------------------------------------------------------
float OutFilterRow::freqToX (float hz, juce::Rectangle<int> cell) const
{
    const float lo = std::log10 (OutputFilter::FREQ_MIN);
    const float hi = std::log10 (OutputFilter::FREQ_MAX);
    const float t  = (std::log10 (juce::jlimit (OutputFilter::FREQ_MIN,
                                                OutputFilter::FREQ_MAX, hz)) - lo) / (hi - lo);
    const float xL = (float) cell.getX()      + kFreqEdgeInsetPx;
    const float xR = (float) cell.getRight()  - kFreqEdgeInsetPx;
    return xL + t * (xR - xL);
}

float OutFilterRow::xToFreq (int x, juce::Rectangle<int> cell) const
{
    const float lo = std::log10 (OutputFilter::FREQ_MIN);
    const float hi = std::log10 (OutputFilter::FREQ_MAX);
    const float xL = (float) cell.getX()     + kFreqEdgeInsetPx;
    const float xR = (float) cell.getRight() - kFreqEdgeInsetPx;
    const float t  = juce::jlimit (0.0f, 1.0f, ((float) x - xL) / (xR - xL));
    return std::pow (10.0f, lo + t * (hi - lo));
}

float OutFilterRow::xToFreqExtrapolated (int x, juce::Rectangle<int> cell) const
{
    // Response-curve drawing only. Same log mapping as xToFreq but WITHOUT the
    // 0..1 clamp: the pixels inside the handle-protecting edge insets evaluate
    // a little beyond 20 Hz / 20 kHz so the drawn roll-offs finish their
    // trajectory at the cell border instead of flattening. High end capped
    // below Nyquist of the display-math sample rate (48 kHz) where the biquad
    // magnitude formula degenerates.
    const float lo = std::log10 (OutputFilter::FREQ_MIN);
    const float hi = std::log10 (OutputFilter::FREQ_MAX);
    const float xL = (float) cell.getX()     + kFreqEdgeInsetPx;
    const float xR = (float) cell.getRight() - kFreqEdgeInsetPx;
    const float t  = ((float) x - xL) / (xR - xL);   // unclamped
    const float f  = std::pow (10.0f, lo + t * (hi - lo));
    return juce::jlimit (5.0f, 23500.0f, f);
}

float OutFilterRow::gainToY (float db, juce::Rectangle<int> cell) const
{
    const float cy   = (float) cell.getCentreY();
    const float half = (float) cell.getHeight() * 0.5f;
    return cy - (db / kDisplayDbRange) * half;
}

float OutFilterRow::yToGain (int y, juce::Rectangle<int> cell) const
{
    const float cy   = (float) cell.getCentreY();
    const float half = (float) cell.getHeight() * 0.5f;
    return -((float) y - cy) / half * kDisplayDbRange;
}

float OutFilterRow::clampInside (float v, float lo, float hi)
{
    return std::max (lo, std::min (v, hi));
}

// ---------------------------------------------------------------------------
// paint
// ---------------------------------------------------------------------------
void OutFilterRow::paint (juce::Graphics& g)
{
    const float kW = (float) getWidth() / 626.0f;

    const int workareaX = (int)(GUIConstants::WORKAREA_X * kW);
    const int workareaW = (int)(GUIConstants::WORKAREA_W * kW);
    auto wa = juce::Rectangle<int> (workareaX, 0, workareaW, getHeight()).toFloat();

    // --- Tab fills (only when unlinked).
    // GUI WIP: tabs hidden in unlinked mode; A/B logic still intact, view matches linked.
    if (false && ! linked_)
    {
        const int tabW  = (int)(kTabWidth * kW);
        const int halfH = getHeight() / 2;

        auto tabARect = juce::Rectangle<int> (workareaX, 0, tabW, halfH).toFloat();
        auto tabBRect = juce::Rectangle<int> (workareaX, halfH, tabW, getHeight() - halfH).toFloat();

        if (activeChan_ == 0)
        {
            g.setColour (juce::Colour (GC::FRAC_SELECT));
            g.fillRect (tabARect);
            g.setColour (juce::Colour (GC::FRAC_BG));
            g.fillRect (tabBRect);
        }
        else
        {
            g.setColour (juce::Colour (GC::FRAC_BG));
            g.fillRect (tabARect);
            g.setColour (juce::Colour (GC::FRAC_SELECT));
            g.fillRect (tabBRect);
        }

        // Horizontal divider between A and B.
        g.setColour (juce::Colour (GC::FAFO_TEXT));
        g.fillRect ((float)workareaX, (float)halfH - 0.5f, (float)tabW, 1.0f);

        // Vertical divider between tab column and unified cell.
        g.fillRect ((float)(workareaX + tabW) - 0.5f, wa.getY(), 1.0f, wa.getHeight());

        // Tab letters.
        g.setFont (getAveriaFont (22.0f));
        for (int t = 0; t < 2; ++t)
        {
            auto& r = (t == 0) ? tabARect : tabBRect;
            const juce::String s = channelModeLetter (msMode_, t);
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.drawText (s, r.translated (1.0f, 1.0f).toNearestInt(),
                        juce::Justification::centred, false);
            g.setColour (juce::Colour (GC::FRAC_TEXT));
            g.drawText (s, r.toNearestInt(), juce::Justification::centred, false);
        }
    }

    // --- Control rail panel: filled zone with a faint border, same visual
    //     family as the graph area, so the controls sit in a designed panel
    //     rather than floating on the window background.
    {
        const auto rail = railBounds().toFloat();
        g.setColour (juce::Colour (GC::ZONE_BG));
        g.fillRoundedRectangle (rail, 6.0f);
        g.setColour (juce::Colour (GC::BTN_BORDER).withAlpha (0.6f));
        g.drawRoundedRectangle (rail.reduced (0.5f), 6.0f, 1.0f);
    }

    // --- Unified filter cell.
    paintUnifiedFilterCell (g, cellBounds());

    // Channel identity is shown by the gutter tab buttons (tabA_/tabB_,
    // positioned in resized()) — no painted labels inside the cell.

    // --- Active outline (only when unlinked): single closed path in FAFO_TEXT gold.
    // GUI WIP: outline hidden in unlinked mode (matches linked view).
    if (false && ! linked_)
    {
        const float tabW = (float)(int)(kTabWidth * kW);
        const float r    = 3.0f;

        juce::Path outline;

        if (activeChan_ == 0)
        {
            outline.startNewSubPath (wa.getX() + r,    wa.getY());
            outline.lineTo          (wa.getRight(),    wa.getY());
            outline.lineTo          (wa.getRight(),    wa.getBottom());
            outline.lineTo          (wa.getX() + tabW, wa.getBottom());
            outline.lineTo          (wa.getX() + tabW, wa.getY() + wa.getHeight() * 0.5f);
            outline.lineTo          (wa.getX() + r,    wa.getY() + wa.getHeight() * 0.5f);
            outline.quadraticTo     (wa.getX(), wa.getY() + wa.getHeight() * 0.5f,
                                     wa.getX(), wa.getY() + wa.getHeight() * 0.5f - r);
            outline.lineTo          (wa.getX(), wa.getY() + r);
            outline.quadraticTo     (wa.getX(), wa.getY(),
                                     wa.getX() + r, wa.getY());
        }
        else
        {
            outline.startNewSubPath (wa.getX() + r,    wa.getBottom());
            outline.lineTo          (wa.getRight(),    wa.getBottom());
            outline.lineTo          (wa.getRight(),    wa.getY());
            outline.lineTo          (wa.getX() + tabW, wa.getY());
            outline.lineTo          (wa.getX() + tabW, wa.getY() + wa.getHeight() * 0.5f);
            outline.lineTo          (wa.getX() + r,    wa.getY() + wa.getHeight() * 0.5f);
            outline.quadraticTo     (wa.getX(), wa.getY() + wa.getHeight() * 0.5f,
                                     wa.getX(), wa.getY() + wa.getHeight() * 0.5f + r);
            outline.lineTo          (wa.getX(), wa.getBottom() - r);
            outline.quadraticTo     (wa.getX(), wa.getBottom(),
                                     wa.getX() + r, wa.getBottom());
        }

        outline.closeSubPath();
        g.setColour (juce::Colour (GC::FAFO_TEXT));
        g.strokePath (outline, juce::PathStrokeType (1.0f));
    }
}

// ---------------------------------------------------------------------------
// Unified-cell painter
// ---------------------------------------------------------------------------
void OutFilterRow::paintUnifiedFilterCell (juce::Graphics& g, juce::Rectangle<int> r)
{
    if (r.isEmpty()) return;

    // Inner strip: where the freq range 20 Hz..20 kHz actually maps. Outside
    // this (the kFreqEdgeInsetPx margins on each side) we paint nothing, so
    // the parent panel background shows through — same visual idiom as the
    // standard slider rows where the thumb-travel range insets from the row.
    const juce::Rectangle<int>   inner   = r.reduced ((int) kFreqEdgeInsetPx, 0);
    const juce::Rectangle<float> innerF  = inner.toFloat();
    auto rf = r.toFloat();
    const float cy = innerF.getCentreY();

    const int inactiveChan = 1 - activeChan_;
    const bool modeX   = *apvts_.getRawParameterValue (eqModeXPid_[activeChan_]) > 0.5f;

    const float hpHz   = *apvts_.getRawParameterValue (paramIds_[KHP]        [activeChan_]);
    const float hpQ    = *apvts_.getRawParameterValue (paramIds_[KHpQ]       [activeChan_]);
    const float lpHz   = *apvts_.getRawParameterValue (paramIds_[KLP]        [activeChan_]);
    const float lpQ    = *apvts_.getRawParameterValue (paramIds_[KLpQ]       [activeChan_]);
    const float bellF  = *apvts_.getRawParameterValue (paramIds_[KMidF]      [activeChan_]);
    const float bellG  = *apvts_.getRawParameterValue (paramIds_[KMidG]      [activeChan_]);
    const float bellQ  = *apvts_.getRawParameterValue (paramIds_[KMidQ]      [activeChan_]);
    const float bsTF   = *apvts_.getRawParameterValue (paramIds_[KBassTiltF] [activeChan_]);
    const float bsTG   = *apvts_.getRawParameterValue (paramIds_[KBassTiltG] [activeChan_]);
    const float trTF   = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF] [activeChan_]);
    const float trTG   = *apvts_.getRawParameterValue (paramIds_[KTrebTiltG] [activeChan_]);

    const float hpHzInactive  = *apvts_.getRawParameterValue (paramIds_[KHP]        [inactiveChan]);
    const float hpQInactive   = *apvts_.getRawParameterValue (paramIds_[KHpQ]       [inactiveChan]);
    const float lpHzInactive  = *apvts_.getRawParameterValue (paramIds_[KLP]        [inactiveChan]);
    const float lpQInactive   = *apvts_.getRawParameterValue (paramIds_[KLpQ]       [inactiveChan]);
    const float bellFInactive = *apvts_.getRawParameterValue (paramIds_[KMidF]      [inactiveChan]);
    const float bellGInactive = *apvts_.getRawParameterValue (paramIds_[KMidG]      [inactiveChan]);
    const float bellQInactive = *apvts_.getRawParameterValue (paramIds_[KMidQ]      [inactiveChan]);
    const bool  modeXInactive = *apvts_.getRawParameterValue (eqModeXPid_[inactiveChan]) > 0.5f;
    const float bsTFInactive  = *apvts_.getRawParameterValue (paramIds_[KBassTiltF] [inactiveChan]);
    const float bsTGInactive  = *apvts_.getRawParameterValue (paramIds_[KBassTiltG] [inactiveChan]);
    const float trTFInactive  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF] [inactiveChan]);
    const float trTGInactive  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltG] [inactiveChan]);

    // Channel colors: Chan A = teal, Chan B = gold
    const juce::Colour chanAColour = juce::Colour (GC::TITLE_RHYTHM);
    const juce::Colour chanBColour = juce::Colour (GC::TITLE_ECHO);
    const juce::Colour activeColour   = (activeChan_ == 0) ? chanAColour : chanBColour;
    const juce::Colour inactiveColour = ((activeChan_ == 0) ? chanBColour : chanAColour).withAlpha (0.65f);

    // Stroke widths: active channel 2× thicker
    constexpr float activeStroke   = 3.0f;
    constexpr float inactiveStroke = 1.5f;

    // Background at 60% opacity — parent panel shows through at 40%.
    g.setColour (juce::Colour (GC::FRAC_BG).withAlpha (0.60f));
    g.fillRect (innerF);

    // Passband shading: mode P only — shade OUTSIDE the active band so the
    // active range stays clear and each dot associates with its filter's range.
    if (! modeX)
    {
        const float xHp = freqToX (hpHz, r);
        const float xLp = freqToX (lpHz, r);
        g.setColour (juce::Colour (GC::FRAC_SELECT));
        // Left region (below HP cutoff)
        g.fillRect (innerF.getX(), innerF.getY(), xHp - innerF.getX(), innerF.getHeight());
        // Right region (above LP cutoff)
        g.fillRect (xLp, innerF.getY(), innerF.getRight() - xLp, innerF.getHeight());
    }

    // Faint 0 dB centerline — clipped to the inner strip.
    g.setColour (juce::Colour (GC::FAFO_TEXT).withAlpha (0.18f));
    g.fillRect (innerF.getX(), cy - 0.5f, innerF.getWidth(), 1.0f);

    // --- Branding watermarks — drawn after the background/shading, before the
    //     curves and handles, so they sit behind everything interactive.
    if (showBranding_)
    {
        // "WayQ" wordmark, centred in the bottom-left quadrant. Same model as
        // RhythmEcho's title: Amarna face, split colours ("Way" teal / "Q"
        // gold), half-transparent.
        const auto quadTL = juce::Rectangle<float> (innerF.getX(), cy,
                                                    innerF.getWidth() * 0.5f,
                                                    innerF.getHeight() * 0.5f);
        float fontH = quadTL.getHeight() * 0.55f;
        auto wmFont = getAmarnaFont (fontH);
        juce::GlyphArrangement ga;
        ga.addLineOfText (wmFont, "WayQ", 0.0f, 0.0f);
        float fullW = ga.getBoundingBox (0, ga.getNumGlyphs(), false).getWidth();
        const float maxW = quadTL.getWidth() * 0.7f;
        if (fullW > maxW)
        {
            fontH *= maxW / fullW;
            wmFont = getAmarnaFont (fontH);
            ga.clear();
            ga.addLineOfText (wmFont, "WayQ", 0.0f, 0.0f);
            fullW = ga.getBoundingBox (0, ga.getNumGlyphs(), false).getWidth();
        }
        ga.clear();
        ga.addLineOfText (wmFont, "WayQ",
                          quadTL.getCentreX() - fullW * 0.5f,
                          quadTL.getCentreY() + fontH * 0.35f);

        juce::GlyphArrangement gaWay, gaQ;
        for (int i = 0; i < ga.getNumGlyphs(); ++i)
            (i < 3 ? gaWay : gaQ).addGlyph (ga.getGlyph (i));

        g.setColour (juce::Colour (GC::TITLE_RHYTHM).withAlpha (kWordmarkAlpha));
        gaWay.draw (g);
        g.setColour (juce::Colour (GC::TITLE_ECHO).withAlpha (kWordmarkAlpha));
        gaQ.draw (g);

        // Way Music logo, centred in the top-right quadrant.
        if (wayMusicLogo_.isValid())
        {
            const auto quadBR = juce::Rectangle<float> (innerF.getCentreX(), innerF.getY(),
                                                        innerF.getWidth() * 0.5f,
                                                        innerF.getHeight() * 0.5f)
                                    .reduced (innerF.getWidth()  * 0.04f,
                                              innerF.getHeight() * 0.06f);
            g.setOpacity (kLogoAlpha);
            g.drawImage (wayMusicLogo_, quadBR, juce::RectanglePlacement::centred);
            g.setOpacity (1.0f);
        }
    }

    // --- Live signal spectra — same layer as the watermarks: over the
    //     shading, behind the curves and handles. Frequency axis shares the
    //     graph's 20 Hz..20 kHz log mapping; the vertical axis is the
    //     spectrum's own quiet-to-loud range across the full cell height.
    if (showInSpec_ && inTap_ != nullptr)
        paintSpectrum (g, innerF, r, *inTap_,  juce::Colour (kSpecInColour));
    if (showOutSpec_ && outTap_ != nullptr)
        paintSpectrum (g, innerF, r, *outTap_, juce::Colour (kSpecOutColour));

    // --- Inactive channel ---
    if (modeXInactive)
    {
        paintModeXResponseCurve (g, innerF, bsTFInactive, bsTGInactive,
                                 bellFInactive, bellGInactive, bellQInactive,
                                 trTFInactive, trTGInactive,
                                 inactiveColour, inactiveStroke);
        paintTiltDot (g, freqToX (bsTFInactive, r), gainToY (bsTGInactive, r), false);
        paintTiltDot (g, freqToX (trTFInactive, r), gainToY (trTGInactive, r), false);
    }
    else
    {
        paintResponseCurve (g, innerF, hpHzInactive, lpHzInactive, bellFInactive, bellGInactive, bellQInactive,
                            hpQInactive, lpQInactive,
                            inactiveColour, inactiveStroke);
        const float hpXI   = freqToX (hpHzInactive, r);
        const float lpXI   = freqToX (lpHzInactive, r);
        const float hpDotI = hpLpQToY (hpQInactive, r);
        const float lpDotI = hpLpQToY (lpQInactive, r);
        paintCutoffHandle (g, hpXI, innerF.getY(), innerF.getBottom(), false, hpDotI);
        paintCutoffHandle (g, lpXI, innerF.getY(), innerF.getBottom(), false, lpDotI);
    }
    {
        const float xFI = freqToX (bellFInactive, r);
        float bArmMinI, bArmMaxI;
        bellArmLimits (xFI, r, bArmMinI, bArmMaxI);
        const float bArmI = qToArmPx (bellQInactive, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX, bArmMinI, bArmMaxI);
        paintQBracket (g, xFI, gainToY (bellGInactive, r), bArmI, +1, false);
        paintQBracket (g, xFI, gainToY (bellGInactive, r), bArmI, -1, false);
    }

    // --- Active channel: bell halo (shared between modes) ---
    {
        const float xF      = freqToX (bellF, r);
        const float qNorm   = juce::jlimit (0.0f, 1.0f,
                                            (std::log10 (bellQ) - std::log10 (OutputFilter::MID_Q_MIN))
                                          / (std::log10 (OutputFilter::MID_Q_MAX) - std::log10 (OutputFilter::MID_Q_MIN)));
        const float haloHalfW = (1.0f - qNorm) * 0.45f * innerF.getWidth() + 4.0f;

        juce::ColourGradient grad (
            juce::Colour (GC::FREQ_BRIGHT).withAlpha (0.0f),  xF - haloHalfW, cy,
            juce::Colour (GC::FREQ_BRIGHT).withAlpha (0.0f),  xF + haloHalfW, cy,
            false);
        grad.addColour (0.5, juce::Colour (GC::FREQ_BRIGHT).withAlpha (0.55f));
        g.setGradientFill (grad);
        g.fillRect (juce::Rectangle<float> (xF - haloHalfW, innerF.getY(),
                                            2.0f * haloHalfW, innerF.getHeight())
                    .getIntersection (innerF));

        g.setColour (juce::Colour (GC::FAFO_TEXT).withAlpha (0.65f));
        g.fillRect (xF - 0.5f, innerF.getY(), 1.0f, innerF.getHeight());
    }

    // --- Active channel: response curve, handles/dots ---
    if (modeX)
    {
        paintModeXResponseCurve (g, innerF, bsTF, bsTG, bellF, bellG, bellQ, trTF, trTG,
                                 activeColour, activeStroke);
        paintYinyangHandle (g, "yin",  freqToX (bsTF, r), gainToY (bsTG, r));   // bass = gold yin
        paintYinyangHandle (g, "yang", freqToX (trTF, r), gainToY (trTG, r));   // treble = cream yang
    }
    else
    {
        paintResponseCurve (g, innerF, hpHz, lpHz, bellF, bellG, bellQ,
                            hpQ, lpQ,
                            activeColour, activeStroke);
        const float hpDotY = hpLpQToY (hpQ, r);
        const float lpDotY = hpLpQToY (lpQ, r);
        paintCutoffHandle (g, freqToX (hpHz, r), innerF.getY(), innerF.getBottom(), true, hpDotY);
        paintCutoffHandle (g, freqToX (lpHz, r), innerF.getY(), innerF.getBottom(), true, lpDotY);
    }

    // Bell-peak dot and Q bracket (both modes)
    paintBellPeakDot (g, freqToX (bellF, r), gainToY (bellG, r));

    {
        const float xFActive = freqToX (bellF, r);
        float bellArmMin, bellArmMax;
        bellArmLimits (xFActive, r, bellArmMin, bellArmMax);
        const float bellArm = qToArmPx (bellQ, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX, bellArmMin, bellArmMax);
        paintQBracket (g, xFActive, gainToY (bellG, r), bellArm, +1, true);
        paintQBracket (g, xFActive, gainToY (bellG, r), bellArm, -1, true);
    }

    // Decade markers along the bottom.
    {
        const float labelHeight = (float) GF::SUB_LABEL_SIZE;
        g.setColour (juce::Colour (GC::FRAC_TEXT).withAlpha (0.65f));
        g.setFont (getAveriaFont (labelHeight));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            const float fx = freqToX (f, r);
            g.fillRect (fx, innerF.getBottom() - 5.0f, 1.0f, 5.0f);
            const juce::String s = (f >= 1000.0f) ? juce::String ((int)(f / 1000.0f)) + "k"
                                                  : juce::String ((int) f);
            g.drawText (s, juce::Rectangle<float> (fx + 3.0f, innerF.getBottom() - 25.0f, 48.0f, 20.0f).toNearestInt(),
                        juce::Justification::left, false);
        }
    }

    // Gain ticks (-12 / -6 / +6 / +12) — tucked against the inner strip's right edge.
    {
        const float labelHeight = (float) GF::SUB_LABEL_SIZE;
        g.setColour (juce::Colour (GC::LABEL).withAlpha (0.65f));
        g.setFont (getAveriaFont (labelHeight));
        for (int db : { -12, -6, 6, 12 })
        {
            const float py = gainToY ((float) db, r);
            const juce::String s = (db > 0 ? juce::String ("+") : juce::String()) + juce::String (db);
            g.drawText (s, juce::Rectangle<float> (innerF.getRight() - 44.0f, py - 9.0f, 40.0f, 18.0f).toNearestInt(),
                        juce::Justification::right, false);
        }
    }

    juce::ignoreUnused (rf);

    // (Q-gesture hint chip removed — tooltips on the dots now carry the
    // discoverability cost; persistent chip was visual noise.)

    // Hover readout — drawn last so it sits on top of everything else.
    if (hoverReadoutVisible_)
        paintHoverReadout (g, r);
}

float OutFilterRow::applyTiltSoftKnee (float rawGain)
{
    constexpr float kLinearLimit = 9.0f;
    constexpr float kHardLimit   = 12.0f;
    constexpr float kKneeWidth   = kHardLimit - kLinearLimit;  // 3 dB
    const float sign = (rawGain >= 0.0f) ? 1.0f : -1.0f;
    const float abs  = std::abs (rawGain);
    if (abs <= kLinearLimit)
        return rawGain;
    const float over = abs - kLinearLimit;
    return sign * (kLinearLimit + kKneeWidth * (1.0f - std::exp (-over / kKneeWidth)));
}

void OutFilterRow::paintTiltDot (juce::Graphics& g, float x, float y, bool isActive)
{
    const float r    = isActive ? (float) kHandleDotR : (float) kHandleDotR * 0.75f;
    const float alpha = isActive ? 1.0f : 0.6f;
    g.setColour (juce::Colour (GC::FAFO_TEXT).withAlpha (alpha));
    g.fillEllipse (x - r, y - r, r * 2.0f, r * 2.0f);
    // Horizontal line through centre to distinguish from bell dot
    g.setColour (juce::Colour (GC::FRAC_BG).withAlpha (alpha));
    g.fillRect (x - r + 1.5f, y - 1.0f, r * 2.0f - 3.0f, 2.0f);
}

void OutFilterRow::paintYinyangHandle (juce::Graphics& g, const char* childId, float x, float y)
{
    if (yinyangDrawable_ == nullptr)
        return;

    // Scale: SVG outer radius 95 → kYinyangDispR screen pixels. Mirrors
    // RhythmEcho's split (yin/yang children) and colour mapping; the yang
    // half's 180° rotation is baked into the SVG. Anchored on wayq's combined
    // freq+gain tilt dot rather than RhythmEcho's top-edge freq-only placement.
    const float scale = kYinyangDispR / 95.0f;

    // Maps the SVG centre (100,100) to the screen anchor (x, y).
    const auto transform = juce::AffineTransform::scale (scale)
                                                  .translated (x - 100.0f * scale,
                                                               y - 100.0f * scale);

    if (auto* half = dynamic_cast<juce::Drawable*> (yinyangDrawable_->findChildWithID (childId)))
        half->draw (g, 1.0f, transform);
}

void OutFilterRow::paintBellPeakDot (juce::Graphics& g, float x, float y)
{
    g.setColour (juce::Colour (GC::FAFO_TEXT));
    g.fillEllipse (x - kHandleDotR, y - kHandleDotR,
                   kHandleDotR * 2.0f, kHandleDotR * 2.0f);
    g.setColour (juce::Colour (GC::FRAC_BG));
    g.drawEllipse (x - (kHandleDotR - 1.5f), y - (kHandleDotR - 1.5f),
                   (kHandleDotR - 1.5f) * 2.0f, (kHandleDotR - 1.5f) * 2.0f, 1.5f);
}

void OutFilterRow::paintCutoffHandle (juce::Graphics& g, float x, float y0, float y1, bool isActive, float dotY)
{
    const float lineWidth  = isActive ? 2.0f : 1.0f;
    const float handleDotR = isActive ? kHandleDotR : (kHandleDotR * 0.75f);

    g.setColour (juce::Colour (GC::FAFO_TEXT).withAlpha (isActive ? 1.0f : 0.6f));
    g.fillRect (x - lineWidth * 0.5f, y0, lineWidth, y1 - y0);

    g.fillEllipse (x - handleDotR, dotY - handleDotR,
                   handleDotR * 2.0f, handleDotR * 2.0f);
    g.setColour (juce::Colour (GC::FRAC_BG));
    g.drawEllipse (x - (handleDotR - 1.5f), dotY - (handleDotR - 1.5f),
                   (handleDotR - 1.5f) * 2.0f, (handleDotR - 1.5f) * 2.0f, 1.5f);
}

void OutFilterRow::paintQBracket (juce::Graphics& g, float anchorX, float anchorY,
                                  float armPx, int direction, bool isActive)
{
    const float tipX  = anchorX + (float)direction * armPx;
    const float alpha = isActive ? 0.75f : 0.35f;
    const float lw    = isActive ? 5.0f : 3.0f;

    g.setColour (juce::Colour (GC::FAFO_TEXT).withAlpha (alpha));

    const float armX0 = (direction > 0) ? anchorX : tipX;
    const float armX1 = (direction > 0) ? tipX    : anchorX;
    g.fillRect (armX0, anchorY - lw * 0.5f, armX1 - armX0, lw);

    // Tip handle — the sole Q grab point — drawn twice the arm thickness.
    const float tipW = lw * 2.0f;
    g.fillRect (tipX - tipW * 0.5f, anchorY - kBracketCapH * 0.5f, tipW, kBracketCapH);
}

// Total dB at frequency f, given current HP / LP / bell. Mirrors the audio
// chain enough for the GUI: 2-pole HP and LP rolloff (-12 dB/oct) and an
// RBJ peakingEQ for the bell. Sample rate fixed at the JUCE preferred 48 kHz
// for display purposes — visualization is independent of host SR.
// Evaluate a biquad's magnitude in dB at frequency f given coefficients.
static float biquadMagDb (float f, float fs,
                          float b0, float b1, float b2,
                          float a0, float a1, float a2)
{
    const float w  = juce::MathConstants<float>::twoPi * f / fs;
    const float cw = std::cos (w),    sw = std::sin (w);
    const float c2 = std::cos (2.0f * w), s2 = std::sin (2.0f * w);

    const float numRe = b0 + b1 * cw + b2 * c2;
    const float numIm = -(b1 * sw + b2 * s2);
    const float denRe = a0 + a1 * cw + a2 * c2;
    const float denIm = -(a1 * sw + a2 * s2);

    const float numMag2 = numRe * numRe + numIm * numIm;
    const float denMag2 = denRe * denRe + denIm * denIm;
    return 10.0f * std::log10 (std::max (numMag2 / std::max (denMag2, 1.0e-20f), 1.0e-20f));
}

static float totalDb (float f, float hpHz, float lpHz,
                      float bellF, float bellG, float bellQ,
                      float hpQ = 0.707f, float lpQ = 0.707f)
{
    constexpr float fs = 48000.0f;

    // Bell: RBJ peakingEQ magnitude in dB.
    const float A     = std::pow (10.0f, bellG / 40.0f);
    const float w0    = juce::MathConstants<float>::twoPi * bellF / fs;
    const float cosw0 = std::cos (w0);
    const float sinw0 = std::sin (w0);
    const float alpha = sinw0 / (2.0f * bellQ);

    const float bellB0 = 1.0f + alpha * A;
    const float bellB1 = -2.0f * cosw0;
    const float bellB2 = 1.0f - alpha * A;
    const float bellA0 = 1.0f + alpha / A;
    const float bellA1 = -2.0f * cosw0;
    const float bellA2 = 1.0f - alpha / A;

    float db = biquadMagDb (f, fs, bellB0, bellB1, bellB2, bellA0, bellA1, bellA2);

    // HP biquad magnitude using bilinear-transformed 2-pole HP with Q.
    {
        const float K    = std::tan (juce::MathConstants<float>::pi * hpHz / fs);
        const float Ksq  = K * K;
        const float qInv = 1.0f / hpQ;
        const float den  = 1.0f + qInv * K + Ksq;
        const float hb0  =  1.0f / den;
        const float hb1  = -2.0f / den;
        const float hb2  =  1.0f / den;
        const float ha1  =  2.0f * (Ksq - 1.0f) / den;
        const float ha2  =  (1.0f - qInv * K + Ksq) / den;
        db += biquadMagDb (f, fs, hb0, hb1, hb2, 1.0f, ha1, ha2);
    }

    // LP biquad magnitude using bilinear-transformed 2-pole LP with Q.
    {
        const float K    = std::tan (juce::MathConstants<float>::pi * lpHz / fs);
        const float Ksq  = K * K;
        const float qInv = 1.0f / lpQ;
        const float den  = 1.0f + qInv * K + Ksq;
        const float lb0  =  Ksq / den;
        const float lb1  =  2.0f * Ksq / den;
        const float lb2  =  Ksq / den;
        const float la1  =  2.0f * (Ksq - 1.0f) / den;
        const float la2  =  (1.0f - qInv * K + Ksq) / den;
        db += biquadMagDb (f, fs, lb0, lb1, lb2, 1.0f, la1, la2);
    }

    return db;
}

void OutFilterRow::paintResponseCurve (juce::Graphics& g, juce::Rectangle<float> rf,
                                       float hp, float lp, float bellF, float bellG, float bellQ,
                                       float hpQ, float lpQ,
                                       juce::Colour curveColour, float strokeWidth)
{
    juce::Path curve;
    bool started = false;

    const auto rInt = rf.toNearestInt();
    const int xL = rInt.getX();
    const int xR = rInt.getRight();
    for (int px = xL; px <= xR; ++px)
    {
        // Extrapolated mapping: the edge-inset pixels evaluate a little beyond
        // 20 Hz / 20 kHz instead of pinning to them, so the roll-offs finish
        // their trajectory at the cell border instead of going flat. Capped
        // below Nyquist where the response math degenerates.
        const float f  = xToFreqExtrapolated (px, rInt);
        const float db = totalDb (f, hp, lp, bellF, bellG, bellQ, hpQ, lpQ);
        // True (unclamped-to-cell) Y — out-of-range points leave the cell at
        // their real slope; the clip below keeps the stroke inside.
        const float py = gainToY (juce::jlimit (-kCurveDbCap, kCurveDbCap, db), rInt);
        if (! started) { curve.startNewSubPath ((float) px, py); started = true; }
        else            curve.lineTo            ((float) px, py);
    }

    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (rInt);
    g.setColour (curveColour);
    g.strokePath (curve, juce::PathStrokeType (strokeWidth));
}

// Magnitude response (dB) for the tilt biquad — matches OutTiltBiquad::setCoefficients.
// RBJ low-shelf with A = 10^(G/20), b's divided by A → 0 dB at pivot, ±G at DC/Nyquist.
static float tiltMagDb (float f, float pivotHz, float gainDb, float fs = 48000.0f)
{
    if (std::abs (gainDb) < 0.01f) return 0.0f;
    const float A      = std::pow (10.0f, gainDb / 20.0f);   // /20 to match DSP
    const float sqrtA  = std::sqrt (A);
    const float w0     = juce::MathConstants<float>::twoPi * pivotHz / fs;
    const float cosw0  = std::cos (w0);
    const float sinw0  = std::sin (w0);
    const float alpha  = sinw0 * 0.70710678118f;  // S=1

    const float a0raw  = (A+1.0f) + (A-1.0f)*cosw0 + 2.0f*sqrtA*alpha;
    // Low-shelf b's divided by A
    const float hb0    = ((A+1.0f) - (A-1.0f)*cosw0 + 2.0f*sqrtA*alpha) / a0raw;
    const float hb1    = 2.0f * ((A-1.0f) - (A+1.0f)*cosw0) / a0raw;
    const float hb2    = ((A+1.0f) - (A-1.0f)*cosw0 - 2.0f*sqrtA*alpha) / a0raw;
    const float ha1    = -2.0f * ((A-1.0f) + (A+1.0f)*cosw0) / a0raw;
    const float ha2    = ((A+1.0f) + (A-1.0f)*cosw0 - 2.0f*sqrtA*alpha) / a0raw;
    return biquadMagDb (f, fs, hb0, hb1, hb2, 1.0f, ha1, ha2);
}

static float totalDbModeX (float f,
                            float bassTiltF, float bassTiltG,
                            float bellF, float bellG, float bellQ,
                            float trebTiltF, float trebTiltG)
{
    return tiltMagDb (f, bassTiltF, bassTiltG)
         + totalDb (f, 20.0f, 20000.0f, bellF, bellG, bellQ)  // HP/LP at extremes = transparent
         + tiltMagDb (f, trebTiltF, -trebTiltG);              // negate: treble tilt mirrors bass (matches DSP)
}

void OutFilterRow::paintModeXResponseCurve (juce::Graphics& g, juce::Rectangle<float> rf,
                                            float bassTiltF, float bassTiltG,
                                            float bellF, float bellG, float bellQ,
                                            float trebTiltF, float trebTiltG,
                                            juce::Colour curveColour, float strokeWidth)
{
    juce::Path curve;
    bool started = false;
    const auto rInt = rf.toNearestInt();
    for (int px = rInt.getX(); px <= rInt.getRight(); ++px)
    {
        const float f  = xToFreqExtrapolated (px, rInt);
        const float db = totalDbModeX (f, bassTiltF, bassTiltG, bellF, bellG, bellQ, trebTiltF, trebTiltG);
        const float py = gainToY (juce::jlimit (-kCurveDbCap, kCurveDbCap, db), rInt);
        if (! started) { curve.startNewSubPath ((float) px, py); started = true; }
        else            curve.lineTo            ((float) px, py);
    }
    juce::Graphics::ScopedSaveState save (g);
    g.reduceClipRegion (rInt);
    g.setColour (curveColour);
    g.strokePath (curve, juce::PathStrokeType (strokeWidth));
}

// ---------------------------------------------------------------------------
// Hit testing
// ---------------------------------------------------------------------------
OutFilterRow::DragMode OutFilterRow::hitZone (juce::Point<int> p, juce::Rectangle<int> cell,
                                              float hpHz, float lpHz,
                                              float bellF, float bellG, float bellQ,
                                              float hpQ, float lpQ) const
{
    if (! cell.contains (p)) return DragMode::None;

    const int   xHp     = (int) freqToX (hpHz, cell);
    const int   xLp     = (int) freqToX (lpHz, cell);
    const int   hpDotY  = (int) hpLpQToY (hpQ, cell);
    const int   lpDotY  = (int) hpLpQToY (lpQ, cell);
    const int   handleR = kHandleHitPx + kHandleDotR;
    const int   handleR2 = handleR * handleR;
    const int   dHpX = p.x - xHp, dHpY = p.y - hpDotY;
    const int   dLpX = p.x - xLp, dLpY = p.y - lpDotY;
    const int   distHp2 = dHpX * dHpX + dHpY * dHpY;
    const int   distLp2 = dLpX * dLpX + dLpY * dLpY;

    if (distHp2 <= handleR2 && distHp2 <= distLp2) return DragMode::HpHandle;
    if (distLp2 <= handleR2)                       return DragMode::LpHandle;

    {
        const int   xF_i    = (int) freqToX (bellF, cell);
        const int   yG_i    = (int) gainToY (bellG, cell);
        const int   dBellX  = p.x - xF_i, dBellY = p.y - yG_i;
        const int   bellDotR = kHandleDotR + 2;
        if (dBellX * dBellX + dBellY * dBellY <= bellDotR * bellDotR)
            return DragMode::BellPosition;

        const float xF      = (float) xF_i;
        const float yG      = (float) yG_i;
        float bArmMin, bArmMax;
        bellArmLimits (xF, cell, bArmMin, bArmMax);
        const float bellArm = qToArmPx (bellQ, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX, bArmMin, bArmMax);
        // Only the two vertical tip handles grab; the bar between is inert.
        if (std::abs ((float)p.y - yG) <= kBracketHitH)
        {
            if (std::abs ((float) p.x - (xF + bellArm)) <= kBracketTipSlopPx ||
                std::abs ((float) p.x - (xF - bellArm)) <= kBracketTipSlopPx)
                return DragMode::BellQBracket;
        }
    }

    return DragMode::None;
}

OutFilterRow::DragMode OutFilterRow::hitZoneModeX (juce::Point<int> p, juce::Rectangle<int> cell,
                                                   float bassTiltF, float bassTiltG,
                                                   float bellF, float bellG, float bellQ,
                                                   float trebTiltF, float trebTiltG) const
{
    if (! cell.contains (p)) return DragMode::None;

    const int handleR  = kHandleHitPx + kHandleDotR;
    const int handleR2 = handleR * handleR;

    // Bass tilt dot
    {
        const int xB = (int) freqToX (bassTiltF, cell);
        const int yB = (int) gainToY (bassTiltG, cell);
        const int dx = p.x - xB, dy = p.y - yB;
        if (dx * dx + dy * dy <= handleR2) return DragMode::BassTiltDot;
    }
    // Treble tilt dot
    {
        const int xT = (int) freqToX (trebTiltF, cell);
        const int yT = (int) gainToY (trebTiltG, cell);
        const int dx = p.x - xT, dy = p.y - yT;
        if (dx * dx + dy * dy <= handleR2) return DragMode::TrebTiltDot;
    }
    // Bell (always available in mode X)
    {
        const int xF = (int) freqToX (bellF, cell);
        const int yG = (int) gainToY (bellG, cell);
        const int dx = p.x - xF, dy = p.y - yG;
        const int bellDotR = kHandleDotR + 2;
        if (dx * dx + dy * dy <= bellDotR * bellDotR)
            return DragMode::BellPosition;

        float bArmMin, bArmMax;
        bellArmLimits ((float) xF, cell, bArmMin, bArmMax);
        const float bellArm = qToArmPx (bellQ, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX, bArmMin, bArmMax);
        // Only the two vertical tip handles grab; the bar between is inert.
        if (std::abs ((float) p.y - (float) yG) <= kBracketHitH)
        {
            if (std::abs ((float) p.x - ((float) xF + bellArm)) <= kBracketTipSlopPx ||
                std::abs ((float) p.x - ((float) xF - bellArm)) <= kBracketTipSlopPx)
                return DragMode::BellQBracket;
        }
    }
    return DragMode::None;
}

// ---------------------------------------------------------------------------
// writeKnob — push a value through the SliderAttachment to APVTS.
// ---------------------------------------------------------------------------
void OutFilterRow::writeKnob (Knob k, float rangeUnits)
{
    knobs_[k].setValue (rangeUnits, juce::sendNotificationSync);
}

// ---------------------------------------------------------------------------
// copyChannelParams — copy all per-channel params from one channel to the other.
// ---------------------------------------------------------------------------
void OutFilterRow::copyChannelParams (int from, int to)
{
    for (int k = 0; k < NumKnobs; ++k)
    {
        if (auto* src = apvts_.getParameter (paramIds_[k][from]))
            if (auto* dst = apvts_.getParameter (paramIds_[k][to]))
                dst->setValueNotifyingHost (src->getValue());
    }
    if (auto* src = apvts_.getParameter (deltaPid_[from]))
        if (auto* dst = apvts_.getParameter (deltaPid_[to]))
            dst->setValueNotifyingHost (src->getValue());
    if (auto* src = apvts_.getParameter (eqModeXPid_[from]))
        if (auto* dst = apvts_.getParameter (eqModeXPid_[to]))
            dst->setValueNotifyingHost (src->getValue());
}

// ---------------------------------------------------------------------------
// Mouse handlers — all gestures for the unified cell are caught here.
// ---------------------------------------------------------------------------
void OutFilterRow::mouseDown (const juce::MouseEvent& e)
{
    auto cell = cellBounds();
    if (! cell.contains (e.getPosition())) { dragMode_ = DragMode::None; return; }

    // isPopupMenu covers right-click everywhere AND ctrl-click on macOS.
    if (e.mods.isPopupMenu())
    {
        // One merged menu, same scope as the copy commands: anywhere on the
        // graph. Copy items on top; the four display choices are exclusive
        // ticks by construction (only one in/out combination can be true).
        const bool curIn  = showInSpec_;
        const bool curOut = showOutSpec_;

        const juce::String letA = channelModeLetter (msMode_, 0);
        const juce::String letB = channelModeLetter (msMode_, 1);

        juce::PopupMenu m;
        m.addItem (1, "Copy Ch " + letA + " ==> Ch " + letB);
        m.addItem (2, "Copy Ch " + letB + " ==> Ch " + letA);
        m.addSeparator();
        m.addItem (3, "display input",  true, curIn  && ! curOut);
        m.addItem (4, "display output", true, ! curIn && curOut);
        m.addItem (5, "display both",   true, curIn  && curOut);
        m.addItem (6, "display off",    true, ! curIn && ! curOut);
        m.showMenuAsync (juce::PopupMenu::Options(),
            [this] (int result)
            {
                if (result == 1) { copyChannelParams (0, 1); return; }
                if (result == 2) { copyChannelParams (1, 0); return; }

                bool wantIn = showInSpec_, wantOut = showOutSpec_;
                switch (result)
                {
                    case 3: wantIn = true;  wantOut = false; break;
                    case 4: wantIn = false; wantOut = true;  break;
                    case 5: wantIn = true;  wantOut = true;  break;
                    case 6: wantIn = false; wantOut = false; break;
                    default: return;
                }
                // Hand the choice up rather than flipping showInSpec_ locally —
                // the top-bar buttons + prefs stay the single source of truth.
                if (onDisplayModeChosen)
                    onDisplayModeChosen (wantIn, wantOut);
            });
        return;
    }

    const bool modeX = *apvts_.getRawParameterValue (eqModeXPid_[activeChan_]) > 0.5f;

    const float hpHz  = *apvts_.getRawParameterValue (paramIds_[KHP]        [activeChan_]);
    const float hpQ   = *apvts_.getRawParameterValue (paramIds_[KHpQ]       [activeChan_]);
    const float lpHz  = *apvts_.getRawParameterValue (paramIds_[KLP]        [activeChan_]);
    const float lpQ   = *apvts_.getRawParameterValue (paramIds_[KLpQ]       [activeChan_]);
    const float bellF = *apvts_.getRawParameterValue (paramIds_[KMidF]      [activeChan_]);
    const float bellG = *apvts_.getRawParameterValue (paramIds_[KMidG]      [activeChan_]);
    const float bellQ = *apvts_.getRawParameterValue (paramIds_[KMidQ]      [activeChan_]);
    const float bsTF  = *apvts_.getRawParameterValue (paramIds_[KBassTiltF] [activeChan_]);
    const float bsTG  = *apvts_.getRawParameterValue (paramIds_[KBassTiltG] [activeChan_]);
    const float trTF  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF] [activeChan_]);
    const float trTG  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltG] [activeChan_]);

    if (modeX)
        dragMode_ = hitZoneModeX (e.getPosition(), cell, bsTF, bsTG, bellF, bellG, bellQ, trTF, trTG);
    else
        dragMode_ = hitZone (e.getPosition(), cell, hpHz, lpHz, bellF, bellG, bellQ, hpQ, lpQ);

    dragStart_           = e.getPosition();
    dragStartHp_         = hpHz;
    dragStartLp_         = lpHz;
    dragStartBellF_      = bellF;
    dragStartBellG_      = bellG;
    dragStartBellQ_      = bellQ;
    dragStartHpQ_        = hpQ;
    dragStartLpQ_        = lpQ;
    dragStartBassTiltF_  = bsTF;
    dragStartBassTiltG_  = bsTG;
    dragStartTrebTiltF_  = trTF;
    dragStartTrebTiltG_  = trTG;

    dragBellQSign_ = (dragStart_.x >= (int) freqToX (dragStartBellF_, cell)) ? +1 : -1;
    {
        const float xF = freqToX (dragStartBellF_, cell);
        bellArmLimits (xF, cell, dragBracketArmMin_, dragBracketArmMax_);
        dragStartArm_ = qToArmPx (dragStartBellQ_, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX,
                                  dragBracketArmMin_, dragBracketArmMax_);
    }
}

void OutFilterRow::mouseDrag (const juce::MouseEvent& e)
{
    if (dragMode_ == DragMode::None) return;

    auto cell = cellBounds();
    const float dx       = (float)(e.x - dragStart_.x);
    const float dy       = (float)(e.y - dragStart_.y);
    const float dxFine   = e.mods.isShiftDown() ? dx * kFineSensitivity : dx;
    const float dyFine   = e.mods.isShiftDown() ? dy * kFineSensitivity : dy;

    switch (dragMode_)
    {
        case DragMode::HpHandle:
        {
            const float xStart = freqToX (dragStartHp_, cell);
            const float newHp  = clampInside (xToFreq ((int) std::round (xStart + dxFine), cell),
                                              OutputFilter::FREQ_MIN, dragStartLp_);
            writeKnob (KHP, newHp);
            // Y-drag → Q: up = more resonance, down = less
            {
                const float octaves = -dyFine / kBracketQPxPerOctave;
                const float newHpQ  = clampInside (dragStartHpQ_ * std::pow (2.0f, octaves),
                                                   OutputFilter::HP_LP_Q_MIN, OutputFilter::HP_LP_Q_MAX);
                writeKnob (KHpQ, newHpQ);
            }
            break;
        }
        case DragMode::LpHandle:
        {
            const float xStart = freqToX (dragStartLp_, cell);
            const float newLp  = clampInside (xToFreq ((int) std::round (xStart + dxFine), cell),
                                              dragStartHp_, OutputFilter::FREQ_MAX);
            writeKnob (KLP, newLp);
            // Y-drag → Q: up = more resonance, down = less
            {
                const float octaves = -dyFine / kBracketQPxPerOctave;
                const float newLpQ  = clampInside (dragStartLpQ_ * std::pow (2.0f, octaves),
                                                   OutputFilter::HP_LP_Q_MIN, OutputFilter::HP_LP_Q_MAX);
                writeKnob (KLpQ, newLpQ);
            }
            break;
        }
        case DragMode::BellPosition:
        {
            const float xStart  = freqToX (dragStartBellF_, cell);
            const float newF    = clampInside (xToFreq ((int) std::round (xStart + dxFine), cell),
                                               OutputFilter::FREQ_MIN, OutputFilter::FREQ_MAX);
            writeKnob (KMidF, newF);

            const float yStart  = gainToY (dragStartBellG_, cell);
            const float newG    = clampInside (yToGain ((int) std::round (yStart + dyFine), cell),
                                               OutputFilter::MID_GAIN_MIN, OutputFilter::MID_GAIN_MAX);
            writeKnob (KMidG, newG);
            break;
        }
        case DragMode::BellQBracket:
        {
            const float newArm = juce::jlimit (dragBracketArmMin_, dragBracketArmMax_,
                                               dragStartArm_ + dxFine * (float) dragBellQSign_);
            const float newQ   = armPxToQ (newArm, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX,
                                           dragBracketArmMin_, dragBracketArmMax_);
            writeKnob (KMidQ, newQ);
            break;
        }
        case DragMode::BassTiltDot:
        {
            // X → bass tilt pivot frequency (clamped below treble tilt pivot)
            const float xStart   = freqToX (dragStartBassTiltF_, cell);
            const float curTrebF = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF][activeChan_]);
            const float newF     = clampInside (xToFreq ((int) std::round (xStart + dxFine), cell),
                                                OutputFilter::FREQ_MIN, curTrebF);
            writeKnob (KBassTiltF, newF);
            // Y → tilt gain with soft knee
            const float yStart   = gainToY (dragStartBassTiltG_, cell);
            const float rawGain  = yToGain ((int) std::round (yStart + dyFine), cell);
            writeKnob (KBassTiltG, applyTiltSoftKnee (rawGain));
            break;
        }
        case DragMode::TrebTiltDot:
        {
            // X → treble tilt pivot frequency (clamped above bass tilt pivot)
            const float xStart   = freqToX (dragStartTrebTiltF_, cell);
            const float curBassF = *apvts_.getRawParameterValue (paramIds_[KBassTiltF][activeChan_]);
            const float newF     = clampInside (xToFreq ((int) std::round (xStart + dxFine), cell),
                                                curBassF, OutputFilter::FREQ_MAX);
            writeKnob (KTrebTiltF, newF);
            // Y → tilt gain with soft knee
            const float yStart   = gainToY (dragStartTrebTiltG_, cell);
            const float rawGain  = yToGain ((int) std::round (yStart + dyFine), cell);
            writeKnob (KTrebTiltG, applyTiltSoftKnee (rawGain));
            break;
        }
        case DragMode::None:
        default: break;
    }
}

void OutFilterRow::mouseUp (const juce::MouseEvent&)
{
    dragMode_ = DragMode::None;
}

void OutFilterRow::mouseDoubleClick (const juce::MouseEvent& e)
{
    auto cell = cellBounds();
    if (! cell.contains (e.getPosition())) return;

    const bool modeX  = *apvts_.getRawParameterValue (eqModeXPid_[activeChan_]) > 0.5f;
    const float bellF = *apvts_.getRawParameterValue (paramIds_[KMidF]      [activeChan_]);
    const float bellG = *apvts_.getRawParameterValue (paramIds_[KMidG]      [activeChan_]);
    const float bellQ = *apvts_.getRawParameterValue (paramIds_[KMidQ]      [activeChan_]);

    if (modeX)
    {
        const float bsTF = *apvts_.getRawParameterValue (paramIds_[KBassTiltF][activeChan_]);
        const float bsTG = *apvts_.getRawParameterValue (paramIds_[KBassTiltG][activeChan_]);
        const float trTF = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF][activeChan_]);
        const float trTG = *apvts_.getRawParameterValue (paramIds_[KTrebTiltG][activeChan_]);
        const auto where = hitZoneModeX (e.getPosition(), cell, bsTF, bsTG, bellF, bellG, bellQ, trTF, trTG);
        if (where == DragMode::BassTiltDot)
        {
            resetSingleParam (KBassTiltF, activeChan_);
            resetSingleParam (KBassTiltG, activeChan_);
        }
        else if (where == DragMode::TrebTiltDot)
        {
            resetSingleParam (KTrebTiltF, activeChan_);
            resetSingleParam (KTrebTiltG, activeChan_);
        }
        else
            resetBellTrio (activeChan_);
    }
    else
    {
        const float hpHz = *apvts_.getRawParameterValue (paramIds_[KHP]  [activeChan_]);
        const float hpQ  = *apvts_.getRawParameterValue (paramIds_[KHpQ] [activeChan_]);
        const float lpHz = *apvts_.getRawParameterValue (paramIds_[KLP]  [activeChan_]);
        const float lpQ  = *apvts_.getRawParameterValue (paramIds_[KLpQ] [activeChan_]);
        const auto where = hitZone (e.getPosition(), cell, hpHz, lpHz, bellF, bellG, bellQ, hpQ, lpQ);
        if (where == DragMode::HpHandle)
        {
            resetSingleParam (KHP, activeChan_);
            resetSingleParam (KHpQ, activeChan_);
        }
        else if (where == DragMode::LpHandle)
        {
            resetSingleParam (KLP, activeChan_);
            resetSingleParam (KLpQ, activeChan_);
        }
        else
            resetBellTrio (activeChan_);
    }
}

// ---------------------------------------------------------------------------
// Hover readout (issue #4) — freq/gain chip that tracks the cursor over
// non-control graph area. Skips handle positions, since those already get
// their own richer readout via getTooltip() below.
// ---------------------------------------------------------------------------
void OutFilterRow::mouseMove (const juce::MouseEvent& e)
{
    auto cell = cellBounds();
    if (! cell.contains (e.getPosition()) || getTooltip().isNotEmpty())
    {
        if (hoverReadoutVisible_)
        {
            hoverReadoutVisible_ = false;
            repaint();
        }
        return;
    }

    hoverFreqHz_         = xToFreq (e.x, cell);
    hoverGainDb_         = yToGain (e.y, cell);
    hoverPos_            = e.getPosition();
    hoverReadoutVisible_ = true;
    repaint();
}

void OutFilterRow::mouseExit (const juce::MouseEvent&)
{
    if (! hoverReadoutVisible_) return;
    hoverReadoutVisible_ = false;
    repaint();
}

// ---------------------------------------------------------------------------
// Tooltips — position-aware. Hovering over HP/LP/bell-peak handles surfaces
// their current values; anywhere else returns empty so no tooltip appears.
// ---------------------------------------------------------------------------
namespace
{
    juce::String formatFreq (float hz)
    {
        if (hz < 1000.0f)
            return juce::String ((int) std::round (hz)) + " Hz";
        return juce::String::formatted ("%.2f kHz", hz / 1000.0f);
    }

    juce::String formatGain (float db)
    {
        return juce::String::formatted ("%+0.1f dB", db);
    }

    juce::String formatQ (float q)
    {
        return juce::String::formatted ("%.2f", q);
    }
}

juce::String OutFilterRow::getTooltip()
{
    auto cell = cellBounds();
    auto pos  = getMouseXYRelative();
    if (! cell.contains (pos)) return {};

    const bool  modeX = *apvts_.getRawParameterValue (eqModeXPid_[activeChan_]) > 0.5f;
    const float hpHz  = *apvts_.getRawParameterValue (paramIds_[KHP]        [activeChan_]);
    const float hpQ   = *apvts_.getRawParameterValue (paramIds_[KHpQ]       [activeChan_]);
    const float lpHz  = *apvts_.getRawParameterValue (paramIds_[KLP]        [activeChan_]);
    const float lpQ   = *apvts_.getRawParameterValue (paramIds_[KLpQ]       [activeChan_]);
    const float bellF = *apvts_.getRawParameterValue (paramIds_[KMidF]      [activeChan_]);
    const float bellG = *apvts_.getRawParameterValue (paramIds_[KMidG]      [activeChan_]);
    const float bellQ = *apvts_.getRawParameterValue (paramIds_[KMidQ]      [activeChan_]);
    const float bsTF  = *apvts_.getRawParameterValue (paramIds_[KBassTiltF] [activeChan_]);
    const float bsTG  = *apvts_.getRawParameterValue (paramIds_[KBassTiltG] [activeChan_]);
    const float trTF  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltF] [activeChan_]);
    const float trTG  = *apvts_.getRawParameterValue (paramIds_[KTrebTiltG] [activeChan_]);

    const int handleR  = kHandleHitPx + kHandleDotR;
    const int handleR2 = handleR * handleR;

    if (modeX)
    {
        // Bass tilt dot
        {
            const int xB = (int) freqToX (bsTF, cell);
            const int yB = (int) gainToY (bsTG, cell);
            const int dx = pos.x - xB, dy = pos.y - yB;
            if (dx * dx + dy * dy <= handleR2)
                return "Bass Tilt: " + formatFreq (bsTF) + "    Gain: " + formatGain (bsTG)
                     + "    (drag \xe2\x86\x94 pivot, \xe2\x86\x95 tilt)";
        }
        // Treble tilt dot
        {
            const int xT = (int) freqToX (trTF, cell);
            const int yT = (int) gainToY (trTG, cell);
            const int dx = pos.x - xT, dy = pos.y - yT;
            if (dx * dx + dy * dy <= handleR2)
                return "Treble Tilt: " + formatFreq (trTF) + "    Gain: " + formatGain (trTG)
                     + "    (drag \xe2\x86\x94 pivot, \xe2\x86\x95 tilt)";
        }
    }
    else
    {
        const int xHp    = (int) freqToX (hpHz, cell);
        const int xLp    = (int) freqToX (lpHz, cell);
        const int hpDotY = (int) hpLpQToY (hpQ, cell);
        const int lpDotY = (int) hpLpQToY (lpQ, cell);
        {
            const int dx = pos.x - xHp, dy = pos.y - hpDotY;
            if (dx * dx + dy * dy <= handleR2)
                return "HP: " + formatFreq (hpHz) + "    Q: " + formatQ (hpQ)
                     + "    (drag \xe2\x86\x94 freq, \xe2\x86\x95 Q)";
        }
        {
            const int dx = pos.x - xLp, dy = pos.y - lpDotY;
            if (dx * dx + dy * dy <= handleR2)
                return "LP: " + formatFreq (lpHz) + "    Q: " + formatQ (lpQ)
                     + "    (drag \xe2\x86\x94 freq, \xe2\x86\x95 Q)";
        }
    }

    // Bell: available in both modes
    {
        const int xF = (int) freqToX (bellF, cell);
        const int yG = (int) gainToY (bellG, cell);
        const int dx = pos.x - xF, dy = pos.y - yG;
        if (dx * dx + dy * dy <= handleR2)
            return "Freq: " + formatFreq (bellF)
                 + "    Gain: " + formatGain (bellG)
                 + "    Q: " + formatQ (bellQ);
    }
    {
        const int xF = (int) freqToX (bellF, cell);
        const int yG = (int) gainToY (bellG, cell);
        float bArmMin, bArmMax;
        bellArmLimits ((float) xF, cell, bArmMin, bArmMax);
        const float bArm = qToArmPx (bellQ, OutputFilter::MID_Q_MIN, OutputFilter::MID_Q_MAX, bArmMin, bArmMax);
        if (std::abs (pos.y - yG) <= (int) kBracketHitH)
        {
            if (std::abs ((float) pos.x - ((float) xF + bArm)) <= kBracketTipSlopPx ||
                std::abs ((float) pos.x - ((float) xF - bArm)) <= kBracketTipSlopPx)
                return "Bell Q: " + formatQ (bellQ) + " — drag toward centre = narrower, away = wider";
        }
    }

    return {};
}

// ---------------------------------------------------------------------------
// Existing API (link, channel, reset) — unchanged in behavior.
// ---------------------------------------------------------------------------
void OutFilterRow::setLinked (bool linked)
{
    if (linked == linked_)
    {
        linkBtn_.setToggleState (linked, juce::dontSendNotification);
        return;
    }
    linked_ = linked;
    linkBtn_.setToggleState (linked, juce::dontSendNotification);

    if (linked)
    {
        preLinkChan_ = activeChan_;   // remembered for the unlink return trip
        stashB();
        mirrorAtoB();
        tabB_.setEnabled (false);
        tabA_.setVisible (false);
        tabB_.setVisible (false);
        if (activeChan_ == 1) selectChannel (0);  // snap to A
    }
    else
    {
        restoreB();
        tabB_.setEnabled (true);
        tabA_.setVisible (true);
        tabB_.setVisible (true);
        // Return to the tab that was active when link was engaged; also
        // reasserts exactly one lit tab.
        selectChannel (preLinkChan_);
    }
    deltaPolarityBtn_B_.setVisible (! linked_);
    eqModeXBtnB_.setVisible        (! linked_);
    updateDeltaTooltips();

    if (onLinkChanged) onLinkChanged (linked);

    resized();
    repaint();
}

void OutFilterRow::selectChannel (int channel)
{
    activeChan_ = channel;
    tabA_.setToggleState (channel == 0, juce::dontSendNotification);
    tabB_.setToggleState (channel == 1, juce::dontSendNotification);
    rebindAttachments();
    syncDeltaButtonsFromParam();
    syncEqModeXButtonFromParam();
    repaint();
}

void OutFilterRow::rebindAttachments()
{
    using SA = juce::AudioProcessorValueTreeState::SliderAttachment;
    for (int k = 0; k < NumKnobs; ++k)
    {
        attach_[k].reset();   // detach old
        attach_[k] = std::make_unique<SA> (apvts_, paramIds_[k][activeChan_], knobs_[k]);
    }
}

void OutFilterRow::mirrorAtoB()
{
    for (int k = 0; k < NumKnobs; ++k)
    {
        auto* pa = apvts_.getParameter (paramIds_[k][0]);
        auto* pb = apvts_.getParameter (paramIds_[k][1]);
        if (pa && pb)
            pb->setValueNotifyingHost (pa->getValue());  // 0..1 normalized
    }
    // Delta and EQ mode X mirror with the same A→B rule.
    if (auto* pa = apvts_.getParameter (deltaPid_[0]))
        if (auto* pb = apvts_.getParameter (deltaPid_[1]))
            pb->setValueNotifyingHost (pa->getValue());
    if (auto* pa = apvts_.getParameter (eqModeXPid_[0]))
        if (auto* pb = apvts_.getParameter (eqModeXPid_[1]))
            pb->setValueNotifyingHost (pa->getValue());
}

void OutFilterRow::stashB()
{
    for (int k = 0; k < NumKnobs; ++k)
        if (auto* pb = apvts_.getParameter (paramIds_[k][1]))
            savedB_[k] = pb->getValue();   // store normalized
}

void OutFilterRow::restoreB()
{
    for (int k = 0; k < NumKnobs; ++k)
        if (auto* pb = apvts_.getParameter (paramIds_[k][1]))
            pb->setValueNotifyingHost (savedB_[k]);
}

void OutFilterRow::resetSingleParam (Knob k, int channel)
{
    if (auto* p = apvts_.getParameter (paramIds_[k][channel]))
        p->setValueNotifyingHost (p->getDefaultValue());
}

void OutFilterRow::resetBellTrio (int channel)
{
    resetSingleParam (KMidF, channel);
    resetSingleParam (KMidG, channel);
    resetSingleParam (KMidQ, channel);
}

void OutFilterRow::resetChannelDefaults (int channel)
{
    for (int k = 0; k < NumKnobs; ++k)
        resetSingleParam ((Knob) k, channel);
    if (auto* p = apvts_.getParameter (eqModeXPid_[channel]))
        p->setValueNotifyingHost (p->getDefaultValue());
}

void OutFilterRow::resetSectionToDefaults()
{
    resetChannelDefaults (0);
    resetChannelDefaults (1);
}

// ---------------------------------------------------------------------------
// Spectrum viewers + branding toggles
// ---------------------------------------------------------------------------
void OutFilterRow::setSpectrumTaps (SpectrumTap* input, SpectrumTap* output)
{
    inTap_  = input;
    outTap_ = output;
}

void OutFilterRow::setBrandingVisible (bool on)
{
    if (showBranding_ == on) return;
    showBranding_ = on;
    repaint();
}

void OutFilterRow::setInputSpectrumVisible (bool on)
{
    showInSpec_ = on;
    if (inTap_ != nullptr)
    {
        if (on) inTap_->reset();          // reset BEFORE enabling — no stale frame
        inTap_->enabled.store (on);
    }
    updateSpectrumTimer();
    repaint();
}

void OutFilterRow::setOutputSpectrumVisible (bool on)
{
    showOutSpec_ = on;
    if (outTap_ != nullptr)
    {
        if (on) outTap_->reset();
        outTap_->enabled.store (on);
    }
    updateSpectrumTimer();
    repaint();
}

void OutFilterRow::updateSpectrumTimer()
{
    if (showInSpec_ || showOutSpec_)
        startTimerHz (kSpecFps);
    else
        stopTimer();
}

void OutFilterRow::timerCallback()
{
    bool changed = false;
    if (showInSpec_  && inTap_  != nullptr) changed = inTap_ ->update() || changed;
    if (showOutSpec_ && outTap_ != nullptr) changed = outTap_->update() || changed;

    if (changed)
        repaint();
}

void OutFilterRow::paintSpectrum (juce::Graphics& g, juce::Rectangle<float> innerF,
                                  juce::Rectangle<int> cell,
                                  const SpectrumTap& tap, juce::Colour colour)
{
    const double sr = apvts_.processor.getSampleRate();
    if (sr <= 0.0 || innerF.getWidth() < 4.0f)
        return;

    const float* db   = tap.data();
    const float  yBot = innerF.getBottom();
    const int    x0   = (int) innerF.getX();
    const int    x1   = (int) innerF.getRight();

    // Level line first; the fill shape closes down to the cell floor.
    juce::Path line;
    bool started = false;
    for (int px = x0; px <= x1; px += kSpecPxStep)
    {
        const float hz   = xToFreq (px, cell);
        const float binF = (float) (hz * (double) SpectrumTap::fftSize / sr);
        const int   b0   = juce::jlimit (0, SpectrumTap::numBins - 1, (int) binF);
        const int   b1   = juce::jmin (SpectrumTap::numBins - 1, b0 + 1);
        const float frac = juce::jlimit (0.0f, 1.0f, binF - (float) b0);
        const float d    = db[b0] + (db[b1] - db[b0]) * frac;

        const float norm = juce::jlimit (0.0f, 1.0f,
                                         (d - SpectrumTap::minDb) / (0.0f - SpectrumTap::minDb));
        const float y = yBot - norm * innerF.getHeight();

        if (! started) { line.startNewSubPath ((float) px, y); started = true; }
        else             line.lineTo ((float) px, y);
    }
    if (! started) return;

    juce::Path fill (line);
    fill.lineTo ((float) x1, yBot);
    fill.lineTo ((float) x0, yBot);
    fill.closeSubPath();

    g.setColour (colour.withAlpha (kSpecFillAlpha));
    g.fillPath (fill);
    g.setColour (colour.withAlpha (kSpecLineAlpha));
    g.strokePath (line, juce::PathStrokeType (1.0f));
}

// Small chip near the cursor showing freq/gain over non-control graph area
// (issue #4). Same palette as the native tooltip (WayQLookAndFeel::drawTooltip)
// so it doesn't read as a new, unrelated UI element.
void OutFilterRow::paintHoverReadout (juce::Graphics& g, juce::Rectangle<int> cell)
{
    const juce::String text = "Freq: " + formatFreq (hoverFreqHz_) + "    Gain: " + formatGain (hoverGainDb_);

    const auto font = getAveriaFont (GF::SUB_LABEL_SIZE);
    g.setFont (font);
    const int textW = font.getStringWidth (text);
    const int textH = (int) font.getHeight();

    constexpr int kPadX      = 7;
    constexpr int kPadY      = 3;
    constexpr int kOffsetPx  = 14;   // keeps the chip from sitting under the cursor tip

    const int w = textW + kPadX * 2;
    const int h = textH + kPadY * 2;

    int x = hoverPos_.x + kOffsetPx;
    int y = hoverPos_.y + kOffsetPx;

    // Clamp inside the cell so the chip can't run off the graph edge.
    x = juce::jlimit (cell.getX(), juce::jmax (cell.getX(), cell.getRight()  - w), x);
    y = juce::jlimit (cell.getY(), juce::jmax (cell.getY(), cell.getBottom() - h), y);

    const juce::Rectangle<int> chip (x, y, w, h);
    constexpr float cornerSize = 4.0f;

    g.setColour (juce::Colour (GC::BTN_BG));
    g.fillRoundedRectangle (chip.toFloat(), cornerSize);
    g.setColour (juce::Colour (GC::BTN_BORDER));
    g.drawRoundedRectangle (chip.toFloat().reduced (0.5f, 0.5f), cornerSize, 1.0f);

    g.setColour (juce::Colour (GC::BTN_TEXT));
    g.drawFittedText (text, chip.reduced (kPadX, kPadY), juce::Justification::centred, 1);
}

OutFilterRow::~OutFilterRow()
{
    // Editor closing — stop the taps so the audio thread does no capture work
    // while no one is watching. The top panel re-enables them from saved
    // prefs next time the window opens.
    stopTimer();
    if (inTap_  != nullptr) inTap_ ->enabled.store (false);
    if (outTap_ != nullptr) outTap_->enabled.store (false);

    apvts_.removeParameterListener (deltaPid_[0], this);
    apvts_.removeParameterListener (deltaPid_[1], this);
    apvts_.removeParameterListener (eqModeXPid_[0], this);
    apvts_.removeParameterListener (eqModeXPid_[1], this);
    apvts_.removeParameterListener ("msMode", this);

    for (int k = 0; k < NumKnobs; ++k)
    {
        apvts_.removeParameterListener (paramIds_[k][0], this);
        apvts_.removeParameterListener (paramIds_[k][1], this);
    }
}

void OutFilterRow::parameterChanged (const juce::String& parameterID, float newValue)
{
    if (parameterID == deltaPid_[0] || parameterID == deltaPid_[1])
    {
        juce::Component::SafePointer<OutFilterRow> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (auto* self = safe.getComponent())
                self->syncDeltaButtonsFromParam();
        });
    }
    else if (parameterID == eqModeXPid_[0] || parameterID == eqModeXPid_[1])
    {
        juce::Component::SafePointer<OutFilterRow> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (auto* self = safe.getComponent())
                self->syncEqModeXButtonFromParam();
        });
    }
    else if (parameterID == "msMode")
    {
        // May fire from the audio thread (host automation) — marshal to the
        // message thread, guarded by a SafePointer, same pattern as above.
        const bool on = newValue > 0.5f;
        juce::Component::SafePointer<OutFilterRow> safe (this);
        juce::MessageManager::callAsync ([safe, on]
        {
            if (auto* self = safe.getComponent())
                self->onMsModeChanged (on);
        });
    }
    else
    {
        // Filter curve param change (preset load, host automation, copy operation).
        // The SliderAttachments only cover the active channel, so the inactive
        // channel's curve won't repaint unless we do it here.
        juce::Component::SafePointer<OutFilterRow> safe (this);
        juce::MessageManager::callAsync ([safe]
        {
            if (auto* self = safe.getComponent())
                self->repaint();
        });
    }
}


void OutFilterRow::syncDeltaButtonsFromParam()
{
    static const juce::String kTexts[3] = {
        juce::String::fromUTF8 ("\xce\x94"),   // Δ — off-state hint (first click moves to delta)
        juce::String::fromUTF8 ("\xce\x94"),   // Δ — delta active
        juce::String::fromUTF8 ("\xc3\x98")    // Ø — polarity active
    };
    const int modeA = juce::jlimit (0, 2, (int) *apvts_.getRawParameterValue (deltaPid_[0]));
    deltaPolarityBtn_.setToggleState (modeA != 0, juce::dontSendNotification);
    deltaPolarityBtn_.setButtonText (kTexts[modeA]);
    const int modeB = juce::jlimit (0, 2, (int) *apvts_.getRawParameterValue (deltaPid_[1]));
    deltaPolarityBtn_B_.setToggleState (modeB != 0, juce::dontSendNotification);
    deltaPolarityBtn_B_.setButtonText (kTexts[modeB]);
    deltaPolarityBtn_.repaint();
    deltaPolarityBtn_B_.repaint();
}

void OutFilterRow::updateDeltaTooltips()
{
    // M/S mode: polarity is unavailable, the cycle is off <-> delta only.
    const juce::String action = msMode_ ? juce::String ("delta monitor")
                                        : juce::String ("delta monitor / polarity flip");
    if (linked_)
    {
        // Linked = one control, both channels — no channel letters anywhere.
        deltaPolarityBtn_.setTooltip ("click to cycle — " + action
                                      + " (both channels). Double-click to reset.");
    }
    else
    {
        deltaPolarityBtn_.setTooltip   ("Ch " + channelModeLetter (msMode_, 0) + ": click to cycle — "
                                        + action + ". Double-click to reset.");
        deltaPolarityBtn_B_.setTooltip ("Ch " + channelModeLetter (msMode_, 1) + ": click to cycle — "
                                        + action + ". Double-click to reset.");
    }
}

void OutFilterRow::syncEqModeXButtonFromParam()
{
    const bool modeXA = *apvts_.getRawParameterValue (eqModeXPid_[0]) > 0.5f;
    const bool modeXB = *apvts_.getRawParameterValue (eqModeXPid_[1]) > 0.5f;
    eqModeXBtnA_.setToggleState (modeXA, juce::dontSendNotification);
    eqModeXBtnB_.setToggleState (modeXB, juce::dontSendNotification);
    eqModeXBtnA_.setButtonText (modeXA ? "X" : "P");
    eqModeXBtnB_.setButtonText (modeXB ? "X" : "P");
    repaint();
}

// Change A: M/S engage auto-unlinks the channels and grays the link button.
// Change B: L/R <-> M/S caption swap for the channel tabs + their tooltips.
// Message-thread only — parameterChanged() marshals here via callAsync.
void OutFilterRow::onMsModeChanged (bool on)
{
    msMode_ = on;

    if (on)
    {
        // Remember the link state so returning to L/R can restore it.
        preMsLinked_ = linked_;

        // Polarity is unavailable in M/S mode (on mid it inverts+swaps the
        // channels; on side it just swaps L/R — nothing musically useful).
        // Clear any inverted channel; the click cycle also skips it while on.
        for (int ch = 0; ch < 2; ++ch)
            if ((int) *apvts_.getRawParameterValue (deltaPid_[ch]) == 2)
                if (auto* p = apvts_.getParameter (deltaPid_[ch]))
                    p->setValueNotifyingHost (p->convertTo0to1 (0.0f));

        // Unlink through the link button's own click path — same as a
        // physical click — so setLinked(false) runs its full stash/restore
        // routine instead of a shortcut. setToggleState() only fires the
        // click while the button is still enabled, so this must happen
        // before the setEnabled(false) below.
        if (linked_)
            linkBtn_.setToggleState (false, juce::sendNotification);

        linkBtn_.setEnabled (false);
        linkBtn_.setAlpha (0.4f);
    }
    else
    {
        linkBtn_.setEnabled (true);
        linkBtn_.setAlpha (1.0f);

        // Restore whatever the link state was before M/S engaged — through
        // the button path, same as a physical click.
        if (preMsLinked_ && ! linked_)
            linkBtn_.setToggleState (true, juce::sendNotification);
    }

    const juce::String letA = channelModeLetter (msMode_, 0);
    const juce::String letB = channelModeLetter (msMode_, 1);

    tabA_.setButtonText (letA);
    tabB_.setButtonText (letB);
    tabA_.setTooltip ("Channel " + letA + ". Double-click to reset " + letA + "'s filter to defaults.");
    tabB_.setTooltip ("Channel " + letB + ". Double-click to reset " + letB + "'s filter to defaults.");
    updateDeltaTooltips();

    // Mode button caption/state, knob end labels, and the knob's double-click
    // default all follow the mode (no parameter writes here — preset loads
    // keep their saved mix value).
    msModeBtn_.setToggleState (on, juce::dontSendNotification);
    msModeBtn_.setButtonText (on ? "M/S" : "L/R");
    mixLeftLabel_ .setText (on ? "Mono"  : "Dry", juce::dontSendNotification);
    mixRightLabel_.setText (on ? "Sides" : "Wet", juce::dontSendNotification);
    mixKnob_.setDefaultValue (on ? 0.5 : 1.0);

    repaint();
}
