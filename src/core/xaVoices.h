#pragma once

// The voices of the radio scenes (FUN_00480e32, "PlayXa %d"): Xa.txt in the
// game's folder (scrambled as the .csv tables) gives for each voice number a
// line "file,entry": the entry of xa\XaNN.xa, an AFS archive ("AFS\0", how
// many entries, then offset and size of each) whose entries are CRI ADX
// sounds (mono, 22050 a second, 4 bits a sample). The PC game does not play
// those: a table of its executable gives for each file and entry the name
// of a sound of Dialog\ (FUN_0049b9f3: 92 files of 16 entries, "CA_ING_12"
// first; FUN_0049ba6c plays Dialog\<name>.wav), the ones that change with
// the language.

#include <cstdint>
#include <string>
#include <utility>
#include <vector>

class XaVoices {
public:
    // Reads Xa.txt of the data folder. False if it is missing
    bool load(const std::string& dataFolder);

    // How many voices there are
    int count() const { return int(places_.size()); }

    // The sound of Dialog\ the PC game plays for a voice (its full path), or
    // "" if the executable's table or the file is missing
    std::string dialogFile(int voice) const;

    // The sound of a voice: 16-bit samples, mono, and their rate. False if it
    // cannot be read
    bool read(int voice, std::vector<int16_t>& samples, int& rate) const;

private:
    void readDialogNames(const std::string& dataFolder);

    std::string folder_, dialogFolder_;
    std::vector<std::pair<int, int>> places_;  // file, entry
    std::vector<std::vector<std::string>> dialogNames_;  // by file, by entry
};

// Decodes a CRI ADX sound (encoding 3: frames of a 16-bit scale and 32
// samples of 4 bits, predicted from the two before with coefficients from
// its high-pass frequency), the first channel only. False if it is not one
bool decodeAdx(const uint8_t* data, size_t size, std::vector<int16_t>& samples, int& rate);
