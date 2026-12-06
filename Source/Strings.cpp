// FH Vocal Limiter: Wörterbuch Englisch/Deutsch (Schlüssel, Englisch, Deutsch). Anleitung: FH Kit\I18N.md.
// Preset-Namen und -Kategorien: Schlüssel = bisheriger deutscher Name (steht so in Projekten), nie ändern.
#include "PbI18n.h"

const pb::i18n::Table& pb::i18n::pluginStrings()
{
    static const Table table {
        // Parameter (Host und Regler-Beschriftung)
        { "param.gain",      "Gain",       "Gain" },
        { "param.ceiling",   "Ceiling",    "Ceiling" },
        { "param.release",   "Release",    "Release" },
        { "param.lookahead", "Lookahead",  "Lookahead" },

        // Oberfläche
        { "label.gainReduction", "Gain Reduction", "Gain Reduction" },
        { "label.output",        "Output",         "Ausgang" },
        { "label.input",         "Input",          "Eingang" },

        // Tooltips
        { "tip.gain",      "Gain before the limiter. More gain = louder and more limiting.",
                           "Verstärkung vor dem Limiter. Mehr Gain = lauter und mehr Begrenzung." },
        { "tip.ceiling",   "Maximum output level. No sample goes above it.",
                           "Höchster Ausgangspegel. Kein Sample geht darüber." },
        { "tip.release",   "How fast the level comes back after a peak. Short = louder, but more prone to distortion.",
                           "Wie schnell die Lautstärke nach einer Spitze zurückkommt. Kurz = lauter, aber eher Verzerrung." },
        { "tip.lookahead", "Lookahead = latency. Longer = cleaner on hard peaks, shorter = less delay.",
                           "Vorlauf = Latenz. Länger = sauberer bei harten Spitzen, kürzer = weniger Verzögerung." },
        { "tip.meters",    "Level: input (after gain), gain reduction, output. The blue line is the ceiling.",
                           "Pegel: Eingang (nach Gain), Gain Reduction, Ausgang. Die blaue Linie ist die Ceiling." },

        // Preset-Kategorien (Gesang, Sprache, Kreativ kommen aus dem Kit)
        { "Rap",                 "Rap",                  "Rap" },
        { "Chor",                "Choir",                "Chor" },

        // Werks-Presets
        { "Nur die Spitzen",     "Peaks Only",           "Nur die Spitzen" },
        { "Natürlich begrenzt",  "Natural Limiting",     "Natürlich begrenzt" },
        { "Präsent im Mix",      "Present in the Mix",   "Präsent im Mix" },
        { "Dicht und laut",      "Dense and Loud",       "Dicht und laut" },
        { "Rap kontrolliert",    "Controlled Rap",       "Rap kontrolliert" },
        { "Rap auf Anschlag",    "Rap Maxed Out",        "Rap auf Anschlag" },
        { "Podcast sicher",      "Safe Podcast",         "Podcast sicher" },
        { "Sendefertig",         "Broadcast Ready",      "Sendefertig" },
        { "Backings bündeln",    "Tight Backings",       "Backings bündeln" },
        { "Pumpende Stimme",     "Pumping Voice",        "Pumpende Stimme" },
        { "Zerquetscht",         "Crushed",              "Zerquetscht" },
    };
    return table;
}
