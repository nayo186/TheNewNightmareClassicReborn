#pragma once

// The game's books and notebook: book\LECTnnn (a document consulted from the
// inventory, FUN_00447cb1) and INT\ntbk1 or ntbk2 (the hero's notebook,
// FUN_0045584e), files like the menus' with a text marked up like a page of
// the web: <bitmap file="L060_CV"> a picture (book\L060_CV.VRM) on a page of
// its own, <window x= y= w= h=> or <window left= right= top= bottom=> where
// the text goes (pixels of 320 x 240), <font hspacing= vspacing= color=
// blitmode=sub> how its letters are, <br> a new line, <eop> a new page.
// The pages are the paper of the file (BMP_LEFT and BMP_RIGHT), with the
// arrows to the pages before and after and its number. The left and right
// keys turn them.

#include <cstdint>
#include <string>
#include <vector>

#include "menuFile.h"
#include "renderer.h"

struct BookReader {
    bool loaded = false;
    MenuFile file;
    // A page: a picture on its own (its name), or lines of text
    struct Line {
        float x = 0, y = 0;
        std::string text;
    };
    struct Page {
        std::string picture;
        std::vector<Line> lines;
    };
    std::vector<Page> pages;
    int page = 0;
    bool notebook = false;
    int hspacing = 0;  // pixels between letters (the file's <font hspacing>)
    // The pictures used, side by side in one image for the renderer's layer
    std::vector<uint32_t> atlas;
    int atlasWidth = 0, atlasHeight = 0;
    struct Placed {
        std::string name;
        int x = 0, y = 0, width = 0, height = 0;
    };
    std::vector<Placed> placed;
};

// Reads a book by its path in the game's folder ("book/LECT044": the
// inventory makes it with \BOOK\%s, FUN_00447cb1; the scripts give it whole,
// function 111 -> FUN_004312be): its text cut into pages. False if missing
bool loadBook(const std::string& dataFolder, const std::string& path, BookReader& out);

// Reads the hero's notebook (0 Carnby: ntbk2, 1 Aline: ntbk1) with the notes
// taken (their numbers, in order): a page each (FUN_00455afb). False if
// missing
bool loadNotebook(const std::string& dataFolder, int hero, const std::vector<int>& notes, BookReader& out);

// What the layer shows for the page (a picture page shows nothing: the
// picture is the screen's)
std::vector<OverlayRect> bookRects(const BookReader& book);
