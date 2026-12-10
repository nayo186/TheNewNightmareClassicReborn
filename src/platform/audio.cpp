#include "audio.h"

#include "dataFile.h"

#include <SDL3/SDL.h>

#include <algorithm>
#include <cmath>
#include <utility>
#include <vector>

namespace {

constexpr int kRate = 44100;
constexpr int kVoices = 32;

struct Sample {
    std::vector<float> frames;  // mono
};

struct Voice {
    int sound = -1;   // -1: free
    double place = 0; // in frames of the sample
    float pitch = 1;
    float left = 0, right = 0;
    bool loop = false;
    bool held = false;  // waits where it is (the game's pause)
    SoundGroup group = SoundGroup::Effects;
    int serial = 0;   // tells voices that reused a slot apart
};

SDL_AudioStream* s_stream = nullptr;
SDL_AudioStream* s_streamAudio = nullptr;  // a video's sound
std::vector<Sample> s_sounds;
Voice s_voices[kVoices];
bool s_voicesPaused = false;
int s_serial = 0;
std::vector<float> s_mix;
float s_groupVolume[3] = { 1, 1, 1 };  // effects, music, dialogue
int s_stereo = 1;
bool s_muted = false;  // a test: nothing heard

// Mono, or the sides swapped, as the player chose (left, right in turn)
void applyStereo(float* stereo, size_t frames)
{
    for (size_t k = 0; k < frames; k++) {
        float& l = stereo[2 * k];
        float& r = stereo[2 * k + 1];
        if (s_stereo == 0)
            l = r = (l + r) * 0.5f;
        else if (s_stereo == 2)
            std::swap(l, r);
    }
}

void gains(float volume, float pan, float& left, float& right)
{
    volume = std::clamp(volume, 0.0f, 1.0f);
    pan = std::clamp(pan, 0.0f, 1.0f);
    left = volume * std::min(1.0f, 2.0f * (1.0f - pan));
    right = volume * std::min(1.0f, 2.0f * pan);
}

// SDL asks for more sound: every voice is mixed into it (the stream is
// locked meanwhile)
void SDLCALL feed(void*, SDL_AudioStream* stream, int additional, int)
{
    const int frames = additional / int(2 * sizeof(float));
    if (frames <= 0)
        return;
    s_mix.assign(size_t(frames) * 2, 0.0f);
    if (s_voicesPaused) {
        SDL_PutAudioStreamData(stream, s_mix.data(), int(s_mix.size() * sizeof(float)));
        return;
    }
    for (Voice& v : s_voices) {
        if (v.held && v.sound >= 0)
            continue;
        if (v.sound < 0 || size_t(v.sound) >= s_sounds.size()) {
            v.sound = -1;
            continue;
        }
        const std::vector<float>& f = s_sounds[size_t(v.sound)].frames;
        if (f.empty()) {
            v.sound = -1;
            continue;
        }
        const float group = s_groupVolume[int(v.group)];
        for (int k = 0; k < frames; k++) {
            if (v.place >= double(f.size())) {
                if (!v.loop) {
                    v.sound = -1;
                    break;
                }
                v.place -= double(f.size());
            }
            const size_t i = size_t(v.place);
            const float t = float(v.place - double(i));
            const float a = f[i], b = i + 1 < f.size() ? f[i + 1] : (v.loop ? f[0] : 0.0f);
            const float x = a + (b - a) * t;
            s_mix[2 * size_t(k)] += x * v.left * group;
            s_mix[2 * size_t(k) + 1] += x * v.right * group;
            v.place += v.pitch;
        }
    }
    applyStereo(s_mix.data(), size_t(frames));
    for (float& x : s_mix)
        x = std::clamp(x, -1.0f, 1.0f);
    SDL_PutAudioStreamData(stream, s_mix.data(), int(s_mix.size() * sizeof(float)));
}

// A voice number: slot and serial
int voiceNumber(int slot)
{
    return s_voices[slot].serial * kVoices + slot;
}

Voice* voiceOf(int number)
{
    if (number < 0)
        return nullptr;
    Voice& v = s_voices[number % kVoices];
    return v.serial == number / kVoices && v.sound >= 0 ? &v : nullptr;
}

} // namespace

