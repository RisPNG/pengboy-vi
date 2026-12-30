#include "game.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <optional>
#include <set>
#include <unordered_set>

namespace victory {
namespace {
struct Point { double x, y, z; };

Point position(const Surface& s, uint64_t packed) {
    const auto z = ((packed >> 16 & 0xffff) << 8) | (packed & 0xff);
    const auto y = ((packed >> 32 & 0xffff) << 8) | (packed >> 8 & 0xff);
    const auto x = packed >> 48;
    const double a = s.base[0] + s.step[0] * double(z);
    const double b = s.base[1] + s.step[1] * double(y);
    const double c = s.base[2] + s.step[2] * double(x);
    if (s.order == 1) return {b, c, a};
    if (s.order == 2) return {a, b, c};
    return {c, b, a};
}

bool landmarks(const Geometry& shape, Point& tip) {
    const auto& s = shape.layout;
    if (s.order > 2 || shape.positions.size() < 1000 || shape.positions.size() > 100000) return false;
    for (int k = 0; k < 3; ++k) if (!std::isfinite(s.base[k]) || std::abs(s.base[k]) > 5.f ||
        !std::isfinite(s.step[k]) || s.step[k] <= 0.f || s.step[k] >= .001f) return false;
    tip.y = 1e3;
    for (auto word : shape.positions) {
        const auto p = position(s, word);
        if (std::abs(p.x) < .02 && p.y < tip.y) tip = p;
    }
    if (tip.y >= 1e3 || std::abs(tip.x) > .008) return false;
    double chin = tip.z;
    for (auto word : shape.positions) {
        const auto p = position(s, word);
        if (std::abs(p.x) < .008 && p.y < tip.y + .045) chin = std::min(chin, p.z);
    }
    return tip.z - chin > .045 && tip.z - chin < .14;
}

constexpr int columns = 33, rows = 41;
constexpr double spacing = .005;
using Relief = std::array<double, columns * rows>;

bool facialRelief(const Geometry& source, Point tip, Relief& depth) {
    Point low = tip, high = tip;
    depth.fill(1.);
    for (auto word : source.positions) {
        const auto p = position(source.layout, word);
        low = {std::min(low.x, p.x), std::min(low.y, p.y), std::min(low.z, p.z)};
        high = {std::max(high.x, p.x), std::max(high.y, p.y), std::max(high.z, p.z)};
        const double d = p.y - tip.y;
        if (d < -.003 || d > .095) continue;
        const auto x = columns / 2 + int(std::round(p.x / spacing));
        const auto z = rows / 2 + int(std::round((p.z - tip.z) / spacing));
        if (x < 0 || x >= columns || z < 0 || z >= rows) continue;
        auto& cell = depth[z * columns + x];
        cell = std::min(d, cell);
    }
    const double width = high.x - low.x, length = high.y - low.y, height = high.z - low.z;
    if (width < .11 || width > .32 || length < .12 || length > .4 || height < .15 || height > .55) return false;
    int coverage[4]{};
    for (int z = 0; z < rows; ++z) for (int x = 0; x < columns; ++x) {
        if (depth[z * columns + x] < .1) ++coverage[(z >= rows / 2 ? 2 : 0) + (x >= columns / 2 ? 1 : 0)];
    }
    return std::ranges::min(coverage) >= 35;
}

bool fitContours(const Geometry& original, const Geometry& source, Point to, Point from, Relief& displacement) {
    Relief first, second;
    if (!facialRelief(original, to, first) || !facialRelief(source, from, second)) return false;
    size_t shared = 0, outliers = 0;
    std::vector<double> reference;
    for (int z = 0; z < rows; ++z) for (int x = 0; x < columns; ++x) {
        const auto i = z * columns + x;
        if (first[i] > .1 || second[i] > .1) continue;
        ++shared;
        const auto diff = second[i] - first[i];
        if (std::abs(diff) > .028) ++outliers;
        else if (std::abs(x - columns / 2) >= 4 && std::abs(x - columns / 2) <= 10 &&
                 std::abs(z - rows / 2) < 5) reference.push_back(diff);
    }
    if (shared < 180 || outliers > shared / 10 || reference.size() < 12) return false;
    const auto middle = reference.begin() + reference.size() / 2;
    std::nth_element(reference.begin(), middle, reference.end());
    for (int z = 2; z < rows - 2; ++z) for (int x = 2; x < columns - 2; ++x) {
        double sum = 0., weights = 0.;
        for (int v = -2; v <= 2; ++v) for (int u = -2; u <= 2; ++u) {
            const auto i = (z + v) * columns + x + u;
            if (first[i] > .1 || second[i] > .1) continue;
            const auto delta = second[i] - first[i] - *middle;
            if (std::abs(delta) > .02) continue;
            const double weight = (3 - std::abs(u)) * (3 - std::abs(v));
            sum += weight * std::clamp(delta, -.008, .008);
            weights += weight;
        }
        displacement[z * columns + x] = sum / std::max(weights, 27.);
    }
    return true;
}
}

Transfer blendFeatures(const Geometry& original, const Geometry& source, int strength, std::vector<uint64_t>& result) {
    const auto& base = original.layout;
    if (base.order || strength < 1 || strength > 100) return Incompatible;
    Point to{}, from{};
    if (!landmarks(original, to) || !landmarks(source, from)) return Incompatible;
    const bool aligned = !source.layout.order && original.positions.size() == source.positions.size() &&
        std::equal(base.streams.begin(), base.streams.begin() + 23, source.layout.streams.begin()) &&
        std::abs(to.y - from.y) <= .04 && std::abs(to.z - from.z) <= .045;
    Relief displacement{};
    if (!aligned && !fitContours(original, source, to, from, displacement)) return Incompatible;
    const auto fade = [](double v) {
        const double t = std::clamp(v, 0., 1.);
        return t * t * (3. - 2. * t);
    };
    auto changed = original.positions;
    size_t compared = 0, large = 0, edits = 0;
    for (size_t i = 0; i < changed.size(); ++i) {
        const auto p = position(base, original.positions[i]);
        const double distance = p.y - to.y;
        const double weight = fade((.096 - distance) / .047) * fade((.086 - std::abs(p.x)) / .027) *
            fade((p.z - to.z + .114) / .044) * fade((to.z + .108 - p.z) / .045);
        if (weight <= 0.) continue;
        Point donor = p;
        if (aligned) donor = position(source.layout, source.positions[i]);
        else {
            const double col = columns / 2 + p.x / spacing;
            const double row = rows / 2 + (p.z - to.z) / spacing;
            if (col < 1 || row < 1 || col >= columns - 1 || row >= rows - 1) continue;
            const int x = int(col), z = int(row), cell = z * columns + x;
            const double lower = std::lerp(displacement[cell], displacement[cell + 1], col - x);
            const double upper = std::lerp(displacement[cell + columns], displacement[cell + columns + 1], col - x);
            const double eyes = fade((std::abs(p.z - to.z - .035) - .009) / .017) +
                fade((.026 - std::abs(p.x)) / .014);
            const double lips = fade((std::abs(p.z - to.z + .037) - .012) / .019) +
                fade((std::abs(p.x) - .023) / .017);
            donor.y += std::lerp(lower, upper, row - z) * std::min({1., eyes, lips});
        }
        const double dx = donor.x - p.x, dy = donor.y - p.y, dz = donor.z - p.z;
        const double length2 = dx * dx + dy * dy + dz * dz;
        ++compared;
        if (length2 > .04 * .04) {
            ++large;
            continue;
        }
        const double influence = weight * strength * .01 * (length2 > .018 * .018 ? .018 / std::sqrt(length2) : 1.);
        const auto quantize = [&](double value, int axis, double high) {
            return uint64_t(std::clamp(std::round((value - base.base[axis]) / base.step[axis]), 0., high));
        };
        const auto z = quantize(p.z + influence * dz, 0, 16777215.);
        const auto y = quantize(p.y + influence * dy, 1, 16777215.);
        const auto x = quantize(p.x + influence * dx, 2, 65535.);
        changed[i] = (z >> 8 << 16) | (z & 0xff) | (y >> 8 << 32) | ((y & 0xff) << 8) | (x << 48);
        if (changed[i] != original.positions[i]) ++edits;
    }
    if (compared < 100 || large > compared / 100 || edits < 50) return Incompatible;
    result = std::move(changed);
    return aligned ? Direct : Contours;
}

namespace {
constexpr uint64_t storyHeader = 0x03d6c42600004042ULL;
struct Window { uintptr_t cpu, size, gpu; };
struct VertexUpload {
    using Native = bool (WINAPI*)(uint64_t, uint64_t);
    Native native = nullptr;
    void (__fastcall* streamed)(const Window*, uint64_t, uint64_t) = nullptr;
    Window window{};

