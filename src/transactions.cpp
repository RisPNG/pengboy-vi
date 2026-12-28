#include "transactions.hpp"

#include <algorithm>
#include <cstring>

namespace victory {
namespace {
constexpr uint64_t kLocalInventory = 0x02EDE700;
constexpr uint64_t kBankDefinition = 0x03338D40;
constexpr uint64_t kFindHeld = 0x02EC22C0;
constexpr uint64_t kAddRemoval = 0x05B66D00;
constexpr uint32_t kRemoveReason = 0x3B8F078A;
constexpr uint32_t kChecking = 0x545AA73A;
constexpr uint32_t kCash = 0x7C407083;
constexpr uint64_t kPedHandleOff = 0x9C;
constexpr uint64_t kEntityFromHandleRva = 0x050AB0D0;
constexpr uint64_t kReadyRva = 0x00129270;
constexpr uint64_t kPedEntityRva = 0x0526E340;
constexpr uint64_t kNoTransactionRva = 0x0AB3CD80;
constexpr uint64_t kQueryOff = 0x198;
constexpr uint32_t kPayReason = 0xBC9403C8u;
constexpr uint64_t kNewTransactionRva = 0x02EC2410;
constexpr uint64_t kFindSlotsRva = 0x008F8C70;
constexpr uint64_t kMakeChangeRva = 0x02EBA520;
constexpr uint64_t kAddChangeRva = 0x015A4F20;
constexpr uint64_t kFreeChangeRva = 0x00BFE920;
constexpr uint64_t kCommitRva = 0x00DAABA0;
constexpr uint64_t kFreeRva = 0x04D9C130;
constexpr uint64_t kNoItemIdRva = 0x0ABB6900;
constexpr uint64_t kTxChangesOff = 0x16C;
struct Sig { uint32_t rva; uint8_t b[12]; };
constexpr Sig checks[] = {
    {uint32_t(kReadyRva), {0x48, 0x89, 0xD0, 0x48, 0x85, 0xD2, 0x74, 0x0A, 0x89, 0xCA, 0x48, 0x89}},
    {uint32_t(kEntityFromHandleRva), {0x48, 0x83, 0xEC, 0x28, 0xE8, 0x17, 0x00, 0x00, 0x00, 0x48, 0x85, 0xC0}},
    {uint32_t(kPedEntityRva), {0x56, 0x48, 0x83, 0xEC, 0x20, 0xE8, 0x86, 0x8F, 0x1C, 0xFB, 0x48, 0x85}},
    {uint32_t(kNewTransactionRva), {0x48, 0x83, 0xEC, 0x28, 0x89, 0xD0, 0x48, 0x8D, 0x54, 0x24, 0x27, 0x44}},
    {uint32_t(kFindSlotsRva), {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81}},
    {uint32_t(kMakeChangeRva), {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x81, 0xEC, 0x48}},
    {uint32_t(kAddChangeRva), {0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC, 0x18, 0x02, 0x00, 0x00}},
    {uint32_t(kFreeChangeRva), {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48}},
    {uint32_t(kCommitRva), {0x56, 0x57, 0x53, 0x48, 0x83, 0xEC, 0x20, 0x48, 0x89, 0xD6, 0x49, 0x8B}},
    {uint32_t(kFreeRva), {0xE9, 0x1B, 0x00, 0x00, 0x00, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
};
constexpr Sig checkingCode[] = {
    {uint32_t(kLocalInventory), {0x48, 0x8B, 0x05, 0x31, 0x87, 0xC7, 0x07, 0x48, 0x85, 0xC0, 0x74, 0x0B}},
    {uint32_t(kBankDefinition), {0x56, 0x48, 0x8B, 0x05, 0x58, 0xE8, 0x87, 0x07, 0x48, 0x85, 0xC0, 0x74}},
    {uint32_t(kFindHeld), {0x41, 0x57, 0x41, 0x56, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xEC}},
    {uint32_t(kAddRemoval), {0xE9, 0x8B, 0xBC, 0x21, 0xFC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC}},
};

uintptr_t inventoryImage(bool checking) {
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base || getGameVersion() != 1794606036) return 0;
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!memRead(reinterpret_cast<const void*>(base + 0x3c), &pe, 4) || pe < 0x40 || pe > 0x1000 ||
        !memRead(reinterpret_cast<const void*>(base + pe + 8), &stamp, 4) || stamp != 1794606036 ||
        !memRead(reinterpret_cast<const void*>(base + pe + 0x50), &size, 4) || size < kNoItemIdRva + sizeof(Guid)) return 0;
    const auto matches = [base](const Sig& sig) {
        uint8_t bytes[sizeof sig.b];
        return memRead(reinterpret_cast<const void*>(base + sig.rva), bytes, sizeof bytes) &&
            std::memcmp(bytes, sig.b, sizeof bytes) == 0;
    };
    if (!std::ranges::all_of(checks, matches) || (checking && !std::ranges::all_of(checkingCode, matches))) return 0;
    return base;
}
}

bool InventoryTransaction::open(uintptr_t base, uintptr_t inventory) {
    if (!inventory) return false;
    const auto id = *reinterpret_cast<const uint32_t*>(inventory + 0x0C);
    const auto storage = *reinterpret_cast<const uint64_t*>(inventory + 0x10);
    query = *reinterpret_cast<const uint64_t*>(inventory + kQueryOff);
    using Ready = uint32_t(__fastcall*)(uint32_t, uint64_t);
    if (!query || !reinterpret_cast<Ready>(base + kReadyRva)(id, storage)) return false;
    none = *reinterpret_cast<const uint32_t*>(base + kNoTransactionRva);
    emptyId = reinterpret_cast<const void*>(base + kNoItemIdRva);
    begin = reinterpret_cast<decltype(begin)>(base + kNewTransactionRva);
    deposits = reinterpret_cast<Search>(base + kFindSlotsRva);
    withdrawals = reinterpret_cast<Search>(base + kFindHeld);
    make = reinterpret_cast<decltype(make)>(base + kMakeChangeRva);
    add = reinterpret_cast<decltype(add)>(base + kAddChangeRva);
    release = reinterpret_cast<decltype(release)>(base + kFreeChangeRva);
    remove = reinterpret_cast<decltype(remove)>(base + kAddRemoval);
    commit = reinterpret_cast<decltype(commit)>(base + kCommitRva);
    freeSlots = reinterpret_cast<decltype(freeSlots)>(base + kFreeRva);
    return true;
}

void InventoryTransaction::credit(Key item, const InventorySlot& slot, int64_t amount) const {
    alignas(16) uint8_t change[0x200]{};
    alignas(16) Guid id{};
    std::memcpy(id.data(), emptyId, sizeof id);
    make(change, item, amount, &slot, slot.slot, 0, kPayReason, &id, 0, 1);
    add(handle, change, 0);
    release(change);
}

bool InventoryTransaction::finish(bool submit) {
    if (submit) {
        uint32_t transaction = none;
        commit(query, &transaction, &handle);
        return transaction != none;
    }
    using Abort = void(__fastcall*)(uint64_t);
    using Destroy = void(__fastcall*)(uint64_t, uint32_t);
    const auto table = *reinterpret_cast<const uintptr_t* const*>(handle);
    if (!table) return false;
    if (table[9]) reinterpret_cast<Abort>(table[9])(handle);
    if (table[3]) reinterpret_cast<Destroy>(table[3])(handle, 1);
    return false;
}

BankResult InventoryTransaction::transfer(int64_t amount, const void* checking) {
    if (!checking) return BankResult::NotReady;
    if (!amount || amount < -Balance::maximum || amount > Balance::maximum) return BankResult::Declined;
    const bool debit = amount < 0;
    const auto total = debit ? -amount : amount;
    SlotList entries;
    const bool found = (debit ? withdrawals : deposits)(query, kCash, total, &entries, checking, nullptr) != 0;
    int64_t remaining = total;
    if (found && entries.data && entries.count <= entries.capacity && entries.count <= 64) {
        for (uint32_t i = 0; i < entries.count; ++i) {
            const auto& slot = entries.data[i];
            if (slot.amount <= 0) continue;
            const bool valid = debit ? slot.instance != Guid{} : slot.slot && slot.container[0] && slot.container[1];
            if (!valid || slot.amount > remaining) {
                remaining = -1;
                break;
            }
            remaining -= slot.amount;
        }
    }
    auto result = !found || !entries.count ? BankResult::NotReady : BankResult::Declined;
    if (!remaining) {
        handle = begin(query, debit ? kRemoveReason : kPayReason, 0, 0);
        if (handle) {
            bool accepted = true;
            for (uint32_t i = 0; accepted && i < entries.count; ++i) {
                const auto& slot = entries.data[i];
                if (slot.amount <= 0) continue;
                if (debit) {
                    Withdrawal part;
                    part.reason = kRemoveReason;
                    part.instance = slot.instance;
                    part.amount = slot.amount;
                    part.item = kCash;
                    accepted = remove(handle, &part, 0) != 0;
                } else {
                    const auto* changes = reinterpret_cast<const uint32_t*>(handle + kTxChangesOff);
                    const auto before = *changes;
                    credit(kCash, slot, slot.amount);
                    accepted = *changes > before;
                }
            }
            if (finish(accepted)) result = BankResult::Submitted;
        }
    }
    if (entries.data && entries.data != entries.own) freeSlots(entries.data);
    return result;
}

BankResult changeChecking(int64_t amount) {
    const auto base = inventoryImage(true);
    if (!base) return BankResult::Unsupported;
    using LocalInventory = uintptr_t(__fastcall*)();
    using Definition = const void*(__fastcall*)(Key);
    __try {
        InventoryTransaction tx;
        if (!tx.open(base, reinterpret_cast<LocalInventory>(base + kLocalInventory)())) return BankResult::NotReady;
        const auto* checking = reinterpret_cast<Definition>(base + kBankDefinition)(kChecking);
        return tx.transfer(amount, checking);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return BankResult::Fault;
    }
}

int addInventoryItems(Ped who, const Key* items, int count) {
    const auto base = inventoryImage(false);
    if (!base || !items || count <= 0 || count > Profile::maxQuantity) return -1;
    using PedEntity = uintptr_t(__fastcall*)(const Ped*);
    using EntityFromHandle = uintptr_t(__fastcall*)(uint32_t);
    alignas(16) const Ped ref = who;
    __try {
        const auto entity = reinterpret_cast<PedEntity>(base + kPedEntityRva)(&ref);
        if (!entity) return 1;
        const auto handle = *reinterpret_cast<const uint32_t*>(entity + kPedHandleOff);
        InventoryTransaction tx;
        if (!handle || !tx.open(base, reinterpret_cast<EntityFromHandle>(base + kEntityFromHandleRva)(handle))) return 1;
        tx.handle = tx.begin(tx.query, kPayReason, 0, 0);
        if (!tx.handle) return 2;
        for (int i = 0; i < count; ++i) {
            SlotList choices;
            const bool found = tx.deposits(tx.query, items[i], 1, &choices, nullptr, nullptr) != 0;
            alignas(16) InventorySlot selected{};
            for (uint32_t k = 0; found && choices.data && k < choices.count && k < 8; ++k) {
                const auto& slot = choices.data[k];
                if (!slot.slot || !slot.container[0] || !slot.container[1]) continue;
                selected = slot;
                break;
            }
            if (choices.data && choices.data != choices.own) tx.freeSlots(choices.data);
            if (selected.slot) tx.credit(items[i], selected, 1);
        }
        return tx.finish(*reinterpret_cast<const uint32_t*>(tx.handle + kTxChangesOff) != 0) ? 0 : 3;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 4;
    }
}
}
