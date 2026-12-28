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

void Runtime::saveLook(int who, size_t slot) {
    if (!ready || lead != who || saving || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS())
        return tell(std::format("Switch to {} in free roam to save this look.", names[who]));
    auto& live = appearance.live[who];
    if (!readAppearance(player, live, true) || live.shape.empty() ||
        std::ranges::any_of(appearance.original[who].shape, [&](const auto& part) { return !live.shape.contains(part.first); }))
        return tell("Wait for the body to load. Your slot is unchanged.");
    auto saved = profile.looks[who];
    for (int p = 0; p < Parts; ++p) {
        const auto group = owner[p];
        const bool selected = saved.hold[group] || appearance.requested[who][group];
        if (selected && (saved.parts[p].item || (p == Dye && saved.undyed))) continue;
        if (p == Head && live.parts[p].item == leadHeads[who] && !live.parts[p].fit) {
            saved.parts[p] = {leadHeads[who], 0x44e21c90, who == Jason ? 0xff0f0411U : 0xff0f0401U};
            continue;
        }
        if (p == ToneSlot && !live.parts[p].fit && saved.shade) continue;
        if (live.worn[p].size() > 1 || (live.parts[p].item && !live.parts[p].fit && !saved.parts[p].item))
            return tell(std::format("Wait for {} to finish loading. Your slot is unchanged.", slots[p]));
        if (live.parts[p].fit || !live.parts[p].item) saved.parts[p] = live.parts[p];
    }
    if (saved.donor && saved.parts[Head].item != leadHeads[who])
        return tell("Wait for the original head before saving face features. Your slot is unchanged.");
    if (!saved.parts[Head].item || !saved.parts[Hair].item)
        return tell("Wait for the face and hair to load. Your slot is unchanged.");
    saved.undyed = !saved.parts[Dye].item;
    if (!saved.hold[BodyLock] && !appearance.requested[who][BodyLock]) saved.shape = live.shape;
    else saved.shape.insert(live.shape.begin(), live.shape.end());
    if (who == Jason) for (int j = 0; j < BarberParts; ++j) {
        const auto& current = live.facialHair[j];
        if (!current) return tell("Wait for facial hair to load. Your slot is unchanged.");
        auto& selected = saved.facialHair[j];
        if (selected && (saved.hold[FacialHairLock] || appearance.requested[who][FacialHairLock] ||
            std::ranges::is_permutation(selected->pieces, current->pieces))) continue;
        selected = current;
    }
    if (!live.clothingReady || live.clothing.empty())
        return tell("Outfit incomplete. Wait for clothing to load. Your slot is unchanged.");
    saved.clothing = live.clothing;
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
        look.hold[group] = saved.hold[group];
        appearance.requested[who][group] = appearance.restoring[who][group] = false;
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

std::optional<int> Observation::presetValue(BodyPreset preset, const Control& control) const {
    if (control.type != preset.type) return {};
    const auto it = shape.find(control.more);
    if (it == shape.end()) return {};
    const bool paired = control.less && std::ranges::find(unpaired, control.more) == unpaired.end();
    const int low = !paired || (control.type == Muscle && it->second >= 0) ? 0 : -3000;
    const int offset = static_cast<int>(std::round(preset.amount * control.share / 100.));
    return std::clamp(it->second + offset, low, 3000);
}

void Runtime::bodyPreset(int who, BodyPreset preset) {
    const auto& base = appearance.original[who];
    auto& shape = profile.looks[who].shape;
    int count = 0;
    for (const auto& control : catalog::controls) {
        const auto value = base.presetValue(preset, control);
        if (!value) continue;
        shape[control.more] = *value;
        ++count;
    }
    if (!count) return tell(std::format("Switch to {} and wait for body controls to load.", names[who]));
    dirty = true;
    applyLook(who, BodyLock);
    tell(std::format("{} / {} / {} controls selected.", names[who], preset.name, count));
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
        if (std::ranges::binary_search(catalog::clothingCategories, item.category) &&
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
    auto& held = profile.looks[who].hold[ClothingLock];
    if (held) {
        held = false;
        dirty = true;
    }
    appearance.requested[who][ClothingLock] = appearance.restoring[who][ClothingLock] = false;
    appearance.feedback[who][ClothingLock] = "Released";
    const bool remaining = std::ranges::any_of(live.clothing, [&](const WornGarment& worn) {
        return std::ranges::find(layers, worn.category) != layers.end();
    });
    tell(remaining ? "The game kept some clothing. Ownership unchanged." : "Outfit taken off. Ownership unchanged.");
}

void Runtime::capture(int who, Lock group) {
    if (who != lead || !ready || saving) return tell(std::format("Switch to {} in free roam first.", names[who]));
    auto& live = appearance.live[who];
    if (!readAppearance(player, live, group == BodyLock)) return tell("Give the character time to load.");
    auto& look = profile.looks[who];
    if (group == ToneLock && look.shade) return tell("Your tone adjustment is already saved.");
    if (group == ClothingLock) {
        if (!live.clothingReady || live.clothing.empty()) return tell("Wait for a complete outfit before saving.");
        look.clothing = live.clothing;
        appearance.requested[who][group] = appearance.restoring[who][group] = false;
    } else if (group == FacialHairLock) {
        if (who != Jason || !live.facialHair[Beard] || !live.facialHair[BeardColor]) return tell("Wait for Jason's facial hair to load.");
        look.facialHair = live.facialHair;
        appearance.requested[who][group] = appearance.restoring[who][group] = false;
    } else if (group == BodyLock) {
        if (live.shape.empty()) return tell("No body controls were returned.");
        look.shape = live.shape;
    } else {
        if (group == FaceLock && look.donor) return tell("Your selected face features are already saved.");
        const int first = static_cast<int>(group);
        if (!live.parts[first].fit) return tell("This piece has no reusable key. Choose one from the list.");

        for (int p = 0; p < Parts; ++p)
            if (owner[p] == group) look.parts[p] = live.parts[p].fit ? live.parts[p] : Piece{};
        if (group == HairLock) look.undyed = live.worn[Dye].empty();
    }
    dirty = true;
    appearance.feedback[who][group] = "Saved";
    tell(std::format("{} / {} saved. Use the lock to keep it.", names[who], locks[group]));
}

void Runtime::applyLook(int who, Lock group, bool restore) {
    auto& look = profile.looks[who];
    auto& face = appearance.faces[who];
    if (group == FaceLock) {
        face.failed = 0;
        face.retry = 0;
        face.retries = 0;
        if (restore && look.donor) {
            look.hold[group] = false;
            appearance.requested[who][group] = appearance.restoring[who][group] = false;
            dirty = true;
            restoreFeatures(who);
            return;
        }
    }
    if (group == ToneLock && restore && look.shade) {
        look.hold[group] = false;
        dirty = true;
        appearance.requested[who][group] = appearance.restoring[who][group] = false;
        restoreTone(who);
        return;
    }
    const auto& original = appearance.original[who];
    const auto& parts = restore ? original.parts : look.parts;
    const auto& body = restore ? original.shape : look.shape;
    const auto& clothes = restore ? original.clothing : look.clothing;
    const auto& beard = restore ? original.facialHair : look.facialHair;
    const bool available = group == ClothingLock ? !clothes.empty() :
        group == BodyLock ? !body.empty() :
        group == FacialHairLock ? who == Jason && (beard[Beard] || beard[BeardColor]) :
        group == HairLock ? parts[Hair].item || parts[Dye].item :
        group == ToneLock ? parts[ToneSlot].item || look.shade :
        parts[Head].item || (!restore && look.donor);
    if (!available)
        return tell(restore ? "The original has not loaded yet." : "Save or choose a look first.");
    if (restore) {
        look.hold[group] = false;
        dirty = true;
    }
    appearance.requested[who][group] = true;
    appearance.restoring[who][group] = restore;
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
    profile.looks[Jason].facialHair[part] = std::move(selection);
    dirty = true;
    applyLook(Jason, FacialHairLock);
}

void Runtime::setPart(int who, Part part, Key id) {
    const auto group = owner[part];
    auto& look = profile.looks[who];
    if (part == Head) look.donor = 0;
    if (part == Dye) look.undyed = false;
    if (part == ToneSlot && look.shade) {
        restoreTone(who);
        look.shade = 0;
    }
    auto& current = look.parts[part];
    current = {id, 0x44e21c90, who == Jason ? 0xff0f0411U : 0xff0f0401U};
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
    auto& reverting = state.restoring[who];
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
        if (shape) live.shape = snapshot.shape;
    }
    if (shape) {
        actor.bodyAt = now + 365;
        if (active(BodyLock) && !snapshot.shape.empty()) {
            const auto& wanted = primary && reverting[BodyLock] ? base.shape : look.shape;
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
                pending[BodyLock] = reverting[BodyLock] = false;
                notes[BodyLock] = failed ? std::format("{} unavailable", failed) : applied ? "Applied" : "No edits";
            }
        }
    }
    for (auto group : {ClothingLock, FacialHairLock}) {
        if (!active(group)) continue;
        auto& change = group == ClothingLock ? actor.outfit : actor.barber;
        if (now < change.next) continue;
        const bool restoring = primary && reverting[group];
        Piece missing{};
        Key extra = 0;
        if (group == ClothingLock) {
            const auto& target = restoring ? base.clothing : look.clothing;
            if (target.empty() || !snapshot.clothingReady) {
                if (primary) notes[group] = "Waiting for outfit";
                continue;
            }
            for (const auto& desired : target)
                if (std::ranges::find(snapshot.clothing, desired) == snapshot.clothing.end()) {
                    missing = desired.key;
                    break;
                }
            for (const auto& worn : snapshot.clothing)
                if (std::ranges::none_of(target, [&](const WornGarment& item) { return item.key.item == worn.key.item; })) {
                    extra = worn.key.item;
                    break;
                }
        } else {
            if (who != Jason) continue;
            const auto& target = restoring ? base.facialHair : look.facialHair;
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
                pending[group] = reverting[group] = false;
                notes[group] = "Matched";
            }
            continue;
        }
        if (change.item != item) change = {.item = item};
        if (!look.hold[group] && change.tries >= 4) {
            pending[group] = reverting[group] = false;
            notes[group] = "Piece unavailable";
            continue;
        }
        const auto tries = ++change.tries;
        change.next = now + (tries < 4 ? 275 : tries < 8 ? 1500 : 8000);
        if (primary) notes[group] = tries >= 4 ? "Retrying" : "Verifying";
        if (missing.item) {
            const auto bytes = std::bit_cast<std::array<uint8_t, 12>>(missing);
            pedWornEquip(ped, bytes.data());
        } else pedWornRemove(ped, extra);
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
        const auto want = primary && reverting[group] ? base.parts[p] : look.parts[p];
        const auto& worn = snapshot.worn[p];
        const bool equipped = !want.item || (worn.size() == 1 && worn.front() == want.item);
        if (p == Dye && !want.item && (reverting[HairLock] || look.undyed) && !worn.empty()) {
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
                    pending[group] = reverting[group] = false;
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
        if (donor) {
            auto [entry, inserted] = state.donors.try_emplace(donor);
            auto& request = entry->second;
            if (inserted) request.requested = now;
            request.lastUse = now;
            if (!request.loaded && now < request.requested + 6000) {
                matched[group] = false;
                if (primary) notes[group] = "Waiting for assets";
                continue;
            }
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
        actor.attempted[p] = want.item;
        const int misses = ++actor.misses[p];
        actor.retry[p] = now + (misses < 4 ? 285 : misses < 8 ? 1250 : 8000);
        if (primary) notes[group] = "Loading";
        const auto bytes = std::bit_cast<std::array<uint8_t, 12>>(want);
        const bool accepted = pedWornEquip(ped, bytes.data()) != FALSE;
        if (leadFor(ped) != who || !active(group) || (primary && reverting[group] ? base.parts[p] : look.parts[p]) != want) return;
        Observation check;
        const bool verified = accepted && readAppearance(ped, check, false) && std::ranges::find(check.worn[p], want.item) != check.worn[p].end();
        if (primary && player == ped && lead == who) {
            notes[group] = verified ? "Applied" : misses >= 3 ? "Retry later" : "Retrying";
            if (!verified && misses >= 3 && !look.hold[group]) {
                pending[group] = reverting[group] = false;
                tell(std::format("{} / {} was declined. Previous look kept.", names[who], slots[p]));
            }
        }
        if (misses == 1 || misses == 4 || misses == 8) {
            const auto msg = std::format("[PengBoy] {} {} {:08x} {} attempt {}", names[who], slots[p], want.item, verified ? "confirmed" : "pending", misses);
            logLine(msg.c_str());
        }
        return;
    }
    if (primary) {
        for (Lock part : {FaceLock, ToneLock, HairLock}) if (active(part) && matched[part]) {
            pending[part] = reverting[part] = false;
            notes[part] = "Matched";
        }
    }
}
}
