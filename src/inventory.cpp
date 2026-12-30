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

struct CurrencySlot {
    int64_t capacity;
    Key key;
    uint32_t reserved;
};
static_assert(sizeof(CurrencySlot) == 16);

constexpr struct {
    Key key;
    int64_t normal, raised;
} cashSlots[] = {
    {0xf8248dc6, 20000, Balance::maximum},
    {0x5a709045, 5000, 250000000},
    {0x006854cf, 15000, 250000000},
    {0x81cc2559, 85000, 250000000},
    {0x3f3827b5, 100000, 250000000},
    {0x9e5f7b71, 400000, 250000000},
    {0x33aff5cf, 1500000, 250000000}
};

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

void Runtime::changeInventory(const Job& job, ParachuteMode policy) {
    const bool maintainParachute = policy != StoryParachute;
    const bool weapon = job.type == JobType::GiveWeapon || job.type == JobType::RemoveWeapon;
    const bool armor = job.type == JobType::WearArmor || job.type == JobType::RemoveArmor;
    const bool remove = job.type == JobType::RemoveWeapon || job.type == JobType::RemoveItem || job.type == JobType::RemoveArmor;
    const auto key = armor ? vests[job.lead] : static_cast<Key>(job.key);
    const auto list = weapon ? catalog::weapons : catalog::items;
    const auto choice = std::ranges::find(list, key, &Choice::key);
    if (!armor && choice == list.end()) return;
    if (!maintainParachute && key == parachuteItem && profile.parachute != StoryParachute)
        return tell("Set Player > Parachute to Story for manual changes.");
    if (closet.running) return tell("Stop wardrobe changes before editing inventory.");
    if (maintainParachute) nextParachute = now + 15000;
    const std::string name = armor ? "Body armor" : choice->name;
    const auto revision = inventoryRevision;
    const auto active = [&] {
        return inventoryRevision == revision && ready && !saving && player == job.actor && lead == job.lead &&
            (!maintainParachute || parachutePolicy() == policy);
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
        const int attempts = maintainParachute ? 1 : 2;
        for (int attempt = 0; attempt < attempts; ++attempt) {
            if (attempt) {
                if (itemCount(job.actor, key) == before) giveItem(job.actor, key, quantity);
                if (!active()) return;
            } else if (result == 3) continue;
            for (int frame = 0; frame < 45; ++frame) {
                const int count = itemCount(job.actor, key);
                if (count > before) {
                    if (maintainParachute) nextParachute = now + 500;
                    else tell(std::format("{} +{} / Now carrying {}", name, count - before, count));
                    return;
                }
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
                if (maintainParachute && (PED::GET_PED_PARACHUTE_STATE(job.actor) >= 0 || ENTITY::IS_ENTITY_IN_AIR(job.actor))) return;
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
            if (count >= 0 && count < before) {
                if (maintainParachute) nextParachute = now + 500;
                else tell(std::format("{} removed {} / {} left", name, before - count, count));
                return;
            }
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

void MoneyLimits::sync(bool enable, uint64_t now) {
    if (enable && now < next) return;
    wallet = checking = false;
    next = enable ? now + 100 : 0;
    if (!enable && !changed) return;
    if (!catalog) {
        int matches = 0;
        const auto site = static_cast<const uint8_t*>(patternFind(
            "8B 56 38 48 8B 0D ? ? ? ? E8 ? ? ? ? 48 85 C0 0F 84 65 01 00 00 8B 50 08 44 8B 40 10", &matches));
        int32_t offset = 0;
        if (matches != 1 || !site || !memRead(site + 6, &offset, sizeof offset)) {
            next = now + 10000;
            return;
        }
        catalog = reinterpret_cast<uintptr_t>(site + 10) + offset;
    }
    uintptr_t manager = 0, items = 0;
    uint16_t count = 0;
    if (!memRead(reinterpret_cast<void*>(catalog), &manager, sizeof manager) || !manager ||
        !memRead(reinterpret_cast<void*>(manager + 0x58), &items, sizeof items) || !items ||
        !memRead(reinterpret_cast<void*>(manager + 0x60), &count, sizeof count)) return;
    constexpr Key cash = 0x7c407083;
    size_t low = 0, high = count;
    while (low < high) {
        const size_t mid = low + (high - low) / 2;
        Key key = 0;
        if (!memRead(reinterpret_cast<void*>(items + mid * 0x68), &key, sizeof key)) return;
        if (key < cash) low = mid + 1;
        else high = mid;
    }
    struct Item {
        Key key;
        uint8_t padding[12];
        Key kind;
        uint8_t attributes[52];
        uintptr_t slots;
        uint16_t count, capacity;
    } item{};
    static_assert(offsetof(Item, slots) == 0x48 && offsetof(Item, count) == 0x50);
    if (low >= count || !memRead(reinterpret_cast<void*>(items + low * 0x68), &item, sizeof item) ||
        item.key != cash || item.kind != cash || !item.slots || !item.count || item.count > item.capacity) return;
    if (table != item.slots) {
        table = item.slots;
        changed = 0;
    }
    CurrencySlot rows[64]{};
    if (item.count > std::size(rows) || !memRead(reinterpret_cast<void*>(table), rows, item.count * sizeof(CurrencySlot))) return;
    unsigned available = 0;
    for (size_t i = 0; i < item.count; ++i) {
        const auto& row = rows[i];
        const auto it = std::ranges::find_if(cashSlots, [&](const auto& rule) { return rule.key == row.key; });
        if (it == std::end(cashSlots)) continue;
        const auto bit = 1u << (it - cashSlots);
        if (!enable && !(changed & bit)) continue;
        const auto wanted = enable ? it->raised : it->normal;
        if (row.capacity != wanted) {
            if (row.capacity != (enable ? it->normal : it->raised)) {
                changed &= ~bit;
                continue;
            }
            auto* slot = reinterpret_cast<void*>(table + i * sizeof(CurrencySlot));
            CurrencySlot current{};
            if (!memRead(slot, &current, sizeof current) || current.key != row.key || current.capacity != row.capacity ||
                !memWrite(slot, &wanted, sizeof wanted)) continue;
            if (enable) changed |= bit;
        }
        if (!enable) changed &= ~bit;
        else available |= bit;
    }
    constexpr unsigned bankSlots = (1u << std::size(cashSlots)) - 2;
    wallet = (available & 1u) != 0;
    checking = (available & bankSlots) == bankSlots;
    if (wallet && checking) next = now + 1000;
}

void Runtime::requestMoney(int account) {
    if (std::ranges::find(moneyAccounts, account) == moneyAccounts.end()) return;
    if (!ready || saving) return tell("Wait until your character is ready.");
    if (account == Checking && bankFault) return tell("BuckMe transactions unavailable for this session.");
    const auto& goal = account == Pocket ? profile.cash[lead] : profile.shared[account - 1];
    if (goal.target < 0) return tell("Set a target amount first.");
    auto& state = funds[account];
    if (state.queued || state.deadline) return tell("Waiting for the last transaction.");
    state.retryAt = 0;
    state.unconfirmed = -1;
    state.requested = true;
    state.waitUntil = now + 5000;
    state.status = "Queued";
    nextMoney = 0;
}

void Runtime::economy() {
    if (now < nextMoney) return;
    nextMoney = now + 1000;
    for (const auto i : moneyAccounts) {
        auto& state = funds[i];
        const auto& goal = i == Pocket ? profile.cash[lead] : profile.shared[i - 1];
        auto& restored = i == Pocket ? walletRestored[lead] : checkingRestored;
        const bool active = goal.target >= 0 && (goal.hold || state.requested || (goal.restore && !restored));
        if (!blocked && !active && !state.deadline) continue;
        const auto actual = state.balance = moneyGet(i);
        if (state.deadline) {
            if (actual == state.expected) {
                state.deadline = 0;
                state.unconfirmed = -1;
                state.status = "Verified";
                if (state.requested) tell(std::format("{} verified at {} dollars.", accounts[i], actual));
                state.requested = false;
                if (goal.restore) restored = true;
                continue;
            }
            if (now < state.deadline) {
                nextMoney = now + 250;
                continue;
            }
            state.deadline = 0;
            state.status = "Unconfirmed";
            if (state.requested) tell(std::format("{} change unconfirmed. Check the balance before retrying.", accounts[i]));
            state.requested = false;
            state.retryAt = now + 2000;
        }
        if (!active || state.queued || state.retryAt > now) continue;
        if (actual < 0) {
            state.status = "Unavailable";
            if (state.requested) tell("Can't read this account yet.");
            state.requested = false;
            continue;
        }
        const bool needsLimit = (i == Pocket && goal.target > cashSlots[0].normal) ||
            (i == Checking && goal.target > cashSlots[1].normal);
        if (needsLimit && !profile.noMoneyLimit) {
            profile.noMoneyLimit = true;
            dirty = true;
            moneyLimits.sync(true, now);
        }
        if (actual == goal.target) {
            state.status = "Matched";
            if (state.requested) tell("Already at that balance.");
            state.requested = false;
            state.unconfirmed = -1;
            if (goal.restore) restored = true;
            continue;
        }
        if (actual == state.unconfirmed || (i == Checking && bankFault)) continue;
        if (needsLimit && goal.target > actual && !(i == Pocket ? moneyLimits.wallet : moneyLimits.checking)) {
            state.status = "Waiting for limits";
            if (state.requested && now >= state.waitUntil) {
                state.status = "Limits unavailable";
                tell("Could not raise this account's limit. No money changed.");
                state.requested = false;
            }
            continue;
        }
        if (jobs.size() < 3 && !closet.running) {
            state.queued = true;
            enqueue(JobType::Money, i);
        }
    }
}

void Runtime::pay(const Job& job) {
    const auto which = static_cast<int>(job.key);
    if (std::ranges::find(moneyAccounts, which) == moneyAccounts.end()) return;
    const auto& goal = which == Pocket ? profile.cash[job.lead] : profile.shared[which - 1];
    auto& state = funds[which];
    state.queued = false;
    const bool restored = which == Pocket ? walletRestored[job.lead] : checkingRestored;
    if (goal.target < 0 || (!goal.hold && !state.requested && (!goal.restore || restored))) return;
    const auto before = moneyGet(which);
    if (before < 0 || before == goal.target) {
        nextMoney = 0;
        return;
    }
    const auto revision = inventoryRevision;
    const auto amount = goal.target - before;
    state.queued = true;
    const auto result = which == Checking ? changeChecking(amount) :
        moneyAdd(which, amount) ? BankResult::Submitted : BankResult::Declined;
    if (inventoryRevision != revision || player != job.actor || lead != job.lead) return;
    state.queued = false;
    if (result != BankResult::Submitted) {
        bankFault |= result == BankResult::Fault || result == BankResult::Unsupported;
        state.status = result == BankResult::NotReady ? "Waiting for account" : bankFault && which == Checking ? "Unavailable" : "Declined";
        if (state.requested) {
            if (result == BankResult::NotReady) tell("BuckMe is unavailable. Open checking in the story first.");
            else if (bankFault && which == Checking) tell("BuckMe transactions unavailable for this session.");
            else tell(std::format("{} declined the transaction.", accounts[which]));
        }
        state.requested = false;
        state.retryAt = now + 5000;
        return;
    }
    state.status = "Checking";
    state.expected = goal.target;
    state.unconfirmed = before;
    state.deadline = now + 4800;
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
    if (modShop.running) return tell("Wait for vehicle mods to finish.");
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
    if (closet.items.empty()) return tell(action == WardrobeAction::Salon ? "You already have all matching styles." :
        "Wardrobe complete. Open Found accessories for hats and glasses.");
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
