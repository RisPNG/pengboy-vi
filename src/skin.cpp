#include "game.hpp"
#include "skin.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

namespace victory {
namespace {
constexpr Key firstTone = 0x713db710;
constexpr Key lastTone = firstTone + SkinPlan::zones * 2;
constexpr int hairZone = 3;
constexpr Key templateTint = 0xa4eee66a;
}

bool SkinPlan::prepare(int shade) {
    if (shade < -100 || shade > 100) return false;
    count = 0;
    changed = {};
    for (int z = 0; z < zones; ++z) {
        const auto& current = original[z];
        if (current.count < 0 || current.count > capacity) return false;
        const auto start = count;
        const bool add = z != hairZone && shade != 0;
        const auto selected = firstTone + 2 * z + (shade > 0);
        int ours = 0;
        bool matches = false;
        std::array<Pigment, capacity> tint{};
        std::array<int, capacity> positions{};
        int colors = 0;
        for (int i = 0; i < current.count; ++i) {
            const auto& entry = current.layers[i];
            if (!entry.key || entry.percent > 100) return false;
            if (entry.key >= firstTone && entry.key < lastTone) {
                if (z == hairZone || (entry.key - firstTone) / 2 != static_cast<Key>(z)) return false;
                ++ours;
                matches = entry.key == selected && entry.percent == static_cast<uint32_t>(std::abs(shade));
                continue;
            }
            if (add && entry.tint) {
                positions[colors] = count;
                tint[colors++] = entry;
            }
            presets[count] = entry.key;
            amounts[count++] = entry.percent;
        }
        changed[z] = add ? ours != 1 || !matches : ours != 0;
        if (!add) continue;
        if (count - start >= capacity) return false;
        if (colors >= 3) {
            std::stable_sort(tint.begin(), tint.begin() + colors, [](const Pigment& a, const Pigment& b) {
                return a.tan == b.tan ? a.weight > b.weight : a.tan;
            });
            for (int i = 0; i < colors; ++i) {
                presets[positions[i]] = tint[i].key;
                amounts[positions[i]] = tint[i].percent;
            }
        }
        std::move_backward(presets.begin() + start, presets.begin() + count, presets.begin() + count + 1);
        std::move_backward(amounts.begin() + start, amounts.begin() + count, amounts.begin() + count + 1);
        presets[start] = selected;
        amounts[start] = std::abs(shade);
        ++count;
    }
    return true;
}

ShadeResult SkinPlan::commit(const SkinPlan& result, void** destination, const Zones& current, const Zones& next) const {
    for (int z = 0; z < zones; ++z) {
        if (result.changed[z]) return ShadeResult::Busy;
        if (!changed[z]) continue;
        const auto& before = original[z];
        const auto& after = result.original[z];
        for (int i = 0; i < before.count; ++i) {
            const auto key = before.layers[i].key;
            if (firstTone <= key && key < lastTone) continue;
            bool kept = false;
            for (int j = 0; j < after.count; ++j) {
                if (after.layers[j].key == key && after.layers[j].percent == before.layers[i].percent) kept = true;
            }
            if (!kept) return ShadeResult::Busy;
        }
        if (after.count && !next[z]) return ShadeResult::Busy;
    }
    for (int z = 0; z < zones; ++z) if (changed[z]) {
        auto* prior = reinterpret_cast<void*>(current[z]);
        if (InterlockedCompareExchangePointer(destination + z, reinterpret_cast<void*>(next[z]), prior) == prior) continue;
        for (int k = 0; k < z; ++k) if (changed[k])
            InterlockedCompareExchangePointer(destination + k, reinterpret_cast<void*>(current[k]), reinterpret_cast<void*>(next[k]));
        return ShadeResult::Loading;
    }
    return ShadeResult::Done;
}

namespace {
struct SkinMaterial {
    struct Mask { uint64_t texture; uint8_t present; uint8_t flags[7]; } maps[3];
    uint8_t parameters[0x44];
    Key key;
    float opacity, base, melanin, mixture, flush;
    uint8_t remaining[0x14];
    float strength;
    Key option;
    uint8_t mode;
    uint8_t padding[7];
};
struct SkinLayer {
    SkinMaterial::Mask mask;
    uint8_t parameters[0x30];
    uintptr_t material;
    Key key, materialKey;
    float opacity;
    uint8_t flags[8];
    uint8_t mode, zone;
    uint8_t padding[2];
};
struct LayerRef {
    uint8_t parameters[0x18];
    SkinMaterial::Mask mask;
    uint8_t settings[0x38];
    uintptr_t layer;
    Key key;
    float opacity;
    uint8_t flags[4];
    uint8_t slot, on;
    uint8_t padding[10];
};
struct SkinPreset {
    uint8_t parameters[0x18];
    int8_t slots[29];
    uint8_t flags[3];
    uint32_t limit, count;
    uintptr_t refs;
    Key key;
    uint32_t option;
    uint8_t zone;
    uint8_t padding[7];
};
static_assert(sizeof(SkinMaterial) == 0xb0 && offsetof(SkinMaterial, melanin) == 0x80);
static_assert(sizeof(SkinLayer) == 0x60 && offsetof(SkinLayer, material) == 0x40);
static_assert(sizeof(LayerRef) == 0x80 && offsetof(LayerRef, layer) == 0x60);
static_assert(sizeof(SkinPreset) == 0x58 && offsetof(SkinPreset, key) == 0x48);

struct alignas(16) Color {
    SkinMaterial material;
    SkinLayer layer;
    LayerRef ref;
};
struct ToneNode { Key key, index; uintptr_t next; };
struct Table { uintptr_t nodes; uint32_t capacity, reserved; };
using PresetLookup = uintptr_t (__fastcall*)(Key);
using NewNode = ToneNode* (__fastcall*)(size_t);
struct LayerList { uint32_t capacity, count; Key* data; };
using Compose = void (__fastcall*)(LayerList*, LayerList*, LayerList*, LayerList*, uintptr_t, Model, uintptr_t*);
using Zones = SkinPlan::Zones;
bool failed = false;

bool palette(uintptr_t game, const Table& table, uintptr_t records, PresetLookup find) {
    static uintptr_t initialized = 0;
    if (initialized == records && find(firstTone) && find(lastTone - 1)) return true;
    SkinPreset pattern{};
    Color base{};
    const auto original = find(templateTint);
    if (!original || !memRead(reinterpret_cast<void*>(original), &pattern, sizeof pattern) ||
        pattern.key != templateTint || pattern.zone || pattern.slots[12] < 0 || pattern.slots[12] >= 29 || !pattern.refs ||
        !memRead(reinterpret_cast<void*>(pattern.refs + pattern.slots[12] * sizeof(LayerRef)), &base.ref, sizeof base.ref) ||
        !base.ref.layer || !memRead(reinterpret_cast<void*>(base.ref.layer), &base.layer, sizeof base.layer) ||
        !base.layer.material || !memRead(reinterpret_cast<void*>(base.layer.material), &base.material, sizeof base.material) ||
        base.material.mode != 4) return false;
    int existing = 0;
    for (Key key = firstTone; key < lastTone; ++key) {
        const auto address = find(key);
        if (!address) continue;
        SkinPreset preset{};
        LayerRef ref{};
        if (!memRead(reinterpret_cast<void*>(address), &preset, sizeof preset) || preset.key != key ||
            preset.zone != (key - firstTone) / 2 || preset.slots[13] != 0 ||
            !memRead(reinterpret_cast<void*>(preset.refs), &ref, sizeof ref) || ref.key != key + 0x10) return false;
        ++existing;
    }
    if (existing == lastTone - firstTone) { initialized = records; return true; }
    if (existing || (records & 7)) return false;
    constexpr size_t amount = lastTone - firstTone;
    constexpr size_t size = 65536;
    MEM_ADDRESS_REQUIREMENTS limit{};
    limit.LowestStartingAddress = reinterpret_cast<void*>((records + 0x10ffff) & ~uintptr_t(0xffff));
    limit.HighestEndingAddress = reinterpret_cast<void*>(std::min<uintptr_t>(0x00007ffffffeffff,
        (records + sizeof(SkinPreset) * 0x7fff0000ULL) | 0xffffULL));
    MEM_EXTENDED_PARAMETER area{};
    area.Type = MemExtendedParameterAddressRequirements;
    area.Pointer = &limit;
    const auto reserve = std::bit_cast<decltype(&VirtualAlloc2)>(GetProcAddress(GetModuleHandleW(L"KernelBase.dll"), "VirtualAlloc2"));
    if (!reserve) return false;
    auto* colors = static_cast<Color*>(reserve(GetCurrentProcess(), nullptr, size, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE, &area, 1));
    if (!colors) return false;
    const auto start = reinterpret_cast<uintptr_t>(colors + amount);
    const auto offset = (start - records + sizeof(SkinPreset) - 1) / sizeof(SkinPreset);
    auto* presets = reinterpret_cast<SkinPreset*>(records + offset * sizeof(SkinPreset));
    const auto allocate = reinterpret_cast<NewNode>(game + 0x4f97130);
    for (Key i = 0; i < amount; ++i) {
        const auto key = firstTone + i;
        auto& color = colors[i];
        color = base;
        auto& material = color.material;
        for (auto& mask : material.maps) {
            mask.texture = 0;
            mask.present = 0;
        }
        material.key = key + 0x20;
        material.opacity = material.strength = 1.f;
        material.base = material.mixture = material.flush = 0.f;
        material.melanin = i % 2 ? -.5f : .5f;
        auto& layer = color.layer;
        layer.mask.texture = layer.mask.present = 0;
        layer.material = reinterpret_cast<uintptr_t>(&material);
        layer.materialKey = material.key;
        layer.key = key + 0x10;
        layer.opacity = 1.f;
        layer.mode = 4;
        layer.zone = static_cast<uint8_t>(i / 2);
        auto& ref = color.ref;
        ref.mask.texture = ref.mask.present = 0;
        ref.layer = reinterpret_cast<uintptr_t>(&layer);
        ref.key = layer.key;
        ref.opacity = 1.f;
        ref.slot = 13;
        ref.on = 1;
        auto& preset = presets[i];
        preset = pattern;
        std::fill_n(preset.slots, 29, int8_t{-1});
        preset.slots[13] = 0;
        preset.limit = preset.count = 1;
        preset.refs = reinterpret_cast<uintptr_t>(&ref);
        preset.key = key;
        preset.zone = layer.zone;
    }
    for (Key i = 0; i < amount; ++i) {
        const auto key = firstTone + i;
        auto** bucket = reinterpret_cast<void**>(table.nodes + (key % table.capacity) * sizeof(uintptr_t));
        auto* node = allocate(sizeof(ToneNode));
        if (!node) return false;
        node->key = key;
        node->index = static_cast<uint32_t>(offset + i);
        for (;;) {
            auto* previous = InterlockedCompareExchangePointer(bucket, nullptr, nullptr);
            node->next = reinterpret_cast<uintptr_t>(previous);
            if (InterlockedCompareExchangePointer(bucket, node, previous) == previous) break;
        }
        InterlockedIncrement(reinterpret_cast<volatile LONG*>(game + 0xa9d6378));
        if (find(key) != reinterpret_cast<uintptr_t>(&presets[i])) return false;
    }
    initialized = records;
    return true;
}

struct SkinStack {
    struct Layer { uintptr_t preset; float share; uint32_t flags; } layers[SkinPlan::capacity];
    int count;
};
static_assert(offsetof(SkinStack, count) == 0x1d0);

bool readSkin(const Zones& stacks, SkinPlan& plan) {
    for (int z = 0; z < SkinPlan::zones; ++z) {
        if (!stacks[z]) continue;
        SkinStack stack{};
        if (!memRead(reinterpret_cast<void*>(stacks[z]), &stack, sizeof stack) ||
            stack.count < 0 || stack.count > SkinPlan::capacity) return false;
        auto& current = plan.original[z];
        current.count = stack.count;
        for (int i = 0; i < stack.count; ++i) {
            const auto& entry = stack.layers[i];
            SkinPreset preset{};
            if (!entry.preset || !std::isfinite(entry.share) ||
                !memRead(reinterpret_cast<void*>(entry.preset), &preset, sizeof preset) || preset.zone != z) return false;
            auto& layer = current.layers[i];
            layer.key = preset.key;
            layer.percent = static_cast<uint32_t>(std::round(std::clamp(entry.share, 0.f, 1.f) * 100));
            if (layer.key >= firstTone && layer.key < lastTone) continue;
            bool onlyTint = true;
            for (int slot = 0; slot < 29; ++slot) {
                const int index = preset.slots[slot];
                if (index < 0) continue;
                if (slot < 12 || slot > 14) { onlyTint = false; continue; }
                if (index >= 29 || !preset.refs) return false;
                Color color{};
                if (!memRead(reinterpret_cast<void*>(preset.refs + index * sizeof(LayerRef)), &color.ref, sizeof color.ref)) return false;
                if (!color.ref.on || !color.ref.layer) continue;
                if (!memRead(reinterpret_cast<void*>(color.ref.layer), &color.layer, sizeof color.layer)) return false;
                if (!color.layer.material) continue;
                if (!memRead(reinterpret_cast<void*>(color.layer.material), &color.material, sizeof color.material)) return false;
                const auto& mat = color.material;
                if (!std::isfinite(mat.melanin) || !std::isfinite(mat.mixture) || !std::isfinite(mat.flush) ||
                    !std::isfinite(color.ref.opacity)) return false;
                layer.tint = true;
                layer.tan |= mat.melanin != 0 || mat.mixture != 0;
                const float scale = std::clamp(color.ref.opacity, 0.f, 1.f) * entry.share;
                const float magnitude = std::hypot(2.f * mat.melanin, mat.mixture, mat.flush);
                layer.weight = std::max(layer.weight, scale * magnitude);
            }
            layer.tint &= onlyTint;
        }
    }
    return true;
}

ShadeResult rebuild(Ped ped, CharacterModel actor, int who, int shade, uintptr_t game, uintptr_t tex, SkinPlan& plan, const Zones& current) {
    __try {
        Table table{};
        uintptr_t records = 0;
        if (!memRead(reinterpret_cast<void*>(game + 0xa9d6368), &table, sizeof table) ||
            !memRead(reinterpret_cast<void*>(game + 0xa9d7548), &records, sizeof records) ||
            !table.nodes || (table.nodes & 7) || !table.capacity || table.capacity > 0x100000 || !records)
            return ShadeResult::Loading;
        const auto find = reinterpret_cast<PresetLookup>(game + 0xeca500);
        if (!palette(game, table, records, find)) return ShadeResult::Unavailable;
        for (int i = 0; i < plan.count; ++i) if (!find(plan.presets[i])) return ShadeResult::Busy;
        Key empty[8]{};
        LayerList groups{4, 0, empty}, groupValues{4, 0, empty + 4};
        LayerList keys{SkinPlan::capacity * SkinPlan::zones, static_cast<uint32_t>(plan.count), plan.presets.data()};
        LayerList weights{keys.capacity, keys.count, plan.amounts.data()}, blank{};
        Zones next{};
        if (leadFor(ped) != who || CharacterModel::current(ped) != actor) return ShadeResult::Loading;
        const auto compose = reinterpret_cast<Compose>(game + 0x27bf6c0);
        compose(&groups, &groupValues, &keys, &weights, tex ? tex : reinterpret_cast<uintptr_t>(&blank), models[who], next.data());
        SkinPlan verify;
        if (!readSkin(next, verify) || !verify.prepare(shade)) return ShadeResult::Busy;
        if (CharacterModel::current(ped) != actor) return ShadeResult::Loading;
        return plan.commit(verify, reinterpret_cast<void**>(actor.appearance + 0x220), current, next);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        failed = true;
        return ShadeResult::Unavailable;
    }
}
}

ShadeResult applyShade(Ped ped, int who, int shade) {
    if (failed || getGameVersion() != 1794606036) return ShadeResult::Unavailable;
    const auto game = reinterpret_cast<uintptr_t>(getGameBase());
    if (!game) return ShadeResult::Unavailable;
    struct Signature { uintptr_t offset; uint8_t bytes[16]; };
    constexpr Signature checks[] = {
        {0x27bf6c0, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0x78}},
        {0xeca500, {0x44,0x8b,0x05,0x69,0xbe,0xb0,0x09,0x45,0x85,0xc0,0x74,0x29,0x89,0xc8,0x31,0xd2}},
        {0x4f97130, {0xba,0x10,0x00,0x00,0x00,0xe9,0x36,0x50,0xe0,0xff,0xcc,0xcc,0xcc,0xcc,0xcc,0xcc}},
        {0x10d5320, {0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x56,0x57,0x55,0x53,0x48,0x81,0xec,0xc8}}
    };
    for (const auto& check : checks) {
        uint8_t bytes[16];
        if (!memRead(reinterpret_cast<void*>(game + check.offset), bytes, sizeof bytes) ||
            std::memcmp(check.bytes, bytes, sizeof bytes)) return ShadeResult::Unavailable;
    }
    if (leadFor(ped) != who) return ShadeResult::Loading;
    const auto actor = CharacterModel::current(ped);
    const auto app = actor.appearance;
    uint8_t phase = 0;
    if (!app || (app & 7) || !memRead(reinterpret_cast<void*>(app + 0x3a2), &phase, 1) || !(phase & 2))
        return ShadeResult::Loading;
    Zones stacks{};
    SkinPlan plan;
    if (!memRead(reinterpret_cast<void*>(app + 0x220), stacks.data(), sizeof stacks) || !readSkin(stacks, plan))
        return ShadeResult::Loading;
    if (!plan.prepare(shade)) return ShadeResult::Busy;
    if (std::ranges::none_of(plan.changed, [](bool changed) { return changed; })) return ShadeResult::Matched;
    uintptr_t textures = 0;
    const bool masks = std::ranges::any_of(plan.original, [](const auto& zone) {
        for (int i = 0; i < zone.count; ++i)
            if (zone.layers[i].key < firstTone || zone.layers[i].key >= lastTone) return true;
        return false;
    });
    if (masks) {
        uint32_t count = 0;
        if (!memRead(reinterpret_cast<void*>(app + 0x2bc), &count, 4) || count > 4096) return ShadeResult::Loading;
        for (const auto object : {app, actor.draw}) {
            uintptr_t link[3]{};
            LayerList list{};
            const auto at = (object + (object == app ? 0x317 : 0x9e7)) & ~uintptr_t(15);
            if (!memRead(reinterpret_cast<void*>(at), link, sizeof link) || link[0] != object ||
                link[1] != actor.entity || !link[2] ||
                !memRead(reinterpret_cast<void*>(link[2] + 0x240), &list, sizeof list) || list.count != count) continue;
            Key check = 0;
            if (count && (!list.data || !memRead(list.data + count - 1, &check, 4))) continue;
            textures = link[2] + 0x240;
            break;
        }
        if (!textures) return ShadeResult::Loading;
    }
    return rebuild(ped, actor, who, shade, game, textures, plan, stacks);
}
}
