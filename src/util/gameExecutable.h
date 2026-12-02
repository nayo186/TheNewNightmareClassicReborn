#pragma once

// The game's executable (alone4.exe of the player) read as it is in memory:
// its sections, to turn addresses into places of the file and back, and to
// find its tables by their contents (the English and Spanish ones differ in
// their addresses)

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

class Executable {
public:
    // Reads the sections of the file's bytes (kept by reference)
    explicit Executable(const std::vector<uint8_t>& d) : d_(d)
    {
        if (d.size() < 0x40)
            return;
        const uint32_t pe = u32(0x3C);
        if (size_t(pe) + 0x18 > d.size() || std::memcmp(d.data() + pe, "PE\0\0", 4) != 0)
            return;
        const uint16_t sections = u16(pe + 6), optional = u16(pe + 20);
        base_ = u32(pe + 24 + 28);
        for (uint16_t k = 0; k < sections; k++) {
            const size_t s = size_t(pe) + 24 + optional + 40 * size_t(k);
            if (s + 40 > d.size())
                return;
            sections_.push_back({ u32(s + 12), std::max(u32(s + 8), u32(s + 16)), u32(s + 20), u32(s + 16) });
        }
        good_ = true;
    }

    // False if it is not a Windows executable
    bool good() const { return good_; }
    // A value at a place of the file (0 past its end)
    uint32_t u32(size_t at) const
    {
        uint32_t v = 0;
        if (at + 4 <= d_.size())
            std::memcpy(&v, d_.data() + at, 4);
        return v;
    }
    // The same, 16 bits
    uint16_t u16(size_t at) const
    {
        uint16_t v = 0;
        if (at + 2 <= d_.size())
            std::memcpy(&v, d_.data() + at, 2);
        return v;
    }
    // The place in the file of an address, or 0 if it is not in the file
    size_t place(uint32_t address) const
    {
        const uint32_t rva = address - base_;
        for (const Section& s : sections_)
            if (rva >= s.address && rva < s.address + s.size && rva - s.address < s.rawSize)
                return s.raw + (rva - s.address);
        return 0;
    }
    // The address of a place of the file, or 0 if it is not loaded
    uint32_t address(size_t place) const
    {
        for (const Section& s : sections_)
            if (place >= s.raw && place < size_t(s.raw) + s.rawSize)
                return base_ + s.address + uint32_t(place - s.raw);
        return 0;
    }
    // The text at an address ("" if none)
    std::string text(uint32_t address) const
    {
        const size_t at = place(address);
        if (at == 0)
            return {};
        std::string s;
        for (size_t k = at; k < d_.size() && d_[k] != 0 && s.size() < 256; k++)
            s += char(d_[k]);
        return s;
    }
    // Where a text is (as a whole, with its zero), or 0
    size_t findText(const char* text) const
    {
        const size_t n = std::strlen(text) + 1;
        auto it = std::search(d_.begin(), d_.end(), text, text + n);
        while (it != d_.end()) {
            const size_t at = size_t(it - d_.begin());
            if (at == 0 || d_[at - 1] == 0)
                return at;
            it = std::search(it + 1, d_.end(), text, text + n);
        }
        return 0;
    }
    // The first place (4-byte aligned) holding a value, or 0
    size_t findValue(uint32_t value, size_t from = 0) const
    {
        for (size_t at = from & ~size_t(3); at + 4 <= d_.size(); at += 4)
            if (u32(at) == value)
                return at;
        return 0;
    }

private:
    struct Section {
        uint32_t address, size, raw, rawSize;
    };
    const std::vector<uint8_t>& d_;
    std::vector<Section> sections_;
    uint32_t base_ = 0;
    bool good_ = false;
};
