#include "game.hpp"

#include <algorithm>
#include <cmath>
#include <format>

namespace victory {
namespace {
constexpr Key trackerParts[] = {0x8bc8be8d, 0x3a402c7e, 0xbcd8a25f, 0x6cfddd3e, 0x2147f71c, 0x8c570222};
constexpr uint64_t alarmTime = 0x10F7701F2CDFDC59ULL;
constexpr uint64_t vehicleWanted = 0x61DEA2C9752A9062ULL;
constexpr Key boostSlot = joaat("boost"), nitrousKit = joaat("nitrous_boost_basic");
constexpr uint64_t slotItem = 0x5F92584040AFFA8BULL, hasNitrous = 0xCAC43A3DF62352DDULL;
constexpr uint64_t nitrousCapacity = 0x20040CD6E8318D64ULL, nitrousLevel = 0xF8608BD96BB7A1E7ULL;

bool doorsLocked(Vehicle car, Ped player) {
    return VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(car) >= 2 || VEHICLE::GET_VEHICLE_DOORS_LOCKED_FOR_PLAYER(car, player);
}

SecurityState trackers(Vehicle car, bool remove) {
    Key parts[512];
    const int count = getVehicleParts(car, parts, static_cast<int>(std::size(parts)));
    SecurityState state;
    state.complete = count >= 0 && count <= static_cast<int>(std::size(parts));
    for (int i = 0; i < count && i < static_cast<int>(std::size(parts)); ++i) {
        if (std::ranges::find(trackerParts, parts[i]) == std::end(trackerParts)) continue;
        state.issues = SecurityState::Tracker;
        if (!remove) break;
        removeVehiclePart(car, parts[i]);
    }
    if (remove) {
        for (Key item : trackerParts) _UNNAMED::VI_REMOVE_VEHICLE_PART(car, static_cast<int>(item));
    }
    return state;
}

void unlockCar(Vehicle car, Ped player) {
    if (VEHICLE::GET_VEHICLE_DOOR_LOCK_STATUS(car) == 11) {
        for (int door = 0; door < 6; ++door) {
            if (VEHICLE::GET_VEHICLE_INDIVIDUAL_DOOR_LOCK_STATUS(car, door) >= 2)
                VEHICLE::SET_VEHICLE_INDIVIDUAL_DOORS_LOCKED(car, door, 1);
        }
    }
    VEHICLE::SET_VEHICLE_DOORS_LOCKED(car, 1);
    VEHICLE::_0x88EA2F09E464074E(car, player, FALSE);
    VEHICLE::_0xE0EF4FFB6A7C23C7(car, FALSE);
    VEHICLE::_0xEF7185CF3B34C7C6(car, FALSE);
}

void clearSecurity(Vehicle car, Ped player) {
    unlockCar(car, player);
    VEHICLE::SET_VEHICLE_ALARM(car, FALSE);
    vh::invoke<void>(alarmTime, car, 0);
    VEHICLE::SET_VEHICLE_IS_STOLEN(car, FALSE);
    vh::invoke<void>(vehicleWanted, car, FALSE);
    VEHICLE::SET_VEHICLE_INFLUENCES_WANTED_LEVEL(car, FALSE);
    trackers(car, true);
}
}

void Runtime::advanceModShop() {
    auto& shop = modShop;
    const int inventory = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(player);
    shop.next = now + 100;
    if (storyPhase() != StoryPhase::FreeRoam || inventory == -1 || !INVENTORY::_0x966C9177B27F5C85(inventory)) {
        if (!shop.pausedAt) shop.pausedAt = now;
        if (now - shop.pausedAt < 10000) return;
        shop.running = false;
        shop.result = "Stopped";
        return tell("Vehicle mods stopped. Try again in free roam to finish the remaining unlocks.");
    }
    if (shop.pausedAt) {
        if (shop.deadline) shop.deadline += now - shop.pausedAt;
        shop.pausedAt = 0;
    }
    if (shop.cursor < std::size(shop.rewards)) {
        const auto [award, part] = shop.rewards[shop.cursor];
        const bool received = part ? UNLOCK::UNLOCK_IS_UNLOCKED(part, 0) && UNLOCK::UNLOCK_IS_VISIBLE(part, 0)
                                   : _UNNAMED::VI_IS_AWARD_GIVEN_TO_INVENTORY(inventory, static_cast<int>(award)) != FALSE;
        if (received) {
            if (shop.deadline) ++shop.unlocked;
            else ++shop.owned;
        } else if (shop.deadline) {
            if (now < shop.deadline) return;
            logLine(std::format("[PengBoy] Mod shop award {:08X} unconfirmed.", award).c_str());
        } else {
            const auto revision = inventoryRevision;
            const auto transaction = itemAwardGrant(award);
            if (revision != inventoryRevision || !shop.running) return;
            if (transaction) {
                shop.deadline = now + 1000;
                return;
            }
            logLine(std::format("[PengBoy] Mod shop award {:08X} declined.", award).c_str());
        }
        shop.deadline = 0;
        ++shop.cursor;
        return;
    }

    if (!shop.inspect()) {
        shop.running = false;
        shop.result = "Unverified";
        return tell("Could not check shop stock. Reopen the shop or try again in free roam.");
    }
    if (!shop.pending && !shop.locked.empty()) {
        shop.pending = shop.locked.size();
        if (shop.openStock()) return;
        shop.running = false;
        shop.result = "Stopped";
        return tell("The mod shop changed. Try again in free roam.");
    }
    shop.running = false;
    const auto missing = shop.cursor - shop.unlocked - shop.owned;
    const auto remaining = shop.locked.size();
    logLine(std::format("[PengBoy] Mod shop / {} new rewards, {} already unlocked, {} unconfirmed. {} parts checked, {} needed separate unlocks, {} still locked.",
        shop.unlocked, shop.owned, missing, shop.checked, shop.pending, remaining).c_str());
    shop.result = remaining ? std::format("{} locked", remaining) : "Unlocked";
    if (remaining) return tell(std::format("{} {} still locked. Try again in free roam.", remaining, remaining == 1 ? "part" : "parts"));
    if (missing) return tell(std::format("Parts open. {} unconfirmed. Check again after loading.", missing));
    tell("All standard vehicle mods unlocked. Reopen the shop.");
}

void VehicleSystems::locate() {
    int matches = 0;
    resolve = reinterpret_cast<Resolve>(patternFind("56 48 83 EC 20 E8 ? ? ? ? 48 85 C0 74 1E 48 89 C6 48 8B 00 BA A9 AA 20 F8 48 89 F1 FF 50 08 84 C0 74 09 48 89 F0", &matches));
    if (matches != 1) resolve = nullptr;
    drive = reinterpret_cast<Component>(patternFind("89 C8 25 00 00 3E 00 3D 00 00 04 00 75 3A 81 E1 FF FF 01 00 0F AF 0D ? ? ? ? 48 8B 05 ? ? ? ? 83 C1 12 0F B7 04 48 48 3D FF FF 00 00 74 17 48 8B 0D ? ? ? ? 48 0F AF 81 28 01 00 00 48 03 81 20 01 00 00 C3", &matches));
    if (matches != 1) drive = nullptr;
    alarm = reinterpret_cast<Component>(patternFind("89 C8 25 00 00 3E 00 3D 00 00 04 00 75 3A 81 E1 FF FF 01 00 0F AF 0D ? ? ? ? 48 8B 05 ? ? ? ? 83 C1 09 0F B7 04 48 48 3D FF FF 00 00 74 17 48 8B 0D ? ? ? ? 48 0F AF 81 98 00 00 00 48 03 81 90 00 00 00 C3", &matches));
    if (matches != 1) alarm = nullptr;
}

bool VehicleSystems::personalCar(Vehicle car) {
    if (std::ranges::find(personal, car) != personal.end()) return true;
    constexpr Key style = joaat("blip_style_personal_vehicle");
    const int marker = HUD::GET_BLIP_FROM_ENTITY(car, style);
    if (marker && HUD::DOES_BLIP_EXIST(marker)) {
        std::erase_if(personal, [](Vehicle known) { return !ENTITY::DOES_ENTITY_EXIST(known); });
        personal.push_back(car);
        return true;
    }
    return false;
}

SecurityState VehicleSystems::inspect(Vehicle car, Ped player, SecurityScope scope) const {
    const bool stolen = scope != SecurityScope::Entry && VEHICLE::IS_VEHICLE_STOLEN(car);
    if (scope == SecurityScope::Driver && !stolen && ENTITY::GET_ENTITY_POPULATION_TYPE(car) == 8) return {};
    const bool locked = scope != SecurityScope::Driver && doorsLocked(car, player);
    if (scope == SecurityScope::Entry && locked) return {SecurityState::Doors};
    auto state = scope == SecurityScope::Entry ? SecurityState{} : trackers(car, false);
    if (locked) state.issues |= SecurityState::Doors;
    if (stolen) state.issues |= SecurityState::Stolen;
    if (scope != SecurityScope::Entry && VEHICLE::IS_VEHICLE_ALARM_ACTIVATED(car)) state.issues |= SecurityState::Alarm;
    if (!resolve) return {state.issues, false};
    alignas(16) const Vehicle ref = car;
    __try {
        const auto entity = resolve(&ref);
        uint32_t id = 0, flags = 0;
        if (!entity || !memRead(reinterpret_cast<void*>(entity + 0x9c), &id, sizeof id) || (id & 0x3e0000) != 0x40000) return {state.issues, false};
        const auto powertrain = drive ? drive(id) : 0;
        const bool ignitionKnown = powertrain && memRead(reinterpret_cast<void*>(powertrain + 0x10), &flags, sizeof flags);
        if (ignitionKnown && (flags & 0x3000)) state.issues |= SecurityState::Ignition;
        if (!ignitionKnown) state.complete = false;
        if (scope == SecurityScope::Entry || (state.issues & SecurityState::Alarm)) return state;
        const auto security = alarm ? alarm(id) : 0;
        const bool alarmKnown = security && memRead(reinterpret_cast<void*>(security + 0x18), &flags, sizeof flags);
        if (alarmKnown && (flags & 1)) state.issues |= SecurityState::Alarm;
        if (!alarmKnown) state.complete = false;
        return state;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return {state.issues, false};
    }
}

void Runtime::scanVehicles(Service request, int budget, VehicleAction shown) {
    auto& scan = vehicles;
    const bool quick = request == Service::Context;
    const bool recheck = shown.car.valid();
    const float range = quick ? 5.f : 12.f;
    if (!scan.remaining) {
        scan.best = {};
        const auto current = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
        if (current.valid() && ENTITY::DOES_ENTITY_EXIST(current)) {
            if (quick && (ENTITY::IS_ENTITY_DEAD(current) || PED::IS_PED_GETTING_INTO_A_VEHICLE(player) ||
                          VEHICLE::GET_PED_IN_VEHICLE_SEAT(current, -1) != player || systems.personalCar(current))) return;
            const auto issues = quick ? systems.inspect(current, player, SecurityScope::Driver).issues : 0u;
            if (quick && !issues) return;
            const VehicleAction action{current, quick ? Service::Security : request, modelKey(current), issues};
            if (!recheck || action == shown) scan.best = action;
            return;
        }
        if (quick && (shown.service == Service::Security || !PED::IS_PED_ON_FOOT(player) || PED::IS_PED_GETTING_INTO_A_VEHICLE(player))) return;
        scan.origin = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        if (quick) scan.forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(player);
        scan.closest = range * range;
        scan.alignment = 0.f;
        scan.pending.clear();
        if (recheck) {
            std::ranges::reverse_copy(scan.nearby, scan.pool.begin());
            scan.remaining = static_cast<int>(scan.nearby.size());
        } else {
            const auto capacity = static_cast<int>(scan.pool.size());
            scan.remaining = std::clamp(worldGetAll(VH_WORLD_VEHICLES, scan.pool.data(), capacity), 0, capacity);
        }
    }

    bool stillEligible = !recheck;
    while (scan.remaining && budget-- > 0) {
        const auto car = scan.pool[--scan.remaining];
        if (!car.valid() || !ENTITY::DOES_ENTITY_EXIST(car)) continue;
        const auto pos = ENTITY::GET_ENTITY_COORDS(car, TRUE);
        const float x = pos.x - scan.origin.x, y = pos.y - scan.origin.y, z = pos.z - scan.origin.z;
        const float distance = x * x + y * y + z * z;
        if (!(distance <= range * range)) continue;
        auto service = request;
        float alignment = 0.f;
        if (quick) {
            if (ENTITY::IS_ENTITY_DEAD(car) || ENTITY::GET_ENTITY_SPEED(car) > 1.f || ENTITY::IS_ENTITY_IN_AIR(car)) continue;
            if (ENTITY::GET_ENTITY_UPRIGHT_VALUE(car) < .25f && VEHICLE::IS_THIS_MODEL_A_CAR(modelKey(car)) &&
                !ENTITY::IS_ENTITY_IN_WATER(car)) service = Service::Unflip;
            else if (!systems.personalCar(car) && systems.inspect(car, player, SecurityScope::Entry).issues)
                service = Service::Unlock;
            else continue;
            if (!recheck) scan.pending.push_back(car);
            else if (car == shown.car && shown.service == service && shown.model == modelKey(car)) stillEligible = true;
            const auto& forward = scan.forward;
            const float dot = x * forward.x + y * forward.y;
            const float lengths = (x * x + y * y) * (forward.x * forward.x + forward.y * forward.y);
            if (dot > 0.f && lengths > 0.f && 2.f * dot * dot >= lengths) alignment = dot * dot / lengths;
        }
        if (alignment < scan.alignment || (alignment == scan.alignment && distance > scan.closest)) continue;
        scan.alignment = alignment;
        scan.closest = distance;
        scan.best = {car, service, modelKey(car)};
    }
    if (!scan.remaining && quick && !recheck) {
        scan.nearby.swap(scan.pending);
        auto& target = scan.best;
        if (target.service == Service::Unlock) {
            if (modelKey(target.car) == target.model && !systems.personalCar(target.car))
                target.issues = systems.inspect(target.car, player).issues;
            if (!(target.issues & (SecurityState::Doors | SecurityState::Ignition))) target = {};
        }
    }
    if (recheck && (!stillEligible || scan.best.service != shown.service)) scan.best = {};
}

void Runtime::vehicleService(Service request, VehicleAction shown) {
    if (!ready || saving) return tell("Wait for a playable character and for saving to finish.");
    vehicles.remaining = 0;
    scanVehicles(request, static_cast<int>(vehicles.pool.size()), shown);
    const auto car = vehicles.best.car;
    const auto service = vehicles.best.service;
    if (request == Service::Context && !car.valid()) return;
    if (!car.valid()) return tell("Get in a vehicle or stand within 12 meters of it.");
    if (service == Service::Unflip) {
        const auto rotation = ENTITY::GET_ENTITY_ROTATION(car, 2);
        if (!std::isfinite(rotation.z)) return;
        ENTITY::SET_ENTITY_ROTATION(car, {0.f, 0.f, rotation.z}, 2, TRUE);
        VEHICLE::SET_VEHICLE_ON_GROUND_PROPERLY(car, FALSE, 0, FALSE);
        return;
    }
    if (service == Service::Repair || service == Service::Clean) {
        if (service == Service::Repair) {
            VEHICLE::SET_VEHICLE_FIXED(car);
            VEHICLE::SET_VEHICLE_ENGINE_HEALTH(car, 1000.f);
            VEHICLE::SET_VEHICLE_BODY_HEALTH(car, 1000.f);
            VEHICLE::SET_VEHICLE_PETROL_TANK_HEALTH(car, 1000.f);
        }
        VEHICLE::SET_VEHICLE_DIRT_LEVEL(car, 0.f);
        return tell(service == Service::Repair ? "Requested repair and cleaning." : "Requested cleaning.");
    }
    if (request == Service::Unlock) {
        unlockCar(car, player);
        return tell("Doors and ignition unlocked.");
    }
    clearSecurity(car, player);
    std::erase_if(security, [car](const SecurityCheck& check) { return check.car == car; });
    const bool outside = PED::GET_VEHICLE_PED_IS_USING(player, FALSE) != car;
    const bool report = request == Service::Security;
    security.push_back({car, vehicles.best.model, now + 600, outside ? now + 60000 : 0, report});
    if (report) tell("Clearing security. Checking locks, alarms and trackers.");
}

void Nitrous::release() {
    if ((installed || overridden) && modelKey(car) == model) {
        if (overridden) vh::invoke<void>(nitrousCapacity, car, 0.f);
        if (installed && vh::invoke<Key>(slotItem, car, boostSlot) == nitrousKit)
            removeVehiclePart(car, nitrousKit);
    }
    *this = {};
}

void Nitrous::maintain(Vehicle current, const Toggles& settings, uint64_t now) {
    const auto currentModel = modelKey(current);
    if (!currentModel) return;
    if (car.valid() && (car != current || model != currentModel)) release();
    const bool available = (vh::invoke<uint64_t>(hasNitrous, current) & 0xff) != 0;
    if (!car.valid()) {
        car = current;
        model = currentModel;
        automatic = settings.autoNitrous;
        if (!available && (automatic || VEHICLE::IS_THIS_MODEL_A_CAR(model))) {
            if (automatic && !vh::invoke<Key>(slotItem, car, boostSlot))
                installed = addVehiclePart(car, nitrousKit) != FALSE;
            checkAt = automatic ? now + 1000 : now;
        }
    }

    bool fill = settings.nitrous;
    if (checkAt) {
        if (!available) {
            if (now < checkAt) return;
            vh::invoke<void>(nitrousCapacity, car, 100.f);
            overridden = true;
        }
        fill = fill || installed || overridden;
        checkAt = 0;
    }
    if (fill && (available || overridden)) vh::invoke<void>(nitrousLevel, car, 1.f);
}

void Runtime::maintainVehicle() {
    const bool fuel = profile.fuel && now >= nextFuel;
    const bool nitrous = (profile.autoNitrous || profile.nitrous) && now >= nextBoost;
    if (fuel || nitrous) {
        if (fuel) nextFuel = now + 700;
        if (nitrous) nextBoost = now + 250;
        const auto v = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
        if (v.valid() && ENTITY::DOES_ENTITY_EXIST(v)) {
            if (fuel) vh::invoke<void>(0x27AF2B2CB362AC7BULL, v, 1.f);
            if (nitrous && !ENTITY::IS_ENTITY_DEAD(v) && !PED::IS_PED_GETTING_INTO_A_VEHICLE(player) &&
                (profile.autoNitrous || VEHICLE::GET_PED_IN_VEHICLE_SEAT(v, -1) == player))
                boost.maintain(v, profile, now);
        }
    }
    if (security.empty()) return;
    const auto current = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    const auto entering = PED::GET_VEHICLE_PED_IS_ENTERING(player, FALSE);
    for (auto& check : security) {
        const auto car = check.car;
        const bool boarding = now <= check.entryUntil && (car == current || (!check.entering && car == entering));
        check.entering = car == entering;
        if (!boarding && (check.pass == 3 || now < check.next)) continue;
        if (!check.model || modelKey(car) != check.model || ENTITY::IS_ENTITY_DEAD(car) ||
            (!check.report && systems.personalCar(car))) {
            check.car = {};
            continue;
        }
        if (boarding) {
            if (car == current) check.entryUntil = 0;
            clearSecurity(car, player);
            check.pass = 0;
            check.next = now + 600;
            continue;
        }
        const auto status = systems.inspect(car, player);
        if (status.issues || (!status.complete && check.pass < 2))
            clearSecurity(car, player);
        check.next = now + 1800;
        if (++check.pass < 3) continue;
        const auto result = status.issues ? systems.inspect(car, player) : status;
        if (result.issues) tell("The game kept a vehicle lock, alarm, theft flag or tracker.");
        else if (check.report && !result.complete) tell("Security cleanup requested. Some vehicle details could not be read.");
        else if (check.report) tell("No detected locks, armed alarm, theft flag or known tracker.");
        check.report = false;
    }
    std::erase_if(security, [this](const SecurityCheck& check) {
        return !check.car.valid() || (check.pass == 3 && now >= check.entryUntil);
    });
}

void Runtime::spawn(const Job& job) {
    const auto record = std::ranges::find(catalog::vehicles, job.key, &Choice::key);
    if (record == catalog::vehicles.end()) return;
    const auto forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(job.actor);
    auto pos = ENTITY::GET_ENTITY_COORDS(job.actor, TRUE);
    pos.x += 8.f * forward.x;
    pos.y += 8.f * forward.y;
    pos.z += .4f;
    Vehicle car{};
    if (!spawnVehicle(job.key, pos, ENTITY::GET_ENTITY_HEADING(job.actor), &car) ||
        !car.valid() || !ENTITY::DOES_ENTITY_EXIST(car)) return tell(std::format("Could not spawn {} here.", record->name));
    unlockCar(car, job.actor);
    profile.vehicle = job.key;
    dirty = true;
    tell(std::format("{} spawned. Reuse it from Vehicles.", record->name));
}

void CannonShot::loadVehicle() {
    const int index = started++;
    auto staging = ENTITY::GET_ENTITY_COORDS(shooter, TRUE);
    staging.z -= 28.f;
    staging.x += 6.f * (index - .5f * (count - 1));
    auto& round = rounds[index];
    auto& car = round.car;
    if (spawnVehicle(round.model, staging, 0.f, &car) && car.valid() && ENTITY::DOES_ENTITY_EXIST(car)) {
        alignas(16) Vector3 low{}, high{};
        vh::invoke<void>(0x2FAB58182347222AULL, round.model, &low, &high);
        round.low = low;
        round.high = high;
        ENTITY::SET_ENTITY_COLLISION(car, FALSE, TRUE, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(car, TRUE);
        const auto until = GetTickCount64() + 2000;
        while (!canceled && ENTITY::DOES_ENTITY_EXIST(car) && !ENTITY::IS_ENTITY_VISIBLE(car) && GetTickCount64() < until) scriptWait(0);
    }
    if (++finished == count && canceled) cancel();
}

void CannonShot::cancel() {
    canceled = true;
    fired = false;
    count = started;
    if (finished < count) return;
    for (auto& round : rounds)
        if (round.car.valid() && ENTITY::DOES_ENTITY_EXIST(round.car)) VEHICLE::DELETE_VEHICLE(reinterpret_cast<Any>(&round.car));
    *this = {};
}

void Runtime::launchVehicles(CannonShot& shot) {
    const auto& at = shot.origin;
    const auto& aim = shot.target;
    const float heading = std::atan2(at.x - aim.x, aim.y - at.y);
    const float pitch = std::atan2(aim.z - at.z, std::hypot(aim.x - at.x, aim.y - at.y));
    const Vector3 right{std::cos(heading), std::sin(heading), 0.f};
    const Vector3 up{right.y * std::sin(pitch), -right.x * std::sin(pitch), std::cos(pitch)};
    constexpr float gap = .35f;
    float leftEdge = 0.f, rightEdge = 0.f, bottom = 0.f, top = 0.f;
    const auto rounds = std::span{shot.rounds}.first(shot.count);
    std::ranges::stable_sort(rounds, {}, [](const CannonRound& round) {
        return std::max(round.high.x - round.low.x, round.high.z - round.low.z);
    });
    int launched = 0;
    for (const auto& [model, car, low, high] : rounds) {
        if (!car.valid() || !ENTITY::DOES_ENTITY_EXIST(car)) continue;
        const int column = launched % 3;
        if (!column) {
            leftEdge = low.x - gap;
            rightEdge = high.x + gap;
            bottom = top + gap;
        }
        const float side = column == 0 ? 0.f : column == 1 ? leftEdge - high.x : rightEdge - low.x;
        const float rise = launched < 3 ? 0.f : bottom - low.z;
        top = std::max(top, rise + high.z);
        const Vector3 tail{at.x + side * right.x + rise * up.x, at.y + side * right.y + rise * up.y, at.z + rise * up.z};
        const float x = aim.x - tail.x, y = aim.y - tail.y, z = aim.z - tail.z;
        const float rear = (.1f - low.y) / std::hypot(x, y, z);
        const Vector3 position{tail.x + x * rear, tail.y + y * rear, tail.z + z * rear};
        const Vector3 rotation{std::atan2(z, std::hypot(x, y)), 0.f, std::atan2(-x, y)};
        unlockCar(car, shot.shooter);
        ENTITY::SET_ENTITY_ROTATION(car, rotation, 2, TRUE);
        ENTITY::SET_ENTITY_COORDS_NO_OFFSET(car, position, TRUE, TRUE, FALSE, -1.f);
        ENTITY::SET_ENTITY_COLLISION(car, TRUE, TRUE, FALSE);
        ENTITY::FREEZE_ENTITY_POSITION(car, FALSE);
        VEHICLE::SET_VEHICLE_FORWARD_SPEED(car, 58.f, TRUE);
        launchedVehicles.push_back(car);
        ++launched;
    }
    if (launched < shot.count) tell(std::format("Vehicle cannon launched {} of {}.", launched, shot.count));
    shot = {};
}
}
