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
    { "Improved flashlight", "Linterna mejorada", "Lampe am\xE9lior\xE9" "e" },
    { "Anisotropic filtering", "Filtro anis\xF3" "tropo", "Filtrage anisotrope" },
    { "Film grain", "Granulado", "Grain de film" },
    { "Dreamcast music", "M\xFAsica de Dreamcast", "Musique Dreamcast" },
    { "Boss life bar", "Barra de vida del jefe", "Barre de vie du boss" },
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
    { "Aspect", "Proporci\xF3n", "Format" },
};

// Russian (Windows-1251, as the Russian edition's alone4.exe: only the
// letters \xC0..\xFF, the ones of its fonts), in the same order
const char* const kRussian[int(OwnText::Count)] = {
    "\xCF\xF0\xEE\xE4\xEE\xEB\xE6\xE8\xF2\xFC \xE8\xE3\xF0\xF3",
    "\xC2\xE8\xE4\xE5\xEE",
    "\xDD\xEA\xF0\xE0\xED",
    "\xCF\xEE\xEB\xED\xFB\xE9 \xFD\xEA\xF0\xE0\xED",
    "\xCE\xEA\xED\xEE",
    "\xD0\xE0\xE7\xF0\xE5\xF8\xE5\xED\xE8\xE5",
    "\xDD\xEA\xF0\xE0\xED",
    "\xD1\xE3\xEB\xE0\xE6\xE8\xE2\xE0\xED\xE8\xE5",
    "\xC2\xFB\xEA\xEB",
    "\xC2\xEA\xEB",
    "\xD7\xE0\xF1\xF2\xEE\xF2\xE0 \xEA\xE0\xE4\xF0\xEE\xE2",
    "\xC1\xE5\xE7 \xEE\xE3\xF0\xE0\xED\xE8\xF7\xE5\xED\xE8\xE9",
    "\xD1\xE8\xED\xF5\xF0\xEE\xED\xE8\xE7\xE0\xF6\xE8\xFF",
    "\xD2\xE5\xED\xE8",
    "\xCC\xFF\xE3\xEA\xE8\xE5",
    "\xCE\xF0\xE8\xE3\xE8\xED\xE0\xEB\xFC\xED\xFB\xE5",
    "\xC3\xF0\xE0\xF4\xE8\xF7\xE5\xF1\xEA\xE8\xE9 API",
    "\xC8\xED\xF1\xF2\xF0\xF3\xEC\xE5\xED\xF2\xFB",
    "HD-\xF4\xEE\xED\xFB",
    "HD-\xF2\xE5\xEA\xF1\xF2\xF3\xF0\xFB",
    "\xC4\xE2\xE8\xE6\xE5\xED\xE8\xE5 \xE3\xF3\xE1",
    "\xD3\xEB\xF3\xF7\xF8\xE5\xED\xED\xFB\xE9 \xF4\xEE\xED\xE0\xF0\xFC",
    "\xC0\xED\xE8\xE7\xEE\xF2\xF0\xEE\xEF\xED\xE0\xFF \xF4\xE8\xEB\xFC\xF2\xF0\xE0\xF6\xE8\xFF",
    "\xC7\xE5\xF0\xED\xE8\xF1\xF2\xEE\xF1\xF2\xFC",
    "\xCC\xF3\xE7\xFB\xEA\xE0 Dreamcast",
    "\xCF\xEE\xEB\xEE\xF1\xEA\xE0 \xE6\xE8\xE7\xED\xE8 \xE1\xEE\xF1\xF1\xE0",
    "\xDD\xEA\xF1\xEF\xEE\xF0\xF2 \xF4\xEE\xED\xEE\xE2 \xE8 \xEC\xE0\xF1\xEE\xEA",
    "\xDD\xEA\xF1\xEF\xEE\xF0\xF2 \xF2\xE5\xEA\xF1\xF2\xF3\xF0 \xEC\xEE\xE4\xE5\xEB\xE5\xE9",
    "\xC7\xE0\xEA\xF0\xFB\xF2\xFC",
    "\xDD\xEA\xF1\xEF\xEE\xF0\xF2",
    "\xC3\xEE\xF2\xEE\xE2\xEE",
    "\xD1\xEE\xF5\xF0\xE0\xED\xE5\xED\xEE \xE2",
    "\xD1\xE2\xEE\xE8 \xE8\xE7\xEE\xE1\xF0\xE0\xE6\xE5\xED\xE8\xFF \xE2",
    "\xD4\xEE\xED\xFB",
    "\xD1\xEE\xF5\xF0\xE0\xED\xFF\xE5\xF2 \xE2\xF1\xE5 \xF4\xEE\xED\xFB \xE8\xE3\xF0\xFB \xE8 \xE8\xF5 \xEC\xE0\xF1\xEA\xE8 \xE2 \xE2\xE8\xE4\xE5 PNG. \xC8\xE7\xEE\xE1\xF0\xE0\xE6\xE5\xED\xE8\xFF \xF1 \xF2\xE5\xEC \xE6\xE5 \xE8\xEC\xE5\xED\xE5\xEC \xE2 Backgrounds \xE8 Masks \xEF\xEE\xEA\xE0\xE7\xFB\xE2\xE0\xFE\xF2\xF1\xFF \xE2\xEC\xE5\xF1\xF2\xEE \xE8\xE3\xF0\xEE\xE2\xFB\xF5, \xEB\xFE\xE1\xEE\xE3\xEE \xF0\xE0\xE7\xEC\xE5\xF0\xE0.",
    "\xC2\xE2\xE5\xF0\xF5/\xE2\xED\xE8\xE7: \xE2\xFB\xE1\xEE\xF0     Enter, \xC4\xE5\xE9\xF1\xF2\xE2\xE8\xE5 \xE8\xEB\xE8 A: \xEF\xF0\xE8\xED\xFF\xF2\xFC     F1, Esc, B \xE8\xEB\xE8 Back: \xE7\xE0\xEA\xF0\xFB\xF2\xFC",
    "\xCF\xF0\xE8\xF6\xE5\xEB",
    "\xD0\xE0\xE4\xE8\xEE",
    "\xCA\xE0\xF0\xF2\xE0",
    "\xCF\xE0\xF3\xE7\xE0",
    "\xC4\xE2\xE0\xE6\xE4\xFB \xE1\xFB\xF1\xF2\xF0\xEE \xED\xE0\xE7\xE0\xE4: \xF0\xE0\xE7\xE2\xEE\xF0\xEE\xF2",
    "\xCA\xEB\xE0\xE2\xE8\xE0\xF2\xF3\xF0\xE0",
    "\xC3\xE5\xE9\xEC\xEF\xE0\xE4",
    "\xC4\xE2\xE8\xE6\xE5\xED\xE8\xE5",
    "\xD5\xEE\xE4\xFC\xE1\xE0/\xEF\xEE\xE2\xEE\xF0\xEE\xF2",
    "\xC8\xED\xF1\xF2\xF0\xF3\xEC\xE5\xED\xF2\xFB",
    "\xD4\xEE\xF0\xEC\xE0\xF2",
};
static_assert(sizeof(kRussian) / sizeof(kRussian[0]) == 47, "a Russian text for each text");

