// =============================================================================
//  OSHTRO — PanelComponents.h
//  The static front panel: enamel texture, rack ears with slots, screws,
//  brand plate, engraved section frames and titles (all from LayoutSpec).
//  Rendered once into a cached image.
// =============================================================================
#pragma once

#include "GUI/LayoutSpec.h"

#include <juce_gui_basics/juce_gui_basics.h>

namespace oshtro::gui
{

class PanelBackground : public juce::Component
{
public:
    PanelBackground();
    void paint (juce::Graphics&) override;

    /** Highlight colour of the layer area frame (upper / lower). */
    void setSelectedLayer (int layer);

    static void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float slotAngle);
    static void drawEngravedTitle (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area, float height);

private:
    void renderTexture();
    juce::Image texture;
    int selectedLayer = 0;
};

} // namespace oshtro::gui
