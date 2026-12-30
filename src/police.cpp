#include "game.hpp"

#include <algorithm>
#include <format>

namespace victory {
namespace {
struct Table {
    uint32_t count, padding;
    uintptr_t groups;
};

struct Group {
    uint8_t controls[16];
    struct {
        uint32_t key, padding;
        uintptr_t value;
    } slots[16];
};
static_assert(sizeof(Group) == 0x110);

struct RecordList {
    uint32_t padding, count;
    uintptr_t entries;
};

constexpr Key tiers[] = {0xdce6e966, 0xb846a9f9, 0x79899614, 0x622eeb4e, 0x5d81effb, 0x9326a70c};
constexpr Key law = joaat("law");

struct CrimeReport {
    Ped actor;
    int incident;
    bool pursuit, witnesses, recorded;

    CrimeReport(Ped ped, int stars) : actor(ped) {
        incident = _UNNAMED::_0xC6083B9EAAA46238(actor, 0, FALSE);
        pursuit = stars > 0 || incident >= 0 || LAW::GET_WANTED_SCORE(actor) > 0 || LAW::IS_LAW_INCIDENT_ACTIVE(actor, 0, FALSE);
        witnesses = LAW::ARE_WITNESSES_ACTIVE(actor);
        recorded = ENTITY::_0x723168B594433AC4(actor, law, FALSE);
    }

