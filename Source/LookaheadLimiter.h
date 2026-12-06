#pragma once

#include <juce_audio_basics/juce_audio_basics.h>

/**
    Brickwall-Limiter mit kurzem Lookahead (Kanäle gekoppelt, bis 2 Kanäle).

    Pro Sample:
      1. req[n]  = benötigte Verstärkung, damit die lauteste Kanal-Spitze genau die Ceiling erreicht (<= 1)
      2. h[n]    = Minimum von req über die letzten L Samples          (Lookahead-Fenster)
      3. env[n]  = h[n], wenn das tiefer ist (sofort), sonst Release Richtung h[n]
      4. g[n]    = Mittelwert von env über die letzten L Samples        (sanfter Einsatz statt Sprung)
      5. y[n]    = x[n - (L-1)] * g[n]

    Warum das nie über die Ceiling geht: Eine Spitze bei p braucht Verstärkung r. Für alle n in [p, p+L-1]
    liegt p im Fenster, also h[n] <= r und env[n] <= r. Der Mittelwert bei n = p+L-1 läuft genau über
    diese Samples, also g <= r - und genau dann wird die (um L-1 verzögerte) Spitze ausgegeben.
    Eine harte Begrenzung am Ende fängt Rundungsfehler ab.

    Latenz = L - 1 Samples. Audio-Thread: keine Allokation, keine Locks.
*/
class LookaheadLimiter
{
public:
    struct Settings
    {
        float inputGainDb = 0.0f;
        float ceilingDb = -1.0f;
        float releaseMs = 60.0f;
    };

    /** Allokiert für die größte Lookahead-Zeit. Nicht auf dem Audio-Thread aufrufen. */
    void prepare (double sampleRate, double maxLookaheadMs = 5.0);

    /** Lookahead in Millisekunden; wirksam ab dem nächsten process()-Aufruf (setzt den Zustand zurück). */
    void setLookaheadMs (double ms) noexcept;

    /** Lookahead in Samples für eine Zeit (so wie process() es anwenden wird). */
    int lookaheadSamplesFor (double ms) const noexcept;

    /** Latenz für die aktuell angeforderte Lookahead-Zeit. */
    int getLatencySamples() const noexcept    { return lookaheadSamplesFor (requestedLookaheadMs.load()) - 1; }

    void reset() noexcept;

    /** Verarbeitet an Ort und Stelle. numChannels 1 oder 2. */
    void process (float* const* channels, int numChannels, int numSamples, const Settings&) noexcept;

    // Anzeige (seit dem letzten Abholen): Spitzen linear, Gain Reduction in dB (positiv)
    float getAndResetInputPeak() noexcept     { return inputPeak.exchange (0.0f); }
    float getAndResetOutputPeak() noexcept    { return outputPeak.exchange (0.0f); }
    float getAndResetGainReductionDb() noexcept { return maxReductionDb.exchange (0.0f); }

    /** Wie oft die harte Sicherheitsgrenze mehr als Rundungsfehler abfangen musste (sollte immer 0 sein). */
    int getSafetyClampCount() const noexcept  { return safetyClamps.load(); }

private:
    void applyLookahead (int newL) noexcept;

    double sampleRate = 44100.0;
    int maxL = 1, L = 1;
    std::atomic<double> requestedLookaheadMs { 1.0 };

    // Verzögerung pro Kanal (Ringpuffer der Länge maxL)
    std::array<std::vector<float>, 2> delay;
    int delayPos = 0;

    // Monotone Warteschlange für das gleitende Minimum
    std::vector<float> dequeValue;
    std::vector<juce::int64> dequeIndex;
    int dequeHead = 0, dequeSize = 0;
    juce::int64 sampleIndex = 0;

    // Rechteckfilter (gleitender Mittelwert) über env
    std::vector<float> boxRing;
    int boxPos = 0;
    double boxSum = 1.0;

    float env = 1.0f;
    juce::SmoothedValue<float> inputGain { 1.0f };

    std::atomic<float> inputPeak { 0.0f }, outputPeak { 0.0f }, maxReductionDb { 0.0f };
    std::atomic<int> safetyClamps { 0 };
};
