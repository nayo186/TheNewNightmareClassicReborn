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
    { "Shadows", "Sombras", "Ombres" },
    { "Soft", "Suaves", "Douces" },
    { "Original", "Originales", "Originales" },
    { "Graphics API", "API gr\xE1" "fica", "API graphique" },
    { "Tools", "Herramientas", "Outils" },
    { "HD backgrounds", "Fondos HD", "D\xE9" "cors HD" },
    { "HD textures", "Texturas HD", "Textures HD" },
    { "Lip sync", "Movimiento de labios", "Synchro labiale" },
    { "Fine flashlight", "Linterna fina", "Lampe pr\xE9" "cise" },
    { "Anisotropic filtering", "Filtro anis\xF3" "tropo", "Filtrage anisotrope" },
    { "Film grain", "Granulado", "Grain de film" },
    { "Export backgrounds and masks", "Exportar fondos y m\xE1" "scaras", "Exporter d\xE9" "cors et masques" },
    { "Export model textures", "Exportar texturas de modelos", "Exporter les textures des mod\xE8" "les" },
    { "Close", "Cerrar", "Fermer" },
    { "Exporting", "Exportando", "Exportation" },
    { "Done", "Hecho", "Termin\xE9" },
    { "Exported to", "Exportados a", "Export\xE9" "s dans" },
    { "Own pictures in", "Im\xE1" "genes propias en", "Images personnelles dans" },
    { "Backgrounds", "Fondos", "D\xE9" "cors" },
    { "Saves every background of the game and its mask as PNG pictures. Pictures with the same name in "
      "Backgrounds and Masks are shown instead of the game's, at any size.",
      "Guarda todos los fondos del juego y sus m\xE1" "scaras como im\xE1" "genes PNG. Las im\xE1" "genes con el mismo "
      "nombre en Backgrounds y Masks se ven en lugar de las del juego, a cualquier tama\xF1" "o.",
      "Enregistre tous les d\xE9" "cors du jeu et leurs masques en images PNG. Les images de m\xEA" "me nom dans "
      "Backgrounds et Masks remplacent celles du jeu, \xE0" " n'importe quelle taille." },
    { "Up/Down: choose     Enter, Use or A: accept     F1, Esc, B or Back: close",
      "Arriba/Abajo: elegir     Intro, Usar o A: aceptar     F1, Esc, B o Back: cerrar",
      "Haut/Bas : choisir     Entr\xE9" "e, Utiliser ou A : valider     F1, \xC9" "chap, B ou Back : fermer" },
    { "Aim", "Apuntar", "Viser" },
    { "Radio", "Radio", "Radio" },
    { "Map", "Mapa", "Carte" },
    { "Pause", "Pausa", "Pause" },
    { "Walk back twice quickly: turn around",
      "Atr\xE1" "s dos veces r\xE1" "pido: media vuelta",
      "Reculer deux fois vite : demi-tour" },
    { "Keyboard", "Teclado", "Clavier" },
    { "Controller", "Mando", "Manette" },
    { "Move", "Moverse", "Se d\xE9" "placer" },
    { "Walk/turn", "Andar/girar", "Marcher/tourner" },
    { "Tools", "Herramientas", "Outils" },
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
