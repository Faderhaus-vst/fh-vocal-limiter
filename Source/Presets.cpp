#include "PluginProcessor.h"

// Werks-Presets (Aufbau wie FH Kit / FH Microwave): Kategorie nach Einsatz, je Kategorie von zurückhaltend
// über die Arbeitseinstellung bis extrem. Nur Abweichungen vom Standard (Gain 0 dB, Ceiling −1 dBFS,
// Release 60 ms, Lookahead 1 ms), Werte in Anzeige-Einheiten.
std::vector<pb::Preset> VocalLimiterProcessor::getFactoryPresets()
{
    return {
        { "Gesang", "Nur die Spitzen",            { { "release", 80 },  { "lookahead", 1.5f } } },
        { "Gesang", "Natürlich begrenzt",    { { "gain", 3 },  { "release", 100 }, { "lookahead", 1.5f } } },
        { "Gesang", "Präsent im Mix",        { { "gain", 6 },  { "release", 50 } } },
        { "Gesang", "Dicht und laut",             { { "gain", 10 }, { "release", 25 },  { "lookahead", 0.8f } } },

        { "Rap", "Rap kontrolliert",              { { "gain", 4 },  { "release", 40 },  { "lookahead", 0.8f } } },
        { "Rap", "Rap auf Anschlag",              { { "gain", 9 },  { "ceiling", -0.5f }, { "release", 15 }, { "lookahead", 0.4f } } },

        { "Sprache", "Podcast sicher",  { { "gain", 2 },  { "ceiling", -2 },  { "release", 150 }, { "lookahead", 3 } } },
        { "Sprache", "Sendefertig",     { { "gain", 6 },  { "ceiling", -1.5f }, { "release", 120 }, { "lookahead", 2.5f } } },

        { "Chor", "Backings bündeln", { { "gain", 4 }, { "ceiling", -3 }, { "release", 120 }, { "lookahead", 2 } } },

        { "Kreativ", "Pumpende Stimme",           { { "gain", 14 }, { "release", 250 }, { "lookahead", 0.5f } } },
        { "Kreativ", "Zerquetscht",               { { "gain", 18 }, { "release", 8 },   { "lookahead", 0.2f } } },
    };
}
