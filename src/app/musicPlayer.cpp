#include "musicPlayer.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <string>

#include "audio.h"
#include "playLog.h"

namespace {

constexpr int kMostVoices = 12;  // FUN_0049b5b6 looks among 12 samples
// A note let go fades out: FUN_0049b7ea starts a timer of 60 a second
// (FUN_0049b19d) that takes 16 from its volume (0..127) each time, and ends
// it below 1 (FUN_0049b0db): from the loudest, 8 steps, 133 ms
constexpr float kReleaseStepsPerSecond = 60;
constexpr float kReleaseStep = 16;
// Ours, the Dreamcast's instruments: as many voices as its music needs (the
// AICA has 64)
constexpr int kMostDreamcastVoices = 40;

// The frequency of a MIDI note (the game's table at 0x4E7F68: 8.18 Hz for
// note 0, doubling every 12)
float noteFrequency(int note)
{
    return 8.1757989f * std::pow(2.0f, float(std::clamp(note, 0, 127)) / 12.0f);
}

uint64_t nowNanoseconds()
{
    return uint64_t(std::chrono::duration_cast<std::chrono::nanoseconds>(
                        std::chrono::steady_clock::now().time_since_epoch())
                        .count());
}

// How often the clock looks (the game's sequencer: 200 times a second)
constexpr auto kClockWait = std::chrono::milliseconds(2);

} // namespace

MusicPlayer::~MusicPlayer()
{
    shutdown();
}

void MusicPlayer::setup(const SoundBanks* banks, std::function<int(const std::string&)> sampleNamed)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    banks_ = banks;
    sampleNamed_ = std::move(sampleNamed);
    if (!thread_.joinable()) {
        quit_ = false;
        thread_ = std::thread([this] { clockLoop(); });
    }
}

void MusicPlayer::shutdown()
{
    quit_ = true;
    if (thread_.joinable())
        thread_.join();
}

void MusicPlayer::clockLoop()
{
    while (!quit_) {
        std::this_thread::sleep_for(kClockWait);
        std::lock_guard<std::recursive_mutex> lock(mutex_);
        if (!running_)
            continue;
        const uint64_t now = nowNanoseconds();
        // Not a jump if the clock was kept waiting long (a stop of the
        // whole program): at most a tenth of a second at once
        const float milliseconds = std::min(float(now - lastStep_) / 1e6f, 100.0f);
        lastStep_ = now;
        step(milliseconds);
    }
}

void MusicPlayer::run()
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    ranThisFrame_ = true;
    if (!running_) {
        running_ = true;
        lastStep_ = nowNanoseconds();
    }
}

void MusicPlayer::frameStart()
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (!ranThisFrame_)
        running_ = false;
    ranThisFrame_ = false;
}

bool MusicPlayer::loadFile(const std::string& dataFolder, const std::string& name)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    MusicFile file;
    if (!loadMusicFile(dataFolder, name, file))
        return false;
    for (size_t k = 0; k < files_.size(); k++)
        if (files_[k].bank == file.bank || files_[k].name == file.name) {
            // The slots playing from the file replaced stop (their sequence is gone)
            for (int s = 0; s < kSlots; s++)
                if (slots_[s].file == int(k))
                    stop(s);
            files_[k] = std::move(file);
            return true;
        }
    files_.push_back(std::move(file));
    return true;
}

bool MusicPlayer::play(int slot, const std::string& sequence, int left, int right, int section, int repeats)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (slot < 0 || slot >= kSlots)
        return false;
    for (size_t f = 0; f < files_.size(); f++)
        for (const MusicSequence& s : files_[f].sequences)
            if (s.name == sequence) {
                Slot& sl = slots_[slot];
                if (sl.player.playing && sl.player.sequence == &s) {
                    setVolume(slot, left, right);
                    return true;
                }
                stop(slot);
                startSequence(sl.player, s, left, right, section, repeats);
                sl.file = int(f);
                return true;
            }
    return false;
}

void MusicPlayer::stop(int slot)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (slot < 0 || slot >= kSlots)
        return;
    slots_[slot].player.playing = false;
    for (Voice& v : voices_)
        if (v.slot == slot)
            endVoice(v, false);
}

void MusicPlayer::setVolume(int slot, int left, int right)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (slot < 0 || slot >= kSlots || !slots_[slot].player.playing)
        return;
    SequencePlayer& p = slots_[slot].player;
    p.left = std::clamp(left, 0, 127) << 7;
    p.right = std::clamp(right, 0, 127) << 7;
    p.leftTarget = p.rightTarget = -1;
    for (int c = 0; c < 16; c++) {
        apply(slot, { MusicEvent::Volume, c });
        apply(slot, { MusicEvent::Pan, c });
    }
}

