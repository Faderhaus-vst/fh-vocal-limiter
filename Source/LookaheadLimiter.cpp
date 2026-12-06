#include "LookaheadLimiter.h"

using namespace juce;

void LookaheadLimiter::prepare (double newSampleRate, double maxLookaheadMs)
{
    sampleRate = newSampleRate;
    maxL = jmax (1, (int) std::ceil (maxLookaheadMs * 0.001 * sampleRate)) + 1;

    for (auto& d : delay)
        d.assign ((size_t) maxL, 0.0f);

    dequeValue.assign ((size_t) maxL + 1, 1.0f);
    dequeIndex.assign ((size_t) maxL + 1, 0);
    boxRing.assign ((size_t) maxL, 1.0f);

    inputGain.reset (sampleRate, 0.02);
    applyLookahead (lookaheadSamplesFor (requestedLookaheadMs.load()));
}

int LookaheadLimiter::lookaheadSamplesFor (double ms) const noexcept
{
    return jlimit (1, maxL, (int) std::round (ms * 0.001 * sampleRate) + 1);
}

void LookaheadLimiter::setLookaheadMs (double ms) noexcept
{
    requestedLookaheadMs = ms;
}

void LookaheadLimiter::reset() noexcept
{
    applyLookahead (L);
}

void LookaheadLimiter::applyLookahead (int newL) noexcept
{
    L = jlimit (1, maxL, newL);

    for (auto& d : delay)
        std::fill (d.begin(), d.end(), 0.0f);

    delayPos = 0;
    dequeHead = 0;
    dequeSize = 0;
    sampleIndex = 0;
    std::fill (boxRing.begin(), boxRing.end(), 1.0f);
    boxPos = 0;
    boxSum = (double) L;
    env = 1.0f;
}

void LookaheadLimiter::process (float* const* channels, int numChannels, int numSamples, const Settings& s) noexcept
{
    if (boxRing.empty() || numChannels <= 0)
        return;

    numChannels = jmin (numChannels, 2);

    if (const int wanted = lookaheadSamplesFor (requestedLookaheadMs.load()); wanted != L)
        applyLookahead (wanted);

    const float ceiling = Decibels::decibelsToGain (jmin (0.0f, s.ceilingDb));
    const auto releaseCoef = (float) std::exp (-1.0 / (jmax (1.0f, s.releaseMs) * 0.001 * sampleRate));
    inputGain.setTargetValue (Decibels::decibelsToGain (s.inputGainDb));

    const int capacity = maxL + 1;
    const int delaySamples = L - 1;
    float inPeak = 0.0f, outPeak = 0.0f, minGain = 1.0f;

    for (int i = 0; i < numSamples; ++i)
    {
        const float gIn = inputGain.getNextValue();

        // 1. Eingang + benötigte Verstärkung (Kanäle gekoppelt)
        float peak = 0.0f;
        float in[2] = { 0.0f, 0.0f };

        for (int ch = 0; ch < numChannels; ++ch)
        {
            in[ch] = channels[ch][i] * gIn;
            peak = jmax (peak, std::abs (in[ch]));
        }

        inPeak = jmax (inPeak, peak);
        const float req = peak > ceiling ? ceiling / peak : 1.0f;

        // 2. Gleitendes Minimum über die letzten L Werte (monotone Warteschlange)
        while (dequeSize > 0)
        {
            const int last = (dequeHead + dequeSize - 1) % capacity;
            if (dequeValue[(size_t) last] < req)
                break;
            --dequeSize;
        }

        {
            const int slot = (dequeHead + dequeSize) % capacity;
            dequeValue[(size_t) slot] = req;
            dequeIndex[(size_t) slot] = sampleIndex;
            ++dequeSize;
        }

        while (dequeIndex[(size_t) dequeHead] <= sampleIndex - L)
        {
            dequeHead = (dequeHead + 1) % capacity;
            --dequeSize;
        }

        const float h = dequeValue[(size_t) dequeHead];

        // 3. Sofort runter, langsam (Release) wieder hoch
        env = h < env ? h : h + releaseCoef * (env - h);

        // 4. Gleitender Mittelwert über L Samples
        boxSum += (double) env - (double) boxRing[(size_t) boxPos];
        boxRing[(size_t) boxPos] = env;
        boxPos = (boxPos + 1) % L;
        const float g = jmin (1.0f, (float) (boxSum / (double) L));
        minGain = jmin (minGain, g);

        // 5. Verzögertes Signal ausgeben (Verzögerung L-1), harte Sicherheitsgrenze
        for (int ch = 0; ch < numChannels; ++ch)
        {
            auto& d = delay[(size_t) ch];
            float delayed;

            if (delaySamples == 0)
            {
                delayed = in[ch];
            }
            else
            {
                const int readPos = (delayPos - delaySamples + maxL) % maxL;
                d[(size_t) delayPos] = in[ch];
                delayed = d[(size_t) readPos];
            }

            const float raw = delayed * g;
            if (std::abs (raw) > ceiling * 1.00001f)
                safetyClamps.fetch_add (1, std::memory_order_relaxed);

            const float y = jlimit (-ceiling, ceiling, raw);
            channels[ch][i] = y;
            outPeak = jmax (outPeak, std::abs (y));
        }

        delayPos = (delayPos + 1) % maxL;
        ++sampleIndex;

        // Rundungsdrift der laufenden Summe gelegentlich bereinigen
        if ((sampleIndex & 0xffff) == 0)
        {
            double exact = 0.0;
            for (int k = 0; k < L; ++k)
                exact += boxRing[(size_t) k];
            boxSum = exact;
        }
    }

    const auto updateMax = [] (std::atomic<float>& target, float value)
    {
        auto current = target.load();
        while (value > current && ! target.compare_exchange_weak (current, value)) {}
    };

    updateMax (inputPeak, inPeak);
    updateMax (outputPeak, outPeak);
    updateMax (maxReductionDb, -Decibels::gainToDecibels (minGain, -100.0f));
}
