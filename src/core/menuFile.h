#pragma once

// The files of the game's menus: menu\menu2 (title and options), select2
// (choosing Carnby or Aline), ingame2 (pause). Gzip chunk files like the
// levels' (docs/FORMATOS.md, "Menús"):
//
// - DR2D (FUN_0048875a): the pictures. A count, then each one aligned to 32
//   bytes: its name (32 bytes), width, height, a kind (u16, 0 in every
//   file), the width and height it uses of it, and aligned to 32 its pixels
//   (16 bits, 1-5-5-5: the top bit is opaque).
// - DRAM: the menu's pages (not studied yet) with, at +0x12 of its header,
//   how many fonts and at +0x48 where (0x28 bytes each, FUN_0046de3b): where
//   its letters are, its picture's name. The letters ("SPC\0", a count, 0,
//   then 8 bytes a letter: top, right end of its ink, height, where the next
//   one starts, back to the left at a new row) are drawn for the codes
//   alone4.exe's table gives them (Latin-1 in GOG's editions, Windows-1251
//   in the Russian one); and at +0x50
//   the menu's texts (pointers to English texts: "New Game"...); at +0x58
//   a list of tables, texts of numbers (the inventory's, INT\inventN).

#include <cstdint>
#include <string>
#include <vector>

// A picture of a menu, as colours 0xAABBGGRR (alpha 0: a hole)
struct MenuPicture {
    std::string name;
    int width = 0, height = 0;  // of the pixels
    int usedWidth = 0, usedHeight = 0;  // what is drawn of them, from the top left
    std::vector<uint32_t> rgba;
};

// Where a letter of a menu font is on its picture (pixels)
struct MenuGlyph {
    int left = 0, top = 0, right = 0, bottom = 0;
    int rowTop = 0;  // the highest top of its row: the letters line up by it
};

// A font of a menu: its picture's name and its letters by character code
// (right == left: none)
struct MenuFont {
    std::string picture;
    MenuGlyph glyphs[256];
    int height = 0;  // of its line
};

struct MenuFile {
    std::vector<MenuPicture> pictures;
    std::vector<MenuFont> fonts;
    std::vector<std::string> texts;
    std::vector<std::string> tables;  // texts of lists of numbers (+0x58 of the DRAM)
    std::vector<uint8_t> block;  // the DRAM block itself (the puzzle screens run its scripts)
};

// Reads a menu file (relative to the data folder: "menu\\menu2"). False if
// it is missing or not as expected
bool loadMenuFile(const std::string& dataFolder, const std::string& relativePath, MenuFile& out);

// The PC version's own texts of a menu file (the English alone4.exe): the
// game adds up the letters of all the file's texts (as signed bytes) and, if
// the game's folder has Provider\<that sum in hex>.txt, takes its texts
// instead, in order, each between "[START]" and "[END]" lines ("ENTER to
// accept" for the console's "<button> button to accept"). Done by
// loadMenuFile; false if there is no such file
bool applyProviderTexts(const std::string& dataFolder, MenuFile& menu);

// The console's buttons of the menu's texts as the PC's keys, for an edition
// without those Provider texts (GOG's French one): "Bouton '<accept> pour
// accepter" -> "ENTREE pour accepter", "Bouton <back>" -> "ECHAP". Done by
// loadMenuFile when applyProviderTexts finds nothing
void namePcKeys(MenuFile& menu);

// A picture of the menu by its name (nullptr: none)
const MenuPicture* menuPicture(const MenuFile& menu, const std::string& name);
