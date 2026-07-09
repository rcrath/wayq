#include "PluginEditor.h"
#include "GUIConstants.h"
#include "WayQLookAndFeel.h"
#include "AppPrefs.h"

WayQAudioProcessorEditor::WayQAudioProcessorEditor (WayQAudioProcessor& p)
    : juce::AudioProcessorEditor (p),
      processor_ (p),
      topPanel_ (p),
      outFilterRow_ ("EQ", p.getAPVTS(),
                     "outHpA",        "outHpB",
                     "outHpQA",       "outHpQB",
                     "outMidFA",      "outMidFB",
                     "outMidGA",      "outMidGB",
                     "outMidQA",      "outMidQB",
                     "outLpA",        "outLpB",
                     "outLpQA",       "outLpQB",
                     "outDeltaA",     "outDeltaB",
                     "outBassTiltFA", "outBassTiltFB",
                     "outBassTiltGA", "outBassTiltGB",
                     "outTrebTiltFA", "outTrebTiltFB",
                     "outTrebTiltGA", "outTrebTiltGB",
                     "outEqModeXA",   "outEqModeXB")
{
    juce::LookAndFeel::setDefaultLookAndFeel (&lnf_);
    setLookAndFeel (&lnf_);

    // All panels are children of content_, which stays at the fixed design
    // size; the window scales it as one vector transform (see resized()).
    addAndMakeVisible (content_);
    content_.addAndMakeVisible (topPanel_);
    content_.addAndMakeVisible (outFilterRow_);

    // Top panel toggles tooltips on/off by driving the shared tooltip window's
    // appear delay (700 ms on; effectively never off).
    topPanel_.onTooltipsToggled = [this] (bool on)
    {
        tooltipWindow_.setMillisecondsBeforeTipAppears (on ? 700 : 0x7fffffff);
    };
    // A preset load / refresh-controls / undo-redo only needs the graph redrawn;
    // the OutFilterRow's own APVTS listeners already resync the curves.
    topPanel_.onStateChanged    = [this] { outFilterRow_.repaint(); };
    topPanel_.onRefreshControls = [this] { outFilterRow_.repaint(); };

    // View toggles: branding watermarks + input/output spectrum viewers.
    // Taps live on the processor; hand the graph its pointers, wire the
    // buttons through, then apply the pref-restored states once so the graph
    // matches the buttons on open (button callbacks only fire on clicks).
    outFilterRow_.setSpectrumTaps (&p.inputTap, &p.outputTap);
    topPanel_.onBrandingToggled = [this] (bool on) { outFilterRow_.setBrandingVisible (on); };
    outFilterRow_.setBrandingVisible       (topPanel_.getBrandingOn());
    outFilterRow_.setInputSpectrumVisible  (getAppPrefs().getBoolValue ("optShowInSpec",  true));
    outFilterRow_.setOutputSpectrumVisible (getAppPrefs().getBoolValue ("optShowOutSpec", true));

    // Graph right-click display menu — self-contained: writes the prefs and
    // drives the graph directly (no top-bar buttons for this anymore).
    outFilterRow_.onDisplayModeChosen = [this] (bool wantIn, bool wantOut)
    {
        getAppPrefs().setValue ("optShowInSpec",  wantIn);
        getAppPrefs().setValue ("optShowOutSpec", wantOut);
        getAppPrefs().saveIfNeeded();
        outFilterRow_.setInputSpectrumVisible  (wantIn);
        outFilterRow_.setOutputSpectrumVisible (wantOut);
    };

    // Vertical stack: [gap] -> [top panel] -> [graph row] -> [frame]. The
    // working area (graph row) is inset FRAME_MARGIN from every window edge;
    // on top that inset is spent as gap + top-panel strip. The graph row
    // holds the graph cell on the left and the control rail on the right
    // (see OutFilterRow::cellBounds / railBounds). This is the fixed DESIGN
    // size; the window itself may open at a different (remembered) size and
    // scales the content to fit.
    const int   barH     = GUIConstants::BAR_H;
    const int   topGap   = GUIConstants::FRAME_MARGIN - barH;
    const int   graphH   = GUIConstants::GRAPH_H;
    logicalW_ = GUIConstants::WAYQ_W;
    logicalH_ = GUIConstants::FRAME_MARGIN * 2 + graphH;

    // Lay the panels out ONCE at the design size — this never changes again.
    content_.setBounds (0, 0, logicalW_, logicalH_);
    {
        auto area = content_.getLocalBounds();
        area.removeFromTop (topGap);
        topPanel_.setBounds (area.removeFromTop (barH));
        area.removeFromBottom (GUIConstants::FRAME_MARGIN);
        outFilterRow_.setBounds (area);
    }

    // Resizable vector GUI (issue #8): corner-drag, proportions locked,
    // 75%..200% of the design size, chosen size remembered across sessions.
    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) logicalW_ / (double) logicalH_);
        c->setSizeLimits (logicalW_ * 3 / 4, logicalH_ * 3 / 4,
                          logicalW_ * 2,     logicalH_ * 2);
    }
    const float savedScale = juce::jlimit (0.75f, 2.0f,
        (float) getAppPrefs().getDoubleValue ("uiScale", 1.0));
    setSize ((int) std::round (logicalW_ * savedScale),
             (int) std::round (logicalH_ * savedScale));
}

WayQAudioProcessorEditor::~WayQAudioProcessorEditor()
{
    setLookAndFeel (nullptr);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);
}

void WayQAudioProcessorEditor::paint (juce::Graphics& g)
{
    // Fill the whole window — including the empty top/bottom margins — with
    // wayq's background. Without this, the unpainted area shows the host/
    // wrapper's default clear colour: black/grey under VST3 but a garish
    // orange under CLAP. Painting it explicitly makes both formats identical.
    g.fillAll (juce::Colour (GUIConstants::Color::BG));
}

void WayQAudioProcessorEditor::resized()
{
    if (logicalW_ == 0)
        return;   // constructor hasn't finished the design-size layout yet

    // The panels never re-lay-out: the whole content scales as one vector
    // transform, so shapes, text, and mouse targets track the window size
    // exactly. Aspect ratio is locked by the constrainer, so width alone
    // determines the scale.
    const float scale = (float) getWidth() / (float) logicalW_;
    content_.setTransform (juce::AffineTransform::scale (scale));

    // Remember the chosen size across sessions (UI-only, not preset state).
    getAppPrefs().setValue ("uiScale", (double) scale);
    getAppPrefs().saveIfNeeded();
}
