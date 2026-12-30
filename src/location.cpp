#include "game.hpp"

namespace victory {
namespace {
constexpr uint32_t trackers = 0x099aaff8, activePed = 0x0ab56e38, areaTimer = 0x06d318a8;
constexpr uint32_t currentZone = 0x0208c380, discovery = 0x02f04fe0;
constexpr uint32_t uiLock = 0x0aad44e0, hud = 0x01390610, post = 0x01ca1cd0, allocate = 0x04f97130, construct = 0x0587b1a0;
constexpr uint32_t districtZone = 0x14c8, notices = 0x1438;
using Access = void(*)(uintptr_t);
constexpr GameCode locationCode[] = {
    {0x03cb9379, {0x48, 0x8b, 0x05, 0x78, 0x1c, 0xcf, 0x05, 0x31, 0xff, 0x49, 0x8b, 0x4d}},
    {0x00450786, {0x4c, 0x8b, 0x35, 0xab, 0x66, 0x70, 0x0a, 0x4d, 0x85, 0xf6, 0x0f, 0x84}},
    {0x03cba0f6, {0x8b, 0x05, 0xac, 0x77, 0x07, 0x03, 0xb9, 0xb8, 0x0b, 0x00, 0x00, 0x3d}},
    {currentZone, {0x48, 0x83, 0xec, 0x28, 0x48, 0x8d, 0x54, 0x24, 0x24, 0xe8, 0x42, 0xd3}},
    {discovery, {0x56, 0x85, 0xc9, 0x0f, 0x84, 0x85, 0x00, 0x00, 0x00, 0x8b, 0x15, 0x81}},
    {hud, {0x48, 0x8b, 0x05, 0x99, 0x43, 0xa9, 0x08, 0xc3, 0xcc, 0xcc, 0xcc, 0xcc}},
    {post, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x38, 0x4c, 0x89, 0xc6, 0x45}},
    {allocate, {0xba, 0x10, 0x00, 0x00, 0x00, 0xe9, 0x36, 0x50, 0xe0, 0xff, 0xcc, 0xcc}},
    {construct, {0x56, 0x48, 0x83, 0xec, 0x20, 0x31, 0xd2, 0x48, 0x89, 0xce, 0xe8, 0x91}},
    enterGameLock, leaveGameLock
};

struct TrackerPool {
    uintptr_t data;
    uint32_t stride, count;
    uint8_t reserved[0x18];
    const uint32_t* status;
    uint32_t required;
};
struct Zone {
    Key key, padding;
    uint64_t name, subtitle;
    bool inactive, hidden;
};
struct Notice {
    uint8_t header[0x30];
    uint32_t id, category;
    uint8_t options[0x10];
    uint32_t type;
    float seconds;
};
struct NoticeList {
    uint32_t capacity, count;
    const Notice* const* items;
};
static_assert(offsetof(Notice, type) == 0x48 && sizeof(Notice) == 0x50);
}

bool LocationHud::poll(District& here, int bannerMode) {
    if (!base) base = gameImage(locationCode);
    if (!base) return false;
    __try {
        const auto player = *reinterpret_cast<const uintptr_t*>(base + activePed);
        const auto pool = *reinterpret_cast<const TrackerPool* const*>(base + trackers);
        if (!player || !pool || !pool->data || !pool->status) return true;
        if (pool->count > 0x20000 || pool->stride < 0x15ad) return false;
        for (size_t i = 0; i < pool->count; ++i) {
            if ((pool->status[i] & pool->required) != pool->required) continue;
            const auto tracker = pool->data + i * pool->stride;
            if ((*reinterpret_cast<const uintptr_t*>(tracker + 8) & ~uintptr_t{15}) != player) continue;
            const auto local = reinterpret_cast<const Zone*(*)(uintptr_t)>(base + currentZone)(tracker);
            if (local && !local->inactive && !local->hidden) here.area = local->key;
            here.nameTime = *reinterpret_cast<const int*>(base + areaTimer);
            if (bannerMode == OriginalBanners) return true;
            const auto district = reinterpret_cast<const Zone*>(tracker + districtZone);
            const auto zone = district->key && district->name && !district->inactive && !district->hidden
                ? district : local;
            if (!zone || zone->hidden || zone->inactive || !zone->key) return true;
            here.key = zone->key;
            here.name = zone->name;
            here.subtitle = zone->subtitle;
            if (bannerMode == OnEntry) {
                if (here.key == previousDistrict) return true;
                const auto record = reinterpret_cast<const uint8_t*(*)(Key)>(base + discovery)(zone->key);
                here.discovered = record && (record[0x10] & 1) != 0;
                if (!here.discovered) return true;
            }
            break;
        }
        if (!here.key) return true;
        reinterpret_cast<Access>(base + enterGameLock.rva)(base + uiLock);
        __try {
            const auto manager = reinterpret_cast<uintptr_t(*)()>(base + hud)();
            if (!manager) return true;
            const auto& list = *reinterpret_cast<const NoticeList*>(manager + notices);
            if (list.count > list.capacity || list.count > 1024) return false;
            for (uint32_t i = 0; i < list.count; ++i) {
                const auto item = list.items[i];
                if (!item || item->type != 0) continue;
                if (message && item->id == message) here.showing = true;
                else here.occupied = true;
            }
        } __finally {
            reinterpret_cast<Access>(base + leaveGameLock.rva)(base + uiLock);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

bool LocationHud::show(const District& here, int bannerMode, int nameDuration) {
    if (!base) return false;
    __try {
        if (nameDuration)
            InterlockedCompareExchange(reinterpret_cast<volatile LONG*>(base + areaTimer), nameDuration, here.nameTime);
        if (bannerMode == OriginalBanners) return true;
        reinterpret_cast<Access>(base + enterGameLock.rva)(base + uiLock);
        __try {
            const auto manager = reinterpret_cast<void*(*)()>(base + hud)();
            if (!manager) return true;
            auto record = reinterpret_cast<uint8_t*(*)(uint64_t)>(base + allocate)(0xd8);
            if (!record) return false;
            reinterpret_cast<void*(*)(void*)>(base + construct)(record);
            auto& notice = *reinterpret_cast<Notice*>(record);
            notice.category = 0xb603beda;
            notice.type = 0;
            notice.seconds = bannerMode == Always ? -1.f : 4.f;
            *reinterpret_cast<uint64_t*>(record + 0x58) = here.name;
            *reinterpret_cast<uint64_t*>(record + 0x60) = here.name;
            *reinterpret_cast<uint64_t*>(record + 0x90) = here.subtitle;
            *reinterpret_cast<Key*>(record + 0xc8) = here.key;
            message = reinterpret_cast<uint32_t(*)(void*, uint32_t, void*)>(base + post)(manager, notice.type, record);
        } __finally {
            reinterpret_cast<Access>(base + leaveGameLock.rva)(base + uiLock);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}
}
