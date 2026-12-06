#include "AluParamControl.h"

using namespace juce;

namespace vocal
{
    namespace m = ds::aluMetrics;
    namespace alu = ds::alu;

    namespace
    {
        /** Funktion aus dem Schlüssel des Namens und seinen Texten in beiden Sprachen (wie im FH Kit). */
        alu::Function functionFor (const AudioProcessorParameter& p)
        {
            String key = p.getName (100);
            if (auto* w = dynamic_cast<const AudioProcessorParameterWithID*> (&p))
                key = w->name;
            StringArray names { key };
            for (auto l : { pb::Language::english, pb::Language::german })
                names.add (pb::i18n::lookup (key, l));
            if (key.startsWith ("param."))
                names.add (key.fromFirstOccurrenceOf ("param.", false, false));
            for (auto& n : names)
                if (auto f = alu::functionForName (n.trim().toLowerCase()); f != alu::Function::none)
                    return f;
            return alu::Function::none;
        }
    }

    AluParamControl::AluParamControl (AudioProcessorValueTreeState& s, const String& parameterId, Widget w,
                                      std::optional<Function> f)
        : state (s), id (parameterId), widget (w)
    {
        parameter = state.getParameter (id);
        jassert (parameter != nullptr);   // ID gibt es nicht
        if (parameter == nullptr)
            return;

        function = f.has_value() ? *f : functionFor (*parameter);
        if (widget == Widget::fader && ! f.has_value())
            function = Function::gain;

        const auto addFocusable = [this] (Component& c)
        {
            c.setWantsKeyboardFocus (true);
            c.setMouseClickGrabsKeyboardFocus (false);   // Fokusring nur bei Tastatur (Tab)
            addAndMakeVisible (c);
        };

        switch (widget)
        {
            case Widget::knob:
            case Widget::fader:
            case Widget::mini:
            {
                slider = std::make_unique<ds::AluSlider> (Slider::RotaryHorizontalVerticalDrag, Slider::TextBoxBelow);
                if (widget == Widget::fader)
                {
                    alu::setFader (*slider);
                    slider->setTextBoxStyle (Slider::TextBoxBelow, false, m::faderReadoutW, m::readoutH);
                }
                else if (widget == Widget::mini)
                {
                    alu::setMini (*slider);
                    slider->onValueChange = [this] { repaint(); };
                }
                else
                {
                    slider->setRotaryParameters (m::rotaryStart, m::rotaryEnd, true);
                    slider->setTextBoxStyle (Slider::TextBoxBelow, false, m::readoutW, m::readoutH);
                }
                alu::setFunction (*slider, function);
                sliderAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (state, id, *slider);
                // Eingaben mit echtem Minus (U+2212) annehmen
                slider->valueFromTextFunction = [ranged = parameter] (const String& text)
                {
                    return (double) ranged->convertFrom0to1 (ranged->getValueForText (alu::withAsciiMinus (text)));
                };
                slider->setDoubleClickReturnValue (true, (double) parameter->convertFrom0to1 (parameter->getDefaultValue()));
                addFocusable (*slider);
                break;
            }
            case Widget::key:
            case Widget::flatKey:
            {
                toggle = std::make_unique<ToggleButton>();
                if (widget == Widget::key) alu::setKey (*toggle);
                else                       alu::setFlatKey (*toggle);
                buttonAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (state, id, *toggle);
                addFocusable (*toggle);
                break;
            }
            case Widget::switcher:
            {
                switcher = std::make_unique<ds::AluSwitch>();
                switcher->onChange = [this] (int i)
                {
                    parameter->beginChangeGesture();
                    parameter->setValueNotifyingHost (parameter->convertTo0to1 ((float) i));
                    parameter->endChangeGesture();
                };
                addAndMakeVisible (*switcher);
                break;
            }
        }

        parameter->addListener (this);
        updateTexts();
    }

    AluParamControl::~AluParamControl()
    {
        cancelPendingUpdate();
        if (parameter != nullptr)
            parameter->removeListener (this);
    }