void MusicPlayer::setSection(int slot, int section, int repeats)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (slot < 0 || slot >= kSlots || !slots_[slot].player.playing || !slots_[slot].player.sequence)
        return;
    if (section >= 0 && size_t(section) < slots_[slot].player.sequence->marks.size() / 2)
        chooseSection(slots_[slot].player, section, repeats);
}

void MusicPlayer::fade(int slot, int left, int right, int seconds)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (slot >= 0 && slot < 5 && slots_[slot].player.playing)
        fadeSequence(slots_[slot].player, left, right, seconds);
}

void MusicPlayer::stopAll()
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    for (int s = 0; s < kSlots; s++)
        stop(s);
}

float MusicPlayer::voiceVolume(int slot, int channel) const
{
    const SequencePlayer& p = slots_[slot].player;
    // FUN_0049ad30: channel volume x strength (127) / 127 x the sequence's / 127
    return float(p.volume[channel]) / 127.0f * float(sequenceVolume(p)) / 127.0f;
}

float MusicPlayer::voicePan(int slot, int channel) const
{
    const SequencePlayer& p = slots_[slot].player;
    return float(std::clamp(p.pan[channel] + sequencePan(p) - 64, 0, 127)) / 127.0f;
}

void MusicPlayer::endVoice(Voice& v, bool fadeOut)
{
    if (v.voice < 0)
        return;
    if (fadeOut && v.release < 0) {
        v.release = 0;
        if (v.note >= 0)
            releaseVoice(v.voice);  // the Dreamcast's: it dies at its instrument's pace
        return;
    }
    stopVoice(v.voice);
    v.voice = -1;
}

void MusicPlayer::apply(int slot, const MusicEvent& e)
{
    const SequencePlayer& p = slots_[slot].player;
    switch (e.kind) {
    case MusicEvent::NoteOn: {
        if (dreamcast_) {
            startDreamcastNote(slot, e);
            break;
        }
        // One note a channel: the one before stops
        for (Voice& v : voices_)
            if (v.slot == slot && v.channel == e.channel && v.release < 0)
                endVoice(v, true);
        voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.voice < 0; }),
                      voices_.end());
        if (!banks_ || !sampleNamed_ || slots_[slot].file < 0 || int(voices_.size()) >= kMostVoices)
            return;
        const MusicFile& file = files_[size_t(slots_[slot].file)];
        const int program = std::clamp(e.program, 0, 127);
        const auto kinds = banks_->musicKinds.find(file.name);
        const bool ambient = kinds != banks_->musicKinds.end() && size_t(program) < kinds->second.size()
                             && kinds->second[size_t(program)] == 2;
        const MusicInstrument& instrument = ambient ? banks_->ambient[program] : banks_->musical[program];
        if (instrument.sample.empty() || instrument.rootFrequency <= 0)
            return;
        const int sample = sampleNamed_(instrument.sample);
        if (sample < 0)
            return;
        // FUN_0049b5b6: 44100 x the note's frequency x 100 / the root's
        const float pitch = noteFrequency(e.note) * 100.0f / instrument.rootFrequency;
        const float volume = voiceVolume(slot, e.channel);
        const int voice = playSound(sample, volume, voicePan(slot, e.channel), pitch, instrument.loops, SoundGroup::Music);
        if (voice >= 0)
            voices_.push_back({ voice, slot, e.channel, volume, -1 });
        break;
    }
    case MusicEvent::NoteOff:
        for (Voice& v : voices_)
            if (v.slot == slot && v.channel == e.channel && v.release < 0 && (v.note < 0 || v.note == e.written))
                endVoice(v, true);
        break;
    case MusicEvent::Volume:
    case MusicEvent::Pan:
        // The notes of the channel playing follow (FUN_0049b906, FUN_0049b988)
        for (Voice& v : voices_)
            if (v.slot == slot && v.channel == e.channel && v.voice >= 0 && v.release < 0) {
                v.volume = voiceVolume(slot, e.channel) * v.gain;
                setVoiceVolume(v.voice, v.volume, std::clamp(voicePan(slot, e.channel) + v.panShift, 0.0f, 1.0f));
            }
        break;
    case MusicEvent::Stop:
        for (Voice& v : voices_)
            if (v.slot == slot)
                endVoice(v, true);
        break;
    case MusicEvent::Signal:
        signals_.push_back({ e.note, e.program });
        break;
    case MusicEvent::Bend:
        // Heard only on the Dreamcast: its notes of the channel move
        for (Voice& v : voices_)
            if (v.slot == slot && v.channel == e.channel && v.voice >= 0 && v.note >= 0)
                setVoicePitch(v.voice, bendPitch(v));
        break;
    }
    (void)p;
}

