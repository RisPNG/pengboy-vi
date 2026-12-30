#include "engine.hpp"
#include "menu.hpp"
#include "skin.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <format>
#include <future>
#include <numbers>
#include <semaphore>
#include <stdexcept>
#include <thread>

using namespace victory;
namespace fs = std::filesystem;

#define REQUIRE(expr) do { if (!(expr)) throw std::runtime_error(std::string("Line ") + std::to_string(__LINE__) + " failed: " #expr); } while (false)

bool victory::ModShop::inspect() {
    ++scene.shopChecks;
    if (!scene.shopReady) return false;
    locked.clear();
    checked = 2;
    if ((scene.livery & forSale) != forSale) locked.push_back({0x5fd19d8e, scene.livery});
    if ((scene.wheels & forSale) != forSale) locked.push_back({0x35651bec, scene.wheels});
    return true;
}

bool victory::ModShop::openStock() const {
    REQUIRE(scene.shopReady && !scene.saving && !scene.flowBusy);
    for (auto part : locked) {
        ++scene.shopChanges;
        if (part.key == 0x5fd19d8e) scene.livery = part.flags | forSale;
        else if (part.key == 0x35651bec && !scene.keepWheelsLocked) scene.wheels = part.flags | forSale;
    }
    return true;
}

bool victory::LocationHud::poll(District& here, int bannerMode) {
    ++scene.districtReads;
    if (!scene.hudAvailable) return false;
    here = {bannerMode ? scene.district : 0, scene.area ? scene.area : scene.district, scene.areaTime,
        1, 2, scene.discovered, message && message == scene.districtMessage, scene.otherBanner};
    return true;
}

bool victory::LocationHud::show(const District& here, int bannerMode, int nameDuration) {
    if (nameDuration) {
        REQUIRE(here.area && scene.areaTime == here.nameTime && nameDuration > scene.areaTime);
        ++scene.nameRefreshes;
        scene.areaTime = nameDuration;
    }
    if (!bannerMode) return true;
    REQUIRE(here.key && here.key == scene.district && here.name == 1 && here.subtitle == 2);
    REQUIRE(!scene.otherBanner && (bannerMode != Always || !scene.districtMessage));
    if (!scene.bannerAllowed) return true;
    message = scene.districtMessage = ++scene.logos;
    scene.pinned = bannerMode == Always;
    scene.lastBanner = here.key;
    return true;
}

int victory::addInventoryItems(Ped who, const Key* items, int count) {
    REQUIRE(who.a == scene.player);
    REQUIRE(count > 0 && count <= Profile::maxQuantity);
    ++scene.grants;
    if (scene.transaction) return scene.transaction;
    if (items[0] == 0x63eebfa8 || items[0] == 0xaa9decef) {
        scene.records[30] = {31, items[0], who.a == 1 ? 4u : 5u};
        return 0;
    }
    if (items[0] == parachuteItem) {
        REQUIRE(count == 1);
        const auto slot = static_cast<Key>(who.a + 24);
        scene.records[slot] = {slot + 1, parachuteItem, static_cast<Key>(who.a + 1), false, 1, 0xc4de1c03};
        return 0;
    }
    for (int i = 0; i < count; ++i) {
        if (std::ranges::find(catalog::items, items[i], &Choice::key) == catalog::items.end())
            REQUIRE(!itemCount(who, items[i]));
        scene.owned[scene.items++] = items[i];
    }
    return 0;
}

BankResult victory::changeChecking(int64_t amount) {
    if (!scene.checkingOpen) return BankResult::NotReady;
    if (!scene.paid || amount < -scene.balances[Checking]) return BankResult::Declined;
    ++scene.payCalls;
    scene.lastTransaction = amount;
    if (scene.recordPayment) scene.balances[Checking] += amount;
    return BankResult::Submitted;
}

static Actor leadActor(int who) {
    Actor a;
    a.model = models[who];
    for (int part = 0; part < Parts; ++part) {
        const Piece base{Key((part << 8) + who + 1), 0x44e21c90U, who ? 0xff0f0401U : 0xff0f0411U};
        auto& worn = a.worn[a.count++];
        worn = {base.item, categories[part], {}, 1};
        std::memcpy(worn.key, &base, 12);
    }
    a.worn[a.count++] = {0x3421, 0x112233, {}, 0};
    const auto& c = catalog::controls.front();
    a.controls = 2;
    a.shape[0] = {c.more, .42f};
    a.shape[1] = {c.less, 0.f};
    return a;
}

static bool wearing(const Actor& actor, Key item) {
    return std::any_of(actor.worn, actor.worn + actor.count, [item](const auto& worn) { return worn.item == item; });
}

static void advance(Runtime& game, int frames, uint64_t interval = 100) {
    for (int i = 0; i < frames; ++i) {
        game.tick(game.now + interval);
        game.runJob();
    }
}

static Runtime start() {
    scene = Scene{};
    scene.actors[1] = leadActor(Jason);
    scene.actors[2] = leadActor(Lucia);
    Runtime game;
    advance(game, 11);
    REQUIRE(game.ready && game.lead == Jason && game.player.a == 1);
    REQUIRE(!scene.healed && !scene.equips && !scene.payCalls && !scene.map && !scene.grants);
    return game;
}

static void appearance(const fs::path& folder) {
    Runtime game = start();
    game.blocked = true;
    advance(game, 5);
    const auto& c = catalog::controls.front();
    REQUIRE(game.profile.looks[Jason].shape.at(c.more) == 420);
    scene.actors[1].controls = 1;
    game.adjust(Jason, c, -700);
    advance(game, 6);
    REQUIRE(scene.actors[1].shape[0].value == .42f);
    scene.actors[1].controls = 2;
    advance(game, 6);
    game.adjust(Jason, c, -700);
    game.profile.looks[Jason].hold[BodyLock] = true;
    game.setPart(Jason, Hair, 0x0207);
    game.profile.looks[Jason].hold[HairLock] = true;
    game.setPart(Lucia, Head, 0x0008);
    game.setPart(Lucia, Hair, 0x0208);
    game.setPart(Lucia, Dye, 0x0308);
    game.setPart(Lucia, ToneSlot, 0x0108);
    auto& look = game.profile.looks[Lucia];
    look.hold.fill(true);
    look.shape[c.more] = 680;
    game.blocked = false;
    advance(game, 55);
    REQUIRE(wearing(scene.actors[1], 0x0207));
    REQUIRE(wearing(scene.actors[1], 1));
    REQUIRE(!wearing(scene.actors[1], 0x0201));
    REQUIRE(wearing(scene.actors[2], 0x0008) && wearing(scene.actors[2], 0x0208));
    REQUIRE(wearing(scene.actors[2], 0x0108) && wearing(scene.actors[2], 0x0308));
    REQUIRE(wearing(scene.actors[1], 0x3421) && wearing(scene.actors[2], 0x3421));
    REQUIRE(scene.actors[1].count == 5 && scene.actors[2].count == 5);
    REQUIRE(scene.actors[1].shape[0].value == 0.f && scene.actors[1].shape[1].value == .28f);
    REQUIRE(scene.actors[2].shape[0].value == .68f && scene.actors[2].shape[1].value == 0.f);
    REQUIRE(scene.equips == 5 && scene.removes == 5);
    advance(game, 45);
    REQUIRE(scene.equips == 5 && scene.removes == 5);
    scene.player = 2;
    scene.actors[2] = leadActor(Lucia);
    scene.changed = 2;
    scene.actors[3] = leadActor(Lucia);
    scene.actors[4] = leadActor(Jason);
    scene.actors[4].model = 0x500;
    scene.actors[3].worn[4].item = 0x2422;
    advance(game, 89);
    REQUIRE(wearing(scene.actors[3], 0x0208) && wearing(scene.actors[3], 0x2422));
    REQUIRE(scene.actors[3].count == 5 && scene.actors[4].count == 5);
    REQUIRE(!wearing(scene.actors[4], 0x0207));
    REQUIRE(wearing(scene.actors[2], 0x0208));
    const auto count = scene.equips;
    scene.actors[2] = leadActor(Lucia);
    scene.saving = true;
    advance(game, 35);
    REQUIRE(scene.equips == count);
    scene.saving = false;
    advance(game, 43);
    REQUIRE(wearing(scene.actors[2], 0x0208));
    const auto file = folder / "look.ini";
    REQUIRE(game.profile.write(file));
    const Profile saved = Profile::read(file);
    auto restart = start();
    restart.profile = saved;
    advance(restart, 60);
    REQUIRE(wearing(scene.actors[2], 0x0208));
    REQUIRE(wearing(scene.actors[1], 0x0207));
    restart.applyLook(Jason, HairLock, true);
    advance(restart, 24);
    REQUIRE(wearing(scene.actors[1], 0x0201) && restart.profile.looks[Jason].hold[HairLock]);
    scene.declineEquip = true;
    restart.setPart(Jason, Head, 0x000d);
    advance(restart, 100);
    REQUIRE(wearing(scene.actors[1], 1) && !restart.appearance.requested[Jason][FaceLock]);
    const auto after = scene.equips;
    advance(restart, 33);
    REQUIRE(after == scene.equips);
}


static void repeatedScenes(const fs::path& folder, bool dressed) {
    auto game = start();
    const auto& slider = catalog::controls.front();
    for (int i = Jason; i <= Lucia; ++i) {
        game.setPart(i, Hair, i == Jason ? 0x207 : 0xf2dd4d8dU);
        game.setPart(i, Dye, i == Jason ? 0x307 : 0x09002d44U);
        auto& look = game.profile.looks[i];
        look.shape[slider.more] = i == Jason ? -280 : 680;
        look.hold[HairLock] = look.hold[BodyLock] = true;
        if (dressed) {
            const Key fit = i == Jason ? 0xff0f0411 : 0xff0f0401;
            const Key top = i == Jason ? 0x750001 : 0x750004;
            look.clothing = {{0x1b3e549c, {top, 0x44e21c90, fit}}, {0x1d4c528a, {top + 1, 0x44e21c90, fit}}};
            look.hold[ClothingLock] = true;
        }
    }
    const auto file = folder / (dressed ? "clothing-scenes.ini" : "scenes.ini");
    REQUIRE(game.profile.write(file));
    const auto wanted = game.profile;
    unsigned missed = 0;
    uint64_t longest = 0;
    for (int n = 0; n < 240; ++n) {
        if (n && n % 40 == 0) {
            game = start();
            game.profile = Profile::read(file);
            REQUIRE(game.profile == wanted);
        }
        const int lead = n % 2;
        const int doubleId = 3;
        scene.blackout = true;
        scene.player = lead + 1;
        advance(game, 8, 33);
        scene.blackout = false;
        scene.actors[lead + 1] = leadActor(lead);
        scene.actors[doubleId] = leadActor(lead);
        const Key uniform = 0x10000 + n;
        scene.actors[doubleId].worn[4].item = uniform;
        const Piece temporary{lead == Jason ? 0x750004u : 0x750001u, 0x39167, lead == Jason ? 0xff0f0411u : 0xff0f0401u};
        if (dressed) {
            REQUIRE(pedWornEquip({static_cast<uint64_t>(lead + 1)}, reinterpret_cast<const uint8_t*>(&temporary)));
            REQUIRE(pedWornEquip({doubleId}, reinterpret_cast<const uint8_t*>(&temporary)));
        }
        scene.actors[4] = leadActor(lead);
        scene.actors[4].model = 0xeded;
        scene.changed = doubleId;
        scene.saving = true;
        const int before = scene.equips;
        advance(game, 10, 33);
        REQUIRE(scene.equips == before);
        scene.saving = false;
        const auto startAt = game.now;
        const auto matched = [&](int id) {
            const auto& actor = scene.actors[id];
            const auto& look = wanted.looks[lead];
            return wearing(actor, look.parts[Hair].item) && wearing(actor, look.parts[Dye].item)
                && static_cast<size_t>(actor.count) == 5 + look.clothing.size()
                && std::ranges::all_of(look.clothing, [&](const auto& item) { return wearing(actor, item.key.item); })
                && !wearing(actor, temporary.item) && (actor.shape[0].value - actor.shape[1].value == (lead == Jason ? -.28f : .68f));
        };
        int frame = 0;
        while ((!matched(lead + 1) || !matched(doubleId)) && frame < 120) {
            advance(game, 1, 33);
            ++frame;
        }
        longest = std::max(longest, game.now - startAt);
        if (!matched(lead + 1) || !matched(doubleId)) ++missed;
        REQUIRE(wearing(scene.actors[doubleId], uniform));
        REQUIRE(!wearing(scene.actors[4], wanted.looks[lead].parts[Hair].item));
        REQUIRE(!scene.payCalls && !scene.grants && !scene.map);
        advance(game, 8, 33);
    }
    std::printf("240 redresses %s clothing lock / missed %u / longest %llu simulated ms\n", dressed ? "with" : "without", missed, longest);
    REQUIRE(missed == 0);
}

static void persistence(const fs::path& folder) {
    Profile initial;
    initial.looks[Lucia].parts[Hair] = {0xf2dd4d8dU, 0x44e21c90U, 0xff0f0401U};
    initial.looks[Jason].shape[catalog::controls.front().more] = -620;
    initial.looks[Lucia].hold[HairLock] = true;
    initial.looks[Lucia].donor = 0xc109b0fcfa934ae2ULL;
    initial.looks[Lucia].strength = 65;
    initial.looks[Lucia].shade = 20;
    initial.looks[Jason].shade = -15;
    initial.looks[Jason].hold[ToneLock] = true;
    initial.cash[Jason] = {4500, true, true};
    initial.shared[1] = {453357, true, true};
    initial.noMoneyLimit = true;
    initial.bindings.emplace(0x241, "repair");
    initial.professional = {false, true};
    initial.health = initial.ammo = initial.focus = initial.stamina = initial.fuel = true;
    initial.air = initial.autoNitrous = initial.nitrous = initial.speedometer = true;
    initial.speedUnit = 2;
    initial.speedCorner = 1;
    initial.vehicle = catalog::vehicles[0].key;
    initial.weather = static_cast<Key>(catalog::weather[0].key);
    initial.clock = Local;
    initial.effect = Water;
    const auto file = folder / "sub folder" / "profile.ini";
    REQUIRE(initial.write(file));
    REQUIRE(Profile::read(file) == initial);
    REQUIRE(!fs::exists(file.string() + ".tmp"));
    std::ofstream(file) << "health=0\nstamina=1\nclock=9\neffect=88\nvehicle=deadbeef\nLucia.Hair=ff de ad\nLucia.cash=-400\n";
    const auto checked = Profile::read(file);
    REQUIRE(checked.stamina && !checked.health && checked.clock == Story && checked.effect == Normal);
    REQUIRE(!checked.vehicle && !checked.looks[Lucia].parts[Hair].item && checked.cash[Lucia].target < 0);
    std::ofstream(file) << "Jason.cash.hold=1\nStash.hold=1\nBuckMe.hold=1\nLucia.cash=0\nLucia.cash.hold=1\n";
    const auto empty = Profile::read(file);
    REQUIRE(!empty.cash[Jason].hold && !empty.shared[0].hold && !empty.shared[1].hold);
    REQUIRE(empty.cash[Lucia].target == 0 && empty.cash[Lucia].hold);
    std::ofstream(file) << "BuckMe=3000\nBuckMe.hold=1\nJason.cash=1000000000\nJason.cash.hold=1\nJason.cash.restore=1\n";
    const auto legacy = Profile::read(file);
    REQUIRE(legacy.shared[Checking - 1].target == 3000 && !legacy.shared[Checking - 1].hold);
    REQUIRE(legacy.cash[Jason] == Balance{});

    std::ofstream(file) << "Lucia.features=abc123\nLucia.Face=144e6ee3 44e21c90 ff0f0401\nLucia.lock.Face=1\n";
    const auto invalidFace = Profile::read(file);
    REQUIRE(!invalidFace.looks[Lucia].hold[FaceLock] && !invalidFace.looks[Lucia].parts[Head].item);
    std::ofstream(file) << "Lucia.size=999\nJason.size=90\nLucia.slot.strength=100\nLucia.slot.size=130\n";
    const auto partial = Profile::read(file);
    REQUIRE(!partial.savedLooks[Lucia][0] && partial.looks[Lucia].size == 100 && partial.looks[Jason].size == 100);
}

static void metersAndWorld() {
    auto game = start();
    auto& p = game.profile;
    p.health = p.stamina = p.focus = p.ammo = p.fuel = true;
    p.air = p.nitrous = p.speedometer = true;
    scene.ammo = {0x1122, 5, 2, 3};
    scene.car = 10;
    p.points = 93;
    p.relationship = true;
    p.professional[Lucia] = true;
    p.minute = 345;
    p.clock = Fixed;
    game.chooseWeather(static_cast<Key>(catalog::weather[2].key));
    advance(game, 30);
    REQUIRE(scene.health == scene.maximum && scene.healed == 1);
    REQUIRE(!scene.drowning && scene.vehicles[10].refills > 2 && scene.vehicles[10].overrides == 1 && scene.vehicles[10].capacity == 100.f);
    Menu hud(game, GetModuleHandleW(nullptr));
    hud.frame();
    REQUIRE(scene.labels && std::string(scene.captions[0]) == "72 km/h");
    p.speedUnit = 2;
    hud.frame();
    REQUIRE(scene.labels == 2 && std::string(scene.captions[1]) == "72 km/h    45 mph");
    p.air = p.nitrous = false;
    advance(game, 4);
    REQUIRE(scene.drowning && scene.vehicles[10].capacity == 0 && scene.vehicles[10].overrides == 2);
    const int fills = scene.vehicles[10].refills;
    p.nitrous = true;
    scene.vehicles[10].boost = 0x587b20f4U;
    advance(game, 6);
    REQUIRE(scene.vehicles[10].overrides == 2 && scene.vehicles[10].refills > fills);
    REQUIRE(scene.stamina && scene.focus && scene.fuel && scene.ammoSets == 1);
    REQUIRE(scene.ammo.rounds == 2 && scene.ammo.total == 22);
    REQUIRE(scene.points == 93.f && scene.level == 3);
    REQUIRE(scene.scores[Lucia] == 7 && scene.scores[Jason] == 0);
    p.professional[Jason] = true;
    p.temper[Jason] = 1;
    advance(game, 16);
    REQUIRE(scene.scores[Lucia] == 7 && scene.scores[Jason] == 5);
    REQUIRE(scene.dayMinute == 345 && scene.clocks == 1 && scene.weather == int(catalog::weather[2].key));
    scene.health = 0;
    scene.ammo = {0x1122, 12, 0, 0};
    advance(game, 4);
    REQUIRE(scene.health == 0 && scene.healed == 1);
    REQUIRE(scene.ammo.rounds == 0 && scene.ammo.total == 48);
    p.clock = Local;
    advance(game, 15);
    SYSTEMTIME local{};
    GetLocalTime(&local);
    REQUIRE(scene.dayMinute == local.wHour * 60 + local.wMinute);
    game.reveal = 0;
    advance(game, 1);
    REQUIRE(scene.map > 0 && scene.map <= 1024 && game.reveal == scene.map);
    for (int i = 0; game.reveal >= 0 && i < 2000; ++i) advance(game, 1);
    REQUIRE(game.reveal == -1 && scene.map == 573 * 733);
    game.vehicleService(Service::Repair);
    game.vehicleService(Service::Unlock);
    scene.vehicles[scene.car].tracker = 0x8bc8be8d;
    game.vehicleService(Service::Security);
    advance(game, 20);
    REQUIRE(scene.repair && scene.unlock && scene.tracking == 1 && !scene.vehicles[scene.car].tracker);
    game.enqueue(JobType::Spawn, catalog::vehicles.front().key);
    game.enqueue(JobType::GiveWeapon, catalog::weapons.front().key);
    advance(game, 4);
    REQUIRE(scene.spawned == 1 && p.vehicle == catalog::vehicles.front().key);
    REQUIRE(scene.armed == int(catalog::weapons.front().key));
    game.enqueue(JobType::GiveWeapon, catalog::weapons.back().key);
    scene.player = 2;
    advance(game, 15);
    REQUIRE(scene.armed == int(catalog::weapons.front().key));
    Runtime unknown;
    scene.version = 1;
    unknown.profile.health = true;
    scene.health = 17;
    advance(unknown, 15);
    REQUIRE(!unknown.supported && scene.health == 17);
}

static void reserveAmmo() {
    auto game = start();
    scene.ammo = {0x362C337E, 12, 5, 61};
    scene.carriedAmmo = 61;
    scene.ammoCapacity = 100;
    scene.partnerHere = true;
    scene.partnerAmmo = {0xA0F6D6A7, 8, 1, 20};
    game.profile.ammo = true;
    advance(game, 1);
    REQUIRE(scene.infiniteAmmo[1] && scene.ammo.total == 100);
    advance(game, 15);
    REQUIRE(scene.infiniteAmmo[1] && scene.infiniteAmmo[2] && !scene.infiniteClip[1] && !scene.infiniteClip[2]);
    REQUIRE(scene.ammo.rounds == 5 && scene.ammo.total == 100 && scene.carriedAmmo == 100);
    REQUIRE(scene.partnerAmmo.rounds == 1 && scene.partnerAmmo.total == 33);
    REQUIRE(scene.ammoGrants == 1 && scene.ammoSets == 2);

    for (int i = 0; i < 8; ++i) {
        scene.ammo.total -= scene.ammo.rounds;
        scene.carriedAmmo = scene.ammo.total;
        scene.ammo.rounds = 0;
        advance(game, 3);
        REQUIRE(!scene.ammo.rounds && scene.ammo.total == 100 && scene.carriedAmmo == 100);
        scene.ammo.rounds = 12;
        advance(game, 2);
        REQUIRE(scene.ammo.rounds == 12 && scene.ammo.total == 100);
    }
    scene.ammo = {0xA0F6D6A7, 8, 7, 25};
    scene.hiddenGun = true;
    scene.carriedAmmo = 25;
    scene.ammoCapacity = 40;
    scene.infiniteAmmo[1] = false;
    game.profile.bothLeads = false;
    advance(game, 3);
    REQUIRE(scene.infiniteAmmo[1] && !scene.infiniteAmmo[2]);
    REQUIRE(scene.carriedAmmo == 40 && scene.ammo.rounds == 7);
    scene.drawn = true;
    scene.loadedType = 0x811b;
    scene.carriedAmmo = 19;
    scene.specialAmmo = 1;
    advance(game, 3);
    REQUIRE(scene.specialAmmo == 40 && scene.carriedAmmo == 19 && scene.ammo.rounds == 7);

    scene.hiddenGun = false;
    scene.loadedType = 0;
    scene.rejectAmmo = true;
    scene.carriedAmmo = scene.ammo.total = scene.ammo.rounds = 0;
    advance(game, 3);
    REQUIRE(!scene.ammo.rounds && scene.ammo.total == 40 && !scene.carriedAmmo);
    scene.rejectAmmo = false;
    scene.ammo.total = 62;
    advance(game, 3);
    REQUIRE(scene.ammo.total == 62 && scene.carriedAmmo == 40);
    game.profile.ammo = false;
    scene.ammo.total = scene.carriedAmmo = 2;
    advance(game, 3);
    REQUIRE(!scene.infiniteAmmo[1] && scene.ammo.total == 2 && scene.carriedAmmo == 2);

    scene.infiniteAmmo[2] = true;
    game.profile.bothLeads = game.profile.ammo = true;
    advance(game, 3);
    game.resetEffects();
    REQUIRE(!scene.infiniteAmmo[1] && scene.infiniteAmmo[2] && !scene.infiniteClip[1] && !scene.infiniteClip[2]);
}

static void rifleAndThrowableAmmo() {
    auto game = start();
    game.profile.ammo = true;
    game.profile.bulletMultiplier = 2;
    scene.hiddenGun = true;
    for (const auto& choice : catalog::weapons) {
        const auto group = std::string_view(choice.group);
        if (group != "Assault rifles" && group != "Launchers") continue;
        const int size = group == "Launchers" ? 1 : 30;
        scene.ammo = {static_cast<Key>(choice.key), size, 0, 0};
        scene.ammoCapacity = size * 5;
        scene.carriedAmmo = 0;
        advance(game, 3);
        REQUIRE(scene.carriedAmmo == size * 5 && scene.ammo.rounds == 0);
        REQUIRE(scene.infiniteAmmo[1] && !scene.infiniteClip[1]);
    }

    for (const auto& choice : catalog::weapons) {
        if (std::string_view(choice.group) != "Thrown") continue;
        scene.throwable = static_cast<Key>(choice.key);
        scene.throwableLimit = 6;
        scene.throwableCount = 0;
        scene.carriesThrowable = false;
        scene.ammo = {};
        advance(game, 3);
        REQUIRE(!scene.throwableCount);
        scene.carriesThrowable = true;
        scene.throwableCount = 1;
        advance(game, 3);
        REQUIRE(scene.throwableCount == scene.throwableLimit);
        scene.ammo = {scene.throwable, 0, 0, 0};
        scene.hiddenGun = false;
        scene.shooting = true;
        scene.throwableCount = 0;
        advance(game, 3);
        REQUIRE(scene.throwableCount == 6 && scene.ammo.total == 6 && scene.ammo.rounds == 0);
        REQUIRE(!scene.roundsFired && !scene.booms);
        scene.shooting = false;
        scene.hiddenGun = true;
        scene.ammo = {0x5DD5E66D, 30, 21, 52};
        scene.throwableCount = 0;
        advance(game, 3);
        REQUIRE(scene.throwableCount == 6 && scene.ammo.rounds == 21);
        scene.carriesThrowable = false;
        scene.throwableCount = 0;
        advance(game, 3);
        REQUIRE(!scene.throwableCount);
    }
    scene.carriesThrowable = true;
    scene.throwableLimit = 0;
    advance(game, 3);
    REQUIRE(scene.throwableCount > 0);
    game.profile.ammo = false;
    scene.throwableCount = 1;
    advance(game, 3);
    REQUIRE(scene.throwableCount == 1 && !scene.infiniteAmmo[1] && !scene.grants);
}

static void moneyAndWardrobe() {
    auto game = start();
    game.requestMoney(Pocket);
    game.requestMoney(Checking);
    game.requestMoney(Stash);
    advance(game, 30);
    REQUIRE(scene.payCalls == 0 && scene.balances[Pocket] == 300);
    game.profile.cash[Jason] = {150, true};
    game.requestMoney(Pocket);
    advance(game, 24);
    REQUIRE(scene.lastTransaction == -150 && scene.balances[Pocket] == 150 && scene.payCalls == 1);
    scene.balances[Pocket] -= 25;
    advance(game, 20);
    REQUIRE(scene.lastTransaction == 25 && scene.balances[Pocket] == 150 && scene.payCalls == 2);
    scene.player = 2;
    scene.balances[Pocket] = 900;
    advance(game, 20);
    REQUIRE(scene.balances[Pocket] == 900 && scene.payCalls == 2);
    game.profile.shared[Stash - 1] = {4000, true};
    game.requestMoney(Stash);
    advance(game, 13);
    REQUIRE(!scene.moneyReads[Stash] && scene.balances[Stash] == 800 && scene.payCalls == 2);
    game.profile.shared[1].target = 3000;
    game.requestMoney(Checking);
    advance(game, 50);
    REQUIRE(scene.balances[Checking] == 3000 && scene.payCalls == 3);
    game.profile.shared[1].target = 2000;
    game.requestMoney(Checking);
    advance(game, 20);
    REQUIRE(scene.balances[Checking] == 2000 && scene.lastTransaction == -1000 && scene.payCalls == 4);
    game.requestMoney(Savings);
    REQUIRE(scene.payCalls == 4);
    game.profile.cash[Lucia] = {800, true};
    scene.recordPayment = false;
    game.requestMoney(Pocket);
    advance(game, 100);
    REQUIRE(game.profile.cash[Lucia].hold && scene.payCalls == 5);
    scene.paid = false;
    game.requestMoney(Pocket);
    advance(game, 24);
    REQUIRE(game.profile.cash[Lucia].hold && scene.payCalls == 6);
    game.profile.cash[Lucia].hold = false;
    game.startWardrobe(WardrobeAction::Salon);
    REQUIRE(game.closet.running && !game.closet.items.empty());
    const auto total = game.closet.items.size();
    for (auto id : game.closet.items) REQUIRE(std::ranges::any_of(catalog::wardrobe, [&](const auto& c) {
        return c.item == id && c.salon && (c.fit == 0 || c.fit == 2);
    }));
    for (int i = 0; game.closet.running && i < 400; ++i) advance(game, 1, 400);
    REQUIRE(!game.closet.running && game.closet.changed == total && !game.closet.failed);
    game.startWardrobe(WardrobeAction::Salon);
    REQUIRE(!game.closet.running);
    game.startWardrobe(WardrobeAction::All);
    REQUIRE(game.closet.running);
    scene.player = 1;
    const int previous = scene.grants;
    advance(game, 10);
    REQUIRE(!game.closet.running && scene.grants == previous);
}

struct Keyboard {
    Runtime& game;
    Menu menu;

    explicit Keyboard(Runtime& runtime) : game(runtime), menu(game, GetModuleHandleW(nullptr)) {}

    void frame(uint64_t elapsed = 0) {
        if (elapsed) advance(game, 1, elapsed);
        scene.labels = scene.pictures = scene.blocked = scene.blockedKey = 0;
        scene.backdrop = {};
        std::ranges::fill(scene.withheld, false);
        menu.frame();
        constexpr auto devices = VH_BLOCK_MOUSE | VH_BLOCK_MOUSE_POINTER;
        if (game.blocked) REQUIRE(scene.ownerMask == devices && scene.blocked == devices && !(scene.blocked & VH_BLOCK_PAD_NAV));
        else REQUIRE(!scene.blocked);
        if (game.blocked) {
            REQUIRE(scene.withheld['W'] && scene.withheld[VK_RETURN] && scene.withheld[VK_LBUTTON]);
            REQUIRE(!scene.withheld[VK_SNAPSHOT] && !scene.withheld[VK_LWIN] && !scene.withheld[VK_RWIN] && !scene.withheld[VK_GAMEPAD_A]);
        }
    }

    void press(DWORD key, DWORD modifier = 0) {
        if (modifier) menu.key(modifier, false, false, false);
        menu.key(key, false, false, false);
        menu.key(key, true, false, false);
        if (modifier) menu.key(modifier, true, false, false);
        frame(16);
    }

    void move(float x, float y, uint32_t buttons = 0) {
        scene.mouse.x = x;
        scene.mouse.y = y;
        scene.mouse.inside = x >= 0 && y >= 0 && x < 1 && y < 1;
        scene.mouse.buttons = buttons;
        frame(16);
    }

    void click(float x, float y, uint32_t button = 1) {
        move(x, y, button);
        move(x, y);
    }

    void clickLabel(std::string_view text, uint32_t button = 1, int skip = 0) {
        for (int i = 0; i < scene.labels; ++i) {
            if (scene.captions[i] == text && !skip--) return click(scene.captionX[i] + .005f, scene.captionY[i] + .01f, button);
        }
        throw std::runtime_error("Missing label " + std::string(text));
    }

    void clickArt(std::string_view name, int skip = 0) {
        for (int i = 0; i < scene.pictures; ++i) {
            if (scene.paths[scene.image[i]] == name && !skip--) return click(scene.imageX[i], scene.imageY[i]);
        }
        throw std::runtime_error("Missing image " + std::string(name));
    }

    bool seen(std::string_view label) const {
        return std::any_of(scene.captions, scene.captions + scene.labels, [&](const char* caption) {
            return std::string_view(caption).find(label) != std::string_view::npos;
        });
    }
};

