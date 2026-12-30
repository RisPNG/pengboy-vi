import csv
import json
import re
import runpy
import sys
from collections import Counter
from pathlib import Path

refs, output = map(Path, sys.argv[1:])
engine = refs / 'Kerosene/src'
menu = refs / 'ViceHook/menu'
editor = refs / 'Modmee/source/src'

name64 = runpy.run_path(refs / 'ViceHook/tools/spawnlist.py')['name64']
vehicles = {}
for line in (refs / 'Kerosene/data/vehicles.txt').read_text(encoding='utf-8-sig').splitlines():
    if not line or line.startswith('#'):
        continue
    category, model, *options = line.split('|')
    key = int(options[0], 16) if options and options[0] else name64(model)
    vehicles.setdefault(key, (model, category))

with output.open('w', encoding='utf-8', newline='\n') as out:
    for file, table, group, kind in [
        ('spawnlist.h', 'vehicles', 'kVehicles', 'SpawnModel'),
        ('weaponlist.h', 'weapons', 'kWeapons', 'GiveWeapon'),
    ]:
        text = (menu / file).read_text(encoding='utf-8').split('inline const SpawnShelf kVehicles =')[0]
        if table == 'vehicles':
            group = re.findall(r'inline const SpawnGroup (\w+)\[\]', text)[0]
        models = dict(re.findall(r'inline const ' + kind + r' (\w+)\[\] = \{(.*?)\};', text, re.S))
        groups = text.split(group + '[] = {')[1].split('};')[0]
        out.write('constexpr Choice ' + table + '[] = {\n')
        seen = set()
        for label, key in re.findall(r'\{"([^"]+)", (\w+),', groups):
            if label in ('Trains', 'Trailers'):
                continue
            for name, model in re.findall(r'\{"([^"]+)", (0x[A-F0-9a-f]+)', models[key]):
                if model in seen:
                    continue
                if table == 'vehicles':
                    if vehicles.pop(int(model, 16), None) is None:
                        continue
                    name = name.replace('_', ' ').title()
                seen.add(model)
                out.write(f'    {{{model}ULL, "{name}", "{label}"}},\n')
        assert len(seen) > (250 if table == 'vehicles' else 75)
        if table == 'vehicles':
            for key, (model, category) in vehicles.items():
                name = model.replace('_', ' ').title()
                out.write(f'    {{0x{key:016X}ULL, "{name}", "{category}"}},\n')
        out.write('};\n')
        if table == 'vehicles':
            out.write(f'constexpr size_t spawnCount = {len(seen)};\n')

    out.write('constexpr Choice items[] = {\n')
    entries = {}
    for line in (refs / 'Kerosene/data/items.txt').read_text(encoding='utf-8-sig').splitlines():
        if not line.startswith('0x'):
            continue
        key, name, category, _ = line.split('|')
        assert int(key, 16) and key not in entries and name and category
        entries[key] = (name, category)
    priority = ['Health & Boosts', 'Tools & Lures', 'Food & Drink', 'Story Items']
    for key, (name, group) in sorted(entries.items(), key=lambda row: (priority.index(row[1][1]) if row[1][1] in priority else len(priority), row[1][1], row[1][0])):
        out.write(f'    {{{key}, {json.dumps(name, ensure_ascii=False)}, {json.dumps(group)}}},\n')
    out.write('};\n')

    weather = (engine / 'weather_types.inc').read_text(encoding='utf-8')
    out.write('constexpr Choice weather[] = {\n')
    seasons = ['Everyday', 'Classic', 'Winter', 'Spring', 'Summer', 'Autumn']
    for key, name, group in re.findall(r'\{"(\w+)", "([^"]+)", (\d+)\}', weather):
        if int(group) >= len(seasons):
            continue
        value = 0
        for c in key.lower().encode():
            value = ((value + c) * 1025) & 0xffffffff
            value ^= value >> 6
        value = (value * 9) & 0xffffffff
        value = ((value ^ (value >> 11)) * 32769) & 0xffffffff
        out.write(f'    {{0x{value:08X}, "{name}", "{seasons[int(group)]}"}},\n')
    out.write('};\n')

    shape = (engine / 'bodyshape.cpp').read_text(encoding='utf-8')
    shape_pairs = (refs / 'WorldSmith/core/src/shape.rs').read_text(encoding='utf-8').replace('_', '')
    opposite = {int(a, 16): int(b, 16) for a, b in re.findall(r'\((0x[0-9a-f]+), (0x[0-9a-f]+), "', shape_pairs)}
    weight = shape_pairs.split('name: "Weight (eating)"')[1].split('kind: Weight')[0]
    shares = {int(key, 16): round(float(value) * 100) for key, value in re.findall(r'\((0x[0-9a-f]+), ([\d.]+)\)', weight)}
    controls = []
    out.write('constexpr Control controls[] = {\n')
    for name, group, more, less, kind in re.findall(r'\{"\w+", "([^"]+)", G_(\w+), (0x\w+), (\w+), (\d)\}', shape):
        controls.append(more[2:].rstrip('u').upper())
        if less == '0' and int(more.rstrip('u'), 16) in opposite:
            less = f'0x{opposite[int(more.rstrip("u"), 16)]:08X}u'
        category = ['Proportions', 'BodyFat', 'Muscle'][int(kind)]
        share = shares[int(more.rstrip('u'), 16)] if category == 'BodyFat' else 100
        out.write(f'    {{{more}, {less}, "{name}", "{group.title()}", {category}, {share}}},\n')
    out.write('};\n')

    bodies = {}
    out.write('constexpr std::optional<int16_t> measurements[][std::size(controls)] = {\n')
    with Path(__file__).with_name('body-shapes.tsv').open(encoding='utf-8') as table:
        for index, row in enumerate(csv.DictReader(table, delimiter='\t')):
            values = [row[key] for key in controls]
            assert all(value == '-' or -3000 <= int(value) <= 3000 for value in values)
            out.write('    {' + ', '.join('{}' if n == '-' else n for n in values) + '},\n')
            for model in row['models'].split(','):
                assert model not in bodies
                bodies[model] = index
    out.write('};\n')

    out.write('constexpr BodyPreset presets[] = {\n')
    for kind, category in [('Muscle', 'Muscle'), ('Weight', 'BodyFat')]:
        choices = shape_pairs.split(f'kind: {kind},')[1].split('looks: &[')[1].split(']')[0]
        for name, amount in re.findall(r'\("([^"]+)", (-?[\d.]+)\)', choices):
            if name == "The game's own":
                name = 'Original'
            out.write(f'    {{"{name}", BodyAdjustment{{{category}, {round(float(amount) * 1000)}}}}},\n')

    people = (menu / 'spawnlist.h').read_text(encoding='utf-8')
    shelf = re.search(r'inline const SpawnShelf kPeds = \{"Peds", (\w+),', people)[1]
    groups = people.split(shelf + '[] = {')[1].split('};')[0]
    models = dict(re.findall(r'inline const SpawnModel (\w+)\[\] = \{(.*?)\};', people, re.S))
    aliases = {'player_story000_00': 'Lucia', 'player_story000_01': 'Jason', 'cs_cal': 'Cal Hampton'}
    categories = re.findall(r'\{"([^"]+)", (\w+),', groups)
    first = ['Leads', 'Story characters', 'Story scene characters (csc)']
    for label, group in sorted(categories, key=lambda pair: first.index(pair[0]) if pair[0] in first else len(first)):
        choices = []
        for name, model in re.findall(r'\{"([^"]+)", 0x([A-F0-9]{16})ull', models[group]):
            if model not in bodies:
                continue
            title = re.sub(r'^(cs|csc|m|ie|cmp|ex|cti|sws|com)_', '', name).replace('_', ' ').title()
            choices.append((model if name.upper() == model else aliases.get(name, title), model))
        for title, model in sorted(choices):
            out.write(f'    {{"{title}", CharacterBody{{0x{model}ULL, "{label}", measurements[{bodies.pop(model)}]}}}},\n')
    assert not bodies
    out.write('};\n')

    tags = (editor / 'people_tags.inc').read_text(encoding='utf-8')
    adult = (editor / 'people_adult.inc').read_text(encoding='utf-8').split('};')[0]
    allowed = set(re.findall(r'0x([A-F0-9]{16})ULL', adult))
    fit = {name: 3 - int(sex) for name, sex in re.findall(r'\{"(\w+)", ([12])[,}]', tags)}
    faces = {}
    hair = {}
    accessoryTypes = {'hats': ('Headwear', 'Hat'), 'helmets': ('Headwear', 'Helmet'), 'shades': ('Eyewear', 'Shades'),
                      'goggles': ('Eyewear', 'Goggles'), 'AA762282': ('Eyewear', 'Glasses')}
    characterGear = {}
    with (refs.parent / 'creator-catalog.tsv').open(encoding='utf-8-sig') as catalog:
        for model, key, outfit, _, item, category, slot, *_ in csv.reader(catalog, delimiter='\t'):
            if (model not in allowed and not (key == 'cs_mandy' and slot == 'hair')) or key not in fit or int(item, 16) == 0:
                continue
            name = re.sub(r'^(cs_|[au]_[fm]_[ymo]_)', '', key).replace('_', ' ').title()
            if slot == 'heads':
                faces.setdefault(model, (item, name, fit[key]))
            elif slot == 'hair':
                hair.setdefault((item, fit[key]), (name, model))
            elif slot in accessoryTypes:
                group, suffix = accessoryTypes[slot]
                characterGear.setdefault(item, (group, fit[key], f'{aliases.get(key, name)} {suffix}', model))
    out.write('constexpr Face faces[] = {\n')
    for model, (item, name, who) in sorted(faces.items(), key=lambda pair: pair[1][1]):
        out.write(f'    {{0x{model}ULL, 0x{item}, "{name}", {who}}},\n')
    assert len(faces) > 100
    out.write('};\n')

    tones = []
    with (refs.parent / 'creator-measure.tsv').open(encoding='utf-8-sig') as measurements:
        for category, item, lum, red, green, blue, _ in csv.reader(measurements, delimiter='\t'):
            if category == 'skintone' and float(lum) > 0:
                tones.append((float(lum), item, int(red), int(green), int(blue)))
    out.write('constexpr Tone tones[] = {\n')
    for lum, item, r, g, b in sorted(tones):
        out.write(f'    {{0x{item}, 0x{r:02X}{g:02X}{b:02X}FF}},\n')
    out.write('};\n')

    wardrobe = (engine / 'wardrobe_catalog.inc').read_text(encoding='utf-8')
    names = [json.loads(row.strip().rstrip(',')) for row in wardrobe.split('kStr[] = {')[1].split('};')[0].splitlines() if row.strip()]
    categories = re.findall(r'\{"([^"]+)", (\d),', wardrobe.split('kCats[] = {')[1].split('};')[0])
    metaped = (engine / 'metaped.cpp').read_text(encoding='utf-8')
    clothing = set()
    for table in ('kCovering', 'kAccessories'):
        section = metaped.split('const Named ' + table + '[] = {')[1].split('};')[0]
        for key, name in re.findall(r'\{(0x[A-F0-9]+)u, "([^"]+)"\}', section):
            category = re.sub(r'^(alt|proxy)', '', name)
            if category.startswith(('armor', 'holsters')) or category in ('piercings', 'parachutes', 'slings', 'lights', 'wings'):
                continue
            clothing.add(int(key, 16))
    assert clothing and not clothing.intersection((0x378ad10c, 0x2b7f9bc8, 0x864b03ae, 0x83bc550a))
    piercings = next(i for i, (name, _) in enumerate(categories) if name == 'Piercings & Earrings')
    out.write(f'constexpr uint8_t piercings = {piercings};\n')
    out.write('constexpr Key clothingCategories[] = {\n')
    for category in sorted(clothing):
        out.write(f'    0x{category:08x},\n')
    out.write('};\n')
    styles = []
    out.write('constexpr Garment wardrobe[] = {\n')
    rows = re.findall(r'\{(0x[A-F0-9]+)u, (\d+), (\d+), (\d+), (\d+), (\d+), (\d+)\}', wardrobe.split('kItems[] = {')[1].split('};')[0])
    assert len(rows) > 6000
    for item, cat, label, var, who, flags, parts in rows:
        if cat in ('31', '32'):
            name = names[int(label)] + (' ' + names[int(var)] if int(var) else '')
            styles.append((item, who, cat, name, 'Salon', '0'))
        if int(flags) & 16 or categories[int(cat)][0] in ('Body Armor', 'Other'):
            continue
        out.write(f'    {{{item}, {cat}, {who}, {flags}, {categories[int(cat)][1]}}},\n')
    out.write('};\n')
    donors = {}
    for item, model in re.findall(r'\{(0x[A-F0-9]+)u, (0x[A-F0-9]+)ull\}', wardrobe.split('kKitPins[] = {')[1].split('};')[0]):
        donors.setdefault(item, []).append(model)
    alternatives = {}
    for item, pack, alt in re.findall(r'\{(0x[A-F0-9]+)u, (0x[A-F0-9]+)u, (0x[A-F0-9]+)u\}', wardrobe.split('kKitAlts[] = {')[1].split('};')[0]):
        alternatives.setdefault((item, pack), []).append(alt)
    slots = {'Hats & Caps': 'Headwear', 'Helmets': 'Headwear', 'Glasses': 'Eyewear'}
    extras = re.findall(r'\{(0x[A-F0-9]+)u, (0x[A-F0-9]+)u, (-?\d+), (\d+), (\d+), (\d+), (\d+)\}', wardrobe.split('kExtras[] = {')[1].split('};')[0])
    known = set(re.findall(r'\b0x([\dA-F]{8})u', wardrobe))
    characterGear = {item: row for item, row in characterGear.items() if item not in known}
    counts = Counter((who, title) for _, who, title, _ in characterGear.values())
    numbered = Counter()
    special = {
        '5721E03A': ('Headwear', 1, 'Bravo Security Hat', 'A09A5736ADFBF1CC', '44E21C90'),
        '524DB099': ('Headwear', 1, 'NOOSE Helmet', 'E30935864A8FDB5A', 'AC77EA31')
    }
    for item, (slot, who, title, model) in characterGear.items():
        if counts[who, title] > 1:
            numbered[who, title] += 1
            title += f' {numbered[who, title]}'
        special.setdefault(item, (slot, who, title, model, '44E21C90'))
    knownNames = {'0xF65EC9E6': 'Bravo Security Hat', '0x60468E96': 'Hard Hat', '0xC8D69F59': 'Police Cap'}
    verifiedStyles = {
        ('0x26B9D5F5', '0x1465A09B'): ('0x94A8A921', '0x44E21C90', 'Default'),
        ('0x26B9D5F5', '0xE8CDDF6B'): ('0x94A8A921', '0xE8CDDF6B', 'Style 2')
    }
    accessories = []
    gear = set()
    out.write('constexpr Key accessoryVariants[] = {\n')
    offset = 0
    for item, pack, cat, label, variant, who, kind in extras:
        if int(cat) < 0 or categories[int(cat)][0] not in slots:
            continue
        slot = slots[categories[int(cat)][0]]
        lead = {'1': 'Jason', '2': 'Lucia'}[who]
        title = names[int(label)]
        item, pack, detail = verifiedStyles.get((item, pack), (item, pack, names[int(variant)]))
        if detail.startswith('like '):
            title = detail[5:].split(', pack ')[0] + ' ' + title.rsplit(' ', 1)[-1]
        elif detail:
            title += ' / ' + detail.capitalize()
        alts = alternatives.get((item, pack), [])
        variants = [*alts, item] if kind == '2' else [item, *alts]
        gear.update(variants)
        out.write('    ' + ', '.join(variants) + ',\n')
        accessories.append((slot, lead, knownNames.get(item, title), item, pack, offset, len(variants)))
        offset += len(variants)
    for item, (slot, who, title, model, pack) in special.items():
        if item in known:
            continue
        out.write(f'    0x{item},\n')
        gear.add('0x' + item)
        donors['0x' + item] = ['0x' + model]
        accessories.append((slot, 'Jason' if who == 1 else 'Lucia', title, '0x' + item, '0x' + pack, offset, 1))
        offset += 1
    assert len({(lead, item, pack) for _, lead, _, item, pack, *_ in accessories}) == len(accessories)
    out.write('};\n')
    assert {slot for slot, *_ in accessories} == set(slots.values())
    out.write('constexpr AccessoryKit accessoryKits[] = {\n')
    for item in sorted(gear, key=lambda key: int(key, 16)):
        for model in donors.get(item, []):
            out.write(f'    {{{item}, {model}ULL}},\n')
    out.write('};\n')
    out.write('constexpr Accessory accessories[] = {\n')
    for slot, lead, title, item, pack, offset, count in sorted(accessories, key=lambda row: re.sub(r'\d+', lambda n: n.group().zfill(5), row[2])):
        out.write(f'    {{AccessorySlot::{slot}, {lead}, {json.dumps(title, ensure_ascii=False)}, {item}, {pack}, {{accessoryVariants + {offset}, {count}}}}},\n')
    out.write('};\n')

    out.write('constexpr Style styles[] = {\n')
    for (item, who), (name, model) in hair.items():
        if not any(int(style[0], 16) == int(item, 16) for style in styles):
            styles.append(('0x' + item, str(who), '31', name, 'Characters', model))
    for item, who, cat, name, origin, model in sorted(styles, key=lambda style: (style[4] == 'Characters', style[3])):
        color = 'true' if cat == '32' else 'false'
        out.write(f'    {{{item}, {who}, {color}, {json.dumps(name, ensure_ascii=False)}, "{origin}", 0x{model}ULL}},\n')
    out.write('};\n')
