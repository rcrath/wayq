#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "OutFilterRow.h"
#include "TopPanel.h"
#include "WayQLookAndFeel.h"
#include "DragAwareTooltipWindow.h"

class WayQAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit WayQAudioProcessorEditor (WayQAudioProcessor& p);
    ~WayQAudioProcessorEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

private:
    WayQAudioProcessor& processor_;
    WayQLookAndFeel     lnf_;            // declared first: must outlive the children that use it

    // Resizable vector GUI (issue #8): every panel lives inside content_,
    // which keeps the fixed design-size layout forever; window resizing just
    // scales content_ as one vector transform. Shapes, fonts, and mouse
    // targets all scale together — no per-widget size math anywhere.
    juce::Component     content_;
    int logicalW_ = 0, logicalH_ = 0;    // the design size content_ is laid out at

    TopPanel            topPanel_;
    OutFilterRow        outFilterRow_;
    DragAwareTooltipWindow tooltipWindow_ { this };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (WayQAudioProcessorEditor)
};
