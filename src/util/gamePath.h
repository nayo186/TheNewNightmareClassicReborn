#pragma once

// The game's files on any system. The game names them as Windows does:
// "\midi\carnby\intro_b1", in any case ("MENU\Menu2" for menu\menu2). Windows
// takes them as they are; Linux needs '/' and the exact case of every folder
// and file.

#include <string>

// The path as this system opens it: on Windows unchanged; elsewhere with '/'
// and, where a folder or file is not found as written, the one of that name
// in another case. A path that does not exist is given back with '/' only
std::string gamePath(const std::string& path);