static void balances(const fs::path& folder) {
    auto game = start();
    game.path = folder / "balances.ini";
    struct Currency {
        int64_t capacity;
        Key key;
        uint32_t reserved = 0;
    };
    struct {
        uint8_t image[0x240]{};
        Currency rows[9]{
            {5000, 0x5a709045}, {15000, 0x006854cf}, {85000, 0x81cc2559}, {400000, 0x9e5f7b71},
            {1500000, 0x33aff5cf}, {100000, 0x3f3827b5}, {20000, 0xf8248dc6}, {5000, 0x937a1270}, {-1, 0xce548cf5}
        };
    } catalog;
    scene.memory = scene.cashSite = reinterpret_cast<uintptr_t>(&catalog);
    scene.length = sizeof catalog;
    scene.writable = true;
    auto put = [&](size_t offset, auto value) { std::memcpy(catalog.image + offset, &value, sizeof value); };
    put(6, int32_t{6});
    put(0x10, scene.memory + 0x20);
    put(0x78, scene.memory + 0xa0);
    put(0x80, uint16_t{3});
    put(0x108, 0x7c407083u);
    put(0x118, 0x7c407083u);
    put(0x150, reinterpret_cast<uintptr_t>(catalog.rows));
    put(0x158, uint16_t{9});
    put(0x15a, uint16_t{9});
    put(0x170, 0xffffffffu);
    const auto& wallet = catalog.rows[6].capacity;
    scene.walletLimit = &wallet;
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Money");
    keys.frame(1100);
    keys.clickLabel("Wallet");
    keys.clickLabel("Target amount");
    for (char digit : std::string_view("12351235")) keys.press(digit);
    keys.press(VK_RETURN);
    REQUIRE(game.profile.cash[Jason].target == 12351235);
    REQUIRE(!scene.payCalls && !scene.writes);
    scene.writable = false;
    keys.clickLabel("Set balance");
    keys.clickLabel("Confirm");
    advance(game, 14);
    REQUIRE(!scene.payCalls && game.funds[Pocket].requested && game.funds[Pocket].status == "Waiting for limits");
    scene.writable = true;
    advance(game, 20);
    REQUIRE(game.profile.noMoneyLimit && wallet == Balance::maximum && scene.writes == 7);
    REQUIRE(scene.balances[Pocket] == 12351235 && scene.payCalls == 1);
    for (int i = 0; i < 6; ++i) REQUIRE(catalog.rows[i].capacity == 250000000);
    REQUIRE(catalog.rows[7].capacity == 5000 && catalog.rows[8].capacity == -1);
    keys.frame();
    keys.clickLabel("Restore on load");
    keys.clickLabel("Confirm");
    scene.balances[Pocket] -= 1000;
    advance(game, 20);
    REQUIRE(scene.balances[Pocket] == 12350235 && game.profile.cash[Jason].restore && !game.profile.cash[Jason].hold);
    keys.press(VK_ESCAPE);
    keys.clickLabel("BuckMe");
    keys.clickLabel("Target amount");
    for (int i = 0; i < 9; ++i) keys.press('9');
    keys.press(VK_RETURN);
    REQUIRE(game.profile.shared[Checking - 1].target == Balance::maximum && scene.payCalls == 1);
    keys.clickLabel("Hold exact balance");
    keys.clickLabel("Confirm");
    advance(game, 20);
    REQUIRE(scene.balances[Checking] == Balance::maximum && scene.payCalls == 2);
    scene.balances[Checking] -= 74200000;
    advance(game, 20);
    REQUIRE(scene.lastTransaction == 74200000 && scene.balances[Checking] == Balance::maximum);
    keys.frame();
    keys.clickLabel("Hold exact balance");
    keys.clickLabel("Confirm");
    keys.clickLabel("Target amount");
    keys.press('0');
    keys.press(VK_RETURN);
    keys.clickLabel("Set balance");
    keys.clickLabel("Confirm");
    advance(game, 20);
    REQUIRE(!scene.balances[Checking] && scene.lastTransaction == -Balance::maximum);
    keys.frame();
    keys.clickLabel("Target amount");
    for (char digit : std::string_view("100000")) keys.press(digit);
    keys.press(VK_RETURN);
    keys.clickLabel("Hold exact balance");
    keys.clickLabel("Confirm");
    advance(game, 20);
    REQUIRE(scene.balances[Checking] == 100000 && scene.payCalls == 5);
    keys.press(VK_F2);
    keys.menu.unload();
    game.profile.cash[Lucia] = {1342754, true};
    REQUIRE(game.profile.write(game.path));
    const auto saved = Profile::read(game.path);
    REQUIRE(saved.noMoneyLimit && saved.shared == game.profile.shared && saved.cash == game.profile.cash);
    scene.player = 2;
    scene.balances[Pocket] = 400;
    scene.balances[Checking] += 50;
    advance(game, 30);
    REQUIRE(scene.balances[Pocket] == 1342754 && scene.balances[Checking] == 100000);
    scene.player = 1;
    scene.balances[Pocket] = 12350235;
    advance(game, 25);
    scene.blackout = true;
    advance(game, 10);
    scene.blackout = false;
    advance(game, 20);
    REQUIRE(scene.balances[Pocket] == 12350235 && scene.writes == 7);
    scene.loading = true;
    scene.balances[Pocket] = 100;
    scene.balances[Checking] = 240000;
    catalog.rows[6].capacity = 20000;
    advance(game, 20);
    REQUIRE(wallet == Balance::maximum && scene.writes == 8);
    REQUIRE(scene.balances[Pocket] == 100 && scene.balances[Checking] == 240000);
    scene.loading = false;
    scene.saving = true;
    advance(game, 20);
    REQUIRE(scene.balances[Pocket] == 100 && scene.balances[Checking] == 240000);
    scene.saving = false;
    scene.storyTime = 75000;
    advance(game, 25);
    REQUIRE(scene.balances[Pocket] == 12351235 && scene.balances[Checking] == 100000);
    scene.balances[Pocket] = 12351000;
    advance(game, 20);
    REQUIRE(scene.balances[Pocket] == 12351000);
    scene.storyTime = 1;
    scene.checkingOpen = false;
    scene.balances[Checking] = 0;
    scene.balances[Pocket] = 24000;
    advance(game, 30);
    REQUIRE(scene.balances[Pocket] == 12351235 && scene.balances[Checking] == 0);
    REQUIRE(game.profile.shared[Checking - 1].hold && game.funds[Checking].status == "Waiting for account");
    scene.checkingOpen = true;
    advance(game, 65);
    REQUIRE(scene.balances[Checking] == 100000 && scene.balances[Stash] == 800 && scene.balances[Savings] == 250);
    game.resetEffects();
    REQUIRE(!game.profile.noMoneyLimit && !game.profile.cash[Jason].restore && !game.profile.cash[Lucia].hold);
    REQUIRE(!game.profile.shared[Checking - 1].hold && wallet == 20000 && catalog.rows[0].capacity == 5000);
    REQUIRE(scene.writes == 15 && catalog.rows[7].capacity == 5000 && catalog.rows[8].capacity == -1);
    catalog.rows[3].capacity = 900000;
    catalog.rows[4].capacity = 250000000;
    game.moneyLimits.sync(true, game.now);
    REQUIRE(game.moneyLimits.wallet && !game.moneyLimits.checking && catalog.rows[3].capacity == 900000);
    game.moneyLimits.sync(false, game.now);
    REQUIRE(wallet == 20000 && catalog.rows[3].capacity == 900000 && catalog.rows[4].capacity == 250000000);
    const int submitted = scene.payCalls;
    scene.balances[Checking] = 2000;
    game.requestMoney(Checking);
    advance(game, 60);
    REQUIRE(scene.payCalls == submitted && !game.funds[Checking].requested && game.funds[Checking].status == "Limits unavailable");
    catalog.rows[3].capacity = 400000;
    advance(game, 20);
    REQUIRE(scene.payCalls == submitted);
    game.profile.shared[Checking - 1].restore = true;
    scene.loading = true;
    advance(game, 1);
    scene.loading = false;
    advance(game, 20);
    REQUIRE(scene.balances[Checking] == 100000 && scene.payCalls == submitted + 1);
    scene.balances[Checking] -= 300;
    scene.player = 2;
    advance(game, 25);
    REQUIRE(scene.balances[Checking] == 99700 && scene.payCalls == submitted + 1);
    game.profile.shared[Checking - 1].hold = true;
    scene.recordPayment = false;
    game.requestMoney(Checking);
    advance(game, 2);
    scene.player = 1;
    advance(game, 100);
    REQUIRE(scene.payCalls == submitted + 2 && game.funds[Checking].status == "Unconfirmed");
    scene.balances[Checking] = 100000;
    scene.recordPayment = true;
    advance(game, 20);
    scene.balances[Checking] -= 300;
    advance(game, 20);
    REQUIRE(scene.payCalls == submitted + 3 && scene.balances[Checking] == 100000);
    game.resetEffects();
    Runtime restarted;
    restarted.profile = saved;
    scene.balances[Pocket] = 20;
    scene.balances[Checking] = 30;
    advance(restarted, 25);
    REQUIRE(scene.balances[Pocket] == 12351235 && scene.balances[Checking] == 100000);
    REQUIRE(scene.balances[Stash] == 800 && scene.balances[Savings] == 250);
    restarted.resetEffects();
    scene.walletLimit = nullptr;
    scene.memory = scene.cashSite = 0;
}

static void clothingSlots(const fs::path& folder) {
    auto game = start();
    game.path = folder / "outfits.ini";
    scene.artwork = true;
    auto& jason = scene.actors[1];
    auto& lucia = scene.actors[2];
    const Piece shirt{0x750001, 0x4521, 0xff0f0411};
    const Piece pants{0x750002, 0x4521, 0xff0f0411};
    const Piece jacket{0x750004, 0x2413, 0xff0f0411};
    const Piece other{0x750003, 0x2123, 0xff0f0401};
    constexpr Key accessories[] = {0x872c1332, 0xd8ec3a1d, 0xd51bd063, 0x55c9d860, 0xc6aac15f};
    const Piece holster{0x750007, 0x44e21c90, 0xff0f0401};
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&shirt)));
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&pants)));
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&holster)));
    for (auto item : accessories) {
        const Piece part{item, 0x44e21c90, 0xff0f0401};
        REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&part)));
    }
    REQUIRE(pedWornEquip({2}, reinterpret_cast<const uint8_t*>(&other)));
    jason.worn[jason.count++] = {0x7211, 0xabcdef, {}, 0};
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.clickLabel("Clothing");
    keys.clickLabel("Lock clothing");
    advance(game, 14);
    auto& look = game.profile.looks[Jason];
    REQUIRE(look.hold[ClothingLock] && look.clothing.size() == 2 + std::size(accessories));
    REQUIRE(look.clothing[0].key == shirt && look.clothing[1].key == pants);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Saved looks");
    keys.clickLabel("Slot 1");
    keys.clickLabel("Save to slot");
    REQUIRE(!game.profile.savedLooks[Jason][0]);
    keys.clickLabel("Confirm");
    keys.clickLabel("Rename slot");
    for (char c : std::string_view("PIER")) keys.press(c);
    keys.press(VK_RETURN);
    auto saved = game.profile.savedLooks[Jason][0];
    REQUIRE(saved && saved->name == "PIER" && saved->look.clothing == look.clothing && look.hold[ClothingLock]);
    REQUIRE(!game.profile.savedLooks[Lucia][0] && Profile::read(game.path) == game.profile);
    REQUIRE(pedWornRemove({1}, shirt.item));
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&jacket)));
    scene.changed = 1;
    scene.declineEquip = true;
    advance(game, 12);
    REQUIRE(wearing(jason, jacket.item) && !wearing(jason, shirt.item));
    scene.declineEquip = false;
    advance(game, 42);
    REQUIRE(wearing(jason, shirt.item) && wearing(jason, pants.item) && !wearing(jason, jacket.item));
    REQUIRE(wearing(jason, 0x7211) && wearing(jason, 0x3421) && wearing(lucia, other.item));
    keys.clickLabel("Load look");
    REQUIRE(look.hold[ClothingLock] && look.clothing == saved->look.clothing);
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Clothing");
    keys.clickLabel("Lock clothing");
    REQUIRE(!look.hold[ClothingLock]);
    REQUIRE(pedWornRemove({1}, pants.item));
    for (auto item : accessories) REQUIRE(pedWornRemove({1}, item));
    advance(game, 10);
    REQUIRE(!wearing(jason, pants.item));
    keys.press(VK_ESCAPE);
    keys.clickLabel("Saved looks");
    keys.clickLabel("Slot 2");
    keys.clickLabel("Save to slot");
    keys.clickLabel("Confirm");
    const auto second = game.profile.savedLooks[Jason][1];
    REQUIRE(second && second->look.clothing.size() == 1 && !look.hold[ClothingLock]);
    keys.press(VK_ESCAPE);
    keys.press('F', VK_CONTROL);
    keys.press('P');
    REQUIRE(keys.seen("PIER") && !keys.seen("Slot 2"));
    keys.press(VK_RETURN);
    keys.press(VK_RETURN);
    keys.clickLabel("Load look");
    advance(game, 20);
    REQUIRE(!look.hold[ClothingLock] && !wearing(jason, pants.item));
    for (auto item : accessories) REQUIRE(!wearing(jason, item));
    keys.clickLabel("Load look + clothing");
    advance(game, 55);
    REQUIRE(wearing(jason, pants.item) && !look.hold[ClothingLock] && game.profile.savedLooks[Jason][1] == second);
    game.toggleLock(Jason, ClothingLock);
    REQUIRE(look.hold[ClothingLock]);
    for (auto item : accessories) REQUIRE(wearing(jason, item));
    REQUIRE(wearing(jason, holster.item));
    for (int i = 0; i < jason.count; ++i) if (jason.worn[i].item == pants.item) jason.worn[i].hasKey = false;
    game.saveLook(Jason, 0);
    REQUIRE(game.profile.savedLooks[Jason][0] == saved && game.notice.find("unchanged") != std::string::npos);
    scene.player = 2;
    advance(game, 25);
    game.saveLook(Lucia, 1);
    const auto disk = Profile::read(game.path);
    REQUIRE(disk.savedLooks[Lucia][1] && disk.savedLooks[Lucia][1]->look.clothing.front().key == other);
    REQUIRE(disk.savedLooks[Jason][0] == saved && disk.savedLooks[Jason][1] == second);
    auto restart = start();
    restart.profile = disk;
    restart.path = game.path;
    advance(restart, 60);
    REQUIRE(wearing(scene.actors[1], shirt.item) && wearing(scene.actors[1], pants.item));
    for (auto item : accessories) REQUIRE(wearing(scene.actors[1], item));
    REQUIRE(!wearing(scene.actors[1], holster.item));
    restart.loadLook(Jason, 1, std::span(&lookParts[ClothingLock], 1));
    advance(restart, 50);
    for (auto item : accessories) REQUIRE(!wearing(scene.actors[1], item));
    REQUIRE(wearing(scene.actors[1], shirt.item) && restart.profile.looks[Jason].hold[ClothingLock]);
    restart.loadLook(Lucia, 1, completeLook);
    advance(restart, 10);
    REQUIRE(!wearing(scene.actors[2], other.item));
    scene.player = 2;
    advance(restart, 45);
    REQUIRE(wearing(scene.actors[2], other.item) && !restart.profile.looks[Lucia].hold[ClothingLock]);
    restart.resetEffects();
    REQUIRE(!restart.profile.looks[Jason].hold[ClothingLock] && restart.profile.savedLooks == disk.savedLooks);
    REQUIRE(pedWornRemove({1}, shirt.item));
    advance(restart, 40);
    REQUIRE(!wearing(scene.actors[1], shirt.item));
    std::ofstream(game.path, std::ios::app) << "Jason.lock.Clothing=1\nJason.clothing=1 378ad10c 00000001 11111111 ff0f0411\nJason.looks.2.clothing=2 9925c067 00000002 1234 ff0f0411\n";
    const auto broken = Profile::read(game.path);
    REQUIRE(!broken.looks[Jason].hold[ClothingLock] && !broken.savedLooks[Jason][1]);
    REQUIRE(broken.savedLooks[Jason][0] == saved && broken.savedLooks[Lucia] == disk.savedLooks[Lucia]);
}

static void foundAccessories(const fs::path& folder) {
    auto game = start();
    game.path = folder / "found.ini";
    scene.artwork = true;
    scene.modelReady = 1;
    auto& jason = scene.actors[1];
    auto& lucia = scene.actors[2];
    for (Key item : {0x750001u, 0x872c1332u, 0xd8ec3a1du, 0x55c9d860u}) {
        const Piece piece{item, 0x44e21c90, 0xff0f0411};
        REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&piece)));
    }
    game.toggleLock(Jason, ClothingLock);
    auto& held = game.profile.looks[Jason];
    advance(game, 5);
    const auto before = held.clothing;
    REQUIRE(before.size() == 4);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Wardrobe & map");
    keys.clickLabel("Found accessories");
    keys.clickLabel("Jason");
    keys.clickLabel("Found headwear");
    REQUIRE(keys.seen("Take off headwear"));
    keys.press('F', VK_CONTROL);
    for (char c : std::string_view("ARMY")) keys.press(c);
    keys.press(VK_RETURN);
    keys.clickLabel("Army Cap 1 / Default");
    advance(game, 20);
    REQUIRE(wearing(jason, 0x94a8a921) && !wearing(jason, 0xd8ec3a1d));
    REQUIRE(wearing(jason, 0x872c1332) && wearing(jason, 0x750001) && wearing(jason, 0x55c9d860));
    REQUIRE(held.hold[ClothingLock] && held.clothing.size() == before.size());
    REQUIRE(held.clothing.back().key.pack == 0x44e21c90 && !scene.grants);
    game.saveLook(Jason, 0);
    REQUIRE(game.profile.savedLooks[Jason][0]);
    keys.clickLabel("Army Cap 1 / Style 2");
    advance(game, 15);
    REQUIRE(held.clothing.back().key.pack == 0xe8cddf6b);
    REQUIRE(game.profile.savedLooks[Jason][0]->look.clothing.back().key.pack == 0x44e21c90);
    keys.clickLabel("Army Cap 1 / Style 3");
    advance(game, 15);
    REQUIRE(held.clothing.back().key.pack == 0x1465a09b && held.clothing.size() == before.size());
    constexpr Lock clothing[] = {ClothingLock};
    game.loadLook(Jason, 0, clothing);
    advance(game, 18);
    REQUIRE(held.hold[ClothingLock] && wearing(jason, 0x94a8a921) && game.appearance.feedback[Jason][ClothingLock] == "Matched");
    REQUIRE(held.clothing.back().key.pack == 0x44e21c90);
    keys.press(VK_ESCAPE);
    if (!keys.seen("Found eyewear")) keys.press(VK_ESCAPE);
    keys.clickLabel("Found eyewear");
    keys.press('F', VK_CONTROL);
    for (char c : std::string_view("AVIATORS")) keys.press(c);
    keys.press(VK_RETURN);
    scene.declineEquip = true;
    keys.clickLabel("Aviators Glasses 2 / Style 1");
    advance(game, 12);
    REQUIRE(wearing(jason, 0x872c1332) && !wearing(jason, 0xed02b60d));
    scene.declineEquip = false;
    keys.clickLabel("Aviators Glasses 2 / Style 1");
    advance(game, 12);
    REQUIRE(wearing(jason, 0xed02b60d) && !wearing(jason, 0x872c1332));
    REQUIRE(wearing(jason, 0x94a8a921) && wearing(jason, 0x750001));
    REQUIRE(Profile::read(game.path).looks[Jason] == held);
    keys.press(VK_F2);
    const auto saved = held;
    scene.player = 2;
    advance(game, 12);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Lucia");
    keys.clickLabel("Clothing");
    keys.clickLabel("Found accessories");
    keys.clickLabel("Found eyewear");
    keys.clickLabel("Aviators Glasses 2");
    advance(game, 18);
    REQUIRE(wearing(lucia, 0x2b1cd30a) && held == saved && !scene.grants);
    game.saveLook(Lucia, 0);
    const auto read = Profile::read(game.path);
    REQUIRE(read.savedLooks[Lucia][0] && read.savedLooks[Lucia][0]->look.clothing.size() == 1);
    REQUIRE(read.savedLooks[Lucia][0]->look.clothing.front().key.fit == 0xff0f0401);
    keys.clickLabel("Take off eyewear");
    advance(game, 6);
    REQUIRE(!wearing(lucia, 0x2b1cd30a) && held == saved && !scene.grants);
    REQUIRE(game.profile.savedLooks[Lucia][0] == read.savedLooks[Lucia][0]);
}

static void wardrobeRemoval() {
    auto game = start();
    scene.artwork = true;
    scene.armed = int(catalog::weapons.front().key);
    Key shared = 0, male = 0, female = 0, salon = 0;
    for (const auto& item : catalog::wardrobe) {
        if (item.salon) salon = item.item;
        else if (!item.fit) shared = item.item;
        else if (item.fit == 1) male = item.item;
        else if (item.fit == 2) female = item.item;
    }
    REQUIRE(shared && male && female && salon);
    const TestItem tree[] = {
        {1, 0xff, 0}, {2, 0x4f31c2d3, 1}, {3, 0x4f31c2d3, 1}, {4, 0x350bcc77, 2},
        {5, 0x350bcc77, 3}, {6, 0x28b9713f, 4}, {7, 0xf31883a7, 5},
        {8, shared, 4, true}, {9, male, 4}, {10, female, 5}, {11, shared, 5},
        {12, 0x63eebfa8, 4}, {13, salon, 4}, {14, 0xabc1, 4}, {15, male, 2}, {16, female, 4}
    };
    std::ranges::copy(tree, scene.records);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Wardrobe & map");
    REQUIRE(!keys.seen("Remove all owned clothing"));
    keys.clickLabel("Remove unworn clothing");
    REQUIRE(keys.seen("Confirm") && !game.closet.running);
    keys.press(VK_ESCAPE);
    REQUIRE(!scene.lastGuid);
    keys.clickLabel("Remove unworn clothing");
    keys.clickLabel("Confirm");
    keys.frame(100);
    REQUIRE(game.closet.running && game.closet.removals.size() == 1 && !scene.lastGuid);
    keys.clickLabel("Stop wardrobe changes");
    advance(game, 40);
    REQUIRE(!scene.lastGuid && !game.closet.running);
    keys.clickLabel("Remove unworn clothing");
    keys.clickLabel("Confirm");
    advance(game, 40);
    REQUIRE(!game.closet.running && game.closet.changed == 1 && scene.lastGuid == 9 && scene.records[7].id == 8);
    scene.records[8] = tree[8];
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 2);
    REQUIRE(game.closet.running && !game.closet.changed);
    scene.player = 2;
    advance(game, 32);
    REQUIRE(!game.closet.running && scene.records[7].id && scene.records[9].id);
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 2);
    scene.records[10].parent = 4;
    advance(game, 32);
    REQUIRE(game.closet.changed == 1 && game.closet.failed == 1 && scene.lastGuid == 10 && scene.records[10].id);
    scene.records[10].parent = 5;
    scene.player = 1;
    advance(game, 15);
    scene.declineRemoval = true;
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 42);
    REQUIRE(!game.closet.running && !game.closet.changed && game.closet.failed == 1);
    scene.declineRemoval = false;
    for (uint32_t i = 16; i < 46; ++i) scene.records[i] = {i + 1, male, 4};
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 1);
    scene.saving = true;
    advance(game, 32);
    REQUIRE(!game.closet.changed);
    scene.saving = false;
    advance(game, 1);
    REQUIRE(game.closet.submitted == Profile::maxQuantity && !game.closet.changed);
    advance(game, 1, 200);
    REQUIRE(game.closet.running && game.closet.changed == Profile::maxQuantity);
    advance(game, 5);
    REQUIRE(!game.closet.running && game.closet.changed == 31 && !game.closet.failed);
    for (int i : {1, 2, 3, 4, 5, 6, 7, 8, 11, 12, 13, 14, 15, 16}) REQUIRE(scene.records[i - 1].id == static_cast<Key>(i));
    REQUIRE(scene.armed == int(catalog::weapons.front().key));
    scene.records[16] = {17, male, 4};
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 2);
    REQUIRE(game.closet.removals.size() == 1 && game.closet.running);
    scene.records[16].worn = true;
    advance(game, 40);
    REQUIRE(!game.closet.running && !game.closet.changed && game.closet.failed == 1 && scene.records[16].id == 17);
    scene.records[16].worn = false;
    auto& actor = scene.actors[1];
    auto& shirt = actor.worn[actor.count++];
    shirt = {male, joaat("shirts"), {}, 0};
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    --actor.count;
    advance(game, 40);
    REQUIRE(!game.closet.running && !game.closet.changed && scene.records[16].id == 17);
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 2);
    REQUIRE(game.closet.running);
    ++actor.count;
    advance(game, 40);
    REQUIRE(!game.closet.running && !game.closet.changed && scene.records[16].id == 17);
    --actor.count;
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    advance(game, 2);
    scene.outfitReadable = false;
    advance(game, 40);
    REQUIRE(!game.closet.running && !game.closet.changed && scene.records[16].id == 17);
    game.startWardrobe(WardrobeAction::RemoveUnworn);
    REQUIRE(!game.closet.running && scene.records[7].id == 8 && scene.records[16].id == 17);
    REQUIRE(!scene.grants && !scene.equips && !scene.removes);
}

static void takeOffOutfit() {
    for (int who : {Jason, Lucia}) {
        auto game = start();
        scene.player = who + 1;
        scene.artwork = true;
        advance(game, 15);
        const auto actor = game.player;
        auto& active = scene.actors[who + 1];
        auto& other = scene.actors[2 - who];
        const auto fit = who == Jason ? 0xff0f0411U : 0xff0f0401U;
        for (Key id : {0x750001, 0x750002, 0x750003, 0x750004}) {
            const Piece key{id, 0x4521, fit};
            REQUIRE(pedWornEquip(actor, reinterpret_cast<const uint8_t*>(&key)));
        }
        const Piece base{0x750005, 0x61d2, fit};
        REQUIRE(pedWornEquip(actor, reinterpret_cast<const uint8_t*>(&base)));
        active.worn[active.count - 1].category = joaat("undies");
        const Piece otherShirt{0x750001, 0x4521, who == Jason ? 0xff0f0401U : 0xff0f0411U};
        REQUIRE(pedWornEquip({static_cast<uint64_t>(2 - who)}, reinterpret_cast<const uint8_t*>(&otherShirt)));
        const int original = active.count, savedOther = other.count;
        scene.records[7] = {8, 0x750001, 4, true};
        game.toggleLock(who, ClothingLock);
        advance(game, 5);
        auto& look = game.profile.looks[who];
        REQUIRE(look.clothing.size() == 5);
        const auto saved = look.clothing;
        game.profile.looks[1 - who].hold[ClothingLock] = true;
        Keyboard keys(game);
        keys.press(VK_F2);
        keys.clickLabel("Wardrobe & map");
        scene.declineRemoval = true;
        keys.clickLabel("Take off current outfit");
        advance(game, 2);
        REQUIRE(active.count == original && look.hold[ClothingLock]);
        scene.declineRemoval = false;
        keys.clickLabel("Take off current outfit");
        advance(game, 30);
        REQUIRE(active.count == original - 4 && wearing(active, base.item) && wearing(active, 0x3421));
        REQUIRE(!wearing(active, 0x750001) && !wearing(active, 0x750002) && !wearing(active, 0x750003) && !wearing(active, 0x750004));
        REQUIRE(look.hold[ClothingLock] && look.clothing.size() == 1 && look.clothing.front().key == base);
        REQUIRE(game.profile.looks[1 - who].hold[ClothingLock] && other.count == savedOther && wearing(other, otherShirt.item));
        REQUIRE(!scene.lastGuid && scene.records[7].id == 8 && !scene.grants);
        game.applyLook(who, ClothingLock, true);
        advance(game, 40);
        REQUIRE(look.hold[ClothingLock] && look.clothing == saved && active.count == original && wearing(active, 0x750001) && wearing(active, 0x750002));
        game.enqueue(JobType::TakeOffOutfit, 0);
        scene.player = 2 - who;
        advance(game, 20);
        REQUIRE(active.count == original && other.count == savedOther);
    }
}

static void personalVehicles() {
    auto game = start();
    Keyboard keys(game);
    auto& car = scene.vehicles[7];
    car.present = true;
    car.position = {1.f, 0.f, 0.f};
    car.personal = car.stolen = car.alarm = true;
    car.tracker = 0x8bc8be8d;
    car.ignition = 0x3000;
    car.lock = 7;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    car.upright = -.8f;
    keys.frame(300);
    keys.press(VK_F3);
    REQUIRE(car.grounded == 1 && car.lock == 7 && car.tracker && !car.unlocks);
    car.personal = false;
    scene.car = 7;
    keys.frame(300);
    keys.press(VK_F3);
    REQUIRE(!keys.seen("F3") && car.stolen && car.ignition && car.tracker);
    ++car.generation;
    scene.passenger = true;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    scene.passenger = false;
    car.stolen = false;
    car.population = 8;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    car.population = 4;
    keys.frame(300);
    REQUIRE(keys.seen("REMOVE SECURITY") && keys.seen("IGNITION") && keys.seen("ALARM") && keys.seen("TRACKER"));
    car.personal = true;
    keys.press(VK_F3);
    REQUIRE(car.ignition && !car.unlocks && game.security.empty());
    game.vehicleService(Service::Security);
    REQUIRE(!car.ignition && !car.tracker && car.unlocks);
    advance(game, 50);
    ++car.generation;
    car.personal = false;
    car.stolen = true;
    keys.frame(300);
    keys.press(VK_F3);
    REQUIRE(!car.stolen && !game.security.empty());
    car.personal = car.stolen = true;
    advance(game, 10);
    REQUIRE(car.stolen && game.security.empty());
}

static void wantedLocks(const fs::path& folder) {
    auto game = start();
    game.path = folder / "chase.ini";
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.press(VK_END);
    keys.clickLabel("Wanted level");
    keys.press(VK_RIGHT);
    keys.press(VK_RIGHT);
    REQUIRE(!scene.stars && !scene.raises);
    keys.press(VK_RETURN);
    REQUIRE(scene.stars == 2 && !game.profile.wantedLock && scene.maxStars == 5);
    keys.clickLabel("Lock wanted level");
    keys.frame(300);
    REQUIRE(game.profile.wantedLock == Soft && scene.chaseHeld == 93 && scene.maxStars == 2);
    REQUIRE(Profile::read(game.path).wantedLock == Soft && Profile::read(game.path).wanted == 2);
    const auto raises = scene.raises;
    advance(game, 20);
    REQUIRE(scene.raises == raises && scene.flowReads < 10);
    scene.flowTicking = false;
    scene.dayMinute = -800;
    game.profile.clock = Local;
    const int clocks = scene.clocks;
    keys.frame(650);
    REQUIRE(scene.maxStars == 5 && scene.chaseReleased == 93 && scene.chaseHeld == -1);
    REQUIRE(keys.seen("Soft paused") && scene.clocks == clocks);
    scene.stars = 4;
    scene.incident = 98;
    advance(game, 12);
    REQUIRE(scene.stars == 4 && scene.clocks == clocks);
    scene.flowTicking = true;
    scene.flowAvailable = false;
    advance(game, 12);
    REQUIRE(scene.stars == 4 && scene.clocks == clocks);
    scene.flowAvailable = true;
    scene.flowBusy = true;
    advance(game, 12);
    REQUIRE(scene.stars == 4 && scene.clocks == clocks);
    scene.flowBusy = false;
    advance(game, 12);
    REQUIRE(scene.stars == 2 && scene.maxStars == 2 && scene.clocks > clocks);
    scene.flowTicking = false;
    keys.frame(750);
    keys.clickLabel("Lock wanted level");
    REQUIRE(game.profile.wantedLock == Hard && scene.maxStars == 2);
    scene.stars = 0;
    keys.frame(350);
    REQUIRE(scene.stars == 2 && scene.chaseHeld == 93);
    scene.heat = 2;
    keys.clickLabel("Clear wanted & heat");
    REQUIRE(!game.profile.wantedLock && !scene.stars && !scene.heat && scene.chaseHeld == -1);
    keys.frame(3100);
    REQUIRE(scene.maxStars == 5 && !scene.suppressed);
    scene.flowTicking = true;
    game.profile.wanted = 6;
    keys.clickLabel("Set wanted level");
    REQUIRE(scene.stars == 6 && scene.maxStars == 6 && scene.scoreLimit == 20000);
    game.profile.wanted = 0;
    keys.clickLabel("Lock wanted level");
    keys.frame(750);
    REQUIRE(!scene.stars && scene.suppressed && scene.maxStars == 0 && game.profile.wantedLock == Soft);
    scene.flowTicking = false;
    keys.frame(750);
    REQUIRE(!scene.suppressed && scene.maxStars == 5);
    scene.flowTicking = true;
    keys.frame(750);
    REQUIRE(scene.suppressed && scene.maxStars == 0);
    keys.press(VK_F2);
    keys.press(VK_F4);
    REQUIRE(!game.profile.wantedLock && scene.maxStars == 5 && !scene.suppressed);
    game.profile.wanted = 3;
    game.updatePolice(PoliceAction::Lock);
    advance(game, 5);
    REQUIRE(scene.chaseHeld == 93);
    game.resetEffects();
    REQUIRE(scene.chaseHeld == -1 && scene.maxStars == 5 && !game.profile.wantedLock);
}

static void partnerHeat() {
    auto game = start();
    Keyboard keys(game);
    alignas(16) std::array<uint8_t, 4096> data{};
    const auto startAt = reinterpret_cast<uintptr_t>(data.data());
    scene.memory = startAt;
    scene.length = data.size();
    auto put = [&](size_t offset, auto value) { std::memcpy(&data[offset], &value, sizeof value); };
    scene.lawObjects[1] = startAt;
    scene.lawObjects[2] = startAt + 0x100;
    put(0x9c, 0x20001u);
    put(0x19c, 0x20002u);
    scene.lawTables[2] = startAt + 0x200;
    put(0x258, 1u);
    put(0x260, startAt + 0x300);
    std::fill_n(&data[0x300], 16, 0x80);
    data[0x301] = 1;
    put(0x320, 0x20002u);
    put(0x328, startAt + 0x420);
    put(0x420, 1u);
    put(0x428, startAt + 0x500);
    std::fill_n(&data[0x500], 16, 0x80);
    data[0x502] = 1;
    put(0x530, 0x477u);
    put(0x538, startAt + 0x700);
    put(0x704, 2u);
    put(0x708, startAt + 0x780);
    put(0x780, startAt + 0x800);
    put(0x788, startAt + 0x900);
    put(0x804, 1u);
    put(0x8d0, 0xb846a9f9u);
    put(0x8d4, 0x6b1418b5u);
    put(0x904, 1u);
    put(0x9d0, 0xb846a9f9u);
    put(0x9d4, 0x471c315cu);
    scene.partnerHere = true;
    game.profile.bothLeads = false;
    advance(game, 20);
    keys.frame();
    REQUIRE(keys.seen("CLEAR POLICE HEAT") && !scene.lawRecords);
    keys.press(VK_F4);
    REQUIRE(scene.lawRecords == 1 && scene.lawSubject == scene.lawObjects[2] && scene.lawOwner == scene.lawObjects[2]);
    REQUIRE(!data[0x8d0] && data[0x9d0] && !scene.starClears);
    keys.frame(3000);
    REQUIRE(!keys.seen("F4") && !game.police.finishAt);
    scene.lawTables[1] = scene.lawTables[2];
    scene.lawTables[2] = 0;
    scene.partnerStars = 2;
    scene.heat = 4;
    put(0x8d0, 0x5d81effbu);
    keys.frame(350);
    keys.press(VK_F4);
    REQUIRE(scene.lawRecords == 2 && scene.lawOwner == scene.lawObjects[1] && !scene.heat && !scene.partnerStars);
    put(0x8d0, 0x5d81effbu);
    keys.frame(200);
    REQUIRE(scene.lawRecords == 3 && !data[0x8d0]);
    keys.frame(3100);
    put(0x320, 0x20003u);
    put(0x8d0, 0xb846a9f9u);
    keys.frame(350);
    keys.press(VK_F4);
    REQUIRE(scene.lawRecords == 3 && data[0x8d0] && !keys.seen("F4"));
    put(0x258, 0xffffu);
    scene.heat = 1;
    keys.press(VK_F4);
    REQUIRE(!scene.heat && scene.lawRecords == 3);
    keys.frame(3100);
    REQUIRE(game.notice.find("verified") != std::string::npos);
}

