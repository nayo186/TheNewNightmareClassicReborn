#pragma once

// The tables of the inventory's file (INT\invent1 or invent2, its DRAM +0x58;
// read by FUN_004438e5 with strtok): the kind of each item, the
// combinations, the documents and the cheat's levels (docs/FORMATOS.md)

#include <string>
#include <vector>

// Where an item goes in the inventory (table 0, one a line by item number)
enum class ItemKind { None = 0, Weapon = 1, Ammunition = 2, Document = 3, Object = 4 };

// Two items that make another (table 1, "A,B,result,-1"; the 4th, if not
// -1, an item taken away too: FUN_004477a2). Split undoes it
struct ItemCombination {
    int first = 0, second = 0, result = 0, alsoTaken = -1;
};

// What consulting a document opens (table 2, "item,file,flag"): a book of
// book\<file> (flag 0) or, flag 1, the other kind (MGDICTA: the dictaphone)
struct ItemDocument {
    int item = 0;
    std::string file;
    bool other = false;
};

struct InventoryTables {
    std::vector<ItemKind> kinds;  // by item number
    std::vector<ItemCombination> combinations;
    std::vector<ItemDocument> documents;
};

// Reads them from the tables of the file (MenuFile::tables)
InventoryTables readInventoryTables(const std::vector<std::string>& tables);

// The kind of an item (None if not in the table)
ItemKind itemKind(const InventoryTables& tables, int item);
