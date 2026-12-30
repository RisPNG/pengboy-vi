#include "game.hpp"

#include <algorithm>
#include <cstring>
#include <format>

namespace victory {
namespace {
constexpr Key scopes[] = {0x25350e5c, 0xb3634b85};
constexpr Key levelStats[] = {0xba36579a, 0x151fa137, 0xe391e9e5};
constexpr uintptr_t characterMapType = 0xabc4750;

struct CharacterMap {
    uintptr_t type;
    uint32_t count, capacity;
    uintptr_t stride, flags, descriptor;
};
struct Entry {
    uint64_t bucket, character;
    uintptr_t owner;
};
struct Character {
    uint8_t prefix[12];
    Key key, index, scope;
    uint8_t data[56];
    uintptr_t physique;
    uint32_t paused, flags;
    int clock;
    uint8_t timers[20];
    int sleep, meal;
};
struct FitnessEvent {
    int time, kind;
    bool operator==(const FitnessEvent&) const = default;
};
struct EventList {
    uintptr_t type, array;
    uint32_t count;
    bool operator==(const EventList&) const = default;
};
struct EventArray {
    uintptr_t type;
    uint32_t capacity, flags, stride;
    uint8_t data[20];
};
struct Exercise {
    int level, points, workouts;
};
struct Physique {
    Key character;
    int body, weight, weightPoints;
    float weightChange;
    Exercise strength, cardio;
    int focus, focusPoints;
};
static_assert(sizeof(CharacterMap) == 40 && sizeof(Entry) == 24 && offsetof(Character, physique) == 0x50);
static_assert(offsetof(Character, paused) == 0x58 && offsetof(Character, clock) == 0x60 && offsetof(Character, sleep) == 0x78 && offsetof(Character, meal) == 0x7c);
static_assert(sizeof(FitnessEvent) == 8 && sizeof(EventArray) == 0x28 && offsetof(EventArray, stride) == 0x10 && offsetof(EventList, count) == 0x10);
static_assert(offsetof(Physique, strength) == 0x14 && offsetof(Physique, cardio) == 0x20 && offsetof(Physique, focus) == 0x2c && sizeof(Physique) == 0x34);

bool currentArena(Training& state, bool locate) {
    const auto image = gameImage({});
    uintptr_t base = 0, size = 0;
    if (!image || !memRead(reinterpret_cast<void*>(image + 0xabce178), &base, sizeof base) ||
        !memRead(reinterpret_cast<void*>(image + 0xabce1b0), &size, sizeof size) ||
        !base || size < 4096 || size > 64 * 1024 * 1024 || base > UINTPTR_MAX - size) return false;
    if (state.base == base && state.image == image && state.size == size) return true;
    if (!locate) return false;
    for (auto cursor = base; cursor < base + size;) {
        MEMORY_BASIC_INFORMATION region{};
        if (!VirtualQuery(reinterpret_cast<void*>(cursor), &region, sizeof region) || region.State != MEM_COMMIT ||
            (region.Type != MEM_PRIVATE && region.Type != MEM_MAPPED) ||
            (region.Protect != PAGE_READWRITE && region.Protect != PAGE_WRITECOPY)) return false;
        cursor = reinterpret_cast<uintptr_t>(region.BaseAddress) + region.RegionSize;
    }
    state = {};
    state.image = image;
    state.base = base;
    state.size = size;
    return true;
}

bool readMap(const Training& state, uintptr_t address, CharacterMap& map) {
    if (address < state.base || address > state.base + state.size - sizeof map ||
        !memRead(reinterpret_cast<void*>(address), &map, sizeof map)) return false;
    return map.type == state.image + characterMapType && map.stride == sizeof(Entry) && map.count &&
        map.count <= map.capacity && map.capacity <= 256 &&
        state.base + state.size - address >= sizeof map + map.capacity * sizeof(Entry);
}

uintptr_t readPhysique(const Training& state, Training::Binding binding, Physique& record, Character* character = nullptr) {
    CharacterMap map{};
    Entry entry{};
    Character owner{};
    const int who = state.who;
    if (!readMap(state, binding.map, map) || binding.slot >= map.capacity ||
        !memRead(reinterpret_cast<void*>(binding.map + sizeof map + binding.slot * sizeof entry), &entry, sizeof entry) ||
        entry.character != characters[who] || entry.owner < state.base || entry.owner > state.base + state.size - sizeof owner ||
        !memRead(reinterpret_cast<void*>(entry.owner), &owner, sizeof owner) || owner.key != characters[who] ||
        owner.index != static_cast<Key>(who) || owner.scope != scopes[who] ||
        owner.physique < state.base || owner.physique > state.base + state.size - sizeof(uintptr_t) - sizeof record) return 0;
    const auto address = owner.physique + sizeof(uintptr_t);
    if (!memRead(reinterpret_cast<void*>(address), &record, sizeof record) || record.character != characters[who] ||
        record.weight < 0 || record.weight > 3 || record.body < 0 || record.body > (who == Lucia ? 16 : 15) ||
        record.strength.level < 0 || record.strength.level > (who == Lucia ? 4 : 3) || record.strength.points < 0 ||
        record.strength.workouts < 0 || record.strength.workouts > 3 ||
        record.cardio.level < 0 || record.cardio.level > 3 || record.cardio.points < 0 ||
        record.cardio.workouts < 0 || record.cardio.workouts > 3 ||
        record.focus < 0 || record.focus > 3 || record.focusPoints < 0) return 0;
    if (character) *character = owner;
    return address;
}
}

void Training::refresh(int character, uint64_t now, const Toggles& assists) {
    if (character != who) *this = {};
    if (now < next) return;
    Physique record{};
    if (!currentArena(*this, true)) {
        *this = {};
        who = character;
        next = now + 3000;
        return;
    }
    who = character;
    Character owner{};
    if (source.map && readPhysique(*this, source, record, &owner) != found) {
        source = {};
        found = 0;
    }
    if (!source.map) {
        static uintptr_t chunk[65536 / sizeof(uintptr_t)];
        for (int batch = 0; batch < 16 && cursor < size; ++batch) {
            const auto bytes = std::min(sizeof chunk, size - cursor);
            const auto start = base + cursor;
            if (!memRead(reinterpret_cast<void*>(start), chunk, bytes)) {
                *this = {};
                who = character;
                next = now + 3000;
                return;
            }
            for (size_t i = 0; i < bytes / sizeof(uintptr_t); ++i) {
                if (chunk[i] != image + characterMapType) continue;
                const auto address = start + i * sizeof(uintptr_t);
                CharacterMap map{};
                Entry entries[256];
                if (!readMap(*this, address, map) || !memRead(reinterpret_cast<void*>(address + sizeof map), entries, map.capacity * sizeof(Entry))) continue;
                for (uint32_t slot = 0; slot < map.capacity; ++slot) {
                    if (entries[slot].character != characters[who]) continue;
                    const Binding key{address, slot};
                    if (const auto location = readPhysique(*this, key, record)) {
                        if (found && found != location) ambiguous = true;
                        found = location;
                        candidate = key;
                    }
                }
            }
            cursor += bytes;
        }
        if (cursor < size) return;
        if (!found || ambiguous || readPhysique(*this, candidate, record, &owner) != found) {
            *this = {};
            who = character;
            next = now + 3000;
            return;
        }
        source = candidate;
        candidate = {};
        cursor = 0;
        level = {};
    }
    const std::array values{record.strength.level + 1, record.cardio.level + 1, record.focus + 1};
    for (int i = 0; i < All; ++i)
        if (level[i] != values[i]) target[i] = values[i];
    level = values;
    next = now + 250;
    if ((!assists.fedAndRested && !assists.preventSkillDecay) || owner.paused || owner.clock <= 0) return;

    uintptr_t pointer = 0;
    EventList list{};
    EventArray array{};
    FitnessEvent events[64];
    if (owner.physique > base + size - 0x70 - sizeof pointer ||
        !memRead(reinterpret_cast<void*>(owner.physique + 0x70), &pointer, sizeof pointer) ||
        pointer < base || pointer > base + size - sizeof list ||
        !memRead(reinterpret_cast<void*>(pointer), &list, sizeof list) || !list.type || !list.count ||
        list.array < base || list.array > base + size - sizeof array ||
        !memRead(reinterpret_cast<void*>(list.array), &array, sizeof array) || !array.type ||
        array.stride != sizeof(FitnessEvent) || list.count > array.capacity || array.capacity > std::size(events) ||
        base + size - list.array < sizeof array + array.capacity * sizeof(FitnessEvent)) return;
    const auto first = list.array + sizeof array;
    if (!memRead(reinterpret_cast<void*>(first), events, list.count * sizeof(FitnessEvent))) return;

    constexpr int hour = 3600;
    enum { CardioExpiry = 0, StrengthExpiry = 1, LastSleep = 8, LastMeal = 9 };
    for (uint32_t i = 0; i < list.count; ++i) {
        const auto [time, kind] = events[i];
        if (time <= 0) continue;
        const auto remaining = int64_t(time) - owner.clock;
        int replacement;
        if (kind == LastSleep || kind == LastMeal) {
            if (!assists.fedAndRested || remaining > -12 * hour || time != (kind == LastSleep ? owner.sleep : owner.meal)) continue;
            replacement = owner.clock;
        } else if (kind == CardioExpiry || kind == StrengthExpiry) {
            if (!assists.preventSkillDecay || remaining > 36 * hour || owner.clock > INT_MAX - 48 * hour) continue;
            replacement = owner.clock + 48 * hour;
        } else continue;
        if (std::count_if(events, events + list.count, [kind](const FitnessEvent& entry) { return entry.kind == kind; }) != 1) continue;

        Character live{};
        uintptr_t current = 0;
        EventList check{};
        FitnessEvent event{};
        const auto slot = first + i * sizeof(FitnessEvent);
        if (!currentArena(*this, false) || readPhysique(*this, source, record, &live) != found ||
            live.paused || live.clock != owner.clock || live.sleep != owner.sleep || live.meal != owner.meal ||
            !memRead(reinterpret_cast<void*>(live.physique + 0x70), &current, sizeof current) || current != pointer ||
            !memRead(reinterpret_cast<void*>(current), &check, sizeof check) || check != list ||
            !memRead(reinterpret_cast<void*>(slot), &event, sizeof event) || event != events[i] ||
            !memWrite(reinterpret_cast<void*>(slot), &replacement, sizeof replacement)) return;
    }
}

void Runtime::setSkill(int who, Training::Skill skill, int step) {
    if (!roaming || saving || loadingSave) return tell("Wait for free roam and for saving to finish.");
    auto& state = training[who];
    if (state.who != who || !state.source.map) return tell("Wait for this character's skills to load.");
    if (step && skill != Training::All) {
        auto& target = state.target[skill];
        target = std::clamp(target + step, 1, Training::regularMax + (who == Lucia && skill == Training::Strength));
        return;
    }
    Physique current{};
    if (!currentArena(state, false) || readPhysique(state, state.source, current) != state.found ||
        state.level != std::array{current.strength.level + 1, current.cardio.level + 1, current.focus + 1}) {
        state = {};
        return tell("Skills changed. Check the current levels before applying.");
    }
    const auto before = state.level;
    auto levels = before;
    if (skill == Training::All) {
        for (auto& value : levels) value = std::max(value, Training::regularMax);
    } else levels[skill] = state.target[skill];
    if (levels == before) return tell(skill == Training::All ? "All regular skills are already maxed." : "Choose another level with the arrows.");

    const int id = _UNNAMED::VI_GET_CHARACTER_ID_FROM_RECORD_HASH(static_cast<int>(characters[who]));
    if (id < 0) return tell("Character attributes unavailable.");
    Physique desired = current;
    struct Rank { int index, value; };
    std::vector<Rank> ranks;
    for (const auto i : {Training::Strength, Training::Cardio}) {
        if (levels[i] == before[i]) continue;
        const int delta = std::min(levels[i], Training::regularMax) - std::min(before[i], Training::regularMax);
        if (delta) {
            const auto [meter, limit] = i == Training::Strength ? std::pair{0, 30} : std::pair{1, 31};
            const int maximum = _UNNAMED::VI_GET_CHARACTER_ATTRIBUTE_BASE_RANK(id, limit);
            const int active = _UNNAMED::VI_GET_CHARACTER_ATTRIBUTE_BASE_RANK(id, meter);
            if (maximum < 1 || maximum > 1000 || active < 0 || active > 1000)
                return tell("Fitness rewards unavailable. No levels changed.");
            const int next = std::clamp(maximum + delta * 10, 1, 1000);
            ranks.push_back({limit, next});
            ranks.push_back({meter, std::clamp(active + next - maximum, 1, 1000)});
        }
        if (i == Training::Strength) {
            const int muscle = _UNNAMED::VI_GET_CHARACTER_ATTRIBUTE_BASE_RANK(id, 29);
            if (muscle < 0 || muscle > 100) return tell("Muscle rank unavailable. No levels changed.");
            constexpr int builds[Leads][5] = {{40, 60, 80, 100}, {40, 60, 80, 90, 100}};
            ranks.push_back({29, builds[who][levels[i] - 1]});
            desired.strength = {levels[i] - 1, 0, 0};
            desired.body = std::min(16, desired.strength.level * 4 + current.weight);
        } else desired.cardio = {levels[i] - 1, 0, 0};
    }
    if (levels[Training::Focus] != before[Training::Focus]) {
        desired.focus = levels[Training::Focus] - 1;
        desired.focusPoints = 0;
    }

    struct Field { size_t offset, bytes; };
    constexpr Field fields[] = {
        {offsetof(Physique, body), sizeof(int)}, {offsetof(Physique, strength), sizeof(Exercise)},
        {offsetof(Physique, cardio), sizeof(Exercise)}, {offsetof(Physique, focus), 2 * sizeof(int)}
    };
    const auto initial = reinterpret_cast<const uint8_t*>(&current);
    const auto updated = reinterpret_cast<const uint8_t*>(&desired);
    Physique check{};
    if (readPhysique(state, state.source, check) != state.found || std::memcmp(initial, &check, sizeof check)) {
        state = {};
        return tell("Training progress changed. Check the levels and try again.");
    }
    size_t written = 0;
    for (const auto field : fields) {
        if (std::memcmp(initial + field.offset, updated + field.offset, field.bytes) &&
            !memWrite(reinterpret_cast<void*>(state.found + field.offset), updated + field.offset, field.bytes)) break;
        ++written;
    }
    if (written != std::size(fields) || readPhysique(state, state.source, check) != state.found ||
        std::memcmp(updated, &check, sizeof check)) {
        if (readPhysique(state, state.source, check) == state.found) {
            while (written) {
                const auto field = fields[--written];
                if (std::memcmp(initial + field.offset, updated + field.offset, field.bytes) &&
                    !std::memcmp(reinterpret_cast<const uint8_t*>(&check) + field.offset, updated + field.offset, field.bytes))
                    memWrite(reinterpret_cast<void*>(state.found + field.offset), initial + field.offset, field.bytes);
            }
        }
        state = {};
        return tell("Could not verify the edit. Check the Fitness app before saving.");
    }
    const auto actor = who == lead ? player : partner;
    for (const auto& [attribute, value] : ranks) {
        _UNNAMED::_0xC9441974E6FA0BD7(id, attribute, value);
        if (leadFor(actor) == who && ATTRIBUTE::GET_ATTRIBUTE_RANK(actor, attribute) != value)
            ATTRIBUTE::SET_ATTRIBUTE_BASE_RANK(actor, attribute, value);
    }
    for (int i = 0; i < Training::All; ++i) {
        if (before[i] == levels[i]) continue;
        Key stat[] = {0x29bf0dee, levelStats[i], scopes[who], ~0u};
        const auto key = reinterpret_cast<Any>(stat);
        alignas(16) int64_t value = -1;
        if (STATS::STAT_ID_IS_VALID(key) && STATS::STAT_ID_GET_INT(key, reinterpret_cast<Any>(&value)) && int(value) != levels[i] - 1)
            STATS::STAT_ID_SET_INT(key, levels[i] - 1);
        state.target[i] = levels[i];
    }
    state.level = levels;
    tell(skill == Training::All ? std::format("{}'s regular skills are maxed. Save your game to keep them.", names[who]) :
        std::format("{} / {} level {}. Save your game to keep it.", names[who], Training::labels[skill], levels[skill]));
}
}