static void trainingLevels(const fs::path& folder) {
    auto game = start();
    game.path = folder / "fitness.ini";
    std::vector<uint8_t> image(0x112000);
    scene.gameBase = image.data();
    scene.memory = reinterpret_cast<uintptr_t>(image.data());
    scene.length = image.size();
    scene.storyBase = scene.memory + 0x2000;
    scene.storySize = image.size() - 0x2000;
    scene.writable = true;
    scene.artwork = true;
    const uint32_t pe = 0x80, size = 0x0b06d000;
    std::memcpy(image.data() + 0x3c, &pe, sizeof pe);
    std::memcpy(image.data() + pe + 8, &gameVersion, sizeof gameVersion);
    std::memcpy(image.data() + pe + 0x50, &size, sizeof size);
    struct Owner {
        uint32_t prefix[3], key, index, scope, pad[14];
        uintptr_t physique;
        uint32_t paused, flags;
        int clock, timers[5], sleep, meal;
    };
    struct Event { int time, kind; bool operator==(const Event&) const = default; };
    struct Timers {
        uintptr_t type;
        uint32_t capacity, unused, stride, reserved[5];
        std::array<Event, 8> slots;
        bool operator==(const Timers&) const = default;
    };
    struct List { uintptr_t type; Timers* array; uint32_t size; };
    struct Skills {
        uintptr_t type;
        Key key;
        int body, weight, weightPoints;
        float weightChange;
        int strength, reps, workouts, cardio, steps, runs, focus, focusPoints, stamp;
        uintptr_t unused[6];
        List* list;
        bool operator==(const Skills&) const = default;
    };
    struct Story {
        uintptr_t type;
        uint32_t count, capacity;
        uintptr_t stride, flags, descriptor;
        struct Entry { uint64_t bucket, key; Owner* owner; } entries[3];
        Owner owners[3];
        Skills records[3];
        List lists[2];
        Timers events[2];
    };
    static_assert(offsetof(Owner, clock) == 0x60 && offsetof(Owner, sleep) == 0x78 && offsetof(Skills, list) == 0x70);
    auto& story = *reinterpret_cast<Story*>(scene.storyBase + 0xffff8);
    story.type = scene.memory + 0xabc4750;
    story.count = 2;
    story.capacity = 3;
    story.stride = sizeof(Story::Entry);
    for (int who = 0; who < Leads; ++who) {
        story.entries[who] = {3, characters[who], &story.owners[who]};
        story.owners[who] = {{}, characters[who], uint32_t(who), who == Jason ? 0x25350e5cu : 0xb3634b85u, {}, reinterpret_cast<uintptr_t>(&story.records[who])};
        story.records[who] = {0x4555, characters[who], 6, 2, -1, .75f, 1, 15, 2, 1, 16, 1, 0, 12, 450};
        scene.ranks[who][29] = 60;
        scene.ranks[who][0] = scene.ranks[who][30] = 125;
        scene.ranks[who][1] = scene.ranks[who][31] = 119;
        scene.skillStats[who][0] = scene.skillStats[who][1] = 1;
    }
    auto& jason = story.records[Jason];
    auto& lucia = story.records[Lucia];
    const auto initial = lucia;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.press(VK_END);
    keys.clickLabel("Skills");
    keys.clickLabel("Lucia");
    keys.frame(16);
    keys.frame(16);
    REQUIRE(keys.seen("Level 2") && keys.seen("Level 1"));
    keys.press(VK_DOWN);
    keys.press(VK_RIGHT);
    REQUIRE(keys.seen("2 > 3") && scene.writes == 0);
    keys.press(VK_RETURN);
    REQUIRE(lucia.cardio == 2 && !lucia.steps && !lucia.runs && lucia.strength == 1 && lucia.workouts == 2 && lucia.focusPoints == 12);
    REQUIRE(scene.ranks[Lucia][31] == 129 && scene.ranks[Jason][31] == 119 && scene.skillStats[Lucia][1] == 2);
    REQUIRE(scene.ranks[Lucia][1] == 129 && scene.ranks[Lucia][0] == 125 && scene.ranks[Jason][1] == 119);
    REQUIRE(!scene.actors[1].ranks[31] && jason.cardio == 1 && jason.steps == 16);
    scene.ranks[Lucia][1] = 123;
    keys.press(VK_LEFT);
    keys.press(VK_LEFT);
    keys.press(VK_RETURN);
    REQUIRE(lucia.cardio == 0 && scene.ranks[Lucia][31] == 109 && scene.ranks[Lucia][1] == 103);
    keys.press(VK_UP);
    for (int i = 0; i < 4; ++i) keys.press(VK_RIGHT);
    keys.press(VK_RETURN);
    REQUIRE(lucia.strength == 4 && lucia.body == 16 && lucia.weight == 2 && !lucia.workouts && !lucia.reps);
    REQUIRE(scene.ranks[Lucia][29] == 100 && scene.ranks[Lucia][30] == 145 && scene.ranks[Lucia][0] == 145);
    lucia.reps = 7;
    keys.clickLabel("Max all skills");
    REQUIRE(!lucia.focus && !lucia.cardio);
    keys.press(VK_RETURN);
    REQUIRE(lucia.strength == 4 && lucia.reps == 7 && lucia.cardio == 3 && lucia.focus == 3 && !lucia.focusPoints);
    REQUIRE(lucia.stamp == initial.stamp && lucia.weightChange == initial.weightChange && lucia.weightPoints == -1);
    REQUIRE(scene.ranks[Lucia][31] == 139 && scene.ranks[Lucia][30] == 145 && scene.skillWrites == 5);
    REQUIRE(scene.ranks[Lucia][1] == 133 && scene.ranks[Lucia][0] == 145);
    const auto done = lucia;
    const auto untouched = jason;
    keys.press(VK_ESCAPE);
    keys.clickLabel("Jason");
    keys.frame(16);
    keys.frame(16);
    REQUIRE(jason.strength == 1 && jason.cardio == 1 && jason.focus == 0);
    scene.denied = reinterpret_cast<uintptr_t>(&jason.cardio);
    keys.clickLabel("Max all skills");
    keys.press(VK_RETURN);
    REQUIRE(jason == untouched && scene.skillWrites == 5 && scene.ranks[Jason][29] == 60);
    REQUIRE(scene.ranks[Jason][0] == 125 && scene.ranks[Jason][1] == 119 && !scene.actors[1].ranks[0]);
    scene.denied = 0;
    keys.frame(16);
    keys.frame(16);
    keys.clickLabel("Max all skills");
    keys.press(VK_RETURN);
    REQUIRE(jason.strength == 3 && jason.body == 14 && jason.cardio == 3 && jason.focus == 3 && lucia == done);
    REQUIRE(scene.ranks[Jason][30] == 145 && scene.ranks[Jason][31] == 139 && scene.actors[1].ranks[30] == 145);
    REQUIRE(scene.ranks[Jason][0] == 145 && scene.ranks[Jason][1] == 139);
    REQUIRE(scene.actors[1].ranks[0] == 145 && scene.actors[1].ranks[1] == 139);
    REQUIRE(scene.actors[1].ranks[29] == 100 && !game.dirty && !scene.payCalls && !scene.grants);
    auto writes = scene.writes;
    game.setSkill(Jason, Training::All);
    REQUIRE(scene.writes == writes && scene.skillWrites == 8);
    game.setSkill(Jason, Training::Strength, -1);
    story.owners[Jason].scope = 0;
    game.setSkill(Jason, Training::Strength);
    REQUIRE(scene.writes == writes && jason.strength == 3);
    story.owners[Jason].scope = 0x25350e5c;
    story.entries[2] = {4, characters[Jason], &story.owners[2]};
    story.count = 3;
    story.owners[2] = story.owners[Jason];
    story.owners[2].physique = reinterpret_cast<uintptr_t>(&story.records[2]);
    story.records[2] = untouched;
    keys.frame(16);
    keys.frame(16);
    REQUIRE(!game.training[Jason].source.map && keys.seen("Unavailable"));
    story.entries[2] = {};
    story.count = 2;
    keys.frame(3500);
    keys.frame(16);
    REQUIRE(game.training[Jason].source.map);
    game.setSkill(Jason, Training::Focus, -1);
    scene.saving = true;
    keys.frame(16);
    game.setSkill(Jason, Training::Focus);
    REQUIRE(scene.writes == writes);
    scene.saving = false;
    keys.press(VK_F2);
    jason = untouched;
    scene.loading = true;
    keys.frame(16);
    scene.loading = false;
    advance(game, 18);
    REQUIRE(!game.training[Jason].source.map && jason == untouched && lucia == done && scene.writes == writes);

    constexpr int hour = 3600;
    for (int who = 0; who < Leads; ++who) {
        auto& owner = story.owners[who];
        owner.clock = 500 * hour + who * 10;
        owner.sleep = owner.clock - 51 * hour;
        owner.meal = owner.clock - 29 * hour;
        auto& events = story.events[who];
        events.type = 0x321;
        events.capacity = 8;
        events.stride = sizeof(Event);
        events.slots = {{{owner.sleep, 8}, {owner.meal, 9}, {owner.clock + hour, 0}, {owner.clock + hour, 1},
                         {owner.clock + 7, 2}, {owner.clock + 12, 3}, {owner.clock + 13, 4}, {owner.clock + 25, 6}}};
        story.lists[who] = {0x231, &events, 8};
        story.records[who].list = &story.lists[who];
    }
    const auto initialJason = jason;
    const auto initialLucia = lucia;
    const auto original = story.events[Jason];
    const auto partner = story.events[Lucia];
    auto& owner = story.owners[Jason];
    auto& events = story.events[Jason];
    game.profile.bothLeads = false;
    scene.partnerHere = true;
    advance(game, 10);
    REQUIRE(story.events[Lucia] == partner && events == original && scene.writes == writes);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.clickLabel("Stay fed and rested");
    advance(game, 12);
    auto expected = original;
    expected.slots[0].time = expected.slots[1].time = owner.clock;
    REQUIRE(events == expected && story.events[Lucia] == partner && scene.writes == writes + 2);
    REQUIRE(owner.meal == original.slots[1].time && owner.sleep == original.slots[0].time);
    owner.sleep = events.slots[0].time;
    owner.meal = events.slots[1].time;
    keys.clickLabel("Prevent skill decay");
    advance(game, 10);
    expected.slots[2].time = expected.slots[3].time = owner.clock + 48 * hour;
    REQUIRE(events == expected && jason == initialJason && lucia == initialLucia && story.events[Lucia] == partner);
    REQUIRE(Profile::read(game.path).fedAndRested && Profile::read(game.path).preventSkillDecay);
    REQUIRE(scene.writes == writes + 4 && scene.skillWrites == 8);
    keys.clickLabel("Effect targets");
    advance(game, 12);
    auto expectedPartner = partner;
    expectedPartner.slots[0].time = expectedPartner.slots[1].time = story.owners[Lucia].clock;
    expectedPartner.slots[2].time = expectedPartner.slots[3].time = story.owners[Lucia].clock + 48 * hour;
    REQUIRE(story.events[Lucia] == expectedPartner && scene.writes == writes + 8);
    keys.press(VK_F2);
    owner.clock += 13 * hour;
    owner.paused = 1;
    jason.cardio = 2;
    jason.steps = 6;
    advance(game, 8);
    REQUIRE(events == expected && jason.cardio == 2 && jason.steps == 6);
    owner.paused = 0;
    scene.saving = true;
    advance(game, 8);
    REQUIRE(events == expected);
    scene.saving = false;
    events.stride = 4;
    advance(game, 8);
    REQUIRE(scene.writes == writes + 8);
    events.stride = sizeof(Event);
    events.slots[7] = events.slots[1];
    owner.sleep += 5;
    events.slots[2].time = owner.clock + 100 * hour;
    jason.cardio = 3;
    jason.runs = 2;
    advance(game, 10);
    REQUIRE(events.slots[0] == expected.slots[0] && events.slots[1] == expected.slots[1]);
    REQUIRE(events.slots[2].time == owner.clock + 100 * hour && events.slots[3].time == owner.clock + 48 * hour);
    REQUIRE(jason.cardio == 3 && jason.runs == 2 && jason.steps == 6 && scene.writes == writes + 9);
    game.setSkill(Jason, Training::Cardio, -1);
    game.setSkill(Jason, Training::Cardio);
    advance(game, 12);
    REQUIRE(jason.cardio == 2 && game.training[Jason].level[Training::Cardio] == 3);
    game.resetEffects();
    REQUIRE(!game.profile.fedAndRested && !game.profile.preventSkillDecay);
    events = original;
    owner.sleep = events.slots[0].time;
    owner.meal = events.slots[1].time;
    advance(game, 12);
    REQUIRE(events == original);
    keys.menu.unload();
}

static void sharedEffects(const fs::path& folder) {
    auto game = start();
    game.path = folder / "effects.ini";
    scene.artwork = true;
    scene.partnerHere = true;
    scene.ammo = {0x1111, 6, 2, 4};
    scene.partnerAmmo = {0x2222, 8, 4, 9};
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.clickLabel("Invincible");
    advance(game, 15);
    REQUIRE(scene.shielding[1] && scene.shielding[2] && scene.immune[1] && scene.immune[2]);
    REQUIRE(!scene.healed && !game.profile.health && Profile::read(game.path).invincible);
    keys.clickLabel("Full health");
    auto& controlled = scene.actors[1];
    auto& partner = scene.actors[2];
    partner.infiniteStamina = true;
    partner.depletion = 0.5f;
    keys.clickLabel("Infinite stamina");
    keys.clickLabel("Infinite focus");
    keys.clickLabel("Infinite reserve ammo");
    advance(game, 4);
    REQUIRE(scene.partnerStamina && scene.stamina && scene.partnerFocus && scene.focus);
    REQUIRE(controlled.infiniteStamina && controlled.depletion == 0.f && controlled.stamina == 120.f);
    REQUIRE(partner.infiniteStamina && partner.depletion == 0.f && partner.stamina == 120.f);
    controlled.stamina = 0.f;
    controlled.staminaCap = 150.f;
    controlled.infiniteStamina = false;
    controlled.depletion = 1.75f;
    keys.frame(8);
    REQUIRE(controlled.infiniteStamina && controlled.depletion == 0.f && controlled.stamina == 150.f);
    REQUIRE(scene.partnerHealth == scene.maximum && scene.health == scene.maximum && scene.healed == 2);
    REQUIRE(scene.ammo.total == 26 && scene.partnerAmmo.total == 36 && scene.partnerAmmo.rounds == 4);
    keys.clickLabel("Effect targets");
    keys.frame(100);
    REQUIRE(scene.immune[1] && !scene.immune[2] && !scene.shielding[2]);
    REQUIRE(partner.infiniteStamina && partner.depletion == 0.5f);
    keys.clickLabel("Infinite stamina");
    keys.frame(8);
    REQUIRE(!controlled.infiniteStamina && controlled.depletion == 1.75f);
    controlled.stamina = 42.f;
    keys.frame(100);
    REQUIRE(controlled.stamina == 42.f);
    keys.clickLabel("Effect targets");
    keys.clickLabel("Invincible");
    keys.frame(100);
    REQUIRE(!scene.immune[1] && !scene.immune[2] && game.profile.health);
    scene.immune[2] = true;
    keys.clickLabel("Invincible");
    keys.frame(100);
    REQUIRE(scene.shielding[1] && !scene.shielding[2]);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Weapons & inventory");
    keys.clickLabel("Fun bullets");
    keys.clickLabel("Fire");
    keys.press(VK_F2);
    scene.position = {10, 10, 0};
    scene.partnerShooting = true;
    scene.vehicles[2].position = {100.f, 80.f, 10.f};
    scene.range = 22.f;
    advance(game, 3);
    REQUIRE(!scene.booms && !scene.roundsFired);
    scene.actors[3].model = 0x13579;
    scene.vehicles[3].position = {140.f, 80.f, 10.f};
    scene.enemy = {3};
    scene.target = {3};
    --scene.partnerAmmo.rounds;
    advance(game, 1, 400);
    REQUIRE(scene.booms == 1 && scene.kind == 2 && scene.damage == 1.f && scene.shake == .2f);
    REQUIRE(scene.rayFrom.x == 100 && scene.impact.x > 121 && scene.impact.x < 123);
    advance(game, 9);
    REQUIRE(scene.booms == 1);
    game.profile.bulletMultiplier = 2;
    --scene.partnerAmmo.rounds;
    advance(game, 1);
    REQUIRE(scene.booms == 3 && scene.roundsFired == 1 && scene.firedWeapon == 0x2222 && scene.shooter.a == 2);
    scene.shooting = true;
    scene.cameraOrigin = {13.f, 14.f, 1.f};
    advance(game, 1, 45);
    REQUIRE(scene.booms == 5 && scene.rayFrom.x == 13 && scene.roundsFired == 2);
    REQUIRE(scene.firedWeapon == 0x1111 && scene.shooter.a == 1);
    scene.shooting = false;
    scene.target = {1};
    --scene.partnerAmmo.rounds;
    advance(game, 5);
    REQUIRE(scene.booms == 5);
    scene.partnerShooting = false;
    advance(game, 2);
    scene.partnerShooting = true;
    scene.enemy = {1};
    advance(game, 3);
    REQUIRE(scene.booms == 5);
    game.resetEffects();
    REQUIRE(!scene.shielding[1] && !scene.immune[1] && scene.immune[2] && !game.profile.invincible);
    const auto saved = Profile::read(game.path);
    REQUIRE(saved.effect == Normal && saved.bulletMultiplier == 1 && !saved.ammo);
    game.profile = saved;
    scene.shooting = true;
    --scene.ammo.rounds;
    advance(game, 4);
    REQUIRE(scene.booms == 5 && scene.roundsFired == 2);
}

static void screenshotKeys() {
    auto game = start();
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.press('F', VK_CONTROL);
    keys.press(VK_SNAPSHOT);
    keys.menu.key(VK_LWIN, false, false, false);
    keys.press('S', VK_SHIFT);
    keys.menu.key(VK_LWIN, true, false, false);
    keys.frame(16);
    REQUIRE(game.blocked && keys.seen("Appearance") && !scene.withheld[VK_SNAPSHOT]);
    keys.press(VK_ESCAPE);
    keys.press(VK_F2);
    REQUIRE(!game.blocked && !scene.withheld['W'] && !scene.withheld[VK_LBUTTON]);
}

static void inventoryActions(const fs::path& folder) {
    auto game = start();
    game.path = folder / "inventory.ini";
    scene.artwork = true;
    const auto ped = game.player;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Weapons & inventory");
    keys.clickLabel("Item quantity");
    keys.press('2');
    keys.press('5');
    keys.press(VK_RETURN);
    REQUIRE(game.profile.itemQuantity == 1 && keys.seen("Enter a number"));
    keys.press(VK_BACK);
    keys.clickLabel("Save");
    REQUIRE(game.profile.itemQuantity == 2);
    keys.clickLabel("Give an item");
    for (const auto& [name, item] : std::map<std::string, Key>{
        {"ZOMBIX", 0x2d06662e}, {"KEY CLONER", 0x80718941}, {"SLIM JIM", 0xb1a3c751}, {"PARACHUTE", 0x02874ce7}}) {
        keys.press('F', VK_CONTROL);
        for (char c : name) keys.press(c);
        REQUIRE(keys.seen("Have 0"));
        keys.press(VK_RETURN);
        keys.press(VK_RETURN);
        REQUIRE(game.jobs.size() == 1 && game.jobs.front().key == item);
        keys.frame(40);
        REQUIRE(itemCount(ped, item) == (name == "ZOMBIX" ? 2 : 1));
        keys.press(VK_BACK);
    }
    REQUIRE(!scene.fallbackGrants);
    keys.clickLabel("Story Items");
    keys.clickLabel("Art Supplies");
    REQUIRE(keys.seen("Confirm") && game.jobs.empty());
    keys.press(VK_ESCAPE);
    REQUIRE(game.jobs.empty() && !itemCount(ped, 0x5ad3a3c9));
    keys.clickLabel("Art Supplies");
    keys.clickLabel("Confirm");
    REQUIRE(itemCount(ped, 0x5ad3a3c9) == 1);
    keys.press(VK_F2);
    REQUIRE(Profile::read(game.path).itemQuantity == 2 && !scene.payCalls);
    scene.transaction = 3;
    game.enqueue(JobType::GiveItem, 0x54e65fba);
    advance(game, 1);
    REQUIRE(scene.fallbackGrants == 1 && itemCount(ped, 0x54e65fba) == 1);
    scene.declineGive = true;
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    advance(game, 1);
    REQUIRE(itemCount(ped, 0x2d06662e) == 2 && game.notice.find("unchanged") != std::string::npos);
    scene.transaction = 1;
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    advance(game, 1);
    REQUIRE(scene.fallbackGrants == 2 && !game.inventoryBusy);
    game.enqueue(JobType::GiveItem, 0xffffffff);
    advance(game, 1);
    REQUIRE(scene.fallbackGrants == 2 && scene.grants == 8);
    scene.transaction = 0;
    scene.declineGive = false;
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    game.profile.itemQuantity = 20;
    advance(game, 1);
    REQUIRE(itemCount(ped, 0x2d06662e) == 4);
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    scene.player = 2;
    advance(game, 12);
    REQUIRE(itemCount(ped, 0x2d06662e) == 4 && game.jobs.empty());
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    advance(game, 1);
    REQUIRE(itemCount(game.player, 0x2d06662e) == 5);
    const auto grants = scene.grants;
    game.enqueue(JobType::GiveItem, 0x2d06662e);
    advance(game, 1);
    REQUIRE(scene.grants == grants && scene.fallbackGrants == 2 && itemCount(game.player, 0x2d06662e) == 5);
    keys.menu.unload();
}

static void parachutePolicy(const fs::path& folder) {
    auto game = start();
    game.path = folder / "parachute.ini";
    scene.walletOnly = scene.artwork = true;
    scene.records[0] = {1, 0x48c58e62, 0};
    scene.records[1] = {2, 0x4f31c2d3, 1, false, 1, 0xd07c7f8d};
    scene.records[2] = {3, 0x4f31c2d3, 1, false, 1, 0xdea71bfa};
    scene.records[5] = {6, 0x7c407083, 2};
    REQUIRE(game.profile.parachute == StoryParachute);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.press(VK_END);
    keys.clickLabel("Parachute");
    keys.frame(700);
    REQUIRE(keys.seen("Always") && Profile::read(game.path).parachute == KeepParachute);
    REQUIRE(scene.grants == 1 && itemCount(game.player, parachuteItem) == 1);
    REQUIRE(!scene.records[25].worn && !scene.lastGuid);
    scene.records[25].worn = true;
    advance(game, 20);
    REQUIRE(scene.grants == 1 && scene.records[25].worn && !scene.lastGuid);
    scene.records[25].worn = false;
    advance(game, 10);
    REQUIRE(!scene.records[25].worn && !scene.lastGuid && scene.grants == 1);
    scene.records[25] = {};
    scene.saving = true;
    advance(game, 8);
    REQUIRE(scene.grants == 1);
    scene.saving = false;
    advance(game, 6);
    REQUIRE(scene.grants == 2 && itemCount(game.player, parachuteItem) == 1);
    scene.parachuteState = 2;
    keys.clickLabel("Parachute");
    keys.frame(700);
    REQUIRE(keys.seen("Never") && Profile::read(game.path).parachute == NoParachute);
    REQUIRE(!scene.lastGuid && itemCount(game.player, parachuteItem) == 1);
    scene.parachuteState = -1;
    scene.vehicles[1].airborne = true;
    advance(game, 8);
    REQUIRE(!scene.lastGuid);
    scene.vehicles[1].airborne = false;
    advance(game, 6);
    REQUIRE(scene.lastGuid == 26 && !itemCount(game.player, parachuteItem));
    scene.records[25] = {26, parachuteItem, 2};
    advance(game, 8);
    REQUIRE(!scene.records[25].id);
    scene.flowTicking = false;
    scene.flowAvailable = false;
    keys.clickLabel("Parachute");
    keys.frame(700);
    REQUIRE(keys.seen("Soft never") && Profile::read(game.path).parachute == SoftNoParachute);
    REQUIRE(scene.grants == 2 && !itemCount(game.player, parachuteItem));
    scene.flowAvailable = true;
    scene.flowRunning = false;
    advance(game, 8);
    REQUIRE(scene.grants == 2);
    scene.flowRunning = true;
    scene.flowBusy = true;
    advance(game, 8);
    REQUIRE(scene.grants == 2);
    scene.flowBusy = false;
    advance(game, 20);
    REQUIRE(scene.grants == 3 && itemCount(game.player, parachuteItem) == 1 && !scene.records[25].worn);
    scene.records[25] = {};
    scene.parachuteState = 2;
    advance(game, 8);
    REQUIRE(scene.grants == 3);
    scene.parachuteState = -1;
    advance(game, 8);
    REQUIRE(scene.grants == 4 && itemCount(game.player, parachuteItem) == 1);
    scene.flowTicking = true;
    scene.flowBusy = true;
    advance(game, 10);
    REQUIRE(itemCount(game.player, parachuteItem) == 1);
    scene.flowBusy = false;
    scene.vehicles[1].airborne = true;
    advance(game, 10);
    REQUIRE(itemCount(game.player, parachuteItem) == 1);
    scene.vehicles[1].airborne = false;
    advance(game, 10);
    REQUIRE(!itemCount(game.player, parachuteItem));
    scene.flowTicking = false;
    scene.transaction = 3;
    advance(game, 12);
    REQUIRE(scene.grants == 5 && !scene.fallbackGrants && !itemCount(game.player, parachuteItem));
    scene.transaction = 0;
    scene.flowTicking = true;
    scene.records[25] = {26, parachuteItem, 2};
    advance(game, 8);
    REQUIRE(!scene.records[25].id);
    keys.clickLabel("Parachute");
    keys.frame(700);
    REQUIRE(Profile::read(game.path).parachute == StoryParachute);
    scene.records[25] = {26, parachuteItem, 2};
    advance(game, 8);
    REQUIRE(scene.records[25].id == 26);
    keys.clickLabel("Parachute");
    keys.press(VK_F2);
    scene.player = 2;
    advance(game, 18);
    REQUIRE(game.lead == Lucia && itemCount(game.player, parachuteItem) == 1 && scene.records[25].id == 26);
    game.profile.parachute = NoParachute;
    advance(game, 8);
    REQUIRE(scene.lastGuid == 27 && scene.records[25].id == 26 && !scene.records[26].id);
    game.resetEffects();
    REQUIRE(game.profile.parachute == StoryParachute && Profile::read(game.path).parachute == StoryParachute);
}

static void inventoryRemoval() {
    auto game = start();
    scene.artwork = true;
    constexpr Key supply = 0x2d06662e;
    const Key weapon = static_cast<Key>(catalog::weapons.front().key);
    const TestItem tree[] = {
        {1, 0xff, 0}, {2, 0x4f31c2d3, 1}, {3, 0x4f31c2d3, 1}, {4, 0x350bcc77, 2},
        {5, 0x350bcc77, 3}, {6, 0x28b9713f, 4}, {7, 0xf31883a7, 5},
        {8, 0xa, 2}, {9, 0xb, 3}, {10, supply, 9, false, 5}, {11, supply, 8, false, 3}, {12, weapon, 9},
        {13, 0xc, 1}, {14, 0x80718941, 13}, {15, 0x80718941, 8}, {16, 0x80718941, 9}, {17, weapon, 13}
    };
    std::ranges::copy(tree, scene.records);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Weapons & inventory");
    keys.clickLabel("Give a weapon");
    keys.press(VK_RETURN);
    keys.frame(40);
    REQUIRE(keys.seen("Owned") && itemCount(game.player, weapon) == 3);
    keys.press(VK_BACK);
    keys.clickLabel("Remove a weapon");
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Confirm") && game.jobs.empty());
    keys.press(VK_ESCAPE);
    REQUIRE(!scene.lastGuid && scene.armed);
    keys.press(VK_RETURN);
    keys.press(VK_RETURN);
    keys.frame(40);
    REQUIRE(scene.lastGuid == 21 && !scene.armed && itemCount(game.player, weapon) == 2);
    game.enqueue(JobType::RemoveWeapon, weapon);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 21 && itemCount(game.player, weapon) == 2);
    keys.press(VK_BACK);
    keys.clickLabel("Remove an item");
    keys.press('F', VK_CONTROL);
    for (char c : std::string("ZOMBIX")) keys.press(c);
    keys.clickLabel("Show results");
    keys.clickLabel("Zombix");
    REQUIRE(keys.seen("Confirm") && scene.lastGuid == 21);
    keys.clickLabel("Confirm");
    REQUIRE(scene.lastGuid == 11 && itemCount(game.player, supply) == 5);
    game.enqueue(JobType::RemoveItem, supply);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 11 && game.notice.find("not found") != std::string::npos);
    keys.clickLabel("Zombix");
    REQUIRE(keys.seen("Confirm"));
    scene.player = 2;
    keys.frame(20);
    keys.frame(900);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Confirm") && game.jobs.empty() && scene.lastGuid == 11);
    keys.press(VK_ESCAPE);
    keys.press(VK_F2);
    scene.player = 1;
    advance(game, 11);
    game.enqueue(JobType::RemoveItem, 0x80718941);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 15 && itemCount(game.player, 0x80718941) == 2);
    game.enqueue(JobType::RemoveItem, 0x80718941);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 14 && itemCount(game.player, 0x80718941) == 1);
    game.enqueue(JobType::RemoveItem, 0x80718941);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 14 && itemCount(game.player, 0x80718941) == 1);
    game.enqueue(JobType::WearArmor, 0);
    advance(game, 1);
    REQUIRE(scene.armor == 75.f && scene.lastGuid == 31 && scene.records[30].key == 0x63eebfa8 && !scene.otherVitals);
    game.enqueue(JobType::RemoveArmor, 0);
    advance(game, 1);
    REQUIRE(!scene.armorCap && !scene.records[30].worn && itemCount(game.player, 0x63eebfa8) == 1);
    scene.player = 2;
    advance(game, 12);
    scene.inventoryReady = false;
    game.enqueue(JobType::RemoveItem, supply);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 31 && itemCount(game.player, supply) == 5);
    scene.inventoryReady = true;
    scene.declineRemoval = true;
    game.enqueue(JobType::RemoveItem, supply);
    advance(game, 1);
    REQUIRE(game.notice.find("not confirmed") != std::string::npos && itemCount(game.player, supply) == 5);
    scene.declineRemoval = false;
    game.enqueue(JobType::RemoveItem, supply);
    advance(game, 1);
    REQUIRE(scene.lastGuid == 10 && !itemCount(game.player, supply));
    game.enqueue(JobType::WearArmor, 0);
    advance(game, 1);
    REQUIRE(scene.armor == 75.f && scene.records[30].key == 0xaa9decef && !scene.otherVitals);
    scene.armor = 0.f;
    scene.directArmor = true;
    game.enqueue(JobType::WearArmor, 0);
    advance(game, 1);
    REQUIRE(scene.armor == 50.f && !scene.otherVitals && scene.health == 45);
    scene.records[30].worn = false;
    game.enqueue(JobType::RemoveArmor, 0);
    advance(game, 1);
    REQUIRE(!scene.armor && !scene.otherVitals && scene.health == 45);
    keys.menu.unload();

    game = start();
    scene.artwork = true;
    scene.walletOnly = true;
    constexpr Key parachute = 0x02874ce7;
    const TestItem tools[] = {
        {1, 0x48c58e62, 0}, {2, 0x4f31c2d3, 1, false, 1, 0xd07c7f8d}, {3, 0x4f31c2d3, 1, false, 1, 0xdea71bfa},
        {4, parachute, 2, false, 1, 0xc4de1c03}, {5, 0x3c9c3511, 2, false, 40, 0xdfb35a06}, {6, 0x7c407083, 2},
        {7, 0x3c9c3511, 3, false, 8, 0xdfb35a06}
    };
    std::ranges::copy(tools, scene.records);
    Keyboard toolsMenu(game);
    toolsMenu.press(VK_F2);
    toolsMenu.clickLabel("Weapons & inventory");
    toolsMenu.clickLabel("Remove an item");
    toolsMenu.press('F', VK_CONTROL);
    for (char c : std::string("PARACHUTE")) toolsMenu.press(c);
    toolsMenu.clickLabel("Show results");
    REQUIRE(toolsMenu.seen("Have 1") && toolsMenu.seen("Remove an item"));
    toolsMenu.clickLabel("Parachute");
    REQUIRE(toolsMenu.seen("Confirm") && !toolsMenu.seen("Have 1") && !scene.lastGuid);
    toolsMenu.press(VK_ESCAPE);
    REQUIRE(toolsMenu.seen("Have 1") && !scene.lastGuid);
    toolsMenu.clickLabel("Parachute");
    toolsMenu.clickLabel("Confirm");
    REQUIRE(toolsMenu.seen("Have 0") && scene.lastGuid == 4 && scene.records[5].id == 6);
    game.enqueue(JobType::RemoveItem, 0x3c9c3511);
    advance(game, 1);
    REQUIRE(!scene.records[4].id && scene.records[6].quantity == 8 && scene.lastGuid == 5);
    toolsMenu.menu.unload();
}

