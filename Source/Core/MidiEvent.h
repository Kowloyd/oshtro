// =============================================================================
//  OSHTRO — MidiEvent.h
//  Framework-neutral, POD MIDI event consumed by the engine. The JUCE
//  processor converts juce::MidiBuffer into a pre-allocated array of these.
// =============================================================================
#pragma once

namespace oshtro
{

struct MidiEvent
{
    enum class Type : unsigned char
    {
        NoteOn,          // data1 = note, value = velocity 0..1
        NoteOff,         // data1 = note, value = release velocity
        PitchBend,       // value = -1..1
        ChannelPressure, // value = 0..1
        PolyPressure,    // data1 = note, value = 0..1
        Controller,      // data1 = CC number, value = 0..1
        AllNotesOff,
        AllSoundOff
    };

    Type type = Type::NoteOn;
    int sampleOffset = 0;   // position inside the current block
    int data1 = 0;
    float value = 0.0f;
    int channel = 1;        // MIDI channel 1..16 (MPE: 1 = master, 2..16 = member channels)

    static MidiEvent noteOn (int offset, int note, float velocity, int ch = 1) { return { Type::NoteOn, offset, note, velocity, ch }; }
    static MidiEvent noteOff (int offset, int note, int ch = 1) { return { Type::NoteOff, offset, note, 0.0f, ch }; }
    static MidiEvent pitchBend (int offset, float v, int ch = 1) { return { Type::PitchBend, offset, 0, v, ch }; }
    static MidiEvent pressure (int offset, float v, int ch = 1) { return { Type::ChannelPressure, offset, 0, v, ch }; }
    static MidiEvent polyPressure (int offset, int note, float v, int ch = 1) { return { Type::PolyPressure, offset, note, v, ch }; }
    static MidiEvent controller (int offset, int cc, float v, int ch = 1) { return { Type::Controller, offset, cc, v, ch }; }
};

} // namespace oshtro