    void clear(bool initial) const {
        if (!initial && !pursuit && !witnesses && !recorded) return;
        if (witnesses) {
            const int set = ITEMSET::CREATE_ITEMSET(TRUE);
            if (ITEMSET::IS_ITEMSET_VALID(set)) {
                _UNNAMED::_0x920EFDFEADD08B9C(actor, set);
                const int count = ITEMSET::GET_ITEMSET_SIZE(set);
                for (int i = 0; i < count; ++i) {
                    const auto item = ITEMSET::GET_INDEXED_ITEM_IN_ITEMSET(i, set);
                    const auto witness = MISC::_GET_ENTITY_FROM_ITEM(item);
                    if (witness.valid() && witness != actor && ENTITY::DOES_ENTITY_EXIST(witness) && ENTITY::IS_ENTITY_A_PED(witness))
                        _UNNAMED::_0x308436E3C5EA8917(witness, actor);
                }
                ITEMSET::DESTROY_ITEMSET(set);
            }
        }
        if (incident >= 0 && MISC::IS_INCIDENT_VALID(incident, FALSE)) {
            PLAYER::_0x8A31B74018B9ED44(incident, TRUE);
            MISC::DELETE_INCIDENT(incident);
        }
        if (pursuit) PLAYER::CLEAR_PLAYER_WANTED_LEVEL(actor);
        _UNNAMED::_0x26C0FED09E467C98(actor);
        for (BOOL reported : {TRUE, FALSE}) MISC::_0xDE5E897C76041647(actor, reported);
        _UNNAMED::_0xA69A47FF7FACE4E7(actor, law, FALSE, TRUE);
        _UNNAMED::_0x765EEACC6CBCDD50(actor, law, actor);
        _UNNAMED::_0xD2E370F78B14A944(actor, law, actor);
        _UNNAMED::_0x0E31A388B1913533(actor, law);
        _UNNAMED::_0x0E31A388B1913533(actor, 0);
        if (initial || witnesses) _UNNAMED::_0x18C604751D80CE34(actor, law, TRUE);
    }
};
}

void PoliceHeat::locate() {
    int matches = 0;
    resolve = reinterpret_cast<Resolve>(patternFind("56 48 83 EC 20 E8 ? ? ? ? 48 85 C0 74 1E 48 89 C6 48 8B 00 BA 59 16 82 94 48 89 F1 FF 50 08 84 C0 74 09 48 89 F0", &matches));
    if (matches != 1) resolve = nullptr;
    component = reinterpret_cast<Component>(patternFind("B8 11 05 00 00 48 8D 15 ? ? ? ? C4 E2 78 F7 C1 4C 69 C0 38 02 00 00 41 8B 44 10 14 85 C0 74 2E 4C 01 C2 44 0F B6 42 6D 41 81 F8 FF 00 00 00", &matches));
    if (matches != 1) component = nullptr;
    dismiss = reinterpret_cast<Dismiss>(patternFind("48 83 EC 38 41 8B 81 D0 00 00 00 41 C7 81 D0 00 00 00 00 00 00 00 C6 44 24 28 00 89 44 24 20 E8 ? ? ? ? 90 48 83 C4 38 C3", &matches));
    if (matches != 1) dismiss = nullptr;
}

std::optional<bool> PoliceHeat::partnerRecords(Ped player, Ped partner, bool clear) const {
    if (!resolve || !component || !dismiss) return {};
    alignas(16) const Ped refs[] = {partner, player};
    __try {
        uintptr_t objects[2]{};
        uint32_t ids[2]{};
        for (int i = 0; i < 2; ++i) {
            objects[i] = resolve(&refs[i]);
            if (!objects[i] || !memRead(reinterpret_cast<void*>(objects[i] + 0x9c), &ids[i], sizeof(Key)) || !ids[i]) return {};
        }
        if ((ids[0] & 0x1ffff) == (ids[1] & 0x1ffff)) return {};
        bool present = false, readable = false;
        uintptr_t previous = 0;
        for (int i = 0; i < 2; ++i) {
            const auto heat = component(ids[i]);
            if (!heat || previous == heat) continue;
            previous = heat;
            Table owners{};
            if (!memRead(reinterpret_cast<void*>(heat + 0x58), &owners, sizeof owners) || owners.count > 32) return {};
            readable = true;
            for (uint32_t g = 0; g < owners.count; ++g) {
                Group outer{};
                if (!memRead(reinterpret_cast<void*>(owners.groups + g * sizeof(Group)), &outer, sizeof outer)) return {};
                for (int owner = 0; owner < 16; ++owner) {
                    const auto& slot = outer.slots[owner];
                    if (outer.controls[owner] == 0x80 || (slot.key & 0x1ffff) != (ids[0] & 0x1ffff)) continue;
                    Table incidents{};
                    if (!memRead(reinterpret_cast<void*>(slot.value), &incidents, sizeof incidents) || incidents.count > 32) return {};
                    for (uint32_t h = 0; h < incidents.count; ++h) {
                        Group inner{};
                        if (!memRead(reinterpret_cast<void*>(incidents.groups + h * sizeof(Group)), &inner, sizeof inner)) return {};
                        for (int r = 0; r < 16; ++r) {
                            if (inner.controls[r] == 0x80) continue;
                            const auto& incident = inner.slots[r];
                            RecordList list{};
                            if (!memRead(reinterpret_cast<void*>(incident.value), &list, sizeof list) || list.count > 8) return {};
                            uintptr_t records[8]{};
                            if (list.count && !memRead(reinterpret_cast<void*>(list.entries), records, list.count * sizeof(uintptr_t))) return {};
                            for (uint32_t j = 0; j < list.count; ++j) {
                                const auto rec = records[j];
                                uint32_t active = 0, status[2]{};
                                if (!rec || !memRead(reinterpret_cast<void*>(rec + 4), &active, sizeof active) || active != 1 ||
                                    !memRead(reinterpret_cast<void*>(rec + 0xd0), status, sizeof status) || status[1] != 0x6b1418b5 ||
                                    std::ranges::find(tiers, status[0]) == std::end(tiers)) continue;
                                if (!clear) return true;
                                present = true;
                                dismiss(objects[i], objects[0], incident.key, rec);
                            }
                        }
                    }
                }
            }
        }
        if (!readable) return {};
        return present;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {};
    }
}

void Runtime::releaseWanted() {
    if (police.chase >= 0) PLAYER::_0xA60F156AFF14261A(police.chase, TRUE);
    if (police.suppressed && player.valid() && ENTITY::DOES_ENTITY_EXIST(player))
        PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(player, FALSE);
    if (police.cap >= 0 && PLAYER::GET_MAX_WANTED_LEVEL() == police.cap)
        PLAYER::SET_MAX_WANTED_LEVEL(police.limit);
    police.cap = police.chase = -1;
    police.suppressed = false;
    police.releaseAt = 0;
}

void Runtime::updatePolice(PoliceAction action, int step) {
    const bool clear = action == PoliceAction::Clear;
    const bool observe = action == PoliceAction::Observe;
    if (!roaming) return tell("Wait for free roam and for saving to finish.");
    if (observe && now < police.checkAt) return;
    if (clear && police.finishAt) return;
    if (!observe) {
        releaseWanted();
        police.finishAt = 0;
        if (action == PoliceAction::Lock || (clear && profile.wantedLock)) {
            profile.wantedLock = clear ? WantedOff : (profile.wantedLock + (step < 0 ? 2 : 1)) % 3;
            dirty = true;
            if (!profile.wantedLock && !clear) return tell("Wanted level released.");
        }
    }
    const bool paused = profile.wantedLock == Soft && storyPhase() != StoryPhase::FreeRoam;
    if (paused) {
        releaseWanted();
        if (!observe) tell("Soft lock paused. It will resume in free roam.");
    }
    police.level = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
    if (observe && !profile.wantedLock && police.cap == 6 && police.level < 6) releaseWanted();
    if (!clear && !paused && (!observe || profile.wantedLock)) {
        const int level = profile.wanted;
        const int limit = PLAYER::GET_MAX_WANTED_LEVEL();
        const bool disabled = !police.suppressed && _UNNAMED::_0x607BEC74A4846816(player);
        if (disabled || (!limit && police.cap != 0) || (limit < level && limit != police.cap && limit < 5)) {
            if (!observe) tell("The story currently limits the wanted level.");
        } else {
            if (profile.wantedLock || (level == 6 && limit != 6)) {
                if (police.cap < 0) police.limit = limit;
                if (limit != level) {
                    PLAYER::SET_MAX_WANTED_LEVEL(level);
                    if (level == 6) PLAYER::_SET_MAX_WANTED_LEVEL_2(20000);
                }
                police.cap = level;
                if (!level && !police.suppressed) {
                    PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(player, TRUE);
                    police.suppressed = true;
                }
            }
            if (police.level != level || (!level && !observe)) {
                PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
                if (level > 0) PLAYER::VI_RAISE_PLAYER_WANTED_LEVEL(player, level);
                police.level = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
            }
            if (profile.wantedLock && level > 0) {
                const int chase = _UNNAMED::_0xC6083B9EAAA46238(player, 0, FALSE);
                if (police.chase != chase && police.chase >= 0) PLAYER::_0xA60F156AFF14261A(police.chase, TRUE);
                police.chase = chase;
                if (chase >= 0) PLAYER::_0xA60F156AFF14261A(chase, FALSE);
            }
            if (!observe) tell(std::format("Wanted level {} / 6{}", police.level, profile.wantedLock ? " (lock on)" : ""));
        }
    }
    const bool clearing = clear || (police.finishAt && now < police.finishAt);
    const CrimeReport active(player, police.level);
    police.pursuit = active.pursuit;
    police.reports = active.witnesses || active.recorded;
    police.records = false;
    bool readable = true;
    std::optional<CrimeReport> companion;
    if (partner.valid() && leadFor(partner) == 1 - lead) {
        companion.emplace(partner, PLAYER::GET_PLAYER_WANTED_LEVEL(partner));
        police.pursuit |= companion->pursuit;
        police.reports |= companion->witnesses || companion->recorded;
        const auto other = heat.partnerRecords(player, partner, clearing);
        police.records = other.value_or(false);
        readable = other.has_value();
    }
    constexpr const char* records[] = {
        "police.known_look.appearance", "police.known_look.clothing", "police.known_look.vehicle", "police.heat_tier"
    };
    for (auto field : records) {
        double value = 0;
        if (!gameFieldGet({}, field, &value)) {
            readable = false;
            continue;
        }
        if (value <= 0) continue;
        police.records = true;
        if (clearing && !gameFieldSet({}, field, 0)) readable = false;
    }
    const bool activity = police.pursuit || police.records || police.reports;
    if (clear && activity) {
        AUDIO::CANCEL_ALL_POLICE_REPORTS();
        if (police.pursuit && !_UNNAMED::_0x607BEC74A4846816(player)) {
            police.limit = PLAYER::GET_MAX_WANTED_LEVEL();
            if (police.limit > 0 && police.limit <= 6) {
                PLAYER::SET_MAX_WANTED_LEVEL(0);
                PLAYER::_SET_DISABLE_PLAYER_WANTED_LEVEL(player, TRUE);
                police.cap = 0;
                police.suppressed = true;
                police.releaseAt = now + 1000;
            }
        }
        police.finishAt = now + 2500;
        tell("Clearing pursuits, witness reports and police records.");
    } else if (clear) tell(readable ? "Crime records reset. No active search or heat." : "Some police records are unavailable.");
    if (clearing) {
        active.clear(clear);
        if (companion) companion->clear(clear);
        if (active.pursuit) police.level = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
    } else if (active.pursuit && !paused && profile.wantedLock && !profile.wanted) {
        PLAYER::CLEAR_PLAYER_WANTED_LEVEL(player);
        police.level = PLAYER::GET_PLAYER_WANTED_LEVEL(player);
    }
    if (police.finishAt && now >= police.finishAt) {
        police.finishAt = 0;
        if (activity) tell("Police activity is still present. Try again after the scene.");
        else if (!readable) tell("Pursuit ended. Some heat records could not be verified.");
        else logLine("[PengBoy] F4 / no active pursuit, witnesses, police reports or known looks");
    }
    police.checkAt = now + (police.finishAt ? 125 : 250);
}
}
