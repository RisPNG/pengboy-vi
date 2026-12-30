#include "menu.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <span>
#include <tuple>

namespace victory {
namespace theme {
constexpr Key shade = 0x05040d66, panel = 0x11101bef, base = 0x080912ec, strip = 0x080712f5;
constexpr Key night = 0x180d28ff, clear = night & 0xffffff00, tint = 0x1d093927;
constexpr Key accent = 0xff94b1ff, sunrise = 0xffb68fff, pale = 0xfffcf9ff, soft = 0xd1cedbff;
constexpr Key dark = 0x1a101dff, good = 0x67e2c9ff, line = 0xefebff40, hover = 0xf8f6ff26;
constexpr Key notice = 0xffd887ff;
constexpr Key hudShade = 0x06070ab8, hudFade = 0x06070a47, hudOutline = 0x09090bef, hudShadow = 0x000000bc;
constexpr Key hudTitle = 0xffffffff, hudDetail = 0xe2e4e7ff;
constexpr VhTextStyle wordmark{
    .size = sizeof(VhTextStyle), .font = 1, .textSize = .043f, .rgba = hudTitle, .rgbaBottom = pale,
    .outline = .0018f, .outlineRgba = dark, .shadowY = .002f, .shadowBlur = .002f, .shadowRgba = hudShadow,
    .tracking = .0008f
};
constexpr VhTextStyle actionText{
    .size = sizeof(VhTextStyle), .font = 2, .textSize = .023f, .rgba = hudTitle, .rgbaBottom = hudTitle,
    .outline = .0013f, .outlineRgba = hudOutline, .shadowY = .0016f, .shadowBlur = .0012f, .shadowRgba = hudShadow
};
constexpr VhTextStyle detailText{
    .size = sizeof(VhTextStyle), .font = 2, .textSize = .0185f, .rgba = hudDetail, .rgbaBottom = hudDetail,
    .outline = .001f, .outlineRgba = hudOutline, .shadowY = .0012f, .shadowBlur = .001f, .shadowRgba = hudShadow
};
}

bool Menu::drawArt(std::string_view name, float x, float y, float height, float width) {
    auto image = textures.find(name);
    if (image == textures.end()) {
        const auto file = game.path.parent_path() / "assets" / (std::string(name) + ".png");
        const auto path = file.u8string();
        const int id = createTexture(reinterpret_cast<const char*>(path.c_str()));
        if (id < 0) return false;
        Artwork art{id};
        if (name == "hud/wanted") art = {id, 136, 129};
        else if (name.starts_with("hud/")) getImageInfo(id, &art.width, &art.height, nullptr, nullptr);
        image = textures.emplace(name, art).first;
    }
    const auto& art = image->second;
    if (!art.width || !art.height) {
        if (!width) width = height * aspect;
        drawImage(art.id, x - width * .5f, y - height * .5f, width, height, 1.f);
        return true;
    }
    float w = static_cast<float>(art.width), h = static_cast<float>(art.height);
    if (width > 0.f) {
        const float scale = std::max(width / (aspect * w), height / h);
        w = width / (aspect * scale);
        h = height / scale;
    } else {
        const float scale = height / std::max(w, h);
        width = w * scale * aspect;
        height = h * scale;
    }
    drawImagePart(art.id, (art.width - w) * .5f, (art.height - h) * .5f, w, h,
        x - width * .5f, y - height * .5f, width, height, 1.f);
    return true;
}

Menu::VehiclePrompt::VehiclePrompt(VehicleAction selected) : target(selected) {
    if (!target.car.valid()) return;
    const auto model = std::ranges::find(catalog::allVehicles, target.model, &Choice::key);
    if (model != catalog::allVehicles.end()) {
        const std::string_view type(model->group);
        if (type == "Motorbikes" || type.starts_with("Bicycles")) icon = "hud/bike";
        else if (type.starts_with("Boats")) icon = "hud/boat";
        else if (type == "Flyers") icon = VEHICLE::IS_THIS_MODEL_A_HELI(target.model) ? "hud/helicopter" : "hud/plane";
    }
    if (target.service == Service::Unflip) caption = "FLIP UPRIGHT";
    else if (target.issues) {
        caption = target.service == Service::Unlock ? "UNLOCK & CLEAR SECURITY" : "REMOVE SECURITY";
        constexpr std::tuple<SecurityState::Issue, const char*, const char*> issues[] = {
            {SecurityState::Doors, "DOORS", "UNLOCK VEHICLE"},
            {SecurityState::Stolen, "STOLEN", nullptr},
            {SecurityState::Ignition, "IGNITION", "UNLOCK IGNITION"},
            {SecurityState::Alarm, "ALARM", "DISABLE ALARM"},
            {SecurityState::Tracker, "TRACKER", "REMOVE TRACKER"}
        };
        for (const auto& [issue, name, prompt] : issues) {
            if (target.issues == issue) {
                caption = prompt;
                break;
            }
            if (!(target.issues & issue)) continue;
            if (!details.empty()) details += " / ";
            details += name;
        }
    }
}

void Menu::drawHud() {
    if (game.vehicles.remaining || game.now >= nextVehicleCheck) {
        if (!game.vehicles.remaining) nextVehicleCheck = game.now + 250;
        game.scanVehicles(Service::Context, 64);
        if (!game.vehicles.remaining && vehicle.target != game.vehicles.best)
            vehicle = VehiclePrompt(game.vehicles.best);
    }
    const char* law = game.police.finishAt ? nullptr :
        game.police.pursuit ? "CLEAR WANTED & HEAT" : game.police.records ? "CLEAR POLICE HEAT" :
        game.police.reports ? "CLEAR CRIME REPORTS" : nullptr;
    const char* lawIcon = game.police.pursuit ? "hud/wanted" : "hud/known";
    const float left = .034f * aspect;
    const float textX = left + .071f * aspect;
    constexpr float row = .039f, gap = .004f;
    const float vehicleHeight = vehicle.details.empty() ? row : .060f;
    const float groupHeight = (vehicle.caption ? vehicleHeight : 0.f) + (law ? row : 0.f) + (vehicle.caption && law ? gap : 0.f);
    float bottom = (1.f + groupHeight) * .5f;
    for (const auto& [key, icon, caption, extra, height] : {
        std::tuple{"F3", vehicle.icon, vehicle.caption, vehicle.details.c_str(), vehicleHeight}, std::tuple{"F4", lawIcon, law, "", row}
    }) {
        if (!caption) continue;
        static const int heading = textStyleCreate(&theme::actionText);
        static const int detail = textStyleCreate(&theme::detailText);
        const float textWidth = std::max(getTextWidthFont(caption, theme::actionText.textSize, theme::actionText.font),
            *extra ? getTextWidthFont(extra, theme::detailText.textSize, theme::detailText.font) : 0.f);
        const float top = bottom - height;
        const float middle = top + row * .5f;
        drawGradient(left, top, textX - left + textWidth + .016f * aspect, height, theme::hudShade, theme::hudFade, 1, .004f, 0);
        const float keyX = left + .0205f * aspect;
        if (!drawArt(std::string("prompts/") + key, keyX, middle, .038f))
            drawText(key, keyX, middle - .0105f, .018f, theme::hudTitle, 1);
        drawArt(icon, left + .052f * aspect, middle, .025f);
        for (const auto& [label, y, id, style] : {
            std::tuple{caption, top + .006f, heading, &theme::actionText},
            std::tuple{extra, top + .034f, detail, &theme::detailText}
        }) {
            if (!*label) continue;
            if (id >= 0) drawTextStyled(label, textX, y, 0, 0, id);
            else drawTextFont(label, textX, y, style->textSize, style->rgba, 0, style->font);
        }
        bottom = top - gap;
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
    const float width = getTextWidthFont(label.c_str(), .026f, 2) + .026f;
    const float x = right ? .966f - width : .034f;
    drawGradient(x, y, width, .042f, theme::hudShade, theme::hudFade, 1, .004f, 0);
    drawGradient(x, y + .04f, width, .002f, theme::accent, theme::sunrise, 1, 0, 0);
    drawTextFont(label.c_str(), x + width * .5f, y + .005f, .026f, theme::pale, 1, 2);
}

void Menu::draw() {
    auto& view = stack.back();
    constexpr float width = .358f, row = .039f, banner = .100f, bar = .048f;
    const float x = game.profile.menu.x / float(MenuPosition::scale);
    const float y = game.profile.menu.y / float(MenuPosition::scale);
    const float start = x + .012f, right = x + width - .012f, body = y + banner + bar;
    const int length = static_cast<int>(view.matches.size());
    const int visible = view.filtering ? searchRows : pageRows;
    view.first = std::clamp(view.first, std::max(0, view.selected - visible + 1), std::min(view.selected, std::max(0, length - visible)));
    const int count = std::min(visible, length - view.first);
    const int rowsShown = view.filtering ? visible : count;
    const auto bottom = body + std::max(rowsShown, 1) * row;
    const bool editing = view.filtering || renaming || (binding && !removing);
    const bool modal = binding || confirmation || number || renaming;
    const float keysTop = bottom + .081f;
    const float buttons = keysTop + (editing ? .176f : number ? .093f : 0.f);
    const float height = buttons + .051f - y;
    const auto* current = length ? view.matches[view.selected] : nullptr;
    const auto& mouse = pointer.last;
    targets.clear();
    const auto button = [&](float left, float top, float w, float h, DWORD vk, int index = -1) {
        targets.push_back({HitArea::Button, left, top, w, h, vk, index});
        return pointer.active && mouse.inside && !pointer.dragging && !pointer.scrolling &&
            mouse.x >= left && mouse.x < left + w && mouse.y >= top && mouse.y < top + h;
    };
    const auto trimText = [](std::string text, float limit, float size, int font = 0) {
        if (getTextWidthFont(text.c_str(), size, font) <= limit) return text;
        const float tail = getTextWidthFont("...", size, font);
        while (!text.empty() && getTextWidthFont(text.c_str(), size, font) > limit - tail) {
            size_t cut = text.size() - 1;
            while (cut && (static_cast<unsigned char>(text[cut]) & 0xc0) == 0x80) --cut;
            text.resize(cut);
        }
        return text + "...";
    };

    drawGradient(x + .0025f, y + .005f, width, height, theme::shade, theme::shade, 0, .004f, 0);
    drawGradient(x, y, width, height, theme::panel, theme::base, 0, .004f, 0);
    targets.push_back({HitArea::Title, x, y, width, banner});
    const float sceneWidth = width * .59f;
    drawRect(x, y, width, banner, theme::night);
    drawArt("hud/coast", x + width - sceneWidth * .5f, y + banner * .5f, banner, sceneWidth);
    drawGradient(x + width - sceneWidth, y, sceneWidth * .72f, banner, theme::night, theme::clear, 1, 0, 0);
    drawGradient(x, y, width, banner, theme::clear, theme::tint, 0, 0, 0);
    drawArt(stack.size() == 1 ? "hud/title" : "hud/vi", start + .050f * aspect, y + banner * .5f, .098f);
    const auto titleX = start + .116f * aspect;
    static const int title = textStyleCreate(&theme::wordmark);
    if (title >= 0) drawTextStyled("PENG BOY", titleX, y + .010f, 0, 0, title);
    else drawTextFont("PENG BOY", titleX, y + .010f, theme::wordmark.textSize, theme::pale, 0, theme::wordmark.font);
    const char* mode = !game.supported ? "GAME CHANGES OFF" : game.saving ? "SAVING" :
        game.lead < 0 ? "WAITING" : game.lead == Jason ? "JASON" : "LUCIA";
    drawText(mode, titleX + .0008f, y + .061f, .017f, game.supported ? theme::pale : theme::notice, 0);
    const float toolX = right - .006f;
    const bool closing = button(toolX - .014f, y + .002f, .028f, .043f, VK_F2);
    const auto closeFill = closing ? theme::accent : theme::hudShade;
    drawGradient(toolX - .016f * aspect, y + .009f, .032f * aspect, .032f, closeFill, closeFill, 0, .016f, 0);
    drawText("×", toolX, y + .007f, .024f, closing ? theme::dark : theme::pale, 1);
    const float barY = y + banner;
    drawGradient(x, barY, width, bar, theme::strip, theme::base, 1, 0, 0);
    drawGradient(x, barY, width, .0025f, theme::accent, theme::sunrise, 1, 0, 0);
    drawRect(x, body - .001f, width, .001f, theme::line);
    const bool canBack = stack.size() > 1 || modal || view.filtering || !view.search.empty();
    float headingX = start;
    if (canBack) {
        const bool hot = button(x, barY, .032f, bar, VK_ESCAPE);
        drawText("←", start + .003f, barY + .005f, .025f, hot ? theme::pale : theme::accent, 1);
        headingX += .019f;
    }
    if (view.page->icon) {
        drawArt(view.page->icon, headingX + .013f * aspect, barY + .025f, .026f);
        headingX += .037f * aspect;
    }
    auto heading = view.page->title;
    if (renaming) heading = "Name  /  " + nameDraft + "_";
    else if (view.filtering || !view.search.empty())
        heading = (view.page->searchChildren ? heading : "Find") + "  /  " + view.search + (view.filtering ? "_" : "");
    const auto index = std::format("{} / {}", length ? view.selected + 1 : 0, length);
    const auto counter = modal ? right : right - .026f;
    const auto available = counter - getTextWidthFont(index.c_str(), .021f, 3) - headingX - .01f;
    drawText(trimText(heading, available, .021f).c_str(), headingX, barY + .009f, .021f, theme::pale, 0);
    drawTextFont(index.c_str(), counter, barY + .012f, .021f, theme::soft, 2, 3);
    if (!modal) {
        const bool reset = view.filtering || !view.search.empty();
        const bool hot = button(toolX - .014f, barY, .028f, bar, reset ? VK_ESCAPE : VK_OEM_2);
        if (reset) drawText("×", toolX, barY + .004f, .028f, hot ? theme::pale : theme::accent, 1);
        else drawArt("hud/search", toolX, barY + .025f, hot ? .030f : .026f);
    }

    if (!length) drawText("No matches", start, body + .006f, .019f, theme::soft, 0);
    const auto entries = std::span(view.matches).subspan(view.first, count);
    const bool illustratedRows = std::ranges::any_of(entries,
        [](const Option* item) { return item->icon || item->swatch; });
    for (int i = 0; i < count; ++i) {
        const int entry = view.first + i;
        const auto& item = *entries[i];
        const bool highlight = &item == current;
        const float top = body + i * row;
        const float center = top + row * .5f;
        if (!modal) button(x, top, width - (length > visible ? .010f : 0.f), row, VK_RETURN, entry);
        if (highlight) drawGradient(x, top, width, row, theme::accent, theme::sunrise, 1, 0, 0);
        const auto ink = highlight ? theme::dark : theme::pale;
        const auto labelX = start + (illustratedRows ? .045f * aspect : 0.f);
        if (item.icon) drawArt(item.icon, start + .016f * aspect, center, .030f);
        if (item.swatch) {
            drawGradient(start, center - .014f, .028f * aspect, .028f, item.swatch, item.swatch, 0, .014f, 0);
            drawGradient(start, center - .014f, .028f * aspect, .028f, ink, ink, 0, .014f, .0014f);
        }
        auto value = item.value ? item.value() : std::string();
        float edge = right - (length > visible ? .005f : 0.f);
        if (!item.destination.empty()) {
            drawText("›", edge - .005f, top - .005f, .032f, ink, 1);
            edge -= .019f;
        }
        float limit = edge;
        if (confirmation == &item) {
            const auto span = getTextWidth("Confirm", .0175f) + .018f;
            const auto left = edge - span;
            const bool hot = button(left, top, span, row, VK_RETURN, entry);
            drawGradient(left, top + .003f, span, row - .006f, theme::dark, theme::dark, 1, .004f, 0);
            drawText("Confirm", left + span * .5f, top + .008f, .0175f, hot ? theme::pale : theme::accent, 1);
            limit = left - .012f;
        } else if (item.adjustable) {
            value = trimText(value, .115f, .020f, 3);
            const auto span = std::max(.036f, getTextWidthFont(value.c_str(), .020f, 3) + .009f);
            const auto plus = edge - .006f, minus = plus - span - .023f;
            const bool less = !modal && button(minus - .0115f, top, .023f, row, VK_LEFT, entry);
            const bool more = !modal && button(plus - .0115f, top, .023f, row, VK_RIGHT, entry);
            drawText("‹", minus, top - .006f, .032f, less ? theme::pale : ink, 1);
            drawText("›", plus, top - .006f, .032f, more ? theme::pale : ink, 1);
            drawTextFont(value.c_str(), (plus + minus) * .5f, top + .008f, .020f, ink, 1, 3);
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
                value = trimText(value, .158f, .020f, 3);
                const bool on = value == "On" || value == "Locked" || value == "Selected" || value == "Matched";
                drawTextFont(value.c_str(), edge, top + .008f, .020f, highlight ? theme::dark : on ? theme::good : theme::soft, 2, 3);
                limit -= getTextWidthFont(value.c_str(), .020f, 3) + .012f;
            }
        }
        const auto name = trimText(item.title, limit - labelX, .020f);
        drawText(name.c_str(), labelX, top + .005f, .020f, ink, 0);
    }
    if (length > visible) {
        const auto track = visible * row;
        const auto thumb = std::max(.026f, visible * track / length);
        const auto top = body + (track - thumb) * view.first / (length - visible);
        drawGradient(right + .004f, body, .0035f, track, theme::line, theme::line, 0, .003f, 0);
        drawGradient(right + .004f, top, .0035f, thumb, theme::pale, theme::pale, 0, .003f, 0);
        if (!modal) targets.push_back({HitArea::Scrollbar, right + .001f, body, .011f, track, 0, -1, thumb});
    }
    drawGradient(x, bottom, width, height - (bottom - y), theme::panel, theme::strip, 0, .004f, 0);
    drawRect(x, bottom, width, .001f, theme::line);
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
        message = "Enter a name. Use Backspace to edit.";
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
        drawText(sentence.c_str(), start, bottom + .005f + line * .022f, .017f, ink, 0);
        message.erase(0, end + 1);
    }

