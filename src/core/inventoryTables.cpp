#include "inventoryTables.h"

#include <cstdlib>
#include <sstream>

namespace {

// The lines of a table, each cut at its commas (strtok with ",\r\n")
std::vector<std::vector<std::string>> rows(const std::string& table)
{
    std::vector<std::vector<std::string>> out;
    std::istringstream in(table);
    std::string line;
    while (std::getline(in, line)) {
        if (!line.empty() && line.back() == '\r')
            line.pop_back();
        if (line.empty())
            continue;
        std::vector<std::string> fields;
        std::istringstream cut(line);
        std::string field;
        while (std::getline(cut, field, ','))
            fields.push_back(field);
        out.push_back(fields);
    }
    return out;
}

int number(const std::string& text)
{
    return std::atoi(text.c_str());
}

} // namespace

InventoryTables readInventoryTables(const std::vector<std::string>& tables)
{
    InventoryTables out;
    if (tables.size() > 0)
        for (const auto& r : rows(tables[0]))
            out.kinds.push_back(ItemKind(number(r[0])));
    if (tables.size() > 1)
        for (const auto& r : rows(tables[1]))
            if (r.size() >= 3)
                out.combinations.push_back({ number(r[0]), number(r[1]), number(r[2]), r.size() > 3 ? number(r[3]) : -1 });
    if (tables.size() > 2)
        for (const auto& r : rows(tables[2]))
            if (r.size() >= 2)
                out.documents.push_back({ number(r[0]), r[1], r.size() > 2 && number(r[2]) != 0 });
    return out;
}

ItemKind itemKind(const InventoryTables& tables, int item)
{
    return item >= 0 && size_t(item) < tables.kinds.size() ? tables.kinds[size_t(item)] : ItemKind::None;
}
