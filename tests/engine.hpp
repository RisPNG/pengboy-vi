#pragma once
#include "profile.hpp"
#include <main.h>

struct Actor {
    uint64_t model = 0;
    VhWornKey worn[32]{};
    int count = 0;
    VhBodyControl shape[128]{};
    int controls = 0;
    float stamina = 25.f, staminaCap = 120.f, depletion = 1.f;
    bool infiniteStamina = false;
    int ranks[32]{};
};

struct TestVehicle {
    bool present = false, personalLock = false, running = true, personal = false;
    int population = 4;
    bool airborne = false, wet = false, wrecked = false;
    bool alarm = false, stolen = false, wanted = false, influence = true;
    bool readable = true, partsKnown = true, reject = false;
    int lock = 1, doors[6]{}, starts = 0, grounded = 0, alarmTime = 0, unlocks = 0;
    uint64_t model = 0x1357, generation = 0;
    uint32_t entityId = 0, ignition = 0, alarmFlags = 0, tracker = 0, trim = 0;
    uint32_t boost = 0;
    bool acceptsKit = true, activeKit = true;
    int fits = 0, removals = 0, refills = 0, overrides = 0;
    float capacity = 0.f, charge = 0.f;
    float upright = 1.f, speed = 0.f;
    Vector3 position{}, rotation{}, velocity{};
    bool collisions = true;
};

struct TestItem {
    uint32_t id = 0, key = 0, parent = 0;
    bool worn = false;
    int quantity = 1;
    uint32_t slot = 0;
};

struct TestEvidence {
    int witness = 0;
    bool reports = false, recognition = false, crime[2]{}, robbery = false, camera = false;
    bool witnessMemory = false, otherFaction = false;
};

