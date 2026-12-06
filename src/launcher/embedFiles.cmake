# Writes OUTPUT: a .cpp with the bytes of each file of FILES (separated by
# ",") and launcherAsset(name) to find them by their file name, so the
# launcher's pictures and fonts go inside Launcher.exe.
#   cmake -DFILES=a.jpg,b.ttf -DOUTPUT=launcherAssets.cpp -P embedFiles.cmake
# HEADER, FUNCTION and TYPE name them otherwise (the game's own: toolsAssets.h,
# toolsAsset, ToolsAsset)
if(NOT HEADER)
    set(HEADER "launcherAssets.h")
endif()
if(NOT FUNCTION)
    set(FUNCTION "launcherAsset")
endif()
if(NOT TYPE)
    set(TYPE "LauncherAsset")
endif()

string(REPLACE "," ";" FILES "${FILES}")
set(code "// Made by src/launcher/embedFiles.cmake. Do not edit by hand\n#include \"${HEADER}\"\n\n#include <cstring>\n\nnamespace {\n")
set(table "")
set(index 0)
foreach(path ${FILES})
    file(READ "${path}" hex HEX)
    string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," bytes "${hex}")
    get_filename_component(name "${path}" NAME)
    file(SIZE "${path}" size)
    string(APPEND code "const unsigned char kFile${index}[] = { ${bytes} };\n")
    string(APPEND table "    { \"${name}\", kFile${index}, ${size} },\n")
    math(EXPR index "${index} + 1")
endforeach()
string(APPEND code "struct Entry {\n    const char* name;\n    const unsigned char* data;\n    size_t size;\n};\nconst Entry kFiles[] = {\n${table}};\n}  // namespace\n\n")
string(APPEND code "${TYPE} ${FUNCTION}(const char* name)\n{\n    for (const Entry& entry : kFiles)\n        if (std::strcmp(entry.name, name) == 0)\n            return { entry.data, entry.size };\n    return {};\n}\n")
file(WRITE "${OUTPUT}" "${code}")
