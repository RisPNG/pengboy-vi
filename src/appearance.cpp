#include "game.hpp"
#include "skin.hpp"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>
#include <format>

namespace victory {
namespace {
constexpr Lock owner[] = {FaceLock, ToneLock, HairLock, HairLock};

bool streamAccessory(Ped ped, const Piece& piece) {
    constexpr GameCode modelInfo{0x000bf810, {0x56, 0x57, 0x55, 0x53, 0x48, 0x85, 0xc9, 0x74, 0x4b, 0x44, 0x8b, 0x15}};
    constexpr GameCode lookup{0x05b56080, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xce, 0xc7}};
    constexpr GameCode request{0x007a0e80, {0x56, 0x57, 0x48, 0x83, 0xec, 0x78, 0x4c, 0x89, 0xc8, 0x4c, 0x8b, 0x8c}};
    constexpr GameCode build{0x01a67930, {0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28, 0x44, 0x89, 0xc0, 0x44}};
    constexpr GameCode resident{0x019e4dd0, {0x56, 0x57, 0x48, 0x83, 0xec, 0x28, 0x48, 0x89, 0xce, 0x48, 0x8d, 0x7c}};
    constexpr GameCode signatures[]{modelInfo, lookup, request, build, resident};
    const auto image = gameImage(signatures);
    if (!image) return true;

    using ModelInfo = uint64_t(__fastcall*)(Model, uint32_t*, uint8_t);
    using OutfitKey = void*(__fastcall*)(void*, uint32_t, uint32_t);
    using ItemKey = void*(__fastcall*)(void*, Key, uint32_t, Key);
    using Request = void*(__fastcall*)(void*, const void*, uint32_t, const float*, void*, void*);
    using Resident = bool(__fastcall*)(const void*);
    const auto ask = [image, request](const void* key) {
        alignas(16) Key result[4]{};
        alignas(16) float location[4]{};
        alignas(16) uint64_t callbacks[8]{};
        reinterpret_cast<Request>(image + request.rva)(result, key, 0, location, callbacks, callbacks + 4);
        return std::memcmp(result, key, sizeof(Piece)) == 0;
    };
    const auto body = CharacterModel::current(ped);
    uintptr_t model = 0;
    Key sex = 0;
    if (!body.entity || !memRead(reinterpret_cast<const void*>(body.entity + 0x20), &model, sizeof model) ||
        !model || !memRead(reinterpret_cast<const void*>(model + 0x264), &sex, sizeof sex)) return false;
    const uint32_t gender = sex && sex != 0xf6a70676 ? 1 : 0;
    const auto itemKey = reinterpret_cast<ItemKey>(image + build.rva);
    alignas(16) Key known[4]{};
    itemKey(known, piece.item, gender, 0);
    if (known[0] != piece.item) {
        for (const auto& kit : std::ranges::equal_range(catalog::accessoryKits, piece.item, {}, &AccessoryKit::item)) {
            uint32_t index = 0x3fffff;
            if (!reinterpret_cast<ModelInfo>(image + modelInfo.rva)(kit.model, &index, 1)) continue;
            index &= 0x3fffff;
            if (index == 0x3fffff) continue;
            alignas(16) Key outfit[4]{};
            reinterpret_cast<OutfitKey>(image + lookup.rva)(outfit, index, 0);
            if (!outfit[0]) continue;
            for (int attempt = 0; attempt < 60; ++attempt) {
                if (attempt % 10 == 0 && !ask(outfit)) break;
                scriptWait(100);
                if (!ENTITY::DOES_ENTITY_EXIST(ped)) return false;
                itemKey(known, piece.item, gender, 0);
                if (known[0] == piece.item) break;
            }
            if (known[0] == piece.item) break;
        }
        if (known[0] != piece.item) return false;
    }
    alignas(16) Key asset[4]{piece.item, piece.pack, piece.fit, 0};
    const auto loaded = reinterpret_cast<Resident>(image + resident.rva);
    for (int attempt = 0; !loaded(asset); ++attempt) {
        if (attempt == 50 || (attempt % 10 == 0 && !ask(asset))) return false;
        scriptWait(80);
        if (!ENTITY::DOES_ENTITY_EXIST(ped)) return false;
    }
    return true;
}

bool equipPiece(Ped ped, const Piece& piece, const Observation& outfit) {
    const auto prior = std::ranges::find_if(outfit.clothing, [&](const WornGarment& worn) {
        return worn.key.item == piece.item && worn.key.pack != piece.pack;
    });
    const auto old = prior == outfit.clothing.end() ? Piece{} : prior->key;
    if (old.item && !pedWornRemove(ped, old.item)) return false;
    const auto bytes = std::bit_cast<std::array<uint8_t, 12>>(piece);
    if (pedWornEquip(ped, bytes.data())) return true;
    if (old.item && ENTITY::DOES_ENTITY_EXIST(ped)) {
        const auto restore = std::bit_cast<std::array<uint8_t, 12>>(old);
        pedWornEquip(ped, restore.data());
    }
    return false;
}

bool readAppearance(Ped ped, Observation& out, bool body) {
    VhWornKey worn[192]{};
    const int count = pedWornKeys(ped, worn, 192);
    if (count <= 0 || count > 192) return false;
    out.actor = ped;
    out.parts = {};
    out.facialHair = {BarberSelection{}, BarberSelection{}};
    out.clothing.clear();
    out.clothingReady = true;
    for (auto& items : out.worn) items.clear();
    for (int n = 0; n < count; ++n) {
        const auto category = worn[n].category;
        const bool style = std::ranges::find(facialStyles, category) != std::end(facialStyles);
        if (style || std::ranges::find(facialColors, category) != std::end(facialColors)) {
            auto& selection = out.facialHair[style ? Beard : BeardColor];
            if (!selection) continue;
            const auto piece = std::bit_cast<Piece>(worn[n].key);
            if (!worn[n].hasKey || !piece.item || piece.item != worn[n].item || piece.fit >> 24 != 0xff)
                selection.reset();
            else if (std::ranges::find(selection->pieces, piece.item, &Piece::item) == selection->pieces.end())
                selection->pieces.push_back(piece);
            continue;
        }
        if (catalog::outfitPiece(category, worn[n].item)) {
            const auto key = std::bit_cast<Piece>(worn[n].key);
            if (!worn[n].hasKey || !key.item || key.item != worn[n].item || key.fit >> 24 != 0xff ||
                std::ranges::any_of(out.clothing, [&](const auto& item) { return item.key.item == key.item; }))
                out.clothingReady = false;
            else out.clothing.push_back({worn[n].category, key});
            continue;
        }
        for (int p = 0; p < Parts; ++p) {
            if (worn[n].category != categories[p]) continue;
            out.worn[p].push_back(worn[n].item);
            auto& part = out.parts[p];
            if (worn[n].hasKey) part = std::bit_cast<Piece>(worn[n].key);
            else part = {worn[n].item, 0, 0};
        }
    }
    if (!body) return true;
    VhBodyControl raw[512]{};
    const int length = pedBody(ped, raw, 512);
    out.shape.clear();
    out.unpaired.clear();
    if (length < 1 || length > 512) return true;
    for (const auto& slider : catalog::controls) {
        const auto more = std::find_if(raw, raw + length, [&](const auto& c) { return c.id == slider.more; });
        if (more == raw + length) continue;
        const auto less = std::find_if(raw, raw + length, [&](const auto& c) { return c.id == slider.less; });
        if (slider.less && less == raw + length) out.unpaired.push_back(slider.more);
        const float value = more->value - (slider.less && less != raw + length ? less->value : 0.f);
        if (std::isfinite(value) && std::abs(value) <= 3.f) out.shape[slider.more] = static_cast<int>(std::round(value * 1000));
    }
    return true;
}
}