// Opens Windows' default output (SDL follows it if it changes while the
// game runs: headphones, speakers, HDMI...), at full volume
bool openOutput()
{
    if (s_stream)
        SDL_DestroyAudioStream(s_stream);
    s_stream = nullptr;
    for (Voice& v : s_voices)
        v.sound = -1;
    const SDL_AudioSpec spec{ SDL_AUDIO_F32, 2, kRate };
    s_stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, feed, nullptr);
    if (!s_stream)
        return false;
    SDL_SetAudioStreamGain(s_stream, s_muted ? 0.0f : 1.0f);  // everything at full volume
    SDL_ResumeAudioStreamDevice(s_stream);
    return true;
}

bool startAudio()
{
    if (s_stream)
        return true;
    if (!SDL_InitSubSystem(SDL_INIT_AUDIO))
        return false;
    return openOutput();
}

std::string audioOutputName()
{
    return s_stream ? "Windows default" : "none";
}

void stopStreamAudio();

void stopAudio()
{
    stopStreamAudio();
    if (s_stream)
        SDL_DestroyAudioStream(s_stream);
    s_stream = nullptr;
    s_sounds.clear();
}

namespace {

// Keeps a sample of any format: to floats, mono, at the mixer's rate
int keepSound(const SDL_AudioSpec& spec, const Uint8* data, int length)
{
    const SDL_AudioSpec want{ SDL_AUDIO_F32, 1, kRate };
    Uint8* converted = nullptr;
    int convertedLength = 0;
    if (!SDL_ConvertAudioSamples(&spec, data, length, &want, &converted, &convertedLength))
        return -1;
    Sample sample;
    sample.frames.resize(size_t(convertedLength) / sizeof(float));
    std::copy_n(reinterpret_cast<const float*>(converted), sample.frames.size(), sample.frames.data());
    SDL_free(converted);
    if (s_stream)
        SDL_LockAudioStream(s_stream);
    s_sounds.push_back(std::move(sample));
    const int number = int(s_sounds.size()) - 1;
    if (s_stream)
        SDL_UnlockAudioStream(s_stream);
    return number;
}

} // namespace

int loadSound(const std::string& path)
{
    SDL_AudioSpec spec;
    Uint8* data = nullptr;
    Uint32 length = 0;
    // Through readDataFile: the language pack in use may have it
    std::vector<uint8_t> file;
    if (!readDataFile(path, file) || !SDL_LoadWAV_IO(SDL_IOFromConstMem(file.data(), file.size()), true, &spec, &data, &length))
        return -1;
    const int number = keepSound(spec, data, int(length));
    SDL_free(data);
    return number;
}

int loadSoundSamples(const int16_t* samples, int count, int rate)
{
    const SDL_AudioSpec spec{ SDL_AUDIO_S16, 1, rate };
    return count > 0 && rate > 0 ? keepSound(spec, reinterpret_cast<const Uint8*>(samples), count * 2) : -1;
}

int playSound(int sound, float volume, float pan, float pitch, bool loop, SoundGroup group)
{
    if (!s_stream || sound < 0)
        return -1;
    SDL_LockAudioStream(s_stream);
    // (the list of sounds may grow on another thread: read it locked)
    if (size_t(sound) >= s_sounds.size()) {
        SDL_UnlockAudioStream(s_stream);
        return -1;
    }
    int slot = -1;
    for (int k = 0; k < kVoices && slot < 0; k++)
        if (s_voices[k].sound < 0)
            slot = k;
    int number = -1;
    if (slot >= 0) {
        Voice& v = s_voices[slot];
        v.sound = sound;
        v.place = 0;
        v.pitch = std::clamp(pitch, 0.05f, 8.0f);
        v.loop = loop;
        v.held = false;
        v.group = group;
        v.serial = ++s_serial & 0xFFFFF;
        gains(volume, pan, v.left, v.right);
        number = voiceNumber(slot);
    }
    SDL_UnlockAudioStream(s_stream);
    return number;
}

