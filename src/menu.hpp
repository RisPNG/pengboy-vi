#pragma once

#include "game.hpp"

#include <functional>
#include <unordered_map>

namespace victory {

std::string dollars(int64_t amount);

struct MenuKey {
    DWORD key;
    const char* label;
    const char* help;
};

inline constexpr MenuKey fixedKeys[] = {
    {VK_F2, "Toggle trainer", "Tap to open or close Peng Boy. Hold to move it back to the top left."},
    {VK_F3, "Vehicle action", "Clear the issues shown while driving or riding. On foot, face a vehicle within 5 meters to unlock it or flip it upright."},
    {VK_F4, "Clear wanted & heat", "Clear pursuits, reports and police recognition for both loaded leads, even at zero stars."}
};

struct Option {
    std::string title, help;
    std::function<void(int)> use;
    std::function<std::string()> value{};
    std::string id{};
    bool adjustable = false;
    Key swatch = 0;
    bool confirm = false;
    const char* icon = nullptr;
    std::string destination{};
    bool needsCamera = true;
};

struct Page {
    std::string title;
    std::vector<Option> items{};
    bool searchChildren = false;
    const char* icon = nullptr;
    bool searchValues = false;
    int skillsFor = -1;
};

struct NumberEntry {
    std::string title;
    int64_t entered, maximum;
    std::function<void(int)> save;
    int lead = -1;
    int64_t place = 1;
    bool typed = false;
};

struct View {
    Page* page;
    std::vector<Option*> matches{};
    int selected = 0;
    int first = 0;
    std::string search{};
    bool filtering = false;
};

struct HitArea {
    enum Kind { Button, Title, Scrollbar } kind;
    float x, y, width, height;
    DWORD key = 0;
    int row = -1;
    float thumb = 0.f;
};

struct Pointer {
    VhMouse last{};
    bool active = false, dragging = false, scrolling = false, moved = false;
    float grabX = 0, grabY = 0;
    int wheel = 0;
    uint32_t modifiers = 0;
    bool numpad = false;
};

class Menu {
public:
    static constexpr uint32_t shiftKey = 0x100, controlKey = 0x200;
    Menu(Runtime& game, HMODULE plugin);
    Menu(const Menu&) = delete;
    Menu& operator=(const Menu&) = delete;
    void key(DWORD vk, bool up, bool repeated, bool alt);
    void frame();
    void unload();

private:
    Runtime& game;
    HMODULE plugin;
    static constexpr auto capture = VH_BLOCK_MOUSE | VH_BLOCK_MOUSE_POINTER;
    int owner = 0;
    uint64_t nextInputCheck = 0, resetAt = 0;
    bool closeOnRelease = false;
    HWND snipWindow = nullptr;
    DWORD clipboard = 0;
    uint64_t snipAt = 0;
    Pointer pointer;
    float aspect = 9.f / 16.f;
    std::vector<HitArea> targets;
    struct Artwork {
        int id;
        int width = 0, height = 0;
    };
    std::map<std::string, Artwork, std::less<>> textures;
    std::map<uint32_t, int> claims;
    void claimShortcut(uint32_t combo, const std::string& label);
    void registerControls();
    std::map<std::string, Page> pages;
    std::unordered_map<std::string, Option*> actions;
    std::vector<View> stack;
    Option* binding = nullptr;
    Option* confirmation = nullptr;
    int confirmingLead = -1;
    std::optional<NumberEntry> number;
    std::string* renaming = nullptr;
    std::string nameDraft;
    bool removing = false;
    struct VehiclePrompt {
        VehicleAction target;
        const char* icon = "hud/vehicle";
        const char* caption = nullptr;
        std::string details;
        VehiclePrompt() = default;
        explicit VehiclePrompt(VehicleAction selected);
    } vehicle;
    uint64_t nextVehicleCheck = 0;
    uint32_t chord = 0;
    struct Input { DWORD vk; bool up; };
    std::deque<Input> input;
    bool down[256]{};
    DWORD held = 0;
    uint64_t repeatAt = 0, confirmUntil = 0;
    static constexpr int pageRows = 11, searchRows = 6;

    std::vector<Option>& section(const std::string& parent, const std::string& key, std::string title, std::string help, const char* icon = nullptr);
    void appearancePages(int who);
    void inventoryPages();
    void teleportPages();
    void shortcutPage();
    void enter(const std::string& key);
    void filter();
    void close();
    void routeInput(bool menuOpen);
    void mouse();
    void dispatch(DWORD key, bool repeat);
    bool drawArt(std::string_view name, float x, float y, float height, float width = 0.f);
    void activate(Option& item, int delta);
    void drawHud();
    void draw();
    std::string shortcut(const std::string& id) const;
};
}