    bool present(uintptr_t address, size_t bytes) const;
};
bool rendererFault = false;

std::optional<VertexUpload> renderer() {
    if (rendererFault || getGameVersion() != 1794606036) return {};
    if (auto module = GetModuleHandleW(L"hustler_game.dll")) {
        const auto refresh = GetProcAddress(module, "hustler_refresh_vertices_v1");
        if (!refresh) return {};
        return VertexUpload{std::bit_cast<VertexUpload::Native>(refresh)};
    }
    const auto host = reinterpret_cast<uintptr_t>(GetModuleHandleW(nullptr));
    const auto game = reinterpret_cast<uintptr_t>(getGameBase());
    if (!host || !game) return {};
    struct Renderer {
        uint32_t stamp, size, refresh, slots;
        uint8_t savedAddress, emptyAddress, emptyLength;
    };
    static constexpr Renderer versions[] = {
        {0x6b2a0800, 0x5034000, 0xf6a940, 0x2645a20, 0x20, 0x5d, 0x51},
        {0x6b2b3b97, 0x50d5000, 0xf7f030, 0x26e22a0, 0x18, 0x78, 0x6c}
    };
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!memRead(reinterpret_cast<void*>(host + 60), &pe, 4) || pe < 64 || pe > 4096 ||
        !memRead(reinterpret_cast<void*>(host + pe + 8), &stamp, 4) ||
        !memRead(reinterpret_cast<void*>(host + pe + 80), &size, 4)) return {};
    const auto version = std::ranges::find(versions, stamp, &Renderer::stamp);
    if (version == std::end(versions) || version->size != size) return {};
    const uint8_t prologue[] = {
        0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x81, 0xec, 0xb8,
        0x00, 0x00, 0x00, 0x48, 0x8d, 0xac, 0x24, 0x80, 0x00, 0x00, 0x00, 0x48, 0xc7, 0x45, 0x30, 0xfe,
        0xff, 0xff, 0xff, 0x48, 0x89, 0x55, version->savedAddress, 0x48, 0x85, 0xd2, 0x0f, 0x84, version->emptyAddress, 0x01, 0, 0,
        0x4c, 0x89, 0xc6, 0x4d, 0x85, 0xc0, 0x0f, 0x84, version->emptyLength, 0x01, 0, 0
    };
    uint8_t observed[sizeof prologue];
    Window slotsInUse{}, window{};
    if (!memRead(reinterpret_cast<void*>(host + version->refresh), observed, sizeof observed) ||
        std::memcmp(prologue, observed, sizeof observed) ||
        !memRead(reinterpret_cast<void*>(host + version->slots), &slotsInUse, sizeof slotsInUse) ||
        slotsInUse.cpu != game + 0x9e1dac0 || slotsInUse.size != game + 0x9e1dac8 || slotsInUse.gpu != game + 0x9e1dad0 ||
        !memRead(reinterpret_cast<void*>(slotsInUse.cpu), &window, sizeof window) || !window.size) return {};
    return VertexUpload{nullptr, reinterpret_cast<decltype(VertexUpload::streamed)>(host + version->refresh), window};
}

bool VertexUpload::present(uintptr_t address, size_t bytes) const {
    __try {
        if (native) return native(address + sizeof(Surface), bytes);
        streamed(&window, address, sizeof(Surface) + bytes);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        rendererFault = true;
        return false;
    }
}

}