struct Scene {
    uint32_t district = 0, area = 0, lastBanner = 0;
    uint32_t districtMessage = 0, lastCleared = 0;
    bool pinned = false, otherBanner = false, bannerAllowed = true;
    int areaTime = 0, logos = 0, nameRefreshes = 0, districtReads = 0;
    bool discovered = true, hudAvailable = true;
    uint32_t awards[64]{}, refusedAward = 0, pendingAward = 0;
    int awardCount = 0, awardCalls = 0;
    uint8_t livery = 0x21, wheels = 0x0c;
    int shopChecks = 0, shopChanges = 0;
    bool shopReady = true, keepWheelsLocked = false;
    uint32_t version = 1794606036;
    void* gameBase = nullptr;
    uintptr_t storyBase = 0, storySize = 0;
    int ranks[2][32]{}, skillStats[2][3]{}, skillWrites = 0;
    uintptr_t memory = 0;
    uintptr_t cashSite = 0;
    const int64_t* walletLimit = nullptr;
    size_t length = 0;
    uintptr_t denied = 0;
    bool writable = false;
    int writes = 0;
    bool camera = true, switching = false, entering = false;
    bool blending = false, camBlocked = false, camSupported = true;
    bool vignetteHidden = false;
    int scriptedCam = -1, camScans = 0, deactivated = 0, renderRequests = 0, focusCleared = 0;
    int view = 0, viewRequests = 0, viewReleases = 0, firstPersonRequests = 0;
    uint32_t ownerMask = 0;
    VhMouse mouse{sizeof(VhMouse), .5f, .5f, TRUE};
    bool focused = true, artwork = false;
    int mouseReads = 0, textures = 0, pictures = 0, freed = 0;
    char paths[96][64]{};
    int image[120]{};
    float imageX[120]{}, imageY[120]{};
    float imageWidth[120]{}, imageHeight[120]{};
    struct { float left = 1.f, top = 1.f, right = 0.f, bottom = 0.f; } backdrop;
    float captionX[80]{};
    bool withheld[256]{};
    int blockedKey = 0, padClaims = 0, releases = 0;
    bool claimed[256]{};
    TestVehicle vehicles[10 + victory::Profile::maxMultiplier]{};
    Vector3 position{}, forward{1, 0, 0}, pin{};
    float heading = 0.f, floor = 0.f, waterZ = 0.f;
    int moves = 0, collisionRequests = 0;
    uint64_t moved = 0;
    bool collision = true, ground = false, water = false, frozen = false, passenger = false, hasPin = false;
    uint64_t approaching = 0;
    int poolChecks = 0, distant = 0, positionReads = 0, partReads = 0;
    bool flowAvailable = true, flowRunning = true, flowTicking = true, flowBusy = false;
    int flowReads = 0, chaseHeld = -1, chaseReleased = -1, raises = 0, scoreLimit = 0;
    bool shielding[6]{}, immune[6]{}, partnerHere = false, partnerShooting = false;
    uintptr_t lawObjects[3]{}, lawTables[3]{}, lawOwner = 0, lawSubject = 0;
    int lawRecords = 0;
    int partnerStars = 0, partnerHealth = 45, partnerStamina = 0, partnerFocus = 0;
    Entity enemy{};
    float damage = 0.f, shake = 0.f;
    VhAmmo partnerAmmo{};
    bool infiniteAmmo[6]{}, infiniteClip[6]{}, hiddenGun = false, rejectAmmo = false;
    int ammoCapacity = 0, carriedAmmo = 0, specialAmmo = 0, ammoGrants = 0;
    uint32_t loadedType = 0;
    uint32_t throwable = 0;
    int throwableCount = 0, throwableLimit = 0, parachuteState = -1;
    bool carriesThrowable = false;
    int stars = 0, score = 0, incident = -1, maxStars = 5;
    TestEvidence evidence[6]{};
    int witnessSet = 0, setsCreated = 0, setsDestroyed = 0, stoppedReports = 0;
    int deletedIncident = -1, aftermathDisabled = -1;
    bool noItemSets = false;
    bool searching = false, suppressed = false, detected = true;
    uint64_t suppressionTarget = 0;
    int starClears = 0, reports = 0, heatClears = 0, lookClears = 0;
    double heat = 0, appearance = 0, clothing = 0, vehicleLook = 0;
    int owner = 0, nextClaim = 0;
    bool conflict = false;
    uint64_t player = 1, changed = 0, car = 0;
    Actor actors[6]{};
    int health = 45, maximum = 125, healed = 0, stamina = 0, focus = 0;
    bool saving = false, blackout = false, dead = false, paid = true, declineEquip = false, recordPayment = true;
    int ammoSets = 0, equips = 0, removes = 0, morphs = 0, grants = 0, payCalls = 0;
    int map = 0, clocks = 0, dayMinute = 0, weather = 0, spawned = 0, armed = 0;
    bool drowning = true;
    int fuel = 0, repair = 0, unlock = 0, tracking = 0;
    int requests = 0, released = 0, modelReady = 0;
    bool shooting = false, mission = false, drawn = false;
    float shotAge = 0.f;
    uint64_t largeVehicle = 0;
    Vector3 gun{};
    Vector3 cameraOrigin{}, cameraRotation{}, gameplayRotation{}, rayFrom{}, rayTo{};
    Vector3 impact{}, velocity{};
    float range = 45.f;
    int booms = 0, kind = -1, removed = 0;
    int roundsFired = 0, roundDamage = 0, launched = 0, handedOff = 0, discarded = 0;
    uint32_t firedWeapon = 0;
    Ped shooter{};
    Vector3 bulletStart{}, bulletEnd{};
    Entity target{};
    int64_t lastTransaction = 0;
    int64_t balances[4]{300, 800, 1000, 250};
    int moneyReads[4]{};
    uint32_t storyTime = 0;
    bool loading = false, checkingOpen = true;
    int scores[2]{};
    float points = 50.f;
    int level = 1;
    VhAmmo ammo{};
    uint32_t owned[8192]{0x0373};
    int items = 1;
    TestItem records[48]{};
    bool outfitReadable = true, inventoryReady = true, walletOnly = false, declineRemoval = false, declineGive = false, directArmor = false;
    uint32_t lastGuid = 0;
    int transaction = 0, fallbackGrants = 0, otherVitals = 0;
    float armor = 0.f, armorCap = 0.f;
    char captions[80][192]{};
    float captionY[80]{};
    float captionHeight[80]{};
    int labels = 0;
    uint32_t blocked = 0;
};

#ifdef VICEHOOK_BUILDING
extern __declspec(dllexport) Scene scene;
#else
extern __declspec(dllimport) Scene scene;
#endif
