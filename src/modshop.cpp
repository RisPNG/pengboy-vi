#include "game.hpp"

#include <algorithm>

namespace victory {
namespace {
constexpr uint32_t itemCatalog = 0x0abb75a0, shopTable = 0x0a922f90, applyUnlock = 0x0093e830;
constexpr GameCode shopCode[] = {
    {applyUnlock, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x44, 0x89, 0xc3, 0x48}},
    {applyUnlock + 12, {0x89, 0xd7, 0x48, 0x89, 0xce, 0xe8, 0xca, 0x00, 0x00, 0x00, 0x84, 0xc0}}
};
constexpr Key editionParts[] = {0x49d97983, 0x58aa0cbe, 0xa5f07d52, 0xbc77d50a, 0xd5c3c471, 0xfbc312fd, 0xfed5ab47};

struct Item {
    uint8_t reserved[0x10];
    Key key, category, group;
    uint8_t data[0x4c];
};
struct Catalog {
    const Item* items;
    uint16_t count;
};
struct Entry {
    Key key, padding;
    const uint8_t* flags;
};
struct Table {
    uint32_t capacity, count;
    const Entry* entries;
};
static_assert(sizeof(Item) == 0x68 && sizeof(Entry) == 0x10);
}

bool ModShop::inspect() {
    if (!base) base = gameImage(shopCode);
    if (!base) return false;
    uintptr_t inventory = 0, current = 0;
    Catalog catalog{};
    Table stock{};
    if (!memRead(reinterpret_cast<void*>(base + itemCatalog), &inventory, sizeof inventory) || !inventory ||
        !memRead(reinterpret_cast<void*>(inventory + 0x58), &catalog, sizeof catalog) || !catalog.count ||
        !memRead(reinterpret_cast<void*>(base + shopTable), &current, sizeof current) || !current || (table && current != table) ||
        !memRead(reinterpret_cast<void*>(current), &stock, sizeof stock) || !stock.count || stock.count > stock.capacity || stock.capacity > 262144)
        return false;
    std::vector<Item> items(catalog.count);
    std::vector<Entry> entries(stock.capacity);
    if (!memRead(catalog.items, items.data(), items.size() * sizeof(Item)) ||
        !memRead(stock.entries, entries.data(), entries.size() * sizeof(Entry))) return false;

    std::vector<Key> parts;
    for (const auto& item : items) {
        if (item.group == joaat("vehiclemod") && std::ranges::find(editionParts, item.key) == std::end(editionParts))
            parts.push_back(item.key);
    }
    std::ranges::sort(parts);
    table = current;
    checked = 0;
    locked.clear();
    for (const auto& entry : entries) {
        if (!entry.key || !std::ranges::binary_search(parts, entry.key)) continue;
        uint8_t flags = 0;
        if (!memRead(entry.flags, &flags, sizeof flags)) return false;
        ++checked;
        if ((flags & forSale) != forSale) locked.push_back({entry.key, flags});
    }
    return checked != 0;
}

bool ModShop::openStock() const {
    struct Unlock { Key key; uint32_t flags, extra; };
    using Apply = void(__fastcall*)(uintptr_t, const Unlock*, Key);
    constexpr Key loadReason = 0x781e7a31;
    uintptr_t current = 0;
    if (!base || !table || !memRead(reinterpret_cast<void*>(base + shopTable), &current, sizeof current) || current != table) return false;
    __try {
        for (const auto& part : locked) {
            const Unlock change{part.key, uint32_t(part.flags) | forSale, 0};
            reinterpret_cast<Apply>(base + applyUnlock)(table, &change, loadReason);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