// Portuguese (Latin-1, of Brazil, as the CD edition's own texts), in the same order
const char* const kPortuguese[int(OwnText::Count)] = {
    "Retornar ao jogo",
    "V\xED" "deo",
    "Tela",
    "Tela cheia",
    "Janela",
    "Resolu\xE7\xE3o",
    "Tela",
    "Antisserrilhado",
    "N\xE3o",
    "Sim",
    "Quadros",
    "Ilimitado",
    "Sincronia vertical",
    "Sombras",
    "Suaves",
    "Originais",
    "API gr\xE1" "fica",
    "Ferramentas",
    "Cen\xE1rios HD",
    "Texturas HD",
    "Sincronia labial",
    "Lanterna melhorada",
    "Filtragem anisotr\xF3pica",
    "Granula\xE7\xE3o",
    "M\xFAsica do Dreamcast",
    "Barra de vida do chefe",
    "Exportar cen\xE1rios e m\xE1scaras",
    "Exportar texturas dos modelos",
    "Fechar",
    "Exportando",
    "Conclu\xED" "do",
    "Exportados para",
    "Imagens pr\xF3prias em",
    "Cen\xE1rios",
    "Salva todos os cen\xE1rios do jogo e suas m\xE1scaras como imagens PNG. Imagens com o mesmo nome em Backgrounds e Masks aparecem no lugar das do jogo, em qualquer tamanho.",
    "Cima/Baixo: escolher     Enter, Usar ou A: aceitar     F1, Esc, B ou Back: fechar",
    "Mirar",
    "R\xE1" "dio",
    "Mapa",
    "Pausa",
    "Recuar duas vezes r\xE1pido: meia-volta",
    "Teclado",
    "Controle",
    "Mover-se",
    "Andar/girar",
    "Ferramentas",
    "Propor\xE7\xE3o",
};
static_assert(sizeof(kPortuguese) / sizeof(kPortuguese[0]) == 47, "a Portuguese text for each text");

} // namespace

std::string ownText(GameLanguage language, OwnText text)
{
    const int k = int(text);
    if (k < 0 || k >= int(OwnText::Count))
        return {};
    if (language == GameLanguage::Russian)
        return kRussian[k];
    if (language == GameLanguage::Portuguese)
        return kPortuguese[k];
    return kTexts[k][language == GameLanguage::Spanish ? 1 : language == GameLanguage::French ? 2 : 0];
}

std::string ownTextUtf8(GameLanguage language, OwnText text)
{
    std::string out;
    for (char c : ownText(language, text)) {
        const unsigned char u = static_cast<unsigned char>(c);
        unsigned code = u;
        if (language == GameLanguage::Russian && u >= 0xC0)
            code = 0x410 + (u - 0xC0);  // Windows-1251: \xC0..\xFF are \u0410..\u044F
        if (code < 0x80)
            out += char(code);
        else if (code < 0x800) {
            out += char(0xC0 | (code >> 6));
            out += char(0x80 | (code & 0x3F));
        }
    }
    return out;
}

std::string latin1Upper(std::string text)
{
    for (char& c : text) {
        const unsigned char u = static_cast<unsigned char>(c);
        // 0xF7 and 0xFF: Russian letters (the Latin-1 ones are not in our texts)
        if ((u >= 'a' && u <= 'z') || u >= 0xE0)
            c = char(u - 0x20);
    }
    return text;
}
