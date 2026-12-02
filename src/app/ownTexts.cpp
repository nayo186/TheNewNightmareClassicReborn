#include "ownTexts.h"

namespace {

// English, Spanish, French (Latin-1: \xE9 é, \xED í, \xF3 ó, \xEA ê, \xC9 É);
// short enough for the pause's column of names
const char* const kTexts[int(OwnText::Count)][3] = {
    { "Resume Game", "Continuar la partida", "Reprendre la partie" },
    { "Video", "V\xED" "deo", "Vid\xE9" "o" },
    { "Display", "Pantalla", "Affichage" },
    { "Fullscreen", "Pantalla completa", "Plein \xE9" "cran" },
    { "Window", "Ventana", "Fen\xEA" "tre" },
    { "Resolution", "Resoluci\xF3" "n", "R\xE9" "solution" },
    { "Screen", "Pantalla", "\xC9" "cran" },
    { "Antialiasing", "Antialiasing", "Anticr\xE9" "nelage" },
    { "Off", "No", "Non" },
    { "On", "S\xED", "Oui" },
    { "Frame Rate", "Fotogramas", "Images" },
    { "Unlimited", "Sin l\xED" "mite", "Illimit\xE9" },
    { "Vertical Sync", "Sincron\xED" "a vertical", "Synchro verticale" },
};

} // namespace

std::string ownText(GameLanguage language, OwnText text)
{
    const int k = int(text);
    if (k < 0 || k >= int(OwnText::Count))
        return {};
    return kTexts[k][language == GameLanguage::Spanish ? 1 : language == GameLanguage::French ? 2 : 0];
}

std::string latin1Upper(std::string text)
{
    for (char& c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        if ((u >= 'a' && u <= 'z') || (u >= 0xE0 && u <= 0xFE && u != 0xF7))
            c = char(u - 0x20);
    }
    return text;
}
