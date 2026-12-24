#include "game.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace victory {

void Runtime::teleport(Trip kind, size_t slot) {
    if (travel) return tell("Wait for the current trip to finish.");
    if (!ready || saving || !CAM::IS_GAMEPLAY_CAM_RENDERING() || CAM::IS_SCREEN_FADING_IN() ||
        CAM::IS_SCREEN_FADING_OUT() || STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() || PED::IS_PED_GETTING_INTO_A_VEHICLE(player))
        return tell("Wait until you are back in free roam.");
    const Vehicle car = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    if (car.valid() && VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) != player)
        return tell("Take the driver's seat or get out first.");
    const auto mover = car.valid() ? car : player;
    const auto model = modelKey(mover);
    if (!model || ENTITY::IS_ENTITY_DEAD(mover) || ENTITY::_IS_ENTITY_FROZEN(mover))
        return tell("Wait until you can move freely.");
    const auto here = ENTITY::GET_ENTITY_COORDS(mover, FALSE);
    const Place origin{here.x, here.y, here.z, ENTITY::GET_ENTITY_HEADING(mover), "Previous location"};
    Place target = origin;
    const float meters = static_cast<float>(profile.moveMeters);
    bool surface = false;
    switch (kind) {
    case Trip::Save: {
        auto& place = profile.destinations.at(slot);
        target.name = place ? place->name : std::format("Location {}", slot + 1);
        place = target;
        dirty = true;
        commit();
        return tell(dirty ? "Could not save this location to disk." : "Saved " + target.name + ".");
    }
    case Trip::Saved:
        if (!profile.destinations.at(slot)) return tell("Save a location here first.");
        target = *profile.destinations[slot];
        break;
    case Trip::Return:
        if (!previousPlace) return tell("No previous location this session.");
        target = *previousPlace;
        break;
    case Trip::Waypoint: {
        if (!HUD::IS_WAYPOINT_ACTIVE()) return tell("Set a waypoint on the map first.");
        const auto pin = MAP::_GET_WAYPOINT_COORDS();
        target = {pin.x, pin.y, 40.f, origin.heading, "Waypoint"};
        surface = true;
        break;
    }
    case Trip::Up:
    case Trip::Down:
        target.z += kind == Trip::Up ? meters : -meters;
        if (kind == Trip::Down) {
            alignas(16) float floor[4]{}, normal[4]{};
            if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD(here, reinterpret_cast<Any>(floor), reinterpret_cast<Any>(normal)) ||
                !std::isfinite(floor[0])) return tell("Cannot locate the ground below you.");
            if (target.z < floor[0] + .3f) return tell("That jump would put you below ground. Try a shorter distance.");
        }
        target.name = std::format("{} m {}", profile.moveMeters, kind == Trip::Up ? "up" : "down");
        break;
    default: {
        Vector3 axis;
        if (kind == Trip::North || kind == Trip::South) axis.y = kind == Trip::North ? 1.f : -1.f;
        else if (kind == Trip::East || kind == Trip::West) axis.x = kind == Trip::East ? 1.f : -1.f;
        else {
            const auto facing = ENTITY::GET_ENTITY_FORWARD_VECTOR(mover);
            const float length = std::hypot(facing.x, facing.y);
            if (!(length > .001f)) return tell("No horizontal direction. Try a compass direction.");
            const auto sign = kind == Trip::Backward || kind == Trip::Left ? -1.f : 1.f;
            axis = {sign * facing.x / length, sign * facing.y / length};
            if (kind == Trip::Left || kind == Trip::Right) axis = {axis.y, -axis.x};
        }
        target.x += meters * axis.x;
        target.y += meters * axis.y;
        target.name = std::format("{} m", profile.moveMeters);
        surface = meters > 25.f;
        if (!surface) {
            alignas(16) float floor[4]{}, normal[4]{};
            if (MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD({target.x, target.y, target.z + 2.5f},
                reinterpret_cast<Any>(floor), reinterpret_cast<Any>(normal)) && std::isfinite(floor[0]) && floor[0] >= target.z)
                target.z = floor[0] + (car.valid() ? 1.4f : 1.f);
        }
        break;
    }
    }
    if (!(std::abs(target.x) <= 30000 && std::abs(target.y) <= 30000 && std::abs(target.z) <= 10000))
        return tell("That location is outside the travel area.");
    if (surface) target.z = 40.f;
    travel = TripState{mover, model, origin, target, now, now, 0, surface};
    ENTITY::FREEZE_ENTITY_POSITION(mover, TRUE);
    ENTITY::SET_ENTITY_VELOCITY(mover, {});
    tell("Loading " + target.name + "...");
    updateTravel(false);
}

