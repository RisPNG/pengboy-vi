#include "profile.hpp"

#include <windows.h>
#include <algorithm>
#include <charconv>
#include <cmath>
#include <format>
#include <fstream>
#include <sstream>

namespace victory {
namespace {
using Fields = std::map<std::string, std::string>;

Fields readProfile(const std::filesystem::path& path) {
    std::ifstream file(path);
    Fields result;
    std::string line;
    while (std::getline(file, line)) {
        const auto at = line.find('=');
        if (at == std::string::npos || !at || line.front() == '#' || line.front() == ';') continue;
        auto key = line.substr(0, at);
        auto value = line.substr(at + 1);
        for (const auto lead : names) {
            const std::string prefix = std::string(lead) + ".";
            if (key.starts_with(prefix + "slot.")) key.replace(prefix.size(), 5, "looks.1.");
            else if (key.starts_with(prefix + "outfit.")) key.replace(prefix.size(), 7, "looks.2.");
            if (key.starts_with("bind.")) {
                if (value == prefix + "load") value = prefix + "looks.1.look";
                if (value == prefix + "load.clothing") value = prefix + "looks.2.all";
            }
        }
        result[std::move(key)] = std::move(value);
    }
    return result;
}

template<typename T>
bool parse(const std::string_view text, T& value, int radix = 10) {
    T n{};
    const auto end = text.data() + text.size();
    const auto r = std::from_chars(text.data(), end, n, radix);
    if (r.ec != std::errc{} || r.ptr != end) return false;
    value = n;
    return true;
}

void appearances(auto& p, auto visit) {
    for (int who = 0; who < Leads; ++who) {
        const std::string prefix = std::string(names[who]) + ".";
        visit(who, prefix, p.looks[who]);
        for (size_t i = 0; i < p.savedLooks[who].size(); ++i) {
            auto& slot = p.savedLooks[who][i];
            if (slot) visit(who, std::format("{}looks.{}.", prefix, i + 1), slot->look);
        }
    }
}

template<typename Visit>
void preferences(Profile& p, Visit visit) {
    for (const auto& toggle : switches) visit(toggle.id, p.*toggle.enabled, 0, 1);
    visit("menu.x", p.menu.x, -100 * MenuPosition::scale, 100 * MenuPosition::scale);
    visit("menu.y", p.menu.y, -100 * MenuPosition::scale, 100 * MenuPosition::scale);
    visit("moveMeters", p.moveMeters, 1, Profile::maxMeters);
    visit("itemQuantity", p.itemQuantity, 1, Profile::maxQuantity);
    visit("parachute", p.parachute, StoryParachute, ParachuteModes - 1);
    visit("speedUnit", p.speedUnit, 0, 2);
    visit("speedCorner", p.speedCorner, 0, 3);
    visit("locationBanner", p.locationBanner, OriginalBanners, LocationModes - 1);
    visit("locationName", p.locationName, OriginalBanners, LocationModes - 1);
    visit("bothLeads", p.bothLeads, 0, 1);
    visit("wanted", p.wanted, 0, 6);
    visit("wanted.lock", p.wantedLock, WantedOff, Hard);
    visit("relationship", p.relationship, 0, 1);
    visit("points", p.points, 0, 100);
    visit("effect", p.effect, 0, Effects - 1);
    visit("bulletMultiplier", p.bulletMultiplier, 1, Profile::maxMultiplier);
    visit("delay", p.delay, 100, 2000);
    visit("distance", p.distance, 3, 100);
    visit("clock", p.clock, 0, Local);
    visit("minute", p.minute, 0, 1439);
    for (int i = 0; i < Leads; ++i) {
        const std::string prefix = std::string(names[i]) + ".";
        visit(prefix + "professional", p.professional[i], 0, 1);
        visit(prefix + "temper", p.temper[i], 0, static_cast<int>(std::size(tempers)) - 1);
        visit(prefix + "cash", p.cash[i].target, 0, Balance::maximum);
        visit(prefix + "cash.hold", p.cash[i].hold, 0, 1);
        visit(prefix + "cash.restore", p.cash[i].restore, 0, 1);
        for (int j = 0; j < Locks; ++j) visit(prefix + "lock." + locks[j], p.looks[i].hold[j], 0, 1);
    }
    appearances(p, [&](int, const std::string& prefix, Look& look) {
        visit(prefix + "strength", look.strength, 5, 100);
        visit(prefix + "shade", look.shade, -100, 100);
        visit(prefix + "size", look.size, 100, Appearance::maxSize);
        visit(prefix + "undyed", look.undyed, 0, 1);
    });
    visit("noMoneyLimit", p.noMoneyLimit, 0, 1);
    for (int i = 1; i < Savings; ++i) {
        const std::string account = accounts[i];
        visit(account, p.shared[i - 1].target, 0, Balance::maximum);
        visit(account + (i == Checking ? ".exact" : ".hold"), p.shared[i - 1].hold, 0, 1);
        if (i == Checking) visit(account + ".restore", p.shared[i - 1].restore, 0, 1);
    }
}
}

Profile Profile::read(const std::filesystem::path& file) {
    Profile p;
    auto fields = readProfile(file);
    for (int i = 0; i < Leads; ++i) {
        for (size_t j = 0; j < p.savedLooks[i].size(); ++j) {
            const auto prefix = std::format("{}.looks.{}.", names[i], j + 1);
            if (!fields.contains(prefix + "strength")) continue;
            auto& slot = p.savedLooks[i][j].emplace();
            slot.name = fields[prefix + "name"];
            if (slot.name.empty()) slot.name = fields.contains(prefix + "clothing") ? "Previous outfit" : "Previous look";
        }
    }
    preferences(p, [&fields](const std::string& key, auto& val, int lo, int hi) {
        auto it = fields.find(key);
        int n = 0;
        if (it != fields.end() && parse(it->second, n) && n >= lo && n <= hi)
            val = static_cast<std::remove_reference_t<decltype(val)>>(n);
    });
    if (!fields.contains("locationName")) p.locationName = p.locationBanner;
    for (auto& cash : p.cash) if (cash.target < 0) cash = {};
    for (auto& account : p.shared) if (account.target < 0) account = {};
    parse(fields["vehicle"], p.vehicle, 16);
    parse(fields["weather"], p.weather, 16);
    if (std::ranges::none_of(catalog::vehicles, [&p](const Choice& c) { return p.vehicle == c.key; })) p.vehicle = 0;
    if (std::ranges::none_of(catalog::weather, [&p](const Choice& c) { return p.weather == c.key; })) p.weather = 0;
    appearances(p, [&](int i, const std::string& prefix, Look& look) {
        Model donor = 0;
        if (parse(fields[prefix + "features"], donor, 16) && std::ranges::any_of(catalog::faces, [donor, i](const Face& f) {
            return f.model == donor && (!f.fit || f.fit == i + 1);
        })) look.donor = donor;
        for (int j = 0; j < Parts; ++j) {
            if (j == Dye && look.undyed) continue;
            if (j == Head && !look.donor && !fields[prefix + "features"].empty()) continue;
            Piece item{};
            std::istringstream line(fields[prefix + slots[j]]);
            if (!(line >> std::hex >> item.item >> item.pack >> item.fit) || !item.item || item.fit >> 24 != 0xff) continue;
            if (j != Head || !look.donor || item.item == leadHeads[i]) look.parts[j] = item;
        }
        if (i == Jason) for (int j = 0; j < BarberParts; ++j) {
            std::istringstream line(fields[prefix + barberSlots[j]]);
            BarberSelection selection;
            size_t count = 0;
            if (!(line >> std::hex >> selection.kit >> count) || count > std::size(facialStyles)) continue;
            if (selection.kit && (!count || std::ranges::none_of(catalog::barber, [&](const auto& row) {
                return row.kit == selection.kit && row.part == j;
            }))) continue;
            for (size_t n = 0; n < count; ++n) {
                Piece part;
                if (!(line >> part.item >> part.pack >> part.fit) || !part.item || part.fit >> 24 != 0xff ||
                    std::ranges::find(selection.pieces, part.item, &Piece::item) != selection.pieces.end()) break;
                selection.pieces.push_back(part);
            }
            if (selection.pieces.size() == count && (line >> std::ws).eof()) look.facialHair[j] = std::move(selection);
        }
        if (fields.contains(prefix + "clothing")) {
            std::istringstream outfit(fields[prefix + "clothing"]);
            int count = 0;
            if (outfit >> count && count > 0 && count <= 192) {
                for (int n = 0; n < count; ++n) {
                    WornGarment item{};
                    auto& key = item.key;
                    if (!(outfit >> std::hex >> item.category >> key.item >> key.pack >> key.fit) || !key.item ||
                        key.fit >> 24 != 0xff || !catalog::outfitPiece(item.category, key.item) ||
                        std::ranges::any_of(look.clothing, [&](const auto& worn) { return worn.key.item == key.item; })) break;
                    look.clothing.push_back(item);
                }
                if (static_cast<int>(look.clothing.size()) != count || !(outfit >> std::ws).eof()) look.clothing.clear();
            }
        }
        for (auto& control : catalog::controls) {
            const auto pos = fields.find(std::format("{}shape.{:08x}", prefix, control.more));
            int n = 0;
            if (pos != fields.end() && parse(pos->second, n) && n >= -3000 && n <= 3000) look.shape[control.more] = n;
        }
    });
    for (int who = 0; who < Leads; ++who) {
        auto& current = p.looks[who];
        if (!current.donor && !current.parts[Head].item) current.hold[FaceLock] = false;
        if (!current.facialHair[Beard] && !current.facialHair[BeardColor]) current.hold[FacialHairLock] = false;
        if (current.clothing.empty()) current.hold[ClothingLock] = false;
        for (size_t i = 0; i < p.savedLooks[who].size(); ++i) {
            auto& slot = p.savedLooks[who][i];
            if (!slot) continue;
            const auto& look = slot->look;
            if (!look.parts[Head].item || !look.parts[Hair].item || look.shape.empty() ||
                (look.clothing.empty() && fields.contains(std::format("{}.looks.{}.clothing", names[who], i + 1)))) slot.reset();
        }
    }
    for (size_t i = 0; i < p.destinations.size(); ++i) {
        const auto saved = fields.find(std::format("place.{}", i + 1));
        if (saved == fields.end()) continue;
        std::istringstream line(saved->second);
        Place place;
        if (!(line >> place.x >> place.y >> place.z >> place.heading) ||
            !(std::abs(place.x) <= 30000 && std::abs(place.y) <= 30000 && std::abs(place.z) <= 10000 && std::isfinite(place.heading))) continue;
        std::getline(line >> std::ws, place.name);
        if (!place.name.empty()) p.destinations[i] = std::move(place);
    }
    for (auto& [key, id] : fields) {
        uint32_t code = 0;
        if (key.starts_with("bind.") && parse(std::string_view(key).substr(5), code, 16) && code && !id.empty())
            p.bindings[code] = id;
    }
    return p;
}

bool Profile::write(const std::filesystem::path& file) const {
    std::error_code ec;
    std::filesystem::create_directories(file.parent_path(), ec);
    if (ec) return false;
    auto temp = file;
    temp += L".tmp";
    std::ofstream out(temp, std::ios::trunc);
    if (!out) return false;
    out << "version=2\n";
    auto copy = *this;
    preferences(copy, [&out](const std::string& key, auto value, int low, int) {
        if (static_cast<int64_t>(value) >= low) out << key << '=' << value << '\n';
    });
    out << std::format("vehicle={:016x}\nweather={:08x}\n", vehicle, weather);
    for (int who = 0; who < Leads; ++who)
        for (size_t i = 0; i < savedLooks[who].size(); ++i)
            if (const auto& slot = savedLooks[who][i])
                out << std::format("{}.looks.{}.name={}\n", names[who], i + 1, slot->name);
    appearances(*this, [&](int, const std::string& prefix, const Look& look) {
        if (look.donor) out << std::format("{}features={:016x}\n", prefix, look.donor);
        for (int j = 0; j < Parts; ++j) {
            const auto& part = look.parts[j];
            if (part.item) out << std::format("{}{}={:08x} {:08x} {:08x}\n", prefix, slots[j], part.item, part.pack, part.fit);
        }
        for (int j = 0; j < BarberParts; ++j) {
            const auto& selection = look.facialHair[j];
            if (!selection) continue;
            out << std::format("{}{}={:08x} {:x}", prefix, barberSlots[j], selection->kit, selection->pieces.size());
            for (const auto& part : selection->pieces)
                out << std::format(" {:08x} {:08x} {:08x}", part.item, part.pack, part.fit);
            out << '\n';
        }
        if (!look.clothing.empty()) {
            out << prefix << "clothing=" << look.clothing.size();
            for (const auto& [category, key] : look.clothing)
                out << std::format(" {:08x} {:08x} {:08x} {:08x}", category, key.item, key.pack, key.fit);
            out << '\n';
        }
        for (auto [id, value] : look.shape) out << std::format("{}shape.{:08x}={}\n", prefix, id, value);
    });
    for (size_t i = 0; i < destinations.size(); ++i) {
        if (const auto& place = destinations[i])
            out << std::format("place.{}={} {} {} {} {}\n", i + 1, place->x, place->y, place->z, place->heading, place->name);
    }
    for (const auto& [code, id] : bindings) out << std::format("bind.{:x}={}\n", code, id);
    out.close();
    if (out.good() && MoveFileExW(temp.c_str(), file.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true;
    std::filesystem::remove(temp, ec);
    return false;
}
}