    String AluParamControl::caption() const
    {
        return parameter != nullptr ? parameter->getName (40) : String();
    }

    void AluParamControl::updateTexts()
    {
        if (parameter == nullptr) return;
        if (toggle != nullptr)
            toggle->setButtonText (caption());
        if (switcher != nullptr)
            if (auto* choice = dynamic_cast<AudioParameterChoice*> (parameter))
            {
                StringArray texts;
                for (auto& key : choice->choices)
                    texts.add (pb::tr (key));
                switcher->setOptions (texts);
            }
        if (slider != nullptr)
            slider->updateText();   // Einheit in der neuen Sprache
        handleAsyncUpdate();
        resized();
        repaint();
    }

    void AluParamControl::handleAsyncUpdate()
    {
        if (parameter == nullptr) return;
        if (switcher != nullptr)
            switcher->setSelectedIndex (roundToInt (parameter->convertFrom0to1 (parameter->getValue())));
        repaint();
    }

    void AluParamControl::setActive (bool active)
    {
        if (isEnabled() == active) return;
        setEnabled (active);
        repaint();
    }

    int AluParamControl::getFixedWidth() const
    {
        const auto text = caption();
        switch (widget)
        {
            case Widget::key:      return alu::keyColumnWidth (text);
            case Widget::flatKey:  return alu::flatKeyWidth (text) + 12;
            case Widget::fader:    return m::faderColW;
            case Widget::switcher: return jmax (roundToInt (alu::captionWidth (text, function)) + 8, switcher->getIdealWidth()) + 16;
            case Widget::knob:
            case Widget::mini:     return 0;
        }
        return 0;
    }

    void AluParamControl::resized()
    {
        if (parameter == nullptr) return;
        const auto b = getLocalBounds();
        const auto inner = b.reduced (m::colPad, 0);

        switch (widget)
        {
            case Widget::knob:
                slider->setBounds (inner.withTrimmedTop (m::labelH));
                break;
            case Widget::fader:
                slider->setBounds (inner.withTrimmedTop (m::labelH + 6).withHeight (m::knobGroove + m::readoutGap + m::readoutH));
                break;
            case Widget::mini:
                slider->setBounds (b.reduced (2, 0).withTrimmedTop (m::miniHeadH + 4).withHeight (m::miniTrackH));
                break;
            case Widget::key:
            case Widget::flatKey:
                toggle->setBounds (b);
                break;
            case Widget::switcher:
            {
                const int w = switcher->getIdealWidth();
                switcher->setBounds ((b.getWidth() - w) / 2, m::labelH + 8, w, switcher->getIdealHeight() + 1);
                break;
            }
        }
    }

    void AluParamControl::paint (Graphics& g)
    {
        if (parameter == nullptr) return;
        auto* lnf = dynamic_cast<ds::AluLookAndFeel*> (&getLookAndFeel());
        const auto& t = lnf != nullptr ? lnf->theme() : ds::AluTheme::get (ds::isDark());
        const auto b = getLocalBounds().toFloat();
        const bool enabled = isEnabled();

        switch (widget)
        {
            case Widget::mini:
            {
                // Kopfzeile 16 px: Name links (Label-Stil 10 px), Wert rechts (11 px Medium, textTitle, Gravur, tnum)
                alu::ScopedFade fade (g, ! enabled);
                const auto head = b.reduced (2.0f, 0.0f).withHeight ((float) m::miniHeadH);
                const auto value = alu::withRealMinus (slider->getTextFromValue (slider->getValue()));
                const auto valueFont = alu::font (11.0f, ds::Weight::medium, true);
                const float vw = GlyphArrangement::getStringWidth (Font (valueFont), value) + 2.0f;
                g.setFont (valueFont);
                alu::drawEngraved (g, value, head.withTrimmedLeft (head.getWidth() - vw), Justification::centredRight,
                                   enabled ? t.textTitle : t.textDisabled, t);
                g.setFont (alu::font (10.0f, ds::Weight::semiBold, false, 0.02f));
                alu::drawEngraved (g, alu::upper (caption()), head.withTrimmedRight (vw + 6.0f), Justification::centredLeft,
                                   enabled ? t.textLabel : t.textDisabled, t);
                break;
            }
            case Widget::key:
            case Widget::flatKey:
                break;   // Name zeichnet die Taste
            default:
            {
                alu::ScopedFade fade (g, ! enabled);
                alu::drawCaption (g, caption(), b.withHeight ((float) m::labelH).reduced ((float) m::colPad, 0.0f),
                                  function, enabled, t);
                break;
            }
        }
    }