static void travelDirections() {
    auto game = start();
    scene.position = {8.f, 3.f, 15.f};
    scene.forward = {.3f, .4f, .866f};
    scene.heading = 32.f;
    game.profile.moveMeters = 5;
    game.teleport(Trip::Down);
    REQUIRE(!game.travel && !scene.moves);
    scene.ground = true;
    scene.floor = 11.f;
    game.teleport(Trip::Down);
    REQUIRE(!game.travel && !scene.moves);
    scene.floor = 1.f;
    for (auto [trip, x, y, z] : {
        std::tuple{Trip::Forward, 11.f, 7.f, 15.f}, {Trip::Backward, 5.f, -1.f, 15.f},
        {Trip::Left, 4.f, 6.f, 15.f}, {Trip::Right, 12.f, 0.f, 15.f},
        {Trip::North, 8.f, 8.f, 15.f}, {Trip::South, 8.f, -2.f, 15.f}, {Trip::West, 3.f, 3.f, 15.f},
        {Trip::East, 13.f, 3.f, 15.f}, {Trip::Up, 8.f, 3.f, 20.f}, {Trip::Down, 8.f, 3.f, 10.f}
    }) {
        game.teleport(trip);
        REQUIRE(scene.frozen && game.travel && scene.moved == 1);
        game.teleport(Trip::North);
        advance(game, 3);
        REQUIRE(!scene.frozen && !game.travel && game.previousPlace);
        REQUIRE(std::abs(scene.position.x - x) < .001f && std::abs(scene.position.y - y) < .001f && scene.position.z == z);
        scene.heading = 8.f;
        game.teleport(Trip::Return);
        advance(game, 3);
        REQUIRE(scene.position.x == 8.f && scene.position.y == 3.f && scene.position.z == 15.f && scene.heading == 32.f);
    }
    scene.car = 10;
    scene.vehicles[10].position = {-5.f, 3.f, 4.f};
    scene.passenger = true;
    game.teleport(Trip::East);
    REQUIRE(!scene.frozen && !game.travel && scene.vehicles[10].position.x == -5.f);
    scene.passenger = false;
    game.teleport(Trip::East);
    advance(game, 4);
    REQUIRE(!scene.frozen && scene.moved == 10 && scene.vehicles[10].position.x == 0.f && scene.position.x == 8.f);
    game.teleport(Trip::Forward);
    scene.passenger = true;
    advance(game, 1);
    REQUIRE(!game.travel && !scene.frozen && scene.vehicles[10].position.x == 0.f);
    scene.car = 0;
    scene.frozen = true;
    game.teleport(Trip::West);
    REQUIRE(!game.travel && scene.frozen);
    scene.frozen = false;
    scene.entering = true;
    game.teleport(Trip::East);
    REQUIRE(!game.travel);
    scene.entering = false;
    game.teleport(Trip::North);
    scene.saving = true;
    advance(game, 1);
    REQUIRE(!game.travel && !scene.frozen && scene.position.y == 3.f);
    scene.saving = false;
    advance(game, 2);
    game.teleport(Trip::North);
    game.resetEffects();
    REQUIRE(!game.travel && !scene.frozen && scene.position.y == 3.f && !game.previousPlace);
}

static void travelLanding() {
    auto game = start();
    scene.position = {4.f, 8.f, 10.f};
    game.teleport(Trip::Waypoint);
    REQUIRE(!game.travel && !scene.moves);
    scene.hasPin = true;
    scene.pin = {1210.f, -500.f, -900.f};
    scene.collision = false;
    game.teleport(Trip::Waypoint);
    advance(game, 10);
    REQUIRE(scene.frozen && scene.position.x == 1210.f && scene.position.z > 0 && scene.collisionRequests > 5);
    scene.ground = true;
    scene.floor = 17.f;
    advance(game, 2);
    REQUIRE(scene.frozen && !game.previousPlace);
    scene.floor = 20.f;
    scene.collision = true;
    advance(game, 2);
    REQUIRE(scene.frozen);
    advance(game, 1);
    REQUIRE(!scene.frozen && scene.position.x == 1210.f && scene.position.y == -500.f && scene.position.z == 21.f);
    const auto last = game.previousPlace;
    REQUIRE(last && last->x == 4.f);
    scene.pin = {42.f, 500.f, 8.f};
    scene.water = true;
    scene.waterZ = 23.f;
    game.teleport(Trip::Waypoint);
    advance(game, 6);
    REQUIRE(!game.travel && !scene.frozen && scene.position.x == 1210.f && game.previousPlace == last);
    scene.ground = scene.water = false;
    game.profile.moveMeters = 750;
    game.teleport(Trip::South);
    advance(game, 93);
    REQUIRE(!game.travel && !scene.frozen && scene.position.y == -500.f && scene.position.z == 21.f && game.previousPlace == last);
    scene.collision = false;
    game.teleport(Trip::Return);
    advance(game, 92);
    REQUIRE(!game.travel && !scene.frozen && scene.position.y == -500.f && game.previousPlace == last);
    scene.ground = true;
    game.teleport(Trip::Return);
    advance(game, 10);
    REQUIRE(!scene.frozen && scene.position.x == 4.f && scene.position.z == 10.f);
    scene.floor = 3.f;
    game.teleport(Trip::West);
    advance(game, 19);
    REQUIRE(scene.position.x == -746.f && scene.position.z == 4.f && !scene.frozen);
    game.teleport(Trip::West);
    scene.switching = true;
    advance(game, 1);
    REQUIRE(scene.position.x == -746.f && !scene.frozen && !game.travel);
    scene.player = 2;
    advance(game, 1);
    REQUIRE(!game.previousPlace);
}

static void savedTravel(const fs::path& folder) {
    auto game = start();
    game.path = folder / "places.ini";
    scene.artwork = true;
    scene.position = {42.125f, -50.25f, 18.375f};
    scene.heading = -63.45f;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Teleport");
    keys.clickLabel("Distance");
    keys.clickArt("1");
    keys.clickArt("7");
    keys.clickLabel("Save");
    REQUIRE(game.profile.moveMeters == 17);
    keys.clickLabel("Saved locations");
    keys.clickLabel("Slot 1");
    keys.clickLabel("Teleport here");
    REQUIRE(!game.travel && !scene.moves);
    keys.clickLabel("Save location");
    REQUIRE(!game.profile.destinations[0]);
    keys.clickLabel("Confirm");
    REQUIRE(game.profile.destinations[0] && game.profile.destinations[0]->heading == scene.heading);
    keys.clickLabel("Rename location");
    keys.clickArt("P");
    keys.clickArt("I");
    keys.clickArt("E");
    keys.clickArt("R");
    keys.press(VK_SPACE);
    keys.press('3');
    keys.clickLabel("Save name");
    REQUIRE(game.profile.destinations[0]->name == "PIER 3");
    keys.clickLabel("Rename location");
    keys.press('Q');
    keys.press(VK_ESCAPE);
    REQUIRE(game.profile.destinations[0]->name == "PIER 3");
    keys.press(VK_BACK);
    keys.press('F', VK_CONTROL);
    keys.press('P');
    REQUIRE(keys.seen("PIER 3") && !keys.seen("Slot 2"));
    keys.press(VK_RETURN);
    keys.press(VK_RETURN);
    keys.press(VK_TAB);
    keys.press('G', VK_CONTROL);
    keys.press(VK_F2);
    keys.menu.unload();
    const auto profile = Profile::read(game.path);
    REQUIRE(profile == game.profile && profile.bindings.at('G' | Menu::controlKey) == "travel.slot.1");
    auto resumed = start();
    resumed.path = game.path;
    resumed.profile = profile;
    scene.player = 2;
    advance(resumed, 12);
    REQUIRE(resumed.ready && !resumed.previousPlace);
    Keyboard again(resumed);
    again.press('G', VK_CONTROL);
    REQUIRE(resumed.travel && scene.frozen);
    advance(resumed, 4);
    REQUIRE(!resumed.travel && scene.position.x == 42.125f && scene.position.y == -50.25f && scene.position.z == 18.375f);
    REQUIRE(scene.heading == -63.45f && !scene.frozen);
    scene.position.x = -351.f;
    again.press(VK_F2);
    again.clickLabel("Teleport");
    again.clickLabel("Saved locations");
    again.clickLabel("Slot 1");
    again.clickLabel("Save location");
    again.press(VK_ESCAPE);
    REQUIRE(resumed.profile.destinations[0]->x == 42.125f);
    again.clickLabel("Save location");
    again.clickLabel("Confirm");
    REQUIRE(resumed.profile.destinations[0]->x == -351.f && resumed.profile.destinations[0]->name == "PIER 3");
    again.clickLabel("Delete location");
    again.clickLabel("Confirm");
    REQUIRE(!resumed.profile.destinations[0] && !Profile::read(game.path).destinations[0]);
    again.press(VK_F2);
    again.press('G', VK_CONTROL);
    REQUIRE(!resumed.travel && !scene.frozen);
    again.menu.unload();
    std::ofstream(resumed.path) << "place.1=nan 2 3 4 Bad\nplace.2=1 2 3 4\nplace.3=0 1 999999 10 Outside\nplace.12=10 30 5 0 My House\nmoveMeters=-3\nitemQuantity=1000\n";
    const auto checked = Profile::read(resumed.path);
    REQUIRE(!checked.destinations[0] && !checked.destinations[1] && !checked.destinations[2]);
    REQUIRE(checked.moveMeters == 10 && checked.itemQuantity == 1 && checked.destinations[11]->name == "My House");
}

static void liveLocks(const fs::path& folder) {
    auto game = start();
    game.path = folder / "live-locks.ini";
    scene.artwork = true;
    auto& actor = scene.actors[1];
    auto& look = game.profile.looks[Jason];
    const Piece shirt{0x750001, 0x2413, 0xff0f0401}, coat{0x750004, 0x7241, 0xff0f0401};
    const Piece style{0x0204, 0x44e21c90, 0xff0f0401}, dye{0x0308, 0x44e21c90, 0xff0f0401};
    REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&shirt)));
    game.saveLook(Jason, 0);
    const auto original = game.profile.savedLooks[Jason][0];
    REQUIRE(original && original->look.parts[Hair].item == 0x0201);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.clickLabel("Hair");
    REQUIRE(!keys.seen("Save current") && !keys.seen("Reapply saved"));
    keys.clickLabel("Lock Hair");
    REQUIRE(look.hold[HairLock] && look.parts[Hair].item == 0x0201);
    keys.clickLabel("Lock Hair");
    keys.press(VK_F2);
    REQUIRE(pedWornRemove(game.player, 0x0201) && pedWornRemove(game.player, 0x0301));
    REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&style)));
    REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&dye)));
    REQUIRE(pedWornRemove(game.player, shirt.item));
    REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&coat)));
    actor.shape[0].value = .61f;
    game.toggleLock(Jason, HairLock);
    game.toggleLock(Jason, BodyLock);
    game.toggleLock(Jason, ClothingLock);
    const auto& control = catalog::controls.front();
    REQUIRE(look.parts[Hair] == style && look.parts[Dye] == dye);
    REQUIRE(look.shape.at(control.more) == 610 && look.clothing.front().key == coat);
    game.setPart(Jason, Hair, 0x0207);
    game.adjust(Jason, control, -50);
    advance(game, 40);
    REQUIRE(wearing(actor, 0x0207) && wearing(actor, dye.item) && !wearing(actor, style.item));
    REQUIRE(look.hold[BodyLock] && look.shape.at(control.more) == 560 && actor.shape[0].value == .56f);
    constexpr Lock features[]{HairLock, ClothingLock};
    game.loadLook(Jason, 0, features);
    advance(game, 40);
    REQUIRE(look.hold[HairLock] && look.hold[ClothingLock] && look.hold[BodyLock]);
    REQUIRE(wearing(actor, 0x0201) && wearing(actor, 0x0301) && wearing(actor, shirt.item));
    REQUIRE(!wearing(actor, 0x0207) && !wearing(actor, coat.item) && actor.shape[0].value == .56f);
    game.toggleLock(Jason, HairLock);
    game.setPart(Jason, Hair, style.item);
    game.toggleLock(Jason, HairLock);
    advance(game, 40);
    REQUIRE(wearing(actor, style.item) && look.hold[HairLock] && look.parts[Dye].item == 0x0301);
    game.toggleLock(Jason, ClothingLock);
    game.loadLook(Jason, 0, std::span(features).last(1));
    scene.loading = true;
    advance(game, 2);
    actor = leadActor(Jason);
    REQUIRE(pedWornEquip(game.player, reinterpret_cast<const uint8_t*>(&coat)));
    scene.loading = false;
    advance(game, 50);
    REQUIRE(wearing(actor, style.item) && wearing(actor, coat.item) && !wearing(actor, shirt.item));
    REQUIRE(actor.shape[0].value == .56f && !look.hold[ClothingLock]);
    REQUIRE(game.profile.savedLooks[Jason][0] == original && game.profile.looks[Lucia] == Appearance{});
    game.commit();
    auto restart = start();
    restart.profile = Profile::read(game.path);
    advance(restart, 40);
    REQUIRE(wearing(scene.actors[1], style.item) && !wearing(scene.actors[1], shirt.item));
    REQUIRE(scene.actors[1].shape[0].value == .56f && wearing(scene.actors[2], 0x0202));
}

static void wholeLooks(const fs::path& folder) {
    auto game = start();
    game.path = folder / "looks.ini";
    scene.artwork = true;
    const Piece shirt{0x750001, 0x2413, 0xff0f0411}, other{0x750003, 0x2123, 0xff0f0401};
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&shirt)));
    REQUIRE(pedWornEquip({2}, reinterpret_cast<const uint8_t*>(&other)));
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.clickLabel("Saved looks");
    keys.clickLabel("Slot 1");
    const auto initialEquips = scene.equips;
    keys.clickLabel("Load look");
    REQUIRE(!game.profile.savedLooks[Jason][0] && scene.equips == initialEquips && !scene.morphs);
    keys.clickLabel("Save to slot");
    keys.clickLabel("Cancel");
    REQUIRE(!game.profile.savedLooks[Jason][0]);

    auto& jason = game.profile.looks[Jason];
    jason.size = 112;
    jason.hold[BodyLock] = true;
    game.setPart(Jason, Head, 0x0009);
    game.setPart(Jason, Hair, 0x0208);
    game.setPart(Jason, ToneSlot, 0x0109);
    game.setPart(Jason, Dye, 0x0309);
    const auto& control = catalog::controls.front();
    jason.shape[control.more] = -270;
    advance(game, 40);
    keys.clickLabel("Save to slot");
    keys.clickLabel("Confirm");
    REQUIRE(game.profile.savedLooks[Jason][0] && !game.profile.savedLooks[Lucia][0]);
    const auto first = game.profile.savedLooks[Jason][0]->look;
    REQUIRE(first.parts == jason.parts && jason.hold[BodyLock] && first.shape == jason.shape && first.size == jason.size);
    REQUIRE(first.clothing.size() == 1 && first.clothing.front().key == shirt);
    scene.actors[1].controls = 0;
    jason.size = 100;
    game.saveLook(Jason, 0);
    REQUIRE(game.profile.savedLooks[Jason][0]->look == first);
    scene.actors[1].controls = 2;
    scene.player = 2;
    advance(game, 18);
    game.saveLook(Jason, 0);
    REQUIRE(game.profile.savedLooks[Jason][0]->look == first);
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Lucia");
    REQUIRE(!keys.seen("Facial hair"));
    keys.clickLabel("Saved looks");
    keys.clickLabel("Slot 1");
    REQUIRE(keys.seen("Empty"));
    auto& lucia = game.profile.looks[Lucia];
    game.setPart(Lucia, Head, leadHeads[Lucia]);
    game.setPart(Lucia, Hair, 0x0206);
    REQUIRE(pedWornRemove(game.player, 0x0302));
    advance(game, 45);
    lucia.donor = 0xc109b0fcfa934ae2ULL;
    lucia.strength = 65;
    lucia.shade = 20;
    lucia.hold[HairLock] = true;
    lucia.hold[ToneLock] = true;
    lucia.hold[FaceLock] = true;
    lucia.size = 104;
    keys.clickLabel("Save to slot");
    keys.clickLabel("Confirm");
    const auto disk = Profile::read(game.path);
    REQUIRE(disk == game.profile && disk.savedLooks[Jason][0]->look == first);
    REQUIRE(disk.savedLooks[Lucia][0]);
    const auto second = disk.savedLooks[Lucia][0]->look;
    REQUIRE(second.donor == lucia.donor && second.shade == 20 && second.strength == 65);
    REQUIRE(second.parts[Head].item == leadHeads[Lucia] && second.parts[Hair].item == 0x0206);
    REQUIRE(second.undyed && !second.parts[Dye].item && second.shape.at(control.more) == 420);
    REQUIRE(second.size == 104 && lucia.hold[HairLock]);
    keys.press(VK_F2);
    keys.menu.unload();

    auto restart = start();
    restart.path = game.path;
    restart.profile = Profile::read(game.path);
    restart.profile.looks = {};
    restart.setPart(Lucia, Head, 0x0008);
    restart.profile.looks[Lucia].hold[FaceLock] = true;
    advance(restart, 40);
    REQUIRE(wearing(scene.actors[2], 0x0008));
    restart.loadLook(Lucia, 0, completeLook);
    REQUIRE(restart.profile.looks[Lucia] == second && restart.profile.looks[Jason] == Appearance{});
    REQUIRE(restart.profile.looks[Lucia].hold[FaceLock] && !restart.profile.looks[Lucia].hold[HairLock]);
    restart.loadLook(Jason, 0, completeLook);
    REQUIRE(restart.profile.looks[Lucia] == second && restart.profile.looks[Jason] == first);
    REQUIRE(!restart.profile.looks[Jason].hold[BodyLock]);
    REQUIRE(Profile::read(game.path) == restart.profile);
    advance(restart, 80);
    REQUIRE(wearing(scene.actors[1], 9) && wearing(scene.actors[1], 0x0109));
    REQUIRE(wearing(scene.actors[1], 0x0208) && wearing(scene.actors[1], 0x0309));
    REQUIRE(scene.actors[1].shape[1].value == .27f);
    scene.player = 2;
    advance(restart, 80);
    REQUIRE(wearing(scene.actors[2], leadHeads[Lucia]) && !wearing(scene.actors[2], 8));
    REQUIRE(wearing(scene.actors[2], 0x0206) && !wearing(scene.actors[2], 0x0302));
    REQUIRE(wearing(scene.actors[2], 0x3421) && wearing(scene.actors[1], 0x3421));
    REQUIRE(restart.profile.savedLooks == disk.savedLooks && !scene.payCalls);
}

static void bodyPresets(const fs::path& folder) {
    auto game = start();
    game.path = folder / "presets.ini";
    auto& actor = scene.actors[1];
    actor.controls = 0;
    for (auto control : catalog::controls) {
        actor.shape[actor.controls++] = {control.more, .1f};
        if (control.less && control.more != 0x4c92b04a) actor.shape[actor.controls++] = {control.less, 0.f};
    }
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.clickLabel("Body");
    auto& look = game.profile.looks[Jason];
    const Key hip = 0x6c83d62b, thigh = 0x525a6395, chest = 0xfbc18785, biceps = 0xc0fd5915;
    std::ranges::find(actor.shape, hip, &VhBodyControl::id)->value = .52f;
    advance(game, 6);
    keys.clickLabel("Muscle presets");
    keys.clickLabel("Athletic");
    REQUIRE(keys.seen("Selected"));
    advance(game, 5);
    REQUIRE(look.shape.at(biceps) == 550 && look.shape.at(thigh) == 100);
    REQUIRE(look.shape.at(hip) == 520);
    keys.clickLabel("Bodybuilder");
    REQUIRE(look.shape.at(biceps) == 1600);
    keys.clickLabel("Athletic");
    keys.clickLabel("Athletic");
    REQUIRE(look.shape.at(biceps) == 550);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Body fat presets");
    keys.clickLabel("Thin");
    REQUIRE(look.shape.at(thigh) == -400 && look.shape.at(chest) == -25 && look.shape.at(0x4c92b04a) == 0);
    keys.clickLabel("Enormous");
    REQUIRE(look.shape.at(thigh) == 3000 && look.shape.at(chest) == 850);
    keys.clickLabel("Original");
    REQUIRE(look.shape.at(thigh) == 100 && look.shape.at(biceps) == 550);
    keys.clickLabel("Soft");
    advance(game, 10);
    REQUIRE(look.shape.at(thigh) == 350 && look.shape.at(chest) == 163 && look.shape.at(hip) == 520);
    const auto live = std::ranges::find(actor.shape, thigh, &VhBodyControl::id);
    REQUIRE(live != std::end(actor.shape) && live->value == .35f);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Lock Body");
    keys.clickLabel("Player size");
    keys.press(VK_RIGHT);
    REQUIRE(look.size == 101 && look.hold[BodyLock]);
    keys.press(VK_RETURN);
    REQUIRE(look.size == 100);
    keys.press(VK_RIGHT);
    keys.press(VK_F2);
    REQUIRE(Profile::read(game.path) == game.profile);
    REQUIRE(game.profile.looks[Lucia] == Appearance{});
    keys.menu.unload();
}

static void characterBodies(const fs::path& folder) {
    for (const auto who : {Jason, Lucia}) {
        auto game = start();
        game.path = folder / std::format("{}-body.ini", names[who]);
        scene.player = who + 1;
        auto& actor = scene.actors[scene.player];
        actor.controls = 0;
        constexpr Key belly = 0xefc858c0, muscle = 0x860a629a, shoulder = 0x6d8264ca, hipWidth = 0x6c83d62b;
        for (const auto& control : catalog::controls) {
            if ((who == Lucia && control.more == 0xc0fd5915) || (who == Jason && control.more == hipWidth)) continue;
            actor.shape[actor.controls++] = {control.more, .3f};
            if (control.less && control.more != muscle) actor.shape[actor.controls++] = {control.less, 0.f};
        }
        auto& look = game.profile.looks[who];
        look.size = 108;
        look.shade = 15;
        look.parts[Hair] = {0x325, 0x44e21c90, 0xff0f0401};
        scene.artwork = true;
        advance(game, 24);
        Keyboard keys(game);
        keys.press(VK_F2);
        keys.clickLabel("Appearance");
        keys.clickLabel(names[who]);
        keys.clickLabel("Body");
        keys.clickLabel("Character presets");
        advance(game, 6);
        REQUIRE(look.parts[Hair].item == Key(0x201 + who) && !look.shade);
        const auto original = look;
        REQUIRE(keys.seen("Story characters"));
        keys.press('F', VK_CONTROL);
        for (char c : std::string("CAL HAM")) keys.press(c);
        REQUIRE(keys.seen("Cal Hampton"));
        keys.press(VK_RETURN);
        keys.press(VK_RETURN);
        advance(game, 12);
        keys.frame();
        REQUIRE(keys.seen("Matches"));
        REQUIRE(look.shape.at(belly) == 1000 && look.shape.at(muscle) == 100);
        REQUIRE(look.shape.at(shoulder) == -100 && look.shape.contains(hipWidth) == (who == Lucia));
        if (who == Lucia) REQUIRE(look.shape.at(hipWidth) == original.shape.at(hipWidth));
        REQUIRE(look.shape.contains(0xc0fd5915) == (who == Jason));
        REQUIRE(actor.model == models[who] && !scene.equips);
        auto expected = original;
        expected.shape = look.shape;
        REQUIRE(look == expected && game.profile.looks[1 - who] == Appearance{});
        const auto fat = std::ranges::find(actor.shape, belly, &VhBodyControl::id);
        const auto upper = std::ranges::find(actor.shape, shoulder, &VhBodyControl::id);
        REQUIRE(fat->value == 1.f && upper->value == 0.f && (upper + 1)->value == .1f);
        keys.press(VK_ESCAPE);
        keys.press(VK_ESCAPE);
        keys.clickLabel("Lock Body");
        keys.press(VK_F2);
        REQUIRE(Profile::read(game.path).looks[who] == look);
        fat->value = .1f;
        advance(game, 15);
        REQUIRE(fat->value == 1.f && look.size == 108);
        keys.menu.unload();
    }
}

static void playerSize() {
    scene = Scene{};
    alignas(16) std::array<float, 384> data{};
    scene.memory = reinterpret_cast<uintptr_t>(data.data());
    scene.length = sizeof data;
    scene.writable = true;
    CharacterModel model{scene.memory, scene.memory + 0x100, scene.memory + 0x500};
    const auto physics = scene.memory + 0x400;
    std::memcpy(data.data() + 0x38 / 4, &physics, sizeof physics);
    const int offsets[] = {0x40 / 4, 0x260 / 4, 0x2e0 / 4, 0x450 / 4};
    for (int i : offsets) {
        data[i] = data[i + 5] = data[i + 10] = 1.f;
        data[i + 7] = data[i + 11] = -.06f;
        data[i + 12] = 450.f;
        data[i + 14] = 17.f;
    }
    const auto baseline = data;
    PlayerSize scale{};
    REQUIRE(scale.apply(model, 110));
    REQUIRE(scene.writes == 8);
    for (int i : offsets) {
        REQUIRE(std::abs(data[i + 7] - .034f) < .00001f && data[i + 7] == data[i + 11]);
        REQUIRE(data[i + 12] == 450.f && data[i + 14] == 17.f);
    }
    REQUIRE(scale.apply(model, 110) && scene.writes == 8);
    data[offsets[1] + 7] = data[offsets[1] + 11] = -.06f;
    REQUIRE(scale.apply(model, 110) && scene.writes == 10);
    REQUIRE(scale.apply(model, 133));
    REQUIRE(std::abs(data[offsets[0] + 7] - .25f) < .00001f);
    REQUIRE(!scale.apply({}, 100));
    REQUIRE(scale.apply(model, 100) && std::memcmp(data.data(), baseline.data(), sizeof data) == 0 && !scale.entity);
    for (int i : offsets) data[i + 7] = data[i + 11] = 0.f;
    REQUIRE(scale.apply(model, 110) && scale.limit == 125);
    REQUIRE(!scale.apply({}, 100));
    REQUIRE(scale.apply(model, 110) && std::abs(data[offsets[0] + 7] - .1f) < .00001f);
    REQUIRE(scale.apply(model, 100));
    data = baseline;

    data[offsets[1] + 12] += 10.f;
    data[offsets[2] + 11] = .12f;
    data[offsets[3] + 13] = std::numeric_limits<float>::quiet_NaN();
    auto writes = scene.writes;
    REQUIRE(scale.apply(model, 120));
    REQUIRE(scene.writes == writes + 2);
    REQUIRE(data[offsets[1] + 7] == -.06f && data[offsets[2] + 7] == -.06f && data[offsets[3] + 7] == -.06f);
    REQUIRE(scale.apply(model, 100));
    data = baseline;
    scene.denied = scene.memory + 0x40 + 0x2c;
    REQUIRE(!scale.apply(model, 120) && std::memcmp(data.data(), baseline.data(), sizeof data) == 0);
    scene.denied = 0;
    data[offsets[0] + 7] = .03f;
    writes = scene.writes;
    REQUIRE(!scale.apply(model, 120) && scene.writes == writes);
    data[offsets[0] + 7] = data[offsets[0] + 11] = .31f;
    REQUIRE(!scale.apply(model, 120) && scene.writes == writes);
    scene = Scene{};
}

static void resetEffects(const fs::path& folder) {
    auto game = start();
    game.path = folder / "reset.ini";
    scene.artwork = true;
    scene.car = 10;
    auto& p = game.profile;
    for (const auto& toggle : switches) p.*toggle.enabled = true;
    p.clock = Fixed;
    p.effect = Blast;
    p.relationship = true;
    p.professional.fill(true);
    p.bindings.emplace(0x248, "health");
    p.looks[Lucia].hold.fill(true);
    p.looks[Lucia].size = 116;
    p.looks[Jason].size = 101;
    p.looks[Jason].hold[BodyLock] = true;
    p.looks[Jason].shape[catalog::controls.front().more] = 610;
    game.chooseWeather(static_cast<Key>(catalog::weather[1].key));
    advance(game, 15);
    const Piece top{0x750002, 0x4521, 0xff0f0411};
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&top)));
    game.saveLook(Jason, 1);
    const auto slot = p.savedLooks[Jason][1];
    REQUIRE(slot && slot->look.size == 101 && p.looks[Jason].hold[BodyLock]);
    p.cash[Jason] = {300, true};
    p.cash[Lucia] = {2100, true};
    p.shared[Stash - 1] = {800, true};
    p.shared[Checking - 1] = {1000, true};
    Keyboard keys(game);
    keys.press(VK_F2);
    REQUIRE(!keys.seen("Compatibility"));
    keys.clickLabel("Settings");
    keys.clickLabel("Reset all effects");
    keys.clickLabel("Cancel");
    REQUIRE(p.health && p.stamina && p.cash[Jason].hold && p.looks[Lucia].hold[FaceLock]);
    REQUIRE(!scene.drowning && scene.vehicles[10].boost == 0x587b20f4U && scene.weather);
    keys.clickLabel("Reset all effects");
    keys.clickLabel("Confirm");
    REQUIRE(static_cast<const Toggles&>(p) == Toggles{});
    REQUIRE(!p.weather && p.effect == Normal && p.clock == Story && !p.relationship);
    REQUIRE(!p.professional[Jason] && !p.professional[Lucia]);
    for (const auto& look : p.looks) {
        REQUIRE(look.size == 100);
        REQUIRE(std::ranges::none_of(look.hold, std::identity{}));
    }
    REQUIRE(!p.cash[Jason].hold && !p.cash[Lucia].hold && p.cash[Lucia].target == 2100);
    REQUIRE(!p.shared[Stash - 1].hold && !p.shared[Checking - 1].hold && p.shared[Checking - 1].target == 1000);
    REQUIRE(p.bindings.at(0x248) == "health" && p.savedLooks[Jason][1] == slot);
    REQUIRE(!scene.payCalls && scene.drowning && !scene.vehicles[10].boost && !scene.vehicles[10].capacity && !scene.weather);
    REQUIRE(Profile::read(game.path) == p);
    keys.press(VK_F2);
    keys.menu.unload();
    game.loadLook(Jason, 1, completeLook);
    REQUIRE(p.looks[Jason] == slot->look);
    game.enqueue(JobType::Spawn, catalog::vehicles.front().key);
    game.startWardrobe(WardrobeAction::All);
    game.reveal = 0;
    game.requestMoney(Pocket);
    REQUIRE(game.closet.running && !game.jobs.empty() && game.funds[Pocket].requested);
    game.resetEffects();
    REQUIRE(!game.closet.running && game.jobs.empty() && game.reveal == -1 && !game.funds[Pocket].requested);
    REQUIRE(!game.appearance.requested[Jason][BodyLock]);
    advance(game, 30);
    REQUIRE(!scene.grants && !scene.spawned && !scene.payCalls && !scene.map);
    REQUIRE(p.savedLooks[Jason][1] == slot && Profile::read(game.path) == p);
}

static void submenuArrows() {
    auto game = start();
    scene.artwork = true;
    game.profile.looks[Jason].hold[BodyLock] = true;
    game.profile.looks[Jason].shape[catalog::controls.front().more] = 420;
    Keyboard keys(game);
    const auto arrow = [](std::string_view title, std::string_view status) {
        for (int n = 0; n < scene.labels; ++n) if (scene.captions[n] == title) {
            for (int j = 0; j < scene.labels; ++j) {
                if (scene.captions[j] != status || std::abs(scene.captionY[j] - scene.captionY[n]) > .01f) continue;
                for (int k = 0; k < scene.labels; ++k)
                    if (std::string_view(scene.captions[k]) == "›" &&
                        scene.captionX[k] > scene.captionX[j] && std::abs(scene.captionY[k] - scene.captionY[j]) < .02f) return true;
            }
        }
        return false;
    };
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    REQUIRE(arrow("Body", "Locked"));
    keys.clickLabel("›", 1, 4);
    REQUIRE(keys.seen("Muscle presets"));
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Money");
    keys.frame(1100);
    REQUIRE(arrow("Wallet", "$300") && arrow("BuckMe", "$1,000") && keys.seen("No money limit"));
    REQUIRE(!keys.seen("Stash") && !keys.seen("Family Savings"));
    REQUIRE(!scene.moneyReads[VH_MONEY_STASH] && !scene.moneyReads[VH_MONEY_SAVINGS]);
    keys.clickLabel("Wallet");
    REQUIRE(keys.seen("Hold exact balance") && keys.seen("Restore on load"));
    keys.press(VK_ESCAPE);
    keys.clickLabel("›", 1, 1);
    REQUIRE(keys.seen("Set balance") && keys.seen("Hold exact balance") && keys.seen("Restore on load"));
    REQUIRE(keys.seen("BuckMe") && !keys.seen("Stash") && !keys.seen("Family Savings"));
    keys.menu.unload();
}