bool PlayerSize::apply(const CharacterModel& model, int percent) {
    if (!model.entity) return false;
    if (percent == 100 && model.entity != entity) {
        *this = {};
        return true;
    }
    uintptr_t physics = 0;
    memRead(reinterpret_cast<void*>(model.entity + 0x38), &physics, sizeof physics);
    const uintptr_t matrices[] = {
        model.entity + 0x40, model.draw ? model.draw + 0x160 : 0, model.draw ? model.draw + 0x1e0 : 0,
        physics > 0x10000 ? physics + 0x50 : 0
    };
    float origin[3]{}, target = 0.f;
    bool complete = true;
    for (auto address : matrices) {
        float m[16]{};
        const bool root = address == matrices[0];
        if (!address || !memRead(reinterpret_cast<void*>(address), m, sizeof m) ||
            !std::isfinite(m[7]) || !std::isfinite(m[11]) || std::abs(m[7]) >= .3f || std::abs(m[7] - m[11]) > .00001f ||
            !std::isfinite(m[12]) || !std::isfinite(m[13]) || !std::isfinite(m[14])) {
            if (root) return false;
            continue;
        }
        if (root) {
            if (entity != model.entity) {
                if (m[7] <= -.2f || m[7] >= .25f) return false;
                entity = model.entity;
                original = m[7];
                limit = std::min(Appearance::maxSize, static_cast<int>(std::round(125.f / (1.f + original))));
            }
            std::copy_n(m + 12, 3, origin);
            target = percent <= 100 ? original : std::min(.25f, (1.f + original) * percent / 100.f - 1.f);
        } else if (std::abs(m[12] - origin[0]) > 1.f || std::abs(m[13] - origin[1]) > 1.f || std::abs(m[14] - origin[2]) > 1.f) continue;
        if (std::abs(m[7] - target) < .00001f) continue;
        auto first = reinterpret_cast<void*>(address + 0x1c);
        auto second = reinterpret_cast<void*>(address + 0x2c);
        if (!memWrite(first, &target, sizeof target)) {
            if (root) return false;
            complete = false;
        } else if (!memWrite(second, &target, sizeof target)) {
            memWrite(first, &m[7], sizeof target);
            if (root) return false;
            complete = false;
        }
    }
    if (complete && percent == 100) *this = {};
    return complete;
}

