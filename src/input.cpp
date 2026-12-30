#include "menu.hpp"

#include <algorithm>
#include <atomic>
#include <cctype>
#include <cmath>
#include <format>
#include <shellapi.h>

namespace victory {
namespace {
struct InputReceiver {
    const char* name;
    std::atomic<HWND> window{};
    std::atomic<uint32_t> skipped{};
    HHOOK filter = nullptr;

    void route(HWND target, HOOKPROC callback) {
        if (target == window.load()) return;
        window = nullptr;
        if (filter) {
            UnhookWindowsHookEx(filter);
            filter = nullptr;
            logLine(std::format("[PengBoy] {} released. Skipped {} messages.", name, skipped.exchange(0)).c_str());
        }
        if (!target) return;
        DWORD process = 0;
        const auto thread = GetWindowThreadProcessId(target, &process);
        if (!thread || process != GetCurrentProcessId()) return;
        filter = SetWindowsHookExW(WH_GETMESSAGE, callback, nullptr, thread);
        if (!filter) {
            logLine(std::format("[PengBoy] Could not pause {} (Windows error {}).", name, GetLastError()).c_str());
            return;
        }
        window = target;
        logLine(std::format("[PengBoy] {} paused for the game.", name).c_str());
    }
};

InputReceiver keyboardInput{"Keyboard"}, cameraInput{"Mouse look"};
std::atomic<bool> mouseOnly{};

bool menuCaptures(WPARAM key) {
    return key != VK_SNAPSHOT && key != VK_LWIN && key != VK_RWIN &&
        (key < VK_GAMEPAD_A || key > VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT);
}

LRESULT CALLBACK keyboardMessage(int code, WPARAM action, LPARAM data) {
    if (code == HC_ACTION && action == PM_REMOVE) {
        auto& message = *reinterpret_cast<MSG*>(data);
        if ((message.message == WM_KEYDOWN || message.message == WM_SYSKEYDOWN) &&
            message.hwnd && message.hwnd == keyboardInput.window.load() && menuCaptures(message.wParam)) {
            const auto key = message.wParam;
            const bool system = (message.lParam & (1 << 29)) &&
                (key == VK_F4 || key == VK_TAB || key == VK_ESCAPE || key == VK_SPACE || key == VK_RETURN);
            if (!system) {
                message.message = WM_NULL;
                message.wParam = message.lParam = 0;
                ++keyboardInput.skipped;
            }
        }
    }
    return CallNextHookEx(nullptr, code, action, data);
}

LRESULT CALLBACK cameraMessage(int code, WPARAM action, LPARAM data) {
    if (code == HC_ACTION && action == PM_REMOVE) {
        auto& message = *reinterpret_cast<MSG*>(data);
        if (message.message == WM_INPUT && message.hwnd && message.hwnd == cameraInput.window.load()) {
            RAWINPUTHEADER header{};
            UINT size = sizeof header;
            if (mouseOnly.load() || (GetRawInputData(reinterpret_cast<HRAWINPUT>(message.lParam), RID_HEADER,
                    &header, &size, sizeof header) == sizeof header && header.dwType == RIM_TYPEMOUSE)) {
                DefWindowProcW(message.hwnd, WM_INPUT, message.wParam, message.lParam);
                message.message = WM_NULL;
                message.wParam = message.lParam = 0;
                ++cameraInput.skipped;
            }
        }
    }
    return CallNextHookEx(nullptr, code, action, data);
}

bool allowedShortcut(uint32_t combo) {
    const auto key = combo & 255;
    if (combo & ~(255 | Menu::shiftKey | Menu::controlKey)) return false;
    if (key >= VK_NUMPAD0 && key <= VK_NUMPAD9) return true;
    return (combo & (Menu::controlKey | Menu::shiftKey)) && ((key >= 'A' && key <= 'Z') || (key >= '0' && key <= '9'));
}
}

void Menu::registerControls() {
    for (const auto& entry : fixedKeys) claimShortcut(entry.key, entry.label);
    std::erase_if(game.profile.bindings, [this](const auto& pair) {
        if (!allowedShortcut(pair.first) || !actions.contains(pair.second)) return true;
        claimShortcut(pair.first, actions.at(pair.second)->title);
        return false;
    });
}

void Menu::claimShortcut(uint32_t combo, const std::string& label) {
    int keys[3]{};
    int count = 0;
    if (combo & controlKey) keys[count++] = VK_CONTROL;
    if (combo & shiftKey) keys[count++] = VK_SHIFT;
    keys[count++] = combo & 255;
    claims.emplace(combo, inputClaim(plugin, "Peng Boy", keys, count, label.c_str()));
}

std::string Menu::shortcut(const std::string& id) const {
    for (const auto& [code, action] : game.profile.bindings) {
        if (action != id) continue;
        std::string label;
        if (code & controlKey) label += "Ctrl + ";
        if (code & shiftKey) label += "Shift + ";
        const auto vk = code & 255;
        if (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9) return label + "Num " + std::to_string(vk - VK_NUMPAD0);
        return label + static_cast<char>(vk);
    }
    return {};
}

void Menu::enter(const std::string& key) {
    if (key == "keys") shortcutPage();
    stack.push_back({&pages.at(key)});
    game.blocked = true;
    filter();
}

void Menu::filter() {
    auto& view = stack.back();
    view.matches.clear();
    view.selected = view.first = 0;
    const auto matches = [&view](const std::string& text) {
        return std::search(text.begin(), text.end(), view.search.begin(), view.search.end(),
            [](unsigned char a, unsigned char b) { return std::tolower(a) == std::tolower(b); }) != text.end();
    };
    for (auto& item : view.page->items) {
        if (!view.search.empty() && view.page->searchChildren && !item.destination.empty()) {
            for (auto& choice : pages.at(item.destination).items)
                if (matches(choice.title)) view.matches.push_back(&choice);
            continue;
        }
        if (!view.search.empty() && !matches(item.title) && !(view.page->searchValues && item.value && matches(item.value()))) continue;
        view.matches.push_back(&item);
    }
}

void Menu::routeInput(bool menuOpen) {
    if (!menuOpen) {
        keyboardInput.route(nullptr, keyboardMessage);
        cameraInput.route(nullptr, cameraMessage);
        nextInputCheck = 0;
        return;
    }
    if (game.now < nextInputCheck) return;
    nextInputCheck = game.now + 250;
    HWND window = nullptr;
    while ((window = FindWindowExW(nullptr, window, L"sgaWindowClass", nullptr)) != nullptr) {
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId()) break;
    }
    keyboardInput.route(window, keyboardMessage);