static void firstPerson(const fs::path& folder) {
    auto game = start();
    game.path = folder / "view.ini";
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.clickLabel("First person", 4);
    keys.clickArt("K");
    keys.press(VK_F2);
    keys.press('K', VK_CONTROL);
    advance(game, 10);
    REQUIRE(game.camera.firstPerson && Profile::read(game.path).firstPerson && scene.firstPersonRequests == 1);
    scene.car = 10;
    advance(game, 5);
    REQUIRE(!game.camera.firstPerson && game.profile.firstPerson && scene.viewReleases == 1);
    scene.car = 0;
    scene.camera = false;
    advance(game, 3);
    REQUIRE(scene.firstPersonRequests == 1 && !scene.renderRequests);
    scene.camera = true;
    advance(game, 3);
    REQUIRE(game.camera.firstPerson && scene.firstPersonRequests == 2);
    keys.press('K', VK_CONTROL);
    advance(game, 10);
    REQUIRE(!game.camera.firstPerson && !Profile::read(game.path).firstPerson && scene.viewReleases == 2);
    keys.press('K', VK_CONTROL);
    advance(game, 2);
    game.recoverCamera();
    advance(game, 10);
    REQUIRE(!game.profile.firstPerson && !game.camera.firstPerson && !game.camera.checkAt && scene.viewRequests == 1);
    keys.press('K', VK_CONTROL);
    advance(game, 2);
    REQUIRE(game.camera.firstPerson);
    game.resetEffects();
    REQUIRE(!game.camera.firstPerson && !game.profile.firstPerson);
    const auto attempts = scene.firstPersonRequests;
    scene.camSupported = false;
    keys.press('K', VK_CONTROL);
    advance(game, 10);
    REQUIRE(!game.camera.firstPerson && !game.profile.firstPerson && scene.firstPersonRequests == attempts + 1);
    keys.menu.unload();
}

static void cameraRecovery(const fs::path& folder) {
    auto game = start();
    game.path = folder / "camera.ini";
    scene.artwork = true;
    scene.camera = false;
    scene.scriptedCam = 0x10e;
    scene.view = 2;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Player");
    REQUIRE(!scene.renderRequests && !scene.camScans);
    keys.press(VK_END);
    keys.clickLabel("Recover camera", 4);
    keys.clickArt("K");
    REQUIRE(game.profile.bindings.at(0x24b) == "camera.recover");
    keys.press(VK_HOME);
    keys.clickLabel("Full health", 4);
    keys.clickArt("H");
    keys.press(VK_F2);
    REQUIRE(!game.playing && Profile::read(game.path).bindings == game.profile.bindings);
    keys.press('H', VK_CONTROL);
    REQUIRE(!game.profile.health);
    scene.switching = true;
    keys.press('K', VK_CONTROL);
    scene.switching = false;
    scene.blending = true;
    keys.press('K', VK_CONTROL);
    scene.blending = false;
    scene.saving = true;
    keys.press('K', VK_CONTROL);
    REQUIRE(!scene.renderRequests && !scene.viewRequests);
    scene.saving = false;
    keys.press('K', VK_CONTROL);
    REQUIRE(scene.camera && scene.scriptedCam == -1 && scene.deactivated == 1);
    REQUIRE(scene.renderRequests == 1 && scene.focusCleared == 1 && scene.viewRequests == 1);
    const auto scans = scene.camScans;
    keys.press('K', VK_CONTROL);
    keys.frame(210);
    REQUIRE(scene.renderRequests == 1 && game.camera.checkAt && !scene.viewReleases);
    scene.view = 0;
    keys.frame(105);
    REQUIRE(game.camera.checkAt && game.playing && scene.viewReleases == 1);
    keys.frame(160);
    REQUIRE(!game.camera.checkAt && game.notice == "Gameplay camera restored.");
    advance(game, 30);
    REQUIRE(scene.camScans == scans && scene.viewReleases == 1);
    scene.car = 10;
    keys.press(VK_F2);
    keys.clickLabel("Player");
    keys.press(VK_END);
    keys.clickLabel("Recover camera");
    keys.frame(260);
    REQUIRE(scene.renderRequests == 2 && scene.camScans == scans && scene.viewRequests == 1 && !game.camera.checkAt);
    keys.press(VK_F2);
    scene.car = 0;
    scene.camera = false;
    scene.camBlocked = true;
    scene.view = 2;
    keys.press('K', VK_CONTROL);
    advance(game, 30);
    REQUIRE(!game.camera.checkAt && scene.viewReleases == 2 && !scene.camera);
    keys.press('K', VK_CONTROL);
    scene.player = 2;
    advance(game, 1);
    REQUIRE(!game.camera.checkAt && scene.viewReleases == 3);
    scene.camSupported = false;
    scene.camBlocked = false;
    advance(game, 12);
    keys.press('K', VK_CONTROL);
    advance(game, 24);
    REQUIRE(scene.camera && !game.camera.checkAt && scene.viewReleases == 3 && game.notice.find("still held") != std::string::npos);
    scene.view = 0;
    keys.press('K', VK_CONTROL);
    advance(game, 3);
    REQUIRE(!game.camera.checkAt && game.notice == "Gameplay camera restored." && scene.viewReleases == 3);
    scene.camSupported = true;
    keys.press('K', VK_CONTROL);
    advance(game, 2);
    REQUIRE(scene.viewReleases == 4);
    scene.view = 2;
    advance(game, 24);
    REQUIRE(!game.camera.checkAt && game.notice.find("still held") != std::string::npos);
    keys.menu.unload();
}

static void renderers(const fs::path& folder) {
    REQUIRE(!Renderer::detect().native);
    for (const auto name : {L"tequila_native.dll", L"hustler_game.dll"}) {
        const auto file = folder / name;
        for (const bool patched : {false, true}) {
            fs::copy_file(patched ? TEST_RENDERER : TEST_ENGINE, file, fs::copy_options::overwrite_existing);
            const auto module = LoadLibraryW(file.c_str());
            REQUIRE(module);
            const auto renderer = Renderer::detect();
            REQUIRE(renderer.native && (renderer.refreshVertices != nullptr) == patched && (renderer.suppressVignette != nullptr) == patched);
            if (patched) {
                REQUIRE(renderer.refreshVertices(0x100000010, 0x200000020));
                renderer.suppressVignette(true);
                REQUIRE(scene.vignetteHidden);
                renderer.suppressVignette(false);
                REQUIRE(!scene.vignetteHidden);
            }
            REQUIRE(FreeLibrary(module) && !Renderer::detect().native);
        }
    }
}

static void vignetteRemoval(const fs::path& folder) {
    const auto path = folder / "vignette.ini";
    SetEnvironmentVariableW(L"LARP_VIGNETTE", L"0");
    SetEnvironmentVariableW(L"LARP_AIM_VIGNETTE", nullptr);
    SetEnvironmentVariableW(L"LARP_DARK_EDGES", nullptr);
    {
        auto game = start();
        game.path = path;
        scene.artwork = true;
        Keyboard keys(game);
        keys.press(VK_F2);
        keys.clickLabel("Player");
        REQUIRE(!game.vignetteRemovedAtLaunch && !game.profile.noVignette);
        keys.clickLabel("Remove vignette");
        REQUIRE(keys.seen("On (restart)") && Profile::read(path).noVignette);
        game.releaseAssists(true);
        advance(game, 40);
        REQUIRE(!game.vignetteRemovedAtLaunch && game.profile.noVignette);
        keys.clickLabel("Remove vignette");
        REQUIRE(!keys.seen("(restart)") && !Profile::read(path).noVignette);
        keys.clickLabel("Remove vignette");
        keys.menu.unload();
    }
    SetEnvironmentVariableW(L"LARP_AIM_VIGNETTE", L"0");
    SetEnvironmentVariableW(L"LARP_DARK_EDGES", L"0");
    {
        auto game = start();
        game.path = path;
        game.profile = Profile::read(path);
        scene.artwork = true;
        Keyboard keys(game);
        keys.press(VK_F2);
        keys.clickLabel("Player");
        REQUIRE(game.vignetteRemovedAtLaunch && game.profile.noVignette && !keys.seen("(restart)"));
        keys.clickLabel("Remove vignette");
        REQUIRE(keys.seen("Off (restart)") && !Profile::read(path).noVignette);
        keys.clickLabel("Remove vignette");
        REQUIRE(!keys.seen("(restart)") && Profile::read(path).noVignette);
        game.resetEffects();
        REQUIRE(!Profile::read(path).noVignette && game.notice.find("Restart") != std::string::npos);
        keys.menu.unload();
    }
    {
        static std::vector<bool> changes;
        changes.clear();
        Runtime game;
        game.path = path;
        game.profile.noVignette = true;
        game.renderer.suppressVignette = [](bool hide) { changes.push_back(hide); };
        advance(game, 12);
        REQUIRE(changes == std::vector<bool>{true});
        Keyboard keys(game);
        keys.press(VK_F2);
        keys.clickLabel("Player");
        keys.clickLabel("Remove vignette");
        REQUIRE(!keys.seen("(restart)") && !Profile::read(path).noVignette);
        REQUIRE((changes == std::vector<bool>{true, false}));
        keys.clickLabel("Remove vignette");
        REQUIRE(!keys.seen("(restart)") && Profile::read(path).noVignette);
        advance(game, 40);
        REQUIRE((changes == std::vector<bool>{true, false, true}));
        game.resetEffects();
        REQUIRE((changes == std::vector<bool>{true, false, true, false}));
        REQUIRE(!Profile::read(path).noVignette && game.notice.find("Restart") == std::string::npos);
        keys.menu.unload();
    }
    for (const auto key : {L"LARP_VIGNETTE", L"LARP_AIM_VIGNETTE", L"LARP_DARK_EDGES"}) SetEnvironmentVariableW(key, nullptr);
}

static void menuPosition(const fs::path& folder) {
    auto game = start();
    game.path = folder / "position.ini";
    scene.artwork = true;
    Keyboard keys(game);
    keys.frame(16);
    REQUIRE(!scene.mouseReads);
    scene.mouse.buttons = 1;
    keys.press(VK_F2);
    REQUIRE(keys.seen("PENG BOY") && keys.seen("Story mode"));
    const auto original = game.profile.menu;
    keys.move(.19f, .11f);
    keys.move(.19f, .11f, 1);
    keys.move(.63f, .45f, 1);
    keys.move(.63f, .45f);
    const auto saved = game.profile.menu;
    REQUIRE(saved.x > original.x && saved.y > original.y);
    REQUIRE(Profile::read(game.path).menu == saved);
    keys.clickLabel("Player");
    REQUIRE(keys.seen("Full health"));
    keys.clickLabel("×");
    REQUIRE(!game.blocked && !scene.owner);
    const int reads = scene.mouseReads;
    keys.move(.5f, .3f, 1);
    keys.move(.5f, .3f);
    REQUIRE(reads == scene.mouseReads && Profile::read(game.path).menu == saved);
    keys.press(VK_F2);
    REQUIRE(game.profile.menu == saved && keys.seen("Story mode"));
    keys.move(.63f, .45f, 1);
    keys.move(-.35f, -.85f, 1);
    keys.move(-.35f, -.85f);
    keys.press(VK_F2);
    REQUIRE(!game.blocked);
    const auto clipped = Profile::read(game.path);
    REQUIRE(clipped.menu.x < 0 && clipped.menu.y < 0);

    auto restored = start();
    restored.profile = clipped;
    restored.path = game.path;
    Keyboard again(restored);
    again.menu.key(VK_F2, false, false, false);
    again.frame(16);
    REQUIRE(restored.blocked && restored.profile == clipped);
    again.frame(500);
    REQUIRE(restored.blocked && restored.profile == clipped);
    again.menu.key(VK_F2, false, true, false);
    again.frame(200);
    REQUIRE(restored.blocked && restored.profile.menu == original && Profile::read(game.path).menu == original);
    again.menu.key(VK_F2, true, false, false);
    again.frame(16);
    REQUIRE(restored.blocked && Profile::read(game.path).menu == original);
    again.clickLabel("Vehicles");
    again.move(.18f, .11f, 1);
    again.move(.999f, .995f, 1);
    again.move(.999f, .995f);
    REQUIRE(restored.profile.menu.y > 90000);
    again.menu.key(VK_F2, false, false, false);
    again.frame(16);
    REQUIRE(restored.blocked && again.seen("Repair & clean"));
    again.frame(660);
    again.menu.key(VK_F2, true, false, false);
    again.frame(16);
    REQUIRE(restored.blocked && restored.profile.menu == original && again.seen("Repair & clean"));
    again.press(VK_F2);
    REQUIRE(!restored.blocked && !scene.owner && Profile::read(game.path).menu == original);
}

static void menuArtwork() {
    auto game = start();
    scene.artwork = true;
    Keyboard keys(game);
    const auto image = [](std::string_view name) {
        for (int i = 0; i < scene.pictures; ++i)
            if (scene.paths[scene.image[i]] == name) return i;
        return -1;
    };
    keys.press(VK_F2);
    const int banner = image("coast"), title = image("title");
    REQUIRE(banner >= 0 && title >= 0 && image("search") >= 0);
    REQUIRE(scene.imageWidth[banner] > scene.imageWidth[title] && scene.imageY[banner] == scene.imageY[title]);
    REQUIRE(scene.imageY[banner] + scene.imageHeight[banner] * .5f < scene.imageY[image("search")]);
    std::vector<std::string> icons;
    for (int i = 0; i < scene.labels; ++i) {
        if (std::string_view(scene.captions[i]) != "›") continue;
        int icon = -1;
        for (int j = 0; j < scene.pictures; ++j) {
            if (scene.imageY[j] >= scene.captionY[i] && scene.imageY[j] <= scene.captionY[i] + scene.captionHeight[i] &&
                scene.imageX[j] < scene.captionX[i]) icon = j;
        }
        REQUIRE(icon >= 0);
        icons.emplace_back(scene.paths[scene.image[icon]]);
    }
    REQUIRE(!icons.empty());
    for (const auto& name : icons) {
        keys.clickArt(name);
        REQUIRE(image(name) >= 0 && image("vi") >= 0 && image("title") < 0);
        keys.clickLabel("←");
        REQUIRE(keys.seen("Story mode"));
    }
    keys.press(VK_END);
    keys.press('F', VK_CONTROL);
    REQUIRE(keys.seen("Settings"));
    const int key = image("K");
    REQUIRE(key >= 0);
    const float y = scene.imageY[key];
    keys.clickArt("M");
    REQUIRE(keys.seen("Money") && !keys.seen("Settings"));
    REQUIRE(image("K") >= 0 && scene.imageY[image("K")] == y);
    keys.clickArt("Z");
    REQUIRE(keys.seen("No matches") && image("K") >= 0 && scene.imageY[image("K")] == y);
    keys.clickLabel("Clear search");
    REQUIRE(keys.seen("Player") && keys.seen("Settings"));
    keys.menu.unload();
    REQUIRE(scene.freed == scene.textures);
}

static void mouseControls() {
    auto game = start();
    Keyboard keys(game);
    scene.artwork = true;
    scene.mouse.x = .108f;
    scene.mouse.y = .213f;
    scene.mouse.buttons = 1;
    keys.press(VK_F2);
    keys.frame(16);
    REQUIRE(keys.seen("Player") && !keys.seen("Full health") && scene.pictures > 10);
    keys.move(.108f, .213f);
    keys.clickLabel("Player");
    keys.clickLabel("Full health");
    REQUIRE(game.profile.health);
    keys.clickLabel("Full health", 4);
    REQUIRE(keys.seen("Shortcut  /  Full health"));
    keys.clickArt("H");
    REQUIRE(game.profile.bindings.at(0x248) == "health");
    keys.clickLabel("Shortcut");
    keys.clickArt("Shift");
    keys.clickArt("Ctrl");
    keys.clickArt("J");
    REQUIRE(game.profile.bindings.at(0x14a) == "health" && game.profile.bindings.size() == 1);
    keys.clickLabel("Shortcut");
    keys.clickLabel("Numpad");
    keys.clickArt("6");
    REQUIRE(game.profile.bindings.at(VK_NUMPAD6) == "health");
    keys.clickLabel("Shortcut");
    keys.clickLabel("Numpad");
    keys.clickArt("Shift");
    keys.clickArt("6");
    REQUIRE(game.profile.bindings.at(0x100 | VK_NUMPAD6) == "health");
    keys.clickLabel("Shortcut");
    keys.clickLabel("Remove shortcut");
    REQUIRE(game.profile.bindings.size() == 1);
    keys.clickLabel("Remove shortcut");
    REQUIRE(game.profile.bindings.empty());
    keys.click(.6f, .5f, 2);
    REQUIRE(keys.seen("Story mode"));
    keys.clickArt("search");
    keys.clickArt("M");
    keys.click(scene.mouse.x, scene.mouse.y);
    REQUIRE(keys.seen("Find  /  MM"));
    keys.clickArt("Backspace");
    for (char c : std::string("ONEX")) keys.clickArt(std::string(1, c));
    REQUIRE(keys.seen("No matches"));
    keys.clickArt("Backspace");
    keys.clickArt("Y");
    REQUIRE(keys.seen("Money") && !keys.seen("Appearance"));
    keys.clickLabel("Show results");
    keys.clickLabel("Money");
    keys.clickLabel("Wallet");
    keys.clickLabel("Target amount");
    keys.clickArt("3");
    keys.clickArt("5");
    keys.clickArt("0");
    keys.clickArt("Arrow_Left");
    keys.clickArt("Arrow_Up");
    keys.clickLabel("Save target");
    REQUIRE(game.profile.cash[Jason].target == 360 && !scene.payCalls);
    keys.clickLabel("Set balance");
    REQUIRE(keys.seen("Confirm") && !scene.payCalls);
    keys.clickLabel("Cancel");
    REQUIRE(!scene.payCalls);
    keys.clickLabel("Set balance");
    keys.clickLabel("Confirm");
    advance(game, 20);
    REQUIRE(scene.payCalls == 1 && scene.balances[Pocket] == 360);
    keys.clickLabel("←");
    keys.clickLabel("←");
    keys.clickLabel("×", 1, 1);
    REQUIRE(keys.seen("Appearance"));
    keys.clickLabel("Time & weather");
    keys.clickLabel("›");
    REQUIRE(game.profile.clock == Fixed);
    keys.clickLabel("‹");
    REQUIRE(game.profile.clock == Story);
    keys.clickLabel("←");
    keys.clickLabel("Vehicles");
    keys.clickLabel("Spawn a vehicle");
    REQUIRE(keys.seen("1 / "));
    scene.mouse.wheel -= WHEEL_DELTA / 2;
    keys.frame(16);
    REQUIRE(keys.seen("1 / "));
    scene.mouse.wheel -= WHEEL_DELTA / 2;
    keys.frame(16);
    REQUIRE(keys.seen("2 / "));
    keys.move(.387f, .245f, 1);
    keys.move(.387f, .652f, 1);
    keys.move(.387f, .652f);
    const auto lastPage = std::to_string(catalog::vehicles.size());
    REQUIRE(keys.seen(lastPage) && !keys.seen("2 / " + lastPage));
    keys.clickLabel("←");
    keys.clickLabel("←");
    keys.clickArt("search");
    keys.clickArt("C");
    keys.clickLabel("Clear search");
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Jason") && keys.seen("Lucia") && !keys.seen("Capture current look"));
    keys.clickLabel("←");
    scene.focused = false;
    keys.move(.08f, .21f, 1);
    scene.focused = true;
    keys.frame(16);
    REQUIRE(keys.seen("Story mode"));
    keys.move(.08f, .21f);
    keys.clickLabel("×");
    REQUIRE(!scene.owner && !game.blocked && !scene.spawned && !scene.padClaims);
    keys.press(VK_F2);
    keys.menu.unload();
    REQUIRE(!scene.owner && !game.blocked && scene.freed == scene.textures && scene.releases == scene.nextClaim);
}

static void keyboardMessages() {
    auto game = start();
    Keyboard keys(game);
    WNDCLASSA kind{};
    kind.lpfnWndProc = DefWindowProcA;
    kind.hInstance = GetModuleHandleW(nullptr);
    kind.lpszClassName = "sgaWindowClass";
    REQUIRE(RegisterClassA(&kind));
    const auto window = CreateWindowExA(0, kind.lpszClassName, "", WS_POPUP, 0, 0, 320, 180, nullptr, nullptr, kind.hInstance, nullptr);
    const auto other = CreateWindowExA(0, "Static", "", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, kind.hInstance, nullptr);
    REQUIRE(window && other);
    const auto reaches = [](HWND target, UINT type, WPARAM key, LPARAM flags = 1) {
        REQUIRE(PostMessageA(target, type, key, flags));
        MSG message{};
        REQUIRE(PeekMessageA(&message, target, type, type, PM_REMOVE));
        return message.message == type && message.wParam == key;
    };

    REQUIRE(reaches(window, WM_KEYDOWN, 'W'));
    keys.press(VK_F2);
    REQUIRE(!reaches(window, WM_KEYDOWN, 'W'));
    REQUIRE(!reaches(window, WM_KEYDOWN, 'W', (1 << 30) | 1));
    REQUIRE(!reaches(window, WM_KEYDOWN, VK_SPACE));
    REQUIRE(!reaches(window, WM_KEYDOWN, VK_RETURN));
    REQUIRE(!reaches(window, WM_SYSKEYDOWN, VK_F10));
    REQUIRE(reaches(window, WM_KEYUP, 'W'));
    REQUIRE(reaches(other, WM_KEYDOWN, 'W'));
    REQUIRE(reaches(window, WM_KEYDOWN, VK_SNAPSHOT));
    REQUIRE(reaches(window, WM_KEYDOWN, VK_LWIN));
    REQUIRE(reaches(window, WM_KEYDOWN, VK_GAMEPAD_A));
    REQUIRE(reaches(window, WM_SYSKEYDOWN, VK_F4, (1 << 29) | 1));
    REQUIRE(reaches(window, WM_SYSKEYDOWN, VK_TAB, (1 << 29) | 1));
    keys.press('F', VK_CONTROL);
    REQUIRE(!reaches(window, WM_KEYDOWN, 'P'));
    keys.press('P');
    REQUIRE(keys.seen("Player") && !keys.seen("Vehicles"));
    keys.press(VK_ESCAPE);
    keys.press(VK_F2);
    REQUIRE(reaches(window, WM_KEYDOWN, 'W'));
    keys.press(VK_F2);
    REQUIRE(!reaches(window, WM_KEYDOWN, 'A'));
    scene.owner = 77;
    keys.frame(16);
    REQUIRE(reaches(window, WM_KEYDOWN, 'A'));
    scene.owner = 0;
    keys.press(VK_F2);
    REQUIRE(!reaches(window, WM_KEYDOWN, 'D'));
    keys.menu.unload();
    REQUIRE(reaches(window, WM_KEYDOWN, 'D'));
    DestroyWindow(other);
    DestroyWindow(window);
    UnregisterClassA(kind.lpszClassName, kind.hInstance);
}

static void cameraMouse(const wchar_t* receiverClass) {
    auto game = start();
    Keyboard keys(game);
    scene.artwork = true;

    std::promise<std::array<HWND, 3>> windows;
    std::binary_semaphore drained(0);
    std::atomic<int> motion = 0, presses = 0, other = 0, timers = 0;
    std::jthread receiver([&](std::stop_token stopped) {
        WNDCLASSW kind{};
        kind.lpfnWndProc = DefWindowProcW;
        kind.hInstance = GetModuleHandleW(nullptr);
        kind.lpszClassName = receiverClass;
        RegisterClassW(&kind);
        const auto camera = CreateWindowExW(0, kind.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, kind.hInstance, nullptr);
        kind.lpszClassName = L"sgaWindowClass";
        RegisterClassW(&kind);
        const auto window = CreateWindowExW(0, kind.lpszClassName, L"", WS_POPUP, 0, 0, 320, 180, nullptr, nullptr, kind.hInstance, nullptr);
        const auto overlay = CreateWindowExW(0, L"Static", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, nullptr, kind.hInstance, nullptr);
        std::stop_callback quit(stopped, [thread = GetCurrentThreadId()] { PostThreadMessageW(thread, WM_QUIT, 0, 0); });
        windows.set_value({camera, window, overlay});
        MSG message{};
        while (GetMessageW(&message, nullptr, 0, 0) > 0) {
            if (message.message == WM_INPUT) {
                if (message.hwnd == camera) ++motion;
                if (message.hwnd == overlay) ++other;
            } else if (message.message == WM_KEYDOWN && message.hwnd == window) ++presses;
            else if (message.message == WM_TIMER) ++timers;
            else if (message.message == WM_APP) drained.release();
        }
        DestroyWindow(camera);
        DestroyWindow(window);
        DestroyWindow(overlay);
        UnregisterClassW(receiverClass, kind.hInstance);
        UnregisterClassW(kind.lpszClassName, kind.hInstance);
    });

    const auto [camera, window, overlay] = windows.get_future().get();
    REQUIRE(camera && window && overlay);
    RAWINPUTDEVICE mouse{1, 2, 0, camera};
    REQUIRE(RegisterRawInputDevices(&mouse, 1, sizeof mouse));
    const auto move = [&](bool reachesGame) {
        const int before = motion, keysBefore = presses, foreign = other, clock = timers;
        REQUIRE(PostMessageW(window, WM_KEYDOWN, 'W', 1));
        REQUIRE(PostMessageW(camera, WM_INPUT, RIM_INPUTSINK, 0));
        REQUIRE(PostMessageW(overlay, WM_INPUT, RIM_INPUTSINK, 0));
        REQUIRE(PostMessageW(camera, WM_TIMER, 1, 0));
        REQUIRE(PostMessageW(camera, WM_APP, 0, 0));
        REQUIRE(drained.try_acquire_for(std::chrono::seconds(3)));
        REQUIRE(motion == before + (reachesGame ? 1 : 0));
        REQUIRE(presses == keysBefore + (game.blocked ? 0 : 1));
        REQUIRE(other == foreign + 1 && timers == clock + 1);
    };

    move(true);
    keys.press(VK_F2);
    move(false);
    keys.clickLabel("Player");
    REQUIRE(keys.seen("Full health"));
    keys.move(.13f, .11f, 1);
    keys.move(.3f, .25f, 1);
    keys.move(.3f, .25f);
    keys.press(VK_GAMEPAD_RIGHT_THUMBSTICK_RIGHT);
    REQUIRE(!scene.padClaims && game.blocked);
    move(false);
    keys.menu.key(VK_F2, false, false, false);
    keys.frame(16);
    keys.frame(660);
    keys.menu.key(VK_F2, true, false, false);
    keys.frame(16);
    move(false);
    keys.clickLabel("×");
    move(true);

    keys.press(VK_F2);
    move(false);
    mouse.hwndTarget = overlay;
    REQUIRE(RegisterRawInputDevices(&mouse, 1, sizeof mouse));
    keys.frame(300);
    move(true);
    mouse.hwndTarget = camera;
    REQUIRE(RegisterRawInputDevices(&mouse, 1, sizeof mouse));
    keys.frame(300);
    move(false);
    scene.owner = 77;
    keys.frame(16);
    move(true);
    scene.owner = 0;
    keys.press(VK_F2);
    move(false);
    keys.press(VK_F2);
    move(true);
    keys.press(VK_F2);
    move(false);
    keys.menu.unload();
    move(true);
    mouse.dwFlags = RIDEV_REMOVE;
    mouse.hwndTarget = nullptr;
    REQUIRE(RegisterRawInputDevices(&mouse, 1, sizeof mouse));
}