    drawRect(start, buttons - .005f, right - start, .001f, theme::line);
    const auto keyButton = [&](float left, float top, float w, DWORD key, std::string_view cap, const char* text = "", bool selected = false) {
        const bool hot = button(left, top, w, .041f, key);
        if (selected || hot || top < buttons) {
            const auto fill = selected ? theme::accent : hot ? theme::line : theme::hover;
            drawGradient(left + .001f, top + .001f, w - .002f, .039f, fill, fill, 0, .003f, 0);
        }
        const float h = .038f, icon = h * aspect;
        const float gap = cap.empty() || !*text ? 0.f : .003f;
        const float label = getTextWidthFont(text, .020f, 3);
        const float size = (cap.empty() ? 0.f : icon) + (cap == "Ctrl+F" ? icon : 0.f);
        const float at = left + (w - size - gap - label) * .5f;
        if (!cap.empty()) {
            if (cap == "Ctrl+F") {
                drawArt("prompts/Ctrl", at + icon * .5f, top + .0205f, h);
                drawArt("prompts/F", at + icon * 1.5f, top + .0205f, h);
            } else drawArt(std::string("prompts/") + std::string(cap), at + icon * .5f, top + .0205f, h);
        }
        if (*text) drawTextFont(text, at + size + gap, top + .009f, .020f, selected ? theme::dark : theme::pale, 0, 3);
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
        if (hidden || pinned) {
            for (const auto& [size, inset, color] : {std::tuple{.030f, 0.f, theme::dark}, std::tuple{.023f, .002f, theme::pale}}) {
                const float px = mouse.x + inset * aspect, py = mouse.y + 2 * inset;
                const float w = size * aspect;
                const float arrow[] = {px, py, px + .73f * w, py + .67f * size, px + .31f * w, py + .65f * size, px, py + size};
                drawPoly(arrow, 4, color);
            }
        }
    }
}
}
