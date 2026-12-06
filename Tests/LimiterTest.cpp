// Messprogramm für den DSP-Kern von Vocal Limiter.
// Exit-Code 0 = alle Prüfungen bestanden (läuft auch im Release-Workflow).

#include <juce_audio_basics/juce_audio_basics.h>
#include "../Source/LookaheadLimiter.h"

#include <cstdio>

using namespace juce;

namespace
{
    using Signal = std::array<std::vector<float>, 2>;

    void processInBlocks (LookaheadLimiter& lim, Signal& s, const LookaheadLimiter::Settings& settings)
    {
        const int sizes[] = { 437, 128, 512, 61, 1024, 300, 1 };
        size_t pos = 0;
        for (int i = 0; pos < s[0].size(); ++i)
        {
            const auto n = jmin ((size_t) sizes[i % 7], s[0].size() - pos);
            float* ch[2] = { s[0].data() + pos, s[1].data() + pos };
            lim.process (ch, 2, (int) n, settings);
            pos += n;
        }
    }

    float maxAbs (const Signal& s, size_t from = 0)
    {
        float m = 0.0f;
        for (auto& c : s)
            for (size_t i = from; i < c.size(); ++i)
                m = jmax (m, std::abs (c[i]));
        return m;
    }

    bool allOk = true;

    void check (bool ok, const String& what)
    {
        std::printf ("  [%s] %s\n", ok ? " OK " : "FAIL", what.toRawUTF8());
        allOk = allOk && ok;
    }

    /** Harte Testsignale: Sinus, Rauschen, plötzliche Einsätze, Einzel-Spitzen, ein Kanal allein laut. */
    std::vector<std::pair<String, Signal>> makeHotSignals (double sr)
    {
        std::vector<std::pair<String, Signal>> list;
        const auto len = (size_t) (sr * 3.0);
        Random rng (3);

        Signal sine, noise, bursts, spikes, oneSide;
        for (auto* s : { &sine, &noise, &bursts, &spikes, &oneSide })
            for (auto& c : *s) c.assign (len, 0.0f);

        for (size_t i = 0; i < len; ++i)
        {
            const auto t = (double) i / sr;
            sine[0][i] = sine[1][i] = (float) (4.0 * std::sin (MathConstants<double>::twoPi * 100.0 * t));
            noise[0][i] = (rng.nextFloat() * 2.0f - 1.0f) * 8.0f;
            noise[1][i] = (rng.nextFloat() * 2.0f - 1.0f) * 8.0f;

            // 50 ms Stille, dann schlagartig sehr laut (schlimmster Fall für einen Lookahead-Limiter)
            const bool on = std::fmod (t, 0.1) >= 0.05;
            bursts[0][i] = bursts[1][i] = on ? (float) (10.0 * std::sin (MathConstants<double>::twoPi * 2000.0 * t)) : 0.0f;

            oneSide[0][i] = (float) (6.0 * std::sin (MathConstants<double>::twoPi * 330.0 * t));
            oneSide[1][i] = (float) (0.1 * std::sin (MathConstants<double>::twoPi * 330.0 * t));
        }

        for (int k = 0; k < 400; ++k)
        {
            const auto p = (size_t) rng.nextInt ((int) len);
            spikes[0][p] = (k % 2 == 0 ? 100.0f : -100.0f);
            spikes[1][(p + 3) % len] = 50.0f;
        }

        list.push_back ({ "Sinus +12 dB", sine });
        list.push_back ({ "Rauschen +18 dB", noise });
        list.push_back ({ "Einsaetze aus Stille +20 dB", bursts });
        list.push_back ({ "Einzel-Spitzen +40 dB", spikes });
        list.push_back ({ "ein Kanal laut", oneSide });
        return list;
    }
}

