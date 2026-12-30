#pragma once

#include <cstdint>
#include <iterator>
#include <optional>
#include <span>
#include <string_view>
#include <variant>

namespace victory {
using Key = uint32_t;
using Model = uint64_t;

consteval Key joaat(std::string_view name) {
    Key hash = 0;
    for (unsigned char c : name) {
        hash += c;
        hash += hash << 10;
        hash ^= hash >> 6;
    }
    hash += hash << 3;
    hash ^= hash >> 11;
    return hash + (hash << 15);
}

enum Lead { Jason, Lucia, Leads };
inline constexpr const char* names[] = {"Jason", "Lucia"};
inline constexpr Model models[] = {0xfbf1dae41545b75dULL, 0x6b13b6b43f959856ULL};
inline constexpr Key leadHeads[] = {0x1ffa54dcU, 0x144e6ee3U};
inline constexpr Key characters[] = {0x072b3ff4, 0xd058819f};
inline constexpr Key reputations[] = {0x257e5bac, 0x2fe5af54};

enum Part { Head, ToneSlot, Hair, Dye, Parts };
inline constexpr Key categories[] = {0x378ad10c, 0x2b7f9bc8, 0x864b03ae, 0x83bc550a};
inline constexpr const char* slots[] = {"Face", "Skin tone", "Hair", "Hair color"};
enum BarberPart { Beard, BeardColor, BarberParts };
inline constexpr const char* barberSlots[] = {"Beard", "Beard color"};
inline constexpr Key facialStyles[] = {
    joaat("beard"), joaat("altbeard"), joaat("proxybeard"), joaat("mustache"), joaat("chin"), joaat("chops"), joaat("stubble")
};
inline constexpr Key facialColors[] = {
    joaat("beardcolor"), joaat("mustachecolor"), joaat("chincolor"), joaat("chopscolor"), joaat("stubblecolor")
};

struct Choice { Model key; const char* name; const char* group; };
struct WeaponDamage { Key weapon; int damage; };
enum BodyGroup { Proportions, BodyFat, Muscle };
struct Control { Key more, less; const char* name; const char* group; BodyGroup type; int share; };
struct BodyAdjustment { BodyGroup type; int amount; };
struct CharacterBody { Model model; const char* group; std::span<const std::optional<int16_t>> values; };
struct BodyPreset { const char* name; std::variant<BodyAdjustment, CharacterBody> source; };
struct Face { Model model; Key item; const char* name; int fit; };
struct Tone { Key item, swatch; };
struct Style { Key item; int fit; bool dye; const char* name; const char* origin; Model model; };
struct BarberItem { Key kit; BarberPart part; const char* name; Key pieces[std::size(facialStyles)]; };
struct Garment { Key item; uint8_t category, fit, flags, salon; };
enum class AccessorySlot { Headwear, Eyewear };
struct AccessoryKit { Key item; Model model; };
struct Accessory {
    AccessorySlot slot;
    Lead lead;
    const char* name;
    Key item, pack;
    std::span<const Key> variants;
};

namespace catalog {
inline constexpr WeaponDamage rounds[] = {
    {0x63701876, 40}, {0x29eb8ae0, 60}, {0x362c337e, 23}, {0x58a6daa2, 25}, {0x5875b5dc, 25},
    {0x9fcad864, 30}, {0xa0f6d6a7, 20}, {0x63900e61, 45}, {0xb0942fb7, 35}, {0x796a1f2a, 50},
    {0xa96d4140, 55}, {0x40c2bfb8, 25}, {0x78f78bad, 26}, {0x5ea6e528, 18}, {0x3b209582, 16},
    {0x42a2194a, 22}, {0x9b877501, 22}, {0xedda1bf8, 22}, {0x241c85a2, 16}, {0x817f229b, 18},
    {0x73c0e6bd, 18}, {0xf238661c, 18}, {0x2e40179c, 21}, {0xa4c51aae, 21}, {0x218cbd7d, 21},
    {0x8a47693c, 27}, {0x62315124, 21}, {0x6ee185ac, 30}, {0xdd26fa33, 30}, {0x3a7f4de1, 30},
    {0xf6a49c8c, 30}, {0xd20c3144, 26}, {0x298d4e30, 22}, {0x1cdd313e, 30}, {0x01b42dd9, 20},
    {0x5dd5e66d, 20}, {0xb371b958, 22}, {0xe685e32f, 27}, {0xacbf3e81, 35}, {0xcf339c0d, 35},
    {0x77080f3e, 30}, {0x5694b416, 14}, {0xf6f083a9, 120}, {0x2f824957, 120}, {0x13a8dc79, 70},
    {0x3db03763, 70}, {0xc4e9d4ed, 70}, {0xd1882243, 55}, {0xf2fb85f4, 65}, {0xb46f4efe, 23}
};

extern const std::span<const Choice> allVehicles, vehicles, weapons, items, weather;
extern const std::span<const Control> controls;
extern const std::span<const BodyPreset> presets;
extern const std::span<const Face> faces;
extern const std::span<const Tone> tones;
extern const std::span<const Style> styles;
extern const std::span<const BarberItem> barber;
extern const std::span<const Key> clothingCategories;
extern const std::span<const Garment> wardrobe;
extern const std::span<const Accessory> accessories;
extern const std::span<const AccessoryKit> accessoryKits;
std::optional<AccessorySlot> accessorySlot(Key category);
bool outfitPiece(Key category, Key item);
}
}
