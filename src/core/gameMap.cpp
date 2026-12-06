#include "gameMap.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <filesystem>

#include "menuFile.h"
#include "dataFile.h"

namespace {

uint16_t u16(const std::vector<uint8_t>& d, size_t at)
{
    return at + 2 <= d.size() ? uint16_t(d[at] | d[at + 1] << 8) : 0;
}

uint32_t u32(const std::vector<uint8_t>& d, size_t at)
{
    return at + 4 <= d.size() ? uint32_t(d[at] | d[at + 1] << 8 | d[at + 2] << 16 | uint32_t(d[at + 3]) << 24) : 0;
}

// The numbers of a table, split as strtok does with ",;\n" (FUN_004ad368)
std::vector<int> numbers(const std::string& text)
{
    std::vector<int> out;
    size_t at = 0;
    while (at < text.size()) {
        const size_t end = std::min(text.find_first_of(",;\n", at), text.size());
        const std::string token = text.substr(at, end - at);
        if (token.find_first_not_of(" \r\t") != std::string::npos)
            out.push_back(std::atoi(token.c_str()));
        at = end + 1;
    }
    return out;
}

} // namespace

bool loadMapPlan(const std::string& dataFolder, bool carnby, const std::string& name, MapPlan& out)
{
    out = MapPlan();
    std::vector<uint8_t> d;
    const std::filesystem::path path = std::filesystem::path(dataFolder) / (carnby ? "MAPC" : "MAPA") / name;
    if (!readDataFile(path.string(), d) || d.size() < 12 || std::memcmp(d.data(), "DRAM", 4) != 0)
        return false;
    const size_t size = u32(d, 4);
    if (12 + size > d.size())
        return false;
    const std::vector<uint8_t> m(d.begin() + 12, d.begin() + std::ptrdiff_t(12 + size));
    if (u32(m, 0) != 0x0110010Cu)
        return false;
    const uint32_t count = u32(m, 4), list = u32(m, 8);
    for (uint32_t k = 0; k < count && list + 0x10 * (k + 1) <= size; k++) {
        const size_t e = list + 0x10 * k;
        MapShape shape;
        const int triangles = u16(m, e), points = u16(m, e + 2);
        shape.kind = u16(m, e + 4);
        shape.id = u16(m, e + 6);
        const uint32_t pointsAt = u32(m, e + 8), trianglesAt = u32(m, e + 12);
        for (int p = 0; p < points && pointsAt + 4 * size_t(p + 1) <= size; p++)
            shape.points.push_back({ int16_t(u16(m, pointsAt + 4 * size_t(p))), int16_t(u16(m, pointsAt + 4 * size_t(p) + 2)) });
        for (int t = 0; t < triangles && trianglesAt + 0xC * size_t(t + 1) <= size; t++) {
            const size_t at = trianglesAt + 0xC * size_t(t);
            MapTriangle triangle;
            bool fits = u16(m, at + 8) == 3;
            for (int c = 0; c < 3; c++) {
                triangle.corners[c] = u16(m, at + 2 * size_t(c));
                fits = fits && triangle.corners[c] < shape.points.size();
            }
            triangle.edges = u16(m, at + 10);
            if (fits)
                shape.triangles.push_back(triangle);
        }
        out.shapes.push_back(std::move(shape));
    }
    return true;
}

MapTables readMapTables(const MenuFile& file)
{
    MapTables out;
    // Table 0 is not text: read from the block itself
    const std::vector<uint8_t>& b = file.block;
    const uint32_t tables = u32(b, 0x58);
    if (tables != 0) {
        const uint32_t doors = u32(b, tables);
        for (size_t at = doors; doors != 0 && at + 6 <= b.size(); at += 6) {
            const MapDoor door = { u16(b, at), u16(b, at + 2), u16(b, at + 4) };
            if (door.levels == 0)
                break;
            out.doors.push_back(door);
        }
    }
    auto table = [&](size_t n) { return n < file.tables.size() ? numbers(file.tables[n]) : std::vector<int>(); };
    const std::vector<int> levelPlans = table(1);
    for (size_t k = 0; k + 1 < levelPlans.size(); k += 2)
        out.levelPlans.push_back({ levelPlans[k], levelPlans[k + 1] });
    const std::vector<int> cameraPlans = table(2);
    for (size_t k = 0; k + 2 < cameraPlans.size(); k += 3)
        out.cameraPlans.push_back({ cameraPlans[k], cameraPlans[k + 1], cameraPlans[k + 2] });
    out.unscaledLevels = table(3);
    out.planNumbers = table(4);
    out.moreLevels = table(5);
    return out;
}