bool AppearanceState::readFeature(Look& target, int who, Lock group, Source source) const {
    const auto& current = source == Original ? original[who] : live[who];
    const bool selected = source == Selection;
    if (group == ClothingLock) {
        if (selected && !target.clothing.empty()) return true;
        if ((source != Original && !current.clothingReady) || current.clothing.empty()) return false;
        target.clothing = current.clothing;
    } else if (group == BodyLock) {
        if (current.shape.empty() || std::ranges::any_of(original[who].shape, [&](const auto& control) {
            return !current.shape.contains(control.first);
        })) return false;
        if (selected) target.shape.insert(current.shape.begin(), current.shape.end());
        else target.shape = current.shape;
    } else if (group == FacialHairLock) {
        if (who != Jason || !current.facialHair[Beard] || !current.facialHair[BeardColor]) return false;
        for (int i = 0; i < BarberParts; ++i) {
            auto& choice = target.facialHair[i];
            const auto& actual = current.facialHair[i];
            if (!choice || (!selected && !std::ranges::is_permutation(choice->pieces, actual->pieces))) choice = actual;
        }
    } else if (group == HairLock) {
        const auto hair = selected && target.parts[Hair].item ? target.parts[Hair] : current.parts[Hair];
        const auto dye = selected && (target.undyed || target.parts[Dye].item) ? target.parts[Dye] : current.parts[Dye];
        if (!hair.item || !hair.fit || (dye.item && !dye.fit) ||
            (!selected && (current.worn[Hair].size() > 1 || current.worn[Dye].size() > 1))) return false;
        target.parts[Hair] = hair;
        target.parts[Dye] = dye;
        target.undyed = !dye.item;
    } else if (group == FaceLock) {
        auto head = selected && target.parts[Head].item ? target.parts[Head] : current.parts[Head];
        if (head.item == leadHeads[who] && !head.fit) head = {head.item, 0x44e21c90, 0xff0f0401};
        if (!head.item || !head.fit || (!selected && current.worn[Head].size() > 1)) return false;
        target.parts[Head] = head;
        if (selected) return !target.donor || head.item == leadHeads[who];
        target.donor = 0;
        if (source == Live && head.item == leadHeads[who]) {
            for (const auto& portrait : faces[who].targets) {
                if (portrait.actor != current.actor || !portrait.holds(portrait.applied)) continue;
                target.donor = portrait.source;
                target.strength = portrait.strength;
                break;
            }
        }
    } else if (group == ToneLock) {
        if (selected && (target.shade || target.parts[ToneSlot].item)) return true;
        const auto actor = std::ranges::find(actors, current.actor, &PendingLook::actor);
        const int shade = source == Live && actor != actors.end() ? actor->shade : 0;
        const auto tone = current.parts[ToneSlot];
        if (current.worn[ToneSlot].size() > 1 || (tone.item && !tone.fit && !shade)) return false;
        target.shade = shade;
        target.parts[ToneSlot] = tone.fit ? tone : Piece{};
    }
    return true;
}

