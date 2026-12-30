#include "catalog.hpp"

#include <algorithm>
#include <vector>

namespace victory {
namespace records {
#include "catalog.inc"

constexpr BarberItem barber[] = {
    {0x8806044f, Beard, "5 O'Clock Shadow", {0x1f9f4954}},
    {0x24cdc4d4, Beard, "Boxed Beard", {0x5bb615ac, 0x6f454faf, 0x77c1f232}},
    {0x52459a07, Beard, "Chevron Beardstache", {0xbd527351, 0xb7b070c5}},
    {0x673142a6, Beard, "Chevron Mustache", {0xca49803a}},
    {0x11399dac, Beard, "Chevron Woodsprite", {0x046eb6da, 0xb7b070c5}},
    {0x04bcfef3, Beard, "Circle Beard & Goatee", {0x5bb615ac, 0xb7b070c5, 0x77c1f232}},
    {0xe219b9ad, Beard, "Circle Beard & Growth", {0x5bb615ac, 0x7bf39ba2, 0xb41b2c39}},
    {0xca300f9a, Beard, "Cowboy Horseshoe Mustache", {0x8591ffc8}},
    {0xb0af6339, Beard, "Designer Stubble", {0xec4bd2de, 0xcb7030aa}},
    {0xba1e795f, Beard, "Door Knocker", {0xe8e55d0e, 0x223f669e}},
    {0x8c5b9dda, Beard, "Friendly Mutton Chops", {0xe8e55d0e, 0x5bb615ac, 0xdcaad31f}},
    {0x0cb68ee6, Beard, "Full Beard & Chin Puff", {0xc845a4df}},
    {0x6f655a02, Beard, "Garibaldi", {0xbb2786a7}},
    {0x96ca28cb, Beard, "Half Horseshoe & Chin Patch", {0x5bb615ac, 0x083f6dc5, 0x7bf39ba2}},
    {0x078c943a, Beard, "Half Horseshoe Mustache", {0x5bb615ac, 0x7bf39ba2}},
    {0x195a26f5, Beard, "Heavy Growth", {0xeac6dd23}},
    {0x43987b75, Beard, "Heavy Stubble", {0x6ce0ddaa}},
    {0x8bf319bd, Beard, "Hipster Mustache", {0x5bb615ac, 0x3afa90d1}},
    {0xd34b1c10, Beard, "Horseshoe & Growth", {0x24adb8c0}},
    {0x55b83094, Beard, "Horseshoe Woodsprite", {0xe8e55d0e, 0x5bb615ac, 0x046eb6da}},
    {0xd1259691, Beard, "Light Growth", {0xbd527351}},
    {0x699ad875, Beard, "Lumberjack", {0x5bb615ac, 0xe8e55d0e, 0xe771b938}},
    {0xdf1c327e, Beard, "Medium Growth", {0x7b5b5658}},
    {0x4f7220bc, Beard, "Mutton Chops", {0x5bb615ac, 0x8e221f6b}},
    {0xb5a160bd, Beard, "Patchy Chevron & Goatee", {0xa2793f3a}},
    {0xeffad56f, Beard, "Patchy Horseshoe & Goatee", {0x9690ea0f}},
    {0x013d77f8, Beard, "Pencil Mustache", {0x9ce0fb76}},
    {0xd09f1c74, Beard, "Pencil Mustache & Chin Apron", {0x9ce0fb76, 0xb41b2c39}},
    {0x33f2e31e, Beard, "Royale", {0x54c2f03c}},
    {0x52782a30, Beard, "Shaped Full Beard", {0x5bb615ac, 0xe8e55d0e, 0x8e221f6b, 0x77c1f232}},
    {0xaa57d686, Beard, "Shaped Stubble", {0x8580b9d6}},
    {0x35c8dfd6, Beard, "Short Stubble", {0x29cc4614}},
    {0x96d6a1f0, Beard, "Smart Stubble", {0x6527af78}},
    {0x7da27d1c, Beard, "Square Goatee", {0x282cf3df}},
    {0x6ee5e30b, Beard, "Tapered Beard", {0xaea95cf0}},
    {0x413607ac, Beard, "Unkempt Circle Beard", {0x24adb8c0, 0xdeac2eb8}},
    {0x34af6b37, Beard, "Unkempt Full Beard", {0x5bb615ac, 0xe8e55d0e, 0xdcaad31f, 0xdeac2eb8}},
    {0xb90973e9, Beard, "Untrimmed Growth", {0x6bfbdc1a}},
    {0x9c1fba16, Beard, "Van Dyke", {0xf7ca2b30}},
    {0x8b570c29, Beard, "Wispy Horseshoe & Growth", {0xd4d4a60c}},
    {0x7b4871c8, Beard, "Woolly Boxed Beard", {0x24adb8c0, 0xdeac2eb8, 0xdcaad31f}},
    {0xe4ebc50d, Beard, "Woolly Full Beard", {0x6ce0ddaa, 0xdeac2eb8, 0xdcaad31f}},
    {0xd76daa15, Beard, "Yeard", {0x2baef245}},
    {0xcea0725e, BeardColor, "Balayage Blonde", {0x5b204000, 0xbd83d07c, 0x37c7ec24, 0x6d0dc655, 0x7f2549e1}},
    {0xff32a24a, BeardColor, "Blonde Ash", {0x60f85e8e, 0x55df024b, 0x10a378ae, 0x17ac4f72, 0x11ab0a19}},
    {0xe40e9604, BeardColor, "Copper Brown", {0xb5617cb0, 0x2b7910ff, 0x45d17a9b, 0x95eef727, 0x646dac8e}},
    {0x76a70332, BeardColor, "Dark Brown", {0x53b24afb, 0xa4c84474, 0x34bb1681, 0x55fdba35, 0xe36e2bb1}},
    {0x0f893530, BeardColor, "Dark Chestnut Brown", {0x83aa2aea, 0x1ca0b427, 0x95d358b0, 0xd78b3d56, 0xaa2d3930}},
    {0x4c110104, BeardColor, "Intense Jet Black", {0x922b201d, 0x4f935c6b, 0xef637836, 0x515bc092, 0x3821c17d}},
    {0x30808f68, BeardColor, "Intense Light Blonde", {0x458f434e, 0x7f232e65, 0x5c4b22e5, 0x89976e69, 0x8d129233}},
    {0xa20bacf8, BeardColor, "Jet Black", {0x14cea566, 0x5dc7f8d4, 0xe1a4dcb9, 0xa7316c3c, 0x34e9bb0d}},
    {0xa4a8f773, BeardColor, "Light Blonde", {0x0dd7d3d0, 0xc68cbd2b, 0x84947373, 0xc45d63f4, 0xc498014d}},
    {0x0a583c2e, BeardColor, "Light Brown", {0x7e926c2d, 0x30979494, 0xfe27ba29, 0x5ac72b90, 0xcc90b7fd}},
    {0x637514cf, BeardColor, "Vivid Copper Brown", {0x88b22352, 0x3a7a2f01, 0x57a81e4c, 0x70c5acd5, 0x3233c81b}},
};
}

namespace catalog {
const std::span<const Choice> allVehicles{records::vehicles}, vehicles = allVehicles.first(records::spawnCount);
const std::span<const Choice> weapons{records::weapons}, items{records::items}, weather{records::weather};
const std::span<const Control> controls{records::controls};
const std::span<const BodyPreset> presets{records::presets};
const std::span<const Face> faces{records::faces};
const std::span<const Tone> tones{records::tones};
const std::span<const Style> styles{records::styles};
const std::span<const BarberItem> barber{records::barber};
const std::span<const Key> clothingCategories{records::clothingCategories};
const std::span<const Garment> wardrobe{records::wardrobe};
const std::span<const Accessory> accessories{records::accessories};
const std::span<const AccessoryKit> accessoryKits{records::accessoryKits};

std::optional<AccessorySlot> accessorySlot(Key category) {
    switch (category) {
    case joaat("hats"): case joaat("althats"): case joaat("proxyhats"):
    case joaat("helmets"): case joaat("althelmets"): case joaat("proxyhelmets"):
    case joaat("schorns"): case joaat("schelmet"): case 0x25584db6:
        return AccessorySlot::Headwear;
    case joaat("shades"): case joaat("altshades"): case joaat("proxyshades"):
    case joaat("specs"): case joaat("altspecs"): case joaat("proxyspecs"):
    case joaat("goggles"): case joaat("altgoggles"): case joaat("proxygoggles"):
        return AccessorySlot::Eyewear;
    default:
        return {};
    }
}

bool outfitPiece(Key category, Key item) {
    if (std::ranges::binary_search(clothingCategories, category) || accessorySlot(category)) return true;
    static const auto wearables = [] {
        std::vector<Key> keys;
        keys.reserve(wardrobe.size());
        for (const auto& entry : wardrobe)
            if (!entry.salon || entry.category == records::piercings) keys.push_back(entry.item);
        std::ranges::sort(keys);
        return keys;
    }();
    return std::ranges::binary_search(wearables, item);
}
}
}
