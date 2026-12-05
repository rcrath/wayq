/*
  ==============================================================================
    GUIConstants.h
    RhythmEcho VST3 Plugin — v0.9.8 GUI rebuild

    Three-zone layout: Rhythm + Fractions (left) | Center (center) | Echo (right)
    Dark theme, resizable, horizontal stereo sliders throughout.

    (c) 2026 Rich Rath / Way.Net
  ==============================================================================
*/

#pragma once
#include <cstdint>

namespace GUIConstants
{
    //==========================================================================
    // DEFAULT DIMENSIONS — resizable from here
    //==========================================================================
    constexpr int DEFAULT_W = 1340;
    constexpr int DEFAULT_H = 875;
    constexpr int MIN_W     = 900;
    constexpr int MIN_H     = 574;

    // Zone proportions (of total width)
    constexpr float LEFT_ZONE_FRAC    = 0.45f;   // Rhythm + Fractions
    constexpr float CENTER_ZONE_FRAC  = 0.10f;   // Center column (buttons + branding)
    constexpr float RIGHT_ZONE_FRAC   = 0.45f;   // Echo

    // Vertical proportions
    constexpr float TITLE_H_FRAC      = 0.12f;   // title bar area
    constexpr float SANE_H_FRAC       = 0.50f;   // Sane controls region
    constexpr float FAFO_H_FRAC       = 0.44f;   // FAFO expansion region

    //==========================================================================
    // WAYQ EDITOR FRAME — uniform margin, graph cell left, control rail right
    //==========================================================================
    constexpr int WAYQ_W       = 1220;   // editor design width
    constexpr int GRAPH_H      = 520;    // graph row height at design size
    constexpr int BAR_H        = 38;     // top panel strip height
    constexpr int FRAME_MARGIN = 58;     // uniform inset from window edge to the working
                                         // area on all sides — equals the top-of-window
                                         // to top-of-graph distance (20 + BAR_H)
    constexpr int RAIL_W       = 134;    // right control-rail width
    constexpr int RAIL_GAP     = 8;      // gap between graph cell and rail

    // Slider geometry — all x-offsets in 626-unit panel-local space (zone w=626)
    constexpr int   SLIDER_ROW_H      = 50;      // row-h:      stereo slider row height
    constexpr int   SLIDER_HALF_H     = 25;      // half-row-h: one channel height
    constexpr int   ROW_GAP           = 4;       // row-gap:    vertical gap between rows
    constexpr int   LABEL_TEXT_W      = 113;     // label-w:    SVG text element width (not a layout offset)
    constexpr int   WORKAREA_X        = 135;     // panel-local workarea start (SVG x=137 - zone_left x=2)
    constexpr int   WORKAREA_W        = 445;     // workarea-w: slider/button area width
    constexpr int   WORKAREA_END      = 580;     // panel-local workarea right edge (WORKAREA_X + WORKAREA_W)
    constexpr int   LINK_CX           = 604;     // panel-local link button centre (SVG x=606 - zone_left x=2)
    constexpr int   SECTION_PAD       = 12;      // pad:        zone edge padding
    constexpr int   BTN_W             = 84;      // btn-w:      standard button width
    constexpr int   BTN_H             = 28;      // btn-h:      standard button height (top bar squares, preset bar)
    constexpr float BTN_RAD           = 5.0f;    // corner radius for buttons, menus and panels
    constexpr float ICON_BTN_STROKE   = 1.4f;    // stroke width for the drawn top-bar icons
    constexpr int   FRAC_CELL         = 37;      // frac-cell:  fraction grid cell size
    constexpr int   LED_SIZE          = 14;      // led-size:   onset LED square

    //==========================================================================
    // COLORS — the RhythmEcho palette (kept in step with RhythmEcho's
    // GUIConstants.h so the shared EQ graph reads the same in both plugins)
    //==========================================================================
    namespace Color
    {
        // Background — deep ocean
        constexpr uint32_t BG            = 0xFF0A1018;   // deep dark ocean
        constexpr uint32_t SANE_ZONE_BG  = 0xFF10171D;   // panel background (control rail, graph cell)
        constexpr uint32_t ZONE_BG       = BG;

        // Brand teal + gold — the logo's own two colours
        constexpr uint32_t BRAND_TEAL    = 0xFF4A8A8A;
        constexpr uint32_t BRAND_GOLD    = 0xFF8A7030;

