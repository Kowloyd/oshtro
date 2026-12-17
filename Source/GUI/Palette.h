// =============================================================================
//  OSHTRO — Palette.h
//
//  Colour palette extracted from the reference photograph (Pultec EQP-1A
//  front panel) supplied with the design brief. Values were sampled from the
//  photo; see docs/ARCHITECTURE.md §6 for the sampling notes.
//
//    PRIMARY      blue-grey enamel panel      #4E5658  (dominant colour)
//    SECONDARY    panel shadow / recess       #3E4344
//    BACKGROUND   deep rack / display glass   #2E3132 / #1B1D1D
//    METAL        screws, toggles, bezels     #9C9E9E  (highlight #C9CBCC)
//    KNOB         black bakelite              #1E1E1E  (top highlight #30302E)
//    TEXT         warm white legends          #E9E7E0
//    ACCENT       red pilot lamp              #D56D6D  (body #9C2F29)
//    BUTTONS      cream key caps              #EFE6CF  (back-light glow #FFE3A3)
// =============================================================================
#pragma once

#include <juce_graphics/juce_graphics.h>

namespace oshtro::gui::palette
{
inline const juce::Colour panel          { 0xff4e5658 };
inline const juce::Colour panelLight     { 0xff5a6365 };
inline const juce::Colour panelShadow    { 0xff3e4344 };
inline const juce::Colour background     { 0xff2e3132 };
inline const juce::Colour glass          { 0xff1b1d1d };

inline const juce::Colour metal          { 0xff9c9e9e };
inline const juce::Colour metalLight     { 0xffc9cbcc };
inline const juce::Colour metalDark      { 0xff5d6061 };

inline const juce::Colour knob           { 0xff1e1e1e };
inline const juce::Colour knobTop        { 0xff30302e };
inline const juce::Colour knobEdge       { 0xff121212 };

inline const juce::Colour legend         { 0xffe9e7e0 };
inline const juce::Colour legendDim      { 0xffb9bab4 };
inline const juce::Colour engraveShadow  { 0xff2a2e2f };

inline const juce::Colour lampRed        { 0xffd56d6d };
inline const juce::Colour lampRedBody    { 0xff9c2f29 };
inline const juce::Colour lampRedOff     { 0xff4a2321 };

inline const juce::Colour cream          { 0xffefe6cf };
inline const juce::Colour creamShade     { 0xffcfc5ab };
inline const juce::Colour creamLit       { 0xfffff6dd };
inline const juce::Colour backlight      { 0xffffe3a3 };
inline const juce::Colour capText        { 0xff3b3a35 };

inline const juce::Colour learnAmber     { 0xffffb347 };
} // namespace oshtro::gui::palette
