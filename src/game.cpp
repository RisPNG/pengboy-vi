#include "game.hpp"

#include <algorithm>
#include <bit>
#include <chrono>
#include <cmath>
#include <cstring>
#include <format>
#include <random>
#include <ranges>

namespace victory {
namespace {
constexpr int mapWidth = (3800 + 10500) / 25 + 1;
constexpr int mapHeight = (9600 + 8700) / 25 + 1;
constexpr int infiniteStamina = 540;
constexpr const wchar_t* edgeSettings[] = {L"LARP_VIGNETTE", L"LARP_DARK_EDGES", L"LARP_AIM_VIGNETTE"};
}

Renderer Renderer::detect() {
    for (const auto name : {L"tequila_native.dll", L"hustler_game.dll"}) {
        const auto module = GetModuleHandleW(name);
        if (!module) continue;
        return {true, std::bit_cast<VertexRefresh>(GetProcAddress(module, "hustler_refresh_vertices_v1")),
            std::bit_cast<decltype(suppressVignette)>(GetProcAddress(module, "hustler_suppress_vignette_v1"))};
    }
    return {};
}

uintptr_t gameImage(std::span<const GameCode> required, std::span<const GameCode> extra) {
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    if (!base || getGameVersion() != gameVersion) return 0;
    uint32_t pe = 0, stamp = 0, size = 0;
    if (!memRead(reinterpret_cast<const void*>(base + 0x3c), &pe, 4) || pe < 0x40 || pe > 0x1000 ||
        !memRead(reinterpret_cast<const void*>(base + pe + 8), &stamp, 4) || stamp != gameVersion ||
        !memRead(reinterpret_cast<const void*>(base + pe + 0x50), &size, 4) || size < 0x0b06d000) return 0;
    const auto matches = [base](const GameCode& code) {
        std::array<uint8_t, 12> bytes;
        const auto entry = base + code.rva;
        if (!memRead(reinterpret_cast<const void*>(entry), bytes.data(), bytes.size())) return false;
        if (bytes == code.bytes) return true;
        if (code.rva != enterGameLock.rva || bytes[0] != 0xe9 ||
            !std::all_of(bytes.begin() + 5, bytes.end(), [](uint8_t b) { return b == 0xcc; })) return false;

        constexpr std::array<uint8_t, 6> indirectJump{0xff, 0x25, 0, 0, 0, 0};
        constexpr std::array<uint8_t, 29> anachronicLock{
            0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x28,
            0x48, 0x8d, 0x6c, 0x24, 0x20, 0x48, 0xc7, 0x45, 0x00, 0xfe, 0xff, 0xff, 0xff
        };
        int32_t displacement;
        std::memcpy(&displacement, bytes.data() + 1, sizeof displacement);
        std::array<uint8_t, indirectJump.size() + sizeof(uintptr_t)> thunk;
        if (!memRead(reinterpret_cast<const void*>(entry + 5 + displacement), thunk.data(), thunk.size()) ||
            !std::equal(indirectJump.begin(), indirectJump.end(), thunk.begin())) return false;
        const void* target;
        std::memcpy(&target, thunk.data() + indirectJump.size(), sizeof target);
        std::array<uint8_t, anachronicLock.size()> lock;
        return memRead(target, lock.data(), lock.size()) && lock == anachronicLock;
    };
    return std::ranges::all_of(required, matches) && std::ranges::all_of(extra, matches) ? base : 0;
}

uint64_t modelKey(Entity ped) {
    if (!ped.valid() || !ENTITY::DOES_ENTITY_EXIST(ped)) return 0;
    return vh::invoke<uint64_t>(0x6DEF2C9A2589560CULL, ped);
}

int leadFor(Ped ped) {
    const auto key = modelKey(ped);
    for (int who = 0; who < Leads; ++who) if (models[who] == key) return who;
    return -1;
}

void Runtime::tell(std::string message) {
    notice = std::move(message);
    noticeUntil = now + 4200;
    const auto line = "[PengBoy] " + notice;
    logLine(line.c_str());
    if (!blocked) showNotification(notice.c_str());
}

void Runtime::commit() {
    if (!dirty || path.empty() || now < nextSave) return;
    if (profile.write(path)) dirty = false;
    else {
        nextSave = now + 10000;
        tell("Profile could not be saved. Check the mods folder.");
    }
}

void Runtime::cancelActions() {
    ++inventoryRevision;
    nextParachute = 0;
    jobs.clear();
    closet.running = false;
    modShop = {};
    training = {};
    gradeAt = 0;
    funds[Pocket] = {};
    for (auto& account : funds) account.queued = account.requested = false;
    releaseAssists(true);
    previousPlace.reset();
}

void Runtime::resetEffects() {
    if (!ready || saving) return tell("Wait for free roam and for saving to finish.");
    static_cast<Toggles&>(profile) = {};
    if (renderer.suppressVignette) renderer.suppressVignette(false);
    profile.wantedLock = WantedOff;
    profile.relationship = bondPaused = false;
    profile.professional.fill(false);
    profile.effect = Normal;
    profile.bulletMultiplier = 1;
    profile.locationBanner = profile.locationName = OriginalBanners;
    profile.parachute = StoryParachute;
    profile.clock = Story;
    if (profile.weather) chooseWeather(0);
    for (auto& wallet : profile.cash) wallet.hold = wallet.restore = false;
    for (auto& account : profile.shared) account.hold = account.restore = false;
    profile.noMoneyLimit = false;
    moneyLimits.sync(false, now);
    funds = {};
    cancelActions();
    closet.result.clear();
    reveal = -1;
    appearance.requested = {};
    appearance.feedback = {};
    watchLooks = false;
    for (int who = 0; who < Leads; ++who) {
        auto& look = profile.looks[who];
        look.hold.fill(false);
        look.size = 100;
        restoreFeatures(who);
        restoreTone(who);
    }
    updateDonors(true);
    dirty = true;
    commit();
    if (!dirty || path.empty()) tell(vignetteRemovedAtLaunch ? "Locks released. Restart the game to restore screen edges." :
        "All effects off and locks released. Saved looks and shortcuts kept.");
}

void Runtime::tick(uint64_t milliseconds) {
    now = milliseconds;
    commit();
    if (!supported) {
        supported = getGameVersion() == gameVersion;
        if (!supported) return;
        if (renderer.suppressVignette) renderer.suppressVignette(profile.noVignette);
        else vignetteRemovedAtLaunch = std::ranges::all_of(edgeSettings, [](const wchar_t* key) {
            wchar_t value[2];
            return GetEnvironmentVariableW(key, value, 2) == 1 && value[0] == L'0';
        });
        systems.locate();
        heat.locate();
    }
    const bool loading = DLC::GET_IS_LOADING_SCREEN_ACTIVE() != FALSE;
    const auto clock = static_cast<uint32_t>(MISC::GET_GAME_TIMER());
    const bool newSave = (loading && !loadingSave) || clock < storyTime;
    storyTime = clock;
    if (loadingSave && !loading) readyAt = now + 850;
    loadingSave = loading;
    if (newSave) {
        appearance.requested = {};
        funds = {};
        walletRestored = {};
        checkingRestored = false;
        moneyLimits.next = 0;
    }
    moneyLimits.sync(profile.noMoneyLimit, now);
    const auto ped = PLAYER::PLAYER_PED_ID();
    const auto who = leadFor(ped);
    if (newSave || player != ped || who != lead) {
        cancelActions();
        readyAt = now + 850;
        partner = {};
        player = ped;
        lead = who;
        appearance.nextScan = 0;
        nextMoney = 0;
        if (lead >= 0) {
            const auto message = std::format("[PengBoy] {} active", names[lead]);
            logLine(message.c_str());
        }
    }
    saving = autosaveRunning() > 0;
    ready = who >= 0 && !loadingSave && now >= readyAt && !ENTITY::IS_ENTITY_DEAD(ped) && !CAM::IS_SCREEN_FADED_OUT();
    if (!saving && !CAM::IS_SCREEN_FADED_OUT()) scanActors();
    if (!appearance.donors.empty()) updateDonors();
    roaming = ready && !saving && !travel && CAM::IS_GAMEPLAY_CAM_RENDERING() &&
        !CAM::IS_SCREEN_FADING_IN() && !CAM::IS_SCREEN_FADING_OUT() && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS();
    playing = roaming && !blocked;
    if (!ready) {
        releaseAssists(true);
        return;
    }
    if (partner.valid() && (leadFor(partner) != 1 - lead || ENTITY::IS_ENTITY_DEAD(partner))) partner = {};
    releaseAssists();
    if (roaming) updatePolice(PoliceAction::Observe);
    for (int index = 0; index < Leads; ++index) {
        auto& effects = players[index];
        if (!effects.actor.valid()) continue;
        if (roaming && (profile.fedAndRested || profile.preventSkillDecay))
            training[index].refresh(index, now, profile);
        meters(effects);
        auto& shot = cannons[index];
        const bool shooting = playing && (profile.effect != Normal || profile.bulletMultiplier > 1) && PED::IS_PED_SHOOTING(effects.actor);
        if (playing && profile.effect == Cannon && !shot.fired && !shot.canceled) {
            const bool armed = WEAPON::IS_PED_ARMED(effects.actor, 4) && (index == lead || PED::GET_CURRENT_TARGET_FOR_PED(effects.actor).valid());
            if (!shot.count && (shooting || armed)) {
                static std::mt19937 random{std::random_device{}()};
                shot.shooter = effects.actor;
                shot.count = profile.bulletMultiplier;
                auto selection = shot.rounds | std::views::transform(&CannonRound::model);
                std::ranges::sample(catalog::allVehicles | std::views::transform(&Choice::key), selection.begin(), shot.count, random);
            } else if (shot.count && !shooting && !armed) shot.cancel();
        }
        updateWeapons(effects, shot, shooting);
        if (shot.fired && shot.finished == shot.count) launchVehicles(shot);
    }
    if (saving) return;
    const int size = profile.looks[lead].size;
    auto& scale = appearance.sizes[lead];
    if (size != 100 || scale.entity) scale.apply(CharacterModel::current(player), size);
    maintainVehicle();
    reputation();
    world();
    economy();
}

void Runtime::enqueue(JobType type, Model key) {
    if (!ready || saving) return tell("Wait for a playable character and for saving to finish.");
    if (jobs.size() >= 3) return tell("An action is still loading.");
    jobs.push_back({type, player, key, lead, type == JobType::GiveItem ? profile.itemQuantity : 1});
}

void Runtime::runJob() {
    if (!supported || saving) return;
    if (!ready) {
        if (watchLooks && !CAM::IS_SCREEN_FADED_OUT()) maintainLook();
        return;
    }
    const auto policy = jobs.empty() && !closet.running && !modShop.running ? parachutePolicy() : StoryParachute;
    if (policy != StoryParachute && (policy != lastParachute || now >= nextParachute)) {
        lastParachute = policy;
        nextParachute = now + 500;
        const int count = itemCount(player, parachuteItem);
        if (policy == KeepParachute && count == 0 && PED::GET_PED_PARACHUTE_STATE(player) <= 0)
            enqueue(JobType::GiveItem, parachuteItem);
        if (policy == NoParachute && count > 0 && PED::GET_PED_PARACHUTE_STATE(player) < 0 && !ENTITY::IS_ENTITY_IN_AIR(player))
            enqueue(JobType::RemoveItem, parachuteItem);
    }
    if (!jobs.empty()) {
        const Job job = jobs.front();
        jobs.pop_front();
        if (player != job.actor || lead != job.lead || leadFor(job.actor) != job.lead) return;
        switch (job.type) {
        case JobType::Spawn: spawn(job); break;
        case JobType::GiveWeapon:
        case JobType::RemoveWeapon:
        case JobType::GiveItem:
        case JobType::RemoveItem:
        case JobType::WearArmor:
        case JobType::RemoveArmor:
            inventoryBusy = true;
            changeInventory(job, policy);
            inventoryBusy = false;
            break;
        case JobType::TakeOffOutfit:
        case JobType::Headwear:
        case JobType::Eyewear:
            if (closet.running) return tell("Finish or stop the wardrobe changes first.");
            inventoryBusy = true;
            if (job.type == JobType::TakeOffOutfit) takeOffOutfit();
            else changeAccessory(job);
            inventoryBusy = false;
            break;
        case JobType::Money: pay(job); break;
        }
        return;
    }
    if (closet.running && now >= closet.next) advanceWardrobe();
    else if (modShop.running && now >= modShop.next) advanceModShop();
    else maintainLook();
}

void Runtime::releaseAssists(bool all) {
    if (all) location.reset();
    else if (location.message && !roaming && !saving) location.reset(LocationPart::Banner);
    for (auto& car : launchedVehicles)
        if (ENTITY::DOES_ENTITY_EXIST(car)) ENTITY::SET_ENTITY_AS_NO_LONGER_NEEDED(reinterpret_cast<Any>(&car));
    launchedVehicles.clear();
    if (travel) updateTravel(all);
    if (camera.checkAt && (all || saving || now >= camera.checkAt)) {
        const bool canceled = all || !canRecoverCamera();
        const bool restored = !canceled && CAM::IS_GAMEPLAY_CAM_RENDERING() &&
            (!PED::IS_PED_ON_FOOT(player) || (camera.thirdPerson ? cameraViewMode() == 0 :
                !CAM::IS_FIRST_PERSON_CAMERA_ACTIVE(TRUE, FALSE, FALSE)));
        if (restored && camera.thirdPerson) {
            cameraViewModeSet(-1);
            camera.thirdPerson = false;
            camera.checkAt = now + 150;
        } else if (canceled || restored || now >= camera.releaseAt) {
            if (camera.thirdPerson) cameraViewModeSet(-1);
            camera = {};
            if (!canceled) tell(restored ? "Gameplay camera restored." : "The view is still held. Try again after the scene ends.");
        } else camera.checkAt = now + 100;
    }
    const bool firstPerson = !all && profile.firstPerson && roaming && !camera.checkAt && PED::IS_PED_ON_FOOT(player) && canRecoverCamera();
    if (firstPerson != camera.firstPerson) {
        if (!firstPerson) cameraViewModeSet(-1);
        else if (!cameraViewModeSet(2)) {
            profile.firstPerson = false;
            dirty = true;
            tell("First person is unavailable on this build.");
        }
        camera.firstPerson = firstPerson && profile.firstPerson;
    }
    if (all) {
        if (lead >= 0 && appearance.sizes[lead].entity && leadFor(player) == lead)
            appearance.sizes[lead].apply(CharacterModel::current(player), 100);
        security.clear();
        vehicles.nearby.clear();
        vehicles.remaining = 0;
    }
    if (all || !roaming || (police.releaseAt && now >= police.releaseAt)) releaseWanted();
    if (all || !roaming) {
        nextFlow = 0;
        phase = StoryPhase::Unknown;
        police = {};
    }
    const bool together = !all && profile.bothLeads && partner.valid() && ENTITY::IS_ENTITY_VISIBLE(partner);
    for (int who = 0; who < Leads; ++who) {
        auto& effects = players[who];
        const Ped desired = all ? Ped{} : who == lead ? player : together ? partner : Ped{};
        const bool changed = effects.actor != desired;
        if (effects.shield && (changed || !profile.invincible)) {
            if (leadFor(effects.actor) == who) {
                ENTITY::SET_ENTITY_INVINCIBLE(effects.actor, FALSE);
                ENTITY::SET_ENTITY_CAN_BE_DAMAGED(effects.actor, TRUE);
            }
            effects.shield = false;
        }
        if (effects.air && (changed || !profile.air)) {
            if (leadFor(effects.actor) == who) PED::SET_PED_CONFIG_FLAG(effects.actor, 211, TRUE);
            effects.air = false;
        }
        if ((effects.staminaFlag || effects.depletion > 0.f) && (changed || !profile.stamina)) {
            if (leadFor(effects.actor) == who) {
                if (effects.staminaFlag) PED::SET_PED_CONFIG_FLAG(effects.actor, infiniteStamina, FALSE);
                if (effects.depletion > 0.f && PED::_GET_STAMINA_DEPLETION_MULTIPLIER(effects.actor) == 0.f)
                    PED::_SET_STAMINA_DEPLETION_MULTIPLIER(effects.actor, effects.depletion);
            }
            effects.staminaFlag = false;
            effects.depletion = 0.f;
        }
        if (effects.infiniteAmmo && (changed || !profile.ammo)) {
            if (leadFor(effects.actor) == who) WEAPON::_0xB97496400434A90C(effects.actor, FALSE);
            effects.infiniteAmmo = false;
            effects.nextAmmo = 0;
        }
        auto& shot = cannons[who];
        if (shot.count && !shot.canceled && (changed || !playing || profile.effect != Cannon ||
            profile.bulletMultiplier != shot.count)) shot.cancel();
        if (changed) effects = {desired};
    }
    if (boost.car.valid() && (all || boost.automatic != profile.autoNitrous || (!profile.autoNitrous && !profile.nitrous) ||
        PED::GET_VEHICLE_PED_IS_USING(player, FALSE) != boost.car)) {
        boost.release();
        nextBoost = 0;
    }
}

bool Runtime::canRecoverCamera() const {
    return ready && !saving && !STREAMING::IS_PLAYER_SWITCH_IN_PROGRESS() && !CAM::IS_SCREEN_FADING_IN() &&
        !CAM::IS_SCREEN_FADING_OUT() && !CAM::IS_INTERPOLATING_TO_SCRIPT_CAMS() && !CAM::IS_INTERPOLATING_FROM_SCRIPT_CAMS();
}

void Runtime::recoverCamera() {
    if (!canRecoverCamera()) return tell("Wait for the scene or switch to finish.");
    if (camera.checkAt) return;
    if (profile.firstPerson) {
        profile.firstPerson = false;
        dirty = true;
    }
    if (camera.firstPerson) {
        cameraViewModeSet(-1);
        camera.firstPerson = false;
    }
    if (!CAM::IS_GAMEPLAY_CAM_RENDERING()) {
        for (int generation = 0; generation < 64; ++generation) {
            for (int slot = 0; slot < 16; ++slot) {
                const int handle = (generation << 8) | slot;
                if (CAM::IS_CAM_RENDERING(handle)) CAM::SET_CAM_ACTIVE(handle, FALSE);
            }
        }
    }
    CAM::RENDER_SCRIPT_CAMS(FALSE, FALSE, 0, TRUE, FALSE, 0);
    STREAMING::CLEAR_FOCUS();
    camera.thirdPerson = PED::IS_PED_ON_FOOT(player) && cameraViewModeSet(0);
    camera.checkAt = now + 150;
    camera.releaseAt = now + 2200;
    tell("Returning to the gameplay camera.");
}

StoryPhase Runtime::storyPhase() {
    if (!roaming) return StoryPhase::Unknown;
    if (now >= nextFlow) {
        VhFlow flow{};
        phase = StoryPhase::Unknown;
        if (getFlowState(&flow) && flow.running && !flow.busy)
            phase = flow.ticking ? StoryPhase::FreeRoam : StoryPhase::Mission;
        nextFlow = now + 350;
    }
    return phase;
}

ParachuteMode Runtime::parachutePolicy() {
    if (!roaming) return StoryParachute;
    if (profile.parachute != SoftNoParachute) return static_cast<ParachuteMode>(profile.parachute);
    switch (storyPhase()) {
    case StoryPhase::Mission: return KeepParachute;
    case StoryPhase::FreeRoam: return NoParachute;
    default: return StoryParachute;
    }
}

void Runtime::meters(PlayerEffects& effects) {
    const auto actor = effects.actor;
    if (profile.invincible && ENTITY::GET_ENTITY_CAN_BE_DAMAGED(actor)) {
        ENTITY::SET_ENTITY_INVINCIBLE(actor, TRUE);
        ENTITY::SET_ENTITY_CAN_BE_DAMAGED(actor, FALSE);
        effects.shield = true;
    }
    if (profile.health) {
        const int current = ENTITY::GET_ENTITY_HEALTH(actor);
        const int maximum = ENTITY::GET_ENTITY_MAX_HEALTH(actor, FALSE);
        if (current > 0 && maximum > current)
            ENTITY::SET_ENTITY_HEALTH(actor, maximum, Entity{}, FALSE, FALSE);
    }
    if (profile.stamina) {
        if (!PED::GET_PED_CONFIG_FLAG(actor, infiniteStamina)) {
            PED::SET_PED_CONFIG_FLAG(actor, infiniteStamina, TRUE);
            effects.staminaFlag = true;
        }
        const float depletion = PED::_GET_STAMINA_DEPLETION_MULTIPLIER(actor);
        if (depletion > 0.f) {
            effects.depletion = depletion;
            PED::_SET_STAMINA_DEPLETION_MULTIPLIER(actor, 0.f);
        }
        const float maximum = PED::_GET_PED_MAX_STAMINA(actor);
        if (maximum > PED::_GET_PED_STAMINA(actor)) PED::_RESTORE_PED_STAMINA(actor, maximum);
    }
    if (now >= effects.nextMeter) {
        effects.nextMeter = now + 75;
        if (profile.air && PED::GET_PED_CONFIG_FLAG(actor, 211)) {
            PED::SET_PED_CONFIG_FLAG(actor, 211, FALSE);
            effects.air = true;
        }
        if (profile.focus && PLAYER::IS_SPECIAL_ABILITY_ENABLED(actor, 0))
            PLAYER::VI_CHARGE_SPECIAL_ABILITY(actor, 0, 100.f, TRUE, FALSE);
    }
}

void Runtime::setRelationship(bool level) {
    const int goal = profile.points;
    uintptr_t relationship = 0;
    struct Bounds { int upper, lower; } bounds{};
    unsigned char blockedByStory = 0;
    const auto base = reinterpret_cast<uintptr_t>(getGameBase());
    const bool limits = base && memRead(reinterpret_cast<void*>(base + 0x0a94b7a8), &relationship, sizeof relationship) &&
        relationship > 65535 && memRead(reinterpret_cast<void*>(relationship + 0x188), &bounds, sizeof bounds) &&
        memRead(reinterpret_cast<void*>(relationship + 0x191), &blockedByStory, 1) &&
        bounds.lower >= 0 && bounds.upper <= 100 && bounds.lower <= bounds.upper && blockedByStory <= 1;
    bondPaused = limits && blockedByStory;
    if (bondPaused) return;
    if (limits && goal > bounds.upper) vh::invoke<void>(0x1801667a89fc9fd1ULL);
    if (limits && goal < bounds.lower) vh::invoke<void>(0x415cce4d7fd22084ULL);
    if (level) vh::invoke<void>(0x3f29bc097139e9e0ULL, intendedGrade);
    else PLAYER::VI_SET_LEADS_RELATIONSHIP_VALUE(goal, 0);
    if (limits && goal < bounds.lower) vh::invoke<void>(0x2a5fb5ebf1cd7145ULL, bounds.lower);
    if (limits && goal > bounds.upper) vh::invoke<void>(0xb73a05abff4ed420ULL, bounds.upper);
}

void Runtime::reputation() {
    if (gradeAt && now >= gradeAt) {
        gradeAt = 0;
        if (profile.relationship) {
            const auto points = PLAYER::VI_GET_LEADS_RELATIONSHIP_VALUE();
            if (std::isfinite(points) && std::abs(points - static_cast<float>(profile.points)) < .51f)
                setRelationship(true);
        }
    }
    if (now < nextStats || (!blocked && !profile.relationship && !profile.professional[0] && !profile.professional[1])) return;
    nextStats = now + 1200;
    const float points = PLAYER::VI_GET_LEADS_RELATIONSHIP_VALUE();
    if (std::isfinite(points) && points >= 0 && points <= 100) {
        livePoints = static_cast<int>(std::round(points));
        if (profile.relationship) {
            const int goal = profile.points;
            intendedGrade = goal < 21 ? 0 : goal < 61 ? 1 : goal < 86 ? 2 : 3;
            if (livePoints != goal || vh::invoke<int>(0x079cc8acd422f8fdULL) != intendedGrade) {
                setRelationship(false);
                if (!bondPaused) gradeAt = now + 275;
            } else bondPaused = false;
        }
    }
    for (int i = 0; i < Leads; ++i) {
        const auto who = reputations[i];
        grade[i] = vh::invoke<int>(0x6FD083FFCF8D1155ULL, who);
        if (!profile.professional[i]) continue;
        if (vh::invoke<int>(0x8E7E5529D775CC9FULL, who) != 0)
            vh::invoke<void>(0xB99BA0E3611EFFBBULL, who, 0);
        const auto& target = tempers[profile.temper[i]];
        if (grade[i] != target.grade) vh::invoke<void>(0x4FA3A918D3A62600ULL, who, target.score);
    }
}

void Runtime::applyTime(int minuteOfDay) {
    if (!ready) return;
    CLOCK::SET_CLOCK_TIME(minuteOfDay / 60, minuteOfDay % 60, 0, FALSE);
    nextTime = now + 1000;
}

void Runtime::chooseWeather(Key id) {
    if (!ready) return;
    if (id) MISC::SET_WEATHER_TYPE(id, TRUE, TRUE, FALSE, 0.f, 2, FALSE);
    else MISC::CLEAR_WEATHER_TYPE_PERSIST();
    profile.weather = id;
    nextWeather = now + 4000;
    dirty = true;
}

void LocationHud::reset(LocationPart part) {
    if (part != LocationPart::Name) {
        if (message) TASK::VI_CLEAR_HUD_MESSAGE(0, message);
        message = previousDistrict = 0;
        nextBanner = 0;
    }
    if (part != LocationPart::Banner) previousArea = 0;
    if (part == LocationPart::Both) base = 0;
    next = 0;
    unavailable = false;
}

void Runtime::world() {
    const int bannerMode = now >= location.nextBanner ? profile.locationBanner : OriginalBanners;
    const int nameMode = profile.locationName;
    if ((bannerMode || nameMode) && roaming && !location.unavailable && now >= location.next) {
        District here;
        bool available = location.poll(here, bannerMode);
        if (available) {
            const bool changed = bannerMode && here.key != location.previousDistrict;
            if (location.message && (changed || (bannerMode == Always && (!here.showing || here.occupied))))
                location.reset(LocationPart::Banner);
            const bool revisit = bannerMode == OnEntry && changed && here.discovered;
            const bool post = here.key && here.name && !here.occupied && (revisit || (bannerMode == Always && !location.message));
            int nameDuration = 0;
            if (here.area) {
                if (nameMode == OnEntry && here.area != location.previousArea && here.nameTime < 3000) nameDuration = 3000;
                if (nameMode == Always && here.nameTime < 650) nameDuration = 1100;
            }
            if (post || nameDuration) available = location.show(here, post ? bannerMode : OriginalBanners, nameDuration);
            location.next = now + 100;
            if (post && bannerMode == Always) location.nextBanner = now + (location.message ? 250 : 1000);
            if (bannerMode) location.previousDistrict = here.key;
            location.previousArea = here.area;
        }
        if (!available) {
            location.reset();
            location.unavailable = true;
            logLine("[PengBoy] Location HUD unavailable. Using the game's normal notices.");
            tell("Location controls unavailable on this build.");
        }
    }
    if (profile.clock != Story && now >= nextTime && (profile.clock != Local || storyPhase() == StoryPhase::FreeRoam)) {
        nextTime = now + 1000;
        SYSTEMTIME local{};
        GetLocalTime(&local);
        const int desired = profile.clock == Local ? local.wHour * 60 + local.wMinute : profile.minute;
        if (CLOCK::GET_CLOCK_HOURS() * 60 + CLOCK::GET_CLOCK_MINUTES() != desired) applyTime(desired);
    }
    if (profile.weather && now >= nextWeather) {
        nextWeather = now + 4000;
        if (MISC::GET_PREV_WEATHER_TYPE_HASH_NAME() != profile.weather && MISC::GET_NEXT_WEATHER_TYPE_HASH_NAME() != profile.weather)
            MISC::SET_WEATHER_TYPE(profile.weather, TRUE, TRUE, FALSE, 0.f, 2, FALSE);
    }
    if (reveal < 0) return;
    const auto start = std::chrono::steady_clock::now();
    for (int step = 0; step < 1024 && reveal < mapWidth * mapHeight; ++step, ++reveal) {
        if (step % 32 == 0 && std::chrono::steady_clock::now() - start >= std::chrono::milliseconds(1)) break;
        const float x = static_cast<float>(-10500 + (reveal % mapWidth) * 25);
        const float y = static_cast<float>(-8700 + (reveal / mapWidth) * 25);
        HUD::SET_MINIMAP_FOW_REVEAL_COORDINATE({x, y, 0.f}, 0x36548962);
    }
    if (reveal == mapWidth * mapHeight) {
        reveal = -1;
        MAP::_SET_MINIMAP_FOW_SHOULD_UPDATE(TRUE, 0x36548962);
        tell("Map sweep complete. Check the pause map.");
    }
}

namespace {
void restockWeapon(Ped actor, Key weapon, bool equipped, const VhAmmo* record) {
    Key type = 0;
    if (equipped) {
        const auto object = WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(actor, 0);
        if (object.valid()) type = WEAPON::_GET_CURRENT_PED_WEAPON_AMMO_TYPE(actor, object);
    }
    if (!type) type = WEAPON::GET_PED_AMMO_TYPE_FROM_WEAPON(actor, weapon);
    if (!type) type = WEAPON::_GET_AMMO_RECOMMENDED_TYPE_FOR_WEAPON(weapon);
    const bool magazine = record && record->magazineSize > 0 && record->magazineSize <= 1000;
    if (!type && !magazine) return;

    alignas(16) int capacity[4]{};
    WEAPON::GET_MAX_AMMO(actor, reinterpret_cast<Any>(capacity), weapon);
    int target = capacity[0];
    if (target <= 0) {
        if (magazine) target = record->rounds + record->magazineSize * 4;
        else if (WEAPON::_IS_WEAPON_THROWABLE(weapon)) target = 4;
        else target = WEAPON::GET_MAX_AMMO_IN_CLIP(actor, weapon) * 4;
    }
    if (target <= 0 || target > 100000) return;
    if (record && record->rounds >= 0 && record->total >= record->rounds && record->total < target)
        pedAmmoSet(actor, weapon, record->rounds, target);
    if (type && WEAPON::GET_PED_AMMO_BY_TYPE(actor, type) < target)
        WEAPON::SET_PED_AMMO_BY_TYPE(actor, type, target, 0);
}
}

void Runtime::updateWeapons(PlayerEffects& effects, CannonShot& shot, bool shooting) {
    if (!shooting) effects.firing = false;
    const bool fired = shooting && (profile.effect == Normal || now >= effects.nextShot);
    const bool refill = profile.ammo && now >= effects.nextAmmo;
    if (!refill && !fired) return;

    const auto shooter = effects.actor;
    alignas(16) uint64_t current[2]{};
    WEAPON::GET_CURRENT_PED_WEAPON(shooter, reinterpret_cast<Any>(current), 0, FALSE);
    const auto weapon = static_cast<Key>(current[0]);
    VhAmmo ammo[32]{};
    constexpr int capacity = static_cast<int>(std::size(ammo));
    const int count = std::clamp(pedAmmo(shooter, ammo, capacity), 0, capacity);
    const std::span<const VhAmmo> carried(ammo, count);
    const auto equipped = std::ranges::find(carried, weapon, &VhAmmo::weapon);
    if (refill) {
        effects.nextAmmo = now + 200;
        if (!_UNNAMED::_0xBA8D5AFA8221D032(shooter)) {
            WEAPON::_0xB97496400434A90C(shooter, TRUE);
            effects.infiniteAmmo = _UNNAMED::_0xBA8D5AFA8221D032(shooter) != FALSE;
        }
        if (weapon) restockWeapon(shooter, weapon, true, equipped == carried.end() ? nullptr : &*equipped);
        for (const auto& gun : carried) {
            if (gun.weapon && gun.weapon != weapon) restockWeapon(shooter, gun.weapon, false, &gun);
        }
        for (const auto& item : catalog::weapons) {
            if (std::string_view(item.group) != "Thrown" || item.key == weapon) continue;
            const auto key = static_cast<Key>(item.key);
            if (std::ranges::find(carried, key, &VhAmmo::weapon) == carried.end() && WEAPON::IS_PED_CARRYING_WEAPON(shooter, key))
                restockWeapon(shooter, key, false, nullptr);
        }
    }
    if (!fired) return;
    const int rounds = equipped != carried.end() && equipped->magazineSize > 0 ? equipped->rounds : -1;
    const float age = rounds < 0 ? PED::TIME_SINCE_PED_LAST_SHOT(shooter) : 0.f;
    const bool nextRound = rounds < 0 ? age < effects.shotAge : rounds < effects.rounds;
    const bool repeat = effects.firing && effects.weapon == weapon && !nextRound;
    effects.weapon = weapon;
    effects.rounds = rounds;
    effects.shotAge = age;
    effects.firing = true;
    if (!repeat) funBullet(effects, shot);
}

void Runtime::funBullet(PlayerEffects& effects, CannonShot& shot) {
    const auto shooter = effects.actor;
    const auto weapon = effects.weapon;
    const bool plain = profile.effect == Normal;
    const bool cannon = profile.effect == Cannon;
    if (plain && (!weapon || WEAPON::_IS_WEAPON_THROWABLE(weapon))) return;
    if (cannon && (!shot.count || shot.canceled || shot.fired)) return;
    Vector3 from{}, direction{};
    float reach = 1000.f;
    if (shooter == player) {
        from = CAM::GET_FINAL_RENDERED_CAM_COORD();
        const auto rotation = CAM::GET_FINAL_RENDERED_CAM_ROT(2);
        const float horizontal = std::cos(rotation.x);
        direction = {-std::sin(rotation.z) * horizontal, std::cos(rotation.z) * horizontal, std::sin(rotation.x)};
    } else {
        const auto enemy = PED::GET_CURRENT_TARGET_FOR_PED(shooter);
        if (!enemy.valid() || enemy == player || enemy == shooter || !ENTITY::DOES_ENTITY_EXIST(enemy) ||
            ENTITY::IS_ENTITY_DEAD(enemy) || leadFor(enemy) >= 0) return;
        from = ENTITY::GET_ENTITY_COORDS(shooter, TRUE);
        from.z += .55f;
        const auto aim = ENTITY::GET_ENTITY_COORDS(enemy, TRUE);
        const float x = aim.x - from.x, y = aim.y - from.y, z = aim.z - from.z;
        const float distance = std::hypot(x, y, z);
        if (!(distance > (cannon || plain ? 0.f : profile.distance) && distance < 1000.f)) return;
        direction = {x / distance, y / distance, z / distance};
        reach = distance + 1.f;
    }
    const Vector3 to{from.x + reach * direction.x, from.y + reach * direction.y, from.z + reach * direction.z};
    const int ray = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from, to, -1, shooter, 0);
    alignas(16) uint64_t found[2]{};
    alignas(16) Vector3 hit{}, normal{};
    alignas(16) Entity target{};
    const auto state = vh::invoke<uint32_t>(0xAEF704E212175383ULL, ray, found, &hit, &normal, &target, FALSE);
    const bool landed = state == 2 && (found[0] & 0xff);
    if (cannon) {
        const auto gun = WEAPON::GET_CURRENT_PED_WEAPON_ENTITY_INDEX(shooter, 0);
        if (gun.valid() && ENTITY::DOES_ENTITY_EXIST(gun)) shot.origin = ENTITY::GET_ENTITY_COORDS(gun, TRUE);
        else {
            shot.origin = ENTITY::GET_ENTITY_COORDS(shooter, TRUE);
            shot.origin.z += .55f;
        }
        shot.target = landed ? hit : to;
        const float ahead = (shot.target.x - shot.origin.x) * direction.x + (shot.target.y - shot.origin.y) * direction.y +
            (shot.target.z - shot.origin.z) * direction.z;
        if (!(ahead > .01f)) shot.target = to;
        shot.fired = true;
    } else if (!plain) {
        if (!landed) return;
        const auto p = ENTITY::GET_ENTITY_COORDS(player, TRUE);
        const auto distance = std::hypot(hit.x - p.x, hit.y - p.y, hit.z - p.z);
        const float safe = profile.distance + (profile.effect == Airstrike ? 4.5f : 0.f);
        if (!std::isfinite(distance) || distance <= safe) return;
        if (shooter != player && (target == player || target == shooter ||
            std::hypot(hit.x - from.x, hit.y - from.y, hit.z - from.z) <= safe)) return;
    }
    if (plain && shooter != player && (target == player || target == shooter)) return;
    if (profile.effect == DeletePeople) {
        if (!target.valid() || target == player || !ENTITY::DOES_ENTITY_EXIST(target) ||
            !ENTITY::IS_ENTITY_A_PED(target) || PED::IS_PED_A_PLAYER(target) ||
            ENTITY::IS_ENTITY_A_MISSION_ENTITY(target) || leadFor(target) >= 0) return;
        const auto population = ENTITY::GET_ENTITY_POPULATION_TYPE(target);
        if (population < 1 || population > 5) return;
    }
    const int shots = profile.bulletMultiplier;
    if (shots > 1 && weapon) {
        const Vector3 start = !landed ? (cannon ? shot.origin : from) : Vector3{hit.x - direction.x * .6f, hit.y - direction.y * .6f, hit.z - direction.z * .6f};
        const Vector3 end = !landed ? to : Vector3{hit.x + direction.x * 1.2f, hit.y + direction.y * 1.2f, hit.z + direction.z * 1.2f};
        const auto round = std::ranges::find(catalog::rounds, weapon, &WeaponDamage::weapon);
        const int damage = round == std::end(catalog::rounds) ? 23 : round->damage;
        for (int i = 1; i < shots; ++i)
            MISC::SHOOT_SINGLE_BULLET_BETWEEN_COORDS(start, end, damage, TRUE, weapon, shooter, TRUE, 300.f, FALSE);
    }
    if (plain) return;
    effects.nextShot = now + (cannon ? std::max(1200, profile.delay) : profile.delay);
    if (cannon) return;
    if (profile.effect == DeletePeople) {
        ENTITY::SET_ENTITY_AS_MISSION_ENTITY(target, TRUE, TRUE);
        PED::DELETE_PED(reinterpret_cast<Any>(&target));
    } else if (profile.effect == Airstrike) {
        for (int i = 0; i < shots; ++i) {
            for (auto [x, y] : {std::pair{0.f, 0.f}, {4.5f, 0.f}, {-4.5f, 0.f}, {0.f, 4.5f}, {0.f, -4.5f}})
                FIRE::ADD_EXPLOSION({hit.x + x, hit.y + y, hit.z + .3f}, 0, 1.25f, TRUE, FALSE, .5f);
        }
    } else {
        const int kind = profile.effect == Fire ? 2 : profile.effect == Water ? 10 : profile.effect == Firework ? 21 : 0;
        for (int i = 0; i < shots; ++i)
            FIRE::ADD_EXPLOSION(hit, kind, 1.f, TRUE, FALSE, .2f);
    }
}
}