    UINT count = 0;
    if (GetRegisteredRawInputDevices(nullptr, &count, sizeof(RAWINPUTDEVICE)) == UINT(-1)) return;
    std::vector<RAWINPUTDEVICE> devices(count);
    if (count) {
        count = GetRegisteredRawInputDevices(devices.data(), &count, sizeof(RAWINPUTDEVICE));
        if (count == UINT(-1)) return;
        devices.resize(count);
    }
    HWND camera = nullptr;
    for (const auto& device : devices) {
        if (device.usUsagePage != 1 || device.usUsage != 2 || !device.hwndTarget) continue;
        wchar_t name[64]{};
        if (!GetClassNameW(device.hwndTarget, name, static_cast<int>(std::size(name)))) continue;
        const std::wstring_view kind(name);
        const bool dedicated = kind == L"VodkaRawMouseInput" || kind == L"HustlerRawMouseInput";
        if (dedicated || kind == L"sgaWindowClass") {
            mouseOnly = dedicated;
            camera = device.hwndTarget;
        }
        break;
    }
    cameraInput.route(camera, cameraMessage);
    if ((window && !keyboardInput.filter) || (camera && !cameraInput.filter)) nextInputCheck = game.now + 3000;
}

void Menu::close() {
    routeInput(false);
    if (owner) inputOwnerPop(owner);
    owner = 0;
    resetAt = snipAt = 0;
    if (pointer.dragging) game.dirty = true;
    pointer = {};
    targets.clear();
    stack.clear();
    game.blocked = false;
    number.reset();
    renaming = nullptr;
    binding = confirmation = nullptr;
    held = 0;
    game.commit();
}

void Menu::unload() {
    close();
    for (const auto& [name, image] : textures) releaseTexture(image.id);
    textures.clear();
    for (const auto& [combo, id] : claims) inputRelease(id);
    claims.clear();
}

void Menu::key(DWORD vk, bool up, bool repeated, bool alt) {
    if (vk >= 256 || (vk >= VK_LBUTTON && vk <= VK_XBUTTON2) || (vk >= VK_GAMEPAD_A && vk <= VK_GAMEPAD_RIGHT_THUMBSTICK_LEFT) ||
        vk == VK_OEM_3 || (!up && (repeated || alt))) return;
    if (input.size() < 128) input.push_back({vk, up});
}