        // Response curves — channel A light teal, channel B light gold
        constexpr uint32_t TITLE_RHYTHM  = 0xFFA0D8D0;
        constexpr uint32_t TITLE_ECHO    = 0xFFE8D090;

        // Controls — teal-based
        constexpr uint32_t SLIDER_FILL   = BRAND_TEAL;   // slider / dial filled portion
        constexpr uint32_t SLIDER_THUMB  = SLIDER_FILL;  // thumb color — matches fill
        constexpr uint32_t SLIDER_NOTCH  = 0xFFE4ECF8;   // notch mark
        constexpr uint32_t SLIDER_BORDER = 0xFF666C70;   // track border

        // Buttons
        constexpr uint32_t BTN_BG         = SANE_ZONE_BG;
        constexpr uint32_t BTN_BORDER     = SLIDER_BORDER;   // off btn border
        constexpr uint32_t BTN_ON_TEXT    = BG;              // on text for standard btns
        constexpr uint32_t BTN_OFF_TEXT   = 0xFFB4B8BB;      // off btn text
        constexpr uint32_t BTN_TEAL       = 0xFF59A6A6;      // btn teal — slightly lighter than the slider teal
        constexpr uint32_t BTN_GOLD       = 0xFFA38E5A;      // btn gold
        constexpr uint32_t BTN_LIGHT      = 0xFF7BB3B3;      // lighter teal for lit top-bar btns
        constexpr uint32_t BTN_DIM_BORDER = 0xFF656667;      // unavailable btn border
        constexpr uint32_t BTN_DIM_TEXT   = 0xFF818384;      // unavailable btn text

        // Readout (preset bar text)
        constexpr uint32_t READOUT_BG     = BTN_BG;
        constexpr uint32_t READOUT_BORDER = BTN_BORDER;
        constexpr uint32_t READOUT_TEXT   = BTN_OFF_TEXT;

        // Graph cell
        constexpr uint32_t FRAC_BG        = SANE_ZONE_BG;    // graph cell fill
        constexpr uint32_t FRAC_TEXT      = BTN_OFF_TEXT;    // graph scale text

        // Text
        constexpr uint32_t LABEL          = BTN_OFF_TEXT;    // primary label text
        constexpr uint32_t LABEL_DIM      = 0xFF6B727B;      // dimmed/secondary text
        constexpr uint32_t SECTION_HDR    = BTN_OFF_TEXT;

        // Popup menus
        constexpr uint32_t MENU_BG           = BG;
        constexpr uint32_t MENU_BORDER       = SANE_ZONE_BG;
        constexpr uint32_t MENU_TEXT         = LABEL;
        constexpr uint32_t MENU_TEXT_UNAVAIL = BTN_DIM_TEXT;

        // Branding
        constexpr uint32_t BRAND_TEXT        = BTN_LIGHT;

        // Graph display
        constexpr uint32_t GRIDLINES         = 0xFF30363C;
        constexpr uint32_t DISPLAY_SHADERS   = 0xFFD9D9D9;   // use at ~10% opacity

        // Bell halo gradient centre
        constexpr uint32_t FREQ_BRIGHT       = SLIDER_FILL;  // use at 0.4 alpha
    }

    //==========================================================================
    // RIVER — cascade delay meter (Sane mode, spans all three columns)
    //==========================================================================
    constexpr int   RIVER_Y       = 197;       // top edge (below Feedback row bottom)
    constexpr int   RIVER_H       = 313;       // height: y=197 to y=510 (above Chan A)
    constexpr int   RIVER_NOTCH   = 15;        // px per cascade level at default scale
    constexpr float RIVER_TIME_MS = 3000.0f;   // 3 seconds per half-width

    //==========================================================================
    // FONT SIZES (at default 1400x820)
    //==========================================================================
    namespace Font
    {
        constexpr float TITLE_SIZE     = 47.3f;    // "Rhythm" / "Echo"       (30 * 1.26 * 1.25)
        constexpr float ROW_LABEL_SIZE = 25.5f;    // row labels              (22.1 * 1.15)
        constexpr float SUB_LABEL_SIZE = 17.4f;    // sub-labels, annotations (11 * 1.26 * 1.25)
        constexpr float FRAC_SIZE      = 18.9f;    // fraction cell text      (12 * 1.26 * 1.25)
        constexpr float FRAC_HDR_SIZE  = 15.8f;    // fraction header         (10 * 1.26 * 1.25)
        constexpr float READOUT_SIZE   = 20.5f;    // delay readout text      (13 * 1.26 * 1.25)
        constexpr float BTN_SIZE       = 19.0f;    // button text
        constexpr float BRAND_SIZE      = 17.4f;    // branding version line   (11 * 1.26 * 1.25)
        constexpr float BRAND_SMALL_SIZE = 11.0f;   // branding long lines — sized to fit 130px center column
        constexpr float LINK_SIZE      = 15.8f;    // link button "L"         (10 * 1.26 * 1.25)
    }

