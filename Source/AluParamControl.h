#pragma once

// Spalte der Reglerzeile im Alu-Design v2 für die Vocal-Plugins ohne FH Kit (Vocal Limiter, Vocal Compressor,
// Vocal Gate, Vocal Denoise) - in allen vier gleich halten. Macht, was pb::ParamControl im Kit tut (Label mit Symbol,
// Bauteil aus design/AluControls.h, Werteanzeige, Automation, Doppelklick = Standard, Sprachwechsel), aber an einem
// beliebigen AudioProcessorValueTreeState statt an einem pb::Processor.
// Farben nur aus dem Alu-Theme (AluLookAndFeel des Fensters) und der Plugin-Farbe pc.

#include <juce_audio_processors/juce_audio_processors.h>
#include "AluControls.h"
#include "PbI18n.h"

namespace vocal
{
    class AluParamControl : public juce::Component,
                            private juce::AudioProcessorParameter::Listener,
                            private juce::AsyncUpdater
    {
    public:
        enum class Widget { knob, fader, mini, key, flatKey, switcher };
        using Function = ds::alu::Function;

        /** function: Funktion des Drehreglers (§6.7); none = aus dem Namen des Parameters. */
        AluParamControl (juce::AudioProcessorValueTreeState&, const juce::String& parameterId, Widget,
                         std::optional<Function> function = {});
        ~AluParamControl() override;

        const juce::String& getParameterId() const   { return id; }
        Widget getWidget() const                       { return widget; }
        juce::Slider* getSlider() const                { return slider.get(); }

        /** Feste Breite (Taster, flache Taste, Fader, Wahlschalter) oder 0 = flexible Spalte. */
        int getFixedWidth() const;
        int getColumnWidth (int flexibleWidth) const   { const int f = getFixedWidth(); return f > 0 ? f : flexibleWidth; }

        /** Inaktiv: 45 %, entsättigt, nicht bedienbar (§2, 7b). */
        void setActive (bool);

        /** Texte neu (Sprachwechsel). */
        void updateTexts();

        void paint (juce::Graphics&) override;
        void resized() override;

    private:
        void parameterValueChanged (int, float) override  { triggerAsyncUpdate(); }
        void parameterGestureChanged (int, bool) override {}
        void handleAsyncUpdate() override;
        juce::String caption() const;

        juce::AudioProcessorValueTreeState& state;
        juce::String id;
        Widget widget;
        Function function = Function::none;
        juce::RangedAudioParameter* parameter = nullptr;

        std::unique_ptr<ds::AluSlider> slider;
        std::unique_ptr<juce::ToggleButton> toggle;
        std::unique_ptr<ds::AluSwitch> switcher;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAttachment;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAttachment;

        JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (AluParamControl)
    };

    /** Eine Spalte der Reglerzeile: ein Bauteil, zwei Mini-Slider übereinander, gestapelte flache Tasten (7b)
        oder eine Naht (vor Mix, 16 px). */
    struct RowItem
    {
        std::vector<AluParamControl*> controls;
        bool seam = false;
    };

    /** Reihe wie im Kit-Editor (§6.1): feste Breiten (Taster, Fader, Wahlschalter, flache Tasten), übrige Spalten
        gleich breit (92-112 px), Reihe zentriert. Gibt die Nähte zurück (zum Zeichnen mit drawVerticalSeam). */
    std::vector<juce::Rectangle<float>> layoutRow (const std::vector<RowItem>&, int left, int width, int top);

    /** Kopf-Extras (7b): Label + Mulde mit Wert (z.B. GR, Latenz); rechtsbündig bis right, gibt den linken Rand zurück. */
    float drawHeadReadout (juce::Graphics&, float right, float width, const juce::String& caption, const juce::String& value,
                           const ds::AluTheme&);
    float headReadoutWidth (float wellWidth, const juce::String& caption);

    /** Kopf (§6.1): Platte, Naht, Kennstreifen, "FH Name". */
    void paintHead (juce::Graphics&, ds::AluLookAndFeel&, juce::Rectangle<int> bounds, const juce::String& name);
    float headTitleWidth (const juce::String& name);
}
