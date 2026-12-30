#define VICEHOOK_BUILDING
#include "engine.hpp"
#include "game.hpp"
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstring>

using namespace victory;

Scene scene;
static uint64_t native, args[24];
static int n;
static uint64_t result[16];
VH_API void nativeInit(uint64_t id) { native = id; n = 0; }
VH_API void nativePush64(uint64_t value) { args[n++] = value; }
VH_API uint64_t* nativeCall() {
    std::fill_n(result, 16, 0);
    auto a = args[0];
    auto& vehicle = scene.vehicles[a < std::size(scene.vehicles) ? a : 0];
    switch (native) {
    case 0x6F9A64F38E2B40A7ULL: result[0] = scene.loading; break;
    case 0x582C0998B0981713ULL: result[0] = scene.storyTime; break;
    case 0x028F05B3DB4CB0FAULL:
        if (!a && args[1] == scene.districtMessage) {
            scene.lastCleared = scene.districtMessage;
            scene.districtMessage = 0;
            scene.pinned = false;
        }
        break;
    case 0x6471F11FF69D8A77ULL: result[0] = scene.player; break;
    case 0x0CDE8ACB5D22736DULL: result[0] = Key(a) == characters[Jason] ? 41 : Key(a) == characters[Lucia] ? 42 : -1; break;
    case 0x5BEA2E0B99571F5AULL: result[0] = scene.ranks[a - 41][args[1]]; break;
    case 0xC9441974E6FA0BD7ULL: scene.ranks[a - 41][args[1]] = int(args[2]); break;
    case 0xD6FBF21F5B371DC1ULL: result[0] = scene.actors[a].ranks[args[2]]; break;
    case 0xA2B82B1AA25ED1FDULL: scene.actors[a].ranks[args[2]] = int(args[3]); break;
    case 0xE368BC003B701E68ULL:
    case 0x37FD10C1898043D5ULL:
    case 0x6A19A1115B220A20ULL: {
        const auto key = reinterpret_cast<const Key*>(a);
        if (key[0] != 0x29bf0dee || key[3] != ~0u) break;
        const int who = key[2] == 0x25350e5c ? Jason : key[2] == 0xb3634b85 ? Lucia : -1;
        const int skill = key[1] == 0xba36579a ? 0 : key[1] == 0x151fa137 ? 1 : key[1] == 0xe391e9e5 ? 2 : -1;
        if (who < 0 || skill < 0) break;
        auto& value = scene.skillStats[who][skill];
        if (native == 0x37FD10C1898043D5ULL) *reinterpret_cast<int64_t*>(args[1]) = value;
        if (native == 0x6A19A1115B220A20ULL) {
            ++scene.skillWrites;
            value = int(args[1]);
        }
        result[0] = TRUE;
        break;
    }
    case 0x9DB903CF05D701C5ULL: ++scene.requests; break;
    case 0x622A2E49ED7C4747ULL: result[0] = scene.modelReady; break;
    case 0xD742B065B5269106ULL: ++scene.released; break;
    case 0xD1F0E9882BD42914ULL: result[0] = a && ((a == 97 && scene.drawn) || (a < 6 && scene.actors[a].model) || ((a == scene.car || a == 10 || vehicle.present) && args[1] == vehicle.generation) || (a >= 100 && a < 100 + scene.distant)); break;
    case 0x6DEF2C9A2589560CULL: result[0] = a < 6 ? scene.actors[a].model : (a == 10 || vehicle.present) ? vehicle.model : 0; break;
    case 0x376D4AEC811ACEE7ULL:
        if (args[2] == 211) result[0] = scene.drowning;
        if (args[2] == 540) result[0] = scene.actors[a].infiniteStamina;
        break;
    case 0x40BE3B9CE6EC01B3ULL:
        if (args[2] == 211) scene.drowning = args[3] != 0;
        if (args[2] == 540) scene.actors[a].infiniteStamina = args[3] != 0;
        break;
    case 0x8F49AC9944BF22DDULL: result[0] = scene.passenger ? 3 : scene.player; break;
    case 0x53852E42645E00E9ULL: result[0] = a == 0x1357; break;
    case 0x6241EB3F464A92E9ULL: result[0] = a == 0x7261f9eaa39b720eULL; break;
    case 0x5F92584040AFFA8BULL:
        result[0] = vehicle.partsKnown && args[2] == 0xcf237743U ? vehicle.boost : args[2];
        break;
    case 0xCAC43A3DF62352DDULL:
        result[0] = (vehicle.activeKit && vehicle.boost == 0x587b20f4U) || vehicle.capacity > 0;
        break;
    case 0x20040CD6E8318D64ULL:
        vehicle.capacity = std::bit_cast<float>(static_cast<uint32_t>(args[2]));
        ++vehicle.overrides;
        break;
    case 0xF8608BD96BB7A1E7ULL:
        vehicle.charge = std::bit_cast<float>(static_cast<uint32_t>(args[2]));
        ++vehicle.refills;
        break;
    case 0x5ACC207E04945AEFULL: result[0] = std::bit_cast<uint32_t>(vehicle.present ? vehicle.speed : 20.f); break;
    case 0x18AFB44582A4E077ULL: result[0] = a == scene.player ? scene.dead : vehicle.wrecked; break;
    case 0xB7CB1BED799F158EULL: result[0] = scene.camera; break;
    case 0xE391F2AC5DB3E2CBULL: result[0] = scene.view == 2; break;
    case 0x82BEAB87BC5462A5ULL: result[0] = scene.blending; break;
    case 0x3AC92C60BBEA0759ULL: ++scene.camScans; result[0] = int(a) == scene.scriptedCam; break;
    case 0x9EC7FF3778D6A435ULL:
        ++scene.deactivated;
        if (int(a) == scene.scriptedCam && !args[1]) scene.scriptedCam = -1;
        break;
    case 0x1B6BD1B0CCD7EE98ULL:
        ++scene.renderRequests;
        if (!a && scene.scriptedCam == -1 && !scene.camBlocked) scene.camera = true;
        break;
    case 0x1B6C104179335083ULL: ++scene.focusCleared; break;
    case 0xAD6886E212DF34E0ULL: result[0] = scene.switching; break;
    case 0x4C80A64DFE011982ULL: result[0] = !scene.car; break;
    case 0xA8DDB87144F9D4D4ULL: result[0] = scene.entering; break;
    case 0x91D0AAF83DCF226AULL: result[0] = std::bit_cast<uint32_t>(scene.heading); break;
    case 0xBA3B9AE430D463F9ULL: scene.heading = std::bit_cast<float>(static_cast<uint32_t>(args[2])); break;
    case 0xA848BFF0F7C2B682ULL: result[0] = scene.frozen; break;
    case 0x294E68AB82610485ULL: scene.frozen = args[2] != 0; scene.moved = a; break;
    case 0x53E25C7ADC65CCAEULL:
        std::memcpy(a == scene.player ? &scene.position : &vehicle.position, args + 2, sizeof(Vector3));
        ++scene.moves;
        break;
    case 0xAD4630A3414E9FF6ULL: result[0] = scene.collision; break;
    case 0x9D5FCC36F5C8DF0EULL: ++scene.collisionRequests; break;
    case 0x3954A11BDFD4E440ULL: result[0] = scene.hasPin; break;
    case 0x3C0878C4D64CF2F8ULL: std::memcpy(result, &scene.pin, sizeof(Vector3)); break;
    case 0x9CE61954D5D63565ULL:
        result[0] = scene.ground;
        *reinterpret_cast<float*>(args[2]) = scene.floor;
        break;
    case 0x5D9D3FC0230C96F5ULL:
        result[0] = scene.water;
        *reinterpret_cast<float*>(args[2]) = scene.waterZ;
        break;
    case 0x5C09919CEC2DCB5DULL: result[0] = scene.inventoryReady ? 0xc0000003U : 0xffffffffU; break;
    case 0x966C9177B27F5C85ULL: result[0] = scene.inventoryReady && uint32_t(args[0]) == 0xc0000003U; break;
    case 0x49FBF18A3B499F38ULL:
    case 0x8A50F6947A775EB4ULL:
        for (const auto& reward : ModShop::rewards) {
            if (reward.repeatablePart && reward.repeatablePart == uint32_t(args[0]))
                result[0] = std::find(scene.awards, scene.awards + scene.awardCount, reward.award) != scene.awards + scene.awardCount;
        }
        break;
    case 0x97EF00AE2929FDB1ULL:
        result[0] = uint32_t(args[0]) == 0xc0000003U &&
            std::find(scene.awards, scene.awards + scene.awardCount, uint32_t(args[1])) != scene.awards + scene.awardCount;
        break;
    case 0xE7A37576779202C1ULL:
        if (!scene.walletOnly && args[2] == 0x350bcc77 && args[3] == 0x3dabbfa7) {
            *reinterpret_cast<Key*>(args[4]) = 4;
            result[0] = 1;
        } else if (scene.walletOnly && args[2] == 0x7c407083 && args[3] == 0xf8248dc6) {
            *reinterpret_cast<Key*>(args[4]) = 6;
            result[0] = 1;
        }
        break;
    case 0x3B546F7668FF1710ULL:
    case 0xD4C7C4BB3265B7A0ULL: {
        const bool child = native == 0xD4C7C4BB3265B7A0ULL;
        const auto guid = *reinterpret_cast<Key*>(args[1]);
        auto* row = reinterpret_cast<Key*>(args[child ? 3 : 2]);
        size_t index = 0;
        for (const auto& rec : scene.records) {
            if (!rec.id || (child ? rec.parent != guid || index++ != args[2] : rec.id != guid)) continue;
            row[0] = rec.id;
            row[4] = rec.key;
            if (rec.parent) row[5] = rec.parent;
            row[9] = rec.slot;
            row[10] = rec.worn;
            row[12] = rec.quantity;
            row[14] = 0;
            for (const auto& piece : scene.records) if (piece.id && piece.parent == rec.id) ++row[14];
            result[0] = 1;
            break;
        }
        break;
    }
    case 0x770BD74372134FD0ULL: result[0] = static_cast<Key>(scene.armed) == args[2]; break;
    case 0x6E7EEB7AAE3C48EAULL:
    case 0x7AD89F2F8CBCEE1DULL: {
        const bool remove = native == 0x6E7EEB7AAE3C48EAULL;
        if (remove && (args[3] != 0x8f86de4f || a != scene.player)) break;
        const auto guid = *reinterpret_cast<Key*>(args[remove ? 2 : 1]);
        for (auto& rec : scene.records) {
            if (!rec.id || rec.id != guid || scene.declineRemoval) continue;
            scene.lastGuid = guid;
            if (native == 0x7AD89F2F8CBCEE1DULL) {
                rec.worn = args[2] != 0;
                scene.armorCap = rec.worn ? 75.f : 0.f;
                if (!rec.worn) scene.armor = 0.f;
            } else {
                if (static_cast<Key>(scene.armed) == rec.key) scene.armed = 0;
                if (!--rec.quantity) rec = {};
            }
            result[0] = 1;
            break;
        }
        break;
    }
    case 0x3A50383585BB93AAULL: if (scene.directArmor && args[2] == joaat("standard_player_armour")) scene.armorCap = 50.f; break;
    case 0x8A0D044446E8FB87ULL: if (args[2] == 1) result[0] = std::bit_cast<uint32_t>(scene.armor); break;
    case 0x9B2B5774602469A3ULL: if (args[2] == 1) result[0] = std::bit_cast<uint32_t>(scene.armorCap); break;
    case 0xC3357AF4A6E5DEC9ULL:
        if (args[3] == 1) scene.armor = std::bit_cast<float>(static_cast<uint32_t>(args[2]));
        else ++scene.otherVitals;
        break;
    case 0xA44F6468DBED263FULL: std::memcpy(result, &scene.forward, sizeof(Vector3)); break;
    case 0x6C660BB25792A0F9ULL:
        ++scene.positionReads;
        if (a == 97) std::memcpy(result, &scene.gun, sizeof(Vector3));
        else if (a >= 100) result[0] = std::bit_cast<uint32_t>(100.f);
        else std::memcpy(result, a == scene.player ? &scene.position : &vehicle.position, sizeof(Vector3));
        break;
    case 0xAE9F3C41A9C67419ULL: result[0] = std::bit_cast<uint32_t>(vehicle.upright); break;
    case 0xB68DFF497791C813ULL: result[0] = vehicle.airborne; break;
    case 0x833686498630267DULL: result[0] = scene.parachuteState; break;
    case 0x53BB98DC221A3EDAULL: result[0] = vehicle.wet; break;
    case 0xE972168150B97EF6ULL: result[0] = vehicle.doors[args[2]]; break;
    case 0x6A33BF09560E28AEULL: vehicle.lock = 11; vehicle.doors[args[2]] = int(args[3]); break;
    case 0xB0DB962C379802EBULL: result[0] = vehicle.lock; break;
    case 0xBE533EC3A71E2B6EULL: result[0] = vehicle.personalLock && args[2] == scene.player; break;
    case 0x88EA2F09E464074EULL: if (args[2] == scene.player) vehicle.personalLock = args[4] != 0; break;
    case 0xE0EF4FFB6A7C23C7ULL: if (!args[2]) vehicle.ignition &= ~0x2000U; break;
    case 0xEF7185CF3B34C7C6ULL: if (!args[2]) vehicle.ignition &= ~0x1000U; break;
    case 0xBADBA0A62170658BULL: result[0] = vehicle.alarm; break;
    case 0xAF1B44ADE11A2AB3ULL:
        if (!args[2]) vehicle.alarmFlags &= ~1U;
        break;
    case 0x10F7701F2CDFDC59ULL: vehicle.alarmTime = int(args[2]); vehicle.alarm = args[2] != 0; break;
    case 0x14E9193CDDCCA2CFULL: result[0] = vehicle.stolen; break;
    case 0x200DA36593CD037EULL: vehicle.stolen = args[2] != 0; break;
    case 0x61DEA2C9752A9062ULL: vehicle.wanted = args[2] != 0; break;
    case 0x02AFE25D3E7BD0BFULL: vehicle.influence = args[2] != 0; break;
    case 0xBAF45734DD937C4EULL:
        if (!vehicle.reject && uint32_t(args[2]) == vehicle.tracker) vehicle.tracker = 0;
        if (uint32_t(args[2]) == vehicle.trim) vehicle.trim = 0;
        break;
    case 0x3465D18749B305EBULL: ++vehicle.starts; vehicle.running = args[2] != 0; break;
    case 0x3CD34B701F635079ULL: std::memcpy(result, &vehicle.rotation, sizeof(Vector3)); break;
    case 0x0121BBE16337CEB2ULL:
        if (args[4] == 2 && args[5]) std::memcpy(&vehicle.rotation, args + 2, sizeof(Vector3));
        break;
    case 0xFE1F80AD8D9CCCDAULL:
        if (!vehicle.rotation.x && !vehicle.rotation.y) {
            ++vehicle.grounded;
            vehicle.upright = 1.f;
            result[0] = TRUE;
        }
        break;
    case 0xF6740262543ACD06ULL: result[0] = a == scene.player ? scene.stars : scene.partnerStars; break;
    case 0x88C97E5E37D82C5FULL:
        if (!scene.suppressed && a == scene.player) {
            scene.stars = std::min(scene.maxStars, std::max(scene.stars, static_cast<int>(args[2])));
            scene.incident = 93;
            ++scene.raises;
        }
        break;
    case 0xEA51341D15921F32ULL: scene.scoreLimit = static_cast<int>(a); break;
    case 0xA60F156AFF14261AULL:
        if (args[1]) {
            scene.chaseReleased = static_cast<int>(a);
            scene.chaseHeld = -1;
        } else scene.chaseHeld = static_cast<int>(a);
        break;
    case 0xB7E09B7422A029FEULL: result[0] = a == scene.player ? scene.score : 0; break;
    case 0xEA75345552BFE39CULL: result[0] = a == scene.player && scene.searching; break;
    case 0xC6083B9EAAA46238ULL: result[0] = a == scene.player ? scene.incident : -1; break;
    case 0x2BEDDB95C60D4E45ULL: result[0] = static_cast<int>(a) == scene.incident && scene.incident >= 0; break;
    case 0x8A31B74018B9ED44ULL: if (args[1]) scene.aftermathDisabled = static_cast<int>(a); break;
    case 0x9551F511A302F0F2ULL:
        scene.deletedIncident = static_cast<int>(a);
        if (scene.incident == scene.deletedIncident) scene.incident = -1;
        break;
    case 0xD7790B74961E7E88ULL: result[0] = scene.evidence[a].witness != 0; break;
    case 0xCCDFF9A55E50E9F7ULL:
        if (!scene.noItemSets) {
            ++scene.setsCreated;
            result[0] = 19;
        }
        break;
    case 0xAC10A3892CF89A2EULL: result[0] = a == 19; break;
    case 0x920EFDFEADD08B9CULL: if (args[2] == 19) scene.witnessSet = scene.evidence[a].witness; break;
    case 0x539FE756AA0D1C8AULL: result[0] = a == 19 && scene.witnessSet ? 3 : 0; break;
    case 0xF05489EDD8A5D1D3ULL:
        if (args[1] == 19) result[0] = a == 0 ? 110 : a == 1 ? 111 : 112;
        break;
    case 0x2B1050F111FB3F50ULL: result[0] = a == 110 ? 10 : a == 111 ? 0 : scene.witnessSet; break;
    case 0x308436E3C5EA8917ULL:
        ++scene.stoppedReports;
        if (a == scene.evidence[args[2]].witness) scene.evidence[args[2]].witness = 0;
        break;
    case 0xEFAB646D8ED43960ULL:
        if (a == 19) {
            scene.witnessSet = 0;
            ++scene.setsDestroyed;
        }
        break;
    case 0x723168B594433AC4ULL:
        result[0] = args[2] == joaat("law") && (scene.evidence[a].camera || scene.evidence[a].reports);
        break;
    case 0x26C0FED09E467C98ULL: scene.evidence[a].robbery = false; break;
    case 0xDE5E897C76041647ULL: scene.evidence[a].crime[args[2] != 0] = false; break;
    case 0xA69A47FF7FACE4E7ULL:
        if (args[2] == joaat("law") && !args[3] && args[4]) scene.evidence[a].reports = false;
        break;
    case 0x765EEACC6CBCDD50ULL:
        if (args[2] == joaat("law") && args[3] == a) scene.evidence[a].recognition = false;
        break;
    case 0xD2E370F78B14A944ULL:
        if (args[2] == joaat("law") && args[3] == a) scene.evidence[a].camera = false;
        break;
    case 0x18C604751D80CE34ULL:
        scene.evidence[a].witnessMemory = false;
        if (!args[2]) scene.evidence[a].otherFaction = false;
        break;
    case 0x898F4E904B06F050ULL: ++scene.reports; break;
    case 0x607BEC74A4846816ULL: result[0] = scene.suppressed; break;
    case 0x1D4867B52FB3052EULL: result[0] = scene.maxStars; break;
    case 0x11DC91E6D75B42D3ULL: scene.maxStars = static_cast<int>(a); break;
    case 0xC6E004E4798B2EC7ULL:
        scene.suppressionTarget = a;
        scene.suppressed = args[2] != 0;
        break;
    case 0x6D738559B1B46693ULL:
        if (a == scene.player) {
            scene.searching = false;
            scene.incident = -1;
            scene.stars = scene.score = 0;
            ++scene.starClears;
        } else scene.partnerStars = 0;
        break;
    case 0x20D007B80AB8D37FULL: result[0] = scene.blackout; break;
    case 0x0D0FFA028A20618CULL: result[0] = !scene.immune[a]; break;
    case 0x3BD903475A3C78C9ULL: scene.shielding[a] = args[2] != 0; break;
    case 0x46F179E0F2F92ADDULL: scene.immune[a] = !args[2]; break;
    case 0x805BFB3500369134ULL: result[0] = a == scene.player || scene.partnerHere || vehicle.present; break;
    case 0xF5C1568E3496F097ULL: result[0] = scene.drawn && a == scene.player && args[2] == 4; break;
    case 0x650F4A03C4C6F56CULL: if (scene.drawn && a == scene.player) result[0] = 97; break;
    case 0x2FAB58182347222AULL:
        *reinterpret_cast<Vector3*>(args[1]) = a == scene.largeVehicle ? Vector3{-6.5f, -7.f, -2.f} : Vector3{-1.29f, -3.18f, -.6f};
        *reinterpret_cast<Vector3*>(args[2]) = a == scene.largeVehicle ? Vector3{6.5f, 5.f, 6.5f} : Vector3{1.29f, 2.92f, 1.28f};
        break;
    case 0xF6BAC47309907DF6ULL: vehicle.collisions = args[2] != 0; break;
    case 0x6BFF5F4A3299015DULL: result[0] = scene.enemy.a; break;
    case 0x158C3F087DC97878ULL: result[0] = a == scene.player ? scene.health : scene.partnerHealth; break;
    case 0x92E8F3C3EA28A89FULL: result[0] = scene.maximum; break;
    case 0x742054EA53D89812ULL: (a == scene.player ? scene.health : scene.partnerHealth) = int(args[2]); ++scene.healed; break;
    case 0x49EC11AA34BD501DULL: result[0] = std::bit_cast<uint32_t>(scene.actors[a].staminaCap); break;
    case 0x76C5574A88A5E358ULL: result[0] = std::bit_cast<uint32_t>(scene.actors[a].stamina); break;
    case 0xA65F76A47DA0922AULL: result[0] = std::bit_cast<uint32_t>(scene.actors[a].depletion); break;
    case 0x7A276DB410A5C2DDULL: scene.actors[a].depletion = std::bit_cast<float>(uint32_t(args[2])); break;
    case 0x76405DE098A97F2FULL: {
        auto& actor = scene.actors[a];
        actor.stamina = std::min(actor.staminaCap, actor.stamina + std::bit_cast<float>(uint32_t(args[2])));
        ++(a == scene.player ? scene.stamina : scene.partnerStamina);
        break;
    }
    case 0xA062B76B21937A68ULL: result[0] = 1; break;
    case 0x8C63A2329E25363CULL: ++(a == scene.player ? scene.focus : scene.partnerFocus); break;
    case 0x90E741FD01D39097ULL: result[0] = std::bit_cast<uint32_t>(scene.points); break;
    case 0x079cc8acd422f8fdULL: result[0] = scene.level; break;
    case 0xE511D254B392363DULL: scene.points = float(a); break;
    case 0x3F29BC097139E9E0ULL: scene.level = int(a); break;
    case 0x6FD083FFCF8D1155ULL: result[0] = scene.scores[a == reputations[1]]; break;
    case 0x4FA3A918D3A62600ULL: {
        const float val = std::bit_cast<float>(static_cast<uint32_t>(args[1]));
        scene.scores[a == reputations[1]] = val > -11.f ? 7 : val > -41.f ? 5 : val > -71.f ? 4 : 2;
        break;
    }
    case 0xE5D157829F6B52FEULL:
    case 0x27C85A0306D96E51ULL:
        result[0] = native == 0xE5D157829F6B52FEULL ? scene.car : scene.approaching;
        result[1] = scene.vehicles[result[0]].generation;
        break;
    case 0x562E51A9867EED7DULL: ++scene.repair; break;
    case 0xF8A2AA2669087595ULL: ++scene.unlock; ++vehicle.unlocks; vehicle.lock = static_cast<int>(args[2]); break;
    case 0x27AF2B2CB362AC7BULL: ++scene.fuel; break;
    case 0xA99134918CCB7BFDULL: ++scene.map; break;
    case 0x32F80E5ECB9E97D7ULL: result[0] = a == scene.player ? scene.shooting : scene.partnerShooting; break;
    case 0x38D4FA96D7A2C93AULL: result[0] = std::bit_cast<uint32_t>(scene.shotAge); break;
    case 0x13D4BE90ACAD1FDAULL: std::memcpy(result, &scene.cameraOrigin, sizeof(Vector3)); break;
    case 0x7A22D9359FD97A42ULL:
        if (a == 2) std::memcpy(result, &scene.cameraRotation, sizeof(Vector3));
        break;
    case 0xA7D6A859FDAD2D4AULL: std::memcpy(result, &scene.gameplayRotation, sizeof(Vector3)); break;
    case 0x5CE1AA79C886F927ULL:
        std::memcpy(&scene.rayFrom, args, sizeof(Vector3));
        std::memcpy(&scene.rayTo, args + 2, sizeof(Vector3));
        result[0] = args[5] == scene.player || (scene.partnerHere && args[5] == 3 - scene.player) ? 21 : 0;
        break;
    case 0xAEF704E212175383ULL: {
        if (a != 21) break;
        const auto& from = scene.rayFrom;
        const auto& to = scene.rayTo;
        const float dx = to.x - from.x, dy = to.y - from.y, dz = to.z - from.z;
        const float length = std::hypot(dx, dy, dz);
        result[0] = 2;
        if (scene.range > length || length <= 0.f) break;
        const float t = scene.range / length;
        *reinterpret_cast<uint64_t*>(args[1]) = 1;
        *reinterpret_cast<Vector3*>(args[2]) = {from.x + dx * t, from.y + dy * t, from.z + dz * t};
        *reinterpret_cast<Entity*>(args[4]) = scene.target;
        break;
    }
    case 0x465FE2ABC5781BB4ULL: {
        const auto weapon = a == scene.player ? scene.ammo.weapon : scene.partnerAmmo.weapon;
        *reinterpret_cast<Key*>(args[2]) = weapon;
        result[0] = weapon != 0;
        break;
    }
    case 0xBA8D5AFA8221D032ULL: result[0] = scene.infiniteAmmo[a]; break;
    case 0xB97496400434A90CULL: scene.infiniteAmmo[a] = args[2] != 0; break;
    case 0x494358BE0455E1F9ULL: scene.infiniteClip[a] = args[2] != 0; break;
    case 0x2BD74AAD0D65E791ULL:
        result[0] = a == scene.player && scene.carriesThrowable && args[2] == scene.throwable;
        break;
    case 0xED257DEECF183E94ULL: result[0] = a && a == scene.throwable; break;
    case 0x85DF36CC23E9EDD3ULL:
        if (a == scene.player && args[3] == scene.throwable && scene.throwable) {
            *reinterpret_cast<int*>(args[2]) = scene.throwableLimit;
            result[0] = scene.throwableLimit > 0;
        } else if (a == scene.player && args[3] == scene.ammo.weapon) {
            *reinterpret_cast<int*>(args[2]) = scene.ammoCapacity;
            result[0] = scene.ammoCapacity > 0;
        }
        break;
    case 0xCD94608B80152C74ULL:
        result[0] = a == scene.player && args[2] == scene.ammo.weapon && scene.ammo.magazineSize > 0 ? 0x811a : 0;
        break;
    case 0x70CEED7D1368EFE5ULL: if (a == scene.throwable && a) result[0] = 0x811c; break;
    case 0xCAA011EC8184E65BULL: if (a == scene.player && args[2] == 97) result[0] = scene.loadedType; break;
    case 0xAA86B93EC62DDFCEULL:
        if (a == scene.player && args[2] == 0x811a) result[0] = scene.carriedAmmo;
        if (a == scene.player && args[2] == 0x811b) result[0] = scene.specialAmmo;
        if (a == scene.player && args[2] == 0x811c) result[0] = scene.throwableCount;
        break;
    case 0xEE189281A02E1E0FULL:
        if (a == scene.player && args[2] == 0x811c && !args[4]) {
            scene.throwableCount = static_cast<int>(args[3]);
            ++scene.ammoGrants;
        } else if (a == scene.player && (args[2] == 0x811a || args[2] == 0x811b) && args[4] == 0) {
            ++scene.ammoGrants;
            if (!scene.rejectAmmo) (args[2] == 0x811b ? scene.specialAmmo : scene.carriedAmmo) = static_cast<int>(args[3]);
        }
        break;
    case 0x389F90D37989AB34ULL:
        ++scene.roundsFired;
        std::memcpy(&scene.bulletStart, args, sizeof(Vector3));
        std::memcpy(&scene.bulletEnd, args + 2, sizeof(Vector3));
        scene.roundDamage = static_cast<int>(args[4]);
        scene.firedWeapon = static_cast<Key>(args[6]);
        std::memcpy(&scene.shooter, args + 7, sizeof(Ped));
        break;
    case 0x6256DACF8290A709ULL:
        ++scene.booms;
        scene.damage = std::bit_cast<float>(static_cast<uint32_t>(args[3]));
        scene.shake = std::bit_cast<float>(static_cast<uint32_t>(args[6]));
        scene.kind = static_cast<int>(args[2]);
        std::memcpy(&scene.impact, args, sizeof(Vector3));
        break;
    case 0x91692E90E3664484ULL:
        std::memcpy(&vehicle.velocity, args + 2, sizeof(Vector3));
        break;
    case 0x60ED09180606D50BULL: {
        const float speed = std::bit_cast<float>(static_cast<uint32_t>(args[2]));
        const float flat = speed * std::cos(vehicle.rotation.x);
        vehicle.velocity = {-flat * std::sin(vehicle.rotation.z), flat * std::cos(vehicle.rotation.z), speed * std::sin(vehicle.rotation.x)};
        ++scene.launched;
        scene.velocity = vehicle.velocity;
        break;
    }
    case 0xE9D4698BB68E2D07ULL: ++scene.handedOff; break;
    case 0x73B58F071DF56F62ULL: ++scene.discarded; break;
    case 0xB24B442EEC7E6F09ULL: result[0] = scene.mission; break;
    case 0xD225B15A307E896EULL: result[0] = a > 0 && a < 6; break;
    case 0x4292902F92D3BE57ULL: result[0] = vehicle.personal && args[2] == 0xd5287ecc ? 129 : 0; break;
    case 0xBF7F4C4E327D05E8ULL: result[0] = a == 129; break;
    case 0x492847A4521D779DULL: result[0] = vehicle.population; break;
    case 0x066C9A3A33F10EBFULL: ++scene.removed; break;
    case 0x3D4E6E6637D30DF7ULL: result[0] = scene.dayMinute / 60; break;
    case 0x47DC2440B1E9DDCEULL: result[0] = scene.dayMinute % 60; break;
    case 0x04D21127C5AD3A60ULL: ++scene.clocks; scene.dayMinute = int(a * 60 + args[1]); break;
    case 0x01F6A4A5A6E8B0E5ULL: scene.weather = int(a); break;
    case 0xECE1B51627A201A3ULL: scene.weather = 0; break;
    }
    return result;
}