    //==========================================================================
    // FRACTIONS — exact values from PD hradio lists
    //==========================================================================
    namespace Frac
    {
        // Numerator: 13 cells
        constexpr int NUM_COUNT = 13;
        constexpr const char* numLabels[NUM_COUNT] = {
            "1", "2", "3", "4", "5", "6", "7", "8", "9", "12", "15", "16", "17"
        };
        constexpr int numDefaultIndex = 0;

        // Denominator: 11 main + empty + 4 primes = 16 cells
        constexpr int DEN_MAIN_COUNT  = 11;
        constexpr int DEN_PRIME_COUNT = 4;
        constexpr int DEN_TOTAL       = 15;

        constexpr const char* denMainLabels[DEN_MAIN_COUNT] = {
            "1", "2", "3", "4", "8", "12", "16", "27", "32", "48", "64"
        };
        constexpr const char* denPrimeLabels[DEN_PRIME_COUNT] = {
            "7", "11", "13", "17"
        };
        // Combined: 11 main + 1 empty separator + 4 primes = 16 cells
        constexpr int DEN_COMBINED_COUNT = 16;
        constexpr const char* denCombinedLabels[DEN_COMBINED_COUNT] = {
            "1", "2", "3", "4", "8", "12", "16", "27", "32", "48", "64",
            "",   // empty non-clickable separator
            "7", "11", "13", "17"
        };
        // Index of the empty separator cell (non-clickable)
        constexpr int DEN_SEPARATOR_INDEX = 11;
        constexpr int denDefaultIndex = 0;
    }

    //==========================================================================
    // CONTROL RANGES
    //==========================================================================
    namespace Range
    {
        // I/O gains (linear)
        constexpr float IN_DEFAULT  = 1.0f;
        constexpr float SC_DEFAULT  = 1.0f;
        constexpr float OUT_DEFAULT = 1.0f;

        // Dry/Wet
        constexpr float DW_MIN = 0.0f,   DW_MAX = 1.0f,    DW_DEFAULT = 0.5f;

        // Feedback
        constexpr float FB_MIN = 0.0f,   FB_MAX = 1.0f,    FB_DEFAULT = 0.33f;

        // XFeedback
        constexpr float XFB_MIN = 0.0f,  XFB_MAX = 0.9f,   XFB_DEFAULT = 0.0f;

        // Sensitivity
        constexpr float SN_MIN = 0.5f,   SN_MAX = 20.0f,   SN_DEFAULT = 5.0f;

        // Min Del (combined antichatter + comb, Issue #24)
        // Range matches antichatter: 0.5-200ms log scale, default 50ms.
        constexpr float MINDEL_MIN = 0.5f, MINDEL_MAX = 200.0f, MINDEL_DEFAULT = 25.0f;

        // Fade / Swell (FAFO)
        constexpr float FADE_MIN  = 3.0f,  FADE_MAX  = 200.0f, FADE_DEFAULT  = 20.0f;
        constexpr float SWELL_MIN = 3.0f,  SWELL_MAX = 200.0f, SWELL_DEFAULT = 20.0f;

        // SC / Output Filters
        constexpr float FILTER_MIN = 20.0f, FILTER_MAX = 20000.0f;
        constexpr float HP_DEFAULT = 20.0f, LP_DEFAULT = 20000.0f;

        // Slew speed
        constexpr float SLEW_MIN = 0.0f, SLEW_MAX = 1.0f, SLEW_DEFAULT = 0.0f;
        // Throw distance
        constexpr float THROW_MIN = 0.0f, THROW_MAX = 1.0f, THROW_DEFAULT = 0.0f;

        // Balance
        constexpr float BAL_MIN = -1.0f, BAL_MAX = 1.0f, BAL_DEFAULT = 0.0f;

        // Output gain
        constexpr float OUTGAIN_MIN = 0.0f, OUTGAIN_MAX = 2.0f, OUTGAIN_DEFAULT = 1.0f;
    }
}

// Short aliases used by all GUI components
namespace GC = GUIConstants::Color;
namespace GF = GUIConstants::Font;
namespace GR = GUIConstants::Range;