float voiceHeardAt(int voice)
{
    if (!s_stream)
        return -1;
    SDL_LockAudioStream(s_stream);
    float seconds = -1;
    if (const Voice* v = voiceOf(voice)) {
        // The frames mixed but still waiting in the stream
        const int queued = SDL_GetAudioStreamQueued(s_stream);
        const double waiting = queued > 0 ? double(queued) / double(2 * sizeof(float)) : 0.0;
        seconds = float(std::max(v->place - waiting * double(v->pitch), 0.0) / double(kRate));
    }
    SDL_UnlockAudioStream(s_stream);
    return seconds;
}

std::vector<float> soundLoudness(int sound, float step)
{
    std::vector<float> out;
    if (sound < 0 || size_t(sound) >= s_sounds.size() || step <= 0)
        return out;
    const std::vector<float>& f = s_sounds[size_t(sound)].frames;
    const size_t window = std::max<size_t>(size_t(double(step) * kRate), 1);
    for (size_t start = 0; start < f.size(); start += window) {
        const size_t end = std::min(start + window, f.size());
        double sum = 0;
        for (size_t k = start; k < end; k++)
            sum += double(f[k]) * double(f[k]);
        out.push_back(float(std::sqrt(sum / double(end - start))));
    }
    return out;
}

float soundPitch(int sound)
{
    if (sound < 0 || size_t(sound) >= s_sounds.size())
        return 0;
    // At a quarter of the rate (enough for a voice), by windows of 40 ms
    const std::vector<float>& f = s_sounds[size_t(sound)].frames;
    constexpr int kDown = 4;
    std::vector<float> x;
    x.reserve(f.size() / kDown + 1);
    for (size_t k = 0; k + kDown <= f.size(); k += kDown)
        x.push_back((f[k] + f[k + 1] + f[k + 2] + f[k + 3]) / 4.0f);
    const double rate = double(kRate) / kDown;
    const size_t window = size_t(rate * 0.04), hop = window / 2;
    const size_t shortest = size_t(rate / 400.0), longest = size_t(rate / 60.0);
    if (x.size() < window + longest)
        return 0;
    std::vector<double> strength;
    for (size_t at = 0; at + window + longest <= x.size(); at += hop) {
        double sum = 0;
        for (size_t k = 0; k < window; k++)
            sum += double(x[at + k]) * double(x[at + k]);
        strength.push_back(sum);
    }
    const double loudest = *std::max_element(strength.begin(), strength.end());
    std::vector<float> pitches;
    for (size_t w = 0; w < strength.size(); w++) {
        if (strength[w] < loudest * 0.1 || strength[w] <= 0)
            continue;
        // The repeat that matches best (autocorrelation, normalised)
        const size_t at = w * hop;
        double best = 0;
        size_t bestLag = 0;
        for (size_t lag = shortest; lag <= longest; lag++) {
            double sum = 0, other = 0;
            for (size_t k = 0; k < window; k++) {
                sum += double(x[at + k]) * double(x[at + k + lag]);
                other += double(x[at + k + lag]) * double(x[at + k + lag]);
            }
            const double match = sum / std::sqrt(strength[w] * other + 1e-12);
            if (match > best) {
                best = match;
                bestLag = lag;
            }
        }
        if (best > 0.6 && bestLag > 0)
            pitches.push_back(float(rate / double(bestLag)));
    }
    if (pitches.size() < 3)
        return 0;
    std::nth_element(pitches.begin(), pitches.begin() + ptrdiff_t(pitches.size() / 2), pitches.end());
    return pitches[pitches.size() / 2];
}

