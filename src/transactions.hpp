#pragma once

#include "game.hpp"

namespace victory {
struct InventorySlot {
    uint64_t container[2]{};
    Guid instance{};
    int64_t amount = 0;
    uint64_t unused = 0;
    Key slot = 0;
    uint32_t padding = 0;
};
static_assert(sizeof(InventorySlot) == 0x38 && offsetof(InventorySlot, amount) == 0x20 && offsetof(InventorySlot, slot) == 0x30);

struct alignas(16) SlotList {
    uint32_t capacity = 4, count = 0;
    InventorySlot* data = own;
    InventorySlot own[4]{};
};
static_assert(offsetof(SlotList, data) == 0x08 && offsetof(SlotList, own) == 0x10);

struct Withdrawal {
    uint64_t reserved[2]{};
    Key reason = 0;
    uint32_t flags = 0;
    Guid instance{};
    int64_t amount = 0;
    Key item = 0;
    uint32_t padding = 0;
};
static_assert(offsetof(Withdrawal, instance) == 0x18 && offsetof(Withdrawal, amount) == 0x28 && offsetof(Withdrawal, item) == 0x30);

struct InventoryTransaction {
    uint64_t query = 0, handle = 0;
    uint32_t none = 0;
    const void* emptyId = nullptr;

    using Search = uint8_t(__fastcall*)(uint64_t, Key, int64_t, SlotList*, const void*, void*);
    Search deposits = nullptr, withdrawals = nullptr;
    uint64_t (__fastcall* begin)(uint64_t, Key, uint8_t, uint32_t) = nullptr;
    void (__fastcall* make)(void*, Key, int64_t, const InventorySlot*, Key, uint8_t, Key, const Guid*, uint64_t, uint8_t) = nullptr;
    void (__fastcall* add)(uint64_t, void*, uint8_t) = nullptr;
    void (__fastcall* release)(void*) = nullptr;
    uint8_t (__fastcall* remove)(uint64_t, Withdrawal*, uint8_t) = nullptr;
    void (__fastcall* freeSlots)(void*) = nullptr;
    void (__fastcall* commit)(uint64_t, uint32_t*, uint64_t*) = nullptr;

    bool open(uintptr_t base, uintptr_t inventory);
    void credit(Key item, const InventorySlot& slot, int64_t amount) const;
    bool finish(bool submit);
    BankResult transfer(int64_t amount, const void* checking);
};
}
