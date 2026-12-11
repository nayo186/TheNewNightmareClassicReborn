#include "launcherText.h"

#include <SDL3/SDL.h>

#include <cstring>

namespace {

// English, Spanish, French
const char* const kTexts[][3] = {
    { "Interface", "Interfaz", "Interface" },
    { "Shadow Island, 2001. Edward Carnby and Aline Cedrac look for three ancient tablets, and the island is not empty.",
      "Shadow Island, 2001. Edward Carnby y Aline Cedrac buscan tres tablillas antiguas, y la isla no está vacía.",
      "Shadow Island, 2001. Edward Carnby et Aline Cedrac cherchent trois tablettes anciennes, et l'île n'est pas déserte." },
    { "PLAY", "JUGAR", "JOUER" },
    { "Video, sound and controls: Options inside the game", "Video, sonido y controles: Opciones dentro del juego",
      "Vidéo, son et commandes : Options dans le jeu" },
    { "Game data", "Datos del juego", "Données du jeu" },
    { "Browse...", "Examinar...", "Parcourir..." },
    { "About", "Acerca de", "À propos" },
    { "Exit", "Salir", "Quitter" },
    { "Game not found: choose its folder with Browse...", "Juego no encontrado: elige su carpeta con Examinar...",
      "Jeu introuvable : choisissez son dossier avec Parcourir..." },
    { "Alone in the Dark: The New Nightmare is not in that folder",
      "Alone in the Dark: The New Nightmare no está en esa carpeta",
      "Alone in the Dark: The New Nightmare n'est pas dans ce dossier" },
    { "Choose the folder of Alone in the Dark: The New Nightmare",
      "Elige la carpeta de Alone in the Dark: The New Nightmare",
      "Choisissez le dossier d'Alone in the Dark: The New Nightmare" },
    { "Checking the game files...", "Comprobando los archivos del juego...", "Vérification des fichiers du jeu..." },
    { "%d of %d files", "%d de %d archivos", "%d sur %d fichiers" },
    { "all files OK", "todos los archivos bien", "tous les fichiers OK" },
    { "%d files missing", "faltan %d archivos", "%d fichiers manquants" },
    { "%d files differ from GOG's", "%d archivos distintos a los de GOG", "%d fichiers différents de ceux de GOG" },
    { "GOG", "GOG", "GOG" },
    { "Steam", "Steam", "Steam" },
    { "Copy", "Copia", "Copie" },
    { "CD images", "Imágenes de CD", "Images de CD" },
    { "English", "Inglés", "Anglais" },
    { "Spanish", "Español", "Espagnol" },
    { "French", "Francés", "Français" },
    { "Russian", "Ruso", "Russe" },
    { "Portuguese", "Portugués", "Portugais" },
    { "language not known", "idioma desconocido", "langue inconnue" },
    { "Some game files are missing or differ", "Faltan archivos del juego o son distintos",
      "Des fichiers du jeu manquent ou sont différents" },
    { "The game may not work, get stuck or close. Installing it again from GOG fixes it.",
      "El juego puede no funcionar, trabarse o cerrarse. Se arregla instalándolo de nuevo desde GOG.",
      "Le jeu peut ne pas fonctionner, se bloquer ou se fermer. Le réinstaller depuis GOG le corrige." },
    { "Play anyway", "Jugar igualmente", "Jouer quand même" },
    { "Cancel", "Cancelar", "Annuler" },
    { "A new engine for Alone in the Dark: The New Nightmare (Darkworks, 2001), to play it well on today's "
      "computers. It needs your own copy of the game (GOG).\n\nMade by nayo186.\n\nUses SDL, bgfx, Dear ImGui, "
      "zlib, FFmpeg and the Inter font (SIL Open Font License). The cover and the pictures belong to their owners.",
      "Un motor nuevo para Alone in the Dark: The New Nightmare (Darkworks, 2001), para jugarlo bien en los equipos "
      "de hoy. Necesita tu propia copia del juego (GOG).\n\nHecho por nayo186.\n\nUsa SDL, bgfx, Dear ImGui, zlib, "
      "FFmpeg y la letra Inter (SIL Open Font License). La portada y las imágenes son de sus dueños.",
      "Un nouveau moteur pour Alone in the Dark: The New Nightmare (Darkworks, 2001), pour y jouer bien sur les "
      "ordinateurs d'aujourd'hui. Il faut votre propre copie du jeu (GOG).\n\nFait par nayo186.\n\nUtilise SDL, "
      "bgfx, Dear ImGui, zlib, FFmpeg et la police Inter (SIL Open Font License). La couverture et les images "
      "appartiennent à leurs propriétaires." },
    { "Close", "Cerrar", "Fermer" },
    { "NewNightmare.exe could not be started", "No se pudo abrir NewNightmare.exe",
      "Impossible de lancer NewNightmare.exe" },
    { "Update", "Actualizar", "Mettre à jour" },
    { "Updates", "Actualizaciones", "Mises à jour" },
    { "Looking for a new version...", "Buscando una versión nueva...", "Recherche d'une nouvelle version..." },
    { "You have the latest version (%s).", "Ya tienes la última versión (%s).", "Vous avez la dernière version (%s)." },
    { "Could not look for updates (no connection?).", "No se pudo buscar actualizaciones (¿sin conexión?).",
      "Impossible de rechercher des mises à jour (pas de connexion ?)." },
    { "A new version is available: %s (you have %s). Install it now? Your settings, saves and copy of the game "
      "are kept.",
      "Hay una versión nueva: %s (tienes la %s). ¿Instalarla ahora? Tus opciones, partidas y copia del juego se "
      "conservan.",
      "Une nouvelle version est disponible : %s (vous avez la %s). L'installer maintenant ? Vos options, "
      "sauvegardes et copie du jeu sont conservées." },
    { "Install", "Instalar", "Installer" },
    { "Not now", "Ahora no", "Plus tard" },
    { "Downloading and installing %s...", "Descargando e instalando la %s...",
      "Téléchargement et installation de la %s..." },
    { "Updated to %s. The launcher will close: open it again.",
      "Actualizado a la %s. El launcher se cerrará: vuelve a abrirlo.",
      "Mis à jour vers la %s. Le lanceur va se fermer : ouvrez-le à nouveau." },
    { "The update could not be installed; nothing was changed.",
      "No se pudo instalar la actualización; no se cambió nada.",
      "La mise à jour n'a pas pu être installée ; rien n'a été modifié." },
    { "HD backgrounds", "Fondos HD", "Décors HD" },
    { "Improved backgrounds", "Fondos mejorados", "Décors améliorés" },
    { "The game's backgrounds redrawn at 2560 x 1920, in one file (a texture pack) kept in UserData. A work in "
      "progress: not every camera is done yet, the others look as in the original. In the game, F1 \xE2\x86\x92 "
      "HD backgrounds turns them on and off.",
      "Los fondos del juego redibujados a 2560 x 1920, en un solo archivo (un paquete de texturas) que se guarda en "
      "UserData. Todavía en progreso: aún no están todas las cámaras; las demás se ven como en el original. En el "
      "juego, F1 \xE2\x86\x92 Fondos HD los enciende y apaga.",
      "Les décors du jeu redessinés en 2560 x 1920, dans un seul fichier (un pack de textures) gardé dans "
      "UserData. En cours : toutes les caméras ne sont pas encore faites, les autres sont comme dans l'original. "
      "Dans le jeu, F1 \xE2\x86\x92 Décors HD les active ou les désactive." },
    { "Not installed (%d MB).", "No instalado (%d MB).", "Non installé (%d Mo)." },
    { "Installed: the game uses them.", "Instalado: el juego los usa.", "Installé : le jeu les utilise." },
    { "Downloading... %d%%", "Descargando... %d%%", "Téléchargement... %d%%" },
    { "The download failed (no connection?); nothing was kept.",
      "La descarga falló (¿sin conexión?); no se guardó nada.",
      "Le téléchargement a échoué (pas de connexion ?) ; rien n'a été gardé." },
    { "Download", "Descargar", "Télécharger" },
    { "Remove", "Quitar", "Supprimer" },
    { "Import game...", "Importar juego...", "Importer le jeu..." },
    { "Game not found: copy GOG's game folder to the phone and choose it with Import game...",
      "Juego no encontrado: copia la carpeta del juego de GOG al móvil y elígela con Importar juego...",
      "Jeu introuvable : copiez le dossier du jeu de GOG sur le téléphone et choisissez-le avec Importer le jeu..." },
    { "Importing the game", "Importando el juego", "Importation du jeu" },
    { "Choose the folder of the game (or the UserData folder of the PC version) in Android's window.",
      "Elige la carpeta del juego (o la carpeta UserData de la versión de PC) en la ventana de Android.",
      "Choisissez le dossier du jeu (ou le dossier UserData de la version PC) dans la fenêtre d'Android." },
    { "Copying into the app... %d of %d MB", "Copiando en la app... %d de %d MB",
      "Copie dans l'application... %d sur %d Mo" },
    { "That folder does not hold the game (its levels folder), or it could not be copied (is there room?).",
      "Esa carpeta no tiene el juego (su carpeta levels), o no se pudo copiar (¿hay espacio?).",
      "Ce dossier ne contient pas le jeu (son dossier levels), ou il n'a pas pu être copié (reste-t-il de la place ?)." },
    { "Android's installer will ask you to confirm the update to %s.",
      "El instalador de Android te pedirá confirmar la actualización a la %s.",
      "L'installateur d'Android vous demandera de confirmer la mise à jour vers la %s." },
    { "Game language", "Idioma del juego", "Langue du jeu" },
    { "%s (the game's)", "%s (el del juego)", "%s (celle du jeu)" },
    { "An older version is installed (the game uses it). The new one has more backgrounds: %d MB.",
      "Tienes una versión anterior (el juego la usa). La nueva trae más fondos: %d MB.",
      "Une version plus ancienne est installée (le jeu l'utilise). La nouvelle a plus de décors : %d Mo." },
};

// Russian, in the same order
const char* const kRussian[] = {
    "Интерфейс",
    "Остров Шэдоу, 2001 год. Эдвард Карнби и Элин Сэдрак ищут три древние таблички, и остров не пуст.",
    "ИГРАТЬ",
    "Видео, звук и управление: «Настройки» в самой игре",
    "Данные игры",
    "Обзор...",
    "О программе",
    "Выход",
    "Игра не найдена: выберите её папку кнопкой «Обзор...»",
    "Alone in the Dark: The New Nightmare нет в этой папке",
    "Выберите папку Alone in the Dark: The New Nightmare",
    "Проверка файлов игры...",
    "%d из %d файлов",
    "все файлы в порядке",
    "не хватает файлов: %d",
    "отличаются от GOG: %d",
    "GOG",
    "Steam",
    "Копия",
    "Образы CD",
    "Английский",
    "Испанский",
    "Французский",
    "Русский",
    "Португальский",
    "язык неизвестен",
    "Некоторых файлов игры нет или они отличаются",
    "Игра может не работать, зависать или закрываться. Переустановка из GOG это исправляет.",
    "Всё равно играть",
    "Отмена",
    "Новый движок для Alone in the Dark: The New Nightmare (Darkworks, 2001), чтобы хорошо играть на современных компьютерах. Нужна ваша собственная копия игры (GOG или CD).\n\nАвтор: nayo186.\n\nИспользует SDL, bgfx, Dear ImGui, zlib, FFmpeg и шрифт Inter (SIL Open Font License). Обложка и изображения принадлежат их владельцам.",
    "Закрыть",
    "Не удалось запустить NewNightmare.exe",
    "Обновить",
    "Обновления",
    "Поиск новой версии...",
    "У вас последняя версия (%s).",
    "Не удалось проверить обновления (нет соединения?).",
    "Доступна новая версия: %s (у вас %s). Установить сейчас? Ваши настройки, сохранения и копия игры останутся.",
    "Установить",
    "Не сейчас",
    "Загрузка и установка %s...",
    "Обновлено до %s. Лаунчер закроется: откройте его снова.",
    "Не удалось установить обновление; ничего не изменено.",
    "HD-фоны",
    "Улучшенные фоны",
    "Фоны игры, перерисованные в 2560 x 1920, в одном файле (пакет текстур) в UserData. Работа ещё идёт: готовы не все камеры, остальные выглядят как в оригинале. В игре F1 \xE2\x86\x92" " «HD-фоны» включает и выключает их.",
    "Не установлено (%d МБ).",
    "Установлено: игра их использует.",
    "Загрузка... %d%%",
    "Загрузка не удалась (нет соединения?); ничего не сохранено.",
    "Скачать",
    "Удалить",
    "Импорт игры...",
    "Игра не найдена: скопируйте папку игры GOG на телефон и выберите её кнопкой «Импорт игры...»",
    "Импорт игры",
    "Выберите папку игры (или папку UserData версии для ПК) в окне Android.",
    "Копирование в приложение... %d из %d МБ",
    "В этой папке нет игры (её папки levels), или её не удалось скопировать (хватает ли места?).",
    "Установщик Android попросит подтвердить обновление до %s.",
    "Язык игры",
    "%s (язык игры)",
    "Установлена старая версия (игра её использует). В новой больше фонов: %d МБ.",
};
static_assert(sizeof(kRussian) / sizeof(kRussian[0]) == sizeof(kTexts) / sizeof(kTexts[0]),
              "a Russian text for each text");

// Portuguese (of Brazil, as its CD edition), in the same order
const char* const kPortuguese[] = {
    "Interface",
    "Shadow Island, 2001. Edward Carnby e Aline Cedrac procuram três tábuas antigas, e a ilha não está vazia.",
    "JOGAR",
    "Vídeo, som e controles: Opções dentro do jogo",
    "Dados do jogo",
    "Procurar...",
    "Sobre",
    "Sair",
    "Jogo não encontrado: escolha a pasta dele com Procurar...",
    "Alone in the Dark: The New Nightmare não está nessa pasta",
    "Escolha a pasta de Alone in the Dark: The New Nightmare",
    "Verificando os arquivos do jogo...",
    "%d de %d arquivos",
    "todos os arquivos OK",
    "faltam %d arquivos",
    "%d arquivos diferentes dos da GOG",
    "GOG",
    "Steam",
    "Cópia",
    "Imagens de CD",
    "Inglês",
    "Espanhol",
    "Francês",
    "Russo",
    "Português",
    "idioma desconhecido",
    "Faltam arquivos do jogo ou são diferentes",
    "O jogo pode não funcionar, travar ou fechar. Reinstalá-lo pela GOG resolve.",
    "Jogar assim mesmo",
    "Cancelar",
    "Um novo motor para Alone in the Dark: The New Nightmare (Darkworks, 2001), para jogá-lo bem nos computadores de hoje. Precisa da sua própria cópia do jogo (GOG, Steam ou CD).\n\nFeito por nayo186.\n\nUsa SDL, bgfx, Dear ImGui, zlib, FFmpeg e a fonte Inter (SIL Open Font License). A capa e as imagens pertencem aos seus donos.",
    "Fechar",
    "Não foi possível abrir o NewNightmare.exe",
    "Atualizar",
    "Atualizações",
    "Procurando uma versão nova...",
    "Você tem a versão mais recente (%s).",
    "Não foi possível procurar atualizações (sem conexão?).",
    "Há uma versão nova: %s (você tem a %s). Instalar agora? Suas opções, jogos salvos e cópia do jogo são mantidos.",
    "Instalar",
    "Agora não",
    "Baixando e instalando a %s...",
    "Atualizado para a %s. O launcher vai fechar: abra-o de novo.",
    "Não foi possível instalar a atualização; nada foi alterado.",
    "Cenários HD",
    "Cenários melhorados",
    "Os cenários do jogo redesenhados em 2560 x 1920, em um só arquivo (um pacote de texturas) guardado em UserData. Ainda em andamento: nem todas as câmeras estão prontas, as outras ficam como no original. No jogo, F1 \xE2\x86\x92" " Cenários HD os liga e desliga.",
    "Não instalado (%d MB).",
    "Instalado: o jogo os usa.",
    "Baixando... %d%%",
    "O download falhou (sem conexão?); nada foi guardado.",
    "Baixar",
    "Remover",
    "Importar jogo...",
    "Jogo não encontrado: copie a pasta do jogo da GOG para o celular e escolha-a com Importar jogo...",
    "Importando o jogo",
    "Escolha a pasta do jogo (ou a pasta UserData da versão de PC) na janela do Android.",
    "Copiando para o app... %d de %d MB",
    "Essa pasta não tem o jogo (a pasta levels), ou não foi possível copiá-la (há espaço?).",
    "O instalador do Android vai pedir para confirmar a atualização para a %s.",
    "Idioma do jogo",
    "%s (o do jogo)",
    "Você tem uma versão anterior (o jogo a usa). A nova traz mais cenários: %d MB.",
};
static_assert(sizeof(kPortuguese) / sizeof(kPortuguese[0]) == sizeof(kTexts) / sizeof(kTexts[0]),
              "a Portuguese text for each text");

}  // namespace

