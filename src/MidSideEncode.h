/*
  ==============================================================================
    MidSideEncode.h
    WayQ VST3 Plugin

    Input-side M/S fold, wraps the per-channel EQ. Converts a stereo L/R pair
    into Mid/Side before the two Filter instances run: Mid = (L+R)/2 feeds
    channel A's filter, Side = (L-R)/2 feeds channel B's filter. Submodule of
    the IO layer. DSP only, no GUI.

    Called only when M/S mode is on. Math matches RhythmEcho's sibling helper
    of the same name exactly, so both plugins agree on the convention.

    (c) 2026 Rich Rath / Way.Net
  ==============================================================================
*/

#pragma once

static inline void midSideEncode (float inL, float inR,
                                  float& outMid, float& outSide) noexcept
{
    outMid  = (inL + inR) * 0.5f;
    outSide = (inL - inR) * 0.5f;
}