VH_API int cameraViewMode() { return scene.view; }
VH_API BOOL cameraViewModeSet(int mode) {
    if (mode == -1) ++scene.viewReleases;
    else if (mode == 0) ++scene.viewRequests;
    else if (mode == 2) ++scene.firstPersonRequests;
    else return FALSE;
    return scene.camSupported;
}
VH_API void logLine(const char*) {}
VH_API void showNotification(const char*) {}
VH_API uint32_t getGameVersion() { return scene.version; }
VH_API void* getGameBase() { return scene.gameBase; }
static uintptr_t resolveVehicle(const Vehicle* ref) {
    auto& car = scene.vehicles[ref->a];
    car.entityId = 0x40000 + uint32_t(ref->a);
    return reinterpret_cast<uintptr_t>(&car.entityId) - 0x9c;
}
static uintptr_t vehicleDrive(uint32_t id) {
    return reinterpret_cast<uintptr_t>(&scene.vehicles[id & 0x1ffff].ignition) - 0x10;
}
static uintptr_t vehicleAlarm(uint32_t id) {
    return reinterpret_cast<uintptr_t>(&scene.vehicles[id & 0x1ffff].alarmFlags) - 0x18;
}
static uintptr_t resolvePed(const Ped* ref) { return ref->a < 3 ? scene.lawObjects[ref->a] : 0; }
static uintptr_t heatTable(uint32_t id) { return scene.lawTables[id & 0x1ffff]; }
static void clearRecord(uintptr_t owner, uintptr_t subject, Key key, uintptr_t record) {
    if (key != 0x477 || record < scene.memory || record + 0xd8 > scene.memory + scene.length) return;
    scene.lawOwner = owner;
    scene.lawSubject = subject;
    ++scene.lawRecords;
    *reinterpret_cast<Key*>(record + 0xd0) = 0;
}
VH_API void* patternFind(const char* pattern, int* count) {
    *count = 1;
    if (std::strstr(pattern, "8B 56 38 48 8B 0D")) return reinterpret_cast<void*>(scene.cashSite);
    if (std::strstr(pattern, "BA 59 16 82 94")) return reinterpret_cast<void*>(resolvePed);
    if (std::strstr(pattern, "B8 11 05 00 00")) return reinterpret_cast<void*>(heatTable);
    if (std::strstr(pattern, "41 8B 81 D0")) return reinterpret_cast<void*>(clearRecord);
    if (std::strstr(pattern, "BA A9 AA 20 F8")) return reinterpret_cast<void*>(resolveVehicle);
    if (std::strstr(pattern, "83 C1 12")) return reinterpret_cast<void*>(vehicleDrive);
    if (std::strstr(pattern, "83 C1 09")) return reinterpret_cast<void*>(vehicleAlarm);
    *count = 0;
    return nullptr;
}
VH_API BOOL memRead(const void* source, void* destination, size_t length) {
    const auto start = reinterpret_cast<uintptr_t>(source);
    const auto offset = start - reinterpret_cast<uintptr_t>(scene.gameBase);
    if (scene.storyBase && length == sizeof(uintptr_t) && (offset == 0xabce178 || offset == 0xabce1b0)) {
        *static_cast<uintptr_t*>(destination) = offset == 0xabce178 ? scene.storyBase : scene.storySize;
        return TRUE;
    }
    for (const auto& car : scene.vehicles) {
        if (length == sizeof(uint32_t) && (source == &car.entityId || source == &car.ignition || source == &car.alarmFlags)) {
            if (!car.readable) return FALSE;
            std::memcpy(destination, source, length);
            return TRUE;
        }
    }
    if (!scene.memory || start < scene.memory || length > scene.length || start - scene.memory > scene.length - length) return FALSE;
    std::memcpy(destination, source, length);
    return TRUE;
}
VH_API BOOL gameFieldGet(Entity e, const char* name, double* out) {
    if (!scene.detected || e.valid()) return FALSE;
    if (!std::strcmp(name, "police.heat_tier")) *out = scene.heat;
    else if (!std::strcmp(name, "police.known_look.appearance")) *out = scene.appearance;
    else if (!std::strcmp(name, "police.known_look.clothing")) *out = scene.clothing;
    else if (!std::strcmp(name, "police.known_look.vehicle")) *out = scene.vehicleLook;
    else return FALSE;
    return TRUE;
}
VH_API BOOL gameFieldSet(Entity e, const char* name, double value) {
    if (e.valid() || !scene.detected || value != 0) return FALSE;
    if (!std::strcmp(name, "police.heat_tier")) { scene.heat = value; ++scene.heatClears; return TRUE; }
    if (!std::strcmp(name, "police.known_look.appearance")) scene.appearance = value;
    else if (!std::strcmp(name, "police.known_look.clothing")) scene.clothing = value;
    else if (!std::strcmp(name, "police.known_look.vehicle")) scene.vehicleLook = value;
    else return FALSE;
    ++scene.lookClears;
    return TRUE;
}
VH_API BOOL getFlowState(VhFlow* flow) {
    ++scene.flowReads;
    *flow = {scene.flowRunning, scene.flowTicking, scene.flowBusy, 1};
    return scene.flowAvailable;
}
VH_API int autosaveRunning() { return scene.saving; }
VH_API int pedAmmo(Ped actor, VhAmmo* out, int) {
    if (actor.a == scene.player && scene.hiddenGun) return 0;
    *out = actor.a == scene.player ? scene.ammo : scene.partnerAmmo;
    return out->weapon ? 1 : 0;
}
VH_API BOOL pedAmmoSet(Ped actor, uint32_t weapon, int rounds, int total) {
    ++scene.ammoSets;
    auto& ammo = actor.a == scene.player ? scene.ammo : scene.partnerAmmo;
    if (weapon != ammo.weapon || (actor.a == scene.player && scene.hiddenGun)) return FALSE;
    ammo.rounds = rounds;
    ammo.total = total;
    return TRUE;
}
VH_API BOOL giveWeapon(Ped, uint32_t weapon) {
    scene.armed = int(weapon);
    scene.records[20] = {21, weapon, scene.player == 1 ? 8u : 9u};
    return TRUE;
}
VH_API BOOL giveItem(Ped, uint32_t key, int amount) {
    ++scene.fallbackGrants;
    if (scene.declineGive) return FALSE;
    while (amount-- > 0) scene.owned[scene.items++] = key;
    return TRUE;
}
VH_API BOOL spawnVehicle(uint64_t model, Vector3 position, float, Vehicle* out) {
    const auto slot = 10 + scene.spawned % Profile::maxMultiplier;
    scene.car = slot;
    *out = {static_cast<uint64_t>(slot), 0};
    scene.vehicles[slot].model = model;
    scene.vehicles[slot].position = position;
    scene.vehicles[slot].present = true;
    ++scene.spawned;
    return TRUE;
}
VH_API int getVehicleParts(Vehicle ref, uint32_t* parts, int cap) {
    ++scene.partReads;
    const auto& car = scene.vehicles[ref.a];
    if (!car.partsKnown) return -1;
    int n = 0;
    for (uint32_t id : {car.trim, car.tracker, car.boost}) if (id && n < cap) parts[n++] = id;
    return n;
}
VH_API BOOL addVehiclePart(Vehicle ref, uint32_t item) {
    auto& car = scene.vehicles[ref.a];
    ++car.fits;
    if (!car.acceptsKit || item != 0x587b20f4U) return FALSE;
    car.boost = item;
    return TRUE;
}
VH_API BOOL removeVehiclePart(Vehicle ref, uint32_t item) {
    auto& car = scene.vehicles[ref.a];
    if (item == car.boost) {
        ++car.removals;
        car.boost = 0;
        return TRUE;
    }
    if (item == car.trim) car.trim = 0;
    if (car.reject || item != car.tracker) return FALSE;
    car.tracker = 0;
    ++scene.tracking;
    return TRUE;
}
VH_API int worldGetAll(int kind, Entity* out, int cap) {
    int count = 0;
    if (kind == VH_WORLD_VEHICLES) {
        ++scene.poolChecks;
        for (uint64_t i = 6; i < std::size(scene.vehicles) && count < cap; ++i)
            if (scene.vehicles[i].present) out[count++] = {i, scene.vehicles[i].generation};
        for (int i = 0; i < scene.distant && count < cap; ++i) out[count++] = {100ULL + i};
    }
    if (kind == VH_WORLD_PEDS) for (int i = 1; i < 6 && count < cap; ++i)
        if (scene.actors[i].model) out[count++] = {uint64_t(i)};
    return count;
}
VH_API int pedsDressed(Ped* out, int) {
    if (!scene.changed) return 0;
    *out = {scene.changed};
    scene.changed = 0;
    return 1;
}
VH_API BOOL spawnPed(uint64_t, Vector3, float, Ped*) { return FALSE; }
VH_API void scriptWait(DWORD) {}
VH_API BOOL memWrite(void* destination, const void* source, size_t length) {
    const auto start = reinterpret_cast<uintptr_t>(destination);
    if (!scene.writable || start < scene.memory || length > scene.length || start - scene.memory > scene.length - length) return FALSE;
    if (start == scene.denied) return FALSE;
    std::memcpy(destination, source, length);
    ++scene.writes;
    return TRUE;
}
VH_API int pedWorn(Ped ped, VhWornPiece* out, int cap) {
    if (!scene.outfitReadable) return -1;
    const auto& actor = scene.actors[ped.a];
    for (int i = 0; i < std::min(cap, actor.count); ++i) out[i] = {actor.worn[i].item, actor.worn[i].category};
    return actor.count;
}
VH_API int pedWornKeys(Ped ped, VhWornKey* out, int cap) {
    const auto& actor = scene.actors[ped.a];
    std::copy_n(actor.worn, std::min(actor.count, cap), out);
    return actor.count;
}
VH_API BOOL pedWornEquip(Ped ped, const uint8_t* key) {
    ++scene.equips;
    if (scene.declineEquip) return FALSE;
    auto& actor = scene.actors[ped.a];
    uint32_t id;
    std::memcpy(&id, key, 4);
    for (int i = 0; i < actor.count; ++i) if (actor.worn[i].item == id) return TRUE;
    if (actor.count == 32) return FALSE;
    auto& piece = actor.worn[actor.count++];
    piece = {id, id == 0xe1a725e3U || id == leadHeads[Jason] || id == leadHeads[Lucia] ? categories[Head] : id == 0xf2dd4d8dU ? categories[Hair] :
        id == 0x09002d44U ? categories[Dye] : categories[(id >> 8) & 3], {}, 1};
    constexpr Key clothing[] = {0x1b3e549c, 0x1d4c528a, 0xd7c6badd};
    if (id >= 0x750001 && id <= 0x750006) piece.category = clothing[(id - 0x750001) % 3];
    switch (id) {
    case 0x77c1f232: case 0xe771b938: piece.category = joaat("beard"); break;
    case 0xb7b070c5: case 0xca49803a: piece.category = joaat("mustache"); break;
    case 0x5bb615ac: piece.category = joaat("stubble"); break;
    case 0x922b201d: case 0x5b204000: piece.category = joaat("beardcolor"); break;
    case 0xbd83d07c: piece.category = joaat("chincolor"); break;
    case 0x37c7ec24: piece.category = joaat("chopscolor"); break;
    case 0x6d0dc655: piece.category = joaat("mustachecolor"); break;
    case 0x7f2549e1: piece.category = joaat("stubblecolor"); break;
    case 0xbdbfef4d: piece.category = joaat("browscolor"); break;
    case 0x94a8a921: case 0xc8d69f59: piece.category = joaat("hats"); break;
    case 0x2b1cd30a: case 0xed02b60d: piece.category = joaat("specs"); break;
    case 0x872c1332: piece.category = joaat("shades"); break;
    case 0xd8ec3a1d: piece.category = joaat("hats"); break;
    case 0xd51bd063: piece.category = joaat("wraps"); break;
    case 0x55c9d860: piece.category = joaat("watches"); break;
    case 0xc6aac15f: piece.category = 0xcc2298f7; break;
    case 0x750007: piece.category = joaat("holstersleg"); break;
    }
    std::memcpy(piece.key, key, 12);
    return TRUE;
}
VH_API BOOL pedWornRemove(Ped ped, uint32_t item) {
    auto& actor = scene.actors[ped.a];
    const auto it = std::find_if(actor.worn, actor.worn + actor.count, [item](const auto& piece) { return piece.item == item; });
    if (it == actor.worn + actor.count) return FALSE;
    std::move(it + 1, actor.worn + actor.count, it);
    --actor.count;
    ++scene.removes;
    return TRUE;
}
VH_API BOOL pedWornRemoveCategories(Ped ped, const uint32_t* layers, int count) {
    if (scene.declineRemoval || count <= 0 || count > 64) return FALSE;
    auto& actor = scene.actors[ped.a];
    const int before = actor.count;
    for (int i = before - 1; i >= 0; --i) {
        auto& piece = actor.worn[i];
        if (std::find(layers, layers + count, piece.category) != layers + count) pedWornRemove(ped, piece.item);
    }
    return actor.count < before;
}
VH_API int pedBody(Ped ped, VhBodyControl* out, int cap) {
    const auto& actor = scene.actors[ped.a];
    std::copy_n(actor.shape, std::min(actor.controls, cap), out);
    return actor.controls;
}
VH_API BOOL pedBodySet(Ped ped, uint32_t id, float value) {
    auto& actor = scene.actors[ped.a];
    for (int i = 0; i < actor.controls; ++i) if (actor.shape[i].id == id) {
        ++scene.morphs;
        actor.shape[i].value = value;
        return TRUE;
    }
    return FALSE;
}

