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
    int channel = 1;        // kept for future MPE (per-channel expression)

    static MidiEvent noteOn (int offset, int note, float velocity) { return { Type::NoteOn, offset, note, velocity, 1 }; }
    static MidiEvent noteOff (int offset, int note) { return { Type::NoteOff, offset, note, 0.0f, 1 }; }
    static MidiEvent pitchBend (int offset, float v) { return { Type::PitchBend, offset, 0, v, 1 }; }
    static MidiEvent pressure (int offset, float v) { return { Type::ChannelPressure, offset, 0, v, 1 }; }
    static MidiEvent polyPressure (int offset, int note, float v) { return { Type::PolyPressure, offset, note, v, 1 }; }
    static MidiEvent controller (int offset, int cc, float v) { return { Type::Controller, offset, cc, v, 1 }; }
};

} // namespace oshtro
