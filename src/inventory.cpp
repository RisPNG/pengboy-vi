#include "game.hpp"

#include <algorithm>
#include <format>
#include <unordered_set>

namespace victory {

namespace {
struct alignas(16) Record {
    Guid guid{};
    Key item = 0;
    Guid parent{};
    Key slot = 0;
    uint8_t equipped = 0, padding[7]{};
    uint64_t quantity = 0;
    uint32_t children = 0;
    uint8_t tail[68]{};
};
static_assert(sizeof(Record) == 128 && offsetof(Record, quantity) == 0x30 && offsetof(Record, children) == 0x38);
constexpr Key wardrobe = 0x350bcc77, character = 0x4f31c2d3;
constexpr Key characterSlots[] = {0xd07c7f8d, 0xdea71bfa};
constexpr Key bodies[] = {0x28b9713f, 0xf31883a7};
constexpr Key vests[] = {0x63eebfa8, 0xaa9decef};

struct Storage {
    Record root, owner, closet;

    bool open(int inventory, int lead, bool needWardrobe) {
        alignas(16) Guid zero{}, guid{};
        if (inventory == -1) return false;
        const auto parent = reinterpret_cast<Any>(zero.data());
        const auto start = reinterpret_cast<Any>(guid.data());
        if (!INVENTORY::INVENTORY_GET_GUID_FROM_ITEMID(inventory, parent, wardrobe, 0x3dabbfa7, start) &&
            !INVENTORY::INVENTORY_GET_GUID_FROM_ITEMID(inventory, parent, 0x7c407083, 0xf8248dc6, start)) return false;
        for (int i = 0; i < 8; ++i) {
            root = {};
            if (!INVENTORY::INVENTORY_GET_INVENTORY_ITEM(inventory, reinterpret_cast<Any>(guid.data()),
                reinterpret_cast<Any>(&root), FALSE)) return false;
            if (root.parent == zero) break;
            guid = root.parent;
        }
        if (root.parent != zero) return false;
        for (uint32_t i = 0; i < root.children && i < 64; ++i) {
            owner = {};
            if (!INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD(inventory, reinterpret_cast<Any>(&root), i,
                reinterpret_cast<Any>(&owner)) || owner.item != character) continue;
            if (owner.slot == characterSlots[1 - lead]) continue;
            if (!needWardrobe && owner.slot == characterSlots[lead]) return true;
            for (uint32_t j = 0; j < owner.children && j < 256; ++j) {
                closet = {};
                if (!INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD(inventory, reinterpret_cast<Any>(&owner), j,
                    reinterpret_cast<Any>(&closet)) || closet.item != wardrobe) continue;
                for (uint32_t k = 0; k < closet.children && k < 8192; ++k) {
                    Record piece;
                    if (k && k % 160 == 0) scriptWait(0);
                    if (!INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD(inventory, reinterpret_cast<Any>(&closet), k,
                        reinterpret_cast<Any>(&piece))) continue;
                    if (piece.item == bodies[lead]) return true;
                    if (piece.item == bodies[1 - lead]) break;
                }
                break;
            }
        }
        return false;
    }

