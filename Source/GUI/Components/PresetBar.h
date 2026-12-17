// =============================================================================
//  OSHTRO — PresetBar.h
//  Preset browser in the header: back-lit display (category + name) with
//  previous / next, SAVE, RENAME and DELETE cream buttons. Clicking the
//  display opens the browser menu grouped by category.
// =============================================================================
#pragma once

#include "BacklitButton.h"

#include <functional>
#include <juce_gui_basics/juce_gui_basics.h>

namespace oshtro::gui
{

class PresetBar : public juce::Component
{
public:
    struct Callbacks
    {
        std::function<void (int delta)> step;             // -1 / +1
        std::function<void (juce::Component& anchor)> browse;
        std::function<void()> save, rename, remove;
    };

    explicit PresetBar (Callbacks callbacks);

    void setPreset (const juce::String& name, const juce::String& category, bool isFactory, bool modified);

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    juce::Rectangle<int> displayArea() const;

    Callbacks cb;
    BacklitButton prev { "<", BacklitButton::Kind::Momentary }, next { ">", BacklitButton::Kind::Momentary };
    BacklitButton save { "SAVE", BacklitButton::Kind::Momentary }, rename { "REN", BacklitButton::Kind::Momentary },
                  remove { "DEL", BacklitButton::Kind::Momentary };
    juce::String name { "Init" }, category { "Init" };
    bool factory = true, dirty = false;
};

} // namespace oshtro::gui
