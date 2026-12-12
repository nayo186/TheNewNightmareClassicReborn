#include "sampleBank.h"

#include <algorithm>
#include <cmath>
#include <cstring>

namespace {

uint32_t u32(const uint8_t* d, size_t size, size_t at)
{
    return at + 4 <= size ? uint32_t(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | uint32_t(d[at + 3]) << 24) : 0;
}

uint16_t u16(const uint8_t* d, size_t size, size_t at)
{
    return at + 2 <= size ? uint16_t(d[at] | d[at + 1] << 8) : 0;
}

constexpr size_t kSplitSize = 48;
constexpr int kMostLayers = 4;

// The AICA's attack and decay times by effective rate (milliseconds;
// Neill Corlett's measures, as the emulators use them)
const float kAttackTime[64] = { -1, -1, 8100, 6900, 6000, 4800, 4000, 3400, 3000, 2400, 2000, 1700, 1500, 1200, 1000, 860,
                                760, 600, 500, 430, 380, 300, 250, 220, 190, 150, 130, 110, 95, 76, 63, 55, 47, 38, 31, 27,
                                24, 19, 15, 13, 12, 9.4f, 7.9f, 6.8f, 6.0f, 4.7f, 3.8f, 3.4f, 3.0f, 2.4f, 2.0f, 1.8f, 1.6f,
                                1.3f, 1.1f, 0.93f, 0.85f, 0.65f, 0.53f, 0.44f, 0.40f, 0.35f, 0, 0 };
const float kDecayTime[64] = { -1, -1, 118200, 101300, 88600, 70900, 59100, 50700, 44300, 35500, 29600, 25300, 22200,
                               17700, 14800, 12700, 11100, 8900, 7400, 6300, 5500, 4400, 3700, 3200, 2800, 2200, 1800,
                               1600, 1400, 1100, 920, 790, 690, 550, 460, 390, 340, 270, 230, 200, 170, 140, 110, 98,
                               85, 68, 57, 49, 43, 34, 28, 25, 22, 18, 14, 12, 11, 8.5f, 7.1f, 6.1f, 5.4f, 4.3f, 3.6f,
                               3.1f };

} // namespace

float aicaAttackMilliseconds(int rate)
{
    return kAttackTime[std::clamp(rate, 0, 63)];
}

float aicaDecayMilliseconds(int rate)
{
    return kDecayTime[std::clamp(rate, 0, 63)];
}

int aicaEffectiveRate(int rate, int keyScale, float pitch)
{
    int effective = rate * 2;
    if (keyScale < 15 && pitch > 0) {
        // The chip's octave and fraction of the note's rate
        const int octave = std::clamp(int(std::floor(std::log2(pitch))), -8, 7);
        const int fraction = int((pitch / std::ldexp(1.0f, octave) - 1.0f) * 1024.0f);
        effective += (fraction >> 9) & 1;
        effective += std::max(0, (keyScale + octave) * 2);
    }
    return std::min(effective, 63);
}

std::vector<int16_t> decodeAicaAdpcm(const uint8_t* data, size_t bytes, size_t samples)
{
    static const int kSteps[8] = { 230, 230, 230, 230, 307, 409, 512, 614 };
    std::vector<int16_t> out;
    out.reserve(samples);
    int history = 0, step = 127;
    for (size_t b = 0; b < bytes && out.size() < samples; b++)
        for (int half = 0; half < 2 && out.size() < samples; half++) {
            const int nibble = half == 0 ? data[b] & 15 : data[b] >> 4;
            history = history * 254 / 256;  // the chip's slow pull back to silence
            const int delta = nibble & 7;
            const int difference = std::min(((1 + 2 * delta) * step) >> 3, 32767);
            history = std::clamp(nibble & 8 ? history - difference : history + difference, -32768, 32767);
            step = std::clamp((kSteps[delta] * step) >> 8, 127, 24576);
            out.push_back(int16_t(history));
        }
    return out;
}

bool readSampleBank(const uint8_t* d, size_t size, SampleBank& out)
{
    out = SampleBank();
    if (size < 0x30 || std::memcmp(d, "SMPB", 4) != 0)
        return false;
    const size_t table = u32(d, size, 0x10), count = u32(d, size, 0x14);
    if (count > 512)
        return false;
    for (size_t p = 0; p < count; p++) {
        const size_t program = u32(d, size, table + 4 * p);
        SampleProgram prog;
        for (int l = 0; l < kMostLayers && program; l++) {
            const size_t layer = u32(d, size, program + 4 * size_t(l));
            if (!layer || layer + 16 > size)
                continue;
            const size_t splits = u32(d, size, layer), first = u32(d, size, layer + 4);
            SampleLayer list;
            list.bendUp = d[layer + 12];
            list.bendDown = d[layer + 13];
            for (size_t s = 0; s < splits && s < 128; s++) {
                const size_t at = first + kSplitSize * s;
                if (at + kSplitSize > size)
                    break;
                const uint8_t* x = d + at;
                SampleSplit split;
                const uint32_t tone = u16(d, size, at + 2) | uint32_t(x[0] & 0x7F) << 16;
                const bool adpcm = (x[1] & 1) != 0, pcm8 = !adpcm && (x[0] & 0x80) != 0;
                split.loop = (x[1] & 2) != 0;
                split.loopStart = u16(d, size, at + 4);
                const uint32_t end = u16(d, size, at + 6);
                const uint32_t amp = u32(d, size, at + 8);
                split.attackRate = int(amp & 31);
                split.decay1Rate = int(amp >> 6 & 31);
                split.decay2Rate = int(amp >> 11 & 31);
                split.releaseRate = int(amp >> 16 & 31);
                split.decayLevel = int(amp >> 21 & 31);
                split.keyScale = int(amp >> 26 & 15);
                split.resonance = x[0x14] & 31;
                for (int k = 0; k < 5; k++)
                    split.filterLevels[k] = u16(d, size, at + 0x16 + 2 * size_t(k)) & 0x1FFF;
                for (int k = 0; k < 4; k++)
                    split.filterRates[k] = x[0x20 + k] & 31;
                // On unless switched off (bit 5) or open and flat all along
                split.filter = !(x[0x14] & 0x20) && split.resonance != 4;
                for (int k = 0; k < 5; k++)
                    if (split.filterLevels[k] < 0x1FF8)
                        split.filter = !(x[0x14] & 0x20);
                split.pan = (x[0x12] & 0x10) ? -(x[0x12] & 15) : x[0x12] & 15;
                split.directLevel = std::min(int(x[0x13]), 15);
                split.level = uint8_t(~x[0x15]);
                split.lowNote = x[0x24];
                split.highNote = x[0x25];
                split.baseNote = x[0x26];
                split.fineTune = int8_t(x[0x27]);
                split.lowVelocity = x[0x2B];
                split.highVelocity = x[0x2C];
                if (tone && end > 0 && tone < size) {
                    if (adpcm)
                        split.samples = decodeAicaAdpcm(d + tone, std::min(size - tone, size_t(end + 1) / 2), end);
                    else if (pcm8)
                        for (uint32_t k = 0; k < end && tone + k < size; k++)
                            split.samples.push_back(int16_t(int8_t(d[tone + k]) * 256));
                    else
                        for (uint32_t k = 0; k < end && tone + 2 * k + 2 <= size; k++)
                            split.samples.push_back(int16_t(u16(d, size, tone + 2 * k)));
                }
                if (split.loopStart >= split.samples.size())
                    split.loop = false;
                list.splits.push_back(std::move(split));
            }
            prog.layers.push_back(std::move(list));
        }
        out.programs.push_back(std::move(prog));
    }
    return true;
}