void Runtime::updateTravel(bool cancel) {
    auto& trip = *travel;
    const Entity mover = trip.mover;
    if (modelKey(mover) != trip.model) {
        travel.reset();
        return;
    }
    const auto car = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    cancel = cancel || saving || !ready || !CAM::IS_GAMEPLAY_CAM_RENDERING() || CAM::IS_SCREEN_FADING_OUT() ||
        STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() ||
        (car.valid() ? car != mover || VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) != player : mover != player) ||
        ENTITY::IS_ENTITY_DEAD(mover);
    if (!cancel && now < trip.next) return;
    trip.next = now + 50;
    auto& point = trip.target;
    const auto elapsed = now - trip.started;
    bool arrived = false;
    if (!cancel && elapsed < 9000) {
        const Vector3 at{point.x, point.y, point.z};
        STREAMING::REQUEST_COLLISION_AT_COORD(at);
        STREAMING::REQUEST_ADDITIONAL_COLLISION_AT_COORD(at);
        if (!elapsed) ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, at, TRUE, TRUE, FALSE, -1.f);
        if (elapsed < 200) return;
        const bool loaded = ENTITY::HAS_COLLISION_LOADED_AROUND_ENTITY(mover) != FALSE;
        if (trip.surface || !loaded) {
            alignas(16) float ground[4]{}, normal[4]{};
            if (!MISC::GET_GROUND_Z_AND_NORMAL_FOR_3D_COORD({point.x, point.y, 1000.f},
                reinterpret_cast<Any>(ground), reinterpret_cast<Any>(normal)) || !std::isfinite(ground[0])) {
                trip.groundSince = 0;
                if (!trip.surface) return;
                constexpr std::array heights{40.f, 140.f, 8.f, 280.f, 450.f, 650.f, 850.f};
                const float probe = heights[(elapsed / 900) % heights.size()];
                if (probe != point.z) {
                    point.z = probe;
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, {point.x, point.y, probe}, TRUE, TRUE, FALSE, -1.f);
                }
                return;
            }
            if (!trip.groundSince || std::abs(trip.landedZ - ground[0]) > .25f) {
                trip.groundSince = now;
                trip.landedZ = ground[0];
                if (trip.surface) {
                    point.z = ground[0] + (car.valid() ? 1.4f : 1.f);
                    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, {point.x, point.y, point.z}, TRUE, TRUE, FALSE, -1.f);
                }
                return;
            }
            if (now - trip.groundSince < (loaded ? 200u : trip.surface ? 1500u : 600u)) return;
        }
        if (trip.surface) {
            for (float z : {trip.landedZ + 3.f, std::max(0.f, trip.landedZ) + 40.f}) {
                alignas(16) float water[4]{};
                if (WATER::GET_WATER_HEIGHT_NO_WAVES({point.x, point.y, z}, reinterpret_cast<Any>(water)) &&
                    std::isfinite(water[0]) && water[0] > trip.landedZ + .3f) {
                    cancel = true;
                    tell("Destination is underwater. Returning to the starting point.");
                    break;
                }
            }
        }
        const auto actual = ENTITY::GET_ENTITY_COORDS(mover, FALSE);
        arrived = !cancel && std::hypot(actual.x - point.x, actual.y - point.y) < .5f && std::abs(actual.z - point.z) < 1.f;
    }

    const auto& final = arrived ? point : trip.origin;
    const Vector3 position{final.x, final.y, final.z};
    STREAMING::REQUEST_COLLISION_AT_COORD(position);
    ENTITY::SET_ENTITY_COORDS_NO_OFFSET(mover, position, TRUE, TRUE, FALSE, -1.f);
    ENTITY::SET_ENTITY_HEADING(mover, final.heading);
    ENTITY::SET_ENTITY_VELOCITY(mover, {});
    ENTITY::FREEZE_ENTITY_POSITION(mover, FALSE);
    if (arrived) {
        previousPlace = trip.origin;
        tell("Teleported / " + point.name);
    } else if (!cancel) tell("Landing unavailable. Returned to the starting point.");
    travel.reset();
}
}
