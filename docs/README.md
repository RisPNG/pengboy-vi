# Peng Boy reference

[Installation](../README.md#install) / [Controls](#controls) / [Appearance](#appearance) / [Gameplay](#gameplay) / [Troubleshooting](#troubleshooting) / [Build](#build-and-test) / [Release](#release-a-version)

Peng Boy is a Windows x64 ViceHook plugin for the Xbox Series 1.0.2.1 build of GTA VI. The game keeps running while the menu is open. The keyboard and mouse control the menu. Your controller still controls the game.

## Install, update, or remove

Follow the [installation steps](../README.md#install) with the game closed. The release ZIP contains the plugin, artwork, notices, documentation, installer, and corresponding source. The GitHub source archives require a build.

The installer checks the Windows x64 ViceHook 0.36.0 DLL against its SHA-256, copies the plugin and its files, and verifies the copies. It saves replaced files in a dated directory under `PengBoy backups` beside `mods`. If the previous installation uses `VictoryTrainer.asi`, the installer moves that file to the backup and copies its profile only if Peng Boy has none.

The plugin still builds against the 0.29.2 SDK. The newer loader reduces the time spent checking memory during repeated appearance updates. For frame timing, set `perf_log=1` in the `[debug]` section of `mods\ViceHook.ini` and check `mods\ViceHook.log` after the save finishes loading.

| Path relative to the runtime | Purpose |
| --- | --- |
| `mods\ViceHook.dll` | Required loader |
| `mods\PengBoy.asi` | The trainer |
| `mods\PengBoy\assets` | Menu icons, HUD artwork, and keyboard and mouse prompts |
| `mods\PengBoy\profile.ini` | Preferences, shortcuts, saved locations, and looks for both leads |
| `mods\compat\pengboy\profile.ini` under the Tequila directory | Reserves F2, F3, and F4 for the plugin on Tequila |
| `mods\ViceHook.log` | Loader messages and the Peng Boy version |

To start with default preferences, close the game and rename `mods\PengBoy\profile.ini`. To disable the plugin, rename `PengBoy.asi` to `PengBoy.asi.disabled`. To remove it, keep a copy of your profile, then remove the plugin and its `PengBoy` directory. On Tequila, also remove the Peng Boy [key profile](#tequila). Other plugins may still need ViceHook.

Loading an earlier save can undo game progress. Active locks in the trainer profile apply again when that save loads. Release them first if you want the appearance, money, or other values in the earlier save.

## Controls

| Key | Action |
| --- | --- |
| Tap F2 | Open or close Peng Boy |
| Hold F2 for 0.65 seconds | Open the menu at the top left or reset its position on the current page |
| Drag the illustrated banner | Save a new position when you release the mouse, even across the screen edge |
| Left click | Select, confirm, or use the arrows beside a value |
| Right click | Go back or cancel |
| Wheel or scrollbar | Browse the list |
| Middle click | Manage an action's shortcut |
| F3 | Use the vehicle action shown on the left or clear a stolen flag silently |
| F4 | Release the wanted lock and clear pursuits, heat, and witness reports for both loaded leads |
| Print Screen | Use Windows screenshot controls with the menu open. Win+Shift+S also works as a Windows shortcut |
| Backtick (`` ` ``) | Open ViceHook's console |
| Up or Down | Move through a list |
| Left or Right | Adjust a value or turn a page |
| Page Up or Page Down | Jump by a page |
| Enter | Select or confirm |
| Esc or Backspace | Back or cancel |
| Ctrl+F or the magnifying glass | Search the current page. Type a query and press Enter or select **Show results** to browse the full list |
| Tab | Manage the highlighted action's keyboard shortcut |

The main menu shows the full Grand Theft Auto VI logo. Inside a section, the banner shows the VI mark and the section icon follows you through the menus. The cross on the banner closes Peng Boy. The cross beside a search clears the query.

While the menu is open, Peng Boy keeps held keys and quick taps out of the game. You can type in search without moving your character. Closing the menu returns keyboard controls and mouse look to the game. If you used **F6** to release the mouse beforehand, press it again in free roam to recapture it.

To check input after closing the menu, look for `[PengBoy] Keyboard released` and `[PengBoy] Mouse look released` in `mods\ViceHook.log`. These entries count the messages Peng Boy blocked without recording what you typed.

The first time you open Peng Boy it sits at the top left. Your next session uses the last position you saved. Hold **F2** if the panel is partly or completely offscreen. This resets its position without changing your other settings.

Click the magnifying glass to search. Use the on-screen keys or type with your keyboard, then click a result or **Show results**. A right chevron opens a submenu, including rows that show a lock or balance. The money editor has its own keypad. To assign a key with the mouse, middle-click the action, choose the modifiers, then click a character. Ctrl starts selected. Click **Numpad** to pick a number from the numeric keypad. Click **Remove shortcut** and confirm to delete a binding.

On Windows, Print Screen is reserved while the menu is open. If the game stays in front and the clipboard stays unchanged, Peng Boy requests the Snipping Tool toolbar through the installed Windows app alias. Under Wine, use the host desktop screenshot tool.

Open **Shortcuts** to review fixed and assigned keys. Use Ctrl+F there to find a key or an action. Select **Assign a shortcut** to browse actions, or highlight one anywhere in the trainer and press Tab. Press Ctrl or Shift together with a letter or number, or use a numpad digit. To remove an existing shortcut, press Tab again and Enter, or press Delete. Esc cancels. A shortcut runs with the menu closed. Avoid combinations you already use while playing. The trainer checks registered ViceHook conflicts. Function keys are reserved. The game still uses F5 for temporary on-foot controls.

The trainer ignores controller buttons and previous controller assignments. Save-changing bulk actions and transfers still require confirmation in the menu.

### Quick actions

With the menu closed, available actions appear halfway down the left edge of the screen. The F3 icon follows the type of vehicle. F4 shows a star during a pursuit or the recognition icon for heat and crime reports. When both are available, the police action sits above the vehicle action. The prompts disappear during character changes, fades, and autosaves.

- **F3 on foot** looks within 5 metres of a vehicle's centre. It checks stopped or slow vehicles on the ground (up to 1 m/s). Locked doors, a player-specific lock, or a blocked ignition qualify, including on scripted event vehicles. Recognised personal vehicles skip the unlock prompt. Face the car you want. F3 favours the eligible vehicle closest to your direction within 45 degrees either side. Distance breaks ties. If you face away from every candidate, the nearest eligible vehicle wins. If a car is on its side or roof, F3 sets it upright first. Press F3 again if it is locked.
- **F3 while driving or riding** checks the ignition, alarms, trackers, and theft status. A stolen flag alone leaves the HUD clear. You can still press F3 to clear it. If a stolen car has an alarm, the prompt lists both. A door lock alone does not trigger a prompt while driving.
- **One press clears vehicle security** for the selected vehicle. It unlocks the doors and ignition, clears the hotwire requirement, disables the alarm, clears the vehicle's theft and wanted flags, and removes known trackers. If you unlocked it on foot, Peng Boy checks again when you get in within the next minute. Start the engine normally. Fuel, damage, and the current police search stay unchanged.
- **Personal vehicles** keep their protection even when their map marker disappears while driving. Peng Boy can miss an unmarked personal vehicle. The driver prompt also skips scripted vehicles unless the game flags them as stolen. You can still flip an overturned personal car or choose **Vehicles > Remove vehicle security** manually.
- **F4** and **Player > Wanted level > Clear wanted & heat** release the wanted lock and check both loaded leads. Peng Boy clears the pursuit, search, and police recognition of faces, clothing, and vehicles. It also asks the game to forget outstanding witness reports and the lead’s involvement in robberies, even at zero stars. When it detects activity, it watches for delayed reports for 2.5 seconds and warns if activity remains. A mission or a new sighting can start another search.
- **CCTV** can contribute to police identification. F4 targets those police records. It leaves cameras and recorders in place. Separate local or cloud footage and mission objectives are outside the records Peng Boy can verify.

### Wanted level and missions

Select **Player > Wanted level**. Use the arrows on **Set wanted level** to choose 0 through 6, then select the row to apply. Adjusting a locked target applies it immediately. Six stars raises the normal five-star ceiling for that chase. The game can still restrict police activity.

**Lock wanted level** cycles through **Off**, **Soft**, and **Hard**. Zero prevents new stars. Higher settings keep the police in pursuit and cap the stars at your selection. Soft gives the story control during detected missions. Hard keeps applying during playable mission sections and can prevent objectives such as losing the police. Choose Off to release the lock and let an existing chase run normally. Use F4 to end it.

Soft and **Time & weather > Clock > System** wait for ViceHook to report that the story is running normally. Both pause when the story runner stops, enters a transition, or cannot be read, and resume when the runner is ticking again. This is a signal from the game, so a scripted event that leaves the runner ticking can still override a setting or need manual intervention.

### Camera and screen edges

- **Player > First person** switches the on-foot view. Turn it off to return control to the game. It releases the view in vehicles and scripted scenes and resumes when you are on foot again. Press **Tab** on the option to assign a shortcut.
- **Player > Recover camera** is a one-time action for a view stuck after a scene. Use it once you are back in free roam. It turns off **First person**, releases a rendering script camera and streaming focus, briefly requests third person on foot, then checks the view after giving control back. It leaves movement, collision, and vehicle view preferences alone. It can interrupt scripted shots if used during a scene. If another mod keeps forcing first person, switch that off first. Press **Tab** on the row to bind a key you can use when the gameplay camera is stuck.
- **Player > Remove vignette** hides the usual dark corners, the edge gradient and the vignette when aiming or moving fast. With [Tequila 1.0.0+pengboy.1](#tequila) or [Anachronic 1.0.3+pengboy.2](#anachronic), switch it on and off during play. Turning it off returns control to your current **F10 > Picture** preferences. Peng Boy remembers the switch across launches.

On this renderer, remove any launcher block that sets `LARP_VIGNETTE`, `LARP_DARK_EDGES` and `LARP_AIM_VIGNETTE` from `noVignette`. Otherwise the launcher can start all three effects disabled even when you turn the override off.

On older renderers, **On (restart)** or **Off (restart)** means the profile differs from the launch settings. Restart with a launcher that reads the profile, or adjust **Vignette**, **Dark screen edges** and **Aim and speed vignette** in F10. If you use F10 alone, the trainer can still report a pending restart. For these older builds only, put the following block after your launcher sets the environment and before it starts the game. Set `$runtime` to the folder containing `mods`.

```powershell
$profilePath = Join-Path $runtime 'mods\PengBoy\profile.ini'
if ((Test-Path -LiteralPath $profilePath) -and (Select-String -LiteralPath $profilePath -Pattern '^noVignette=1$' -Quiet)) {
    $env:LARP_VIGNETTE = '0'
    $env:LARP_DARK_EDGES = '0'
    $env:LARP_AIM_VIGNETTE = '0'
}
```

## Appearance

### Saved looks

In free roam, switch to the character you want to save. Open **F2 > Appearance**, choose **Jason** or **Lucia**, then open **Saved looks**. Choose one of the 12 slots and confirm **Save to slot**. Each slot records the face and blend strength, skin tone, hair and colour, facial hair where available, body controls and size, clothing and accessories. Wait for the whole outfit to load before saving. If the game cannot supply a complete appearance, your previous slot stays intact.

- **Load look + clothing** restores the full appearance and outfit.
- **Load look** keeps your current clothing and its lock.
- Choose **Face only**, **Skin tone only**, **Hair only**, **Facial hair only**, **Body only**, or **Clothing only** to restore one feature. For example, **Hair only** changes the haircut and dye together. Jason’s beard stays as it was.

Use **Rename slot** to give the look a name, then use **Ctrl+F** to find it. Select a load action and press **Tab** to bind it to a key. **Delete slot** clears the saved copy after confirmation. It leaves the current appearance in place.

On the first load of an older profile, **Slot 1** holds the previous look and **Slot 2** holds the previous outfit if you saved them. Older looks have no facial hair data, so loading them leaves Jason’s facial hair alone. Use **Load look** for a slot without clothes. Saving in that slot again records the full outfit.

### Facial hair

Open **Appearance > Jason > Facial hair** below **Hair**. Choose a style or **Clean shaven**. Use **Facial hair color** to tint the beard and stubble together. **Natural color** removes the tint. Jason’s eyebrows and haircut stay as they are. Use **Lock facial hair** to keep the style, or **Restore original** to return to the first style seen this session. The game’s barber catalogue only has facial hair choices for Jason.

### Clothing

Open **Clothing > Lock clothing** to keep an outfit across redresses and character switches. Put on a hat with **Found accessories** and the lock keeps the hat too. To switch outfits in a shop, turn off the lock, change clothes and turn it back on. Clothing is applied as pieces finish streaming. Extra clothing comes off only once the saved pieces are present. A saved outfit includes worn accessories such as hats, glasses, bandanas, watches, earrings and bags. For example, loading a slot saved without glasses takes off the current pair. Armour, holsters and parachutes stay with your equipment.

Your trainer profile keeps looks and locks for each lead across saves and restarts. When you load a slot for the other lead, switch to that character to finish applying it. Loading leaves every lock switch where you set it. For example, if hair is locked and clothing is unlocked, loading a full look locks in the new hairstyle. The story can still change your outfit.

### Edit a look

1. Open **Appearance > Lucia > Hair > Choose hairstyle**. Press Ctrl+F and type **Messy Ponytail**. Press Enter to finish searching, then select **Messy Ponytail & Bangs**. Choose a colour under **Choose hair color** if you want one. Enable **Lock Hair**.
2. Open **Lucia > Face > Face features**. Search for **Kat** or **Swamp Witch**, select the name and wait for a close-up in free roam. Adjust **Feature strength** with Left and Right in steps of 5%. Enable **Lock Face** after checking expressions in daylight. This keeps the story head, hair, and skin. **Contours** means the meshes use different layouts and the transfer approximates the face. It can look different from WorldSmith. A failed transfer never substitutes a full head.
3. **Skin tone > Lighten / darken** adjusts the skin in 5% steps. Positive values lighten it. Press Enter to remove the adjustment. **Choose skin tone** selects a skin item instead. The colour chips are approximate. **Lock Tone** holds the selected method. The colour blend can look different from the same number in WorldSmith.
4. Open **Body > Character presets** and pick a group, or press **Ctrl+F** to search across groups. Type **Cal Hampton**, press Enter to finish searching, then press Enter to apply. Either lead can use the same preset. Peng Boy copies the measurements both bodies support. The character model, face, clothes and **Player size** stay as they were. The two leads have different frames, and some characters expose only a few controls. **Matches** means the saved values match all transferable measurements. Several characters can share a build. Some background characters vary each time they appear. Their presets use one recorded build so you get a repeatable result.
5. Under **Body**, choose **Muscle presets** and **Body fat presets** independently. Each works from the original controls observed this session. Picking **Athletic** twice gives the same result. Choosing **Original** in one group leaves the other group alone. Fine-tune individual sliders in **Body controls** with Left and Right. Enter returns a slider to its original value. **Lock Body** holds every available slider.
6. **Body > Player size** scales height and width together for the active lead. Left and Right adjust in 1% steps. Enter returns to natural size. This preference stays active independently of **Lock Body**. The range starts at the character's natural size and ends at 133% of that size or 125% of a standard body, whichever comes first. Extreme sizes can clip through vehicles or props.
7. Each unlocked feature follows the game. Enable its lock to keep the current value. Edits made in Peng Boy, slot loads and **Restore original** replace that value while keeping the lock on. **Restore original** uses the first value seen this session. Check **Status** to see whether a change has finished.

**Head item** replaces the whole head piece and can change the colour at the neck. To go back to face shaping, choose **Use original head**, let the game put it back, then select the donor under **Face features** again.

Face transfer and numerical tone work on VODKA 0.9.0 and 0.9.1, [patched Tequila 1.0.0](#tequila), and [patched Anachronic](#anachronic). Face transfer loads a hidden donor briefly, copies compatible facial geometry in memory, and removes the donor. The plugin checks the character, mesh, and renderer before each update. Numerical tone uses additional colour layers in memory. If **Unavailable** or **Renderer unavailable** persists, leave that lock off. Check the log and select the feature again in free roam once loading finishes. Both effects leave game files intact.

The plugin checks the active character, the other lead, and matching actors dressed by the game. It checks for the selected item before removing another item in the same slot. It checks hair and dye before face geometry. A transferred hair lock without a saved item learns the first stable salon style on the active lead. A clothing lock can replace a required mission uniform. Release it for dress-code objectives. Reapplying a change can take time while assets stream. A pre-rendered sequence, different model, hat variant, animation, or script that keeps replacing the same piece can still look different. A lock cannot edit a recorded scene.

## Gameplay

- **Player > Full health** refills health after nonlethal damage. **Invincible** independently blocks damage. **Effect targets** defaults to **Both leads** for player assists and Fun bullets when the other lead is present. **Player only** limits these effects to the controlled lead. Stamina, focus, and reserve ammo update separately for each supported character. Focus needs the game to expose an enabled ability.
- **Player > Infinite stamina** stops normal stamina drain and tops up the meter to each character’s current maximum every frame. Turning it off releases the changes Peng Boy made to the drain rate and the stamina flag. Timing, injuries and workout rules still apply.
- **Player > Stay fed and rested** refreshes the last meal and sleep times after 12 in-game hours. The game updates the status on its next simulation tick. The option leaves food, calories, weight, and the game clock alone.
- **Player > Prevent skill decay** extends the Strength and Cardio deadlines when the workout window has 36 in-game hours or less left. You can still gain levels, earn rewards, and lower a skill manually. Focus has no matching workout deadline. Both options follow **Effect targets**, wait for the character simulation to resume, and skip any timer they cannot identify. Switching them off stops future changes. The game can save the updated times.
- **Player > Skills** edits one character at a time. Choose **Jason** or **Lucia**. Use the arrows to preview a level, then select the skill to apply it. **Max all skills** raises regular skills to level 4 for that character. Lucia can select Strength 5 separately for her special build. Max all leaves this level in place. Save the game to keep your changes. Loading another save uses its own levels.
- A level change clears the points and workouts towards the next level for that skill. Each regular Strength level changes the health rank by 10 and affects muscle. Each Cardio level changes the stamina rank by 10. Peng Boy adjusts the current rank and its limit together, so the meter updates during play and any existing gap stays the same. The game scales those ranks for the HUD. Lucia’s extra Strength level adds no health. The game may update her build the next time she changes clothes. A body lock can override the visible result.
- **Player > Infinite reserve ammo** keeps spare rounds and carried throwables stocked. Magazine counts still fall as you fire. Reload normally. The game’s inventory flag covers weapon changes. Peng Boy also checks the equipped ammo type, weapon records, and carried throwables. Turning it off releases the flag set by Peng Boy and stops refills. Ammo already supplied stays in your inventory.
- **Player > Parachute** follows the character you control across switches and saves. **Story** stops automatic changes and lets you give or remove a parachute manually. **Always** restocks one when missing. The game's **Show** and **Hide** controls in Items govern its appearance. **Never** removes it on the ground, including a replacement issued by the story. **Soft never** stocks one throughout every detected mission and removes it on the ground in free roam. It waits through a transition or an unreadable mission state. Neither removal mode takes an active parachute away mid-jump. Changes to inventory can be saved with the game.
- **Relationship & professionalism** has one shared relationship target and separate criminal profiles. Set the profile and enable the lock for each character. If the story blocks changes, the menu waits.
- **Vehicles** services the vehicle you are in or the nearest vehicle within 12 metres. Repair also cleans it. **Unlock** releases the doors and ignition only. **Remove vehicle security** performs the full cleanup described above. Choose a vehicle to spawn it in front of you. The speedometer supports km/h, mph, or both and a choice of corners.
- **Vehicles > Unlock vehicle mods** makes standard parts, kits, and liveries available for purchase. This includes rewards for races, challenges, and discovering vehicles. In free roam, confirm once, wait for the final check, then reopen the shop. Each shop still has its own stock, the part must fit your vehicle, and you pay the usual price. If the check stops, run it again in free roam. Peng Boy skips rewards you already have. Save the game to keep its own rewards. When a reward also includes cash or other items, Peng Boy opens just the part for the current session. Run the option again if it locks after loading. Race results, story progress, and edition bonuses stay as they were.
- **Auto-fit nitrous** adds a temporary Nitrous Boost kit when you enter a vehicle with a free boost slot. It leaves existing equipment, including KERS, in place. If the slot is occupied or the kit cannot supply nitrous, Peng Boy requests temporary capacity. Some vehicle types may ignore boost. Exit or turn off the option before customising the vehicle. **Infinite nitrous** keeps the charge full. Used alone, it can also supply temporary capacity to cars while you drive. Accelerate and press L3 or your keyboard horn key to boost.
- **Weapons & inventory > Fun bullets > Multiplier** counts the original round. At **Normal 1x**, your weapon fires normally. At **Normal 3x**, each detected shot adds two rounds without any impact effect. Normal follows the firing rate, including at close range. With a special effect selected, each eligible hit also triggers that effect at the chosen count. The extra rounds and effects are submitted together. Extra rounds use the current weapon’s base damage without spending more ammo. Shotguns use the damage of one pellet per extra round. Unlisted weapons use the ES9 value of 23. Spread, attachments, and range can change the result. Use **Normal 1x** to turn off both additions.
- **Fire** creates one full Molotov impact per round. A car can catch fire even at 1x. Explosion, Water, and Firework repeat at the hit. Each Airstrike calls five blasts. Delete people removes only the targeted ambient pedestrian and skips mission characters and both leads.
- **Vehicle cannon** picks random vehicles from the full game catalogue, including aircraft, boats, trailers, and trains. Each model appears at most once per volley. You can select it before spawning anything. **Spawn last vehicle** still uses your last manual selection. With a gun drawn, the cannon prepares the next group. The first vehicle starts by your weapon. The others launch alongside or above it, all aimed at the point under the crosshair when you fired, or along your aim in open space. The game handles gravity and collisions, even right in front of you. Firing before loading finishes can delay a launch. Large groups can slow the game down.
- Your shot uses the first hit under the crosshair. An AI partner uses their combat target. **Minimum range** skips nearby special effects except for Vehicle cannon. **Time between effects** sets the minimum interval between special effects for each lead. Both settings leave Normal shots alone. It adds no delay inside a shot. Vehicle cannon waits at least 1.2 seconds between groups. Opening the menu, changing modes, or switching characters cancels a group that is still loading.
- **Time & weather** offers Story, Hold, and System. System follows your PC clock to the minute outside detected missions. Hold enforces the chosen time. Apply once changes the time and returns control to the story. Story weather releases the persistent weather choice.
- **[Money](#money)** shows each account's balance and lets you set a target. Open a character's wallet or shared BuckMe checking to set, restore or hold an exact amount.
- **Wardrobe & map** has two independent location settings. **Location banner** controls the large district graphic at the top. **Minimap location name** controls the local name above the minimap. For each, **Off** leaves the display to the game, **On entry** shows it briefly when you arrive or return, and **Always** keeps it visible. For example, choose **On entry** for the banner and **Always** for the name to keep your bearings without leaving the graphic on screen. Other game notices can take priority. Neither setting changes map discovery. Older profiles start both settings at the previous banner mode.
- **Wardrobe & map** changes the current save. Finish shopping tutorials first. Unlocking everything before a required purchase can block that objective. Unlock for one character, wait for the checked count, then switch to the other character and repeat. The game decides which items it accepts. The map sweep updates discovery gradually and does not complete missions.
- **Wardrobe & map > Found accessories** lists headwear and eyewear for each lead. You can also open it from **Appearance > Jason or Lucia > Clothing**. Switch to the character before equipping anything. Press **Ctrl+F** to search, select a piece to wear it and save your look to keep it. You can use the collection without unlocking shops. Peng Boy leaves the game’s limited Found slots alone. Some pieces depend on another character’s outfit loading or the current hairstyle.
- **Take off current outfit** keeps base layers and leaves ownership alone. If you locked clothing, the lock keeps the remaining outfit. Use **Appearance > Jason or Lucia > Clothing > Restore original** to return to the first outfit seen this session.
- **Remove unworn clothing** is a separate ownership change that requires confirmation. It checks both the current outfit and the wardrobe's equipped flags before removing items. It stops if the outfit cannot be read. Salon styles, body records, armor, inventory outside the wardrobe, and the other character's items are excluded. The game can refuse or restore items. Make a separate game save first and wear the outfit you want to keep before cleanup. **Stop wardrobe changes** cancels pending work and leaves finished changes in place.

## Money

Open **Money > Wallet** while playing as Jason or Lucia. Each character has a separate target. **Money > BuckMe** applies to shared checking. Open the account through the story first.

Choose **Target amount** and type a whole number from $0 to $999,999,999. You can also select a digit with Left or Right and adjust it with Up or Down. Confirm to store the target in the trainer profile. Choose and confirm an action to move money. A lower target withdraws the difference.

| Action | When it applies |
| --- | --- |
| **Set balance** | Once, in the current game. The target stays available across saves. |
| **Restore on load** | Once after each detected load, when the character or checking account becomes available. Spending and income then work normally with Hold off. Switching back to a character keeps their latest balance. |
| **Hold exact balance** | Immediately, after spending or earning money, and on future loads. Turn this off to edit the target. |

For example, to start each save with $100,000 in checking and spend it normally, enter `100000` under **BuckMe**, choose **Set balance** for this session and turn on **Restore on load**. Leave **Hold exact balance** off. An old BuckMe minimum never enables an exact hold automatically.

**No money limit** raises the wallet and six BuckMe tier limits. Large targets turn it on automatically. The game's available checking slots still depend on story progress. If the full transaction cannot fit, Peng Boy leaves it unsubmitted. Keep raised limits on when reloading a save with extra money. Turning them off or resetting all effects can cause the game to trim that money on a later load.

Peng Boy waits during loading and saving. If checking is unavailable, a hold or restore waits for the account. A declined payment can be retried. An **Unconfirmed** payment is never repeated automatically against the same unchanged balance. Check the amount in the game before trying again.

Peng Boy leaves Stash and Family Savings alone. An old Stash minimum no longer triggers deposits.

## Weapons and inventory

Open **F2 > Weapons & inventory** in free roam. Make a separate manual save before changing inventory, especially story items. Removing an item can affect missions. Giving a key or a collectible does not necessarily advance its mission or register a discovery.

- Pick **Give a weapon** or **Remove a weapon** for guns, melee weapons, and throwables. Choose the exact model. Removal targets one copy on the active character and can also remove its attachments.
- Open **Give an item** or **Remove an item**. Use **Ctrl+F** here to search all categories. Try **Zombix**, **Key Cloner**, **Slim Jim**, or **Parachute**. Press Enter to finish typing, then select a result. Inside a category the search stays within it.
- **Item quantity** accepts 1 to 24 for health items, food, drinks, and supplies. Other items are given one at a time. The game limits what fits. Check the reported count after a change. Removing an item targets a whole stack. Shared items can affect both characters.
- **Body armor** equips or refills armor when given. Removing it takes off the trainer's vest or clears protection if no vest is worn. The vest stays in the wardrobe.
- For removals and sensitive grants, select the item, then click **Confirm** on its row or in the footer, or press Enter again. Wait for the updated count. For example, removing your only parachute changes **Have 1** to **Have 0** for your current character. The game may refuse a change or restore an item it manages. Use the wardrobe page for clothes, hairstyles, and other cosmetics.

## Teleport

Open **F2 > Teleport** on foot or in the driver's seat. Your vehicle travels with you when driving. Avoid jumps during missions. A move can place you near an obstacle or above a drop.

- Select **Distance**, type 1 to 10,000 metres and press Enter. You can also use the arrows. Select forward, backward, left, or right relative to the character or vehicle, a compass direction, up or down. For example, set **Distance** to 10 and choose **Right** to move ten meters to your right.
- Place a map pin and select **Teleport to waypoint**. Waypoint jumps and horizontal trips over 25 metres look for the ground and reject detected water. Short moves and saved locations preserve height when possible. The trainer waits for collision data and attempts to return to the starting point if the landing fails.
- Choose **Saved locations**, select a slot and confirm **Save location**. **Rename location** lets you enter a name with the keyboard or mouse. Use **Teleport here** to return with the saved heading. Confirm **Delete location** to clear a slot. The slots are shared across both leads and persist across saves and restarts in your profile.
- **Return to previous location** goes to the start of your last successful jump. This history clears when you switch leads, reset effects, or close the game. Press **Tab** on a direction, waypoint, return, or **Teleport here** to bind a shortcut. A slot shortcut follows that slot when you replace its destination.

## Reset all effects

Choose **F2 > Settings > Reset all effects** and confirm. The reset releases the live vignette override. It leaves your F10 preferences alone. The reset releases the camera and switches off Peng Boy's player and vehicle assists, clock and weather overrides, money locks, wanted level locks, relationship and professionalism holds, and both characters' appearance locks. It returns Fun bullets to **Normal 1x**, Parachute to **Story**, and player size to normal. It stops queued actions, wardrobe batches, and map sweeps. Saved looks for each character, saved locations, shortcut assignments, menu position, and money targets stay saved.

The reset releases control to the game. It cannot reverse completed transactions, discoveries, or unlocks. Equipped pieces and body values may remain visible until the game changes them. Loading a saved look restores the locks and size stored in that slot.

## One-time transfer from an older WorldSmith installation

This optional import reads the old AppData and mods folders. The source distribution includes `packaging/Move-WorldSmith.ps1` for a one-time transfer from WorldSmith 2026.12.21. Use PowerShell 7.2 or later with the game closed and before creating a Peng Boy profile. Provide `-GameDirectory` and a new `-BackupDirectory`. Optional `-LuciaLook` and `-JasonLook` take Outfit & Body Manager JSON files for hair and hair colour. Start with `-WhatIf`. The transfer backs up both WorldSmith settings files, moves supported settings to Peng Boy and turns off the corresponding WorldSmith locks. Both money locks are cleared. No balance is set. Existing presets and game saves stay in place.

Run this preview from the source root after installing the plugin and before opening the game. Replace both paths. If the preview lists the intended files, repeat the command without `-WhatIf`.

```powershell
.\packaging\Move-WorldSmith.ps1 -GameDirectory 'D:\Games\Victory\Build' -BackupDirectory 'D:\Backups\WorldSmith' -WhatIf
```

To undo the transfer, close the game, disable Peng Boy and keep a copy of the current profiles. Restore `worldsmith/settings.txt` from the backup to `%LOCALAPPDATA%/worldsmith/settings.txt` and `mods/worldsmith/settings.txt` to the matching path in the runtime folder. This also restores the old money lock preferences. To keep those locks off, set `lock_money=0` in the restored user settings before launching.

## Troubleshooting

| Symptom | What to check |
| --- | --- |
| F2 does nothing | Confirm that the runtime you started has both `mods\ViceHook.dll` and `mods\PengBoy.asi`. Open `mods\ViceHook.log` and look for the `[PengBoy]` version line. Hold F2 to reset the menu position. |
| The menu says **GAME CHANGES OFF** | ViceHook reported an unsupported game version. Check the game build before making changes. |
| A face or tone stays unavailable | Use a supported renderer and let the character finish loading in free roam. Check **Status** before enabling a lock. |
| A mission stalls | Release clothing and wanted locks and give the story control over the clock. If you already changed an item required by the mission, return to a separate save. |
| The mouse moves after closing the menu but the camera stays still | Press F6 in free roam to capture the mouse again. |
| A picture setting still says **(restart)** | Check which [renderer and launcher](#camera-and-screen-edges) you use. Older builds read this preference at startup. |

For a [bug report](https://github.com/RisPNG/pengboy-vi/issues), include the version in **Settings > Profile**, the game and loader versions, and the steps that reproduce it. If a log helps, share the relevant lines after removing personal paths. Keep saves and profiles private.

## Tequila

Use the same `PengBoy.asi` with [Tequila 1.0.0](https://github.com/recompdev/tequila/releases/tag/v1.0.0). The installer reserves F2, F3, and F4 by copying `mods\compat\pengboy\profile.ini` from the ZIP into the Tequila directory. For a manual installation, place that file at `mods\compat\pengboy\profile.ini` relative to the main `tequila.exe`, or at `bin\mods\compat\pengboy\profile.ini` when the main executable is in `bin`. Keep your personal settings in `mods\PengBoy\profile.ini` beside ViceHook.

The stock renderer can load the menu. Face transfer and live vignette control need the two exports in [the Tequila 1.0.0 patch](../dev/tequila-1.0.0.patch). If you already use `1.0.0+pengboy.1`, keep your renderer. To build it yourself, start with the matching source and the upstream Windows build prerequisites. Place the patch beside the `native` directory and run these commands from inside `native` using the Rust toolchain specified in `rust-toolchain.toml`.

```powershell
git apply --check ../tequila-1.0.0.patch
git apply ../tequila-1.0.0.patch
$env:TEQUILA_BUILD_ID = '1.0.0+pengboy.1'
cargo test --locked -p tequila-pc --lib -- engine::effects::tests render::buffers::tests --test-threads=1
cargo build --release --locked -p tequila-game --lib
```

Close the game and back up the original `native\tequila_native.dll` in the Tequila installation. Replace it with `target\release\tequila_native.dll` from the build. An upstream update can replace this DLL. Use a matching patch for the new version before enabling face transfer again.

## Anachronic

The stock renderer can load Peng Boy and adjust skin tone. Face transfer also needs the renderer to update its copy of the edited vertices. Each patch adds `hustler_refresh_vertices_v1`, which checks that a live buffer still covers the requested range before it copies any bytes. Peng Boy rolls back an edit if the renderer declines it. VODKA 0.9.0 and 0.9.1 keep their original checks.

The updated 1.0.3 renderer exports `hustler_suppress_vignette_v1`. The renderer combines the trainer override with the three individual picture settings each frame. Resetting effects or unloading the plugin clears only the override. The aim and speed setting in F10 also takes effect immediately.

| Anachronic source | Matching patch |
| --- | --- |
| [1.0.3](https://git.gtahub.st/LITH/anachronic/releases/tag/v1.0.3) | [anachronic-1.0.3.patch](../dev/anachronic-1.0.3.patch) |
| [1.0.2](https://git.gtahub.st/LITH/anachronic/releases/tag/v1.0.2) | [anachronic-1.0.2.patch](../dev/anachronic-1.0.2.patch) |

Extract the source archive for your version and put the matching patch beside the `game` directory. Run the commands below from that directory with its bundled dependencies, Visual Studio C++ tools, and the Rust toolchain in `rust-toolchain.toml`. Set `$version` to match your source. Apply the patch once to clean source.

```powershell
$version = '1.0.3'
git apply --check --ignore-space-change "../anachronic-$version.patch"
git apply --ignore-space-change "../anachronic-$version.patch"
$revision = if ($version -eq '1.0.3') { 2 } else { 1 }
$env:HUSTLER_BUILD_ID = "$version+pengboy.$revision"
cargo test --locked --offline -p hustler-input -p hustler-pc -p larp-game --lib -- engine::effects::tests the_screen_effects_keep_the_titles_look_unless_asked render::buffers::tests panels::controls::tests pc_config::tests prompts::tests --test-threads=1
$env:CARGO_ENCODED_RUSTFLAGS = "--remap-path-prefix=$($PWD.Path)=."
cargo build --release --locked --offline -p hustler-game --lib
```

Close the game before replacing `bin\hustler_game.dll` with `target\release\hustler_game.dll`. Keep the original available for rollback. Use only the matching Anachronic build. Run the normal preparation for that build on your own PC. The standalone trainer ZIP includes both Anachronic patches. The installer leaves the installed renderer alone.

The shared launcher selects the prompt set with `LARP_PROMPTS` and enables `LARP_NATIVE_PC_CONFIG=1`. **Pause > PC Config > Controls > Mouse and keyboard** and **F10 > Keys and mouse** show the selected prompt set. Use the **KB/M** tabs beside **Controls** to check the current assignments. Edit them in F10 and reopen PC Config to see the changes. The controller layout in the standard game settings still describes the gamepad.

## Build and test

Use Windows x64, Visual Studio 2022 Build Tools with **Desktop development with C++**, a Windows SDK, and [mise](https://mise.jdx.dev/). Review `mise.toml` before trusting it. Run the commands from the repository root or the ZIP's `source\PengBoy` folder with mise active. If a command uses a system tool in place of the project version, prefix that command with `mise exec --`.

```powershell
mise trust
mise install
mise run test
```

The project pins CMake, Python, and PowerShell. The build uses C++20, the static MSVC runtime, and the bundled ViceHook import library. The public package includes the SDK and generated catalogue, so building and testing work without the game or a separate download of the reference projects.

- `mise run build` produces `build\Release\PengBoy.asi`.
- `mise run test` builds the plugin and runs CTest. The loader test runs the compiled plugin in [ViceHook's simulator](https://github.com/0x000NULL/vicehook/tree/v0.29.2/sdk/sim) and checks the reported version, menu input, and unsupported game behaviour.
- `build\tests\Release\story.exe all` runs the gameplay scenarios together. For a single case, replace `all` with a scenario name such as `vehicle_targeting` or `repeated_clothing`.
- `mise run package` runs the build and tests, then writes the standalone Windows ZIP and its SHA-256 file to `dist`.

The scenarios exercise appearance changes, save slot handling, keyboard and mouse ownership, controller input, vehicle selection, police searches, inventory transactions, and teleport landing checks. They check native renderer detection, first-person camera handover, skill rewards for each character, workout deadlines, meal and sleep times, failed edits, stamina after a change in drain rate, and saving accessories with a look. They also check delayed witness reports, automatic fire, ammo after weapon changes, and parachute stock across missions, free roam, and jumps. The balance tests cover save loads, character switches, raised limits, and delayed or rejected payments. The bank test splits a transfer across checking slots and verifies cancellation if one part fails. The transfer test creates temporary profiles and checks the backup and rollback conditions. The menu preview in the main README uses the simulator's drawing calls. Fonts and spacing may differ in the game.

These checks cannot establish frame rate, rendering quality, or mission compatibility in the game. For a live check, use a spare save. Open the menu, change a look, switch characters, and check it again after sleeping, completing a scene, and reloading. Restore the original profile when you finish.

## Source layout

| Location | Responsibility |
| --- | --- |
| `src/plugin.cpp`, `src/game.cpp` | ViceHook entry points, game state, and work scheduled across frames |
| `src/training.cpp` | Story character skills, exercise progress, fitness rewards, sleep, and nutrition |
| `src/menu.cpp`, `src/input.cpp`, `src/overlay.cpp` | Menu pages, shortcuts, mouse input, and drawing |
| `src/profile.cpp` | Loading preferences and replacing the profile after a successful write |
| `src/appearance.cpp`, `src/face.cpp`, `src/skin.cpp` | Clothing, barber selections, body controls, face transfer, and skin layers |
| `src/inventory.cpp`, `src/transactions.hpp`, `src/transactions.cpp` | Inventory changes, currency limits, balance targets and transaction checks |
| `src/vehicles.cpp`, `src/police.cpp`, `src/teleport.cpp`, `src/location.cpp` | Vehicle and shop actions, pursuit state, movement, and location notices |
| `src/catalog.inc`, `packaging/catalog.py`, `packaging/body-shapes.tsv` | Generated choices, the import script and character measurements |
| `tests`, `SDK/sim` | Simulated game state, transfer fixtures, and the loader simulator |

### Rebuild the catalogue

The checked-in catalogue is enough for a normal build. To refresh it, use the revisions listed in [sources and credits](../licenses/SOURCES.md) under `refs/ViceHook`, `refs/Kerosene`, `refs/WorldSmith`, and `refs/Modmee`. For Kerosene, use the revision linked for the vehicle list. Extract `creator-catalog.tsv` and `creator-measure.tsv` from `mods/CharacterCreator` in the [Character Creator v1.0 archive](https://github.com/pictoe/character-creator/releases/tag/v1.0) beside the `refs` directory.

```powershell
python packaging/catalog.py path/to/refs src/catalog.inc
git diff -- src/catalog.inc
mise run test
```

The rows in `packaging/body-shapes.tsv` group model keys that share a measured shape. The header uses the positive control keys. Each value is the positive reading minus the negative reading in thousandths, as in the appearance profile. A dash means the character did not expose that control. Use `pedBody` on a fresh instance of the model in an isolated session to refresh a reading. The generator joins these measurements to names and groups in ViceHook's character list. It excludes entries without measurements.

Review character compatibility, item categories, and story-only entries before committing an updated catalogue. Keep external repositories and original data archives outside the published source tree.

## Release a version

The three numbers in `project(PengBoy VERSION ...)` in `CMakeLists.txt` are the release version. CMake uses them for the Windows file properties, **Settings > Profile**, the startup log, and the ZIP name. The profile's `version` field identifies the settings format and stays independent of releases.

Choose **patch** for fixes, **minor** for new features, or **major** for a breaking change. The bump resets all smaller parts to zero. Preview the change first, then run it once.

```powershell
mise run version
mise run bump patch --dry-run
mise run bump patch
mise run package
```

Review the diff and the files in the ZIP. Commit the version change with the release changes. Run the following from a clean, tested `main` using the GitHub CLI signed in to the publishing account.

```powershell
$version = mise run --quiet version
$tag = "v$version"
$zip = "dist\PengBoy-$version-win64.zip"
git tag -a $tag -m "release Peng Boy $version"
git push --atomic origin main $tag
gh release create $tag $zip "$zip.sha256" --verify-tag --draft --title "Peng Boy $tag"
```

Open the draft, add the changes and any compatibility notes, and check that the tag, ZIP, and checksum match before publishing. If the draft or tag already exists, check where it points and continue from there. Use a new version for changes to a published package.

## License

Peng Boy as a whole is distributed under [GPLv3](../LICENSE). RisPNG also licenses the original contributions under [0BSD](../licenses/0BSD.txt). Preserve the [third-party notices](../licenses/SOURCES.md), including the credits for **worldsmith by worldsmithh** and **KLVS and Z-ROX**, when distributing a modified version.