CharacterModel CharacterModel::current(Ped ped) {
    if (getGameVersion() != 1794606036) return {};
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    constexpr uint8_t prologue[] = {0x56, 0x48, 0x83, 0xec, 0x20, 0xe8, 0x86, 0x8f, 0x1c, 0xfb, 0x48, 0x85};
    uint8_t code[sizeof prologue];
    if (!base || !memRead(reinterpret_cast<void*>(base + 0x526e340), code, sizeof code) ||
        std::memcmp(code, prologue, sizeof code)) return {};
    alignas(16) const Ped ref = ped;
    CharacterModel model;
    __try {
        model.entity = reinterpret_cast<uintptr_t(__fastcall*)(const Ped*)>(base + 0x526e340)(&ref);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
    if (!model.entity || !memRead(reinterpret_cast<void*>(model.entity + 0x28), &model.draw, 8) || !model.draw ||
        !memRead(reinterpret_cast<void*>(model.draw + 0x150), &model.appearance, 8) || !model.appearance) return {};
    return model;
}

namespace {
std::vector<uintptr_t> displayedModels(Ped actor) {
    const auto model = CharacterModel::current(actor);
    uintptr_t pieces = 0;
    uint32_t count = 0;
    if (!model.appearance || !memRead(reinterpret_cast<void*>(model.appearance + 0x28), &count, 4) || !count || count > 64 ||
        !memRead(reinterpret_cast<void*>(model.appearance + 0x30), &pieces, 8) || !pieces) return {};
    std::vector<uintptr_t> data(10 * count);
    if (!memRead(reinterpret_cast<void*>(pieces), data.data(), data.size() * sizeof(uintptr_t))) return {};
    std::vector<uintptr_t> roots;
    for (int lod = 2; lod >= 0; --lod) for (uint32_t i = 0; i < count; ++i) {
        const auto root = data[i * 10 + lod * 3];
        if (root > 65535 && !(root & 7)) roots.push_back(root);
    }
    return roots;
}

}

bool Portrait::holds(const std::vector<uint64_t>& expected) const {
    uintptr_t value = 0;
    if (child && (!memRead(reinterpret_cast<void*>(link), &value, sizeof value) || value != child)) return false;
    if (!memRead(reinterpret_cast<void*>(stream), &value, sizeof value) || value != address) return false;
    Surface observed{};
    if (!address || expected.empty() || expected.size() != original.positions.size() ||
        !memRead(reinterpret_cast<void*>(address), &observed, sizeof observed) || !(original.layout == observed)) return false;
    const auto normals = (observed.streams[2] >> 8) * 2;
    uint64_t sample = 0;
    if (!memRead(reinterpret_cast<void*>(address + normals), &sample, 8) || sample != normal) return false;
    std::vector<uint64_t> live(expected.size());
    return memRead(reinterpret_cast<void*>(address + 0x80), live.data(), live.size() * 8) && live == expected;
}

namespace {
bool findSurface(Ped ped, int who, bool own, Portrait& head) {
    const auto roots = displayedModels(ped);
    if (roots.empty()) return false;
    std::unordered_set<uintptr_t> seen;
    auto started = std::chrono::steady_clock::now();
    for (auto root : roots) {
        if (!seen.insert(root).second) continue;
        if (std::chrono::steady_clock::now() - started > std::chrono::milliseconds(1)) {
            scriptWait(0);
            started = std::chrono::steady_clock::now();
        }
        MEMORY_BASIC_INFORMATION resource{};
        if (!VirtualQuery(reinterpret_cast<void*>(root), &resource, sizeof resource) || resource.State != MEM_COMMIT) continue;
        const auto valid = [&resource](uintptr_t candidate) {
            if (candidate < 65536 || (candidate & 7) || candidate >= 0x0000800000000000ULL) return false;
            const auto low = reinterpret_cast<uintptr_t>(resource.BaseAddress);
            if (candidate >= low && candidate - low < resource.RegionSize) return true;
            if (candidate < reinterpret_cast<uintptr_t>(resource.AllocationBase)) return false;
            MEMORY_BASIC_INFORMATION region{};
            return VirtualQuery(reinterpret_cast<void*>(candidate), &region, sizeof region) &&
                region.AllocationBase == resource.AllocationBase && region.State == MEM_COMMIT;
        };
        const auto examine = [&](uintptr_t address, uintptr_t link, uintptr_t child, uintptr_t stream) {
            if (address & (own ? 0xffff : 0xf) || !valid(address)) return false;
            Surface header{};
            if (!memRead(reinterpret_cast<void*>(address), &header, sizeof header) ||
                header.streams[0] != (storyHeader & 0xffffffffu) || header.order > 2 ||
                (own && (header.streams[1] != (storyHeader >> 32) || header.order))) return false;
            uint32_t first = UINT32_MAX;
            for (int i = 1; i < 23; ++i) {
                const auto offset = (header.streams[i] >> 8) * 2;
                if (offset > 0x80) first = std::min(first, offset);
            }
            if (first < 8128 || first > 800128 || (first & 7)) return false;
            const auto normals = (header.streams[2] >> 8) * 2;
            uint64_t normal = 0;
            if (normals < first || normals > 8000000 || !memRead(reinterpret_cast<void*>(address + normals), &normal, 8)) return false;
            if (own && (who == Jason ? normal != 0x818109dcbfe01a02ULL :
                normal != 0x801281ed23f92389ULL && normal != 0x801281edbef24a2bULL)) return false;
            Geometry mesh{header, std::vector<uint64_t>((first - 128) / 8)};
            if (!memRead(reinterpret_cast<void*>(address + 128), mesh.positions.data(), mesh.positions.size() * 8)) return false;
            Point tip;
            if (!landmarks(mesh, tip)) return false;
            Relief measured;
            if (!own && !facialRelief(mesh, tip, measured)) return false;
            head.actor = ped;
            head.link = link;
            head.child = child;
            head.stream = stream;
            head.address = address;
            head.root = root;
            head.normal = normal;
            head.original = std::move(mesh);
            return true;
        };
        uintptr_t parent[128], child[128];
        if (!memRead(reinterpret_cast<void*>(root), parent, sizeof parent)) continue;
        for (size_t i = 0; i < std::size(parent); ++i) {
            const auto pointer = parent[i], link = root + i * sizeof(uintptr_t);
            if (examine(pointer, 0, 0, link)) return true;
            if (seen.size() >= 4096 || !valid(pointer) || !seen.insert(pointer).second ||
                !memRead(reinterpret_cast<void*>(pointer), child, sizeof child)) continue;
            for (size_t j = 0; j < std::size(child); ++j)
                if (examine(child[j], link, pointer, pointer + j * sizeof(uintptr_t))) return true;
        }
    }
    return false;
}

bool showFeatures(const Portrait& head, int who, const std::vector<uint64_t>& positions) {
    if (leadFor(head.actor) != who) return false;
    const auto roots = displayedModels(head.actor);
    if (std::ranges::find(roots, head.root) == roots.end()) return false;
    const auto upload = renderer();
    const auto& before = head.applied.empty() ? head.original.positions : head.applied;
    if (!upload || before.size() != positions.size() || !head.holds(before)) return false;
    const size_t size = positions.size() * sizeof(uint64_t);
    auto* data = reinterpret_cast<void*>(head.address + sizeof(Surface));
    if (!memWrite(data, positions.data(), size)) return false;
    if (!head.holds(positions)) return false;
    if (!upload->present(head.address, size)) {
        if (head.holds(positions)) memWrite(data, before.data(), size);
        return false;
    }
    return true;
}
}

void Runtime::restoreFeatures(int who, bool unload) {
    auto& state = appearance.faces[who];
    if (state.sample.valid() && state.sample != player && modelKey(state.sample) == state.model) {
        PED::DELETE_PED(reinterpret_cast<Any>(&state.sample));
    }
    bool skipped = false;
    for (auto& target : state.targets) {
        if (target.applied.empty()) continue;
        if (!showFeatures(target, who, target.original.positions)) skipped = true;
    }
    state = {};
    if (!unload) {
        appearance.feedback[who][FaceLock] = skipped ? "Changed externally" : "Released";
        if (skipped) tell("The original face was no longer identifiable. Left it alone.");
    }
}

void Runtime::maintainFace(Ped ped, int who, bool primary, bool apply) {
    auto& state = appearance.faces[who];
    auto& requested = appearance.requested[who][FaceLock];
    const auto& look = profile.looks[who];
    const auto model = look.donor;
    const int strength = look.strength;
    auto& note = appearance.feedback[who][FaceLock];
    const auto valid = [&] {
        return look.donor == model && look.strength == strength &&
            (look.hold[FaceLock] || (requested && primary && player == ped)) && leadFor(ped) == who && !saving &&
            !CAM::IS_SCREEN_FADED_OUT() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    };
    const auto decline = [&](const char* reason, bool transient = false) {
        if (transient && ++state.retries < 3) {
            note = "Retrying face";
            state.retry = now + 12000;
            return;
        }
        note = "Unavailable";
        state.failed = model;
        requested = false;
        tell(reason);
    };
    if (!renderer()) {
        if (rendererFault) return decline("Renderer refresh failed. Face changes stopped.");
        if (apply || note != "Renderer unavailable") {
            note = "Renderer unavailable";
            requested = false;
            tell("Face features unavailable on this renderer. Your original head is unchanged.");
        }
        state.retry = now + 10000;
        return;
    }
    if (!valid()) return;
    VhWornPiece worn[160]{};
    const int count = pedWorn(ped, worn, 160);
    if (count < 1 || count > 160) return;
    if (std::none_of(worn, worn + count, [who](const auto& piece) {
        return piece.category == categories[Head] && piece.item == leadHeads[who];
    })) {
        note = "Needs original head";
        if (primary) state.retry = now + 2500;
        if (apply && primary) {
            requested = false;
            tell("Restore this character's own head before applying face features.");
        }
        return;
    }
    if (state.model != model || state.donor.positions.empty()) {
        if (!ready) return;
        note = "Loading face";
        auto at = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        at.z -= 12.f;
        Ped sample{};
        const bool created = spawnPed(model, at, 0.f, &sample) != FALSE;
        if (!created || !sample.valid() || sample == player || sample == ped || modelKey(sample) != model) {
            if (valid()) return decline("Could not load this face. Your original head was kept.", true);
            return;
        }
        state.model = model;
        state.donor = {};
        state.sample = sample;
        ENTITY::SET_ENTITY_VISIBLE(sample, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(sample, TRUE);
        ENTITY::SET_ENTITY_COLLISION(sample, FALSE, FALSE, FALSE);
        PED::SET_BLOCKING_OF_NON_TEMPORARY_EVENTS(sample, TRUE);
        Portrait donor;
        const auto limit = now + 3200;
        while (state.sample == sample && modelKey(sample) == model && valid() && now < limit) {
            if (findSurface(sample, who, false, donor)) break;
            scriptWait(125);
        }
        if (state.sample == sample && sample != player && modelKey(sample) == model)
            PED::DELETE_PED(reinterpret_cast<Any>(&state.sample));
        state.sample = {};
        if (!valid()) return;
        if (!donor.address) return decline("No compatible close-up face loaded. Select the face again in free roam.", true);
        state.retries = 0;
        state.donor = std::move(donor.original);
        logLine(std::format("[PengBoy] {} face donor {:016x} loaded", names[who], model).c_str());
    }
    if (!valid() || state.model != model || state.donor.positions.empty()) return;
    const auto roots = displayedModels(ped);
    auto target = std::ranges::find_if(state.targets, [&](const auto& item) {
        return std::ranges::find(roots, item.root) != roots.end() && item.holds(item.applied);
    });
    if (target == state.targets.end()) {
        Portrait found;
        if (!findSurface(ped, who, true, found)) {
            note = "Waiting for close-up";
            if (primary) state.retry = now + 2100;
            return;
        }
        if (!valid() || state.model != model || state.donor.positions.empty()) return;
        const auto activeModels = displayedModels(ped);
        if (std::ranges::find(activeModels, found.root) == activeModels.end()) return;
        target = std::ranges::find(state.targets, found.address, &Portrait::address);
        if (target != state.targets.end()) {
            if (target->original.layout != found.original.layout || target->normal != found.normal)
                return decline("Another change was detected on this face. Left it alone.");
            if (target->applied == found.original.positions) {
                found.original = std::move(target->original);
                found.applied = std::move(target->applied);
                found.strength = target->strength;
                found.method = target->method;
                found.source = target->source;
            } else if (target->original.positions != found.original.positions)
                return decline("Another change was detected on this face. Left it alone.");
            *target = std::move(found);
        } else {
            std::erase_if(state.targets, [](const auto& item) { return !item.holds(item.applied); });
            if (state.targets.size() >= 4) return decline("Too many face instances. Pausing changes.");
            state.targets.push_back(std::move(found));
            target = std::prev(state.targets.end());
        }
    }
    if (primary || leadFor(target->actor) != who) target->actor = ped;
    if (target->source == model && target->strength == strength) {
        if (primary) { requested = false; note = target->method == Contours ? "Contours" : "Matched"; }
        return;
    }
    std::vector<uint64_t> next;
    const auto method = blendFeatures(target->original, state.donor, strength, next);
    if (!method)
        return decline("Face layouts do not match. Kept the current head.");
    if (!valid()) return;
    if (!showFeatures(*target, who, next)) return decline("Face changed or refresh failed. Transfer stopped.");
    target->applied = std::move(next);
    target->source = model;
    target->strength = strength;
    target->method = method;
    if (primary) {
        note = method == Contours ? "Contours" : "Applied";
        requested = false;
    }
    logLine(std::format("[PengBoy] {} {} {:016x} at {}%", names[who], method == Contours ? "contours" : "direct features", model, strength).c_str());
}
}
