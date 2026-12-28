#pragma once

#include "profile.hpp"
#include "face.hpp"
#include <natives.h>
#include <deque>
#include <unordered_set>
#include <vector>

namespace victory {

enum class JobType { Spawn, GiveWeapon, RemoveWeapon, GiveItem, RemoveItem, WearArmor, RemoveArmor, TakeOffOutfit, Money };
enum class Trip { Waypoint, Return, Save, Saved, Forward, Backward, Left, Right, North, East, South, West, Up, Down };
enum class Service { Repair, Clean, Unlock, Security, Unflip, Context };
enum class WardrobeAction { Clothes, Salon, All, RemoveUnworn };

struct VehicleAction {
    Vehicle car{};
    Service service = Service::Context;
    Model model = 0;
    unsigned issues = 0;
    bool operator==(const VehicleAction&) const = default;
};

struct VehicleScan {
    std::array<Vehicle, 768> pool{};
    int remaining = 0;
    Vector3 origin{}, forward{};
    float closest = 0.f, alignment = 0.f;
    std::vector<Vehicle> nearby, pending;
    VehicleAction best;
};

enum class SecurityScope { Entry, Driver, Full };

struct SecurityState {
    enum Issue : unsigned { Doors = 1, Ignition = 2, Stolen = 4, Alarm = 8, Tracker = 16 };
    unsigned issues = 0;
    bool complete = true;
};

struct VehicleSystems {
    using Resolve = uintptr_t(__fastcall*)(const Vehicle*);
    using Component = uintptr_t(__fastcall*)(uint32_t);
    Resolve resolve = nullptr;
    Component drive = nullptr, alarm = nullptr;

    void locate();
    std::vector<Vehicle> personal;
    bool personalCar(Vehicle car);
    SecurityState inspect(Vehicle car, Ped player, SecurityScope scope = SecurityScope::Full) const;
};

struct SecurityCheck {
    Vehicle car;
    Model model;
    uint64_t next, entryUntil;
    bool report, entering = false;
    int pass = 0;
};

struct Nitrous {
    Vehicle car{};
    Model model = 0;
    bool automatic = false, installed = false, overridden = false;
    uint64_t checkAt = 0;

    void maintain(Vehicle current, const Toggles& settings, uint64_t now);
    void release();
};

struct CameraRecovery {
    uint64_t checkAt = 0, releaseAt = 0;
    bool thirdPerson = false;
};

enum class PoliceAction { Observe, Set, Lock, Clear };

struct PoliceHeat {
    using Resolve = uintptr_t(__fastcall*)(const Ped*);
    using Component = uintptr_t(__fastcall*)(uint32_t);
    using Dismiss = void(__fastcall*)(uintptr_t, uintptr_t, uint32_t, uintptr_t);
    Resolve resolve = nullptr;
    Component component = nullptr;
    Dismiss dismiss = nullptr;
    void locate();
    std::optional<bool> partnerRecords(Ped player, Ped partner, bool clear) const;
};

struct PoliceStatus {
    bool pursuit = false, records = false;
    uint64_t checkAt = 0, finishAt = 0, releaseAt = 0;
    int level = 0, limit = 0, cap = -1, chase = -1;
    bool suppressed = false;
};

struct TripState {
    Entity mover{};
    Model model = 0;
    Place origin, target;
    uint64_t started = 0, next = 0, groundSince = 0;
    bool surface = false;
    float landedZ = 0.f;
};

struct CannonRound {
    Model model = 0;
    Vehicle car;
    Vector3 low{}, high{};
};

struct CannonShot {
    Ped shooter;
    int count = 0, started = 0, finished = 0;
    bool fired = false, canceled = false;
    Vector3 origin{}, target{};
    std::array<CannonRound, Profile::maxMultiplier> rounds{};

    void loadVehicle();
    void cancel();
};

struct Job {
    JobType type;
    Ped actor;
    Model key;
    int lead;
    int quantity = 1;
};

struct Observation {
    Ped actor;
    std::array<Piece, Parts> parts{};
    std::array<std::vector<Key>, Parts> worn{};
    std::vector<WornGarment> clothing;
    bool clothingReady = false;
    std::map<Key, int> shape;
    std::vector<Key> unpaired;
    std::optional<int> presetValue(BodyPreset preset, const Control& control) const;
};

struct PendingLook {
    Ped actor;
    int lead;
    std::array<uint64_t, Parts> retry{};
    std::array<int, Parts> misses{};
    std::array<Key, Parts> attempted{};
    uint64_t seen = 0;
    uint64_t bodyAt = 0, faceAt = 0, skinAt = 0;
    uint64_t skinSince = 0;
    int shade = 0, builds = 0;
    Piece hairstyle{}, color{};
    uint64_t steadyAt = 0, clothingAt = 0;
    int clothingTries = 0;
    Key clothingAttempt = 0;
};

struct Donor {
    uint64_t lastUse = 0, requested = 0, next = 0;
    bool loaded = false;
};

struct CharacterModel {
    uintptr_t entity = 0, draw = 0, appearance = 0;
    static CharacterModel current(Ped ped);
    bool operator==(const CharacterModel&) const = default;
};

struct PlayerSize {
    uintptr_t entity = 0;
    float original = 0.f;
    int limit = Appearance::maxSize;
    bool apply(const CharacterModel& model, int percent);
};

struct AppearanceState {
    std::array<PlayerSize, Leads> sizes{};
    std::map<Model, Donor> donors;
    std::array<FaceState, Leads> faces{};
    std::array<Observation, Leads> live{};
    std::array<Observation, Leads> original{};
    std::array<std::array<std::string, Locks>, Leads> feedback{};
    std::array<std::array<bool, Locks>, Leads> requested{};
    std::array<std::array<bool, Locks>, Leads> restoring{};
    std::vector<PendingLook> actors;
    uint64_t nextScan = 0;
    uint64_t nextPiece = 0;
    uint64_t nextObserve = 0;
    size_t cursor = 0;
};

using Guid = std::array<Key, 4>;

struct OwnedGarment {
    Guid guid;
    Key item;
    bool attempted = false;
};

struct WardrobeRun {
    bool running = false;
    WardrobeAction action{};
    int lead = -1;
    Ped actor;
    std::vector<Key> items;
    std::vector<OwnedGarment> removals;
    std::unordered_set<Key> protectedItems;
    alignas(16) Guid parent{};
    uint32_t before = 0;
    size_t cursor = 0, changed = 0, failed = 0, submitted = 0;
    int retries = 0;
    uint64_t next = 0;
    std::string result;