VH_API int64_t moneyGet(int i) {
    ++scene.moneyReads[i];
    return scene.balances[i];
}
VH_API BOOL moneyAdd(int i, int64_t delta) {
    ++scene.payCalls;
    scene.lastTransaction = delta;
    if (!scene.paid || i == 3 || (i > 0 && delta < 0) || (i == 2 && delta > 16777216)) return FALSE;
    if (scene.recordPayment) {
        scene.balances[i] += delta;
        if (i == 0 && scene.walletLimit && scene.balances[i] > *scene.walletLimit) scene.balances[i] = *scene.walletLimit;
    }
    return TRUE;
}
VH_API int wardrobeItems(Ped, uint32_t* items, int cap) {
    std::copy_n(scene.owned, std::min(scene.items, cap), items);
    return scene.items;
}
VH_API uint32_t itemAwardGrant(uint32_t award) {
    ++scene.awardCalls;
    if (!scene.inventoryReady || award == scene.refusedAward || scene.saving || scene.awardCount >= std::size(scene.awards)) return 0;
    if (award != scene.pendingAward) scene.awards[scene.awardCount++] = award;
    return 0x10000;
}

VH_API int itemCount(Ped actor, uint32_t item) {
    int total = int(std::count(scene.owned, scene.owned + scene.items, item));
    for (const auto& rec : scene.records) {
        if (rec.id && rec.key == item && (item != parachuteItem || rec.parent == actor.a + 1)) total += rec.quantity;
    }
    return total;
}
VH_API BOOL getMouseState(VhMouse* out) {
    ++scene.mouseReads;
    if (out->size != sizeof(VhMouse) || !scene.focused) return FALSE;
    *out = scene.mouse;
    return TRUE;
}
VH_API int createTexture(const char* path) {
    if (!scene.artwork || scene.textures >= 96) return -1;
    const auto file = std::filesystem::path(path);
    if (!std::filesystem::is_regular_file(std::filesystem::path(PENG_BOY_ASSETS) / file.parent_path().filename() / file.filename())) return -1;
    const auto name = file.stem().string();
    strcpy_s(scene.paths[scene.textures], name.c_str());
    return scene.textures++;
}
VH_API void releaseTexture(int) { ++scene.freed; }
VH_API void drawImage(int id, float x, float y, float w, float h, float) {
    if (scene.pictures >= 120) return;
    scene.image[scene.pictures] = id;
    scene.imageWidth[scene.pictures] = w;
    scene.imageHeight[scene.pictures] = h;
    scene.imageX[scene.pictures] = x + w / 2;
    scene.imageY[scene.pictures++] = y + h / 2;
}
VH_API BOOL getImageInfo(int texture, int* width, int* height, int*, int*) {
    if (texture < 0 || texture >= scene.textures) return FALSE;
    if (width) *width = 128;
    if (height) *height = std::string_view(scene.paths[texture]) == "vehicle" ? 103 : 128;
    return TRUE;
}
VH_API void drawImagePart(int id, float, float, float, float, float x, float y, float w, float h, float opacity) {
    drawImage(id, x, y, w, h, opacity);
}
VH_API void drawRect(float, float, float, float, uint32_t) {}
VH_API void drawPoly(const float*, int, uint32_t) {}
VH_API void drawText(const char* text, float x, float y, float size, uint32_t, int) {
    if (scene.labels < 80) {
        scene.captionX[scene.labels] = x;
        scene.captionY[scene.labels] = y;
        scene.captionHeight[scene.labels] = size;
        strcpy_s(scene.captions[scene.labels++], text);
    }
}
VH_API void drawGradient(float x, float y, float w, float h, uint32_t, uint32_t, int, float, float) {
    auto& bounds = scene.backdrop;
    bounds.left = std::min(bounds.left, x);
    bounds.top = std::min(bounds.top, y);
    bounds.right = std::max(bounds.right, x + w);
    bounds.bottom = std::max(bounds.bottom, y + h);
}
VH_API void drawTextFont(const char* text, float x, float y, float size, uint32_t color, int align, int) {
    drawText(text, x, y, size, color, align);
}
static std::vector<VhTextStyle> styles;
VH_API int textStyleCreate(const VhTextStyle* style) {
    if (!style || style->size != sizeof(VhTextStyle)) return -1;
    styles.push_back(*style);
    return static_cast<int>(styles.size()) - 1;
}
VH_API void drawTextStyled(const char* text, float x, float y, float, float, int id) {
    const auto& style = styles.at(id);
    drawTextFont(text, x, y, style.textSize, style.rgba, style.align, style.font);
}
VH_API float getTextWidthFont(const char* text, float size, int) { return getTextWidth(text, size); }
VH_API float getTextWidth(const char* text, float size) { return static_cast<float>(std::strlen(text)) * size * .27f; }
VH_API void blockGameInput(uint32_t flags) { scene.blocked = flags; }
VH_API void blockGameKey(int vk) { scene.blockedKey = vk; scene.withheld[vk] = true; }
VH_API int inputClaim(HMODULE, const char*, const int* keys, int count, const char*) {
    for (int i = 0; i < count; ++i) {
        scene.claimed[keys[i]] = true;
        if (keys[i] >= VK_GAMEPAD_A && keys[i] <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT) ++scene.padClaims;
    }
    return count <= 3 ? ++scene.nextClaim : 0;
}
VH_API void inputRelease(int) { ++scene.releases; }
VH_API int inputConflicts(int, char* text, int cap) {
    if (!scene.conflict) return 0;
    strcpy_s(text, cap, "Another trainer");
    return 1;
}
VH_API int inputOwnerPush(HMODULE, const char*, uint32_t flags) { scene.ownerMask = flags; return scene.owner = 51; }
VH_API BOOL inputOwnerPop(int id) { if (scene.owner == id) { scene.owner = 0; scene.ownerMask = 0; } return TRUE; }
VH_API BOOL inputOwnerIsTop(int id) { return scene.owner == id; }
VH_API int inputOwnerTop(char*, int) { return scene.owner; }
VH_API int keyToText(DWORD vk, char* text, int) { text[0] = static_cast<char>(vk); return 1; }
