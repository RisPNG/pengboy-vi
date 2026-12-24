#include "game.hpp"

#include <cstring>

namespace victory {
namespace {
constexpr uint32_t kImageSize = 0x0B06D000u;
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
constexpr uint32_t kSlotSize = 0x38;

struct alignas(16) SlotList {
    uint32_t capacity, count;
    uint8_t* data;
    uint8_t own[4 * kSlotSize];
};
static_assert(offsetof(SlotList, data) == 0x08 && offsetof(SlotList, own) == 0x10, "slot list layout");
using NewTransactionFn = uint64_t(__fastcall*)(uint64_t query, uint32_t reason, uint8_t flags, uint32_t zero);
using FindSlotsFn = uint8_t(__fastcall*)(uint64_t query, uint32_t item, int64_t amount, SlotList* out, void* definition, void* snapshot);
using MakeChangeFn = void(__fastcall*)(void* change, uint32_t item, int64_t amount, const uint8_t* slot, uint32_t slotId, uint8_t, uint32_t reason,
                                       const uint8_t* id, uint64_t, uint8_t);
using AddChangeFn = void(__fastcall*)(uint64_t tx, void* change, uint8_t flags);
using FreeChangeFn = void(__fastcall*)(void* change);
using CommitFn = void(__fastcall*)(uint64_t query, uint32_t* transaction, uint64_t* tx);
using FreeFn = void(__fastcall*)(void* p);
using DeleteTransactionFn = void(__fastcall*)(uint64_t tx, uint32_t freeIt);
using PedEntityFn = uint64_t(__fastcall*)(const Ped* ref);
using ReadyFn = uint32_t(__fastcall*)(uint32_t id, uint64_t storage);
using EntityFn = uint64_t(__fastcall*)(uint32_t handle);
}

int addInventoryItems(Ped who, const Key* items, int count) {
    const auto base = reinterpret_cast<uint64_t>(getGameBase());
    if (!base || getGameVersion() != 1794606036 || !items || count <= 0 || count > Profile::maxQuantity) return -1;
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!memRead(reinterpret_cast<const void*>(base + 0x3c), &pe, 4) || pe < 0x40 || pe > 0x1000 ||
        !memRead(reinterpret_cast<const void*>(base + pe + 8), &stamp, 4) || stamp != 1794606036 ||
        !memRead(reinterpret_cast<const void*>(base + pe + 0x50), &size, 4) || size != kImageSize) return -1;
    for (const auto& sig : checks) {
        uint8_t bytes[12];
        if (!memRead(reinterpret_cast<const void*>(base + sig.rva), bytes, sizeof bytes) ||
            std::memcmp(bytes, sig.b, sizeof bytes) != 0) return -1;
    }
    alignas(16) const Ped ref = who;
    __try {
        const uint64_t entity = reinterpret_cast<PedEntityFn>(base + kPedEntityRva)(&ref);
        if (!entity) return 1;
        const auto handle = *reinterpret_cast<const uint32_t*>(entity + kPedHandleOff);
        if (!handle) return 1;
        const auto inventory = reinterpret_cast<EntityFn>(base + kEntityFromHandleRva)(handle);
        if (!inventory) return 1;
        const auto inventoryId = *reinterpret_cast<const uint32_t*>(inventory + 0x0C);
        const auto storage = *reinterpret_cast<const uint64_t*>(inventory + 0x10);
        const auto query = *reinterpret_cast<const uint64_t*>(inventory + kQueryOff);
        if (!query || !reinterpret_cast<ReadyFn>(base + kReadyRva)(inventoryId, storage)) return 1;
        const uint32_t none = *reinterpret_cast<const uint32_t*>(base + kNoTransactionRva);
        uint32_t transaction = none;
        uint64_t tx = reinterpret_cast<NewTransactionFn>(base + kNewTransactionRva)(query, kPayReason, 0, 0);
        if (!tx) return 2;
        for (int i = 0; i < count; ++i) {
            const uint32_t item = items[i];
            SlotList choices;
            choices.capacity = 4;
            choices.count = 0;
            choices.data = choices.own;
            const bool found =
                reinterpret_cast<FindSlotsFn>(base + kFindSlotsRva)(query, item, 1, &choices, nullptr, nullptr) != 0;
            alignas(16) uint8_t slotCopy[kSlotSize] = {};
            uint32_t slotId = 0;
            for (uint32_t k = 0; found && choices.data && k < choices.count && k < 8; ++k) {
                const uint8_t* slot = choices.data + k * kSlotSize;
                const uint32_t id = *reinterpret_cast<const uint32_t*>(slot + 0x30);
                if (!id || !*reinterpret_cast<const uint64_t*>(slot) || !*reinterpret_cast<const uint64_t*>(slot + 8))
                    continue;
                memcpy(slotCopy, slot, kSlotSize);
                slotId = id;
                break;
            }
            if (choices.data && choices.data != choices.own) reinterpret_cast<FreeFn>(base + kFreeRva)(choices.data);
            if (!slotId) continue;
            alignas(16) uint8_t change[0x200] = {};
            alignas(16) uint8_t id[16];
            memcpy(id, reinterpret_cast<const void*>(base + kNoItemIdRva), 16);
            reinterpret_cast<MakeChangeFn>(base + kMakeChangeRva)(change, item, 1, slotCopy, slotId, 0, kPayReason, id,
                                                                   0, 1);
            reinterpret_cast<AddChangeFn>(base + kAddChangeRva)(tx, change, 0);
            reinterpret_cast<FreeChangeFn>(base + kFreeChangeRva)(change);
        }
        if (*reinterpret_cast<const uint32_t*>(tx + kTxChangesOff))
            reinterpret_cast<CommitFn>(base + kCommitRva)(query, &transaction, &tx);
        else
            (*reinterpret_cast<DeleteTransactionFn**>(tx))[3](tx, 1);
        return transaction != none ? 0 : 3;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return 4;
    }
}
}