    bool protectOutfit();
};

struct PlayerEffects {
    Ped actor;
    bool shield = false, air = false, firing = false;
    uint64_t nextMeter = 0, nextAmmo = 0, nextShot = 0;
    Key weapon = 0;
    int rounds = -1;
};

struct MoneyLimits {
    uintptr_t catalog = 0, table = 0;
    uint64_t next = 0;
    unsigned changed = 0;
    bool wallet = false, checking = false;

    void sync(bool enable, uint64_t now);
};

struct AccountState {
    int64_t balance = -1, expected = -1;
    int64_t unconfirmed = -1;
    bool queued = false, requested = false;
    uint64_t deadline = 0, retryAt = 0, waitUntil = 0;
    std::string status;
};

enum class BankResult { Submitted, NotReady, Declined, Unsupported, Fault };

struct Runtime {
    Profile profile;
    std::filesystem::path path;
    bool supported = false, dirty = false;
    uint64_t now = 0, nextSave = 0;
    uint64_t nextStats = 0, nextFuel = 0;
    uint64_t nextTime = 0, nextWeather = 0, nextMoney = 0, gradeAt = 0;
    uint64_t readyAt = 0;
    Ped player;
    int lead = -1;
    bool ready = false, saving = false;
    bool blocked = false, watchLooks = false;
    bool roaming = false, playing = false, storyIdle = false;
    uint64_t nextFlow = 0;
    std::array<PlayerEffects, Leads> players{};
    Ped partner;
    PoliceStatus police;
    PoliceHeat heat;
    CameraRecovery camera;
    std::optional<TripState> travel;
    std::optional<Place> previousPlace;
    uint64_t inventoryRevision = 0;
    bool inventoryBusy = false;
    bool vignetteRemoved = false;
    std::deque<Job> jobs;
    std::array<CannonShot, Leads> cannons;
    std::vector<Vehicle> launchedVehicles;
    std::string notice;
    uint64_t noticeUntil = 0;
    int reveal = -1;
    MoneyLimits moneyLimits;
    std::array<AccountState, Accounts> funds{};
    std::array<bool, Leads> walletRestored{};
    bool checkingRestored = false, loadingSave = false, bankFault = false;
    uint32_t storyTime = 0;
    int livePoints = -1;
    int intendedGrade = -1;
    std::array<int, Leads> grade{};
    VehicleScan vehicles;
    VehicleSystems systems;
    std::vector<SecurityCheck> security;
    Nitrous boost;
    uint64_t nextBoost = 0;
    AppearanceState appearance;
    WardrobeRun closet;
    bool bondPaused = false;

    void tell(std::string message);
    void commit();
    void resetEffects();
    void cancelActions();
    void tick(uint64_t milliseconds);
    void runJob();
    void meters(PlayerEffects& effects);
    void releaseAssists(bool all = false);
    void reputation();
    void setRelationship(bool level);
    void world();
    void applyTime(int minute);
    void chooseWeather(Key id);
    void funBullet(PlayerEffects& effects, CannonShot& shot);
    bool canRecoverCamera() const;
    void recoverCamera();
    void releaseWanted();
    bool storyAllowsAssists();
    void updatePolice(PoliceAction action, int step = 0);
    void teleport(Trip kind, size_t slot = 0);
    void updateTravel(bool cancel);
    void changeInventory(const Job& job);
    void scanVehicles(Service request, int budget, VehicleAction shown = {});
    void vehicleService(Service request, VehicleAction shown = {});
    void maintainVehicle();
    void spawn(const Job& job);
    void launchVehicles(CannonShot& shot);
    void economy();
    void requestMoney(int account);
    void pay(const Job& job);
    void startWardrobe(WardrobeAction action);
    void advanceWardrobe();
    void scanActors();
    void updateDonors(bool unload = false);
    void maintainFace(Ped ped, int who, bool primary, bool apply);
    void restoreFeatures(int who, bool unload = false);
    void restoreTone(int who);
    void maintainLook();
    void capture(int who, Lock group);
    void takeOffOutfit();
    void saveLook(int who, bool dressed = false);
    void loadLook(int who, bool dressed = false);
    void bodyPreset(int who, BodyPreset preset);
    void applyLook(int who, Lock group, bool restore = false);
    void setPart(int who, Part part, Key id);
    void adjust(int who, const Control& control, int step);
    void enqueue(JobType type, Model key);
};

int addInventoryItems(Ped who, const Key* items, int count);
BankResult changeChecking(int64_t amount);
uint64_t modelKey(Entity ped);
int leadFor(Ped ped);
}
