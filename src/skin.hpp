#pragma once
#include "catalog.hpp"
#include <main.h>
#include <array>

namespace victory {
struct Pigment {
    Key key;
    uint32_t percent;
    bool tint = false;
    float weight = 0;
    bool tan = false;
};

enum class ShadeResult { Done, Matched, Loading, Unavailable, Busy };

struct SkinPlan {
    static constexpr int zones = 5, capacity = 29;
    struct Zone {
        std::array<Pigment, capacity> layers{};
        int count = 0;
    };
    std::array<Zone, zones> original{};
    std::array<Key, zones * capacity> presets{};
    std::array<uint32_t, zones * capacity> amounts{};
    std::array<bool, zones> changed{};
    int count = 0;
    using Zones = std::array<uintptr_t, zones>;
    bool prepare(int shade);
    ShadeResult commit(const SkinPlan& result, void** destination, const Zones& current, const Zones& next) const;
};
ShadeResult applyShade(Ped ped, int who, int shade);
}