int main()
{
    for (const double sr : { 44100.0, 48000.0, 96000.0 })
    {
        for (const double lookMs : { 0.1, 1.0, 5.0 })
        {
            std::printf ("\n=== %.0f Hz, Lookahead %.1f ms ===\n", sr, lookMs);

            LookaheadLimiter::Settings settings;
            settings.ceilingDb = -1.0f;
            settings.releaseMs = 60.0f;
            const float ceiling = Decibels::decibelsToGain (settings.ceilingDb);

            // ---------- 1. Latenz: leiser Impuls kommt unverändert, um die Latenz verschoben ----------
            {
                LookaheadLimiter lim;
                lim.setLookaheadMs (lookMs);
                lim.prepare (sr);
                const int latency = lim.getLatencySamples();

                Signal s;
                for (auto& c : s) c.assign (8000, 0.0f);
                s[0][1000] = 0.5f;
                processInBlocks (lim, s, settings);

                int found = -1;
                for (int i = 0; i < 8000; ++i)
                    if (s[0][(size_t) i] != 0.0f) { found = i; break; }

                std::printf ("Latenz: gemeldet %d Samples (%.2f ms), gemessen %d\n", latency, latency * 1000.0 / sr, found - 1000);
                check (found - 1000 == latency && s[0][(size_t) found] == 0.5f, "gemeldete Latenz = tatsaechliche Verzoegerung");
            }

            // ---------- 2. Unter der Schwelle: bitgenau unverändert ----------
            {
                LookaheadLimiter lim;
                lim.setLookaheadMs (lookMs);
                lim.prepare (sr);
                const auto latency = (size_t) lim.getLatencySamples();

                Random rng (11);
                Signal x;
                for (auto& c : x) { c.resize ((size_t) sr); for (auto& v : c) v = (rng.nextFloat() * 2.0f - 1.0f) * 0.25f; }
                auto y = x;
                processInBlocks (lim, y, settings);

                float err = 0.0f;
                for (int ch = 0; ch < 2; ++ch)
                    for (size_t i = 0; i + latency < x[0].size(); ++i)
                        err = jmax (err, std::abs (y[(size_t) ch][i + latency] - x[(size_t) ch][i]));

                check (err == 0.0f, "unter der Schwelle bitgenau unveraendert (Abweichung " + String (err) + ")");
            }

            // ---------- 3. Ceiling wird nie überschritten - durch die Regelung selbst ----------
            for (auto& [name, signal] : makeHotSignals (sr))
            {
                LookaheadLimiter lim;
                lim.setLookaheadMs (lookMs);
                lim.prepare (sr);
                auto y = signal;
                processInBlocks (lim, y, settings);

                const auto peak = maxAbs (y);
                bool finite = true;
                for (auto& c : y) for (auto v : c) finite = finite && std::isfinite (v);

                check (peak <= ceiling * 1.000001f && lim.getSafetyClampCount() == 0 && finite,
                       name + ": Spitze " + String (Decibels::gainToDecibels (peak), 2) + " dBFS, Sicherheitsgrenze "
                           + String (lim.getSafetyClampCount()) + "x");
            }

            // ---------- 4. Nicht zu stark: Sinus 6 dB über der Ceiling landet nah an der Ceiling ----------
            {
                LookaheadLimiter lim;
                lim.setLookaheadMs (lookMs);
                lim.prepare (sr);
                Signal s;
                for (auto& c : s)
                {
                    c.resize ((size_t) (sr * 2.0));
                    for (size_t i = 0; i < c.size(); ++i)
                        c[i] = (float) (2.0 * ceiling * std::sin (MathConstants<double>::twoPi * 440.0 * (double) i / sr));
                }
                processInBlocks (lim, s, settings);
                const auto settled = maxAbs (s, (size_t) sr);
                const auto belowDb = Decibels::gainToDecibels (ceiling) - Decibels::gainToDecibels (settled);
                std::printf ("Dauersinus +6 dB: Ausgang %.2f dB unter der Ceiling\n", belowDb);
                check (belowDb < 0.5f, "dauerhaft lautes Signal nutzt die Ceiling aus (< 0,5 dB darunter)");
            }

            // ---------- 5. Release: nach einem lauten Stück wieder unverändert ----------
            {
                LookaheadLimiter lim;
                lim.setLookaheadMs (lookMs);
                lim.prepare (sr);
                Signal s;
                const auto n = (size_t) (sr * 1.5);
                for (auto& c : s)
                {
                    c.assign (n, 0.0f);
                    for (size_t i = 0; i < n; ++i)
                    {
                        const double amp = i < (size_t) (sr * 0.5) ? 4.0 : 0.25;
                        c[i] = (float) (amp * std::sin (MathConstants<double>::twoPi * 220.0 * (double) i / sr));
                    }
                }
                processInBlocks (lim, s, settings);
                const auto tail = maxAbs (s, (size_t) (sr * 1.2));
                check (std::abs (tail - 0.25f) < 0.01f, "nach 60 ms Release wieder volle Lautstaerke (Spitze " + String (tail, 3) + ")");
            }
        }
    }

    std::printf ("\n%s\n", allOk ? "ALLE PRUEFUNGEN BESTANDEN" : "MINDESTENS EINE PRUEFUNG FEHLGESCHLAGEN");
    return allOk ? 0 : 1;
}
