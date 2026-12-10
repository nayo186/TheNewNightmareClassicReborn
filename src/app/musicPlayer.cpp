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
            if (v.slot == slot && v.channel == e.channel && v.release < 0)
                endVoice(v, true);
        break;
    case MusicEvent::Volume:
    case MusicEvent::Pan:
        // The notes of the channel playing follow (FUN_0049b906, FUN_0049b988)
        for (Voice& v : voices_)
            if (v.slot == slot && v.channel == e.channel && v.voice >= 0 && v.release < 0) {
                v.volume = voiceVolume(slot, e.channel);
                setVoiceVolume(v.voice, v.volume, voicePan(slot, e.channel));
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
        if (v.voice >= 0 && v.release >= 0) {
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
