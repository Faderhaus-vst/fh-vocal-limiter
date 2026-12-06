#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "DesignSystem.h"
#include "AluLookAndFeel.h"
#include "AluParamControl.h"

//==============================================================================
/** Anzeige in einer dunklen Mulde (Designschema Alu §6.6). Grund, Raster und Glasreflex werden gecacht,
    pro Bild wird nur der Inhalt gezeichnet. Farben nur aus dem Alu-Theme oder der Plugin-Farbe pc. */
class WellDisplay : public juce::Component,
                    public juce::SettableTooltipClient
{
public:
    /** Vom Editor bei Theme-Wechsel aufgerufen. */
    void setLook (bool isDark, juce::Colour pluginColour);

    void paint (juce::Graphics&) override;
    void resized() override { background = {}; }

protected:
    const ds::AluTheme& theme() const { return ds::AluTheme::get (dark); }
    void invalidateBackground() { background = {}; repaint(); }

    /** Statischer Teil (Raster, Skala) - gecacht. */
    virtual void paintBackground (juce::Graphics&, juce::Rectangle<float> well, const ds::AluTheme&, juce::Colour pc) = 0;
    /** Bewegter Inhalt, auf die Mulde geclippt. */
    virtual void paintContent (juce::Graphics&, juce::Rectangle<float> well, const ds::AluTheme&, juce::Colour pc) = 0;

private:
    bool dark = false;
    juce::Colour lookColour = ds::AluTheme::aluIndigo();
    juce::Image background, overlay;
    float cachedScale = 0.0f;
};

//==============================================================================
/** Drei Pegelmeter in einer Mulde: Eingang, Gain Reduction (von oben, in pc), Ausgang - mit Haltewert
    und Ceiling-Linie. */
class MeterDisplay : public WellDisplay
{
public:
    enum Index { in, gr, out };

    /** value: Pegel in dBFS bzw. Gain Reduction in dB (positiv). */
    void push (Index, float value, double dt);
    void setCeilingDb (float db);

    static constexpr float minDb = -48.0f, maxReductionDb = 24.0f;

protected:
    void paintBackground (juce::Graphics&, juce::Rectangle<float>, const ds::AluTheme&, juce::Colour) override;
    void paintContent (juce::Graphics&, juce::Rectangle<float>, const ds::AluTheme&, juce::Colour) override;

private:
    juce::Rectangle<float> barArea (int index) const;
    float levelProportion (int index, float value) const;

    struct Meter { float shown = 0.0f, hold = 0.0f; double holdAge = 0.0; };
    std::array<Meter, 3> meters {};
    float ceilingDb = -1.0f;
};

//==============================================================================
/** Verlauf der letzten ~5 s auf einer dB-Skala: Eingang (nach Gain) und Ausgang als Flächen von unten,
    Gain Reduction von oben, dazu die Ceiling-Linie - so sieht man, was reinkommt und wie viel abgeschnitten wird. */
class LevelHistory : public WellDisplay
{
public:
    void push (float inputDb, float outputDb, float reductionDb);
    void setCeilingDb (float db);

    static constexpr float topDb = 6.0f, bottomDb = -30.0f;   // über 0 dB Platz, damit man sieht, was über dem Ceiling ankommt

protected:
    void paintBackground (juce::Graphics&, juce::Rectangle<float>, const ds::AluTheme&, juce::Colour) override;
    void paintContent (juce::Graphics&, juce::Rectangle<float>, const ds::AluTheme&, juce::Colour) override;

private:
    juce::Rectangle<float> plotArea() const;
    float yForLevel (float db) const;
    float yForReduction (float db) const;

    static constexpr int length = 150;
    std::array<float, length> input {}, output {}, reduction {};
    int writePos = 0;
    float ceilingDb = -1.0f;
};

//==============================================================================
class VocalLimiterEditor : public juce::AudioProcessorEditor,
                           private juce::Timer,
                           private pb::i18n::Listener
{
public:
    explicit VocalLimiterEditor (VocalLimiterProcessor&);
    ~VocalLimiterEditor() override;

    void paint (juce::Graphics&) override;
    void resized() override;

    /** Plugin-Farbe pc (Designschema Alu §4): Himmelblau, Kontrast >= 4,5 : 1 auf #121417. */
    static juce::Colour pluginColour() { return juce::Colour (0xFF38BDF8); }

private:
    void timerCallback() override;
    void updateReadouts (float reductionDb);
    void themeChanged();
    void languageChanged() override;

    /** Kopf rechts (7b): GR-Anzeige und Latenz-Mulde, kein Bypass. Gibt den linken Rand der Extras zurück. */
    float paintHeadExtras (juce::Graphics*) const;

    VocalLimiterProcessor& processor;
    ds::AluLookAndFeel lookAndFeel;
    juce::TooltipWindow tooltips { this, 500 };
    pb::PresetBar presetBar { processor.presets() };

    // Die Sprache wählt der Nutzer in Faderhaus (%APPDATA%\Faderhaus\settings.json) - kein Sprachknopf im Kopf
    bool compactLatency = false;   // unter 700 px Fensterbreite nur die Mulde ohne "LATENZ" (§6.12)

    MeterDisplay meters;
    LevelHistory history;

    // Reglerzeile (7b): Gain, Ceiling (Schwelle), Release, Lookahead
    juce::OwnedArray<vocal::AluParamControl> controls;

    juce::String latencyText { "0 ms" }, reductionText { "0.0 dB" };
    double lastTime = 0.0;
    float reductionReadout = 0.0f;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (VocalLimiterEditor)
};