std::vector<std::pair<int, int>> MusicPlayer::takeSignals()
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    std::vector<std::pair<int, int>> out;
    out.swap(signals_);
    return out;
}

void MusicPlayer::step(float milliseconds)
{
    clock_ += milliseconds;
    std::vector<MusicEvent> events;
    for (int guard = 0; clock_ >= kMusicStepMilliseconds && guard < 100; guard++) {
        clock_ -= kMusicStepMilliseconds;
        for (int s = 0; s < kSlots; s++) {
            Slot& sl = slots_[s];
            if (!sl.player.playing)
                continue;
            const int left = sl.player.left, right = sl.player.right, section = sl.player.sectionPlaying;
            events.clear();
            stepSequence(sl.player, events);
            if (sl.player.sectionPlaying != section)
                playLogLine("            music channel " + std::to_string(s) + " plays section "
                            + std::to_string(sl.player.sectionPlaying));
            for (const MusicEvent& e : events)
                apply(s, e);
            if (sl.player.left != left || sl.player.right != right)
                for (int c = 0; c < 16; c++)
                    apply(s, { MusicEvent::Volume, c });  // a fade moved its volume
        }
    }
    clock_ = std::min(clock_, kMusicStepMilliseconds);
    // The notes let go fade out; the ones over are forgotten
    for (Voice& v : voices_) {
        if (v.voice >= 0 && !voicePlaying(v.voice))
            v.voice = -1;
        if (v.voice >= 0 && v.release >= 0 && v.note >= 0)
            v.release += milliseconds;  // the Dreamcast's: the mixer fades it, only its time kept
        if (v.voice >= 0 && v.release >= 0 && v.note < 0) {
            v.release += milliseconds;
            const float steps = std::floor(v.release * kReleaseStepsPerSecond / 1000.0f);
            const float left = v.volume * 127.0f - kReleaseStep * steps;
            if (left < 1.0f)
                endVoice(v, false);
            else
                setVoiceVolume(v.voice, left / 127.0f, v.slot >= 0 ? voicePan(v.slot, v.channel) : 0.5f);
        }
    }
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.voice < 0; }),
                  voices_.end());
}

void MusicPlayer::setDreamcast(bool on)
{
    std::lock_guard<std::recursive_mutex> lock(mutex_);
    if (dreamcast_ == on)
        return;
    dreamcast_ = on;
    for (Voice& v : voices_)
        endVoice(v, false);
    voices_.clear();
}

int MusicPlayer::dreamcastSound(const MusicFile& file, int program, size_t layer, size_t split)
{
    if (dreamcastSounds_.find(file.name) == dreamcastSounds_.end())
        playLogLine("            Dreamcast instruments of " + file.name + ": " + std::to_string(file.dreamcast.programs.size()));
    std::map<int, int>& known = dreamcastSounds_[file.name];
    const int key = program << 16 | int(layer) << 8 | int(split);
    const auto found = known.find(key);
    if (found != known.end())
        return found->second;
    const SampleSplit& s = file.dreamcast.programs[size_t(program)].layers[layer].splits[split];
    const int sound = loadSoundSamples(s.samples.data(), int(s.samples.size()), 44100, s.loop ? int(s.loopStart) : 0);
    known[key] = sound;
    return sound;
}