bool voicePlaying(int voice)
{
    if (!s_stream)
        return false;
    SDL_LockAudioStream(s_stream);
    const bool playing = voiceOf(voice) != nullptr;
    SDL_UnlockAudioStream(s_stream);
    return playing;
}

void setVoiceVolume(int voice, float volume, float pan)
{
    if (!s_stream)
        return;
    SDL_LockAudioStream(s_stream);
    if (Voice* v = voiceOf(voice))
        gains(volume, pan, v->left, v->right);
    SDL_UnlockAudioStream(s_stream);
}

void stopVoice(int voice)
{
    if (!s_stream)
        return;
    SDL_LockAudioStream(s_stream);
    if (Voice* v = voiceOf(voice))
        v->sound = -1;
    SDL_UnlockAudioStream(s_stream);
}

void pauseVoices(bool paused)
{
    if (s_stream)
        SDL_LockAudioStream(s_stream);
    s_voicesPaused = paused;
    if (s_stream)
        SDL_UnlockAudioStream(s_stream);
}

void holdVoices(bool held)
{
    if (!s_stream)
        return;
    SDL_LockAudioStream(s_stream);
    for (Voice& v : s_voices)
        v.held = held && v.sound >= 0;
    SDL_UnlockAudioStream(s_stream);
}

void stopAllVoices()
{
    if (!s_stream)
        return;
    SDL_LockAudioStream(s_stream);
    for (Voice& v : s_voices)
        v.sound = -1;
    SDL_UnlockAudioStream(s_stream);
}

void stopLoopingVoices()
{
    if (!s_stream)
        return;
    SDL_LockAudioStream(s_stream);
    for (Voice& v : s_voices)
        if (v.loop)
            v.sound = -1;
    SDL_UnlockAudioStream(s_stream);
}

bool startStreamAudio()
{
    stopStreamAudio();
    const SDL_AudioSpec spec{ SDL_AUDIO_F32, 2, kRate };
    s_streamAudio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr);
    if (!s_streamAudio)
        return false;
    SDL_SetAudioStreamGain(s_streamAudio, s_muted ? 0.0f : 1.0f);
    SDL_ResumeAudioStreamDevice(s_streamAudio);
    return true;
}

void putStreamAudio(const float* stereo, int frames)
{
    if (!s_streamAudio || frames <= 0)
        return;
    std::vector<float> out(stereo, stereo + size_t(frames) * 2);
    applyStereo(out.data(), size_t(frames));
    SDL_PutAudioStreamData(s_streamAudio, out.data(), frames * 2 * int(sizeof(float)));
}

int streamAudioWaiting()
{
    return s_streamAudio ? SDL_GetAudioStreamQueued(s_streamAudio) / (2 * int(sizeof(float))) : 0;
}

void stopStreamAudio()
{
    if (s_streamAudio)
        SDL_DestroyAudioStream(s_streamAudio);
    s_streamAudio = nullptr;
}

void setGroupVolume(SoundGroup group, float volume)
{
    if (s_stream)
        SDL_LockAudioStream(s_stream);
    s_groupVolume[int(group)] = std::clamp(volume, 0.0f, 1.0f);
    if (s_stream)
        SDL_UnlockAudioStream(s_stream);
}

void setStereoMode(int mode)
{
    if (s_stream)
        SDL_LockAudioStream(s_stream);
    s_stereo = std::clamp(mode, 0, 2);
    if (s_stream)
        SDL_UnlockAudioStream(s_stream);
}

void muteAudio(bool muted)
{
    s_muted = muted;
    if (s_stream)
        SDL_SetAudioStreamGain(s_stream, muted ? 0.0f : 1.0f);
    if (s_streamAudio)
        SDL_SetAudioStreamGain(s_streamAudio, muted ? 0.0f : 1.0f);
}