static void controls(const fs::path& folder) {
    Runtime game = start();
    game.path = folder / "keyboard.ini";
    game.profile.bindings.emplace(0x400 | VK_GAMEPAD_DPAD_DOWN, "stamina");
    Keyboard keys(game);
    REQUIRE(scene.claimed[VK_F2] && scene.claimed[VK_F3] && scene.claimed[VK_F4]);
    REQUIRE(!scene.claimed[VK_F5] && !scene.claimed[VK_OEM_3] && !scene.padClaims);
    REQUIRE(game.profile.bindings.empty());
    keys.press(VK_GAMEPAD_DPAD_RIGHT, VK_GAMEPAD_RIGHT_SHOULDER);
    keys.press(VK_GAMEPAD_DPAD_DOWN, VK_GAMEPAD_LEFT_SHOULDER);
    keys.press(VK_F5);
    keys.press(VK_OEM_3);
    REQUIRE(!game.profile.stamina && !game.blocked && !scene.owner && !scene.blockedKey);
    keys.press(VK_F2);
    REQUIRE(game.blocked && keys.seen("Story mode") && keys.seen("Appearance"));
    for (DWORD pad = VK_GAMEPAD_A; pad <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT; ++pad) {
        keys.press(pad);
        REQUIRE(game.blocked && keys.seen("Story mode") && keys.seen("1 / "));
    }
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Full health") && keys.seen("First person"));
    keys.press(VK_END);
    REQUIRE(keys.seen("Skills") && keys.seen("Recover camera"));
    keys.press(VK_ESCAPE);
    for (DWORD key : {VK_F3, VK_F4, VK_F5, VK_F6, VK_OEM_3}) keys.press(key);
    REQUIRE(game.blocked && keys.seen("Story mode") && !scene.reports);
    scene.owner = 41;
    keys.frame();
    REQUIRE(!game.blocked && scene.owner == 41);
    keys.press(VK_F2);
    REQUIRE(!game.blocked && scene.owner == 41);
    scene.owner = 0;
    keys.press(VK_F2);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Full health"));
    keys.press(VK_TAB);
    REQUIRE(keys.seen("Shortcut  /  Full health"));
    keys.press(VK_GAMEPAD_DPAD_DOWN, VK_GAMEPAD_RIGHT_SHOULDER);
    REQUIRE(keys.seen("Shortcut  /  Full health") && game.profile.bindings.empty());
    scene.conflict = true;
    keys.press('K', VK_CONTROL);
    REQUIRE(keys.seen("Already used") && game.profile.bindings.empty());
    scene.conflict = false;
    keys.press('H', VK_CONTROL);
    REQUIRE(game.profile.bindings.at(0x248) == "health");
    keys.press(VK_DOWN);
    keys.press(VK_TAB);
    keys.press('H', VK_CONTROL);
    REQUIRE(keys.seen("In use") && game.profile.bindings.size() == 1);
    keys.press(VK_NUMPAD2);
    REQUIRE(game.profile.bindings.at(VK_NUMPAD2) == "stamina" && !scene.padClaims);
    keys.press(VK_F2);
    REQUIRE(!game.blocked && !scene.owner && !scene.ownerMask);
    REQUIRE(Profile::read(game.path).bindings == game.profile.bindings);
    scene.owner = 19;
    keys.press('H', VK_CONTROL);
    keys.press(VK_F2);
    REQUIRE(!game.profile.health && !game.blocked);
    scene.owner = 0;
    scene.conflict = true;
    keys.press('H', VK_CONTROL);
    REQUIRE(!game.profile.health);
    scene.conflict = false;
    keys.press('H', VK_CONTROL);
    REQUIRE(game.profile.health && scene.blockedKey == 'H');
    keys.press(VK_NUMPAD2);
    REQUIRE(game.profile.stamina);
    keys.press(VK_F2);
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Jason") && keys.seen("Lucia") && !keys.seen("Capture current look"));
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Hair"));
    keys.press(VK_DOWN);
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Lock Hair"));
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    keys.press('F', VK_CONTROL);
    for (const char c : std::string("PONYTAIL")) keys.press(c);
    REQUIRE(keys.seen("Messy Ponytail"));
    keys.press(VK_RETURN);
    keys.press(VK_HOME);
    bool found = false;
    for (int tries = 0; tries < 18; ++tries) {
        keys.press(VK_RETURN);
        if (game.profile.looks[Lucia].parts[Hair].item == 0xf2dd4d8dU) { found = true; break; }
        keys.press(VK_DOWN);
    }
    REQUIRE(found && game.profile.looks[Jason].parts[Hair].item == 0x0201 && !game.profile.looks[Jason].hold[HairLock]);
    keys.press(VK_F3);
    REQUIRE(game.blocked);
    keys.press(VK_F2);
    keys.press(VK_F2);
    keys.press('F', VK_CONTROL);
    for (char c : std::string("SHORT")) keys.press(c);
    REQUIRE(keys.seen("Shortcuts") && !keys.seen("Appearance"));
    keys.press(VK_RETURN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Assign a shortcut") && keys.seen("ViceHook console"));
    REQUIRE(keys.seen("F2") && keys.seen("F3") && keys.seen("F4"));
    REQUIRE(keys.seen("Ctrl + H") && keys.seen("Num 2"));
    keys.press('F', VK_CONTROL);
    keys.press('F');
    keys.press('3');
    REQUIRE(keys.seen("Vehicle action") && !keys.seen("Toggle trainer"));
    keys.press(VK_ESCAPE);
    keys.press('F', VK_CONTROL);
    for (char c : std::string("STAMINA")) keys.press(c);
    keys.press(VK_RETURN);
    keys.press(VK_TAB);
    keys.press(VK_DELETE);
    REQUIRE(game.profile.bindings.size() == 1 && !game.profile.bindings.contains(VK_NUMPAD2));
    REQUIRE(!keys.seen("Num 2") && keys.seen("No matches"));
    keys.press(VK_BACK);
    keys.press(VK_END);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Assign a shortcut"));
    keys.press('F', VK_CONTROL);
    for (char c : std::string("FULL HEALTH")) keys.press(c);
    keys.press(VK_RETURN);
    keys.press(VK_RETURN);
    keys.press('Q', VK_SHIFT);
    REQUIRE(game.profile.bindings.size() == 1 && game.profile.bindings.at(0x151) == "health");
    keys.press(VK_ESCAPE);
    keys.press(VK_BACK);
    REQUIRE(keys.seen("Shift + Q") && !keys.seen("Ctrl + H"));
    keys.press(VK_F2);
    REQUIRE(Profile::read(game.path).bindings == game.profile.bindings);
    keys.press('H', VK_CONTROL);
    REQUIRE(game.profile.health);
    keys.press('Q', VK_SHIFT);
    REQUIRE(!game.profile.health);
    keys.press(VK_F2);
    keys.press(VK_RETURN);
    keys.press(VK_TAB);
    keys.press(VK_TAB);
    REQUIRE(keys.seen("Remove shortcut"));
    keys.press(VK_ESCAPE);
    REQUIRE(!game.profile.bindings.empty());
    keys.press(VK_TAB);
    keys.press(VK_TAB);
    keys.press(VK_RETURN);
    REQUIRE(game.profile.bindings.empty() && !game.profile.health);
    keys.press(VK_BACK);
    keys.clickLabel("Wardrobe & map");
    REQUIRE(keys.seen("Reveal map"));
    keys.press(VK_RETURN);
    REQUIRE(!game.closet.running && keys.seen("Confirm"));
    keys.press(VK_ESCAPE);
    REQUIRE(!game.closet.running);
    keys.press(VK_BACK);
    keys.press(VK_UP);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Wallet"));
    keys.press(VK_RETURN);
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    for (char c : std::string("12500")) keys.press(c);
    keys.press(VK_RETURN);
    REQUIRE(game.profile.cash[Jason].target == 12500 && !scene.payCalls);
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    advance(game, 15);
    REQUIRE(!scene.payCalls);
    keys.press(VK_RETURN);
    advance(game, 20);
    REQUIRE(scene.payCalls == 1 && scene.balances[Pocket] == 12500);
    keys.press(VK_F4);
    REQUIRE(game.blocked);
    keys.press(VK_F2);
    REQUIRE(!game.blocked);
}

static void eventVehicles() {
    auto game = start();
    Keyboard keys(game);
    auto& event = scene.vehicles[7];
    event.present = true;
    event.population = 8;
    event.position = {2, 0, 0};
    event.lock = 2;
    event.ignition = 0x3000;
    event.tracker = 0x8bc8be8d;
    auto& owned = scene.vehicles[6];
    owned.present = owned.personal = true;
    owned.position = {1, 0, 0};
    owned.lock = 2;
    keys.frame(300);
    REQUIRE(keys.seen("UNLOCK & CLEAR SECURITY") && game.vehicles.best.car.a == 7);
    REQUIRE(!event.unlocks && !event.stolen);
    keys.press(VK_F3);
    REQUIRE(event.lock == 1 && !event.ignition && !event.tracker && !owned.unlocks && !event.starts);
    event.lock = 7;
    advance(game, 7);
    REQUIRE(event.lock == 1);
    scene.approaching = 7;
    scene.entering = true;
    event.ignition = 0x2000;
    keys.frame(300);
    REQUIRE(!keys.seen("F3") && !event.ignition);
    scene.entering = false;
    scene.approaching = 0;
    scene.car = 7;
    advance(game, 50);
    REQUIRE(game.security.empty());
    scene.car = 0;
    owned.personal = false;
    event.ignition = 0x1000;
    keys.frame(300);
    REQUIRE(keys.seen("UNLOCK IGNITION") && game.vehicles.best.car.a == 7);
    keys.press(VK_F3);
    REQUIRE(!event.ignition && !owned.unlocks && !event.starts);
    event.alarm = event.stolen = true;
    event.tracker = 0x8bc8be8d;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    advance(game, 60);
    event.personalLock = true;
    event.readable = false;
    keys.frame(300);
    REQUIRE(keys.seen("F3"));
    event.personal = true;
    const auto unlocks = event.unlocks;
    keys.press(VK_F3);
    REQUIRE(event.unlocks == unlocks && event.personalLock);
    ++event.generation;
    event.personal = false;
    event.position = {6, 0, 0};
    owned.present = false;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    game.vehicleService(Service::Unlock);
    REQUIRE(!event.personalLock && event.unlocks == unlocks + 1);
}

static void autoNitrous(const fs::path& folder) {
    auto game = start();
    game.path = folder / "boost.ini";
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Vehicles");
    REQUIRE(keys.seen("Auto-fit nitrous") && keys.seen("Infinite nitrous"));
    keys.clickLabel("Auto-fit nitrous");
    keys.press(VK_F2);
    REQUIRE(Profile::read(game.path).autoNitrous && !game.profile.nitrous);
    auto& stock = scene.vehicles[6];
    auto& factory = scene.vehicles[7];
    auto& hybrid = scene.vehicles[8];
    auto& bike = scene.vehicles[9];
    stock.present = factory.present = hybrid.present = bike.present = true;
    factory.boost = 0x587b20f4;
    factory.charge = .32f;
    hybrid.boost = 0x1b6f6504;
    bike.model = 0x7812;
    scene.car = 6;
    scene.entering = true;
    advance(game, 5);
    REQUIRE(!stock.fits && !stock.refills);
    scene.entering = false;
    advance(game, 20);
    REQUIRE(stock.fits == 1 && stock.boost == factory.boost && stock.charge == 1.f);
    REQUIRE(!stock.overrides && !stock.removals && !stock.starts && stock.refills == 1);
    stock.charge = .5f;
    advance(game, 20);
    REQUIRE(stock.charge == .5f && stock.fits == 1 && !stock.overrides);
    game.profile.nitrous = true;
    advance(game, 12);
    REQUIRE(stock.charge == 1.f && stock.refills > 2 && stock.fits == 1);
    game.profile.nitrous = false;
    scene.car = 7;
    advance(game, 20);
    REQUIRE(!stock.boost && stock.removals == 1 && !factory.fits && !factory.refills && factory.charge == .32f);
    scene.car = 8;
    advance(game, 20);
    REQUIRE(factory.boost == 0x587b20f4 && !factory.removals);
    REQUIRE(hybrid.boost == 0x1b6f6504 && !hybrid.fits && hybrid.capacity == 100.f && hybrid.refills == 1);
    scene.car = 9;
    scene.passenger = true;
    advance(game, 10);
    REQUIRE(bike.fits == 1 && bike.boost == factory.boost && bike.refills == 1);
    REQUIRE(hybrid.boost == 0x1b6f6504 && !hybrid.removals && !hybrid.capacity);
    scene.passenger = false;
    scene.car = 0;
    advance(game, 1);
    REQUIRE(!bike.boost && bike.removals == 1);
    bike.acceptsKit = false;
    scene.car = 9;
    advance(game, 5);
    REQUIRE(!bike.capacity);
    advance(game, 15);
    REQUIRE(bike.capacity == 100.f && bike.overrides == 1 && bike.refills == 2 && bike.fits == 2);
    bike.charge = .15f;
    advance(game, 15);
    REQUIRE(bike.charge == .15f && bike.fits == 2);
    game.profile.autoNitrous = false;
    advance(game, 1);
    REQUIRE(!bike.capacity && bike.overrides == 2 && !bike.boost);
    scene.car = 6;
    game.profile.nitrous = true;
    advance(game, 5);
    REQUIRE(stock.capacity == 100.f && stock.fits == 1);
    game.profile.autoNitrous = true;
    advance(game, 15);
    REQUIRE(!stock.capacity && stock.fits == 2 && stock.boost == factory.boost);
    stock.boost = hybrid.boost;
    scene.car = 7;
    advance(game, 10);
    REQUIRE(stock.boost == hybrid.boost && stock.removals == 1 && factory.charge == 1.f);
    game.resetEffects();
    REQUIRE(factory.boost == 0x587b20f4 && !factory.removals && !Profile::read(game.path).autoNitrous);
    game.profile.autoNitrous = true;
    scene.car = 9;
    bike.acceptsKit = true;
    bike.activeKit = false;
    advance(game, 20);
    REQUIRE(bike.boost == factory.boost && bike.capacity == 100.f);
    ++bike.generation;
    bike.activeKit = true;
    bike.capacity = 0.f;
    advance(game, 20);
    REQUIRE(bike.boost == factory.boost && bike.removals == 1 && bike.overrides == 3);
    game.releaseAssists(true);
    REQUIRE(bike.boost == factory.boost && !game.boost.car.valid());
    keys.menu.unload();
}

static void vehicleActions() {
    auto game = start();
    Keyboard keys(game);
    auto& open = scene.vehicles[6];
    auto& locked = scene.vehicles[7];
    auto& flipped = scene.vehicles[8];
    open.present = locked.present = flipped.present = true;
    open.position = {1, 0, 0};
    locked.position = {3, 0, 0};
    locked.lock = 7;
    locked.personalLock = true;
    locked.ignition = 0x3000;
    flipped.position = {6, 0, 0};
    flipped.rotation = {0, 3.1f, 1.3f};
    flipped.upright = -1;
    flipped.lock = 2;
    keys.frame();
    REQUIRE(keys.seen("F3") && keys.seen("UNLOCK & CLEAR SECURITY") && !keys.seen("F4"));
    for (int i = 0; i < 10; ++i) keys.frame(16);
    REQUIRE(scene.poolChecks == 1);
    locked.position.x = 8;
    flipped.position.x = 2;
    keys.press(VK_F3);
    REQUIRE(!scene.unlock && !flipped.grounded);
    keys.frame(260);
    REQUIRE(keys.seen("FLIP UPRIGHT"));
    keys.press(VK_F3);
    REQUIRE(flipped.grounded == 1 && flipped.rotation.z == 1.3f && flipped.lock == 2);
    keys.frame(260);
    REQUIRE(keys.seen("UNLOCK VEHICLE"));
    keys.press(VK_F3);
    REQUIRE(flipped.lock == 1 && scene.unlock == 1 && !scene.repair);
    keys.frame(260);
    REQUIRE(!keys.seen("F3"));
    locked.position.x = 5;
    keys.frame(260);
    REQUIRE(keys.seen("F3"));
    keys.press(VK_F3);
    REQUIRE(locked.unlocks == 1 && !locked.personalLock && !locked.ignition && locked.lock == 1);
    locked.personalLock = true;
    keys.frame(260);
    REQUIRE(keys.seen("UNLOCK VEHICLE"));
    scene.car = 6;
    open.running = false;
    open.ignition = 0x1000;
    keys.press(VK_F3);
    REQUIRE(open.ignition && !open.starts && locked.personalLock);
    keys.frame(260);
    REQUIRE(keys.seen("UNLOCK IGNITION") && !keys.seen("UNLOCK VEHICLE"));
    const int scans = scene.poolChecks;
    keys.press(VK_F3);
    REQUIRE(!open.running && !open.starts && !open.ignition && open.unlocks == 1);
    keys.frame(260);
    REQUIRE(!keys.seen("F3"));
    keys.press(VK_F3);
    REQUIRE(!open.starts && open.unlocks == 1 && scans == scene.poolChecks);
    scene.car = 0;
    locked.personalLock = false;
    flipped.upright = 0.f;
    flipped.airborne = true;
    keys.frame(260);
    REQUIRE(!keys.seen("F3"));
    flipped.airborne = false;
    flipped.speed = 12.f;
    keys.frame(260);
    REQUIRE(!keys.seen("F3"));
    flipped.speed = 0;
    scene.entering = true;
    keys.frame(260);
    REQUIRE(!keys.seen("F3"));
    scene.entering = false;
    scene.camera = false;
    keys.frame(260);
    keys.press(VK_F3);
    REQUIRE(!keys.seen("F3") && flipped.grounded == 1);
    scene.camera = true;
    scene.saving = true;
    keys.press(VK_F3);
    REQUIRE(!keys.seen("F3") && flipped.grounded == 1);
    scene.saving = false;
    scene.owner = 42;
    keys.press(VK_F3);
    REQUIRE(!keys.seen("F3") && flipped.grounded == 1);
    scene.owner = 0;
    keys.press(VK_F2);
    keys.press(VK_F3);
    REQUIRE(game.blocked && flipped.grounded == 1 && !keys.seen("FLIP UPRIGHT"));
    keys.press(VK_F2);
    keys.frame(260);
    REQUIRE(keys.seen("FLIP UPRIGHT"));
    scene.position = {0, 0, 9};
    keys.press(VK_F3);
    REQUIRE(flipped.grounded == 1);
    game.vehicleService(Service::Repair);
    REQUIRE(scene.repair == 1);
    scene.position = {};
    scene.distant = 700;
    const int before = scene.poolChecks;
    for (int i = 0; i < 12; ++i) {
        scene.positionReads = 0;
        keys.frame(i == 0 ? 300 : 16);
        REQUIRE(scene.positionReads <= 65);
    }
    REQUIRE(keys.seen("FLIP UPRIGHT") && scene.poolChecks == before + 1);
    scene.positionReads = 0;
    keys.press(VK_F3);
    REQUIRE(scene.poolChecks == before + 1 && scene.positionReads <= 2 && flipped.grounded == 2);
}

static void vehicleTargeting() {
    auto game = start();
    Keyboard keys(game);
    auto& left = scene.vehicles[6];
    auto& ahead = scene.vehicles[7];
    auto& behind = scene.vehicles[8];
    auto& outside = scene.vehicles[9];
    for (auto* car : {&left, &ahead, &behind, &outside}) {
        car->present = true;
        car->lock = 2;
        car->tracker = 0x3a402c7e;
    }
    scene.position = {8, -3, 1};
    left.position = {10, -2, 1};
    ahead.position = {13, -3, 1};
    behind.position = {7, -3, 1};
    outside.position = {9, -3, 6};
    scene.forward = {2, 0, .45f};
    keys.frame();
    REQUIRE(keys.seen("UNLOCK & CLEAR SECURITY") && game.vehicles.best.car.a == 7);
    REQUIRE(keys.seen("DOORS") && keys.seen("TRACKER") && scene.partReads == 1);
    scene.forward = {0, -1, 0};
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 8);
    scene.forward = {};
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 8);
    scene.forward = {1, 0, 0};
    left.position.y = -3;
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 6);
    left.position.y = -2;
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 7);
    scene.forward = {2, 1, 0};
    keys.press(VK_F3);
    REQUIRE(left.unlocks == 1 && !left.tracker && scene.unlock == 1);
    REQUIRE(ahead.lock == 2 && behind.lock == 2 && outside.lock == 2);
    REQUIRE(ahead.tracker && behind.tracker && outside.tracker);

    scene.forward = {1, 0, 0};
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 7);
    ahead.speed = 8.f;
    keys.press(VK_F3);
    REQUIRE(!ahead.unlocks && !behind.unlocks);
    keys.frame(260);
    REQUIRE(game.vehicles.best.car.a == 8);
    ahead.speed = 0.f;
    ahead.upright = -1.f;
    keys.frame(260);
    REQUIRE(keys.seen("FLIP UPRIGHT"));
    keys.press(VK_F3);
    REQUIRE(ahead.grounded == 1 && ahead.tracker && ahead.lock == 2 && behind.tracker);
    keys.frame(260);
    keys.press(VK_F3);
    REQUIRE(ahead.lock == 1 && !ahead.tracker && behind.tracker && !outside.unlocks);
    behind.position = {9, -3, 1};
    behind.model = 0x2678;
    keys.frame(260);
    behind.model = 0x8910;
    keys.press(VK_F3);
    REQUIRE(!behind.unlocks);

    ahead.lock = behind.lock = 2;
    ahead.position = {11, -3, 1};
    scene.forward = {1, 0, 0};
    behind.position = {7, -3, 1};
    game.vehicleService(Service::Unlock);
    REQUIRE(behind.lock == 1 && behind.tracker && ahead.lock == 2);

    ahead.tracker = 0x3a402c7e;
    game.scanVehicles(Service::Context, 3);
    REQUIRE(game.vehicles.remaining && game.vehicles.best.car.a == 7);
    ahead.lock = 1;
    game.scanVehicles(Service::Context, 3);
    REQUIRE(!game.vehicles.best.car.valid() && ahead.tracker);
    ahead.lock = 2;
    game.scanVehicles(Service::Context, 3);
    const auto reads = scene.partReads;
    ++ahead.generation;
    game.scanVehicles(Service::Context, 3);
    REQUIRE(!game.vehicles.best.car.valid() && scene.partReads == reads);
}

static void vehiclePrompts() {
    auto game = start();
    Keyboard keys(game);
    auto& bike = scene.vehicles[7];
    const auto bmx = std::ranges::find(catalog::vehicles, std::string_view("Bmx"), &Choice::name);
    REQUIRE(bmx != catalog::vehicles.end());
    bike.model = bmx->key;
    bike.present = bike.stolen = true;
    bike.running = false;
    scene.car = 7;
    keys.frame(300);
    REQUIRE(!keys.seen("F3") && !keys.seen("STOLEN") && !keys.seen("REMOVE SECURITY"));
    REQUIRE(bike.stolen && !bike.unlocks && scene.partReads == 1);
    for (int i = 0; i < 10; ++i) keys.frame(16);
    REQUIRE(scene.partReads == 1);
    keys.press(VK_F3);
    REQUIRE(!bike.stolen && !bike.starts && !keys.seen("F3"));
    advance(game, 50);

    auto& car = scene.vehicles[8];
    scene.car = 8;
    car.present = car.alarm = true;
    car.alarmFlags = 1;
    car.alarmTime = 5000;
    keys.frame(300);
    REQUIRE(keys.seen("DISABLE ALARM") && !keys.seen("REMOVE SECURITY"));
    car.alarm = false;
    car.alarmFlags = 0;
    keys.press(VK_F3);
    REQUIRE(!car.unlocks && game.security.empty());
    car.partsKnown = car.readable = false;
    keys.frame(300);
    REQUIRE(!keys.seen("F3"));
    car.alarm = true;
    keys.frame(300);
    REQUIRE(keys.seen("DISABLE ALARM") && !keys.seen("TRACKER"));
    car.alarm = false;
    car.partsKnown = true;
    car.tracker = 0x2147f71c;
    keys.frame(300);
    REQUIRE(keys.seen("REMOVE TRACKER") && !keys.seen("ALARM"));
    car.readable = car.alarm = true;
    car.alarmFlags = 1;
    keys.frame(300);
    REQUIRE(keys.seen("REMOVE SECURITY") && keys.seen("ALARM / TRACKER"));
    scene.stars = 2;
    game.profile.speedometer = true;
    game.profile.speedCorner = 3;
    game.profile.speedUnit = 0;
    car.speed = 10.f;
    car.stolen = true;
    car.ignition = 0x3000;
    keys.frame(300);
    REQUIRE(keys.seen("REMOVE SECURITY") && keys.seen("STOLEN") && keys.seen("IGNITION") && keys.seen("ALARM") && keys.seen("TRACKER"));
    REQUIRE(!keys.seen("CLEAR STOLEN STATUS") && !car.unlocks && car.alarmTime == 5000);
    int law = -1, action = -1, details = -1, speed = -1;
    for (int i = 0; i < scene.labels; ++i) {
        const std::string_view text(scene.captions[i]);
        if (text == "CLEAR WANTED & HEAT") law = i;
        if (text == "REMOVE SECURITY") action = i;
        if (text.find("TRACKER") != std::string_view::npos) details = i;
        if (text == "36 km/h") speed = i;
    }
    REQUIRE(law >= 0 && action >= 0 && details >= 0 && speed >= 0);
    REQUIRE(scene.captionY[law] + scene.captionHeight[law] < scene.captionY[action]);
    REQUIRE(scene.captionY[action] + scene.captionHeight[action] < scene.captionY[details]);
    REQUIRE(scene.captionY[details] + scene.captionHeight[details] < scene.captionY[speed]);
    keys.press(VK_F3);
    REQUIRE(!car.stolen && !car.alarm && !car.alarmTime && !car.alarmFlags && !car.ignition && !car.tracker && !car.starts);
    keys.frame(300);
    REQUIRE(!keys.seen("F3") && keys.seen("F4") && keys.seen("36 km/h"));
}

static void hudPrompts() {
    auto game = start();
    Keyboard keys(game);
    scene.artwork = true;
    const auto checkPlacement = [] {
        const auto& box = scene.backdrop;
        REQUIRE(box.left > .01f && box.left < .04f && box.right < .36f);
        REQUIRE(box.top > .44f && box.bottom < .56f);
        REQUIRE(std::abs((box.top + box.bottom) * .5f - .5f) < .001f);
        for (int i = 0; i < scene.labels; ++i) {
            REQUIRE(scene.captionX[i] > box.left && scene.captionX[i] + getTextWidth(scene.captions[i], scene.captionHeight[i]) < box.right);
            REQUIRE(scene.captionY[i] > box.top && scene.captionY[i] + scene.captionHeight[i] < box.bottom);
        }
    };
    const auto picture = [](std::string_view name) {
        for (int n = 0; n < scene.pictures; ++n)
            if (scene.paths[scene.image[n]] == name) return n;
        return -1;
    };
    auto& car = scene.vehicles[8];
    scene.car = 8;
    car.present = car.stolen = true;
    for (auto [model, expected] : {std::pair{"Bmx", "bike"}, {"Sanchez", "bike"}, {"Dinghy", "boat"},
                                  {"Dodo", "plane"}, {"Maverick", "helicopter"}, {"Buffalo", "vehicle"}}) {
        const auto record = std::ranges::find(catalog::allVehicles, std::string_view(model), &Choice::name);
        REQUIRE(record != catalog::allVehicles.end());
        car.model = record->key;
        keys.frame(300);
        REQUIRE(!keys.seen("STOLEN") && picture(expected) < 0 && picture("F3") < 0);
        car.alarm = true;
        keys.frame(300);
        REQUIRE(keys.seen("STOLEN / ALARM") && picture(expected) >= 0 && picture("F4") < 0);
        car.alarm = false;
        const int key = picture("F3"), icon = picture(expected);
        REQUIRE(key >= 0 && scene.imageX[key] < scene.imageX[icon] && scene.imageX[icon] < scene.captionX[0]);
        REQUIRE(scene.imageX[key] > .01f && scene.captionX[0] < .1f);
        checkPlacement();
    }
    car.stolen = false;
    car.alarmFlags = 1;
    car.alarm = true;
    keys.frame(300);
    REQUIRE(keys.seen("DISABLE ALARM") && picture("F3") >= 0 && picture("F4") < 0);
    REQUIRE(std::abs(scene.imageY[picture("F3")] - .5f) < .002f);
    checkPlacement();
    car.stolen = true;
    car.tracker = 0x2147f71c;
    car.ignition = 0x3000;
    scene.stars = 3;
    keys.frame(350);
    REQUIRE(keys.seen("CLEAR WANTED & HEAT") && keys.seen("REMOVE SECURITY") && keys.seen("TRACKER"));
    const int vehicle = picture("F3"), police = picture("F4"), star = picture("wanted");
    REQUIRE(vehicle >= 0 && police >= 0 && star >= 0);
    REQUIRE(scene.imageY[police] + scene.imageHeight[police] * .5f < scene.imageY[vehicle] - scene.imageHeight[vehicle] * .5f);
    REQUIRE(std::abs(scene.imageX[vehicle] - scene.imageX[police]) < .002f);
    REQUIRE(scene.imageWidth[star] < scene.imageHeight[star]);
    checkPlacement();
    const int loaded = scene.textures;
    for (int i = 0; i < 12; ++i) keys.frame(16);
    REQUIRE(scene.textures == loaded);
    scene.car = 0;
    car.position = {2, 0, 0};
    car.lock = 2;
    keys.frame(300);
    REQUIRE(keys.seen("UNLOCK & CLEAR SECURITY") && keys.seen("DOORS / STOLEN / IGNITION / ALARM / TRACKER"));
    REQUIRE(picture("F3") >= 0 && picture("F4") >= 0 && scene.textures == loaded);
    checkPlacement();
    scene.camera = false;
    keys.frame(16);
    REQUIRE(picture("F3") < 0 && picture("F4") < 0 && !scene.labels);
    scene.camera = true;
    scene.stars = 0;
    scene.heat = 4;
    car.present = false;
    keys.frame(400);
    REQUIRE(picture("known") >= 0 && picture("wanted") < 0 && keys.seen("CLEAR POLICE HEAT"));
    REQUIRE(picture("F3") < 0 && picture("F4") >= 0);
    REQUIRE(std::abs(scene.imageY[picture("F4")] - .5f) < .002f);
    checkPlacement();
    keys.press(VK_F2);
    REQUIRE(!keys.seen("REMOVE SECURITY") && !keys.seen("CLEAR POLICE HEAT"));
    keys.clickLabel("Money");
    REQUIRE(picture("wallet") >= 0 && picture("buckme") >= 0 && picture("cash") >= 0);
    keys.menu.unload();
    REQUIRE(scene.freed == scene.textures);
}

static void vehicleSecurity() {
    auto game = start();
    Keyboard keys(game);
    auto& parked = scene.vehicles[7];
    auto& other = scene.vehicles[9];
    parked.present = other.present = true;
    parked.position = {2, 0, 0};
    other.position = {0, -2, 0};
    parked.generation = 3;
    parked.lock = 11;
    parked.doors[0] = 2;
    parked.doors[3] = 5;
    parked.personalLock = true;
    parked.ignition = 0x3040;
    parked.running = false;
    parked.stolen = parked.wanted = parked.alarm = true;
    parked.alarmTime = 15000;
    parked.tracker = 0xbcd8a25f;
    parked.trim = 0x12345678;
    other.tracker = 0x6cfddd3e;
    other.stolen = true;
    scene.stars = 2;
    keys.frame();
    keys.press(VK_F3);
    REQUIRE(parked.lock == 1 && parked.doors[0] == 1 && parked.doors[3] == 1 && !parked.personalLock);
    REQUIRE(!parked.starts && !parked.running && parked.ignition == 0x40);
    REQUIRE(!parked.alarm && !parked.alarmTime && !parked.stolen && !parked.wanted && !parked.influence);
    REQUIRE(!parked.tracker && parked.trim == 0x12345678 && !scene.fuel && !scene.repair && !scene.payCalls);
    REQUIRE(other.tracker && other.stolen && scene.stars == 2 && !scene.starClears);
    parked.ignition |= 0x2000;
    parked.tracker = 0x3a402c7e;
    advance(game, 7);
    REQUIRE(parked.ignition == 0x40 && !parked.tracker);

    scene.car = 9;
    keys.frame(260);
    REQUIRE(keys.seen("REMOVE SECURITY") && keys.seen("STOLEN") && keys.seen("TRACKER") && other.stolen && other.tracker);
    advance(game, 75);
    REQUIRE(other.stolen && other.tracker && !other.unlocks);
    scene.car = 0;
    scene.approaching = 7;
    scene.entering = true;
    parked.ignition = 0x3000;
    parked.personalLock = true;
    keys.frame(16);
    REQUIRE(!parked.ignition && !parked.personalLock && !parked.starts);
    scene.approaching = 0;
    scene.entering = false;
    keys.frame(16);
    parked.ignition = 0x2000;
    scene.approaching = 7;
    scene.entering = true;
    keys.frame(16);
    REQUIRE(!parked.ignition && !parked.starts);
    parked.ignition = 0x1000;
    parked.tracker = 0x2147f71c;
    parked.alarm = parked.stolen = true;
    scene.car = 7;
    scene.approaching = 0;
    scene.entering = false;
    keys.frame(16);
    REQUIRE(!parked.ignition && !parked.tracker && !parked.stolen && !parked.alarm && !parked.starts);
    advance(game, 50);
    keys.frame(260);
    REQUIRE(!keys.seen("F3") && game.security.empty());
    const int unlocked = parked.unlocks;
    keys.press(VK_F3);
    REQUIRE(!parked.running && !parked.starts && parked.unlocks == unlocked);

    scene.car = 9;
    other.speed = 12.f;
    keys.frame(260);
    REQUIRE(keys.seen("REMOVE SECURITY") && other.running && !other.unlocks);
    keys.press(VK_F3);
    REQUIRE(!other.tracker && !other.stolen && !other.influence && other.running && !other.starts);
    REQUIRE(parked.unlocks == unlocked && !scene.repair && !scene.fuel);
    advance(game, 50);
    const char* prompts[] = {nullptr, "DISABLE ALARM", "UNLOCK IGNITION", "REMOVE TRACKER", nullptr, nullptr, "DISABLE ALARM"};
    for (size_t i = 0; i < std::size(prompts); ++i) {
        if (i == 0) other.stolen = true;
        if (i == 1) other.alarm = true;
        if (i == 2) other.ignition = 0x2000;
        if (i == 3) other.tracker = 0x8c570222;
        if (i == 4) other.personalLock = true;
        if (i == 5) other.lock = 7;
        if (i == 6) other.alarmFlags = 0x41;
        keys.frame(260);
        REQUIRE(prompts[i] ? keys.seen(prompts[i]) : !keys.seen("F3"));
        REQUIRE(!keys.seen("REMOVE SECURITY"));
        const int before = other.unlocks;
        const bool manual = !prompts[i] && !other.stolen;
        keys.press(VK_F3);
        if (manual) {
            REQUIRE(other.unlocks == before && game.security.empty());
            game.vehicleService(Service::Security);
        }
        REQUIRE(!other.stolen && !other.alarm && !other.ignition && !other.tracker && !other.personalLock && other.lock == 1);
        REQUIRE(other.running && !other.starts);
        if (i == 6) REQUIRE(other.alarmFlags == 0x40);
        advance(game, 50);
        keys.frame(260);
        REQUIRE(!keys.seen("F3") && game.security.empty());
    }

    other.partsKnown = false;
    other.readable = false;
    other.stolen = true;
    other.ignition = 0x3000;
    other.tracker = 0x8bc8be8d;
    keys.frame(260);
    keys.press(VK_F3);
    REQUIRE(!other.ignition && !other.tracker && !other.stolen);
    advance(game, 50);
    game.vehicleService(Service::Security);
    advance(game, 50);
    REQUIRE(game.notice.find("could not be read") != std::string::npos);
    other.partsKnown = other.readable = true;
    other.tracker = 0x8bc8be8d;
    other.reject = true;
    other.stolen = true;
    keys.frame(260);
    keys.press(VK_F3);
    advance(game, 50);
    REQUIRE(other.tracker && game.security.empty() && game.notice.find("kept") != std::string::npos);
    other.reject = false;
    keys.frame(260);
    keys.press(VK_F3);
    other.stolen = true;
    other.model = 0x1234;
    advance(game, 8);
    REQUIRE(game.security.empty() && other.stolen);
    keys.frame(260);
    keys.press(VK_F3);
    other.stolen = true;
    ++other.generation;
    advance(game, 8);
    REQUIRE(game.security.empty() && other.stolen);
    keys.frame(260);
    keys.press(VK_F3);
    other.stolen = true;
    scene.player = 2;
    advance(game, 20);
    REQUIRE(game.security.empty() && other.stolen && !other.starts);
}

static void crimeReports() {
    auto game = start();
    Keyboard keys(game);
    scene.partnerHere = true;
    game.profile.bothLeads = false;
    scene.actors[3].model = scene.actors[4].model = 0x4141;
    advance(game, 17);
    auto& jason = scene.evidence[1];
    auto& lucia = scene.evidence[2];
    jason.robbery = jason.crime[0] = jason.crime[1] = true;
    lucia.witnessMemory = lucia.otherFaction = true;
    scene.evidence[3].reports = true;
    keys.press(VK_F4);
    REQUIRE(!jason.robbery && !jason.crime[0] && !jason.crime[1] && !lucia.witnessMemory);
    REQUIRE(!scene.starClears && !scene.suppressed && !scene.setsCreated);
    REQUIRE(lucia.otherFaction && scene.evidence[3].reports);

    lucia.witness = 4;
    jason.witness = 3;
    jason.witnessMemory = lucia.witnessMemory = true;
    keys.frame(300);
    REQUIRE(keys.seen("CLEAR CRIME REPORTS") && !scene.stoppedReports);
    keys.press(VK_F4);
    REQUIRE(!jason.witness && !lucia.witness && !jason.witnessMemory && !lucia.witnessMemory);
    REQUIRE(scene.stoppedReports == 2 && scene.setsCreated == 2 && scene.setsDestroyed == 2);
    REQUIRE(!scene.starClears && !scene.suppressed && scene.maxStars == 5);
    keys.frame(1300);
    scene.incident = 22;
    jason.reports = lucia.recognition = lucia.camera = true;
    keys.frame(200);
    REQUIRE(scene.deletedIncident == 22 && scene.aftermathDisabled == 22);
    REQUIRE(!jason.reports && !lucia.recognition && !lucia.camera && !scene.suppressed);
    keys.frame(1400);
    REQUIRE(!game.police.finishAt && !keys.seen("F4"));
    jason.camera = true;
    keys.frame(300);
    REQUIRE(jason.camera && keys.seen("F4") && keys.seen("CLEAR CRIME REPORTS"));
    keys.press(VK_F4);
    REQUIRE(!jason.camera && lucia.otherFaction && scene.evidence[3].reports);
    keys.frame(2800);

    scene.noItemSets = true;
    jason.witness = 3;
    keys.press(VK_F4);
    keys.frame(2800);
    REQUIRE(jason.witness && scene.setsCreated == scene.setsDestroyed && keys.seen("F4"));
    REQUIRE(game.notice.find("still present") != std::string::npos);
    scene.noItemSets = false;
    keys.press(VK_F4);
    REQUIRE(!jason.witness && scene.setsCreated == scene.setsDestroyed && !scene.witnessSet);
}

