#pragma once

#include "profile.hpp"
#include "face.hpp"
#include <natives.h>
#include <deque>
#include <unordered_set>
#include <vector>

namespace victory {

inline constexpr uint32_t gameVersion = 1794606036;
struct GameCode { uint32_t rva; std::array<uint8_t, 12> bytes; };
inline constexpr GameCode enterGameLock{0x00004b40, {0x41, 0x57, 0x41, 0x56, 0x56, 0x57, 0x55, 0x53, 0x48, 0x83, 0xec, 0x28}};
inline constexpr GameCode leaveGameLock{0x04d9dab0, {0x48, 0x8b, 0x01, 0xff, 0x49, 0x10, 0x75, 0x2a, 0x49, 0xb8, 0x00, 0x00}};
uintptr_t gameImage(std::span<const GameCode> required, std::span<const GameCode> extra = {});

enum class LocationPart { Banner, Name, Both };

struct District {
    Key key = 0, area = 0;
    int nameTime = 0;
    uint64_t name = 0, subtitle = 0;
    bool discovered = false, showing = false, occupied = false;
};

struct LocationHud {
    uintptr_t base = 0;
    uint32_t message = 0;
    Key previousDistrict = 0, previousArea = 0;
    uint64_t next = 0, nextBanner = 0;
    bool unavailable = false;

    bool poll(District& here, int bannerMode);
    bool show(const District& here, int bannerMode, int nameDuration);
    void reset(LocationPart part = LocationPart::Both);
};

enum class JobType { Spawn, GiveWeapon, RemoveWeapon, GiveItem, RemoveItem, WearArmor, RemoveArmor, TakeOffOutfit, Headwear, Eyewear, Money };
inline constexpr Key parachuteItem = 0x02874ce7;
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

struct ModShop {
    struct Part {
        Key key;
        uint8_t flags;
    };
    struct Reward {
        Key award;
        Key repeatablePart = 0;
    };
    static constexpr Reward rewards[] = {
        {0x18690fd7}, {0x1ade1bf3}, {0x22d29813}, {0x35feea20},
        {0x438d5327}, {0x48769e91}, {0x5412d75d}, {0x54e455fe},
        {0x57bb9063}, {0x57fa2a1b}, {0x5efbf00f}, {0x636d7d73},
        {0x70283a22}, {0x778d962f}, {0x77a297a9}, {0x8369e845},
        {0x95a01417}, {0x99b30669}, {0x9d17f9d3}, {0xbfd72090},
        {0xcc913ab8}, {0xd3ebee69}, {0xe36802a4}, {0xeedc329d},
        {0xf6e86521}, {0xf81ca14b}, {0xfbbf184a},
        {0x08ce5008, 0x27f47ba7}, {0x19bb1884, 0xb7d2ed87}, {0x1cecde3a, 0x05d2715a}, {0x258a4c7e, 0xe292c5e3}, {0x366746c3, 0x8bd29649},
        {0x3be95131, 0xadbd45ed}, {0x3d95ee11, 0x36f4b1b2}, {0x452a52ea, 0xca6b1a16}, {0x4f863b37, 0xf8a90741},
        {0x6e4c4649, 0xf043d880}, {0x778ae5ef, 0x01588dbd}, {0x8709bb8e, 0x2e5cbb26}, {0x8bdc5da7, 0xd8b03e72},
        {0x8d9d0bbb, 0x88dc07a7}, {0xa1963c5a, 0x645305ce}, {0xadfdd260, 0x17d02126}, {0xbc5fdc24, 0x5c4b4037},
        {0xbecf1f61, 0x08c254e5}, {0xc9aa26bb, 0xf9da6b9d}, {0xd677ea92, 0x48c11098}, {0xf883ae88, 0x72b922bc}
    };
    static constexpr uint8_t forSale = 2 | 4 | 8;
    bool running = false;
    size_t cursor = 0, unlocked = 0, owned = 0;
    uint64_t next = 0, deadline = 0, pausedAt = 0;
    std::string result;

    uintptr_t base = 0, table = 0;
    std::vector<Part> locked;
    size_t checked = 0, pending = 0;

