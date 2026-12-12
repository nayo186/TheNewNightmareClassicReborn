#pragma once

// The Dreamcast's instruments (SMPB, "MIDI program bank" of Sega's sound
// driver for the AICA): the block at the end of each file of midi\ (and of
// the levels' DSND) that the PC game does not use, its own instruments being
// samples of SOUND2. Ours, for the music as the Dreamcast plays it.
// Programs of up to 4 layers sounding together (two of them, left and right,
// make a stereo instrument); each layer, splits by note and by velocity; each
// split, a sample (4-bit AICA ADPCM, 8 or 16-bit PCM, at 44100 a second on
// its base note), its loop and its levels. docs/FORMATOS.md, "Sonido".

#include <cstddef>
#include <cstdint>
#include <vector>

struct SampleSplit {
    int lowNote = 0, highNote = 127;
    int lowVelocity = 0, highVelocity = 127;
    int baseNote = 60;      // the note its sample sounds at 44100 a second
    int fineTune = 0;       // s8: base note lower by fineTune / 256 of a semitone
    bool loop = false;
    uint32_t loopStart = 0; // samples
    int pan = 0;            // -15 left .. 15 right
    int directLevel = 15;   // 0..15: 15 full, each step 3 dB less
    int level = 255;        // its oscillator's level: 255 full
    // Its loudness (the chip's envelope, rates 0..31: 31 at once, 0 never):
    // how fast it rises, falls while held down to decayLevel (0..31, each
    // 3 dB less), then on, and dies after its note; keyScale 0..14 makes
    // high notes faster (15: not)
    int attackRate = 31, decay1Rate = 0, decayLevel = 0, decay2Rate = 0, releaseRate = 15;
    int keyScale = 15;
    // Its low-pass filter: on or off, its resonance (0..31, 4 flat) and its
    // cutoff (0..8191) at the start, after rising, after falling, held and
    // after the note, with the rates between them (0..31)
    bool filter = false;
    int resonance = 4;
    int filterLevels[5] = { 8184, 8184, 8184, 8184, 8184 };
    int filterRates[4] = {};
    std::vector<int16_t> samples;  // to its loop end (or its end)
};

struct SampleLayer {
    std::vector<SampleSplit> splits;
    int bendUp = 2, bendDown = 2;  // semitones a full pitch bend moves it
};

struct SampleProgram {
    std::vector<SampleLayer> layers;
};

struct SampleBank {
    std::vector<SampleProgram> programs;
};

// Reads a bank that starts at data ("SMPB"); false if it is not one
bool readSampleBank(const uint8_t* data, size_t size, SampleBank& out);

// The AICA's times for its rates (0..63, the "effective" rate: twice the
// instrument's, more for high notes): milliseconds for an attack, and for
// the whole range (96 dB of loudness, or 1024 of a filter's cutoff) of a
// decay; -1 never
float aicaAttackMilliseconds(int rate);
float aicaDecayMilliseconds(int rate);
// The effective rate of an instrument's rate, for a note played at that
// pitch (1: its sample at 44100 a second) with that key scale
int aicaEffectiveRate(int rate, int keyScale, float pitch);

// The AICA's 4-bit ADPCM (Yamaha's): low nibble first, from a silent start
std::vector<int16_t> decodeAicaAdpcm(const uint8_t* data, size_t bytes, size_t samples);
