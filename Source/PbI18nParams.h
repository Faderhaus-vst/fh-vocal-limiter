#pragma once

// Gemeinsam in den Plugins ohne FH Kit (Vocal Compressor, Vocal Gate, Vocal Limiter, Vocal Denoise, Microwave) - in
// allen fünf gleich halten. Macht für eigene Parameter, was im FH Kit kit/PbPlugin.* tut (I18N.md):
// Name, Einheit, Auswahl-Einträge und An/Aus sind Schlüssel des Wörterbuchs, der Host bekommt sie in der aktuellen
// Sprache. IDs, Reihenfolge der Auswahl und gespeicherte Werte bleiben unverändert.

#include <juce_audio_processors/juce_audio_processors.h>
#include "PbI18n.h"

namespace pb
{
    /** Parameterklasse mit übersetztem Namen und Einheit (wie pb::Translated im Kit), z.B.
        std::make_unique<pb::Translated<juce::AudioParameterFloat>> (juce::ParameterID { "ratio", 1 }, "param.ratio", ...). */
    template <typename Base>
    struct Translated : Base
    {
        using Base::Base;
        juce::String getName (int maximumStringLength) const override  { return tr (this->name).substring (0, maximumStringLength); }
        juce::String getLabel() const override                         { return tr (this->label); }
    };

    /** Auswahl-Einträge als Schlüssel: Anzeige in der aktuellen Sprache, Eingaben in beiden Sprachen erkannt. */
    inline juce::AudioParameterChoiceAttributes translatedChoices (const juce::StringArray& choices)
    {
        return juce::AudioParameterChoiceAttributes()
            .withStringFromValueFunction ([choices] (int index, int maximumLength)
            {
                const auto text = tr (choices[index]);
                return maximumLength > 0 ? text.substring (0, maximumLength) : text;
            })
            .withValueFromStringFunction ([choices] (const juce::String& text)
            {
                const auto t = text.trim();
                for (int i = 0; i < choices.size(); ++i)
                    if (t.equalsIgnoreCase (choices[i])
                        || t.equalsIgnoreCase (i18n::lookup (choices[i], Language::english))
                        || t.equalsIgnoreCase (i18n::lookup (choices[i], Language::german)))
                        return i;
                return juce::jlimit (0, choices.size() - 1, t.getIntValue());
            });
    }

    /** Schalter: "On"/"Off" bzw. "An"/"Aus" (Kit-Schlüssel kit.on / kit.off). */
    inline juce::AudioParameterBoolAttributes translatedOnOff()
    {
        return juce::AudioParameterBoolAttributes()
            .withStringFromValueFunction ([] (bool v, int) { return tr (v ? "kit.on" : "kit.off"); })
            .withValueFromStringFunction ([] (const juce::String& text)
            {
                const auto t = text.trim().toLowerCase();
                for (auto l : { Language::english, Language::german })
                {
                    if (t == i18n::lookup ("kit.on", l).toLowerCase())   return true;
                    if (t == i18n::lookup ("kit.off", l).toLowerCase())  return false;
                }
                return t == "true" || t == "yes" || t.getIntValue() != 0;
            });
    }

    /** Programmname für den Host: "Kategorie - Name" in der aktuellen Sprache (Schlüssel bleiben gespeichert). */
    inline juce::String programName (const juce::String& categoryKey, const juce::String& nameKey)
    {
        return categoryKey.isNotEmpty() ? tr (categoryKey) + " - " + tr (nameKey) : tr (nameKey);
    }

    /** Im Processor als Member: meldet dem Host nach einem Sprachwechsel neue Parameter- und Programmnamen. */
    class HostLanguageUpdate : private i18n::Listener
    {
    public:
        explicit HostLanguageUpdate (juce::AudioProcessor& p) : processor (p) {}

    private:
        void languageChanged() override
        {
            processor.updateHostDisplay (juce::AudioProcessor::ChangeDetails().withParameterInfoChanged (true)
                                                                              .withProgramChanged (true));
        }

        juce::AudioProcessor& processor;
    };
}