    //==============================================================================
    std::vector<Rectangle<float>> layoutRow (const std::vector<RowItem>& items, int left, int width, int top)
    {
        const auto fixedOf = [] (const RowItem& item)
        {
            if (item.seam) return m::mixSeamW;
            int w = 0;
            for (auto* c : item.controls)
                w = jmax (w, c->getFixedWidth());
            // Mini-Slider: flexible Spalte
            return item.controls.empty() || item.controls[0]->getWidget() == AluParamControl::Widget::mini ? 0 : w;
        };

        int fixed = 0, flexible = 0;
        for (auto& item : items)
        {
            const int f = fixedOf (item);
            if (f > 0) fixed += f; else ++flexible;
        }
        const int colW = flexible > 0 ? jlimit (m::colMinW, m::colW, (width - fixed) / flexible) : m::colW;
        const int total = fixed + flexible * colW;

        std::vector<Rectangle<float>> seams;
        int x = left + jmax (0, (width - total) / 2);
        for (auto& item : items)
        {
            const int f = fixedOf (item);
            const int w = f > 0 ? f : colW;
            if (item.seam)
            {
                seams.push_back ({ (float) (x + 7), (float) (top + m::mixSeamInset), 2.0f, (float) (m::rowH - 2 * m::mixSeamInset) });
            }
            else if (item.controls.size() == 1 && item.controls[0]->getWidget() != AluParamControl::Widget::mini
                     && item.controls[0]->getWidget() != AluParamControl::Widget::flatKey)
            {
                item.controls[0]->setBounds (x, top, w, m::rowH);
            }
            else if (! item.controls.empty() && item.controls[0]->getWidget() == AluParamControl::Widget::mini)
            {
                // Mini-Slider: Spalte beginnt 8 px unter der Zeile, 10 px Abstand (erster bei 18 px)
                for (size_t i = 0; i < item.controls.size(); ++i)
                    item.controls[i]->setBounds (x + m::colPad, top + m::miniTop + m::miniGap + (int) i * (m::miniHeadH + 4 + m::miniTrackH + m::miniGap),
                                                 w - 2 * m::colPad, m::miniHeadH + 4 + m::miniTrackH);
            }
            else
            {
                // gestapelte flache Tasten, mittig in der Zeile
                const int n = (int) item.controls.size();
                const int h = n * m::flatKeyH + (n - 1) * 10;
                int y = top + (m::rowH - h) / 2;
                for (auto* c : item.controls)
                {
                    c->setBounds (ds::AluLookAndFeel::boundsForRaised ({ x + 6, y, w - 12, m::flatKeyH }));
                    y += m::flatKeyH + 10;
                }
            }
            x += w;
        }
        return seams;
    }

    //==============================================================================
    float headReadoutWidth (float wellWidth, const String& caption)
    {
        if (caption.isEmpty())
            return wellWidth;
        return wellWidth + (float) m::latencyLabelGap
               + GlyphArrangement::getStringWidth (Font (alu::captionFont()), alu::upper (caption)) + 2.0f;
    }

