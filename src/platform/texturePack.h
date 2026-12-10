#pragma once

// The player's pictures (backgrounds, masks, textures of the models, menus):
// loose files in the folders of UserData, or texture packs, as in the other
// Classic Reborn games. A texture pack is a ZIP with the extension .texture
// in UserData itself (UserData\nayo_NewNightmareV1.texture), holding the same
// folders: Backgrounds/L001_C01_D.jpg, Masks/..., Textures/T128_....png,
// Menus/... (tools/makeTexturePack.py makes one). Its pictures are read
// straight from it, nothing is extracted. A loose file comes before a pack's,
// so a single picture can still be changed; with several packs, the one whose
// name comes first in the alphabet wins. Reading is safe from several
// threads (the backgrounds are read on threads of their own).

#include <cstdint>
#include <string>
#include <vector>

// Looks for the packs in UserData (when the game starts) and says in the play
// log what each one holds
void openTexturePacks();

// The player's picture "<folder>/<name>.<png, jpg, jpeg, bmp or tga>"
// ("Backgrounds", "L001_C01_D"): the loose file of UserData if there is one,
// else a pack's. As colours 0xAABBGGRR; false if there is none
bool readUserPicture(const std::string& folder, const std::string& name, int& width, int& height,
                     std::vector<uint32_t>& rgba);

// The same as bytes of grey (masks)
bool readUserGreyPicture(const std::string& folder, const std::string& name, int& width, int& height,
                         std::vector<uint8_t>& grey);
