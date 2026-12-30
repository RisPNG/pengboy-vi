#pragma once

#include "catalog.hpp"
#include <array>
#include <filesystem>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace victory {

enum Effect { Normal, Fire, Blast, Water, Firework, Airstrike, DeletePeople, Cannon, Effects };
inline constexpr const char* bulletModes[] = {"Normal", "Fire", "Explosion", "Water", "Firework", "Airstrike", "Delete people", "Vehicle cannon"};
enum ClockMode { Story, Fixed, Local };
enum WantedLock { WantedOff, Soft, Hard };
struct Temper { const char* name; int grade; float score; };
inline constexpr Temper tempers[] = {
    {"Professional", 7, 4.f}, {"Hardened", 5, -26.f}, {"Violent", 4, -56.f}, {"Psycho", 2, -86.f}
};
enum Account { Pocket, Stash, Checking, Savings, Accounts };
inline constexpr std::array moneyAccounts{Pocket, Checking};
inline constexpr const char* accounts[] = {"Wallet", "Stash", "BuckMe", "Family Savings"};
enum Lock { FaceLock, ToneLock, HairLock, FacialHairLock, BodyLock, ClothingLock, Locks };
inline constexpr std::array lookParts{FaceLock, ToneLock, HairLock, FacialHairLock, BodyLock, ClothingLock};
inline constexpr const char* locks[] = {"Face", "Tone", "Hair", "Facial hair", "Body", "Clothing"};
inline constexpr std::span completeLook{lookParts};
inline constexpr auto lookOnly = completeLook.first<ClothingLock>();
enum LocationMode { OriginalBanners, OnEntry, Always, LocationModes };
enum ParachuteMode { StoryParachute, KeepParachute, NoParachute, SoftNoParachute, ParachuteModes };

struct Piece {
    Key item = 0, pack = 0, fit = 0;
    bool operator==(const Piece&) const = default;
};
static_assert(sizeof(Piece) == 12);

struct BarberSelection {
    Key kit = 0;
    std::vector<Piece> pieces;
    bool operator==(const BarberSelection&) const = default;
};

using FacialHair = std::array<std::optional<BarberSelection>, BarberParts>;

struct WornGarment {
    Key category;
    Piece key;
    bool operator==(const WornGarment&) const = default;
};

struct Look {
    Model donor = 0;
    static constexpr int maxSize = 133;
    int strength = 100, shade = 0, size = 100;
    bool undyed = false;
    std::array<Piece, Parts> parts{};
    FacialHair facialHair{};
    std::map<Key, int> shape;
    std::vector<WornGarment> clothing;
    bool operator==(const Look&) const = default;
};

struct Appearance : Look {
    std::array<bool, Locks> hold{};
    bool operator==(const Appearance&) const = default;
};

struct SavedLook {
    std::string name;
    Look look;
    bool operator==(const SavedLook&) const = default;
};

struct Balance {
    static constexpr int maximum = 999999999;
    int64_t target = -1;
    bool hold = false, restore = false;
    bool operator==(const Balance&) const = default;
};

struct Toggles {
    bool health = false, invincible = false, stamina = false, focus = false, ammo = false, air = false;
    bool noVignette = false, firstPerson = false;
    bool fedAndRested = false, preventSkillDecay = false;
    bool fuel = false, autoNitrous = false, nitrous = false, speedometer = false;
    bool operator==(const Toggles&) const = default;
};

struct MenuPosition {
    static constexpr int scale = 100000;
    int x = 3500, y = 8100;
    bool operator==(const MenuPosition&) const = default;
};

struct Place {
    float x = 0, y = 0, z = 0, heading = 0;
    std::string name;
    bool operator==(const Place&) const = default;
};

struct Profile : Toggles {
    MenuPosition menu;
    int speedUnit = 0, speedCorner = 3;
    int locationBanner = OriginalBanners, locationName = OriginalBanners;
    int parachute = StoryParachute;
    static constexpr int maxMeters = 10000, maxQuantity = 24, maxMultiplier = 10;
    int moveMeters = 10, itemQuantity = 1;
    std::array<std::optional<Place>, 12> destinations{};
    bool bothLeads = true;
    int wanted = 0, wantedLock = WantedOff;
    bool relationship = false;
    std::array<bool, Leads> professional{};
    std::array<int, Leads> temper{};
    int points = 100;
    std::array<Appearance, Leads> looks{};
    std::array<std::array<std::optional<SavedLook>, 12>, Leads> savedLooks{};
    std::array<Balance, Leads> cash{};
    std::array<Balance, Accounts - 1> shared{};
    bool noMoneyLimit = false;
    int effect = Normal, delay = 250, distance = 6, bulletMultiplier = 1;
    Model vehicle = 0;
    int clock = Story, minute = 720;
    Key weather = 0;
    std::map<uint32_t, std::string> bindings;

    bool operator==(const Profile&) const = default;
    static Profile read(const std::filesystem::path& file);
    bool write(const std::filesystem::path& file) const;
};

struct Switch {
    const char* id;
    const char* label;
    const char* help;
    bool Toggles::*enabled;
    enum Target { Player, Vehicle, Renderer } target = Player;
};

inline constexpr Switch switches[] = {
    {"health", "Full health", "Restores lost health each frame. Lethal damage can still kill you.", &Toggles::health},
    {"stamina", "Infinite stamina", "Prevent stamina drain and refill each character to their current maximum, including during workouts.", &Toggles::stamina},
    {"focus", "Infinite focus", "Recharges focus when the story makes it available.", &Toggles::focus},
    {"ammo", "Infinite reserve ammo", "Refills spare rounds and carried throwables. Reload your weapons as usual.", &Toggles::ammo},
    {"air", "Never drown", "Keep selected characters breathing underwater. Release this to resume normal swimming.", &Toggles::air},
    {"noVignette", "Remove vignette", "Hide dark edges, including when aiming or moving fast. Off restores your F10 picture settings.", &Toggles::noVignette, Switch::Renderer},
    {"invincible", "Invincible", "Block damage to selected characters. Full health refills health separately.", &Toggles::invincible},
    {"fedAndRested", "Stay fed and rested", "Keep sleep and nutrition satisfied without eating, changing calories or skipping time.", &Toggles::fedAndRested},
    {"preventSkillDecay", "Prevent skill decay", "Keep Strength and Cardio workout windows open. Workouts and manual skill edits still count.", &Toggles::preventSkillDecay},
    {"firstPerson", "First person", "Switch to first person on foot. Turn off to restore the normal camera. Pauses in vehicles and scripted scenes.", &Toggles::firstPerson},
    {"fuel", "Infinite fuel", "Tops up the vehicle you are in. Other vehicles keep their fuel.", &Toggles::fuel, Switch::Vehicle},
    {"autoNitrous", "Auto-fit nitrous", "Fit a temporary kit in each vehicle you enter. Keep existing boost parts. Accelerate and press L3 or the horn key.", &Toggles::autoNitrous, Switch::Vehicle},
    {"nitrous", "Infinite nitrous", "Keep nitrous full. Without Auto-fit, cars with no kit get temporary capacity while you drive.", &Toggles::nitrous, Switch::Vehicle},
    {"speedometer", "Speedometer", "Show your speed while driving. Choose units and location below.", &Toggles::speedometer, Switch::Vehicle}
};
}
