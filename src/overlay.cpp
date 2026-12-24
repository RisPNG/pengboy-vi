#include "menu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>

namespace victory {
namespace theme {
constexpr Key panel = 0x11141bf5, strip = 0x1c212bfd, shade = 0x06080e75;
constexpr Key accent = 0xfc97b1ff, pale = 0xfaf8f5ff, soft = 0xb6bfceff;
constexpr Key dark = 0x191521ff, good = 0x78e1ceff, line = 0x434857ff;
constexpr Key notice = 0xffd887ff, transparent = shade & 0xffffff00;
}

bool Menu::drawArt(std::string_view name, float x, float y, float height, float opacity) {
    auto image = textures.find(name);
    if (image == textures.end()) {
        const auto file = game.path.parent_path() / "assets" / (std::string(name) + ".png");
        const auto path = file.u8string();
        const int id = createTexture(reinterpret_cast<const char*>(path.c_str()));
        if (id < 0) return false;
        image = textures.emplace(name, id).first;
    }
    const auto width = height * aspect;
    drawImage(image->second, x - width * .5f, y - height * .5f, width, height, opacity);
    return true;
}

void Menu::drawHud() {
    if (game.playing && (game.vehicles.remaining || game.now >= nextVehicleCheck)) {
        if (!game.vehicles.remaining) nextVehicleCheck = game.now + 250;
        game.scanVehicles(Service::Context, 64);
        if (!game.vehicles.remaining) vehicle = game.vehicles.best;
    }
    const char* action = nullptr;
    switch (vehicle.service) {
    case Service::Security: action = "REMOVE SECURITY"; break;
    case Service::Unflip: action = "FLIP UPRIGHT"; break;
    case Service::Unlock: action = "UNLOCK & CLEAR SECURITY"; break;
    default: break;
    }
    const char* law = !game.playing || game.police.finishAt ? nullptr :
        game.police.pursuit ? "CLEAR WANTED & HEAT" : game.police.records ? "CLEAR POLICE HEAT" : nullptr;
    float top = .838f;
    for (const auto& [key, caption] : {std::pair{"F3", action}, std::pair{"F4", law}}) {
        if (!caption) continue;
        constexpr float size = .021f;
        const float textWidth = getTextWidthFont(caption, size, 2);
        const float badge = .039f * aspect;
        const float x = .966f - textWidth - badge - .007f;
        drawGradient(x - .018f, top - .004f, .991f - x, .037f, theme::transparent, theme::shade, 1, .007f, 0);
        if (!drawArt(std::string("prompts/") + key, x + badge * .5f, top + .014f, .039f))
            drawText(key, x + badge * .5f, top + .004f, .018f, theme::pale, 1);
        drawTextFont(caption, .967f, top + .0045f, size, theme::panel, 2, 2);
        drawTextFont(caption, .966f, top + .003f, size, theme::pale, 2, 2);
        top -= .041f;
    }
    if (!game.profile.speedometer) return;
    const auto current = PED::GET_VEHICLE_PED_IS_USING(game.player, FALSE);
    if (!current.valid() || !ENTITY::DOES_ENTITY_EXIST(current)) return;
    const float speed = ENTITY::GET_ENTITY_SPEED(current);
    if (!std::isfinite(speed) || speed < 0.f) return;
    const int unit = game.profile.speedUnit;
    const bool right = (game.profile.speedCorner & 1) != 0;
    const float y = game.profile.speedCorner >= 2 ? .917f : .054f;
    const std::string label = unit == 2 ? std::format("{:.0f} km/h    {:.0f} mph", speed * 3.6f, speed * 2.23694f)
        : unit ? std::format("{:.0f} mph", speed * 2.23694f) : std::format("{:.0f} km/h", speed * 3.6f);
    const float width = getTextWidth(label.c_str(), .023f) + .022f;
    const float x = right ? .966f - width : .034f;
    drawRect(x, y, width, .042f, theme::panel);
    drawRect(x, y, .002f, .042f, theme::accent);
    drawText(label.c_str(), x + .012f, y + .009f, .023f, theme::pale, 0);
}

void Menu::draw() {
    const auto& view = stack.back();
    constexpr float width = .358f, row = .040f;
    const float x = game.profile.menu.x / float(MenuPosition::scale);
    const float y = game.profile.menu.y / float(MenuPosition::scale);
    const float start = x + .012f, right = x + width - .012f, body = y + .112f;
    const int length = static_cast<int>(view.matches.size());
    const int count = std::min(visible, length - view.first);
    const int rowsShown = view.filtering ? std::min(visible, static_cast<int>(view.page->items.size())) : count;
    const auto bottom = body + std::max(rowsShown, 1) * row + .007f;
    const bool editing = view.filtering || renaming || (binding && !removing);
    const bool modal = binding || confirmation || number || renaming;
    const float keysTop = bottom + .079f;
    const float buttons = keysTop + (editing ? .176f : number ? .093f : 0.f);
    const float height = buttons + .061f - y;
    const auto* current = length ? view.matches[view.selected] : nullptr;
    const auto& mouse = pointer.last;
    targets.clear();
    const auto button = [&](float left, float top, float w, float h, DWORD vk, int index = -1) {
        targets.push_back({HitArea::Button, left, top, w, h, vk, index});
        return pointer.active && mouse.inside && !pointer.dragging && !pointer.scrolling &&
            mouse.x >= left && mouse.x < left + w && mouse.y >= top && mouse.y < top + h;
    };
    const auto trimText = [](std::string text, float limit, float size) {
        if (getTextWidth(text.c_str(), size) <= limit) return text;
        const float tail = getTextWidth("...", size);
        while (!text.empty() && getTextWidth(text.c_str(), size) > limit - tail) {
            size_t cut = text.size() - 1;
            while (cut && (static_cast<unsigned char>(text[cut]) & 0xc0) == 0x80) --cut;
            text.resize(cut);
        }
        return text + "...";
    };

    drawGradient(x + .003f, y + .006f, width, height, theme::shade, theme::shade, 0, .014f, 0);
    drawGradient(x, y, width, height, theme::panel, theme::panel, 0, .014f, 0);
    drawGradient(x, y, width, .061f, theme::strip, theme::panel, 1, .014f, 0);
    targets.push_back({HitArea::Title, x, y, width, .061f});
    drawArt("icons/avatar-penguin", start + .013f, y + .031f, .049f);
    drawText("Peng Boy", start + .031f, y + .011f, .028f, theme::pale, 0);
    drawArt("icons/grip-horizontal", x + width * .5f, y + .031f, .032f, pointer.dragging ? 1.f : .65f);
    const std::string mode = !game.supported ? "GAME CHANGES OFF" : game.saving ? "SAVING" :
        game.lead < 0 ? "WAITING" : game.lead == Jason ? "JASON" : "LUCIA";
    drawText(mode.c_str(), right - .029f, y + .02f, .016f, game.supported ? theme::accent : theme::notice, 2);
    const bool closing = button(right - .023f, y + .005f, .03f, .05f, VK_F2);
    drawArt("icons/close", right - .007f, y + .031f, closing ? .037f : .031f);
    drawRect(start, y + .061f, right - start, .001f, theme::line);

    const bool canBack = stack.size() > 1 || modal || view.filtering || !view.search.empty();
    if (canBack) {
        const bool hot = button(x + .004f, y + .063f, .029f, .046f, VK_ESCAPE);
        drawArt("icons/arrow-left", start + .007f, y + .086f, hot ? .036f : .031f);
    }
    auto heading = view.page->title;
    if (renaming) heading = "Name  /  " + nameDraft + "_";
    else if (view.filtering || !view.search.empty())
        heading = (view.page->searchChildren ? heading : "Find") + "  /  " + view.search + (view.filtering ? "_" : "");
    const float headingX = start + (canBack ? .023f : 0.f);
    const auto index = std::format("{} / {}", length ? view.selected + 1 : 0, length);
    const auto counter = right - .03f;
    const auto available = counter - getTextWidth(index.c_str(), .017f) - headingX - .01f;
    drawText(trimText(heading, available, .022f).c_str(), headingX, y + .068f, .022f, theme::pale, 0);
    drawText(index.c_str(), counter, y + .074f, .017f, theme::soft, 2);
    if (!modal) {
        const bool reset = view.filtering || !view.search.empty();
        const bool hot = button(right - .023f, y + .063f, .03f, .046f, reset ? VK_ESCAPE : VK_OEM_2);
        drawArt(reset ? "icons/search-x" : "icons/search", right - .007f, y + .085f, hot ? .037f : .032f);
    }

    if (!length) drawText("No matches", start, body + .006f, .019f, theme::soft, 0);
    for (int i = 0; i < count; ++i) {
        const int entry = view.first + i;
        const auto& item = *view.matches[entry];
        const bool highlight = &item == current;
        const float top = body + i * row;
        const float center = top + row * .5f;
        if (!modal) button(x + .005f, top, width - .016f, row, VK_RETURN, entry);
        if (highlight) drawGradient(x + .005f, top, width - .016f, row, theme::accent, theme::accent, 1, .008f, 0);
        const auto labelX = start + (item.icon || item.swatch ? .025f : 0.f);
        if (item.icon) drawArt(item.icon, start + .009f, center, .034f);
        if (item.swatch) drawRect(start, top + .007f, .015f, row - .014f, item.swatch);
        auto value = item.value ? item.value() : std::string();
        float edge = right - .006f;
        if (!item.destination.empty()) {
            drawArt("icons/chevron-right", edge - .006f, center, .027f);
            edge -= .024f;
        }
        float limit = edge;
        if (confirmation == &item) {
            const auto span = getTextWidth("Confirm", .0175f) + .018f;
            const auto left = edge - span;
            const bool hot = button(left, top, span, row, VK_RETURN, entry);
            drawGradient(left, top + .003f, span, row - .006f, theme::dark, theme::dark, 1, .006f, 0);
            drawText("Confirm", left + span * .5f, top + .008f, .0175f, hot ? theme::pale : theme::accent, 1);
            limit = left - .012f;
        } else if (item.adjustable) {
            value = trimText(value, .115f, .0175f);
            const auto span = std::max(.036f, getTextWidth(value.c_str(), .0175f) + .009f);
            const auto plus = edge - .006f, minus = plus - span - .023f;
            const bool less = !modal && button(minus - .0115f, top, .023f, row, VK_LEFT, entry);
            const bool more = !modal && button(plus - .0115f, top, .023f, row, VK_RIGHT, entry);
            drawArt("icons/chevron-left", minus, center, less ? .034f : .028f);
            drawArt("icons/chevron-right", plus, center, more ? .034f : .028f);
            drawText(value.c_str(), (plus + minus) * .5f, top + .008f, .0175f, highlight ? theme::dark : theme::pale, 1);
            limit = minus - .018f;
        } else if (!value.empty()) {
            const bool shortcutList = view.page == &pages.at("keys") || (pages.contains("assign") && view.page == &pages.at("assign"));
            bool illustrated = false;
            if (shortcutList) {
                std::string_view remaining = value;
                float offset = edge;
                while (!remaining.empty()) {
                    const auto separator = remaining.rfind(" + ");
                    auto cap = separator == std::string_view::npos ? remaining : remaining.substr(separator + 3);
                    if (cap == "`") cap = "Tilda";
                    const bool numpad = cap.starts_with("Num ");
                    if (numpad) cap.remove_prefix(4);
                    const float w = .036f * aspect;
                    if (!drawArt(std::string("prompts/") + std::string(cap), offset - w * .5f, center, .036f)) break;
                    illustrated = true;
                    offset -= w + .002f;
                    if (numpad) {
                        drawText("Num", offset, top + .009f, .016f, highlight ? theme::dark : theme::soft, 2);
                        offset -= getTextWidth("Num", .016f);
                    }
                    if (separator == std::string_view::npos) break;
                    remaining = remaining.substr(0, separator);
                }
                if (illustrated) limit = offset - .007f;
            }
            if (!illustrated) {
                value = trimText(value, .158f, .0175f);
                const bool on = value == "On" || value == "Locked" || value == "Selected" || value == "Matched";
                drawText(value.c_str(), edge, top + .008f, .0175f, highlight ? theme::dark : on ? theme::good : theme::soft, 2);
                limit -= getTextWidth(value.c_str(), .0175f) + .012f;
            }
        }
        const auto name = trimText(item.title, limit - labelX, .019f);
        drawText(name.c_str(), labelX, top + .0065f, .019f, highlight ? theme::dark : theme::pale, 0);
    }
    if (length > visible) {
        const auto track = visible * row;
        const auto thumb = std::max(.026f, visible * track / length);
        const auto top = body + (track - thumb) * view.first / (length - visible);
        drawGradient(right + .004f, body, .0035f, track, theme::line, theme::line, 0, .003f, 0);
        drawGradient(right + .004f, top, .0035f, thumb, theme::accent, theme::accent, 0, .003f, 0);
        if (!modal) targets.push_back({HitArea::Scrollbar, right + .001f, body, .011f, track, 0, -1, thumb});
    }
    drawGradient(x, bottom, width, height - (bottom - y), theme::strip, theme::strip, 0, .014f, 0);
    std::string message = current ? current->help : "Clear the search to restore the full list.";
    auto ink = theme::soft;
    if (confirmation) {
        message = "Confirm  /  " + confirmation->title + ". " + confirmation->help;
        ink = theme::notice;
    } else if (binding) {
        const auto assigned = shortcut(binding->id);
        message = "Shortcut  /  " + binding->title + (assigned.empty() ? "" : "   /   " + assigned);
        if (!removing) message += game.now < game.noticeUntil ? "\n" + game.notice :
            "\nPick a modifier and a key, or type a shortcut.";
        else message += "\nRemove this shortcut? The action stays available.";
        ink = theme::accent;
    } else if (number) {
        const auto& entry = *number;
        if (entry.lead >= 0)
            message = std::format("{}  /  {}     Step  {}\nEnter an amount or change the selected place value.", entry.title, dollars(entry.entered), dollars(entry.place));
        else
            message = std::format("{}  /  {}     Step  {}\nEnter a number from 1 to {}.", entry.title, entry.entered, entry.place, entry.maximum);
        ink = theme::accent;
    } else if (renaming) {
        message = "Enter a location name. Use Backspace to edit.";
        ink = theme::accent;
    } else if (game.now < game.noticeUntil && !game.notice.empty()) {
        message = game.notice;
        ink = theme::notice;
    }
    for (int line = 0; line < 3 && !message.empty(); ++line) {
        size_t end = std::min(message.size(), message.find('\n'));
        while (end && getTextWidth(message.substr(0, end).c_str(), .017f) > right - start) {
            const auto space = message.rfind(' ', end - 1);
            if (space == std::string::npos || space == 0) break;
            end = space;
        }
        const auto sentence = trimText(line == 2 ? message : message.substr(0, end), right - start, .017f);
        drawText(sentence.c_str(), start, bottom + .007f + line * .021f, .017f, ink, 0);
        message.erase(0, end + 1);
    }

    const auto keyButton = [&](float left, float top, float w, DWORD key, std::string_view cap, const char* text = "", bool selected = false) {
        const bool hot = button(left, top, w, .041f, key);
        const auto fill = selected ? theme::accent : hot ? theme::line : theme::panel;
        drawGradient(left + .0012f, top + .001f, w - .0024f, .039f, fill, fill, 0, .006f, 0);
        const float h = .038f, icon = h * aspect;
        const float gap = cap.empty() || !*text ? 0.f : .003f;
        const float label = getTextWidth(text, .016f);
        const float size = (cap.empty() ? 0.f : icon) + (cap == "Ctrl+F" ? icon : 0.f);
        const float at = left + (w - size - gap - label) * .5f;
        if (!cap.empty()) {
            if (cap == "Ctrl+F") {
                drawArt("prompts/Ctrl", at + icon * .5f, top + .0205f, h);
                drawArt("prompts/F", at + icon * 1.5f, top + .0205f, h);
            } else drawArt(std::string("prompts/") + std::string(cap), at + icon * .5f, top + .0205f, h);
        }
        if (*text) drawText(text, at + size + gap, top + .009f, .016f, selected ? theme::dark : theme::pale, 0);
    };
    const auto span = right - start;
    if (editing || number) {
        constexpr std::string_view rows[] = {"1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM"};
        const float cell = span / 10;
        for (int line = 0; line < (editing ? 4 : 1); ++line) {
            const auto top = keysTop + line * .043f;
            const auto letters = rows[line];
            for (size_t i = 0; i < letters.size(); ++i)
                keyButton(start + static_cast<float>(i) * cell, top, cell, letters[i], letters.substr(i, 1));
            if (line == 2) {
                if (binding) keyButton(right - cell, top, cell, VK_CONTROL, "Ctrl", "", (pointer.modifiers & controlKey) != 0);
                else keyButton(right - cell, top, cell, VK_BACK, "Backspace");
            } else if (line == 3) {
                if (binding) {
                    keyButton(right - 3 * cell, top, cell, VK_SHIFT, "Shift", "", (pointer.modifiers & shiftKey) != 0);
                    keyButton(right - 2 * cell, top, 2 * cell, VK_NUMLOCK, "", "Numpad", pointer.numpad);
                } else keyButton(right - 3 * cell, top, 3 * cell, VK_SPACE, "Space");
            }
        }
    }
    if (number) {
        const float cell = span / 6, top = keysTop + .043f;
        keyButton(start, top, cell, VK_LEFT, "Arrow_Left");
        keyButton(start + cell, top, cell, VK_RIGHT, "Arrow_Right");
        keyButton(start + cell * 2, top, cell, VK_UP, "Arrow_Up");
        keyButton(start + cell * 3, top, cell, VK_DOWN, "Arrow_Down");
        keyButton(start + cell * 4, top, cell, VK_BACK, "Backspace");
        keyButton(start + cell * 5, top, cell, VK_DELETE, "Del", "Clear");
    }
    if (confirmation || number || renaming || view.filtering) {
        keyButton(start, buttons, span * .5f, VK_RETURN, "Enter", confirmation ? "Confirm" : number ? (number->lead < 0 ? "Save" : "Save target") : renaming ? "Save name" : "Show results");
        keyButton(start + span * .5f, buttons, span * .5f, VK_ESCAPE, "Esc", view.filtering ? "Clear search" : "Cancel");
    } else if (binding) {
        const bool assigned = !shortcut(binding->id).empty();
        const float cell = span / (removing ? 3 : assigned ? 2 : 1);
        if (removing) keyButton(start, buttons, cell, VK_RETURN, "Enter", "Remove shortcut");
        if (assigned) keyButton(right - 2 * cell, buttons, cell, VK_TAB, "Tab", removing ? "Replace" : "Remove shortcut");
        keyButton(right - cell, buttons, cell, VK_ESCAPE, "Esc", "Cancel");
    } else {
        const bool bindable = current && actions.contains(current->id);
        const bool longList = length > visible && !bindable;
        const float cell = span / 4;
        keyButton(start, buttons, cell, VK_RETURN, pointer.moved ? "Mouse_Left" : "Enter", "Select");
        keyButton(start + cell, buttons, cell, VK_ESCAPE, pointer.moved ? "Mouse_Right" : "Esc", "Back");
        keyButton(start + 2 * cell, buttons, cell, VK_OEM_2, "Ctrl+F", "Find");
        if (bindable) keyButton(right - cell, buttons, cell, VK_TAB, pointer.moved ? "Mouse_Middle" : "Tab", "Shortcut");
        else if (longList) {
            keyButton(right - cell, buttons, cell * .5f, VK_PRIOR, "Page_Up");
            keyButton(right - cell * .5f, buttons, cell * .5f, VK_NEXT, "Page_Down");
        } else keyButton(right - cell, buttons, cell, VK_F2, "F2", "Close");
    }
    if (pointer.active && mouse.inside) {
        CURSORINFO cursor{sizeof(CURSORINFO)};
        RECT clip{};
        const bool hidden = GetCursorInfo(&cursor) && !(cursor.flags & CURSOR_SHOWING);
        const bool pinned = GetClipCursor(&clip) && clip.right - clip.left <= 4 && clip.bottom - clip.top <= 4;
        if (hidden || pinned) drawArt("icons/cursor", mouse.x + .011f * aspect, mouse.y + .017f, .036f);
    }
}
}