static void policeActions() {
    auto game = start();
    Keyboard keys(game);
    keys.frame();
    keys.press(VK_F4);
    REQUIRE(!keys.seen("F4") && !scene.starClears && !scene.reports);
    auto& parked = scene.vehicles[7];
    parked.present = true;
    parked.lock = 2;
    scene.stars = scene.maxStars = 6;
    scene.score = 17111;
    scene.incident = 11;
    scene.searching = true;
    scene.heat = 5;
    scene.appearance = scene.vehicleLook = scene.clothing = 1;
    keys.frame(300);
    REQUIRE(keys.seen("F3") && keys.seen("F4") && keys.seen("CLEAR WANTED & HEAT"));
    float carY = 0, policeY = 0;
    for (int i = 0; i < scene.labels; ++i) {
        if (!std::strcmp(scene.captions[i], "F3")) carY = scene.captionY[i];
        if (!std::strcmp(scene.captions[i], "F4")) policeY = scene.captionY[i];
    }
    REQUIRE(policeY > .44f && policeY < .5f && carY > .5f && carY < .56f && carY - policeY > .03f);
    keys.press(VK_F2);
    keys.press(VK_F4);
    REQUIRE(scene.stars == 6 && game.blocked && !scene.starClears);
    keys.press(VK_F2);
    keys.press(VK_F4);
    REQUIRE(scene.reports == 1 && scene.starClears == 1 && !scene.stars && !scene.score);
    REQUIRE(!scene.searching && scene.incident < 0 && scene.suppressed && !scene.maxStars);
    REQUIRE(!scene.heat && scene.heatClears == 1 && scene.lookClears == 3);
    REQUIRE(!scene.appearance && !scene.clothing && !scene.vehicleLook && !scene.unlock);
    keys.press(VK_F4);
    REQUIRE(scene.reports == 1);
    scene.stars = 5;
    keys.frame(200);
    REQUIRE(!scene.stars && scene.starClears == 2);
    keys.frame(850);
    REQUIRE(scene.maxStars == 6 && !scene.suppressed);
    scene.heat = 2;
    scene.vehicleLook = 1;
    keys.frame(350);
    REQUIRE(!scene.heat && !scene.vehicleLook);
    keys.frame(1250);
    REQUIRE(!keys.seen("F4") && !game.police.finishAt);
    scene.heat = 4;
    keys.frame(300);
    REQUIRE(keys.seen("CLEAR POLICE HEAT") && scene.heat == 4);
    keys.press(VK_F4);
    REQUIRE(!scene.heat && !scene.suppressed && scene.maxStars == 6);
    keys.frame(2700);
    scene.clothing = 1;
    keys.frame(300);
    REQUIRE(keys.seen("F4"));
    keys.press(VK_F4);
    REQUIRE(!scene.clothing && !scene.suppressed);
    keys.frame(2600);
    scene.searching = true;
    scene.suppressed = true;
    scene.maxStars = 0;
    keys.frame(260);
    REQUIRE(keys.seen("F4"));
    keys.press(VK_F4);
    keys.frame(2800);
    REQUIRE(!scene.searching && !scene.maxStars && scene.suppressed);
    scene.suppressed = false;
    scene.maxStars = 4;
    scene.incident = 14;
    keys.frame(260);
    REQUIRE(keys.seen("F4"));
    keys.press(VK_F4);
    scene.saving = true;
    keys.frame(50);
    REQUIRE(scene.maxStars == 4 && !scene.suppressed && !game.police.finishAt);
    scene.stars = 2;
    keys.press(VK_F4);
    REQUIRE(scene.stars == 2 && !keys.seen("F4"));
    scene.saving = false;
    keys.press(VK_F4);
    REQUIRE(scene.suppressed);
    scene.player = 2;
    keys.frame(50);
    REQUIRE(scene.maxStars == 4 && !game.police.finishAt && !keys.seen("F4"));
    REQUIRE(!scene.suppressed && scene.suppressionTarget == 1);
    keys.frame(1000);
    scene.stars = 1;
    scene.detected = false;
    keys.press(VK_F4);
    REQUIRE(!scene.stars && scene.suppressed);
    game.releaseAssists(true);
    REQUIRE(scene.maxStars == 4 && !scene.suppressed && !game.police.finishAt);
    REQUIRE(!game.dirty && !scene.payCalls && !scene.equips);
}

static void partialLooks(const fs::path& folder) {
    auto game = start();
    game.path = folder / "selective.ini";
    scene.artwork = true;
    const Piece shirt{0x750001, 0x4521, 0xff0f0411}, jacket{0x750004, 0x2413, 0xff0f0411};
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&shirt)));
    auto& look = game.profile.looks[Jason];
    game.setPart(Jason, Head, 9);
    game.setPart(Jason, Hair, 0x0208);
    game.setPart(Jason, Dye, 0x0309);
    game.setPart(Jason, ToneSlot, 0x0109);
    game.selectFacialHair(Beard, 0x673142a6);
    advance(game, 45);
    look.strength = 65;
    look.size = 110;
    look.hold.fill(true);
    game.saveLook(Jason, 11);
    REQUIRE(game.profile.savedLooks[Jason][11]);
    const auto slot = *game.profile.savedLooks[Jason][11];
    const auto& saved = slot.look;
    REQUIRE(saved.facialHair[Beard]->kit == 0x673142a6 && saved.facialHair[BeardColor]->pieces.empty());
    REQUIRE(saved.clothing.size() == 1 && saved.clothing[0].key == shirt);
    game.resetEffects();
    look = {};
    REQUIRE(pedWornRemove({1}, shirt.item));
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&jacket)));
    game.selectFacialHair(Beard, 0);
    advance(game, 30);
    game.toggleLock(Jason, ClothingLock);
    game.toggleLock(Jason, ClothingLock);
    look.shade = 25;
    look.size = 109;
    const auto other = look;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.clickLabel("Saved looks");
    keys.press(VK_END);
    keys.clickLabel("Slot 12");
    keys.clickLabel("Load look");
    auto expected = other;
    static_cast<Look&>(expected) = saved;
    expected.clothing = other.clothing;
    REQUIRE(look == expected);
    advance(game, 60);
    REQUIRE(wearing(scene.actors[1], jacket.item) && !wearing(scene.actors[1], shirt.item));
    REQUIRE(wearing(scene.actors[1], 0xca49803a));
    game.setPart(Jason, Head, 0x0001);
    game.setPart(Jason, Hair, 0x0201);
    game.setPart(Jason, Dye, 0x0301);
    game.setPart(Jason, ToneSlot, 0x0101);
    game.selectFacialHair(Beard, 0);
    game.applyLook(Jason, BodyLock, true);
    advance(game, 55);
    game.toggleLock(Jason, HairLock);
    game.toggleLock(Jason, FacialHairLock);
    game.toggleLock(Jason, ClothingLock);
    advance(game, 12);
    expected = look;
    REQUIRE(expected.hold[HairLock] && expected.hold[FacialHairLock] && expected.hold[ClothingLock]);
    keys.clickLabel("Face only");
    expected.parts[Head] = saved.parts[Head];
    expected.strength = saved.strength;
    REQUIRE(look == expected);
    keys.clickLabel("Skin tone only");
    expected.parts[ToneSlot] = saved.parts[ToneSlot];
    expected.shade = saved.shade;
    REQUIRE(look == expected);
    keys.clickLabel("Hair only");
    expected.parts[Hair] = saved.parts[Hair];
    expected.parts[Dye] = saved.parts[Dye];
    REQUIRE(look == expected);
    keys.clickLabel("Facial hair only");
    expected.facialHair = saved.facialHair;
    REQUIRE(look == expected);
    keys.press(VK_TAB);
    keys.press('G', VK_CONTROL);
    keys.clickLabel("Body only");
    expected.shape = saved.shape;
    expected.size = saved.size;
    REQUIRE(look == expected);
    keys.clickLabel("Clothing only");
    REQUIRE(look == saved && look.hold == expected.hold);
    advance(game, 45);
    REQUIRE(wearing(scene.actors[1], shirt.item) && !wearing(scene.actors[1], jacket.item));
    REQUIRE(game.profile.savedLooks[Jason][11] == slot && Profile::read(game.path) == game.profile);
    keys.press(VK_F2);
    keys.menu.unload();

    auto next = start();
    next.profile = Profile::read(game.path);
    next.profile.looks = {};
    next.path = game.path;
    Keyboard again(next);
    again.press('G', VK_CONTROL);
    advance(next, 35);
    REQUIRE(next.profile.looks[Jason].facialHair == saved.facialHair && wearing(scene.actors[1], 0xca49803a));
    REQUIRE(!wearing(scene.actors[1], shirt.item) && !next.profile.looks[Jason].hold[HairLock]);
    again.press(VK_F2);
    again.clickLabel("Appearance");
    again.clickLabel("Jason");
    again.clickLabel("Saved looks");
    again.press(VK_END);
    again.clickLabel("Slot 12");
    again.clickLabel("Delete slot");
    again.clickLabel("Cancel");
    REQUIRE(next.profile.savedLooks[Jason][11] == slot);
    again.clickLabel("Delete slot");
    again.clickLabel("Confirm");
    REQUIRE(!Profile::read(game.path).savedLooks[Jason][11] && !next.profile.looks[Jason].hold[FacialHairLock]);
    again.menu.unload();
}

static void legacyLooks(const fs::path& folder) {
    auto game = start();
    game.path = folder / "previous.ini";
    {
        std::ofstream file(game.path);
        file << "version=1\nbind.61=Jason.load\nbind.62=Lucia.load.clothing\n";
        for (const auto lead : names) {
            for (std::string_view old : {"slot", "outfit"}) {
                const auto prefix = std::string(lead) + "." + std::string(old) + ".";
                file << prefix << "strength=80\n" << prefix << "Face=00000009 44e21c90 ff0f0411\n"
                     << prefix << "Hair=0208 44e21c90 ff0f0411\n" << prefix << "lock.Hair=1\n"
                     << prefix << "shape." << std::format("{:08x}", catalog::controls.front().more) << "=320\n";
                if (old == "outfit")
                    file << prefix << "clothing=1 " << std::format("{:08x}", catalog::clothingCategories.front()) << " 750001 2413 ff0f0411\n";
            }
        }
    }
    game.profile = Profile::read(game.path);
    for (const auto& slotsForLead : game.profile.savedLooks) {
        REQUIRE(slotsForLead[0] && slotsForLead[1] && !slotsForLead[2]);
        REQUIRE(slotsForLead[0]->look.clothing.empty() && slotsForLead[1]->look.clothing.size() == 1);
        REQUIRE(slotsForLead[0]->look.parts[Hair].item == 0x0208 && slotsForLead[1]->look.strength == 80);
        REQUIRE(!slotsForLead[1]->look.facialHair[Beard]);
    }
    REQUIRE(game.profile.bindings.at(VK_NUMPAD1) == "Jason.looks.1.look");
    REQUIRE(game.profile.bindings.at(VK_NUMPAD2) == "Lucia.looks.2.all");
    game.selectFacialHair(Beard, 0x673142a6);
    auto& look = game.profile.looks[Jason];
    look.hold[FacialHairLock] = true;
    const auto before = look;
    game.loadLook(Jason, 0, completeLook);
    REQUIRE(look == before);
    Keyboard keys(game);
    keys.press(VK_NUMPAD1);
    advance(game, 40);
    REQUIRE(!look.hold[HairLock] && look.parts[Hair].item == 0x0208);
    REQUIRE(look.hold[FacialHairLock] && look.facialHair == before.facialHair && wearing(scene.actors[1], 0xca49803a));
    keys.press(VK_NUMPAD2);
    REQUIRE(game.profile.looks[Lucia].clothing.size() == 1);
    REQUIRE(Profile::read(game.path) == game.profile);
    keys.menu.unload();
}

static void locationBanner(const fs::path& folder) {
    auto game = start();
    {
        std::vector<uint8_t> image(0x110000);
        auto base = image.data() + 0x100000;
        scene.gameBase = base;
        scene.memory = reinterpret_cast<uintptr_t>(image.data());
        scene.length = image.size();
        const uint32_t pe = 0x80, size = 0x0b06d000;
        std::memcpy(base + 0x3c, &pe, sizeof pe);
        std::memcpy(base + pe + 8, &gameVersion, sizeof gameVersion);
        std::memcpy(base + pe + 0x50, &size, sizeof size);
        const GameCode lock[] = {enterGameLock};
        auto entry = base + enterGameLock.rva;
        std::ranges::copy(enterGameLock.bytes, entry);
        REQUIRE(gameImage(lock) == reinterpret_cast<uintptr_t>(base));
        auto target = image.data() + 0x100;
        const uint8_t renderer[] = {0x55, 0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x56, 0x57, 0x53, 0x48, 0x83, 0xec, 0x28,
            0x48, 0x8d, 0x6c, 0x24, 0x20, 0x48, 0xc7, 0x45, 0x00, 0xfe, 0xff, 0xff, 0xff};
        std::ranges::copy(renderer, target);
        for (const auto offset : {0x6b, 0x9b, 0xcb}) {
            const uint8_t jump[] = {0xe9, uint8_t(offset), 0xc2, 0xf0, 0xff, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc};
            std::ranges::copy(jump, entry);
            int32_t distance;
            std::memcpy(&distance, entry + 1, sizeof distance);
            auto stub = entry + 5 + distance;
            REQUIRE(!gameImage(lock));
            stub[0] = 0xff;
            stub[1] = 0x25;
            std::memcpy(stub + 6, &target, sizeof target);
            REQUIRE(gameImage(lock) == reinterpret_cast<uintptr_t>(base));
            target[0] = 0;
            REQUIRE(!gameImage(lock));
            target[0] = renderer[0];
        }
        scene.gameBase = nullptr;
        scene.memory = scene.length = 0;
    }
    game.path = folder / "location.ini";
    for (auto mode : {OriginalBanners, OnEntry, Always}) {
        std::ofstream(game.path) << "locationBanner=" << mode << '\n';
        const auto legacy = Profile::read(game.path);
        REQUIRE(legacy.locationBanner == mode && legacy.locationName == mode);
    }
    scene.artwork = true;
    scene.district = 50;
    scene.areaTime = 2900;
    advance(game, 3);
    REQUIRE(!scene.districtReads);
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Wardrobe & map");
    keys.clickLabel("Location banner");
    REQUIRE(game.profile.locationBanner == OnEntry);
    advance(game, 12);
    REQUIRE(scene.logos == 1 && scene.lastBanner == 50 && !scene.pinned && !scene.nameRefreshes);
    scene.area = 60;
    scene.areaTime = 0;
    advance(game, 11);
    REQUIRE(scene.logos == 1 && !scene.nameRefreshes);
    scene.area = 0;
    scene.district = 80;
    scene.discovered = false;
    scene.areaTime = 2850;
    advance(game, 5);
    REQUIRE(scene.logos == 1);
    scene.discovered = true;
    scene.areaTime = 0;
    advance(game, 3);
    scene.district = 50;
    scene.areaTime = 2950;
    advance(game, 4);
    REQUIRE(scene.logos == 2 && scene.lastBanner == 50);
    const auto brief = scene.districtMessage;
    keys.clickLabel("Location banner");
    REQUIRE(game.profile.locationBanner == Always);
    advance(game, 1);
    REQUIRE(Profile::read(game.path).locationBanner == Always && !scene.nameRefreshes);
    REQUIRE(scene.pinned && scene.lastCleared == brief && scene.districtMessage != brief);
    const auto first = scene.districtMessage;
    scene.areaTime = 0;
    advance(game, 40);
    REQUIRE(scene.pinned && !scene.nameRefreshes && !scene.areaTime);
    keys.clickLabel("Minimap location name");
    advance(game, 3);
    REQUIRE(scene.areaTime == 3000 && scene.nameRefreshes == 1 && scene.districtMessage == first);
    scene.areaTime = 0;
    advance(game, 40);
    REQUIRE(!scene.areaTime && scene.pinned && scene.districtMessage == first);
    scene.area = 60;
    advance(game, 3);
    REQUIRE(scene.areaTime == 3000 && scene.nameRefreshes == 2 && scene.districtMessage == first);
    scene.area = 0;
    scene.areaTime = 0;
    advance(game, 3);
    REQUIRE(scene.areaTime == 3000 && scene.nameRefreshes == 3 && scene.districtMessage == first);
    const auto mixed = Profile::read(game.path);
    REQUIRE(mixed.locationBanner == Always && mixed.locationName == OnEntry);
    keys.clickLabel("Minimap location name");
    REQUIRE(game.profile.locationName == Always);
    for (int i = 0; i < 100; ++i) {
        scene.areaTime -= 100;
        advance(game, 1);
        REQUIRE(scene.pinned && scene.districtMessage == first);
        REQUIRE(scene.areaTime > 0);
    }
    REQUIRE(scene.nameRefreshes > 3 && scene.nameRefreshes < 23);
    scene.saving = true;
    advance(game, 4);
    scene.saving = false;
    advance(game, 4);
    REQUIRE(scene.districtMessage == first);
    scene.otherBanner = true;
    advance(game, 20);
    REQUIRE(!scene.pinned && !scene.districtMessage && scene.lastCleared == first && scene.otherBanner);
    scene.otherBanner = false;
    advance(game, 5);
    REQUIRE(scene.pinned && scene.lastBanner == 50);
    const auto resumed = scene.districtMessage;
    scene.district = 80;
    scene.areaTime = 0;
    advance(game, 5);
    REQUIRE(scene.pinned && scene.lastCleared == resumed && scene.lastBanner == 80);
    scene.districtMessage = 0;
    scene.pinned = false;
    advance(game, 5);
    REQUIRE(scene.pinned && scene.districtMessage && scene.lastBanner == 80);
    const auto refreshed = scene.nameRefreshes;
    scene.blackout = true;
    scene.areaTime = 0;
    advance(game, 4);
    REQUIRE(scene.nameRefreshes == refreshed && !scene.pinned);
    scene.blackout = false;
    scene.district = 0;
    advance(game, 4);
    REQUIRE(scene.nameRefreshes == refreshed && !scene.districtMessage);
    scene.district = 60;
    scene.bannerAllowed = false;
    advance(game, 4);
    REQUIRE(scene.nameRefreshes == refreshed + 1 && !scene.pinned);
    scene.bannerAllowed = true;
    advance(game, 12);
    REQUIRE(scene.pinned && scene.lastBanner == 60);
    scene.loading = true;
    advance(game, 2);
    REQUIRE(!scene.districtMessage);
    scene.loading = false;
    scene.district = 20;
    advance(game, 16);
    REQUIRE(scene.pinned && scene.lastBanner == 20);
    keys.clickLabel("Location banner");
    REQUIRE(game.profile.locationBanner == OriginalBanners && !scene.districtMessage);
    const auto total = scene.logos;
    scene.areaTime = 0;
    advance(game, 4);
    REQUIRE(scene.areaTime > 0 && !scene.districtMessage && scene.logos == total);
    keys.clickLabel("Minimap location name");
    REQUIRE(game.profile.locationName == OriginalBanners);
    const auto reads = scene.districtReads;
    advance(game, 5);
    REQUIRE(scene.districtReads == reads);
    keys.press(VK_UP);
    keys.press(VK_LEFT);
    advance(game, 2);
    REQUIRE(game.profile.locationBanner == Always);
    scene.hudAvailable = false;
    advance(game, 5);
    REQUIRE(game.location.unavailable && !scene.pinned && scene.districtReads <= reads + 5);
    keys.clickLabel("Location banner");
    REQUIRE(!game.location.unavailable && game.profile.locationBanner == OriginalBanners);
    scene.hudAvailable = true;
    scene.areaTime = -1;
    const auto before = scene.logos;
    keys.clickLabel("Location banner");
    advance(game, 15);
    REQUIRE(game.profile.locationBanner == OnEntry && scene.logos == before + 1 && scene.lastBanner == scene.district);
    scene.hudAvailable = false;
    advance(game, 3);
    REQUIRE(game.location.unavailable);
    scene.hudAvailable = true;
    scene.player = 2;
    advance(game, 20);
    REQUIRE(!game.location.unavailable && scene.logos == before + 2);
    keys.clickLabel("Location banner");
    advance(game, 3);
    REQUIRE(scene.pinned);
    keys.clickLabel("Minimap location name");
    REQUIRE(game.profile.locationName == OnEntry && scene.pinned);
    game.resetEffects();
    const auto cleared = Profile::read(game.path);
    REQUIRE(!scene.districtMessage && cleared.locationBanner == OriginalBanners && cleared.locationName == OriginalBanners);
    keys.menu.unload();
}

static void locationModes(const fs::path& folder) {
    const auto path = folder / "location-modes.ini";
    for (auto banner : {OriginalBanners, OnEntry, Always}) {
        for (auto name : {OriginalBanners, OnEntry, Always}) {
            auto game = start();
            game.profile.locationBanner = banner;
            game.profile.locationName = name;
            REQUIRE(game.profile.write(path));
            game.profile = Profile::read(path);
            REQUIRE(game.profile.locationBanner == banner && game.profile.locationName == name);
            scene.district = 50;
            scene.area = 51;
            scene.areaTime = -1;
            advance(game, 5);
            REQUIRE(scene.logos == (banner != OriginalBanners) && scene.pinned == (banner == Always));
            REQUIRE((scene.areaTime > 0) == (name != OriginalBanners));
            const auto first = scene.districtMessage;
            scene.areaTime = 0;
            advance(game, 40);
            REQUIRE((scene.areaTime > 0) == (name == Always));
            scene.area = 52;
            scene.areaTime = 0;
            advance(game, 3);
            REQUIRE((scene.areaTime > 0) == (name != OriginalBanners) && scene.districtMessage == first);
            scene.district = 60;
            scene.areaTime = 0;
            advance(game, 5);
            REQUIRE((scene.districtMessage != first) == (banner != OriginalBanners));
            REQUIRE((scene.areaTime > 0) == (name == Always));
            scene.district = 50;
            scene.area = 51;
            scene.areaTime = 5000;
            advance(game, 5);
            REQUIRE(scene.areaTime == 5000 && scene.logos == (banner == OriginalBanners ? 0 : 3));
        }
    }
    auto game = start();
    game.profile.locationBanner = game.profile.locationName = Always;
    scene.district = 50;
    scene.areaTime = 700;
    scene.bannerAllowed = false;
    advance(game, 1);
    scene.areaTime -= 100;
    advance(game, 1);
    REQUIRE(scene.areaTime > 700 && !scene.districtMessage);
    scene.bannerAllowed = true;
    advance(game, 12);
    REQUIRE(scene.pinned);
}

static void modShop() {
    auto game = start();
    scene.artwork = true;
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Vehicles");
    keys.press(VK_END);
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Cancel");
    REQUIRE(!game.modShop.running && !scene.awardCalls);
    scene.flowBusy = true;
    keys.frame(500);
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    REQUIRE(!game.modShop.running && !scene.awardCalls);
    scene.flowBusy = false;
    keys.frame(500);
    const auto& rewards = ModShop::rewards;
    scene.awards[scene.awardCount++] = rewards[0].award;
    scene.refusedAward = rewards[1].award;
    scene.pendingAward = rewards[2].award;
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    REQUIRE(game.modShop.running);
    advance(game, 4);
    REQUIRE(scene.awardCalls == 2);
    scene.saving = true;
    advance(game, 14);
    REQUIRE(scene.awardCalls == 2 && game.modShop.running);
    scene.saving = false;
    scene.flowBusy = true;
    advance(game, 36);
    REQUIRE(game.modShop.running && game.modShop.pausedAt && scene.awardCalls == 2);
    scene.flowBusy = false;
    advance(game, 2 * int(std::size(rewards)) + 15);
    const auto& shop = game.modShop;
    REQUIRE(!shop.running && shop.owned == 1 && shop.unlocked == std::size(rewards) - 3);
    REQUIRE(scene.awardCalls == int(std::size(rewards)) - 1 && game.notice.find("2 unconfirmed") != std::string::npos);
    REQUIRE(scene.shopChecks == 2 && scene.shopChanges == 2 && scene.livery == 0x2f && scene.wheels == 0x0e);
    for (Key excluded : {0x1230f6e2u, 0xb8aab2f3u, 0x348d3d82u, 0x001414a1u, 0x370622cbu, 0x612037f0u, 0x90ee1cd2u})
        REQUIRE(std::find(scene.awards, scene.awards + scene.awardCount, excluded) == scene.awards + scene.awardCount);
    for (Key included : {0x08ce5008u, 0x778ae5efu, 0x99b30669u})
        REQUIRE(std::find(scene.awards, scene.awards + scene.awardCount, included) != scene.awards + scene.awardCount);
    REQUIRE(!scene.grants && !scene.payCalls && !scene.map && !scene.equips && !scene.unlock);
    REQUIRE(std::find(scene.awards, scene.awards + scene.awardCount, 0x35feea20U) != scene.awards + scene.awardCount);
    scene.refusedAward = scene.pendingAward = 0;
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    advance(game, 65);
    REQUIRE(!shop.running && shop.unlocked == 2 && scene.awardCount == int(std::size(rewards)));
    REQUIRE(scene.shopChecks == 3 && scene.shopChanges == 2 && shop.result == "Unlocked");
    for (auto reward : rewards) REQUIRE(std::count(scene.awards, scene.awards + scene.awardCount, reward.award) == 1);
    const int tries = scene.awardCalls;
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    scene.flowBusy = true;
    advance(game, 110);
    REQUIRE(!shop.running && shop.result == "Stopped" && scene.awardCalls == tries);
    scene.flowBusy = false;
    keys.frame(500);
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    advance(game, int(std::size(rewards)) + 2);
    REQUIRE(shop.owned == std::size(rewards) && scene.awardCalls == tries && scene.shopChanges == 2);
    scene.wheels = 0x06;
    scene.keepWheelsLocked = true;
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    advance(game, int(std::size(rewards)) + 3);
    REQUIRE(!shop.running && shop.locked.size() == 1 && shop.result == "1 locked" && scene.shopChanges == 3);
    scene.keepWheelsLocked = false;
    scene.shopReady = false;
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    advance(game, int(std::size(rewards)) + 3);
    REQUIRE(!shop.running && shop.result == "Unverified" && scene.shopChanges == 3);
    scene.shopReady = true;
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    advance(game, int(std::size(rewards)) + 3);
    REQUIRE(!shop.running && shop.result == "Unlocked" && scene.wheels == 0x0e && scene.shopChanges == 4);
    keys.frame();
    keys.clickLabel("Unlock vehicle mods");
    keys.clickLabel("Confirm");
    scene.player = 2;
    advance(game, 45);
    REQUIRE(!shop.running && !shop.cursor && scene.awardCalls == tries);
    keys.menu.unload();
}

static void barber(const fs::path& folder) {
    auto game = start();
    game.path = folder / "barber.ini";
    scene.artwork = true;
    auto& actor = scene.actors[1];
    const Piece original{0xe771b938, 0x44e21c90, 0xff0f0401};
    const Piece tint{0x922b201d, 0x44e21c90, 0xff0f0401};
    const Piece brows{0xbdbfef4d, 0x44e21c90, 0xff0f0401};
    const Piece shirt{0x750001, 0x2413, 0xff0f0411};
    for (const auto& piece : {original, tint, brows, shirt})
        REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&piece)));
    Keyboard keys(game);
    keys.press(VK_F2);
    advance(game, 10);
    keys.clickLabel("Appearance");
    keys.clickLabel("Jason");
    keys.press(VK_DOWN);
    keys.press(VK_DOWN);
    keys.press(VK_DOWN);
    keys.press(VK_RETURN);
    REQUIRE(keys.seen("Lock facial hair"));
    auto& look = game.profile.looks[Jason];
    keys.clickLabel("Lock facial hair");
    REQUIRE(look.hold[FacialHairLock] && look.facialHair[Beard]->pieces.front() == original && !look.hold[HairLock]);
    keys.clickLabel("Choose facial hair");
    keys.press('F', VK_CONTROL);
    for (char key : std::string_view("GOATEE")) keys.press(key);
    keys.press(VK_RETURN);
    keys.clickLabel("Circle Beard & Goatee");
    REQUIRE(look.facialHair[Beard]->pieces.size() == 3);
    advance(game, 38);
    REQUIRE(wearing(actor, 0x77c1f232) && wearing(actor, 0xb7b070c5) && wearing(actor, 0x5bb615ac));
    REQUIRE(wearing(actor, tint.item) && !wearing(actor, original.item) && wearing(actor, 0x0201) && wearing(actor, 0x0301));
    keys.press(VK_ESCAPE);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Facial hair color");
    keys.clickLabel("Balayage Blonde");
    advance(game, 55);
    REQUIRE(!wearing(actor, tint.item) && wearing(actor, brows.item));
    for (Key piece : {0x5b204000U, 0xbd83d07cU, 0x37c7ec24U, 0x6d0dc655U, 0x7f2549e1U}) REQUIRE(wearing(actor, piece));
    REQUIRE(wearing(actor, 0x0301) && wearing(actor, shirt.item));
    const auto held = look.facialHair;
    game.selectFacialHair(Beard, 0xcea0725e);
    REQUIRE(look.facialHair == held);
    game.saveLook(Jason, 4);
    REQUIRE(game.profile.savedLooks[Jason][4]->look.facialHair == held);
    const auto saved = Profile::read(game.path);
    REQUIRE(saved == game.profile);
    keys.press(VK_ESCAPE);
    keys.clickLabel("Choose facial hair");
    keys.clickLabel("Clean shaven");
    advance(game, 35);
    REQUIRE(!wearing(actor, 0x77c1f232) && !wearing(actor, 0xb7b070c5) && !wearing(actor, 0x5bb615ac));
    REQUIRE(wearing(actor, 0x5b204000) && wearing(actor, 0x0201));
    REQUIRE(pedWornEquip({1}, reinterpret_cast<const uint8_t*>(&original)));
    scene.changed = 1;
    advance(game, 14);
    REQUIRE(!wearing(actor, original.item));
    game.saveLook(Jason, 5);
    REQUIRE(Profile::read(game.path).savedLooks[Jason][5]->look.facialHair[Beard]->pieces.empty());
    keys.press(VK_ESCAPE);
    keys.clickLabel("Restore original");
    advance(game, 55);
    REQUIRE(wearing(actor, original.item) && wearing(actor, tint.item) && look.hold[FacialHairLock]);
    keys.clickLabel("Lock facial hair");
    REQUIRE(!wearing(actor, 0x5b204000) && !wearing(actor, 0x37c7ec24) && wearing(actor, brows.item));
    scene.declineEquip = true;
    game.selectFacialHair(Beard, 0x673142a6);
    advance(game, 48);
    REQUIRE(wearing(actor, original.item) && wearing(actor, tint.item) && !game.appearance.requested[Jason][FacialHairLock]);
    scene.declineEquip = false;
    look.facialHair = {};
    game.selectFacialHair(Beard, 0x673142a6);
    keys.clickLabel("Lock facial hair");
    REQUIRE(look.hold[FacialHairLock] && look.facialHair[Beard]->kit == 0x673142a6);
    REQUIRE(look.facialHair[BeardColor] && look.facialHair[BeardColor]->pieces.front() == tint);
    advance(game, 24);
    REQUIRE(wearing(actor, 0xca49803a) && wearing(actor, tint.item) && wearing(actor, brows.item));
    keys.press(VK_F2);
    keys.menu.unload();

    auto next = start();
    next.profile = saved;
    scene.player = 2;
    scene.actors[3] = leadActor(Jason);
    scene.changed = 3;
    advance(next, 110);
    REQUIRE(wearing(scene.actors[3], 0xb7b070c5) && wearing(scene.actors[3], 0x5b204000));
    REQUIRE(wearing(scene.actors[1], 0x77c1f232) && wearing(scene.actors[1], 0x5bb615ac));
    REQUIRE(!wearing(scene.actors[2], 0xb7b070c5) && scene.actors[2].count == 5);
    const auto equips = scene.equips;
    advance(next, 40);
    REQUIRE(scene.equips == equips);
    next.resetEffects();
    REQUIRE(!next.profile.looks[Jason].hold[FacialHairLock]);
    REQUIRE(pedWornRemove({1}, 0xb7b070c5));
    advance(next, 25);
    REQUIRE(!wearing(scene.actors[1], 0xb7b070c5) && next.profile.savedLooks == saved.savedLooks);
}