    bool inspect();
    bool openStock() const;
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

struct CameraState {
    uint64_t checkAt = 0, releaseAt = 0;
    bool thirdPerson = false, firstPerson = false;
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
    bool pursuit = false, reports = false, records = false;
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
    FacialHair facialHair{};
    std::vector<WornGarment> clothing;
    bool clothingReady = false;
    std::map<Key, int> shape;
    std::vector<Key> unpaired;
    bool copyFeature(Look& look, int who, Lock group) const;
    std::optional<int> presetValue(const BodyPreset& preset, size_t index) const;
};

struct PieceUpdate {
    uint64_t next = 0;
    int tries = 0;
    Key item = 0;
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
    uint64_t steadyAt = 0;
    PieceUpdate outfit{}, barber{};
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
    std::vector<PendingLook> actors;
    uint64_t nextScan = 0;
    uint64_t nextPiece = 0;
    uint64_t nextObserve = 0;
    size_t cursor = 0;
    enum Source { Live, Selection, Original };
    bool readFeature(Look& target, int who, Lock group, Source source = Live) const;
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
    bool shield = false, air = false, staminaFlag = false, infiniteAmmo = false, firing = false;
    float depletion = 0.f;
    uint64_t nextMeter = 0, nextAmmo = 0, nextShot = 0;
    Key weapon = 0;
    int rounds = -1;
    float shotAge = 0.f;
};

struct Training {
    enum Skill { Strength, Cardio, Focus, All };
    static constexpr int regularMax = 4;
    static constexpr const char* labels[] = {"Strength", "Cardio", "Focus"};
    struct Binding {
        uintptr_t map = 0;
        uint32_t slot = 0;
    } source, candidate;
    int who = -1;
    std::array<int, All> level{}, target{};
    uintptr_t image = 0, base = 0, size = 0, cursor = 0, found = 0;
    bool ambiguous = false;
    uint64_t next = 0;

    void refresh(int character, uint64_t now, const Toggles& assists = {});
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
enum class StoryPhase { Unknown, FreeRoam, Mission };

struct Renderer {
    using VertexRefresh = bool (WINAPI*)(uint64_t, uint64_t);
    bool native = false;
    VertexRefresh refreshVertices = nullptr;
    void (WINAPI *suppressVignette)(bool) = nullptr;

    static Renderer detect();
};

struct Runtime {
    Profile profile;
    std::filesystem::path path;
    bool supported = false, dirty = false;
    uint64_t now = 0, nextSave = 0;
    uint64_t nextStats = 0, nextFuel = 0, nextParachute = 0;
    ParachuteMode lastParachute = StoryParachute;
    uint64_t nextTime = 0, nextWeather = 0, nextMoney = 0, gradeAt = 0;
    uint64_t readyAt = 0;
    Ped player;
    int lead = -1;
    bool ready = false, saving = false;
    bool blocked = false, watchLooks = false;
    bool roaming = false, playing = false;
    StoryPhase phase = StoryPhase::Unknown;
    uint64_t nextFlow = 0;
    std::array<PlayerEffects, Leads> players{};
    Ped partner;
    PoliceStatus police;
    PoliceHeat heat;
    CameraState camera;
    std::optional<TripState> travel;
    std::optional<Place> previousPlace;
    uint64_t inventoryRevision = 0;
    bool inventoryBusy = false;
    Renderer renderer;
    bool vignetteRemovedAtLaunch = false;
    std::deque<Job> jobs;
    std::array<CannonShot, Leads> cannons;
    std::vector<Vehicle> launchedVehicles;
    std::string notice;
    uint64_t noticeUntil = 0;
    int reveal = -1;
    LocationHud location;
    std::array<Training, Leads> training;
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
    ModShop modShop;
    bool bondPaused = false;

    void tell(std::string message);
    void commit();
    void resetEffects();
    void cancelActions();
    void tick(uint64_t milliseconds);
    void runJob();
    void meters(PlayerEffects& effects);
    void updateWeapons(PlayerEffects& effects, CannonShot& shot, bool shooting);
    void releaseAssists(bool all = false);
    void reputation();
    void setSkill(int who, Training::Skill skill, int step = 0);
    void setRelationship(bool level);
    void world();
    void applyTime(int minute);
    void chooseWeather(Key id);
    void funBullet(PlayerEffects& effects, CannonShot& shot);
    bool canRecoverCamera() const;
    void recoverCamera();
    void releaseWanted();
    StoryPhase storyPhase();
    ParachuteMode parachutePolicy();
    void updatePolice(PoliceAction action, int step = 0);
    void teleport(Trip kind, size_t slot = 0);
    void updateTravel(bool cancel);
    void changeInventory(const Job& job, ParachuteMode policy);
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
    void advanceModShop();
    void scanActors();
    void updateDonors(bool unload = false);
    bool donorReady(Model model);
    void maintainFace(Ped ped, int who, bool primary, bool apply);
    void restoreFeatures(int who, bool unload = false);
    void restoreTone(int who);
    void maintainLook();
    void toggleLock(int who, Lock group);
    void takeOffOutfit();
    void changeAccessory(const Job& job);
    void saveLook(int who, size_t slot);
    void loadLook(int who, size_t slot, std::span<const Lock> features);
    void selectFacialHair(BarberPart part, Key kit);
    void bodyPreset(int who, const BodyPreset& preset);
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