void Menu::frame() {
    if (owner && !inputOwnerIsTop(owner)) close();
    const int skillsFor = stack.empty() ? -1 : stack.back().page->skillsFor;
    for (int who = 0; who < Leads; ++who) {
        auto& state = game.training[who];
        const bool maintained = (game.profile.fedAndRested || game.profile.preventSkillDecay) && game.players[who].actor.valid();
        if (who == skillsFor && game.roaming) {
            if (!maintained) state.refresh(who, game.now);
        } else if (state.who >= 0 && (who != skillsFor || !game.ready)) {
            if (maintained) state.target = state.level;
            else state = {};
        }
    }
    if (confirmation && (game.now > confirmUntil || game.lead != confirmingLead)) {
        confirmation = nullptr;
        targets.clear();
    }
    if (resetAt && game.now >= resetAt) {
        resetAt = 0;
        pointer = {};
        targets.clear();
        game.profile.menu = {};
        game.dirty = true;
        game.tell("Peng Boy moved back to the top left.");
        game.commit();
    }
    char other[128]{};
    const bool occupied = stack.empty() && inputOwnerTop(other, sizeof other) > 0;
    while (!input.empty()) {
        const auto [vk, up] = input.front();
        input.pop_front();
        down[vk] = !up;
        if (vk == VK_SNAPSHOT) {
            if (!stack.empty() && !snipAt && !down[VK_LWIN] && !down[VK_RWIN] &&
                !down[VK_CONTROL] && !down[VK_LCONTROL] && !down[VK_RCONTROL]) {
                snipWindow = GetForegroundWindow();
                DWORD process = 0;
                GetWindowThreadProcessId(snipWindow, &process);
                if (process == GetCurrentProcessId()) {
                    clipboard = GetClipboardSequenceNumber();
                    snipAt = game.now + 450;
                }
            }
            continue;
        }
        if (up) {
            if (vk == held) held = 0;
            if (vk == VK_F2 && resetAt) {
                resetAt = 0;
                if (closeOnRelease) close();
            }
            continue;
        }
        if (occupied || down[VK_LWIN] || down[VK_RWIN]) continue;
        chord = vk;
        if (down[VK_SHIFT] || down[VK_LSHIFT] || down[VK_RSHIFT]) chord |= shiftKey;
        if (down[VK_CONTROL] || down[VK_LCONTROL] || down[VK_RCONTROL]) chord |= controlKey;
        if (chord == VK_F2) {
            closeOnRelease = !stack.empty();
            if (stack.empty()) {
                owner = inputOwnerPush(plugin, "Peng Boy", capture);
                enter("home");
            }
            resetAt = game.now + 650;
            continue;
        }
        if (stack.empty()) {
            const auto claim = claims.find(chord);
            if (claim == claims.end()) continue;
            const auto assigned = game.profile.bindings.find(chord);
            const auto action = assigned == game.profile.bindings.end() ? nullptr : actions.at(assigned->second);
            if (!game.playing && (!action || action->needsCamera)) continue;
            if (inputConflicts(claim->second, other, sizeof other) > 0) {
                game.tell(std::string("Shortcut paused. Also used by ") + other);
                continue;
            }
            if (chord == VK_F3) {
                if (vehicle.target.car.valid()) game.vehicleService(Service::Context, vehicle.target);
                vehicle = {};
                nextVehicleCheck = game.now + 180;
            } else if (chord == VK_F4) {
                game.updatePolice(PoliceAction::Clear);
            } else if (action) {
                blockGameKey(static_cast<int>(vk));
                activate(*action, 0);
            }
            continue;
        }
        if (vk == VK_SHIFT || vk == VK_CONTROL || (vk >= VK_LSHIFT && vk <= VK_RCONTROL)) continue;
        if (vk >= VK_LEFT && vk <= VK_DOWN) {
            held = vk;
            repeatAt = game.now + 380;
        }
        pointer.moved = false;
        targets.clear();
        dispatch(vk, false);
    }
    if (!stack.empty() || occupied || !game.playing) {
        vehicle = {};
        game.vehicles.remaining = 0;
        nextVehicleCheck = 0;
    }
    if (stack.empty() && (occupied || !game.playing)) return;
    if (!stack.empty() || game.now >= nextVehicleCheck) {
        const auto window = GetForegroundWindow();
        RECT client{};
        DWORD process = 0;
        GetWindowThreadProcessId(window, &process);
        if (process == GetCurrentProcessId() && GetClientRect(window, &client) && client.right > 0 && client.bottom > 0)
            aspect = static_cast<float>(client.bottom) / client.right;
    }
    if (stack.empty()) return drawHud();
    if (held && down[held] && game.now >= repeatAt) {
        repeatAt = game.now + 90;
        targets.clear();
        dispatch(held, true);
    }
    if (stack.empty()) return;
    if (number && number->lead >= 0 && (!game.ready || number->lead != game.lead)) {
        number.reset();
        targets.clear();
        game.tell("Character changed. Amount entry canceled.");
    }
    if (snipAt) {
        if (snipWindow != GetForegroundWindow() || GetClipboardSequenceNumber() != clipboard) snipAt = 0;
        else if (game.now >= snipAt) {
            snipAt = 0;
            wchar_t tool[MAX_PATH]{};
            const auto size = ExpandEnvironmentStringsW(L"%LOCALAPPDATA%\\Microsoft\\WindowsApps\\SnippingTool.exe", tool, MAX_PATH);
            if (size && size <= MAX_PATH && GetFileAttributesW(tool) != INVALID_FILE_ATTRIBUTES &&
                reinterpret_cast<INT_PTR>(ShellExecuteW(snipWindow, L"open", tool, L"/clip", nullptr, SW_SHOWNORMAL)) <= 32)
                game.tell("Windows could not open Snipping Tool. Try Win + Shift + S.");
        }
    }
    routeInput(true);
    mouse();
    if (stack.empty()) return;
    blockGameInput(capture);
    for (int vk = 1; vk < 256; ++vk)
        if (menuCaptures(vk)) blockGameKey(vk);
    draw();
}