static void learnHair() {
    auto game = start();
    auto& look = game.profile.looks[Jason];
    look.hold[HairLock] = true;
    advance(game, 80);
    REQUIRE(!look.parts[Hair].item && !scene.removes && !scene.equips);
    auto& worn = scene.actors[1].worn[Hair];
    worn.item = 0x6324c736;
    std::memcpy(worn.key, &worn.item, sizeof(Key));
    advance(game, 20);
    REQUIRE(!look.parts[Hair].item);
    advance(game, 32);
    REQUIRE(look.parts[Hair].item == worn.item && look.parts[Dye].item == 0x0301);
    REQUIRE(game.dirty && !scene.removes && !scene.equips);
}

static void lateModel() {
    auto game = start();
    scene.player = 2;
    game.setPart(Lucia, Head, 0xe1a725e3U);
    game.profile.looks[Lucia].hold[FaceLock] = true;
    advance(game, 28);
    REQUIRE(!scene.equips && scene.requests > 0);
    REQUIRE(wearing(scene.actors[2], 2) && !wearing(scene.actors[2], 0xe1a725e3U));
    scene.modelReady = 1;
    advance(game, 15);
    REQUIRE(wearing(scene.actors[2], 0xe1a725e3U) && !wearing(scene.actors[2], 2));
    REQUIRE(scene.actors[2].count == 5 && !scene.released);
    game.profile.looks[Lucia].hold[FaceLock] = false;
    advance(game, 120);
    REQUIRE(scene.released == 1 && game.appearance.donors.empty());
}

static void bulletMultiplier(const fs::path& folder) {
    auto game = start();
    game.path = folder / "bullets.ini";
    std::ofstream(game.path) << "effect=2\nfireStrength=10\n";
    game.profile = Profile::read(game.path);
    REQUIRE(game.profile.effect == Blast && game.profile.bulletMultiplier == 1);
    for (int invalid : {0, 11}) {
        std::ofstream(game.path) << "bulletMultiplier=" << invalid << "\n";
        REQUIRE(Profile::read(game.path).bulletMultiplier == 1);
    }
    Keyboard keys(game);
    keys.press(VK_F2);
    keys.clickLabel("Weapons & inventory");
    keys.clickLabel("Fun bullets");
    REQUIRE(keys.seen("Multiplier") && keys.seen("1x"));
    keys.clickLabel("Multiplier");
    REQUIRE(keys.seen("2x"));
    for (int i = 0; i < 10; ++i) keys.press(VK_RIGHT);
    REQUIRE(keys.seen("10x"));
    keys.clickLabel("Vehicle cannon");
    REQUIRE(game.profile.effect == Cannon && !game.profile.vehicle);
    keys.clickLabel("Fire");
    keys.press(VK_F2);
    advance(game, 15);
    const auto saved = Profile::read(game.path);
    REQUIRE(saved.bulletMultiplier == 10 && saved.effect == Fire);

    for (int count = 1; count <= 10; ++count) {
        game = start();
        game.profile.ammo = true;
        game.profile.bulletMultiplier = count;
        game.profile.delay = 2000;
        game.profile.distance = 100;
        scene.ammo = {0x5DD5E66D, 30, 29, 95};
        scene.ammoCapacity = 150;
        scene.range = 2.f;
        scene.shooting = true;
        for (int burst = 1; burst <= 5; ++burst) {
            advance(game, 3, 20);
            REQUIRE(scene.roundsFired == burst * (count - 1));
            REQUIRE(!scene.booms && !scene.removed && !scene.spawned && scene.ammo.rounds == 30 - burst);
            if (count > 1) {
                REQUIRE(scene.firedWeapon == scene.ammo.weapon && scene.roundDamage == 20 && scene.shooter == game.player);
                REQUIRE(scene.bulletStart.y < scene.range && scene.bulletEnd.y > scene.range);
            }
            --scene.ammo.rounds;
        }
        game.resetEffects();
        advance(game, 3);
        REQUIRE(game.profile.bulletMultiplier == 1 && scene.roundsFired == 5 * (count - 1));
    }

    for (int count = 1; count <= 10; ++count) {
        for (auto [effect, kind] : {std::pair{Fire, 2}, {Blast, 0}, {Water, 10}, {Firework, 21}, {Airstrike, 0}}) {
            game = start();
            game.profile.effect = effect;
            game.profile.bulletMultiplier = count;
            scene.ammo = {0x362C337E, 30, 29, 120};
            scene.shooting = true;
            scene.cameraOrigin = {1.f, 2.f, 3.f};
            scene.range = 22.f;
            advance(game, 1);
            const int blasts = effect == Airstrike ? 5 : 1;
            REQUIRE(scene.booms == count * blasts && scene.roundsFired == count - 1);
            scene.cameraOrigin = {8.f, 9.f, 10.f};
            advance(game, 14, 35);
            REQUIRE(scene.booms == count * blasts && scene.kind == kind);
            REQUIRE(scene.damage == (effect == Airstrike ? 1.25f : 1.f));
            REQUIRE(scene.roundsFired == count - 1 && scene.ammo.rounds == 29 && scene.ammo.total == 120);
            if (count > 1) {
                REQUIRE(scene.firedWeapon == 0x362C337E && scene.roundDamage == 23 && scene.shooter == game.player);
                REQUIRE(scene.bulletStart.x == 1 && scene.bulletStart.y < 24 && scene.bulletEnd.y > 24);
                REQUIRE(scene.bulletStart.z == 3 && scene.bulletEnd.z == 3);
            }
            --scene.ammo.rounds;
            advance(game, count, 25);
            REQUIRE(scene.booms == 2 * count * blasts && scene.roundsFired == 2 * (count - 1));
        }
    }

    game = start();
    game.profile.bulletMultiplier = 3;
    scene.ammo = {0x01B42DD9, 30, 20, 60};
    scene.hiddenGun = scene.shooting = true;
    for (int shot = 1; shot <= 4; ++shot) {
        for (float age : {0.f, .02f, .04f, .06f}) {
            scene.shotAge = age;
            advance(game, 1, 20);
            REQUIRE(scene.roundsFired == 2 * shot && !scene.booms);
        }
    }
    scene.hiddenGun = false;
    advance(game, 2, 20);
    REQUIRE(scene.roundsFired == 8);
    --scene.ammo.rounds;
    advance(game, 2, 20);
    REQUIRE(scene.roundsFired == 10);

    game = start();
    scene.ammo = {0x362C337E, 30, 29, 100};
    scene.shooting = true;
    advance(game, 20);
    REQUIRE(!scene.booms && !scene.roundsFired && !scene.spawned);
    game.profile.bulletMultiplier = 10;
    game.profile.effect = DeletePeople;
    scene.actors[3].model = 0x1542;
    scene.target = {3};
    scene.mission = true;
    advance(game, 14);
    REQUIRE(!scene.removed && !scene.roundsFired);
    scene.mission = false;
    --scene.ammo.rounds;
    advance(game, 1);
    scene.shooting = false;
    scene.target = {2};
    advance(game, 13, 30);
    REQUIRE(scene.removed == 1 && scene.roundsFired == 9);
    game.profile.effect = Cannon;
    for (auto name : {"Bmx", "Dinghy", "Cargobob", "Jet", "Trailerfuel", "Metrotrain2", "Sandking 4Dr"})
        REQUIRE(std::ranges::find(catalog::allVehicles, std::string_view(name), &Choice::name) != catalog::allVehicles.end());
    scene.position = {18.f, 12.f, 1.f};
    scene.cameraOrigin = {20.f, 10.f, 2.f};
    scene.gun = {19.f, 12.5f, 1.6f};
    scene.range = 45.f;
    scene.drawn = true;
    advance(game, 1, 500);
    auto& shot = game.cannons[Jason];
    REQUIRE(shot.count == 10 && !shot.fired);
    scene.largeVehicle = shot.rounds[1].model;
    std::unordered_set<Model> launched;
    for (int i = 0; i < 10; ++i) {
        shot.loadVehicle();
        const auto model = scene.vehicles[10 + i].model;
        REQUIRE(launched.insert(model).second);
        REQUIRE(std::ranges::find(catalog::allVehicles, model, &Choice::key) != catalog::allVehicles.end());
        REQUIRE(!scene.launched && !scene.vehicles[10 + i].collisions);
    }
    scene.shooting = true;
    advance(game, 1);
    REQUIRE(scene.spawned == 10 && scene.launched == 10 && scene.roundsFired == 18 && !shot.count);
    REQUIRE(!game.profile.vehicle && !scene.handedOff);
    REQUIRE(scene.vehicles[11].position.z > 8.f && scene.vehicles[13].position.z < 5.f);
    for (int i = 10; i < 20; ++i) {
        const auto& car = scene.vehicles[i];
        REQUIRE(car.collisions);
        const auto& v = car.velocity;
        const auto& at = car.position;
        REQUIRE(std::abs(std::hypot(v.x, v.y, v.z) - 58.f) < .001f);
        const float time = (55.f - at.y) / v.y;
        REQUIRE(time > 0 && std::abs(at.x + v.x * time - 20.f) < .001f && std::abs(at.z + v.z * time - 2.f) < .001f);
        for (int j = 10; j < i; ++j) {
            const auto& other = scene.vehicles[j].position;
            REQUIRE(std::hypot(at.x - other.x, at.y - other.y, at.z - other.z) > 1.95f);
        }
    }
    const auto& center = scene.vehicles[10].position;
    REQUIRE(std::abs(std::hypot(center.x - scene.gun.x, center.y - scene.gun.y, center.z - scene.gun.z) - 3.28f) < .001f);
    scene.shooting = false;
    scene.drawn = false;
    advance(game, 1, 160);
    REQUIRE(scene.handedOff == 10 && !scene.discarded);
    advance(game, 7, 160);
    scene.shooting = true;
    game.profile.bulletMultiplier = 2;
    advance(game, 1);
    REQUIRE(shot.count == 2 && shot.fired && scene.roundsFired == 19);
    shot.loadVehicle();
    game.resetEffects();
    REQUIRE(scene.spawned == 11 && scene.launched == 10 && scene.handedOff == 10 && scene.discarded == 1 && !shot.count);

    game = start();
    game.profile.effect = Blast;
    game.profile.delay = 100;
    game.profile.bulletMultiplier = 10;
    scene.ammo = {0x362C337E, 30, 29, 100};
    scene.shooting = true;
    advance(game, 1, 25);
    REQUIRE(scene.booms == 10 && scene.roundsFired == 9);
    scene.ammo = {0xA0F6D6A7, 8, 7, 42};
    game.profile.bulletMultiplier = 2;
    advance(game, 3, 25);
    REQUIRE(scene.booms == 10 && scene.roundsFired == 9);
    advance(game, 1, 25);
    REQUIRE(scene.booms == 12 && scene.roundsFired == 10 && scene.firedWeapon == 0xA0F6D6A7 && scene.roundDamage == 20);
    scene.player = 2;
    scene.shooting = false;
    advance(game, 14);
    REQUIRE(scene.booms == 12 && scene.roundsFired == 10 && game.lead == Lucia);
}

static void shotEffects() {
    auto g = start();
    constexpr float pi = std::numbers::pi_v<float>;
    scene.ammo = {0x362C337E, 30, 29, 120};
    scene.shooting = true;
    g.profile.effect = Blast;
    scene.position = {120.f, -240.f, 10.f};
    scene.cameraOrigin = {121.f, -242.f, 12.f};
    scene.gameplayRotation = {0.f, 0.f, -pi / 2};
    scene.range = 40.f;
    for (const auto& [rotation, expected] : {
        std::pair{Vector3{0, 0, pi / 2}, Vector3{81.f, -242.f, 12.f}},
        std::pair{Vector3{0, 0, -pi / 2}, Vector3{161.f, -242.f, 12.f}},
        std::pair{Vector3{0, 0, pi}, Vector3{121.f, -282.f, 12.f}},
        std::pair{Vector3{pi / 6, 0, 0}, Vector3{121.f, -207.359f, 32.f}},
        std::pair{Vector3{-pi / 4, 0, pi / 4}, Vector3{101.f, -222.f, -16.2843f}}
    }) {
        scene.cameraRotation = rotation;
        const int before = scene.booms;
        --scene.ammo.rounds;
        advance(g, 1, 300);
        REQUIRE(scene.booms == before + 1 && scene.kind == 0);
        REQUIRE(std::hypot(scene.impact.x - expected.x, scene.impact.y - expected.y, scene.impact.z - expected.z) < .001f);
    }
    scene.range = 5000.f;
    const int hits = scene.booms;
    --scene.ammo.rounds;
    advance(g, 1, 300);
    REQUIRE(scene.booms == hits);
    scene.range = 1.f;
    --scene.ammo.rounds;
    advance(g, 1, 33);
    REQUIRE(scene.booms == hits);
    scene.range = 40.f;
    --scene.ammo.rounds;
    advance(g, 1, 33);
    REQUIRE(scene.booms == hits + 1);
    --scene.ammo.rounds;
    advance(g, 1, 33);
    REQUIRE(scene.booms == hits + 1);

    g = start();
    g.profile.effect = Fire;
    scene.ammo = {0x362C337E, 30, 29, 120};
    scene.shooting = true;
    scene.range = 2.f;
    advance(g, 5);
    REQUIRE(!scene.booms && !scene.roundsFired);
    scene.range = 24.f;
    --scene.ammo.rounds;
    advance(g, 1, 350);
    REQUIRE(scene.booms == 1 && scene.kind == 2);
    for (auto [mode, kind] : {std::pair{Blast,0}, {Water,10}, {Firework,21}}) {
        g.profile.effect = mode;
        --scene.ammo.rounds;
        advance(g, 1, 350);
        REQUIRE(scene.kind == kind);
    }
    REQUIRE(scene.booms == 4);
    g.profile.effect = Airstrike;
    --scene.ammo.rounds;
    advance(g, 1, 350);
    REQUIRE(scene.booms == 9);
    g.profile.effect = DeletePeople;
    scene.target = {2};
    --scene.ammo.rounds;
    advance(g, 1, 350);
    REQUIRE(!scene.removed);
    scene.target = {3};
    scene.actors[3].model = 0x1542;
    scene.mission = true;
    --scene.ammo.rounds;
    advance(g, 1, 350);
    REQUIRE(!scene.removed);
    scene.mission = false;
    --scene.ammo.rounds;
    advance(g, 1, 350);
    REQUIRE(scene.removed == 1);
    g.profile.effect = Cannon;
    g.profile.vehicle = catalog::vehicles.front().key;
    scene.position = {52.f, -79.f, 1.f};
    scene.cameraOrigin = {50.f, -80.f, 3.f};
    scene.cameraRotation = {0.f, 0.f, -pi / 2};
    scene.range = 4.f;
    --scene.ammo.rounds;
    g.tick(g.now + 350);
    auto& shot = g.cannons[Jason];
    REQUIRE(shot.count == 1 && shot.fired && !scene.launched);
    REQUIRE(std::abs(shot.target.x - 54.f) < .001f && std::abs(shot.target.y + 80.f) < .001f);
    scene.cameraOrigin = {60.f, -75.f, 4.f};
    scene.cameraRotation = {};
    shot.loadVehicle();
    advance(g, 1);
    REQUIRE(scene.spawned == 1 && scene.launched == 1);
    REQUIRE(g.profile.vehicle == catalog::vehicles.front().key);
    REQUIRE(scene.velocity.x > 0.f && scene.velocity.y < 0.f && scene.velocity.z > 0.f);
    REQUIRE(std::abs(scene.velocity.y * 2.f + scene.velocity.x) < .001f);
    advance(g, 9);
    REQUIRE(scene.spawned == 1);
    scene.range = 5000.f;
    --scene.ammo.rounds;
    advance(g, 1, 400);
    REQUIRE(shot.fired && shot.target.y > 900.f);
    shot.loadVehicle();
    advance(g, 1);
    REQUIRE(scene.launched == 2 && scene.velocity.y > 57.f);
    scene.shooting = false;
    scene.drawn = true;
    scene.gun = {52.f, -79.f, 1.5f};
    advance(g, 1);
    REQUIRE(!shot.fired && shot.count == 1);
    shot.loadVehicle();
    scene.drawn = false;
    advance(g, 1);
    REQUIRE(!shot.count && scene.discarded == 1 && scene.launched == 2);
    scene.drawn = true;
    g.profile.bulletMultiplier = 2;
    advance(g, 1);
    shot.loadVehicle();
    g.blocked = true;
    advance(g, 1);
    REQUIRE(!shot.count && scene.discarded == 2);
    g.blocked = false;
    scene.cameraOrigin = scene.gun;
    scene.cameraRotation = {pi / 2, 0, 0};
    scene.range = 22.f;
    advance(g, 1, 1500);
    shot.loadVehicle();
    shot.loadVehicle();
    scene.shooting = true;
    advance(g, 1);
    REQUIRE(scene.launched == 4 && scene.velocity.z > 57.f);
    g.profile.effect = Normal;
    advance(g, 28);
    REQUIRE(scene.spawned == 6 && scene.discarded == 2);
}

static void complexion() {
    SkinPlan plan;
    auto& head = plan.original[0];
    head.count = 4;
    head.layers[0] = {200, 90, true, .7f, false};
    head.layers[1] = {201, 24};
    head.layers[2] = {202, 40, true, .4f, true};
    head.layers[3] = {203, 25, true, .3f, false};
    plan.original[3].layers[0] = {88, 99};
    plan.original[3].count = 1;
    REQUIRE(plan.prepare(20) && plan.count == 9);
    REQUIRE(plan.presets[1] == 202 && plan.presets[2] == 201 && plan.presets[3] == 200);
    REQUIRE(plan.changed[0] && plan.changed[1] && plan.changed[2] && !plan.changed[3] && plan.changed[4]);
    REQUIRE(plan.presets[7] == 88 && plan.amounts[7] == 99);
    SkinPlan result;
    for (int z = 0, n = 0; z < SkinPlan::zones; ++z) {
        auto& zone = result.original[z];
        zone.count = plan.original[z].count + (z == 3 ? 0 : 1);
        for (int i = 0; i < zone.count; ++i, ++n) zone.layers[i] = {plan.presets[n], plan.amounts[n]};
    }
    REQUIRE(result.prepare(20) && result.count == plan.count);
    REQUIRE(std::ranges::none_of(result.changed, [](bool b) { return b; }));
    SkinPlan::Zones current{1,2,3,4,5}, updated{6,7,8,9,10};
    void* nodes[5]{};
    for (int i = 0; i < 5; ++i) nodes[i] = reinterpret_cast<void*>(current[i]);
    nodes[2] = reinterpret_cast<void*>(uintptr_t{50});
    REQUIRE(plan.commit(result, nodes, current, updated) == ShadeResult::Loading);
    REQUIRE(reinterpret_cast<uintptr_t>(nodes[0]) == 1 && reinterpret_cast<uintptr_t>(nodes[1]) == 2 &&
            reinterpret_cast<uintptr_t>(nodes[2]) == 50 && reinterpret_cast<uintptr_t>(nodes[4]) == 5);
    nodes[2] = reinterpret_cast<void*>(current[2]);
    auto missing = result;
    --missing.original[0].count;
    REQUIRE(plan.commit(missing, nodes, current, updated) == ShadeResult::Busy);
    REQUIRE(plan.commit(result, nodes, current, updated) == ShadeResult::Done);
    for (int i = 0; i < 5; ++i) REQUIRE(reinterpret_cast<uintptr_t>(nodes[i]) == (i == 3 ? current[i] : updated[i]));
    REQUIRE(result.prepare(-20) && result.changed[0] && result.presets[0] != plan.presets[0]);
    REQUIRE(result.prepare(0) && result.changed[1] && result.count == 5);
    REQUIRE(!result.prepare(101));
    SkinPlan crowded;
    crowded.original[0].count = SkinPlan::capacity;
    for (auto& row : crowded.original[0].layers) row = {13, 100};
    REQUIRE(!crowded.prepare(5));
    auto game = start();
    game.profile.looks[Jason].shade = 20;
    game.profile.looks[Jason].hold[ToneLock] = true;
    advance(game, 35);
    REQUIRE(!scene.equips && game.appearance.feedback[Jason][ToneLock] == "Unavailable");
}

static void contours() {
    Geometry own;
    own.layout.base = {-.2f, -.2f, -.2f};
    own.layout.step = {.000001f, .000001f, .00001f};
    auto donor = own;
    auto word = [](int sx, int depth, int height) {
        const uint64_t z = 200000 + height, y = 200000 + depth, x = 20000 + sx;
        return (z & 255) + ((y & 255) << 8) + ((z / 256) << 16) + ((y / 256) << 32) + (x << 48);
    };
    auto depth = [](uint64_t packed) { return int(((packed >> 32 & 65535) << 8) | (packed >> 8 & 255)); };
    for (int row = -18; row <= 18; ++row) for (int col = -14; col <= 14; ++col) {
        const int y = -105000 + 1700 * std::abs(col) + 1400 * std::abs(row);
        own.positions.push_back(word(col * 500, y, row * 5000));
        donor.positions.push_back(word(col * 500, y - (std::abs(col) < 4 ? 5500 : 0), row * 5000));
    }
    own.positions.push_back(word(0, 87000, 95000));
    donor.positions.push_back(word(0, 78000, 92000));
    donor.positions.push_back(word(0, 88000, 94000));
    std::reverse(donor.positions.begin(), donor.positions.end());
    const auto saved = own.positions;
    std::vector<uint64_t> changes;
    REQUIRE(blendFeatures(own, donor, 100, changes) == Contours);
    REQUIRE(saved == own.positions && changes.size() == saved.size());
    const size_t nose = 18 * 29 + 14, lip = nose - 7 * 29, eye = nose + 7 * 29 + 7;
    REQUIRE(depth(changes[nose]) + 4000 < depth(saved[nose]));
    REQUIRE(changes[lip] == saved[lip] && changes[eye] == saved[eye] && changes.back() == saved.back());
    for (size_t i = 0; i < changes.size(); ++i) {
        REQUIRE(std::abs(depth(changes[i]) - depth(saved[i])) <= 8001);
        REQUIRE(((changes[i] ^ saved[i]) & ~0x0000ffff0000ff00ULL) == 0);
    }
    auto half = changes;
    REQUIRE(blendFeatures(own, donor, 50, half) == Contours);
    REQUIRE(depth(half[nose]) > depth(changes[nose]) && depth(half[nose]) < depth(saved[nose]));
    donor.layout.order = 3;
    REQUIRE(!blendFeatures(own, donor, 100, changes));
    donor.layout.order = 0;
    std::fill(donor.positions.begin(), donor.positions.end(), donor.positions.front());
    REQUIRE(!blendFeatures(own, donor, 100, changes));
}

static void features() {
    Geometry own;
    own.layout.base = {-.2f, -.2f, -.2f};
    own.layout.step = {.000001f, .000001f, .00001f};
    auto word = [](int sx, int depth, int height) {
        const uint64_t z = 200000 + height, y = 200000 + depth, x = 20000 + sx;
        return (z & 255) + ((y & 255) << 8) + ((z / 256) << 16) + ((y / 256) << 32) + (x << 48);
    };
    auto source = own;
    for (int side = -10; side <= 10; ++side) for (int row = -90; row < 90; ++row) {
        const int front = -100000 + std::abs(side) * 2000 + std::abs(row) * 390;
        own.positions.push_back(word(side * 950, front, row * 1000));
        source.positions.push_back(word(side * 950, front - 6000, row * 1000));
    }
    auto saved = own.positions;
    std::vector<uint64_t> applied;
    REQUIRE(blendFeatures(own, source, 100, applied));
    const size_t tip = 10 * 180 + 90;
    REQUIRE(applied.size() == own.positions.size() && applied.front() == own.positions.front());
    REQUIRE(applied.back() == own.positions.back() && applied[tip] == source.positions[tip]);
    REQUIRE(blendFeatures(own, source, 50, applied));
    REQUIRE(applied[tip] == word(0, -103000, 0));
    REQUIRE(own.positions == saved);

    std::vector<uint64_t> resource(2 + sizeof(Surface) / 8 + applied.size() + 1);
    scene.memory = reinterpret_cast<uintptr_t>(resource.data());
    scene.length = resource.size() * sizeof(uint64_t);
    Portrait head;
    head.link = scene.memory;
    head.stream = head.child = resource[0] = scene.memory + 8;
    head.address = resource[1] = scene.memory + 16;
    head.normal = resource.back() = 0x801281ed23f92389ULL;
    head.original = own;
    head.applied = applied;
    head.original.layout.streams[2] = uint32_t((sizeof(Surface) + applied.size() * 8) * 128);
    std::memcpy(resource.data() + 2, &head.original.layout, sizeof(Surface));
    std::copy(applied.begin(), applied.end(), resource.begin() + 18);
    REQUIRE(head.holds(head.applied) && !head.holds(head.original.positions));
    for (size_t index : {size_t{0}, size_t{1}, size_t{2}, 18 + tip, resource.size() - 1}) {
        resource[index] ^= 1;
        REQUIRE(!head.holds(head.applied));
        resource[index] ^= 1;
    }
    std::copy(saved.begin(), saved.end(), resource.begin() + 18);
    REQUIRE(!head.holds(head.applied) && head.holds(head.original.positions));
    --scene.length;
    REQUIRE(!head.holds(head.original.positions));
    scene.memory = 0;
    scene.length = 0;
    source.positions.pop_back();
    REQUIRE(!blendFeatures(own, source, 50, applied));
    source.positions.push_back(saved.back());
    source.layout.streams[5] = 0x00101010;
    REQUIRE(!blendFeatures(own, source, 50, applied));
    source.layout = own.layout;
    source.layout.step[1] = 0;
    REQUIRE(!blendFeatures(own, source, 50, applied));
    REQUIRE(!blendFeatures(own, own, 100, applied));
    std::reverse(source.positions.begin(), source.positions.end());
    source.layout = own.layout;
    REQUIRE(!blendFeatures(own, source, 100, applied));

    auto game = start();
    game.profile.looks[Lucia].donor = 0xc109b0fcfa934ae2ULL;
    game.profile.looks[Lucia].hold[FaceLock] = true;
    game.profile.looks[Lucia].parts[Head] = {0x0008, 0x44e21c90, 0xff0f0401};
    scene.player = 2;
    advance(game, 60);
    REQUIRE(!scene.equips && !scene.removes && wearing(scene.actors[2], 2));
    REQUIRE(game.appearance.feedback[Lucia][FaceLock] == "Renderer unavailable");
    game.toggleLock(Lucia, FaceLock);
    game.toggleLock(Lucia, FaceLock);
    REQUIRE(!game.profile.looks[Lucia].donor && game.profile.looks[Lucia].parts[Head].item == 2);
    game.setPart(Lucia, Head, leadHeads[Lucia]);
    advance(game, 60);
    REQUIRE(!game.profile.looks[Lucia].donor && wearing(scene.actors[2], leadHeads[Lucia]));
}

static void migrated(const fs::path& mods, const fs::path& scratch) {
    const auto source = mods / "PengBoy" / "profile.ini";
    const auto destination = scratch / "reloaded.ini";
    auto loaded = Profile::read(source);
    REQUIRE(loaded.write(destination));
    REQUIRE(loaded == Profile::read(destination));
    REQUIRE(std::ranges::none_of(loaded.cash, [](const auto& cash) {return cash.target >= 0 || cash.hold;}));
    REQUIRE(std::ranges::none_of(loaded.shared, [](const auto& cash) {return cash.target >= 0 || cash.hold;}));
    for (int pass = 0; pass < 2; ++pass) {
        auto game = start();
        game.profile = pass ? Profile::read(destination) : loaded;
        game.path = scratch / "session" / "profile.ini";
        for (int who = 0; who < Leads; ++who) {
            auto& actor = scene.actors[who + 1];
            actor.controls = 0;
            for (auto& control : catalog::controls) {
                actor.shape[actor.controls++] = {control.more, 0.f};
                if (control.less) actor.shape[actor.controls++] = {control.less, 0.f};
            }
        }
        scene.player = 2;
        scene.car = 10;
        scene.ammo = {0x1122, 5, 2, 3};
        advance(game, 150);
        REQUIRE(scene.healed && scene.stamina && scene.focus && scene.ammoSets && scene.fuel && scene.morphs);
        for (int who = 0; who < Leads; ++who) {
            auto& look = game.profile.looks[who];
            REQUIRE(look.hold[BodyLock] && !look.shape.empty());
            const auto& actor = scene.actors[who + 1];
            for (auto [key, value] : look.shape) {
                auto ctrl = std::ranges::find(catalog::controls, key, &Control::more);
                REQUIRE(ctrl != catalog::controls.end());
                const auto high = std::ranges::find(actor.shape, key, &VhBodyControl::id);
                const auto low = std::ranges::find(actor.shape, ctrl->less, &VhBodyControl::id);
                REQUIRE(high != std::end(actor.shape) && low != std::end(actor.shape));
                REQUIRE(std::abs(high->value - low->value - value / 1000.f) < .0001f);
            }
            if (look.hold[HairLock] && look.parts[Hair].item)
                REQUIRE(wearing(actor, look.parts[Hair].item) && (!look.parts[Dye].item || wearing(actor, look.parts[Dye].item)));
            REQUIRE(wearing(actor, 0x3421) && wearing(actor, who + 1));
            std::printf("Pass %d / %s / %zu sliders / shade %+d / hair %08x / features %016llx\n",
                pass + 1, names[who], look.shape.size(), look.shade, look.parts[Hair].item, look.donor);
        }
        REQUIRE(scene.payCalls == 0 && scene.ammo.rounds == 2 && !scene.grants && !scene.map);
        REQUIRE(loaded == Profile::read(source));
    }
}

int main(int argc, char** argv) {
    auto folder = fs::current_path() / ("scenario-" + std::to_string(GetCurrentProcessId()));
    try {
        fs::create_directories(folder);
        const auto scenario = argc > 1 ? std::string_view(argv[1]) : "all";
        if (scenario == "profile" && argc == 3) migrated(argv[2], folder);
        else {
            bool matched = false;
            for (const auto& [name, run] : std::map<std::string, std::function<void()>>{
                {"clothing_slots", [&] { clothingSlots(folder); }}, {"found_accessories", [&] { foundAccessories(folder); }},
                {"wardrobe_removal", wardrobeRemoval}, {"take_off_outfit", takeOffOutfit},
                {"personal_vehicles", personalVehicles}, {"partner_heat", partnerHeat},
                {"wanted_locks", [&] { wantedLocks(folder); }}, {"shared_effects", [&] { sharedEffects(folder); }}, {"training", [&] { trainingLevels(folder); }},
                {"screenshot_keys", screenshotKeys}, {"keyboard_messages", keyboardMessages},
                {"inventory", [&] { inventoryActions(folder); }}, {"inventory_removal", inventoryRemoval},
                {"travel_directions", travelDirections}, {"travel_landing", travelLanding}, {"saved_locations", [&] { savedTravel(folder); }},
                {"repeated", [&] { repeatedScenes(folder, false); }}, {"repeated_clothing", [&] { repeatedScenes(folder, true); }},
                {"live_locks", [&] { liveLocks(folder); }},
                {"whole_looks", [&] { wholeLooks(folder); }}, {"body_presets", [&] { bodyPresets(folder); }},
                {"character_bodies", [&] { characterBodies(folder); }},
                {"player_size", playerSize}, {"reset_effects", [&] { resetEffects(folder); }}, {"submenu_arrows", submenuArrows},
                {"first_person", [&] { firstPerson(folder); }}, {"camera_recovery", [&] { cameraRecovery(folder); }},
                {"renderers", [&] { renderers(folder); }}, {"vignette", [&] { vignetteRemoval(folder); }},
                {"profiles", [&] { persistence(folder); }}, {"appearance", [&] { appearance(folder); }},
                {"player_world", metersAndWorld}, {"reserve_ammo", reserveAmmo}, {"rifle_throwable_ammo", rifleAndThrowableAmmo},
                {"parachute", [&] { parachutePolicy(folder); }}, {"economy_wardrobe", moneyAndWardrobe}, {"balances", [&] { balances(folder); }},
                {"menu", [&] { controls(folder); }},
                {"menu_position", [&] { menuPosition(folder); }}, {"menu_artwork", menuArtwork}, {"mouse", mouseControls},
                {"camera_mouse", [] {
                    for (auto name : {L"VodkaRawMouseInput", L"HustlerRawMouseInput"}) cameraMouse(name);
                }},
                {"vehicle_actions", vehicleActions}, {"vehicle_targeting", vehicleTargeting},
                {"event_vehicles", eventVehicles}, {"auto_nitrous", [&] { autoNitrous(folder); }},
                {"vehicle_prompts", vehiclePrompts}, {"hud_prompts", hudPrompts}, {"vehicle_security", vehicleSecurity}, {"police_actions", policeActions},
                {"crime_reports", crimeReports},
                {"partial_looks", [&] { partialLooks(folder); }}, {"legacy_looks", [&] { legacyLooks(folder); }},
                {"mod_shop", modShop}, {"location_banner", [&] { locationBanner(folder); }}, {"location_modes", [&] { locationModes(folder); }},
                {"barber", [&] { barber(folder); }},
                {"streaming", lateModel}, {"hair", learnHair}, {"fun_bullets", shotEffects}, {"bullet_multiplier", [&] { bulletMultiplier(folder); }},
                {"face", features}, {"contours", contours}, {"complexion", complexion}
            }) if (scenario == "all" || scenario == name) {
                matched = true;
                run();
            }
            REQUIRE(matched);
        }
        fs::remove_all(folder);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        fs::remove_all(folder);
        return 1;
    }
}