const char* launcherText(LauncherLanguage language, LauncherText text)
{
    if (language == LauncherLanguage::Russian)
        return kRussian[int(text)];
    if (language == LauncherLanguage::Portuguese)
        return kPortuguese[int(text)];
    return kTexts[int(text)][int(language)];
}

const char* languageName(LauncherLanguage language)
{
    switch (language) {
    case LauncherLanguage::Spanish: return "Español";
    case LauncherLanguage::French: return "Français";
    case LauncherLanguage::Russian: return "Русский";
    case LauncherLanguage::Portuguese: return "Português";
    default: return "English";
    }
}

LauncherLanguage systemLanguage()
{
    int count = 0;
    SDL_Locale** locales = SDL_GetPreferredLocales(&count);
    LauncherLanguage language = LauncherLanguage::English;
    if (locales && count > 0 && locales[0]->language) {
        if (std::strcmp(locales[0]->language, "es") == 0)
            language = LauncherLanguage::Spanish;
        else if (std::strcmp(locales[0]->language, "fr") == 0)
            language = LauncherLanguage::French;
        else if (std::strcmp(locales[0]->language, "ru") == 0)
            language = LauncherLanguage::Russian;
        else if (std::strcmp(locales[0]->language, "pt") == 0)
            language = LauncherLanguage::Portuguese;
    }
    SDL_free(locales);
    return language;
}