void Menu::mouse() {
    VhMouse state{sizeof(VhMouse)};
    if (!getMouseState(&state)) {
        if (pointer.dragging) {
            game.dirty = true;
            game.commit();
        }
        pointer = {};
        return;
    }
    const auto previous = pointer.last;
    pointer.last = state;
    if (!pointer.active) {
        pointer.active = true;
        return;
    }
    auto& view = stack.back();
    auto& position = game.profile.menu;
    const auto pressed = state.buttons & ~previous.buttons;
    const bool moved = state.x != previous.x || state.y != previous.y;
    const int length = static_cast<int>(view.matches.size());
    const int visible = view.filtering ? searchRows : pageRows;
    if (moved || pressed || state.wheel != previous.wheel) pointer.moved = true;
    if (pointer.dragging) {
        position.x = static_cast<int>(std::lround((state.x - pointer.grabX) * MenuPosition::scale));
        position.y = static_cast<int>(std::lround((state.y - pointer.grabY) * MenuPosition::scale));
        if (!(state.buttons & 1)) {
            pointer.dragging = false;
            game.dirty = true;
            game.commit();
        }
        return;
    }
    auto target = std::find_if(targets.rbegin(), targets.rend(), [&](const HitArea& area) {
        if (pointer.scrolling) return area.kind == HitArea::Scrollbar;
        return state.inside && state.x >= area.x && state.x < area.x + area.width && state.y >= area.y && state.y < area.y + area.height;
    });
    if (pointer.scrolling || (target != targets.rend() && target->kind == HitArea::Scrollbar && (pressed & 1))) {
        if (target == targets.rend() || !(state.buttons & 1)) {
            pointer.scrolling = false;
            return;
        }
        const auto travel = target->height - target->thumb;
        const float relative = state.y - target->y;
        if (!pointer.scrolling) {
            const float offset = relative - travel * view.first / (length - visible);
            pointer.grabY = (offset >= 0 && offset <= target->thumb) ? offset : target->thumb * .5f;
            pointer.scrolling = true;
        }
        const int from = std::lround(std::clamp((relative - pointer.grabY) / travel, 0.f, 1.f) * (length - visible));
        view.selected += from - view.first;
        view.first = from;
        return;
    }
    if (!state.inside) return;
    if (pressed & 2) return dispatch(VK_ESCAPE, false);
    if (!binding && !confirmation && !number && !renaming && length && state.wheel != previous.wheel) {
        pointer.wheel += state.wheel - previous.wheel;
        const int delta = pointer.wheel / WHEEL_DELTA;
        pointer.wheel %= WHEEL_DELTA;
        view.first = std::clamp(view.first - delta, 0, std::max(0, length - visible));
        view.selected = std::clamp(view.selected - delta, view.first, std::min(length, view.first + visible) - 1);
        return;
    }
    if (target == targets.rend()) return;
    if (target->row >= 0 && (moved || pressed)) view.selected = target->row;
    if (pressed & 4 && target->row >= 0) {
        view.filtering = false;
        return dispatch(VK_TAB, false);
    }
    if (!(pressed & 1)) return;
    if (target->kind == HitArea::Title) {
        pointer.dragging = true;
        pointer.grabX = state.x - position.x / float(MenuPosition::scale);
        pointer.grabY = state.y - position.y / float(MenuPosition::scale);
        return;
    }
    DWORD vk = target->key;
    if (vk == VK_F2) return close();
    if (target->row >= 0) view.filtering = false;
    if (binding && (vk == VK_CONTROL || vk == VK_SHIFT || vk == VK_NUMLOCK)) {
        if (vk == VK_NUMLOCK) {
            pointer.numpad = !pointer.numpad;
            pointer.modifiers = 0;
        } else {
            pointer.modifiers ^= vk == VK_CONTROL ? controlKey : shiftKey;
        }
        return;
    }
    if (binding && pointer.numpad && vk >= '0' && vk <= '9') vk = VK_NUMPAD0 + vk - '0';
    chord = vk | (binding ? pointer.modifiers : 0);
    if ((view.filtering || renaming) && ((vk >= '0' && vk <= '9') || (vk >= 'A' && vk <= 'Z') || vk == VK_SPACE)) {
        auto& text = renaming ? nameDraft : view.search;
        if (text.size() < 40) text += static_cast<char>(vk);
        if (!renaming) filter();
        return;
    }
    dispatch(vk, false);
}