    float drawHeadReadout (Graphics& g, float right, float width, const String& caption, const String& value,
                           const ds::AluTheme& t)
    {
        const auto well = Rectangle<float> (right - width, ((float) m::headerH - (float) m::latencyReadoutH) * 0.5f,
                                            width, (float) m::latencyReadoutH);
        alu::drawWell (g, well, (float) m::readoutRadius, t);
        g.setFont (alu::font (12.0f, ds::Weight::medium, true));
        g.setColour (t.readout);
        g.drawText (alu::withRealMinus (value), well, Justification::centred, false);
        if (caption.isEmpty())
            return well.getX();
        g.setFont (alu::captionFont());
        const auto text = alu::upper (caption);
        const float tw = GlyphArrangement::getStringWidth (Font (alu::captionFont()), text) + 2.0f;
        const auto area = Rectangle<float> (well.getX() - (float) m::latencyLabelGap - tw, 0.0f, tw, (float) m::headerH);
        alu::drawEngraved (g, text, area, Justification::centredRight, t.textLabel, t);
        return area.getX();
    }

    float headTitleWidth (const String& name)
    {
        const Font f (alu::titleFont());
        return 20.0f + 7.0f + GlyphArrangement::getStringWidth (f, name);   // Faderhaus-Marke 20 px + 7 px Abstand
    }

    void paintHead (Graphics& g, ds::AluLookAndFeel& lookAndFeel, Rectangle<int> bounds, const String& name)
    {
        const auto& t = lookAndFeel.theme();
        const auto pc = lookAndFeel.getPluginColour();

        // Platte und Naht
        lookAndFeel.drawPlate (g, bounds);
        alu::drawSeam (g, (float) m::headerH, 0.0f, (float) bounds.getWidth(), t);

        // Kennstreifen 4 x 20 mit Glow (§4)
        const auto tag = Rectangle<float> (m::tagW, m::tagH).withPosition ((float) m::margin, ((float) m::headerH - m::tagH) * 0.5f);
        Path tagPath;
        tagPath.addRoundedRectangle (tag, 2.0f);
        DropShadow (pc.withAlpha (0.6f), 6, {}).drawForPath (g, tagPath);
        g.setColour (pc);
        g.fillPath (tagPath);
        g.setColour (Colours::white.withAlpha (0.35f));   // Lichtkante wie im Kit-Kopf
        g.fillRect (tag.reduced (1.0f, 0.0f).withHeight (1.0f).translated (0.0f, 1.0f));

        // Kürzel: Faderhaus-Marke 20 x 20 (fh-kuerzel-20.svg) mit 55 % Deckkraft und Gravur, 7 px Abstand, dann der Name
        auto nameArea = Rectangle<float> (tag.getRight() + (float) m::headGap, 0.0f, headTitleWidth (name) + 8.0f, (float) m::headerH);
        {
            static const Path mark = Drawable::parseSVGPath (
            "M2.5 8.35C2.5 7.88 2.83 7.3 3.23 7.06L9.38 3.37C9.72 3.17 10.28 3.17 10.62 3.37L16.77 7.06C17.17 7.3 17.5 7.88 17.5 8.35"
            "V14.35C17.5 15.26 16.76 16 15.85 16H4.15C3.24 16 2.5 15.26 2.5 14.35ZM7 10.5C6.45 10.5 6 10.95 6 11.5C6 12.05 6.45 12.5 7 12.5"
            "H13C13.55 12.5 14 12.05 14 11.5C14 10.95 13.55 10.5 13 10.5ZM11 17.25V18.5C11 19.05 10.55 19.5 10 19.5C9.45 19.5 9 19.05 9 18.5"
            "V17.25ZM10 0.5C10.55 0.5 11 0.95 11 1.5V2.02L10.81 1.9C10.37 1.61 9.63 1.61 9.19 1.9L9 2.02V1.5C9 0.95 9.45 0.5 10 0.5Z");
            const float x = std::round (nameArea.getX()), y = std::round (((float) m::headerH - 20.0f) * 0.5f);
            g.beginTransparencyLayer (0.55f);
            g.setColour (t.engrave);
            g.fillPath (mark, AffineTransform::translation (x, y + t.engraveDy));
            g.setColour (t.textTitle);
            g.fillPath (mark, AffineTransform::translation (x, y));
            g.endTransparencyLayer();
            nameArea.removeFromLeft (20.0f + 7.0f);
        }
        g.setFont (alu::titleFont());
        alu::drawEngraved (g, name, nameArea, Justification::centredLeft, t.textTitle, t);
    }
}
