#include "menu.hpp"

#include <algorithm>
#include <format>

namespace victory {
namespace {
constexpr const char* wantedLocks[] = {"Off", "Soft", "Hard"};
constexpr const char* clocks[] = {"Story", "Hold", "System"};
constexpr const char* units[] = {"km/h", "mph", "Both"};
constexpr const char* corners[] = {"Top left", "Top right", "Bottom left", "Bottom right"};
constexpr const char* bannerModes[] = {"Off", "On entry", "Always"};
constexpr const char* parachuteModes[] = {"Story", "Always", "Never", "Soft never"};
}

std::string dollars(int64_t amount) {
    if (amount < 0) return "Unavailable";
    auto digits = std::to_string(amount);
    for (int p = static_cast<int>(digits.size()) - 3; p > 0; p -= 3) digits.insert(p, ",");
    return "$" + digits;
}

std::vector<Option>& Menu::section(const std::string& parent, const std::string& key, std::string title, std::string help, const char* icon) {
    auto& page = pages[key];
    page.title = title;
    page.icon = icon ? icon : pages.at(parent).icon;
    auto& link = pages.at(parent).items.emplace_back(Option{std::move(title), std::move(help), {}});
    link.destination = key;
    link.icon = icon;
    return page.items;
}

Menu::Menu(Runtime& runtime, HMODULE module) : game(runtime), plugin(module) {
    pages["home"].title = "Story mode";
    auto& player = section("home", "player", "Player", "Manage player assists and screen effects, or recover a stuck camera.", "hud/health");
    section("home", "appearance", "Appearance", "Save complete looks for Jason or Lucia. Load everything or just one feature.", "hud/appearance");
    auto& relationships = section("home", "stats", "Relationship & professionalism", "Hold their shared relationship and each character's professionalism.", "hud/relationship");
    auto& cars = section("home", "cars", "Vehicles", "Service your current vehicle or the closest one within 12 meters.", "hud/vehicle");
    auto& weapons = section("home", "weapons", "Weapons & inventory", "Give or remove weapons and inventory items, or choose an effect for your shots.", "hud/weapon");
    auto& world = section("home", "world", "Time & weather", "Set the time, follow your PC clock or let the story decide.", "hud/time");
    auto& funds = section("home", "funds", "Money", "Set a wallet target for each character or manage shared BuckMe checking.", "hud/bank");
    auto& discovery = section("home", "discovery", "Wardrobe & map", "These actions can change your save. Make a separate manual save first.", "hud/wardrobe");
    teleportPages();
    section("home", "keys", "Shortcuts", "Review all shortcuts. Press Tab on an action to assign, replace or delete a key.", "hud/shortcuts");
    pages.at("keys").searchValues = true;
    auto& settings = section("home", "settings", "Settings", "Reset effects and locks or view the trainer version and credits.", "hud/guide");

    for (const auto& setting : switches) {
        auto& menu = setting.target == Switch::Vehicle ? cars : player;
        const bool startupOnly = setting.target == Switch::Renderer && !game.renderer.suppressVignette;
        const auto help = startupOnly ? "This renderer needs a restart. Use a launcher that reads the profile or adjust F10 > Picture." : setting.help;
        menu.push_back({setting.label, help, [this, setting](int) {
            bool& enabled = game.profile.*setting.enabled;
            enabled = !enabled;
            game.dirty = true;
            if (setting.target == Switch::Renderer) {
                if (game.renderer.suppressVignette) game.renderer.suppressVignette(enabled);
                game.commit();
                if (game.dirty) return;
                if (!game.renderer.suppressVignette && enabled != game.vignetteRemovedAtLaunch)
                    return game.tell("Saved. Restart if your launcher reads this setting. Otherwise use F10 > Picture.");
            }
            if (!game.blocked) game.tell(std::string(setting.label) + (enabled ? " on" : " off"));
        }, [this, setting, startupOnly] {
            const bool enabled = game.profile.*setting.enabled;
            if (startupOnly && enabled != game.vignetteRemovedAtLaunch)
                return enabled ? "On (restart)" : "Off (restart)";
            return enabled ? "On" : "Off";
        }, setting.id});
    }
    player.push_back({"Effect targets", "Apply player assists and Fun bullets to both leads when together, or only the character you control.", [this](int) {
        game.profile.bothLeads = !game.profile.bothLeads;
        game.appearance.nextScan = 0;
        game.dirty = true;
    }, [this] { return game.profile.bothLeads ? "Both leads" : "Player only"; }, "effects.targets"});
    player.push_back({"Parachute", "Always refills stock. Soft never stocks one during missions and removes it on landing in free roam. Choose Show or Hide in Items.", [this](int step) {
        auto& mode = game.profile.parachute;
        mode = (mode + (step < 0 ? ParachuteModes - 1 : 1)) % ParachuteModes;
        game.nextParachute = 0;
        game.dirty = true;
        if (!game.blocked) game.tell(std::string("Parachute / ") + parachuteModes[mode]);
    }, [this] { return parachuteModes[game.profile.parachute]; }, "player.parachute", true});
    section("player", "skills", "Skills", "Edit one character's training levels in the current save. Make a separate save before changing skills.");
    for (int who = 0; who < Leads; ++who) {
        const auto key = std::format("skills.{}", names[who]);
        auto& skills = section("skills", key, names[who], std::format("Change {}'s skills once. Changes follow your story save.", names[who]));
        pages.at(key).skillsFor = who;
        for (const auto skill : {Training::Strength, Training::Cardio, Training::Focus}) {
            const char* effect = skill == Training::Strength ? (who == Lucia ?
                "Strength affects health and muscle. Level 5 is a special build with no extra health." :
                "Strength affects health and muscle.") : skill == Training::Cardio ? "Cardio affects maximum stamina." : "This changes your Focus level.";
            skills.push_back({Training::labels[skill], std::format("{} Choose a level, then select to apply. Progress within this skill resets.", effect),
                [this, who, skill](int step) { game.setSkill(who, skill, step); }, [this, who, skill] {
                    const auto& state = game.training[who];
                    if (state.who != who || !state.source.map) return std::string(state.next > game.now ? "Unavailable" : "Reading");
                    const int level = state.level[skill], target = state.target[skill];
                    return level == target ? std::format("Level {}", level) : std::format("{} > {}", level, target);
                }, {}, true});
        }
        skills.push_back({"Max all skills", std::format("Raise {}'s regular skills to level {}. Leave higher levels and other characters alone.", names[who], Training::regularMax),
            [this, who](int) { game.setSkill(who, Training::All); }, [who] { return names[who]; }, {}, false, 0, true});
    }
    auto& police = section("player", "police", "Wanted level", "Choose a level, hold it or clear the police search and heat.");
    player.back().value = [this] {
        if (game.profile.wantedLock == Soft && game.phase != StoryPhase::FreeRoam) return std::string("Soft paused");
        return game.profile.wantedLock ? std::format("{} / {}", wantedLocks[game.profile.wantedLock], game.profile.wanted) : std::format("{} / 6", game.police.level);
    };
    police.push_back({"Set wanted level", "Choose 0 to 6 with the arrows. Select to apply. Changes apply immediately while locked.", [this](int step) {
        if (step) {
            game.profile.wanted = std::clamp(game.profile.wanted + step, 0, 6);
            game.dirty = true;
        }
        if (!step || game.profile.wantedLock) game.updatePolice(PoliceAction::Set);
    }, [this] { return std::to_string(game.profile.wanted); }, "wanted.set", true});
    police.push_back({"Lock wanted level", "Soft pauses for missions. Hard holds during missions and may block objectives. At zero, prevent new stars.", [this](int step) {
        game.updatePolice(PoliceAction::Lock, step);
    }, [this] { return game.profile.wantedLock == Soft && game.phase != StoryPhase::FreeRoam ? "Soft paused" : wantedLocks[game.profile.wantedLock]; }, "wanted.lock", true});
    police.push_back({"Clear wanted & heat", "Release the lock and clear pursuits, witness reports and police identification for both leads. Same as F4.", [this](int) {
        game.updatePolice(PoliceAction::Clear);
    }, [this] { return game.police.finishAt ? "Clearing" : ""; }, "wanted.clear"});
    auto& recovery = player.emplace_back(Option{"Recover camera", "Release a stuck camera, turn off First person and return to gameplay. Use only in free roam.", [this](int) {
        game.recoverCamera();
    }, [this] { return game.camera.checkAt ? "Recovering" : ""; }, "camera.recover"});
    recovery.needsCamera = false;
    cars.push_back({"Speed units", "Choose kilometers per hour, miles per hour or both.", [this](int step) {
        auto& unit = game.profile.speedUnit;
        unit = (unit + (step < 0 ? 2 : 1)) % 3;
        game.dirty = true;
    }, [this] { return units[game.profile.speedUnit]; }, {}, true});
    cars.push_back({"Speed position", "Move the speedometer to a screen corner.", [this](int step) {
        auto& corner = game.profile.speedCorner;
        corner = (corner + (step < 0 ? 3 : 1)) % 4;
        game.dirty = true;
    }, [this] { return corners[game.profile.speedCorner]; }, {}, true});
    for (int who = 0; who < Leads; ++who) appearancePages(who);

    relationships.push_back({"Hold relationship", "Restores the chosen points and level within the current story limit.", [this](int) {
        game.profile.relationship = !game.profile.relationship;
        game.nextStats = 0;
        game.dirty = true;
    }, [this] { return game.profile.relationship ? "On" : "Off"; }, "relationship"});
    relationships.push_back({"Relationship points", "Choose 0 to 100. The current story chapter can cap the result.", [this](int step) {
        game.profile.points = std::clamp(game.profile.points + (step ? step : 1), 0, 100);
        game.nextStats = 0;
        game.dirty = true;
    }, [this] { return std::format("{} / 100", game.profile.points); }, {}, true});
    relationships.push_back({"In game", "The measured value can differ from the target until a mission ends.", {}, [this] {
        if (game.profile.relationship && game.bondPaused) return std::string("Paused by story");
        return game.livePoints < 0 ? "Unavailable" : std::format("{} / 100", game.livePoints);
    }});
    for (int who = 0; who < Leads; ++who) {
        relationships.push_back({std::format("{} / Hold profile", names[who]), "Keep the selected criminal profile for this character.", [this, who](int) {
            auto& on = game.profile.professional[who];
            on = !on;
            game.nextStats = 0;
            game.dirty = true;
        }, [this, who] { return game.profile.professional[who] ? "On" : "Off"; },
        std::format("professional.{}", names[who])});
        relationships.push_back({std::format("{} / Profile", names[who]), "Left and right choose a profile. Enable Hold profile to keep it.", [this, who](int step) {
            auto& selected = game.profile.temper[who];
            constexpr int count = static_cast<int>(std::size(tempers));
            selected = (selected + (step < 0 ? count - 1 : 1)) % count;
            game.nextStats = 0;
            game.dirty = true;
        }, [this, who] { return tempers[game.profile.temper[who]].name; }, {}, true});
    }

    for (auto [service, label, hint, id] : {
        std::tuple{Service::Repair, "Repair & clean", "Repair the body, engine and fuel tank and remove dirt.", "repair"},
        std::tuple{Service::Clean, "Clean", "Remove dirt without repairing damage.", "clean"},
        std::tuple{Service::Unlock, "Unlock", "Release door locks and ignition restrictions.", "unlock"},
        std::tuple{Service::Security, "Remove vehicle security", "Unlock doors and ignition. Remove alarms, theft flags and known trackers without starting the engine.", "security"}
    }) {
        cars.push_back({label, hint, [this, service](int) { game.vehicleService(service); }, {}, id});
    }
    auto& spawn = section("cars", "spawn", "Spawn a vehicle", "Choose a vehicle to spawn ahead of you.");
    for (const auto& car : catalog::vehicles) {
        spawn.push_back({car.name, std::format("{}  /  Spawn nearby", car.group), [this, car](int) {
            game.enqueue(JobType::Spawn, car.key);
        }, [this, car] { return game.profile.vehicle == car.key ? "Last" : ""; }, std::format("spawn.{:016x}", car.key)});
    }
    cars.push_back({"Spawn last vehicle", "Spawn another copy of the last successful selection.", [this](int) {
        if (!game.profile.vehicle) return game.tell("Choose a vehicle first.");
        game.enqueue(JobType::Spawn, game.profile.vehicle);
    }, [this] {
        const auto found = std::ranges::find(catalog::vehicles, game.profile.vehicle, &Choice::key);
        return found == catalog::vehicles.end() ? "None" : found->name;
    }, "spawn.last"});
    cars.push_back({"Unlock vehicle mods", "Unlock parts, kits, and liveries from all sources. Reopen the shop when done. Prices and compatibility still apply.", [this](int) {
        if (!game.ready || game.saving || game.storyPhase() != StoryPhase::FreeRoam) return game.tell("Wait for free roam and for saving to finish.");
        if (game.modShop.running) return game.tell("Vehicle mods are already being unlocked.");
        if (game.closet.running || game.inventoryBusy) return game.tell("Finish the current inventory change first.");
        game.modShop = {};
        game.modShop.running = true;
    }, [this] {
        const auto& shop = game.modShop;
        if (shop.running && shop.pausedAt) return std::string("Paused");
        if (shop.running && shop.cursor == std::size(shop.rewards)) return std::string("Checking parts");
        return shop.running ? std::format("{} / {}", shop.cursor, std::size(shop.rewards)) : shop.result;
    }, {}, false, 0, true});

    inventoryPages();
    auto& bullets = section("weapons", "fun", "Fun bullets", "Your shots use the crosshair. Your partner uses their combat target when Both leads is selected.");
    for (int mode = 0; mode < Effects; ++mode) {
        constexpr const char* tips[] = {"Multiply regular rounds without an impact effect. Choose 1x for ordinary fire.", "Ignite the hit with a Molotov. Even 1x can set vehicles on fire.", "Trigger an explosion.", "Release a burst of water.", "Trigger a firework.", "Call in a cluster of explosions.", "Remove the targeted ambient pedestrian. Named mission characters are excluded.", "Launch a random vehicle toward the crosshair. Each round in a group gets a different model, including boats, aircraft and trains."};
        bullets.push_back({bulletModes[mode], tips[mode], [this, mode](int) {
            game.profile.effect = game.profile.effect == mode ? Normal : mode;
            game.dirty = true;
            if (!game.blocked) game.tell(std::string("Shots / ") + bulletModes[game.profile.effect]);
        }, [this, mode] { return game.profile.effect == mode ? "Selected" : ""; }, std::format("bullets.{}", mode)});
    }
    bullets.push_back({"Multiplier", "2x adds one round to your shot. Special effects also repeat. Normal 1x disables both.", [this](int step) {
        game.profile.bulletMultiplier = std::clamp(game.profile.bulletMultiplier + (step < 0 ? -1 : 1), 1, Profile::maxMultiplier);
        game.dirty = true;
    }, [this] { return std::format("{}x", game.profile.bulletMultiplier); }, {}, true});
    weapons.push_back({"Time between effects", "Space out special effects. Normal follows your fire rate. Vehicle cannon waits at least 1.2 seconds between groups.", [this](int step) {
        game.profile.delay = std::clamp(game.profile.delay + (step < 0 ? -50 : 50), 100, 2000);
        game.dirty = true;
    }, [this] { return std::format("{} ms", game.profile.delay); }, {}, true});
    weapons.push_back({"Minimum range", "Skip nearby effects. Normal and Vehicle cannon work at any range.", [this](int step) {
        game.profile.distance = std::clamp(game.profile.distance + (step < 0 ? -1 : 1), 3, 100);
        game.dirty = true;
    }, [this] { return std::format("{} m", game.profile.distance); }, {}, true});

    world.push_back({"Clock", "Story runs normally. Hold keeps your chosen time. System follows your PC and pauses during missions.", [this](int step) {
        game.profile.clock = (game.profile.clock + (step < 0 ? 2 : 1)) % 3;
        game.nextTime = 0;
        game.dirty = true;
        if (!game.blocked) game.tell(std::string("Clock / ") + clocks[game.profile.clock]);
    }, [this] { return game.profile.clock == Local && game.phase != StoryPhase::FreeRoam ? "System paused" : clocks[game.profile.clock]; }, "clock.mode", true});
    for (int unit : {60, 1}) world.push_back({unit == 60 ? "Hour" : "Minute", "Set the time for Hold or Apply once. Use left and right to adjust.", [this, unit](int step) {
        game.profile.minute = (game.profile.minute + (step < 0 ? -unit : unit) + 1440) % 1440;
        game.nextTime = 0;
        game.dirty = true;
    }, [this, unit] { return std::format("{:02d}", unit == 60 ? game.profile.minute / 60 : game.profile.minute % 60); }, {}, true});
    world.push_back({"Apply once", "Jump to the specified time, then let the story clock run.", [this](int) {
        if (!game.ready) return game.tell("Wait for a playable character.");
        game.profile.clock = Story;
        game.applyTime(game.profile.minute);
        game.dirty = true;
    }, [this] { return std::format("{:02d}:{:02d}", game.profile.minute / 60, game.profile.minute % 60); }, "clock.once"});
    auto& sky = section("world", "weather", "Weather", "Choose a weather type to keep. Story releases your selection.");
    sky.push_back({"Story weather", "Clear the persistent weather setting.", [this](int) {
        game.chooseWeather(0);
    }, [this] { return game.profile.weather ? "" : "Selected"; }, "sky.story"});
    for (auto skyType : catalog::weather) {
        sky.push_back({skyType.name, skyType.group, [this, skyType](int) {
            game.chooseWeather(static_cast<Key>(skyType.key));
        }, [this, skyType] { return game.profile.weather == skyType.key ? "Selected" : ""; }, std::format("sky.{:08x}", skyType.key)});
    }
    for (const auto i : moneyAccounts) {
        const auto label = std::string(accounts[i]);
        auto& account = section("funds", label, label, i == Pocket ? "Set this character's cash. Jason and Lucia each have their own target." :
            "Shared checking. Open BuckMe in the story first.", i == Pocket ? "hud/wallet" : "hud/buckme");
        funds.back().value = [this, i] { return dollars(game.funds[i].balance); };
        account.push_back({"Current balance", "The last balance read from the game.", {}, [this, i] { return dollars(game.funds[i].balance); }});
        account.push_back({"Target amount", "Type a value from $0 to " + dollars(Balance::maximum) + " or use the arrows. Saving a target alone does not move money.", [this, i](int) {
            if (!game.ready) return game.tell("Load a character first.");
            const auto& goal = i == Pocket ? game.profile.cash[game.lead] : game.profile.shared[i - 1];
            const auto& state = game.funds[i];
            if (goal.hold || state.deadline || state.queued || state.requested) return game.tell("Turn off the hold and wait for any transaction first.");
            const auto initial = goal.target >= 0 ? goal.target : std::clamp<int64_t>(state.balance, 0, Balance::maximum);
            number = NumberEntry{accounts[i], initial, Balance::maximum, [this, i](int value) {
                auto& target = i == Pocket ? game.profile.cash[game.lead] : game.profile.shared[i - 1];
                target.target = value;
                if (target.restore) (i == Pocket ? game.walletRestored[game.lead] : game.checkingRestored) = true;
                game.funds[i].status.clear();
                game.funds[i].unconfirmed = -1;
                game.tell("Target saved. Choose Set balance to apply it now.");
            }, game.lead};
        }, [this, i] {
            if (game.lead < 0) return std::string("Load game");
            const auto target = i == Pocket ? game.profile.cash[game.lead].target : game.profile.shared[i - 1].target;
            return target < 0 ? std::string("Not set") : dollars(target);
        }});
        account.push_back({"Set balance",
            "Apply once. A lower target removes money. Larger targets raise the wallet and checking limits automatically.", [this, i](int) {
            game.requestMoney(i);
        }, [this, i] { return game.funds[i].status; }, {}, false, 0, true});
        account.push_back({"Hold exact balance",
            "Restore the target after spending or earning money, even in another save. Turn this off to edit the target.", [this, i](int) {
            if (!game.ready) return game.tell("Wait for a character.");
            auto& goal = i == Pocket ? game.profile.cash[game.lead] : game.profile.shared[i - 1];
            if (goal.target < 0) return game.tell("Set a target amount first.");
            if (!goal.hold && game.saving) return game.tell("Wait for saving to finish.");
            goal.hold = !goal.hold;
            game.dirty = true;
            if (goal.hold) game.requestMoney(i);
            else game.funds[i].requested = false;
        }, [this, i] {
            if (game.lead < 0) return "Load game";
            return (i == Pocket ? game.profile.cash[game.lead].hold : game.profile.shared[i - 1].hold) ? "On" : "Off";
        }, {}, false, 0, true});
        account.push_back({"Restore on load", "Apply the target once after loading any save. You can spend and earn normally when Hold is off.", [this, i](int) {
            if (!game.ready) return game.tell("Wait for a character.");
            auto& goal = i == Pocket ? game.profile.cash[game.lead] : game.profile.shared[i - 1];
            if (goal.target < 0) return game.tell("Set a target amount first.");
            goal.restore = !goal.restore;
            (i == Pocket ? game.walletRestored[game.lead] : game.checkingRestored) = true;
            game.dirty = true;
        }, [this, i] {
            if (game.lead < 0) return "Load game";
            return (i == Pocket ? game.profile.cash[game.lead].restore : game.profile.shared[i - 1].restore) ? "On" : "Off";
        }, {}, false, 0, true});
    }
    funds.push_back({"No money limit", "Large Wallet and BuckMe targets turn this on automatically. Turning it off can cut excess funds on the next load.", [this](int) {
        auto& enabled = game.profile.noMoneyLimit;
        enabled = !enabled;
        game.moneyLimits.sync(enabled, game.now);
        game.dirty = true;
    }, [this] {
        if (!game.profile.noMoneyLimit) return "Off";
        return game.moneyLimits.wallet && game.moneyLimits.checking ? "On" : "Waiting";
    }, {}, false, 0, true, "hud/cash"});

    for (auto collection : {WardrobeAction::Clothes, WardrobeAction::Salon, WardrobeAction::All}) {
        const char* caption = collection == WardrobeAction::All ? "Unlock wardrobe & salon" : collection == WardrobeAction::Salon ? "Unlock salon styles" : "Unlock clothing";
        const char* help = collection == WardrobeAction::Salon ? "Active character only. Finish shopping tutorials first. This can affect story progress and saves." :
            "Adds items for the active character. Find hats and glasses under Found accessories. Finish shopping tutorials first and back up your save.";
        discovery.push_back({caption, help, [this, collection](int) {
            game.startWardrobe(collection);
        }, [this] { return game.lead < 0 ? "Waiting" : names[game.lead]; }, {}, false, 0, true});
    }
    auto& found = section("discovery", "found", "Found accessories", "All styles are available here, even when your in-game Found slots are full. Equip a piece and save it with a look.");
    for (const auto* name : names) {
        auto& page = found.emplace_back(Option{name, "Choose found headwear or eyewear for this character.", {}});
        page.destination = std::format("{}.{}.found", name, locks[ClothingLock]);
    }
    discovery.push_back({"Take off current outfit", "Keep base layers and ownership. If clothing is locked, the lock follows this change.", [this](int) {
        game.enqueue(JobType::TakeOffOutfit, 0);
    }, [this] { return game.lead < 0 ? "Waiting" : names[game.lead]; }, "outfit.off"});
    discovery.push_back({"Remove unworn clothing", "Remove only unworn items from this character's wardrobe. Make a manual save first.", [this](int) {
        game.startWardrobe(WardrobeAction::RemoveUnworn);
    }, [this] { return game.lead < 0 ? "Waiting" : names[game.lead]; }, {}, false, 0, true});
    discovery.push_back({"Stop wardrobe changes", "Cancel remaining work. Items already added or removed stay changed.", [this](int) {
        if (!game.closet.running) return;
        ++game.inventoryRevision;
        game.closet.running = false;
        game.closet.result = std::format("{} changed", game.closet.changed);
        game.tell("Wardrobe stopped. No further items queued.");
    }, [this] {
        const auto& job = game.closet;
        const auto count = job.removals.empty() ? job.items.size() : job.removals.size();
        return job.running && count ? std::format("{} / {}", job.cursor, count) : job.result;
    }});
    for (auto [part, field, label, hint, id] : {
        std::tuple{LocationPart::Banner, &Profile::locationBanner, "Location banner", "The large district graphic at the top. On entry shows it on return. Always keeps it visible between other banners.", "location.banner"},
        std::tuple{LocationPart::Name, &Profile::locationName, "Minimap location name", "The local name above the minimap. On entry shows it briefly each time you enter an area. Always keeps it visible.", "location.name"}
    }) {
        discovery.push_back({label, hint, [this, part, field, label](int step) {
            auto& mode = game.profile.*field;
            mode = game.location.unavailable ? OriginalBanners : (mode + (step < 0 ? LocationModes - 1 : 1)) % LocationModes;
            game.location.reset(part);
            game.dirty = true;
            if (!game.blocked) game.tell(std::format("{} / {}", label, bannerModes[mode]));
        }, [this, field] { return game.location.unavailable ? "Unavailable" : bannerModes[game.profile.*field]; }, id, true});
    }
    discovery.push_back({"Reveal map", "Sweep the pause map in small steps. Revealed areas may stay discovered on save.", [this](int) {
        if (!game.ready || game.saving) return game.tell("Wait until the character is ready.");
        if (game.reveal < 0) game.reveal = 0;
    }, [this] { return game.reveal < 0 ? "" : "Running"; }, {}, false, 0, true});
    discovery.push_back({"Stop map sweep", "Stops future map updates. Visited cells stay revealed.", [this](int) { game.reveal = -1; }});

    settings.push_back({"Reset all effects", "Stop effects and release all locks for both characters. Keep saved looks, targets and shortcuts. Completed actions stay in the game.", [this](int) {
        game.resetEffects();
    }, {}, {}, false, 0, true});
    settings.push_back({"Profile", "PengBoy / profile.ini stores your settings across saves and restarts.", {}, [this] {
        return game.dirty ? "Saving" : PENG_BOY_VERSION;
    }});
    auto& credits = section("settings", "credits", "Credits", "Contributors and references. Full notices are in the licenses folder.");
    credits.push_back({"Peng Boy / GPLv3", "You can modify and share Peng Boy under GPLv3. No warranty. See PengBoy / LICENSE and licenses / SOURCES.md.", {}});
    credits.push_back({"ViceHook", "SDK and plugin simulator by Ethan Aldrich. NativeDB by ScriptHook VI contributors.", {}});
    credits.push_back({"VISE", "letilav0 and contributors. Inventory item removal research.", {}});
    credits.push_back({"Kerosene", "ACDevkit and contributors. Inventory, character controls and gameplay research.", {}});
    credits.push_back({"worldsmith by worldsmithh", "WorldSmith contributors. Body presets, player size, camera recovery, shot effects and story mechanics. Original WorldSmith artwork by Cavs.", {}});
    credits.push_back({"No Filter", "keiranross. Vignette and screen gradient research.", {}});
    credits.push_back({"Modmee Character Editor", "Modmee and contributors. Character data and wardrobe research. KLVS and Z-ROX.", {}});
    credits.push_back({"Outfit & Body Manager", "Flock / relevant3131. Face geometry and landmark research.", {}});
    credits.push_back({"Character Creator", "Character Creator by pictoe. Character catalog and tone references.", {}});
    credits.push_back({"Rockstar Games", "Grand Theft Auto VI logos, illustration, map icons and HUD artwork. Peng Boy is an unofficial trainer.", {}});
    credits.push_back({"Xelu", "Keyboard and mouse prompts by Nicolae Berbece and Paul Paun. CC0.", {}});
    for (auto& [key, page] : pages) {
        for (auto& option : page.items) if (!option.id.empty() && !option.confirm) actions.emplace(option.id, &option);
    }
    registerControls();
}

void Menu::appearancePages(int who) {
    const std::string lead = names[who];
    auto& page = section("appearance", lead, lead, "Choose what to keep for " + lead + ". Save or load the whole look here.");
    for (const auto group : lookParts) {
        if (group == FacialHairLock && who != Jason) continue;
        const auto key = lead + "." + locks[group];
        auto& settings = section(lead, key, group == ToneLock ? "Skin tone" : locks[group], "Follow the current look or lock this feature. Changes here update the lock.");
        page.back().value = [this, who, group] {
            return game.profile.looks[who].hold[group] ? "Locked" : "";
        };
        settings.push_back({group == ClothingLock ? "Lock clothing" : group == FacialHairLock ? "Lock facial hair" : "Lock " + std::string(locks[group]),
            "Lock what you have now. Changes and loaded looks in Peng Boy replace the locked value. Turn off to follow the game.",
            [this, who, group](int) { game.toggleLock(who, group); }, [this, who, group] {
                const auto& look = game.profile.looks[who];
                if (group == HairLock && look.hold[group] && !look.parts[Hair].item && !look.parts[Dye].item) return "Learning";
                return look.hold[group] ? "On" : "Off";
            }, key + ".lock"});
        if (group == ClothingLock) {
            const auto library = key + ".found";
            auto& found = section(key, library, "Found accessories", "Wear one piece at a time. Leave your in-game Found slots as they are.");
            pages.at(library).searchChildren = true;
            for (const auto slot : {AccessorySlot::Headwear, AccessorySlot::Eyewear}) {
                const bool hats = slot == AccessorySlot::Headwear;
                const auto job = hats ? JobType::Headwear : JobType::Eyewear;
                const auto id = library + (hats ? ".head" : ".eyes");
                auto& choices = section(library, id, hats ? "Found headwear" : "Found eyewear",
                    hats ? "Try hats, caps and helmets. Ctrl+F searches names." : "Try glasses, shades and goggles. Ctrl+F searches names.");
                choices.push_back({hats ? "Take off headwear" : "Take off eyewear", "Leave the rest of the outfit in place.", [this, who, job](int) {
                    if (game.lead != who) return game.tell(std::format("Switch to {} first.", names[who]));
                    game.enqueue(job, 0);
                }, {}, id + ".off"});
                for (size_t i = 0; i < catalog::accessories.size(); ++i) {
                    const auto& item = catalog::accessories[i];
                    if (item.lead != who || item.slot != slot) continue;
                    choices.push_back({item.name, std::format("{}  /  {:08X}  /  {:08X}. Wear this piece. Save a look to keep it.", lead, item.item, item.pack),
                        [this, who, job, i](int) {
                            if (game.lead != who) return game.tell(std::format("Switch to {} first.", names[who]));
                            game.enqueue(job, i + 1);
                        }, [this, who, &item] {
                            const auto& outfit = game.appearance.live[who].clothing;
                            return std::ranges::any_of(outfit, [&](const WornGarment& worn) {
                                return worn.key.pack == item.pack && std::ranges::find(item.variants, worn.key.item) != item.variants.end();
                            }) ? "Wearing" : "";
                        }, std::format("{}.{:08x}.{:08x}", id, item.item, item.pack)});
                }
                const auto count = choices.size() - 1;
                found.back().value = [count] { return std::to_string(count); };
            }
        } else if (group == FaceLock) {
            auto& features = section(key, key + ".features", "Face features", "Keep your head and skin. Blend compatible facial features from one close-up model.");
            settings.push_back({"Feature strength", "How far to blend the selected face. Lower this if you notice a seam or expression changes.", [this, who](int step) {
                auto& look = game.profile.looks[who];
                look.strength = std::clamp(look.strength + (step < 0 ? -5 : 5), 5, 100);
                game.dirty = true;
                if (look.donor) game.applyLook(who, FaceLock);
            }, [this, who] { return std::to_string(game.profile.looks[who].strength) + "%"; }, {}, true});
            settings.push_back({"Use original head", "Remove a head item and return to the story head. Choose Face features again afterwards.", [this, who](int) {
                game.setPart(who, Head, leadHeads[who]);
            }, {}, key + ".original", false, 0, true});
            auto& faces = section(key, key + ".faces", "Head item", "Replace the head piece. This may change the skin or neck. Use Face features to keep your own head.");
            for (const auto& face : catalog::faces) {
                if (face.fit && face.fit != who + 1) continue;
                features.push_back({face.name, lead + "  /  Transfer shape only. Stand in free roam and wait for the close-up face to load.", [this, who, face](int) {
                    auto& look = game.profile.looks[who];
                    look.parts[Head] = {};
                    look.donor = face.model;
                    game.dirty = true;
                    game.applyLook(who, FaceLock);
                }, [this, who, face] { return game.profile.looks[who].donor == face.model ? "Selected" : ""; },
                std::format("{}.features.{:016x}", key, face.model)});
                faces.push_back({face.name, std::format("{}  /  Face piece. Check the neck and expressions before locking.", lead), [this, who, face](int) {
                    game.setPart(who, Head, face.item);
                }, [this, who, face] { return !game.profile.looks[who].donor && game.profile.looks[who].parts[Head].item == face.item ? "Selected" : ""; }, std::format("{}.donor.{:016x}", key, face.model)});
            }
        } else if (group == HairLock) {
            for (auto part : {Hair, Dye}) {
                const auto id = key + "." + slots[part];
                auto& choices = section(key, id, part == Hair ? "Choose hairstyle" : "Choose hair color", "Choose this part independently. Lock hair to keep your selected style and dye.");
                for (auto style : catalog::styles) {
                    if (style.dye != (part == Dye) || (style.fit && style.fit != who + 1)) continue;
                    auto label = std::string(style.name);
                    if (std::string_view(style.origin) == "Characters") label += std::format("  /  {:04X}", style.item & 0xffff);
                    choices.push_back({label, std::format("{}  /  {}  /  {:08X}", lead, style.origin, style.item), [this, who, part, style](int) {
                        game.setPart(who, part, style.item);
                    }, [this, who, part, style] { return game.profile.looks[who].parts[part].item == style.item ? "Selected" : ""; },
                    std::format("{}.item.{:08x}", id, style.item)});
                }
            }
        } else if (group == FacialHairLock) {
            for (const auto part : {Beard, BeardColor}) {
                const auto id = key + "." + barberSlots[part];
                const bool dye = part == BeardColor;
                auto& choices = section(key, id, dye ? "Facial hair color" : "Choose facial hair",
                    dye ? "Tint Jason's facial hair. His hair and eyebrows stay the same." :
                        "Choose a beard, mustache or stubble. A clean shave leaves your haircut and color alone.");
                choices.push_back({dye ? "Natural color" : "Clean shaven", dye ? "Remove the barber tint." : "Remove facial hair and stubble.",
                    [this, part](int) { game.selectFacialHair(part, 0); }, [this, part] {
                        const auto& selection = game.profile.looks[Jason].facialHair[part];
                        return selection && selection->pieces.empty() ? "Selected" : "";
                    }, id + ".clear"});
                for (const auto& item : catalog::barber) {
                    if (item.part != part) continue;
                    choices.push_back({item.name, dye ? "Apply this color to Jason's facial hair." : "Apply this barber style to Jason.",
                        [this, item](int) { game.selectFacialHair(item.part, item.kit); }, [this, item] {
                            const auto& selected = game.profile.looks[Jason].facialHair[item.part];
                            return selected && selected->kit == item.kit ? "Selected" : "";
                        }, std::format("{}.item.{:08x}", id, item.kit)});
                }
            }
        } else if (group == ToneLock) {
            settings.push_back({"Lighten / darken", "Positive lightens skin. Negative darkens it. Select for the natural shade. Leave hair dye unchanged.", [this, who](int step) {
                auto& look = game.profile.looks[who];
                const int shade = step ? std::clamp(look.shade + step * 5, -100, 100) : 0;
                if (!shade) return game.applyLook(who, ToneLock, true);
                look.shade = shade;
                game.dirty = true;
                game.applyLook(who, ToneLock);
            }, [this, who] { return std::format("{:+}%", game.profile.looks[who].shade); }, {}, true});
            auto& tones = section(key, key + ".tones", "Choose skin tone", "The color chips are approximate. Lighting and the chosen face affect the result.");
            int n = 0;
            for (auto tone : catalog::tones) {
                tones.push_back({std::format("Tone {:03d}", ++n), std::format("{}  /  Body tone {:08X}. Check the face in matching light.", lead, tone.item), [this, who, tone](int) {
                    game.setPart(who, ToneSlot, tone.item);
                }, [this, who, tone] { return game.profile.looks[who].parts[ToneSlot].item == tone.item ? "Selected" : ""; },
                std::format("{}.item.{:08x}", key, tone.item), false, tone.swatch});
            }
        } else if (group == BodyLock) {
            auto& shapes = section(key, key + ".shape", "Body controls", "Adjust any available control. Lock Body keeps every current slider. Adjustments update the lock.");
            const auto characterPage = key + ".characters";
            section(key, characterPage, "Character presets", "Copy body measurements and keep your clothes and Player size. Ctrl+F searches every group.");
            pages.at(characterPage).searchChildren = true;
            for (const auto& preset : catalog::presets) {
                std::string pageId, action, hint;
                if (const auto* body = std::get_if<CharacterBody>(&preset.source)) {
                    pageId = characterPage + "/" + body->group;
                    if (!pages.contains(pageId)) section(characterPage, pageId, body->group, "Choose a character or press Ctrl+F to search by name.");
                    action = std::format("{}.{:016x}", characterPage, body->model);
                    const auto count = std::ranges::count_if(body->values, [](auto value) { return value.has_value(); });
                    hint = std::format("{}  /  {}. Copy matching controls from {} measurements. Keep clothes and Player size.", lead, body->group, count);
                } else {
                    const auto change = std::get<BodyAdjustment>(preset.source);
                    const bool muscle = change.type == Muscle;
                    pageId = key + (muscle ? ".muscle" : ".fat");
                    if (!pages.contains(pageId)) section(key, pageId, muscle ? "Muscle presets" : "Body fat presets",
                        "Choose a starting point relative to the original body. Fine-tune it in Body controls.");
                    action = pageId + "." + std::to_string(change.amount);
                    hint = lead + (muscle ? "  /  Change muscle together. Keep fat and proportions." : "  /  Change body fat by region. Keep muscle and proportions.");
                }
                pages.at(pageId).items.push_back({preset.name, std::move(hint),
                    [this, who, &preset](int) { game.bodyPreset(who, preset); }, [this, who, &preset] {
                        const auto& base = game.appearance.original[who];
                        const auto& shape = game.profile.looks[who].shape;
                        bool matched = false;
                        for (size_t i = 0; i < catalog::controls.size(); ++i) {
                            const auto value = base.presetValue(preset, i);
                            if (!value) continue;
                            const auto it = shape.find(catalog::controls[i].more);
                            if (it == shape.end() || it->second != *value) return "";
                            matched = true;
                        }
                        if (!matched) return "";
                        return std::holds_alternative<CharacterBody>(preset.source) ? "Matches" : "Selected";
                    }, std::move(action)});
            }
            settings.push_back({"Player size", "Change height and width together. Select for natural size. Capped at 125% of a standard body.",
                [this, who](int step) {
                    auto& size = game.profile.looks[who].size;
                    const int limit = game.appearance.sizes[who].limit;
                    size = step ? std::clamp(std::min(size, limit) + step, 100, limit) : 100;
                    game.dirty = true;
                }, [this, who] {
                    const int size = game.profile.looks[who].size;
                    if (size == 100) return std::string("100%");
                    const auto& scale = game.appearance.sizes[who];
                    if (game.lead != who || !scale.entity) return std::format("{}% waiting", size);
                    return std::format("{}%", std::min(size, scale.limit));
                }, {}, true});
            for (auto control : catalog::controls) {
                shapes.push_back({control.name, std::format("{}  /  {}. Left and right adjust by 0.05. Select to reset to the original value.", lead, control.group), [this, who, control](int step) {
                    if (!step) {
                        const auto& base = game.appearance.original[who].shape;
                        if (!base.contains(control.more)) return game.tell("Wait for the original values to load.");
                        game.profile.looks[who].shape[control.more] = base.at(control.more);
                        game.dirty = true;
                        game.applyLook(who, BodyLock);
                    } else game.adjust(who, control, step * 50);
                }, [this, who, control] {
                    const auto& saved = game.profile.looks[who].shape;
                    const auto& live = game.appearance.live[who].shape;
                    if (saved.contains(control.more)) return std::format("{:+.2f}", saved.at(control.more) / 1000.);
                    if (live.contains(control.more)) return std::format("{:+.2f} live", live.at(control.more) / 1000.);
                    return std::string("Unavailable");
                }, {}, true});
            }
        }
        settings.push_back({"Status", "Current state of this feature. Choose a style again to retry it.", {}, [this, who, group] {
            const auto& note = game.appearance.feedback[who][group];
            return note.empty() ? std::string("Current") : note;
        }});
        settings.push_back({"Restore original", "Restore the first value seen this session. If locked, keep that original value.", [this, who, group](int) {
            game.applyLook(who, group, true);
        }, {}, key + ".restore"});
    }
    const auto library = lead + ".looks";
    auto& slotsPage = section(lead, library, "Saved looks", "Save everything in one slot. Load a complete outfit, the look alone or one feature.");
    pages.at(library).searchValues = true;
    page.back().value = [this, who] {
        const auto& entries = game.profile.savedLooks[who];
        return std::format("{} / {}", std::ranges::count_if(entries, [](const auto& entry) { return entry.has_value(); }), entries.size());
    };
    for (size_t i = 0; i < game.profile.savedLooks[who].size(); ++i) {
        const auto key = std::format("{}.{}", library, i + 1);
        auto& slot = section(library, key, std::format("Slot {}", i + 1), "Save " + lead + "'s appearance, load selected parts or manage the slot.");
        auto& saved = game.profile.savedLooks[who][i];
        slotsPage.back().value = [&saved] { return saved ? saved->name : std::string("Empty"); };
        slot.push_back({"Save to slot", "Save " + lead + "'s appearance, outfit and accessories. Lock settings stay independent.",
            [this, who, i](int) { game.saveLook(who, i); }, slotsPage.back().value, {}, false, 0, true});
        slot.push_back({"Load look + clothing", "Restore the entire appearance and outfit. Keep your current locks.",
            [this, who, i](int) { game.loadLook(who, i, completeLook); }, [&saved] {
                return saved && saved->look.clothing.empty() ? "Look only" : "";
            }, key + ".all"});
        slot.push_back({"Load look", "Restore every feature except clothing. Keep the current outfit and its lock.",
            [this, who, i](int) { game.loadLook(who, i, lookOnly); }, {}, key + ".look"});
        for (const auto group : lookParts) {
            if (group == FacialHairLock && who != Jason) continue;
            const std::string title = group == ToneLock ? "Skin tone" : locks[group];
            slot.push_back({title + " only", group == ClothingLock ? "Load clothing and accessories. Keep your current locks." :
                "Change only this feature. Its lock stays on if enabled.",
                [this, who, i, group](int) { game.loadLook(who, i, std::span(&group, 1)); }, {}, key + "." + locks[group]});
        }
        slot.push_back({"Rename slot", "Give this look a name. Use Ctrl+F in Saved looks to find it.", [this, &saved](int) {
            if (!saved) return game.tell("Save a look in this slot first.");
            nameDraft.clear();
            renaming = &saved->name;
        }});
        slot.push_back({"Delete slot", "Remove the saved look from this slot. Your current appearance stays the same.", [this, &saved](int) {
            if (!saved) return game.tell("This slot is already empty.");
            saved.reset();
            game.dirty = true;
            game.commit();
            game.tell(game.dirty ? "Could not save this change to disk." : "Saved look deleted.");
        }, {}, {}, false, 0, true});
    }
}

void Menu::inventoryPages() {
    for (bool remove : {false, true}) {
        auto& list = section("weapons", remove ? "disarm" : "give", remove ? "Remove a weapon" : "Give a weapon",
            remove ? "Choose one weapon to remove from this character. Confirm before removing it." : "Choose a weapon for the active character.");
        for (const auto& gun : catalog::weapons) {
            list.push_back({gun.name, std::format("{}  /  {}", gun.group, remove ? "Remove one copy and its attachments." : "Give to active character."),
                [this, gun, remove](int) { game.enqueue(remove ? JobType::RemoveWeapon : JobType::GiveWeapon, gun.key); },
                [this, gun] { return game.ready && WEAPON::HAS_PED_GOT_WEAPON(game.player, static_cast<Key>(gun.key), 0, FALSE) ? "Owned" : ""; },
                remove ? "" : std::format("give.{:08x}", gun.key), false, 0, remove});
        }
    }
    for (bool remove : {false, true}) {
        const std::string key = remove ? "take" : "supply";
        auto& list = section("weapons", key, remove ? "Remove an item" : "Give an item",
            "Ctrl+F searches every category. Make a manual save before changing story items or collectibles.");
        pages.at(key).searchChildren = true;
        list.push_back({"Body armor", remove ? "Remove armor protection and take off the vest. It stays in your wardrobe." : "Equip a vest if needed and refill the armor meter.",
            [this, remove](int) { game.enqueue(remove ? JobType::RemoveArmor : JobType::WearArmor, 0); },
            [this] {
                if (!game.ready) return std::string();
                const auto capacity = PED::VI_GET_PED_VITAL_MAX(game.player, 1);
                return capacity > 0 ? std::format("{:.0f} / {:.0f}", PED::VI_GET_PED_VITAL(game.player, 1), capacity) : std::string("Off");
            }, remove ? "" : "armor", false, 0, remove});
        for (const auto& item : catalog::items) {
            const auto page = key + "/" + item.group;
            const std::string_view group = item.group;
            const bool sensitive = group == "Story Items" || group == "Hidden & Unused" || group == "Contraband & Cash";
            if (!pages.contains(page)) section(key, page, item.group, sensitive ?
                "Changing these items may affect missions or progress. Make a manual save first." : "Choose an item or use Ctrl+F to search.");
            const auto hint = remove ? "Remove one whole stack. This can affect story progress." :
                sensitive ? "Give one. This may affect story progress. Save first." : "Give to active character. Carry limits apply.";
            pages.at(page).items.push_back({item.name, std::format("{}  /  {}", group, hint), [this, item, remove](int) {
                game.enqueue(remove ? JobType::RemoveItem : JobType::GiveItem, item.key);
            }, [this, item] {
                const int count = game.ready ? itemCount(game.player, static_cast<Key>(item.key)) : -1;
                return count < 0 ? std::string() : std::format("Have {}", count);
            }, remove || sensitive ? "" : std::format("supply.{:08x}", item.key), false, 0, remove || sensitive});
        }
    }
    pages.at("weapons").items.push_back({"Item quantity", "Enter a quantity for health items, food, drinks and supplies. Other items are given one at a time.", [this](int step) {
        auto& count = game.profile.itemQuantity;
        if (!step) number = NumberEntry{"Item quantity", count, Profile::maxQuantity, [this](int value) { game.profile.itemQuantity = value; }};
        else {
            count = std::clamp(count + step, 1, Profile::maxQuantity);
            game.dirty = true;
        }
    }, [this] { return std::to_string(game.profile.itemQuantity); }, {}, true});
}

void Menu::teleportPages() {
    auto& page = section("home", "travel", "Teleport", "Move on foot or take the vehicle you're driving. Avoid jumps during missions.", "hud/plane");
    page.push_back({"Teleport to waypoint", "Place a waypoint on land first. The game loads the ground at the pin.", [this](int) {
        game.teleport(Trip::Waypoint);
    }, {}, "travel.waypoint"});
    page.push_back({"Return to previous location", "Go back to the start of your last successful trip with this character.", [this](int) {
        game.teleport(Trip::Return);
    }, [this] { return game.previousPlace ? "Ready" : "Empty"; }, "travel.return"});
    auto& places = section("travel", "places", "Saved locations", "Both characters can use saved locations across sessions. Choose a blank slot to save your position.");
    pages.at("places").searchValues = true;
    for (size_t i = 0; i < game.profile.destinations.size(); ++i) {
        const auto key = std::format("location{}", i + 1);
        auto& slot = section("places", key, std::format("Slot {}", i + 1), "Travel here, save your position, rename this location or delete it.");
        places.back().value = [this, i] {
            const auto& dest = game.profile.destinations[i];
            return dest ? dest->name : std::string("--");
        };
        slot.push_back({"Teleport here", "Go to the saved coordinates and face the saved direction.", [this, i](int) {
            game.teleport(Trip::Saved, i);
        }, places.back().value, std::format("travel.slot.{}", i + 1)});
        slot.push_back({"Save location", "Save your current position and heading in this slot. This replaces any previous location here.", [this, i](int) {
            game.teleport(Trip::Save, i);
        }, {}, {}, false, 0, true});
        slot.push_back({"Rename location", "Enter a new name. The coordinates will stay the same.", [this, i](int) {
            if (!game.profile.destinations[i]) return game.tell("Save a location here first.");
            nameDraft.clear();
            renaming = &game.profile.destinations[i]->name;
        }});
        slot.push_back({"Delete location", "Clear this location from your profile. This affects both characters.", [this, i](int) {
            auto& entry = game.profile.destinations[i];
            if (!entry) return game.tell("This slot is already empty.");
            entry.reset();
            game.dirty = true;
            game.commit();
            game.tell(game.dirty ? "Could not save this change to disk." : "Location deleted.");
        }, {}, {}, false, 0, true});
        slot.push_back({"Coordinates", "Saved world position in meters along the X, Y and Z axes.", {}, [this, i] {
            const auto& dest = game.profile.destinations[i];
            return dest ? std::format("{:.1f}, {:.1f}, {:.1f}", dest->x, dest->y, dest->z) : std::string("Empty");
        }});
    }
    page.push_back({"Distance", "Enter a number of meters or use the arrows. Long horizontal jumps look for ground at the destination.", [this](int step) {
        auto& meters = game.profile.moveMeters;
        if (!step) number = NumberEntry{"Distance in meters", meters, Profile::maxMeters, [this](int value) { game.profile.moveMeters = value; }};
        else {
            meters = std::clamp(meters + step, 1, Profile::maxMeters);
            game.dirty = true;
        }
    }, [this] { return std::format("{} m", game.profile.moveMeters); }, {}, true});
    for (auto [trip, label, id] : {
        std::tuple{Trip::Forward, "Forward", "forward"}, {Trip::Backward, "Backward", "backward"},
        {Trip::Left, "Left", "left"}, {Trip::Right, "Right", "right"},
        {Trip::North, "North", "north"}, {Trip::East, "East", "east"}, {Trip::South, "South", "south"}, {Trip::West, "West", "west"},
        {Trip::Up, "Up", "up"}, {Trip::Down, "Down", "down"}
    }) {
        const auto help = trip == Trip::Up || trip == Trip::Down ? "Move vertically. Check for obstacles and falls before jumping." :
            trip >= Trip::North ? "Move in this compass direction." : "Relative to where your character or vehicle faces.";
        page.push_back({label, help, [this, trip](int) { game.teleport(trip); },
            [this] { return std::format("{} m", game.profile.moveMeters); }, std::string("travel.") + id});
    }
}

void Menu::shortcutPage() {
    auto& browse = pages["assign"];
    if (browse.items.empty()) {
        for (auto& [path, target] : pages) {
            if (path == "keys" || path == "assign") continue;
            for (auto& row : target.items) {
                if (!actions.contains(row.id)) continue;
                const auto sep = path.find('.');
                const auto lead = sep == std::string::npos ? std::string() : path.substr(0, sep) + " / ";
                const auto title = lead + target.title + " / " + row.title;
                browse.items.push_back({title, row.help, {}, [this, id = row.id] { return shortcut(id); }, row.id});
            }
        }
    }
    auto& page = pages.at("keys");
    page.items.clear();
    for (auto entry : fixedKeys) {
        page.items.push_back({entry.label, entry.help, {}, [entry] { return std::format("F{}", entry.key - VK_F1 + 1); }});
    }
    page.items.push_back({"ViceHook console", "The backtick key below Esc opens the console. ViceHook handles it directly.", {}, [] { return "`"; }});
    for (const auto& item : browse.items) {
        if (!shortcut(item.id).empty()) page.items.push_back(item);
    }
    section("keys", "assign", "Assign a shortcut", "Browse actions and choose one to assign a key. Ctrl+F filters this list.");
}
}
