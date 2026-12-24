#pragma once
#include "catalog.hpp"

#include <main.h>
#include <array>
#include <vector>

namespace victory {

struct Surface {
    std::array<uint32_t, 24> streams{};
    std::array<float, 3> base{};
    uint32_t order = 0;
    std::array<float, 3> step{};
    uint32_t flags = 0;
    bool operator==(const Surface&) const = default;
};
static_assert(sizeof(Surface) == 0x80);

struct Geometry {
    Surface layout;
    std::vector<uint64_t> positions;
};

enum Transfer { Incompatible, Direct, Contours };

struct Portrait {
    Ped actor{};
    uintptr_t address = 0, root = 0;
    uintptr_t link = 0, child = 0, stream = 0;
    uint64_t normal = 0;
    Geometry original;
    std::vector<uint64_t> applied;
    int strength = 0;
    Transfer method = Incompatible;
    Model source = 0;
    bool holds(const std::vector<uint64_t>& expected) const;
};

struct FaceState {
    Ped sample{};
    Model model = 0;
    Geometry donor;
    std::vector<Portrait> targets;
    uint64_t retry = 0;
    Model failed = 0;
    int retries = 0;
};

Transfer blendFeatures(const Geometry& original, const Geometry& source, int strength, std::vector<uint64_t>& result);
}