void Runtime::saveLook(int who, size_t slot) {
    if (!ready || lead != who || saving || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
        return tell(std::format("Switch to {} in free roam to save this look.", names[who]));
    auto& live = appearance.live[who];
    if (!readAppearance(player, live, true) || !live.clothingReady || live.clothing.empty())
        return tell("Outfit incomplete. Wait for clothing to load. Your slot is unchanged.");
    const auto& look = profile.looks[who];
    Look saved = look;
    for (auto group : lookParts) {
        if (group == FacialHairLock && who != Jason) continue;
        const bool selected = look.hold[group] || appearance.requested[who][group];
        if (!appearance.readFeature(saved, who, group, selected ? AppearanceState::Selection : AppearanceState::Live))
            return tell(std::format("Wait for {} to load. Your slot is unchanged.", locks[group]));
    }
    auto& entry = profile.savedLooks[who][slot];
    if (!entry) entry.emplace().name = std::format("Look {}", slot + 1);
    entry->look = std::move(saved);
    dirty = true;
    commit();
    if (!dirty || path.empty()) tell(std::format("{} / {} saved with clothing.", names[who], entry->name));
}

void Runtime::loadLook(int who, size_t slot, std::span<const Lock> features) {
    const auto& entry = profile.savedLooks[who][slot];
    if (!entry) return tell("Save a look in this slot first.");
    if (!ready || saving) return tell("Wait for free roam and for saving to finish.");
    const auto& saved = entry->look;
    if (saved.clothing.empty() && std::ranges::find(features, ClothingLock) != features.end())
        return tell("This older slot has no clothing. Choose Load look or save over it.");
    auto& look = profile.looks[who];
    for (const auto group : features) {
        if (group == FaceLock) {
            restoreFeatures(who);
            look.donor = saved.donor;
            look.strength = saved.strength;
        } else if (group == ToneLock) {
            restoreTone(who);
            look.shade = saved.shade;
        } else if (group == HairLock) {
            look.undyed = saved.undyed;
        } else if (group == FacialHairLock) {
            if (who != Jason || (!saved.facialHair[Beard] && !saved.facialHair[BeardColor])) {
                if (features.size() == 1) return tell("This slot has no saved facial hair.");
                continue;
            }
            look.facialHair = saved.facialHair;
        } else if (group == BodyLock) {
            look.size = saved.size;
            look.shape = saved.shape;
        } else if (group == ClothingLock) {
            look.clothing = saved.clothing;
        }
        for (int p = 0; p < Parts; ++p)
            if (owner[p] == group) look.parts[p] = saved.parts[p];
        appearance.requested[who][group] = false;
        if (group == ToneLock && !look.shade && !look.parts[ToneSlot].item) {
            if (appearance.original[who].parts[ToneSlot].item) applyLook(who, group, true);
            continue;
        }
        applyLook(who, group);
    }
    dirty = true;
    commit();
    if (!dirty || path.empty()) tell(std::format("{} / {} loaded. {}", names[who], features.size() == 1 ? locks[features.front()] : entry->name,
        who == lead ? "Applying as assets load." : "Switch to this character to finish applying."));
}

std::optional<int> Observation::presetValue(const BodyPreset& preset, size_t index) const {
    const auto& control = catalog::controls[index];
    const auto it = shape.find(control.more);
    if (it == shape.end()) return {};
    const bool paired = control.less && std::ranges::find(unpaired, control.more) == unpaired.end();
    if (const auto* body = std::get_if<CharacterBody>(&preset.source)) {
        const auto value = body->values[index];
        if (!value || (!paired && *value < 0)) return {};
        return *value;
    }
    const auto adjustment = std::get<BodyAdjustment>(preset.source);
    if (control.type != adjustment.type) return {};
    const int low = !paired || (control.type == Muscle && it->second >= 0) ? 0 : -3000;
    const int offset = static_cast<int>(std::round(adjustment.amount * control.share / 100.));
    return std::clamp(it->second + offset, low, 3000);
}

void Runtime::bodyPreset(int who, const BodyPreset& preset) {
    const auto& base = appearance.original[who];
    auto& shape = profile.looks[who].shape;
    int count = 0;
    for (size_t i = 0; i < catalog::controls.size(); ++i) {
        const auto value = base.presetValue(preset, i);
        if (!value) continue;
        shape[catalog::controls[i].more] = *value;
        ++count;
    }
    if (!count) return tell(std::format("Switch to {} and wait for body controls to load.", names[who]));
    dirty = true;
    applyLook(who, BodyLock);
    tell(std::format("{} / {} / {} controls selected.", names[who], preset.name, count));
}

void Runtime::changeAccessory(const Job& job) {
    const int who = job.lead;
    const auto ped = job.actor;
    const auto slot = job.type == JobType::Headwear ? AccessorySlot::Headwear : AccessorySlot::Eyewear;
    const auto* choice = job.key ? &catalog::accessories[job.key - 1] : nullptr;
    if (!roaming) return tell("Return to free roam before changing accessories.");
    if (appearance.requested[who][ClothingLock]) return tell("Wait for the outfit to finish loading.");
    auto& live = appearance.live[who];
    if (!readAppearance(ped, live, false) || !live.clothingReady) return tell("Wait for the outfit to finish loading.");
    const auto inSlot = [slot](const WornGarment& garment) { return catalog::accessorySlot(garment.category) == slot; };
    const auto previous = live.clothing;
    if (!choice && std::ranges::none_of(previous, inSlot)) return tell("Nothing in this slot.");
    const auto revision = inventoryRevision;
    const auto current = [&] { return revision == inventoryRevision && player == ped && who == lead && leadFor(ped) == who; };
    Key keep = 0;
    if (choice) {
        for (const auto item : choice->variants) {
            const Piece key{item, choice->pack, 0xff0f0401};
            const bool available = streamAccessory(ped, key);
            if (!current() || appearance.requested[who][ClothingLock]) return;
            if (!available) continue;
            const bool accepted = equipPiece(ped, key, live);
            if (!current()) return;
            if (!accepted || !readAppearance(ped, live, false)) continue;
            if (std::ranges::any_of(live.clothing, [&](const WornGarment& worn) {
                return inSlot(worn) && worn.key.item == key.item && worn.key.pack == key.pack;
            })) {
                keep = item;
                break;
            }
        }
        if (!keep) return tell("This accessory did not load. Try another style.");
    }
    for (const auto& worn : previous) {
        if (!inSlot(worn) || worn.key.item == keep) continue;
        pedWornRemove(ped, worn.key.item);
        if (!current()) return;
    }
    if (!readAppearance(ped, live, false) || !live.clothingReady ||
        std::ranges::count_if(live.clothing, inSlot) != (keep ? 1 : 0) ||
        (keep && std::ranges::none_of(live.clothing, [keep](const WornGarment& piece) { return piece.key.item == keep; })))
        return tell("Could not verify this accessory. Your clothing lock is unchanged.");
    auto& original = appearance.original[who].clothing;
    if (original.empty()) original = previous;
    auto& look = profile.looks[who];
    if (look.hold[ClothingLock]) {
        std::erase_if(look.clothing, inSlot);
        std::ranges::copy_if(live.clothing, std::back_inserter(look.clothing), inSlot);
        dirty = true;
    }
    tell(std::format("{} / {}", names[who], choice ? choice->name : "Accessory removed"));
}

void Runtime::takeOffOutfit() {
    constexpr Key baseLayers[] = {
        joaat("undies"), joaat("altundies"), joaat("proxyundies"),
        joaat("bras"), joaat("altbras"), joaat("proxybras"),
        joaat("lingerie"), joaat("altlingerie"), joaat("proxylingerie"),
        joaat("swimsuit"), joaat("altswimsuit"), joaat("proxyswimsuit")
    };
    const auto actor = player;
    const int who = lead;
    Observation outfit;
    if (!readAppearance(actor, outfit, false) || !outfit.clothingReady) return tell("Wait for the outfit to finish loading.");
    std::vector<Key> layers;
    for (const auto& item : outfit.clothing) {
        if ((std::ranges::binary_search(catalog::clothingCategories, item.category) || catalog::accessorySlot(item.category)) &&
            std::ranges::find(baseLayers, item.category) == std::end(baseLayers) &&
            std::ranges::find(layers, item.category) == layers.end()) layers.push_back(item.category);
    }
    if (layers.empty()) return tell("No removable clothing equipped.");
    if (layers.size() > 64) return tell("Too many clothing layers. Change outfits first.");
    auto& original = appearance.original[who].clothing;
    if (original.empty()) original = outfit.clothing;
    const auto revision = inventoryRevision;
    const bool removed = pedWornRemoveCategories(actor, layers.data(), static_cast<int>(layers.size())) != FALSE;
    if (revision != inventoryRevision || actor != player || who != lead) return;
    auto& live = appearance.live[who];
    if (!readAppearance(actor, live, false)) return tell("Could not verify the outfit.");
    if (!removed && live.clothing == outfit.clothing) return tell("The game kept the current outfit.");
    auto& look = profile.looks[who];
    if (look.hold[ClothingLock] && live.clothingReady && !live.clothing.empty()) {
        look.clothing = live.clothing;
        dirty = true;
    }
    appearance.requested[who][ClothingLock] = false;
    appearance.feedback[who][ClothingLock] = "Matched";
    const bool remaining = std::ranges::any_of(live.clothing, [&](const WornGarment& worn) {
        return std::ranges::find(layers, worn.category) != layers.end();
    });
    tell(remaining ? "The game kept some clothing. Ownership unchanged." : "Outfit taken off. Ownership unchanged.");
}

void Runtime::toggleLock(int who, Lock group) {
    auto& look = profile.looks[who];
    auto& pending = appearance.requested[who][group];
    if (look.hold[group]) {
        look.hold[group] = false;
        pending = false;
        appearance.feedback[who][group] = "Released";
    } else {
        if (!ready || saving || lead != who || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
            return tell(std::format("Switch to {} in free roam first.", names[who]));
        auto& live = appearance.live[who];
        if (!readAppearance(player, live, group == BodyLock))
            return tell("Give the character time to load.");
        if (!appearance.readFeature(look, who, group, pending ? AppearanceState::Selection : AppearanceState::Live))
            return tell(std::format("Wait for {} to finish loading. Lock unchanged.", locks[group]));
        look.hold[group] = true;
        applyLook(who, group);
    }
    dirty = true;
    if (!blocked) tell(std::format("{} / {} {}", names[who], locks[group], look.hold[group] ? "locked" : "released"));
}

void Runtime::applyLook(int who, Lock group, bool restore) {
    auto& look = profile.looks[who];
    auto& face = appearance.faces[who];
    if (group == FaceLock) {
        face.failed = 0;
        face.retry = 0;
        face.retries = 0;
    }
    if (restore) {
        if (!appearance.readFeature(look, who, group, AppearanceState::Original)) return tell("The original has not loaded yet.");
        if (group == FaceLock) restoreFeatures(who);
        if (group == ToneLock) restoreTone(who);
        dirty = true;
    }
    appearance.requested[who][group] = true;
    appearance.feedback[who][group] = "Waiting";
    appearance.nextScan = appearance.nextPiece = 0;
    for (auto& a : appearance.actors) if (a.lead == who) {
        if (group == BodyLock) a.bodyAt = 0;
        if (group == FacialHairLock) a.barber = {};
        if (group == ClothingLock) a.outfit = {};
        if (group == FaceLock) a.faceAt = 0;
        if (group == ToneLock) {
            a.skinAt = now + 300;
            a.builds = 0;
        }
        for (int p = 0; p < Parts; ++p) if (owner[p] == group) {
            a.misses[p] = 0;
            a.retry[p] = 0;
        }
    }
}

void Runtime::selectFacialHair(BarberPart part, Key kit) {
    if (!ready || saving) return tell("Wait for free roam and for saving to finish.");
    BarberSelection selection;
    if (kit) {
        const auto style = std::ranges::find(catalog::barber, kit, &BarberItem::kit);
        if (style == catalog::barber.end() || style->part != part) return tell("Unknown barber selection. Facial hair unchanged.");
        selection.kit = kit;
        for (Key item : style->pieces)
            if (item) selection.pieces.push_back({item, 0x44e21c90, 0xff0f0401});
    }
    auto& look = profile.looks[Jason];
    if (!look.hold[FacialHairLock] && !appearance.requested[Jason][FacialHairLock]) look.facialHair = {};
    look.facialHair[part] = std::move(selection);
    dirty = true;
    applyLook(Jason, FacialHairLock);
}

void Runtime::setPart(int who, Part part, Key id) {
    const auto group = owner[part];
    auto& look = profile.looks[who];
    if (part == Head) look.donor = 0;
    if (group == HairLock && !look.hold[group] && !appearance.requested[who][group]) {
        look.parts[Hair] = look.parts[Dye] = {};
        look.undyed = false;
    }
    if (part == Dye) look.undyed = false;
    if (part == ToneSlot && look.shade) {
        restoreTone(who);
        look.shade = 0;
    }
    auto& current = look.parts[part];
    current = {id, 0x44e21c90, 0xff0f0401};
    dirty = true;
    applyLook(who, group);
}

void Runtime::adjust(int who, const Control& control, int step) {
    auto& look = profile.looks[who];
    const auto& live = appearance.live[who].shape;
    if (!live.contains(control.more) && !look.shape.contains(control.more)) return tell("Load this character and check that the control exists.");
    auto [it, inserted] = look.shape.try_emplace(control.more, 0);
    if (inserted) it->second = live.at(control.more);
    const int minimum = control.less ? -3000 : 0;
    it->second = std::clamp(it->second + step, minimum, 3000);
    dirty = true;
    applyLook(who, BodyLock);
}

void Runtime::restoreTone(int who) {
    bool busy = false;
    for (auto& actor : appearance.actors) {
        if (actor.lead != who || !actor.shade || leadFor(actor.actor) != who) continue;
        const auto result = applyShade(actor.actor, who, 0);
        if (result == ShadeResult::Done || result == ShadeResult::Matched) actor.shade = 0;
        else busy = true;
    }
    appearance.feedback[who][ToneLock] = busy ? "Restore pending" : "Released";
}

void Runtime::scanActors() {
    watchLooks = false;
    for (int i = 0; i < Leads; ++i) for (int lock = 0; lock < Locks; ++lock) {
        if (profile.looks[i].hold[lock] || appearance.requested[i][lock]) watchLooks = true;
    }
    if (!watchLooks && !blocked && !ready) return;
    auto& actors = appearance.actors;
    auto watch = [&](Ped ped, int index) {
        if (index < 0) return;
        auto it = std::ranges::find(actors, ped, &PendingLook::actor);
        if (it == actors.end()) {
            if (actors.size() >= 12) return;
            actors.push_back({ped, index});
            it = std::prev(actors.end());
        }
        if (it->lead != index) *it = {ped, index};
        it->seen = now;
    };
    if (ready) watch(player, lead);
    if (watchLooks) {
        Ped dressed[48]{};
        int count = pedsDressed(dressed, 48);
        for (int n = 0; n < count && n < 48; ++n) {
            const int who = leadFor(dressed[n]);
            if (who >= 0) {
                watch(dressed[n], who);
                appearance.nextPiece = 0;
            }
        }
    }
    if (now < appearance.nextScan) return;
    appearance.nextScan = now + 1250;
    std::erase_if(actors, [&](const PendingLook& item) { return now > item.seen + 3000 || leadFor(item.actor) != item.lead; });
    if (!watchLooks && !ready) return;
    partner = {};
    for (Key hash : characters) {
        const auto identity = PERSCHAR::VI_GET_PERSISTENT_CHARACTER(hash);
        if (!identity.valid()) continue;
        const auto ped = PERSCHAR::_GET_PERSCHAR_PED_INDEX(identity);
        const int who = leadFor(ped);
        if (ready && who >= 0 && who != lead && !ENTITY::IS_ENTITY_DEAD(ped)) partner = ped;
        if (watchLooks) watch(ped, who);
    }
    if (!watchLooks && partner.valid()) return;
    Ped nearby[160]{};
    const int count = worldGetAll(VH_WORLD_PEDS, nearby, 160);
    for (int n = 0; n < count && n < 160; ++n) {
        const auto ped = nearby[n];
        const int who = leadFor(ped);
        if (ready && !partner.valid() && who >= 0 && who != lead && !ENTITY::IS_ENTITY_DEAD(ped) && ENTITY::IS_ENTITY_VISIBLE(ped)) partner = ped;
        if (watchLooks) watch(ped, who);
        else if (partner.valid()) break;
    }
}

bool Runtime::donorReady(Model model) {
    if (!model || (lead >= 0 && model == models[lead])) return true;
    auto [entry, inserted] = appearance.donors.try_emplace(model);
    auto& request = entry->second;
    if (inserted) request.requested = now;
    request.lastUse = now;
    return request.loaded || now >= request.requested + 6000;
}

void Runtime::updateDonors(bool unload) {
    std::erase_if(appearance.donors, [&](auto& entry) {
        auto& [model, request] = entry;
        if (unload || now > request.lastUse + 10000) {
            vh::invoke<void>(0xD742B065B5269106ULL, model);
            return true;
        }
        if (now >= request.next) {
            request.loaded = (vh::invoke<uint64_t>(0x622A2E49ED7C4747ULL, model) & 0xff) != 0;
            if (!request.loaded) vh::invoke<void>(0x9DB903CF05D701C5ULL, model, FALSE);
            request.next = now + (request.loaded ? 1500 : 350);
        }
        return false;
    });
}

void Runtime::maintainLook() {
    if ((!watchLooks && !blocked) || now < appearance.nextPiece || appearance.actors.empty()) return;
    auto& state = appearance;
    state.nextPiece = now + (state.actors.size() == 1 ? 140 : 75);
    auto& actor = state.actors[state.cursor++ % state.actors.size()];
    const auto ped = actor.actor;
    const int who = actor.lead;
    if (leadFor(ped) != who || ENTITY::IS_ENTITY_DEAD(ped)) return;
    const bool primary = player == ped && lead == who && ready;
    auto& look = profile.looks[who];
    auto& pending = state.requested[who];
    auto& notes = state.feedback[who];
    auto& base = state.original[who];
    const auto active = [&](Lock lock) {
        return look.hold[lock] || (primary && pending[lock]);
    };
    const bool shape = now >= actor.bodyAt && (active(BodyLock) || (primary && (blocked || base.shape.empty())));
    Observation snapshot;
    if (!readAppearance(ped, snapshot, shape)) return;
    if (primary) {
        if (active(HairLock) && look.hold[HairLock] && !look.parts[Hair].item && !look.parts[Dye].item) {
            const auto style = snapshot.parts[Hair], dye = snapshot.parts[Dye];
            const bool stable = now >= readyAt + 2500 && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() &&
                style.fit && snapshot.worn[Hair].size() == 1 && snapshot.worn[Dye].size() <= 1 &&
                std::ranges::any_of(catalog::styles, [style, who](const Style& c) {
                    return !c.dye && c.item == style.item && c.fit == who + 1 && std::string_view(c.origin) == "Salon";
                });
            if (!stable || actor.hairstyle != style || actor.color != dye) {
                actor.hairstyle = style;
                actor.color = dye;
                actor.steadyAt = now + 2500;
                notes[HairLock] = "Waiting for style";
            } else if (now >= actor.steadyAt) {
                look.parts[Hair] = style;
                if (dye.fit) look.parts[Dye] = dye;
                dirty = true;
                tell(std::format("{} / saved and locked the current hairstyle.", names[who]));
            }
        }
        if (!base.actor.valid()) {
            base.actor = ped;
            base.parts = snapshot.parts;
        }
        if (who == Jason && !base.facialHair[Beard] && snapshot.facialHair[Beard] && snapshot.facialHair[BeardColor])
            base.facialHair = snapshot.facialHair;
        if (!snapshot.shape.empty()) {
            for (auto [key, value] : snapshot.shape) {
                if (base.shape.try_emplace(key, value).second && std::ranges::find(snapshot.unpaired, key) != snapshot.unpaired.end())
                    base.unpaired.push_back(key);
            }
        }
        if (base.clothing.empty() && snapshot.clothingReady && !snapshot.clothing.empty())
            base.clothing = snapshot.clothing;
        auto& live = state.live[who];
        live.actor = ped;
        live.parts = snapshot.parts;
        live.facialHair = snapshot.facialHair;
        live.clothing = snapshot.clothing;
        live.clothingReady = snapshot.clothingReady;
        live.worn = snapshot.worn;
        if (shape) live.shape = snapshot.shape;
        if (blocked) for (auto group : lookParts) {
            if (active(group) || (group == BodyLock && !shape) || (group == FacialHairLock && who != Jason)) continue;
            state.readFeature(look, who, group);
        }
    }
    if (shape) {
        actor.bodyAt = now + 365;
        if (active(BodyLock) && !snapshot.shape.empty()) {
            const auto& wanted = look.shape;
            int applied = 0, failed = 0;
            for (auto& control : catalog::controls) {
                const auto it = wanted.find(control.more);
                if (it == wanted.end()) continue;
                const auto read = snapshot.shape.find(control.more);
                if (read == snapshot.shape.end()) { ++failed; continue; }
                const bool paired = control.less && std::ranges::find(snapshot.unpaired, control.more) == snapshot.unpaired.end();
                if (!paired && it->second < 0) { ++failed; continue; }
                ++applied;
                if (std::abs(it->second - read->second) <= 2) continue;
                const float strength = static_cast<float>(it->second) / 1000.f;
                if (!pedBodySet(ped, control.more, std::max(0.f, strength))) ++failed;
                if (paired && !pedBodySet(ped, control.less, std::max(0.f, -strength))) ++failed;
            }
            if (primary) {
                pending[BodyLock] = false;
                notes[BodyLock] = failed ? std::format("{} unavailable", failed) : applied ? "Applied" : "No edits";
            }
        }
    }
    for (auto group : {ClothingLock, FacialHairLock}) {
        if (!active(group)) continue;
        auto& change = group == ClothingLock ? actor.outfit : actor.barber;
        if (now < change.next) continue;
        Piece missing{};
        bool accessory = false;
        Key extra = 0;
        if (group == ClothingLock) {
            const auto& target = look.clothing;
            if (target.empty() || !snapshot.clothingReady) {
                if (primary) notes[group] = "Waiting for outfit";
                continue;
            }
            for (const auto& desired : target)
                if (std::ranges::find(snapshot.clothing, desired) == snapshot.clothing.end()) {
                    missing = desired.key;
                    accessory = catalog::accessorySlot(desired.category).has_value();
                    break;
                }
            for (const auto& worn : snapshot.clothing)
                if (std::ranges::none_of(target, [&](const WornGarment& item) { return item.key.item == worn.key.item; })) {
                    extra = worn.key.item;
                    break;
                }
        } else {
            if (who != Jason) continue;
            const auto& target = look.facialHair;
            if (!snapshot.facialHair[Beard] || !snapshot.facialHair[BeardColor]) {
                if (primary) notes[group] = "Waiting for facial hair";
                continue;
            }
            for (int j = 0; j < BarberParts; ++j) {
                if (!target[j]) continue;
                const auto& wanted = target[j]->pieces;
                const auto& worn = snapshot.facialHair[j]->pieces;
                for (const auto& piece : wanted)
                    if (std::ranges::find(worn, piece.item, &Piece::item) == worn.end()) {
                        missing = piece;
                        break;
                    }
                if (missing.item) break;
                for (const auto& piece : worn)
                    if (std::ranges::find(wanted, piece.item, &Piece::item) == wanted.end()) {
                        extra = piece.item;
                        break;
                    }
            }
        }
        const Key item = missing.item ? missing.item : extra;
        if (!item) {
            change = {};
            if (primary) {
                pending[group] = false;
                notes[group] = "Matched";
            }
            continue;
        }
        if (change.item != item) change = {.item = item};
        if (!look.hold[group] && change.tries >= 4) {
            pending[group] = false;
            notes[group] = "Piece unavailable";
            continue;
        }
        const auto tries = ++change.tries;
        change.next = now + (tries < 4 ? 275 : tries < 8 ? 1500 : 8000);
        if (primary) notes[group] = tries >= 4 ? "Retrying" : "Verifying";
        if (!missing.item) {
            pedWornRemove(ped, extra);
            return;
        }
        if (accessory) {
            if (!streamAccessory(ped, missing)) {
                if (primary) notes[group] = "Waiting for assets";
                return;
            }
            if (!active(group) || leadFor(ped) != who ||
                std::ranges::find(look.clothing, missing, &WornGarment::key) == look.clothing.end()) return;
        }
        equipPiece(ped, missing, snapshot);
        return;
    }
    bool matched[3] = {true, true, true};
    for (Part p : {Hair, Dye, ToneSlot, Head}) {
        const auto group = owner[p];
        if (!active(group)) continue;
        if (p == Hair && look.hold[HairLock] && !look.parts[Hair].item && !look.parts[Dye].item) {
            matched[HairLock] = false;
            continue;
        }
        const auto want = look.parts[p];
        const auto& worn = snapshot.worn[p];
        const bool equipped = !want.item || (worn.size() == 1 && worn.front() == want.item);
        if (p == Dye && !want.item && look.undyed && !worn.empty()) {
            if (!matched[HairLock]) continue;
            matched[group] = false;
            if (now < actor.retry[p]) continue;
            actor.retry[p] = now + 500;
            pedWornRemove(ped, worn.front());
            return;
        }
        if (p == ToneSlot && equipped && (look.shade || actor.shade)) {
            matched[group] = false;
            if (now < actor.skinAt) continue;
            actor.skinAt = now + 550;
            if (now >= actor.skinSince + 10000) {
                actor.skinSince = now;
                actor.builds = 0;
            }
            if (actor.builds >= 3) continue;
            const auto result = applyShade(ped, who, look.shade);
            if (result == ShadeResult::Done || result == ShadeResult::Matched) {
                if (result == ShadeResult::Done) {
                    if (actor.shade != look.shade)
                        logLine(std::format("[PengBoy] {} skin adjustment {:+}%", names[who], look.shade).c_str());
                    ++actor.builds;
                }
                actor.shade = look.shade;
                if (primary) {
                    pending[group] = false;
                    notes[group] = result == ShadeResult::Done ? "Applied" : "Matched";
                }
            } else {
                const bool retry = result == ShadeResult::Loading;
                actor.skinAt = now + (retry ? 1800 : 12000);
                if (primary) {
                    if (!retry) pending[group] = false;
                    const char* status = retry ? "Waiting for skin" : result == ShadeResult::Busy ? "Layers busy" : "Unavailable";
                    if (!retry && notes[group] != status)
                        logLine(std::format("[PengBoy] {} skin adjustment / {}", names[who], status).c_str());
                    notes[group] = status;
                }
            }
            continue;
        }
        if (p == Head && look.donor && (equipped || want.item != leadHeads[who])) {
            matched[group] = false;
            auto& face = state.faces[who];
            if (face.failed == look.donor || now < face.retry || now < actor.faceAt) continue;
            actor.faceAt = now + 660;
            maintainFace(ped, who, primary, pending[FaceLock]);
            return;
        }
        if (p == Head && !state.faces[who].targets.empty()) restoreFeatures(who);
        if (!want.item) continue;
        Model donor = 0;
        if (p == Head) {
            const auto face = std::ranges::find(catalog::faces, want.item, &Face::item);
            if (face != catalog::faces.end()) donor = face->model;
        } else if (p == Hair) {
            const auto style = std::ranges::find(catalog::styles, want.item, &Style::item);
            if (style != catalog::styles.end()) donor = style->model;
        }
        if (!donorReady(donor)) {
            matched[group] = false;
            if (primary) notes[group] = "Waiting for assets";
            continue;
        }
        if (std::ranges::find(worn, want.item) != worn.end()) {
            const auto duplicate = std::ranges::find_if(worn, [&](Key item) { return item && item != want.item; });
            if (duplicate != worn.end()) {
                matched[group] = false;
                if (now < actor.retry[p]) continue;
                const auto stale = *duplicate;
                actor.retry[p] = now + 400;
                const bool removed = pedWornRemove(ped, stale) != FALSE;
                if (primary && player == ped && lead == who) notes[group] = removed ? "Verifying" : "Extra piece";
                return;
            }
            actor.misses[p] = 0;
            actor.retry[p] = 0;
            continue;
        }
        matched[group] = false;
        if (actor.attempted[p] == want.item && now < actor.retry[p]) continue;
        if (p == Head && worn.empty()) continue;
        if (actor.attempted[p] != want.item) actor.misses[p] = 0;
        if (primary && actor.misses[p] >= 3 && !look.hold[group]) {
            pending[group] = false;
            notes[group] = "Not kept";
            tell(std::format("{} / The game did not keep {}. Try again in free roam.", names[who], slots[p]));
            return;
        }
        actor.attempted[p] = want.item;
        const int misses = ++actor.misses[p];
        actor.retry[p] = now + (misses < 4 ? 285 : misses < 8 ? 1250 : 8000);
        if (primary) notes[group] = "Loading";
        const auto bytes = std::bit_cast<std::array<uint8_t, 12>>(want);
        const bool accepted = pedWornEquip(ped, bytes.data()) != FALSE;
        if (leadFor(ped) != who || !active(group) || look.parts[p] != want) return;
        Observation check;
        const bool verified = accepted && readAppearance(ped, check, false) && std::ranges::find(check.worn[p], want.item) != check.worn[p].end();
        if (primary && player == ped && lead == who)
            notes[group] = misses >= 3 ? "Retrying" : verified ? "Verifying" : "Loading";
        if (misses == 1 || misses == 4 || misses == 8) {
            const auto msg = std::format("[PengBoy] {} {} {:08x} {} attempt {}", names[who], slots[p], want.item, verified ? "confirmed" : "pending", misses);
            logLine(msg.c_str());
        }
        return;
    }
    if (primary) {
        for (Lock part : {FaceLock, ToneLock, HairLock}) if (active(part) && matched[part]) {
            pending[part] = false;
            notes[part] = "Matched";
        }
    }
}
}