void Menu::activate(Option& item, int delta) {
    if (!item.destination.empty()) return enter(item.destination);
    if (!item.use || (delta && !item.adjustable)) return;
    if (item.confirm && confirmation != &item) {
        confirmation = &item;
        confirmingLead = game.lead;
        confirmUntil = game.now + 7000;
        return;
    }
    confirmation = nullptr;
    item.use(delta);
}

void Menu::dispatch(DWORD vk, bool repeat) {
    auto& view = stack.back();
    const bool back = vk == VK_ESCAPE;
    const bool accept = vk == VK_RETURN;
    const bool left = vk == VK_LEFT;
    const bool right = vk == VK_RIGHT;
    const bool up = vk == VK_UP;
    const bool downKey = vk == VK_DOWN;
    const bool clear = vk == VK_DELETE;
    const bool record = vk == VK_TAB;
    const auto size = static_cast<int>(view.matches.size());
    Option* item = size ? view.matches[view.selected] : nullptr;
    if (binding) {
        if (repeat) return;
        if (back || vk == VK_BACK) {
            binding = nullptr;
            return;
        }
        if (record || up || downKey) {
            if (!shortcut(binding->id).empty()) removing = !removing;
            return;
        }
        if (removing && !clear && !accept) return;
        const bool remove = clear || removing;
        if (remove && shortcut(binding->id).empty()) return game.tell("No shortcut assigned.");
        if (!remove && !allowedShortcut(chord)) return game.tell("Use Ctrl or Shift with a letter or digit, or press a numpad digit.");
        auto& shortcuts = game.profile.bindings;
        if (!remove && shortcuts.contains(chord) && shortcuts.at(chord) != binding->id)
            return game.tell(std::string("In use by ") + actions.at(shortcuts.at(chord))->title);
        if (!remove && !shortcuts.contains(chord)) {
            claimShortcut(chord, binding->title);
            char other[128]{};
            if (inputConflicts(claims.at(chord), other, sizeof other) > 0) {
                inputRelease(claims.at(chord));
                claims.erase(chord);
                return game.tell(std::string("Already used by ") + other);
            }
        }
        std::erase_if(shortcuts, [this, remove](const auto& pair) {
            if (pair.second != binding->id || (!remove && pair.first == chord)) return false;
            if (auto claim = claims.extract(pair.first)) inputRelease(claim.mapped());
            return true;
        });
        if (!remove) shortcuts.emplace(chord, binding->id);
        game.tell(remove ? "Shortcut removed." : binding->title + "  /  " + shortcut(binding->id));
        binding = nullptr;
        game.dirty = true;
        if (view.page == &pages.at("keys")) {
            shortcutPage();
            filter();
        }
        return;
    }
    if (number) {
        auto& entry = *number;
        const int minimum = entry.lead < 0 ? 1 : 0;
        if (back) number.reset();
        else if (accept) {
            if (entry.entered < minimum || entry.entered > entry.maximum) return;
            if (entry.lead < 0 || (entry.lead == game.lead && game.ready)) {
                entry.save(static_cast<int>(entry.entered));
                game.dirty = true;
            }
            number.reset();
        } else if (left && entry.place * 10 <= entry.maximum) entry.place *= 10;
        else if (right) entry.place = std::max<int64_t>(entry.place / 10, 1);
        else if (up || downKey) entry.entered = std::clamp<int64_t>(entry.entered + (up ? entry.place : -entry.place), minimum, entry.maximum);
        else if (vk == VK_BACK) { entry.entered /= 10; entry.typed = true; }
        else if (clear) { entry.entered = 0; entry.typed = true; }
        else if ((vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9)) {
            if (!entry.typed) entry.entered = 0;
            entry.typed = true;
            if (entry.entered < 100000000) entry.entered = entry.entered * 10 + vk - (vk >= VK_NUMPAD0 ? VK_NUMPAD0 : '0');
        }
        return;
    }
    if (confirmation && !accept) {
        confirmation = nullptr;
        if (back || vk == VK_BACK) return;
    }
    if (view.filtering || renaming) {
        if (renaming && (back || accept)) {
            if (accept) {
                const auto start = nameDraft.find_first_not_of(' ');
                if (start == std::string::npos) return;
                *renaming = nameDraft.substr(start, nameDraft.find_last_not_of(' ') - start + 1);
                game.dirty = true;
                game.commit();
                game.tell(game.dirty ? "Could not save this name to disk." : "Saved " + *renaming + ".");
            }
            renaming = nullptr;
            return;
        }
        if (!renaming && (accept || up || downKey)) {
            view.filtering = false;
            return;
        }
        auto& text = renaming ? nameDraft : view.search;
        if (back) {
            text.clear();
            view.filtering = false;
        } else if (vk == VK_BACK) {
            if (text.empty()) view.filtering = false;
            else {
                size_t cut = text.size() - 1;
                while (cut && (static_cast<unsigned char>(text[cut]) & 0xc0) == 0x80) --cut;
                text.resize(cut);
            }
        } else {
            char part[16]{};
            const int n = keyToText(vk, part, sizeof part);
            if (n > 0 && n < static_cast<int>(sizeof part) && text.size() + n <= 40 && static_cast<unsigned char>(part[0]) >= 32)
                text.append(part, n);
        }
        if (!renaming) filter();
        return;
    }
    if (back || vk == VK_BACK) {
        if (!view.search.empty()) {
            view.search.clear();
            filter();
        } else if (stack.size() == 1) close();
        else {
            stack.pop_back();
            if (stack.back().page == &pages.at("keys")) {
                shortcutPage();
                filter();
            } else if (stack.back().page->searchValues && !stack.back().search.empty()) filter();
        }
        return;
    }
    if (vk == VK_OEM_2 || (vk == 'F' && (chord & controlKey))) {
        view.filtering = true;
        return;
    }
    if (!item) return;
    if (record || clear || (accept && !item->use && !item->id.empty())) {
        if (!actions.contains(item->id)) return game.tell("Highlight a bindable action first.");
        binding = actions.at(item->id);
        pointer.modifiers = controlKey;
        pointer.numpad = false;
        removing = false;
        game.noticeUntil = 0;
        if (clear) dispatch(vk, false);
        return;
    }
    if (accept || (item->adjustable && (left || right))) {
        activate(*item, left ? -1 : right ? 1 : 0);
        return;
    }
    if (up || downKey || left || right || vk == VK_PRIOR || vk == VK_NEXT || vk == VK_HOME || vk == VK_END) {
        if (up || downKey) view.selected = (view.selected + (up ? size - 1 : 1)) % size;
        else if (vk == VK_HOME || vk == VK_END) view.selected = vk == VK_HOME ? 0 : size - 1;
        else view.selected = std::clamp(view.selected + (left || vk == VK_PRIOR ? -pageRows : pageRows), 0, size - 1);
    }
}

}
