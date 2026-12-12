#pragma once

// The game's player of music sequences (FUN_004987f2, run by a Miles timer
// 200 times a second, FUN_004866ff). Each step it moves its clock by the
// sequence's speed / 200 and plays every event whose delta (x 1000) the clock
// has reached: notes (the game plays them an octave lower and one at a time
// a channel: a note off stops the channel's note), volume (control 7) and
// pan (10) of a channel, programs, the end (it stops), and the marks of its
// sections (control 98): at the end of the section chosen it goes back to
// where that section loops (a number of times, 0 for ever), and leaves for
// the section chosen elsewhere. Its own volume (left and right, 0..127 x
// 128) can move towards another one a step each time (function 95).

#include <cstdint>
#include <vector>

#include "musicFile.h"

// What a sequence asks of the sound: for channel 0..15. A signal (control
// 0x67 and two bytes, FUN_00499d8e) is for the game: it starts its numbered
// script 32000 + number with the value (FUN_0044b6dc: the thunder of a storm
// lights the scene)
struct MusicEvent {
    enum Kind { NoteOn, NoteOff, Volume, Pan, Stop, Signal, Bend } kind = NoteOn;
    int channel = 0;
    int note = 60;     // NoteOn: MIDI note (already an octave down); Signal: its number
    int program = 0;   // NoteOn: the channel's MIDI program; Signal: its value
    // Ours (the Dreamcast's instruments: a note off ends its own note, and
    // the velocity is heard): NoteOn and NoteOff, the note as written;
    // NoteOn, its velocity
    int written = 60;
    int velocity = 127;
};

struct SequencePlayer {
    const MusicSequence* sequence = nullptr;
    bool playing = false;
    size_t position = 0;          // of the next event's delta in its data
    int64_t clock = 0;            // FUN_004987f2's +0xBF0
    // How much its clock moves a step (+0xBEC: the speed / 200) and its tempo
    // (+0xBFC: +6 of the DSEQ, microseconds a quarter note). Another tempo
    // (FF 33, FUN_00499c1d) makes the pace pace x old tempo / new tempo
    int64_t pace = 0;
    int64_t tempo = 0;
    // Its volume, left and right (0..127 x 128), and where they move to
    // (-1: they stay) by how much a step
    int left = 127 << 7, right = 127 << 7;
    int leftTarget = -1, rightTarget = -1, leftStep = 0, rightStep = 0;
    int section = 0;              // the section chosen (+0xC20)
    int repeats = 0;              // how many more times it loops (0: for ever; +0xC22)
    // Ours: the section reached last, and one asked for while the section
    // chosen had not been reached yet (-1 none): it waits for the end of
    // that one, so no section asked for is lost (in the game the second
    // replaces the first before it plays, and the tension music of a scene
    // sometimes did not play)
    int sectionPlaying = 0;
    int queuedSection = -1, queuedRepeats = 0;
    int volume[16] = {}, pan[16] = {}, program[16] = {};
    // Ours: each channel's pitch bend (0..16383, 8192 none; the PC game
    // keeps it but never hears it, the Dreamcast does)
    int bend[16] = {};
};

// The milliseconds of one step of the game's music timer (200 a second)
constexpr float kMusicStepMilliseconds = 5.0f;

// Starts a sequence from its beginning (FUN_004992f7): every channel at
// volume 127 and in the middle; its volume left and right (0..127), the
// section to play and how many times (0 for ever)
void startSequence(SequencePlayer& player, const MusicSequence& sequence, int left, int right, int section,
                   int repeats);

// Chooses the section to play next and how many times (FUN_00499589); if
// the one chosen before has not been reached yet, after it (ours, see
// queuedSection)
void chooseSection(SequencePlayer& player, int section, int repeats);

// Its volume now (0..127) and its pan (0 left .. 127 right), from left and
// right (FUN_004998b3)
int sequenceVolume(const SequencePlayer& player);
int sequencePan(const SequencePlayer& player);

// Moves its volume towards left and right (0..127) in that many seconds
// (FUN_00499b26)
void fadeSequence(SequencePlayer& player, int left, int right, int seconds);

// One step of the timer: the events played are added to out
void stepSequence(SequencePlayer& player, std::vector<MusicEvent>& out);
