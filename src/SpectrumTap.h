/*
  ==============================================================================
    SpectrumTap.h
    WayQ — lock-free audio→GUI spectrum feed.

    The processor owns two of these: one tapping the signal as it enters the
    plugin, one as it leaves. The audio thread mono-sums each block into a
    capture fifo (a single relaxed flag check per block when disabled, so the
    tap is free while its viewer button is off). When the fifo fills, the
    frame is handed to the GUI through a ready flag — the classic JUCE
    analyser pattern: the flag serialises access to the frame buffer, no
    locks on the audio thread.

    The GUI timer calls update(), which windows + FFTs the latest frame and
    maintains a per-bin smoothed dB curve: instant attack, timed release, and
    a decay to silence when the host transport stops delivering frames.

    (c) 2026 Rich Rath / Way.Net
  ==============================================================================
*/

#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>
#include <array>
#include <atomic>
#include <cstring>

class SpectrumTap
{
public:
    static constexpr int   fftOrder = 11;
    static constexpr int   fftSize  = 1 << fftOrder;   // 2048 samples per frame
    static constexpr int   numBins  = fftSize / 2;
    static constexpr float minDb    = -90.0f;          // display floor

    SpectrumTap() { smoothedDb_.fill (minDb); }   // start at the floor, not 0 dB

    // GUI writes, audio reads. Toggle on via reset()+enable so a stale frame
    // from the previous session never flashes up.
    std::atomic<bool> enabled { false };

    // Audio thread: mono-sum the block into the capture fifo.
    void push (const juce::AudioBuffer<float>& buf)
    {
        if (! enabled.load (std::memory_order_relaxed))
            return;

        const int   nCh  = buf.getNumChannels();
        const int   n    = buf.getNumSamples();
        const float norm = nCh > 1 ? 1.0f / (float) nCh : 1.0f;

        for (int i = 0; i < n; ++i)
        {
            float s = 0.0f;
            for (int c = 0; c < nCh; ++c)
                s += buf.getSample (c, i);
            pushSample (s * norm);
        }
    }

    // Message thread only — call before setting enabled=true.
    void reset()
    {
        smoothedDb_.fill (minDb);
        fifoIndex_ = 0;
        frameReady_.store (false, std::memory_order_release);
    }

    // Message thread, from the GUI timer. Folds any fresh FFT frame into the
    // smoothed curve; with no fresh frame (transport stopped) the curve decays
    // to the floor. Returns true if the curve changed (repaint worthwhile).
    bool update()
    {
        const bool fresh = frameReady_.load (std::memory_order_acquire);
        if (fresh)
        {
            window_.multiplyWithWindowingTable (fftData_.data(), fftSize);
            fft_.performFrequencyOnlyForwardTransform (fftData_.data());
            frameReady_.store (false, std::memory_order_release);
        }

        // Instant attack; ~45 dB/s release at the 30 Hz GUI tick.
        constexpr float releasePerTick = 1.5f;
        bool changed = false;

        for (int b = 0; b < numBins; ++b)
        {
            const float target = fresh
                ? juce::Decibels::gainToDecibels (
                      fftData_[(size_t) b] * (2.0f / (float) fftSize), minDb)
                : minDb;

            float& s = smoothedDb_[(size_t) b];
            const float next = target >= s ? target
                                           : juce::jmax (target, s - releasePerTick);
            if (next != s) { s = next; changed = true; }
        }
        return changed;
    }

    // Message thread: smoothed dB per bin, [minDb .. 0].
    const float* data() const { return smoothedDb_.data(); }

private:
    void pushSample (float s)
    {
        fifo_[(size_t) fifoIndex_] = s;
        if (++fifoIndex_ == fftSize)
        {
            fifoIndex_ = 0;
            if (! frameReady_.load (std::memory_order_acquire))
            {
                std::memcpy (fftData_.data(), fifo_.data(), sizeof (float) * fftSize);
                frameReady_.store (true, std::memory_order_release);
            }
        }
    }

    juce::dsp::FFT fft_ { fftOrder };
    juce::dsp::WindowingFunction<float> window_ {
        (size_t) fftSize, juce::dsp::WindowingFunction<float>::hann };

    std::array<float, fftSize>     fifo_ {};
    std::array<float, fftSize * 2> fftData_ {};      // FFT works in place, needs 2×
    std::array<float, numBins>     smoothedDb_ {};
    int fifoIndex_ = 0;
    std::atomic<bool> frameReady_ { false };
};
