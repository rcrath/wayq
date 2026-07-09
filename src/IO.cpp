#include "IO.h"
#include "MidSideEncode.h"
#include "MidSideDecode.h"

static void applyParamsToChannel (Filter& filter,
                                   juce::AudioProcessorValueTreeState& apvts,
                                   const char* hpId,  const char* hpQId,
                                   const char* midFId, const char* midGId, const char* midQId,
                                   const char* lpId,  const char* lpQId,
                                   const char* bassTiltFId, const char* bassTiltGId,
                                   const char* trebTiltFId, const char* trebTiltGId,
                                   const char* eqModeXId)
{
    filter.setHpFreq       (*apvts.getRawParameterValue (hpId));
    filter.setHpQ          (*apvts.getRawParameterValue (hpQId));
    filter.setMidFreq      (*apvts.getRawParameterValue (midFId));
    filter.setMidGain      (*apvts.getRawParameterValue (midGId));
    filter.setMidQ         (*apvts.getRawParameterValue (midQId));
    filter.setLpFreq       (*apvts.getRawParameterValue (lpId));
    filter.setLpQ          (*apvts.getRawParameterValue (lpQId));
    filter.setBassTiltFreq (*apvts.getRawParameterValue (bassTiltFId));
    filter.setBassTiltGain (*apvts.getRawParameterValue (bassTiltGId));
    filter.setTrebTiltFreq (*apvts.getRawParameterValue (trebTiltFId));
    filter.setTrebTiltGain (*apvts.getRawParameterValue (trebTiltGId));
    filter.setModeX        (*apvts.getRawParameterValue (eqModeXId) > 0.5f);
}

void IO::prepare (double sr, juce::AudioProcessorValueTreeState&)
{
    sr_ = static_cast<float> (sr);
    filterL_.prepare (sr_);
    filterR_.prepare (sr_);
}

void IO::reset()
{
    filterL_.reset();
    filterR_.reset();
}

void IO::processBlock (juce::AudioBuffer<float>& buffer,
                       juce::AudioProcessorValueTreeState& apvts)
{
    applyParamsToChannel (filterL_, apvts,
        "outHpA", "outHpQA", "outMidFA", "outMidGA", "outMidQA",
        "outLpA", "outLpQA",
        "outBassTiltFA", "outBassTiltGA", "outTrebTiltFA", "outTrebTiltGA",
        "outEqModeXA");
    filterL_.setDelta (static_cast<int> (*apvts.getRawParameterValue ("outDeltaA")));

    applyParamsToChannel (filterR_, apvts,
        "outHpB", "outHpQB", "outMidFB", "outMidGB", "outMidQB",
        "outLpB", "outLpQB",
        "outBassTiltFB", "outBassTiltGB", "outTrebTiltFB", "outTrebTiltGB",
        "outEqModeXB");
    filterR_.setDelta (static_cast<int> (*apvts.getRawParameterValue ("outDeltaB")));

    const int numSamples  = buffer.getNumSamples();
    const int numChannels = buffer.getNumChannels();

    auto* L = (numChannels > 0) ? buffer.getWritePointer (0) : nullptr;
    auto* R = (numChannels > 1) ? buffer.getWritePointer (1) : nullptr;

    // M/S mode: encode L/R to Mid/Side before the per-channel EQ (channel A
    // EQs the mid, channel B the side), decode back to L/R after. Off = the
    // plain stereo path, byte-for-byte as before. Only meaningful with both
    // channels present.
    const bool msMode = (L != nullptr && R != nullptr)
                         && *apvts.getRawParameterValue ("msMode") > 0.5f;

    // Mix — dry/EQ'd blend (L/R mode) or mid/side balance (M/S mode). Read
    // once per block, matching the once-per-block param reads above.
    const float m = *apvts.getRawParameterValue ("mix");
    const float g = juce::Decibels::decibelsToGain (12.0f * juce::jmin (m, 1.0f - m));

    for (int i = 0; i < numSamples; ++i)
    {
        if (msMode)
        {
            float inA = 0.0f, inB = 0.0f;
            midSideEncode (L[i], R[i], inA, inB);

            float outA = 0.0f, outB = 0.0f;
            filterL_.processSample (inA, true, outA);
            filterR_.processSample (inB, true, outB);

            // Scale the filtered mid/side before decode — no dry blend here.
            outA *= g * (1.0f - m);
            outB *= g * m;

            midSideDecode (outA, outB, L[i], R[i]);
        }
        else
        {
            // L/R mode (and mono fallback, applied per available channel):
            // dry/EQ'd blend with flat level across the mix travel.
            if (L)
            {
                const float dL = L[i];
                float outA = 0.0f;
                filterL_.processSample (dL, true, outA);
                L[i] = g * ((1.0f - m) * dL + m * outA);
            }
            if (R)
            {
                const float dR = R[i];
                float outB = 0.0f;
                filterR_.processSample (dR, true, outB);
                R[i] = g * ((1.0f - m) * dR + m * outB);
            }
        }
    }
}