    std::optional<Record> find(int inventory, Key key, JobType action) const {
        const bool armor = action == JobType::WearArmor || action == JobType::RemoveArmor;
        std::vector<Record> pending;
        if (action == JobType::RemoveItem) pending.push_back(root);
        pending.push_back(armor ? closet : owner);
        size_t scanned = 0;
        while (!pending.empty()) {
            const Record parent = pending.back();
            pending.pop_back();
            for (uint32_t i = 0; i < parent.children && ++scanned <= 16384; ++i) {
                if (scanned % 160 == 0) scriptWait(0);
                Record item;
                if (!INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD(inventory, reinterpret_cast<Any>(&parent), i,
                    reinterpret_cast<Any>(&item))) continue;
                if (item.item == key && item.guid != Guid{}) return item;
                if (!armor && item.children && item.item != wardrobe && item.item != character)
                    pending.push_back(item);
            }
        }
        return {};
    }
};
}

void Runtime::changeInventory(const Job& job) {
    const bool weapon = job.type == JobType::GiveWeapon || job.type == JobType::RemoveWeapon;
    const bool armor = job.type == JobType::WearArmor || job.type == JobType::RemoveArmor;
    const bool remove = job.type == JobType::RemoveWeapon || job.type == JobType::RemoveItem || job.type == JobType::RemoveArmor;
    const auto key = armor ? vests[job.lead] : static_cast<Key>(job.key);
    const auto list = weapon ? catalog::weapons : catalog::items;
    const auto choice = std::ranges::find(list, key, &Choice::key);
    if (!armor && choice == list.end()) return;
    if (closet.running) return tell("Stop wardrobe changes before editing inventory.");
    const std::string name = armor ? "Body armor" : choice->name;
    const auto revision = inventoryRevision;
    const auto active = [&] {
        return inventoryRevision == revision && ready && !saving && player == job.actor && lead == job.lead;
    };
    if (job.type == JobType::GiveWeapon) {
        const bool received = giveWeapon(job.actor, key) != FALSE;
        if (active()) tell((received ? "Received " : "Game declined ") + name);
        return;
    }
    const int before = itemCount(job.actor, key);
    if (before < 0) return tell("Inventory is unavailable.");
    if (job.type == JobType::GiveItem) {
        const auto group = std::string_view(choice->group);
        int quantity = group == "Health & Boosts" || group == "Food & Drink" || group == "Supplies & Salvage" ?
            std::clamp(job.quantity, 1, Profile::maxQuantity) : 1;
        constexpr std::pair<Key, int> limits[] = {
            {0x2d06662e, 5}, {0x11b52f05, 3}, {0x3c9c3511, 40}, {0x2c9435b6, 3}, {0xdbeca8c0, 3}
        };
        for (const auto& [id, limit] : limits) if (id == key) quantity = std::min(quantity, limit - before);
        if (quantity <= 0) return tell(name + " is already at its carry limit.");
        std::array<Key, Profile::maxQuantity> items;
        std::fill_n(items.begin(), quantity, key);
        const int result = addInventoryItems(job.actor, items.data(), quantity);
        if (result != 0 && result != 3) return tell("Inventory transaction unavailable. Nothing added.");
        for (int attempt = 0; attempt < 2; ++attempt) {
            if (attempt) {
                if (itemCount(job.actor, key) == before) giveItem(job.actor, key, quantity);
                if (!active()) return;
            } else if (result == 3) continue;
            for (int frame = 0; frame < 45; ++frame) {
                const int count = itemCount(job.actor, key);
                if (count > before) return tell(std::format("{} +{} / Now carrying {}", name, count - before, count));
                scriptWait(0);
                if (!active()) return;
            }
        }
        return tell(name + " unchanged. The slot may be full or restricted by the story.");
    }
    const int inventory = INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(job.actor);
    Storage storage;
    if (armor && !remove) {
        PED::_0x3A50383585BB93AA(job.actor, static_cast<int>(joaat("standard_player_armour")));
        for (int i = 0; i < 30 && PED::VI_GET_PED_VITAL_MAX(job.actor, 1) <= 0.f; ++i) {
            scriptWait(0);
            if (!active()) return;
        }
    }
    if (!armor || remove || PED::VI_GET_PED_VITAL_MAX(job.actor, 1) <= 0.f) {
        if (!storage.open(inventory, job.lead, armor)) return tell("Could not identify this character's inventory.");
        if (!active()) return;
        auto record = storage.find(inventory, key, job.type);
        if (!active()) return;
        if (armor && !remove && !record) {
            if (addInventoryItems(job.actor, &key, 1) != 0) return tell("The game declined the vest.");
            for (int frame = 0; frame < 60 && !record; ++frame) {
                scriptWait(0);
                if (!active()) return;
                if (frame % 6 == 0 && itemCount(job.actor, key) > before && storage.open(inventory, job.lead, armor))
                    record = storage.find(inventory, key, job.type);
            }
        }
        if (!active()) return;
        if (job.type == JobType::RemoveArmor && (!record || !record->equipped)) {
            if (PED::VI_GET_PED_VITAL(job.actor, 1) <= 0.f) return tell("No body armor to remove.");
            PED::VI_SET_PED_VITAL(job.actor, 0.f, 1);
            scriptWait(0);
            if (active()) tell(PED::VI_GET_PED_VITAL(job.actor, 1) <= 0.f ? "Armor protection cleared." : "Could not clear armor protection.");
            return;
        }
        if (!record) return tell(name + " not found for this character.");
        const auto guid = reinterpret_cast<Any>(record->guid.data());
        if (armor) {
            INVENTORY::_INVENTORY_EQUIP_ITEM_WITH_GUID(inventory, guid, !remove, 0);
        } else {
            uint64_t left = weapon ? 1 : record->quantity;
            while (left) {
                WEAPON::_REMOVE_WEAPON_FROM_PED_BY_GUID(job.actor, guid, 0x8f86de4f);
                const auto submitted = left;
                for (int frame = 0; frame < 60; ++frame) {
                    scriptWait(0);
                    if (!active()) return;
                    Record current;
                    if (!INVENTORY::INVENTORY_GET_INVENTORY_ITEM(inventory, guid, reinterpret_cast<Any>(&current), FALSE)) {
                        left = 0;
                        break;
                    }
                    if (current.guid != record->guid || current.parent != record->parent || current.item != key ||
                        current.slot != record->slot || current.quantity > submitted)
                        return tell(name + " changed during removal. Stopped.");
                    if (current.quantity < submitted) {
                        left = current.quantity;
                        break;
                    }
                }
                if (left == submitted || weapon) break;
            }
            const int count = itemCount(job.actor, key);
            if (count >= 0 && count < before)
                return tell(std::format("{} removed {} / {} left", name, before - count, count));
            return tell("Removal not confirmed for " + name + ".");
        }
    }
    for (int frame = 0; frame < 300; ++frame) {
        scriptWait(0);
        if (!active()) return;
        const float capacity = PED::VI_GET_PED_VITAL_MAX(job.actor, 1);
        if (remove) {
            if (capacity == 0.f && frame >= 2) return tell("Body armor off. The vest stays in your wardrobe.");
        } else if (capacity > 0.f) {
            if (PED::VI_GET_PED_VITAL(job.actor, 1) >= capacity)
                return tell(std::format("Body armor full / {:.0f}", capacity));
            PED::VI_SET_PED_VITAL(job.actor, capacity, 1);
        }
    }
    tell("The game did not confirm the armor change.");
}

void Runtime::requestMoney(int account) {
    if (account < Pocket || account >= Savings) return tell("Family Savings is read-only.");
    if (!ready || saving) return tell("Wait until your character is ready.");
    const auto& goal = account == Pocket ? profile.cash[lead] : profile.shared[account - 1];
    if (goal.target < 0) return tell("Set a target amount first.");
    if (awaiting[account] || deadline[account]) return tell("Waiting for the last transaction.");
    retryAccount[account] = 0;
    requestedMoney[account] = true;
    bankState[account] = "Queued";
    nextMoney = 0;
}

void Runtime::economy() {
    if (now < nextMoney) return;
    nextMoney = now + 1000;
    for (int i = Pocket; i < Accounts; ++i) {
        auto& goal = i == Pocket ? profile.cash[lead] : profile.shared[i - 1];
        const bool active = i != Savings && goal.target >= 0 && (goal.hold || requestedMoney[i]);
        if (!blocked && !active && !deadline[i]) continue;
        const int64_t actual = moneyGet(i);
        balances[i] = actual;
        if (deadline[i]) {
            if (actual == expected[i]) {
                deadline[i] = 0;
                if (actual == goal.target) {
                    bankState[i] = "Verified";
                    if (requestedMoney[i]) tell(std::format("{} verified at {} dollars.", accounts[i], actual));
                    requestedMoney[i] = false;
                }
            } else if (now >= deadline[i]) {
                deadline[i] = 0;
                requestedMoney[i] = false;
                if (goal.hold) {
                    goal.hold = false;
                    dirty = true;
                }
                bankState[i] = "Unconfirmed";
                tell(std::format("{} did not reach the expected balance. Stopped.", accounts[i]));
                continue;
            } else {
                nextMoney = now + 250;
                continue;
            }
        }
        if (!active || awaiting[i] || retryAccount[i] > now) continue;
        if (actual < 0) {
            bankState[i] = "Unavailable";
            if (requestedMoney[i]) tell("Can't read this account yet.");
            requestedMoney[i] = false;
        } else if (actual == goal.target || (i != Pocket && actual > goal.target)) {
            bankState[i] = actual == goal.target ? "Matched" : "Above floor";
            if (requestedMoney[i]) tell(actual == goal.target ? "Already at that balance." : "This account only supports deposits.");
            requestedMoney[i] = false;
        } else if (jobs.size() < 3 && !closet.running) {
            awaiting[i] = true;
            enqueue(JobType::Money, i);
        }
    }
}

void Runtime::pay(const Job& job) {
    const auto which = static_cast<int>(job.key);
    if (which < Pocket || which >= Savings) return;
    auto& goal = which == Pocket ? profile.cash[job.lead] : profile.shared[which - 1];
    awaiting[which] = false;
    if (goal.target < 0 || (!goal.hold && !requestedMoney[which])) {
        requestedMoney[which] = false;
        return;
    }
    const auto before = moneyGet(which);
    if (before < 0) {
        requestedMoney[which] = false;
        return tell("Wait until the game has loaded this account.");
    }
    int64_t amount = goal.target - before;
    if (!amount || (which != Pocket && amount < 0)) {
        requestedMoney[which] = false;
        return;
    }
    if (which == Checking) amount = std::min<int64_t>(amount, 16777216);
    const auto intended = before + amount;
    awaiting[which] = true;
    const bool accepted = moneyAdd(which, amount) != FALSE;
    if (player != job.actor || lead != job.lead) return;
    awaiting[which] = false;
    if (!accepted) {
        requestedMoney[which] = false;
        if (goal.hold) {
            goal.hold = false;
            dirty = true;
        }
        bankState[which] = "Declined";
        return tell(std::format("{} declined the transaction. Check story limits.", accounts[which]));
    }
    bankState[which] = "Checking";
    expected[which] = intended;
    deadline[which] = now + 4800;
    retryAccount[which] = now + 750;
    nextMoney = now + 250;
}

bool WardrobeRun::protectOutfit() {
    VhWornPiece worn[192]{};
    const int count = pedWorn(actor, worn, static_cast<int>(std::size(worn)));
    if (count <= 0 || count > static_cast<int>(std::size(worn))) return false;
    for (int i = 0; i < count; ++i) protectedItems.insert(worn[i].item);
    return true;
}

void Runtime::startWardrobe(WardrobeAction action) {
    if (inventoryBusy) return tell("Wait for the inventory change to finish.");
    if (!ready || saving) return tell("Wait for free roam and for saving to finish.");
    if (closet.running) return tell("Finish or stop the current wardrobe change first.");
    ++inventoryRevision;
    closet = {};
    closet.actor = player;
    closet.lead = lead;
    closet.action = action;
    if (action == WardrobeAction::RemoveUnworn) {
        if (!closet.protectOutfit()) return tell("Cannot verify the current outfit. Nothing removed.");
        closet.running = true;
        closet.result = "Checking wardrobe";
        return;
    }
    std::vector<Key> have(16384);
    const int count = wardrobeItems(player, have.data(), static_cast<int>(have.size()));
    if (count <= 0 || count > static_cast<int>(have.size())) return tell("Wardrobe unavailable. No changes.");
    std::unordered_set<Key> seen(have.begin(), have.begin() + count);
    for (const auto& item : catalog::wardrobe) {
        if (item.fit && item.fit != lead + 1) continue;
        if (action == WardrobeAction::Clothes && item.salon) continue;
        if (action == WardrobeAction::Salon && !item.salon) continue;
        if (seen.insert(item.item).second) closet.items.push_back(item.item);
    }
    if (closet.items.empty()) return tell("You already have all matching pieces.");
    closet.running = true;
    closet.result = "Starting";
    tell(std::format("{} / {} new items queued.", names[lead], closet.items.size()));
}

void Runtime::advanceWardrobe() {
    if (!closet.running || saving || !ready) return;
    if (closet.actor != player || closet.lead != lead || leadFor(player) != lead) {
        closet.running = false;
        return tell("Wardrobe stopped on character change.");
    }
    const bool remove = closet.action == WardrobeAction::RemoveUnworn;
    const int inventory = remove ? INVENTORY::_INVENTORY_GET_INVENTORY_ID_FROM_PED(player) : -1;
    Record parent;
    if (remove) {
        const auto stop = [&](const char* message) {
            closet.running = false;
            closet.result = message;
            tell(std::format("{} / {}. {} removed.", names[lead], message, closet.changed));
        };
        if (inventory == -1) return stop("Wardrobe unavailable");
        if (!closet.protectOutfit()) return stop("Cannot verify the current outfit");
        if (closet.removals.empty()) {
            const auto revision = inventoryRevision;
            Storage storage;
            const bool opened = storage.open(inventory, lead, true);
            if (revision != inventoryRevision || !closet.running || !ready || saving) return;
            if (!opened || storage.closet.children > 8192 || storage.closet.guid == Guid{}) return stop("Wardrobe unavailable");
            std::unordered_set<Key> eligible;
            for (const auto& item : catalog::wardrobe) {
                if (!item.salon && (!item.fit || item.fit == lead + 1)) eligible.insert(item.item);
            }
            std::vector<OwnedGarment> plan;
            for (uint32_t k = 0; k < storage.closet.children; ++k) {
                if (k && k % 160 == 0) {
                    scriptWait(0);
                    if (revision != inventoryRevision || !closet.running || !ready || saving) return;
                }
                Record item;
                if (!INVENTORY::_INVENTORY_GET_INVENTORY_ITEM_CHILD(inventory, reinterpret_cast<Any>(&storage.closet), k,
                    reinterpret_cast<Any>(&item))) return stop("Wardrobe changed");
                if (!eligible.contains(item.item) || item.parent != storage.closet.guid || item.guid == Guid{} ||
                    item.children || item.equipped || closet.protectedItems.contains(item.item)) continue;
                plan.push_back({item.guid, item.item});
            }
            if (plan.empty()) return stop("No unworn clothing");
            closet.removals = std::move(plan);
            closet.parent = storage.closet.guid;
            closet.next = now + 2500;
            closet.result = std::format("{} queued", closet.removals.size());
            return tell(std::format("{} / {} clothing items queued. Choose Stop wardrobe changes to cancel.", names[lead], closet.removals.size()));
        }
        if (!INVENTORY::INVENTORY_GET_INVENTORY_ITEM(inventory, reinterpret_cast<Any>(closet.parent.data()),
            reinterpret_cast<Any>(&parent), FALSE) || parent.item != wardrobe || parent.guid != closet.parent)
            return stop("Wardrobe changed");
    }
    const auto count = remove ? closet.removals.size() : closet.items.size();
    if (closet.submitted) {
        size_t confirmed = 0, attempted = 0;
        for (size_t i = closet.cursor; i < closet.cursor + closet.submitted; ++i) {
            if (remove) {
                const auto& pending = closet.removals[i];
                if (!pending.attempted) continue;
                ++attempted;
                alignas(16) const auto id = pending.guid;
                Record item;
                if (!INVENTORY::INVENTORY_GET_INVENTORY_ITEM(inventory, reinterpret_cast<Any>(id.data()),
                    reinterpret_cast<Any>(&item), FALSE)) ++confirmed;
            } else {
                ++attempted;
                if (itemCount(player, closet.items[i]) > 0) ++confirmed;
            }
        }
        if (remove) confirmed = std::min<size_t>(confirmed, closet.before > parent.children ? closet.before - parent.children : 0);
        if (confirmed != attempted && ++closet.retries < 4) {
            closet.next = now + 300;
            return;
        }
        closet.changed += confirmed;
        closet.failed += closet.submitted - confirmed;
        closet.cursor += closet.submitted;
        closet.retries = 0;
        closet.submitted = 0;
        closet.result = std::format("{} {}, {} skipped", closet.changed, remove ? "removed" : "added", closet.failed);
        if (closet.cursor == count || (!remove && !confirmed && closet.failed >= 48)) {
            closet.running = false;
            return tell(std::format("{} / {}. Checked {} items.", names[lead], closet.result, closet.cursor));
        }
    }
    const size_t batch = std::min<size_t>(Profile::maxQuantity, count - closet.cursor);
    if (remove) {
        closet.before = parent.children;
        for (size_t i = closet.cursor; i < closet.cursor + batch; ++i) {
            auto& pending = closet.removals[i];
            alignas(16) const auto id = pending.guid;
            const auto guid = reinterpret_cast<Any>(id.data());
            Record item;
            if (!INVENTORY::INVENTORY_GET_INVENTORY_ITEM(inventory, guid, reinterpret_cast<Any>(&item), FALSE) ||
                item.guid != id || item.parent != closet.parent || item.item != pending.item || item.children ||
                item.equipped || closet.protectedItems.contains(item.item)) continue;
            pending.attempted = true;
            WEAPON::_REMOVE_WEAPON_FROM_PED_BY_GUID(closet.actor, guid, 0x8f86de4f);
        }
        closet.submitted = batch;
        closet.next = now + 150;
        return;
    }
    const auto outcome = addInventoryItems(player, closet.items.data() + closet.cursor, static_cast<int>(batch));
    if (outcome == 1 && ++closet.retries < 10) {
        closet.next = now + 450;
        return;
    }
    if (outcome != 0) {
        closet.running = false;
        closet.result = outcome < 0 ? "Build unsupported" : "Game declined";
        return tell(std::format("Stopped after {} verified items. {}.", closet.changed, closet.result));
    }
    closet.submitted = batch;
    closet.next = now + 300;
    closet.retries = 0;
}
}
