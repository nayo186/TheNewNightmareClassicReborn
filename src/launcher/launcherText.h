#pragma once

// The launcher's texts in its languages (English, Spanish, French: the ones
// of the game on GOG; Russian and Portuguese: the ones of its CD editions)

enum class LauncherLanguage { English, Spanish, French, Russian, Portuguese };

enum class LauncherText {
    Interface, Story, Play, OptionsInGame, GameData, Browse, About, Exit,
    NotFound, NotTheGame, ChooseFolder, Checking, FilesOf, AllFilesOk, FilesMissing, FilesDifferent,
    Gog, Steam, Copy, CdImages, LanguageEnglish, LanguageSpanish, LanguageFrench, LanguageRussian, LanguagePortuguese, LanguageUnknown,
    WarningTitle, WarningText, PlayAnyway, Cancel, AboutText, Close, NotStarted,
    Update, UpdateTitle, UpdateChecking, UpdateLatest, UpdateCheckFailed, UpdateAvailable, UpdateInstall,
    UpdateLater, UpdateInstalling, UpdateDone, UpdateFailed,
    HdBackgrounds, PackTitle, PackText, PackMissing, PackInstalled, PackDownloading, PackFailed, Download, Remove,
    // Android: the game imported into the app, and its updates
    Import, ImportNotFound, ImportTitle, ImportPicking, ImportCopying, ImportFailed, UpdateConfirm,
    // The game's language: the edition's own or a language pack (.language)
    GameLanguage, EditionLanguage,
    // An older version of the improved backgrounds is in UserData
    PackOlder,
};

// The text in that language (UTF-8); some have a %d to fill
const char* launcherText(LauncherLanguage language, LauncherText text);

// The language's own name ("Español"), for the list of the interface
const char* languageName(LauncherLanguage language);

// The language of the system (Spanish, French, Russian, Portuguese or else English)
LauncherLanguage systemLanguage();