void MusicPlayer::startDreamcastNote(int slot, const MusicEvent& e)
{
    voices_.erase(std::remove_if(voices_.begin(), voices_.end(), [](const Voice& v) { return v.voice < 0; }),
                  voices_.end());
    const Slot& sl = slots_[slot];
    if (sl.file < 0 || !sl.player.sequence)
        return;
    // A note with no strength lets the note go (as a note off)
    if (e.velocity == 0) {
        apply(slot, { MusicEvent::NoteOff, e.channel, 60, 0, e.written, 0 });
        return;
    }
    const MusicFile& file = files_[size_t(sl.file)];
    // The channel's MIDI program -> the instrument of the file, by the
    // sequence's table (FUN_004982cf reads them)
    int program = std::clamp(e.program, 0, 127);
    const size_t table = size_t(sl.player.sequence->table);
    if (table < file.tables.size())
        program = file.tables[table][size_t(program)];
    if (program == 0xFF || size_t(program) >= file.dreamcast.programs.size())
        return;
    // One note a channel, as the PC plays them: the one before is let go
    // (the music never holds two at once in a channel, but a section that
    // goes back to its loop skips the note off of a note still playing)
    for (Voice& v : voices_)
        if (v.slot == slot && v.channel == e.channel && v.release < 0)
            endVoice(v, true);
    const SampleProgram& instrument = file.dreamcast.programs[size_t(program)];
    for (size_t l = 0; l < instrument.layers.size(); l++)
        for (size_t s = 0; s < instrument.layers[l].splits.size(); s++) {
            const SampleSplit& split = instrument.layers[l].splits[s];
            if (e.written < split.lowNote || e.written > split.highNote || e.velocity < split.lowVelocity
                || e.velocity > split.highVelocity || split.samples.empty())
                continue;
            // All voices taken: the one let go longest ago gives its place
            // (else the oldest), as the Dreamcast's driver takes a channel
            if (int(voices_.size()) >= kMostDreamcastVoices) {
                auto oldest = std::max_element(voices_.begin(), voices_.end(), [](const Voice& a, const Voice& b) {
                    return (a.release >= 0) != (b.release >= 0) ? b.release >= 0 : a.release < b.release;
                });
                if (oldest->release < 0)
                    oldest = voices_.begin();
                endVoice(*oldest, false);
                voices_.erase(oldest);
            }
            const int sound = dreamcastSound(file, program, l, s);
            if (sound < 0)
                continue;
            Voice v;
            v.slot = slot;
            v.channel = e.channel;
            v.note = e.written;
            v.bendUp = instrument.layers[l].bendUp;
            v.bendDown = instrument.layers[l].bendDown;
            // Its pitch: its sample sounds its base note at 44100 a second,
            // and the note is played an octave down, as on the PC (the
            // Dreamcast's samples of the ambient sounds are the PC's ones
            // made shorter: they match the PC's pitch so, not a written note)
            v.pitch = std::pow(2.0f, (float(e.note - split.baseNote) + float(split.fineTune) / 256.0f) / 12.0f);
            // How its velocity makes it quieter is ours (as the MIDI makers
            // do: the square of it)
            const float strength = float(std::clamp(e.velocity, 0, 127)) / 127.0f;
            v.gain = strength * strength * float(split.level) / 255.0f
                     * (split.directLevel > 0 ? std::pow(10.0f, -3.0f * float(15 - split.directLevel) / 20.0f) : 0.0f);
            // A side of the chip's pan: the other side 3 dB lower a step
            v.panShift = (split.pan < 0 ? -0.5f : 0.5f) * (1.0f - std::pow(2.0f, -float(std::abs(split.pan)) / 2.0f));
            // Its loudness and filter, by its rates for this pitch
            VoiceShape shape;
            const auto rate = [&](int r) { return aicaEffectiveRate(r, split.keyScale, v.pitch); };
            shape.attack = aicaAttackMilliseconds(rate(split.attackRate));
            shape.decay1 = aicaDecayMilliseconds(rate(split.decay1Rate));
            shape.decayLevel = float(split.decayLevel << 5);
            shape.decay2 = aicaDecayMilliseconds(rate(split.decay2Rate));
            shape.release = aicaDecayMilliseconds(rate(split.releaseRate));
            shape.filter = split.filter;
            static const int kResonance[32] = { 2048,  1536,  1024,  512,   0,     -256,  -512,  -768,
                                                -1024, -1280, -1536, -1792, -2048, -2176, -2304, -2432,
                                                -2560, -2688, -2816, -2944, -3072, -3136, -3200, -3264,
                                                -3328, -3392, -3456, -3520, -3584, -3648, -3712, -3776 };
            shape.resonance = kResonance[split.resonance & 31];
            for (int k = 0; k < 5; k++)
                shape.filterLevels[k] = split.filterLevels[k];
            for (int k = 0; k < 4; k++)
                shape.filterTimes[k] = aicaDecayMilliseconds(rate(split.filterRates[k]));
            v.volume = voiceVolume(slot, e.channel) * v.gain;
            const float pan = std::clamp(voicePan(slot, e.channel) + v.panShift, 0.0f, 1.0f);
            v.voice = playShapedSound(sound, v.volume, pan, bendPitch(v), split.loop, SoundGroup::Music, shape);
            if (v.voice >= 0)
                voices_.push_back(v);
        }
}

float MusicPlayer::bendPitch(const Voice& v) const
{
    const int bend = v.slot >= 0 ? slots_[v.slot].player.bend[v.channel] : 8192;
    const float semitones = float(bend - 8192) / 8192.0f * float(bend >= 8192 ? v.bendUp : v.bendDown);
    return v.pitch * std::pow(2.0f, semitones / 12.0f);
}
