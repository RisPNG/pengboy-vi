#include "transactions.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

using namespace victory;

#define REQUIRE(expr) do { if (!(expr)) { std::fprintf(stderr, "Line %d failed: %s\n", __LINE__, #expr); std::exit(1); } } while (false)

namespace {
constexpr Key cash = 0x7c407083, checking = 0x545aa73a, pay = 0xbc9403c8, spend = 0x3b8f078a;
constexpr uint64_t query = 0x120000;
uintptr_t methods[10]{};
struct Transaction {
    uintptr_t* table = methods;
    uint8_t padding[0x16c - sizeof(uintptr_t)]{};
    uint32_t changes = 0;
    int64_t amount = 0;
    Key reason = 0;
} pending;
static_assert(offsetof(Transaction, changes) == 0x16c);

int64_t balance = 0;
int starts = 0, commits = 0, aborts = 0, destroyed = 0, released = 0, freed = 0;
int64_t available = Balance::maximum, perSlot = 250000000;
uint32_t reject = 0;
bool offline = false, missingId = false, rejectCommit = false;

uint8_t find(uint64_t source, Key key, int64_t amount, SlotList* list, const void* account, void* filter) {
    REQUIRE(source == query && key == cash && account == &checking && !filter);
    REQUIRE(list->data == list->own && list->capacity == 4 && !list->count);
    if (offline) return 0;
    auto remaining = std::min(available, amount);
    if (remaining > 4 * perSlot) {
        list->data = new InventorySlot[6]{};
        list->capacity = 6;
    }
    while (remaining > 0 && list->count < list->capacity) {
        auto& entry = list->data[list->count++];
        entry.amount = std::min(remaining, perSlot);
        entry.slot = list->count;
        if (!missingId) {
            entry.container[0] = 10;
            entry.container[1] = 12;
            entry.instance[0] = list->count;
        }
        remaining -= entry.amount;
    }
    return 1;
}
}

int main() {
    REQUIRE(changeChecking(100) == BankResult::Unsupported);
    const Guid empty{};
    InventoryTransaction bank;
    bank.query = query;
    bank.emptyId = &empty;
    bank.deposits = bank.withdrawals = find;
    bank.freeSlots = [](void* data) {
        delete[] static_cast<InventorySlot*>(data);
        ++freed;
    };
    bank.begin = [](uint64_t source, Key reason, uint8_t flags, uint32_t option) {
        REQUIRE(source == query && !flags && !option);
        ++starts;
        pending = {};
        pending.reason = reason;
        return reinterpret_cast<uint64_t>(&pending);
    };
    bank.make = [](void* change, Key key, int64_t amount, const InventorySlot* entry, Key slot, uint8_t extra, Key reason,
                   const Guid* identifier, uint64_t argument, uint8_t create) {
        REQUIRE(key == cash && slot == entry->slot && amount == entry->amount && amount > 0 && reason == pay);
        REQUIRE(!extra && !argument && create && *identifier == Guid{});
        std::memcpy(change, &amount, sizeof amount);
    };
    bank.add = [](uint64_t handle, void* change, uint8_t flags) {
        REQUIRE(handle == reinterpret_cast<uint64_t>(&pending) && pending.reason == pay && !flags);
        if (pending.changes + 1 == reject) return;
        int64_t amount = 0;
        std::memcpy(&amount, change, sizeof amount);
        pending.amount += amount;
        ++pending.changes;
    };
    bank.release = [](void*) { ++released; };
    bank.remove = [](uint64_t handle, Withdrawal* part, uint8_t flags) -> uint8_t {
        REQUIRE(handle == reinterpret_cast<uint64_t>(&pending) && pending.reason == spend && !flags);
        REQUIRE(part->reason == spend && part->item == cash && part->amount > 0 && part->instance[0] == pending.changes + 1);
        if (pending.changes + 1 == reject) return 0;
        pending.amount -= part->amount;
        ++pending.changes;
        return 1;
    };
    bank.commit = [](uint64_t source, uint32_t* id, uint64_t* handle) {
        REQUIRE(source == query && *handle == reinterpret_cast<uint64_t>(&pending) && pending.changes && !*id);
        ++commits;
        if (!rejectCommit) {
            balance += pending.amount;
            *id = 42;
        }
        *handle = 0;
    };
    methods[9] = reinterpret_cast<uintptr_t>(+[](uint64_t handle) {
        REQUIRE(handle == reinterpret_cast<uint64_t>(&pending));
        ++aborts;
    });
    methods[3] = reinterpret_cast<uintptr_t>(+[](uint64_t handle, uint32_t destroy) {
        REQUIRE(handle == reinterpret_cast<uint64_t>(&pending) && destroy == 1 && aborts == destroyed + 1);
        ++destroyed;
    });

    REQUIRE(bank.transfer(50, nullptr) == BankResult::NotReady);
    REQUIRE(bank.transfer(0, &checking) == BankResult::Declined);
    REQUIRE(bank.transfer(int64_t{Balance::maximum} + 1, &checking) == BankResult::Declined);
    REQUIRE(bank.transfer(INT64_MIN, &checking) == BankResult::Declined);
    offline = true;
    REQUIRE(bank.transfer(90000, &checking) == BankResult::NotReady);
    offline = false;
    missingId = true;
    REQUIRE(bank.transfer(500, &checking) == BankResult::Declined);
    REQUIRE(bank.transfer(-500, &checking) == BankResult::Declined);
    missingId = false;
    available = 42;
    REQUIRE(bank.transfer(43, &checking) == BankResult::Declined);
    REQUIRE(bank.transfer(-43, &checking) == BankResult::Declined);
    REQUIRE(!starts && !balance);
    available = Balance::maximum;
    REQUIRE(bank.transfer(Balance::maximum, &checking) == BankResult::Submitted);
    REQUIRE(balance == Balance::maximum && commits == 1 && pending.changes == 4 && released == 4);
    reject = 2;
    REQUIRE(bank.transfer(-Balance::maximum, &checking) == BankResult::Declined);
    REQUIRE(balance == Balance::maximum && commits == 1 && aborts == 1 && destroyed == 1);
    reject = 0;
    perSlot = 180000000;
    REQUIRE(bank.transfer(-Balance::maximum, &checking) == BankResult::Submitted);
    REQUIRE(!balance && pending.changes == 6 && commits == 2 && freed == 1);
    reject = 3;
    REQUIRE(bank.transfer(Balance::maximum, &checking) == BankResult::Declined);
    REQUIRE(!balance && commits == 2 && aborts == 2 && destroyed == 2 && released == 7 && freed == 2);
    reject = 0;
    rejectCommit = true;
    REQUIRE(bank.transfer(250, &checking) == BankResult::Declined && !balance && commits == 3);
    rejectCommit = false;
    REQUIRE(bank.transfer(250, &checking) == BankResult::Submitted && balance == 250);
    REQUIRE(bank.transfer(-1, &checking) == BankResult::Submitted && balance == 249);
    REQUIRE(starts == commits + destroyed);
}
