/*
  ==============================================================================
    MidSideDecode.h
    WayQ VST3 Plugin

    Output-side M/S unfold, wraps the per-channel EQ. Converts the two
    Filter instances' output from Mid/Side back to L/R: L = M'+S', R = M'-S'.
    Submodule of the IO layer. DSP only, no GUI.

    Called only when M/S mode is on. Math matches RhythmEcho's sibling helper
    of the same name exactly, so both plugins agree on the convention.

    (c) 2026 Rich Rath / Way.Net
  ==============================================================================
*/

#pragma once

static inline void midSideDecode (float inMid, float inSide,
                                  float& outL, float& outR) noexcept
{
    outL = inMid + inSide;
    outR = inMid - inSide;
}
