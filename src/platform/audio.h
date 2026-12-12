#pragma once

// Sound: the game's samples (.wav, IMA ADPCM mono at 44100 Hz, read by SDL)
// played by a mixer of a few voices on SDL's default output, each with its
// volume, its pan and its pitch, as the game's sound system plays them
// (Miles Sound System: a sample per "program" of a MIDI channel)

#include <cstdint>
#include <string>
#include <vector>

// Opens Windows' default output, at full volume; if the default changes
// while the game runs, the sound goes there. False if there is none (then
// nothing sounds)
bool startAudio();
void stopAudio();

// The output in use: always Windows' default ("none" if there is none)
std::string audioOutputName();

// A stream of sound made as it plays (a video's): stereo float samples at
// 44100 a second, given as they are decoded, through Windows' default output
// at full volume. How many of them are still waiting to be heard, to keep a
// picture in time with it
bool startStreamAudio();
void putStreamAudio(const float* stereo, int frames);
int streamAudioWaiting();
void stopStreamAudio();

// Loads a sample from a file; its number, or -1 if it cannot be read
int loadSound(const std::string& path);
// Keeps a sample already decoded (16-bit, mono, at that rate); its number, or
// -1 if it cannot. A looping voice of it goes back to loopStart (a sample of
// it; 0 its start)
int loadSoundSamples(const int16_t* samples, int count, int rate, int loopStart = 0);

// What a sound is, for the player's volumes (the game's options: effects,
// music, dialogue)
enum class SoundGroup { Effects, Music, Dialogue };

// Plays a sample: volume 0..1, pan 0 (left) .. 1 (right), pitch 1 its own
// (2 an octave higher); looping ones go on until stopped. The number of the
// voice, or -1 if it cannot
int playSound(int sound, float volume, float pan, float pitch, bool loop = false,
              SoundGroup group = SoundGroup::Effects);
// Ours, for the Dreamcast's music: a note shaped as its sound chip (the
// AICA) shapes it. Its loudness rises from silence (exponentially), falls
// while it is held (to decayLevel, then on) and dies after it is let go;
// times are milliseconds for the chip's whole range (96 dB), negative: it
// never moves. Its low-pass filter, if on, moves its cutoff (0..8191) from
// the first level through the others, at those times for 1024 of it
struct VoiceShape {
    float attack = 0;
    float decay1 = -1;
    float decayLevel = 0;  // 0..1023 (96 dB)
    float decay2 = -1;
    float release = 0;
    bool filter = false;
    int resonance = 0;     // the chip's (2048 .. -3776; 0 flat)
    int filterLevels[5] = { 8184, 8184, 8184, 8184, 8184 };
    float filterTimes[4] = { -1, -1, -1, -1 };  // rise, fall, fall, after the note
};
int playShapedSound(int sound, float volume, float pan, float pitch, bool loop, SoundGroup group,
                    const VoiceShape& shape);
// A shaped note is let go: it dies at its own pace (another voice stops)
void releaseVoice(int voice);
// Another pitch for a voice playing (1 its sound's own)
void setVoicePitch(int voice, float pitch);

// Whether a voice still plays
bool voicePlaying(int voice);
// Where a voice is in its sound, as it is heard now (seconds from its start:
// what is still waiting to go out of the speakers is not heard yet); -1 if
// it does not play
float voiceHeardAt(int voice);
// How loud a sound is along its length: the strength (root mean square, 0..1)
// of every step seconds of it. Empty if there is no such sound
std::vector<float> soundLoudness(int sound, float step);
// How high a voice is: the middle of its pitch (Hz) over its loud parts, or
// 0 if it is not known (no such sound, no voice heard in it)
float soundPitch(int sound);
void setVoiceVolume(int voice, float volume, float pan);
void stopVoice(int voice);
void stopAllVoices();
// Stops the voices that go round until stopped; the others play to their end
// (a video of the menus: FUN_0049bbdd ends only the looping samples)
void stopLoopingVoices();

// A test of development builds: the music mixed from now on (heard or not)
// kept, and written to that WAV when the sound stops
void recordMusic(const std::string& path);

// Nothing heard (a test of development builds, not to disturb the player),
// or heard again
void muteAudio(bool muted);
// Holds every voice where it is (silent, the video's sound goes on), or lets
// them go on from there (the game during its videos: FUN_0049972e)
void pauseVoices(bool paused);
// Holds the voices playing now where they are, while new ones play (the
// game's pause: its menu sounds), or lets them all go on
void holdVoices(bool held);

// The player's volume of a group of sounds (0..1, the game's options; the
// output stays at full volume)
void setGroupVolume(SoundGroup group, float volume);

// How the two sides come out (the game's option): 0 mono (both sides
// mixed), 1 stereo, 2 stereo with the sides swapped
void setStereoMode(int mode);
