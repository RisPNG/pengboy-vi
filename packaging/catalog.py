import csv
import json
import re
import runpy
import sys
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
    out.write('constexpr Control controls[] = {\n')
    for name, group, more, less, kind in re.findall(r'\{"\w+", "([^"]+)", G_(\w+), (0x\w+), (\w+), (\d)\}', shape):
        if less == '0' and int(more.rstrip('u'), 16) in opposite:
            less = f'0x{opposite[int(more.rstrip("u"), 16)]:08X}u'
        category = ['Proportions', 'BodyFat', 'Muscle'][int(kind)]
        share = shares[int(more.rstrip('u'), 16)] if category == 'BodyFat' else 100
        out.write(f'    {{{more}, {less}, "{name}", "{group.title()}", {category}, {share}}},\n')
    out.write('};\n')

    out.write('constexpr BodyPreset presets[] = {\n')
    for kind, category in [('Muscle', 'Muscle'), ('Weight', 'BodyFat')]:
        choices = shape_pairs.split(f'kind: {kind},')[1].split('looks: &[')[1].split(']')[0]
        for name, amount in re.findall(r'\("([^"]+)", (-?[\d.]+)\)', choices):
            if name == "The game's own":
                name = 'Original'
            out.write(f'    {{"{name}", {category}, {round(float(amount) * 1000)}}},\n')
    out.write('};\n')

    tags = (editor / 'people_tags.inc').read_text(encoding='utf-8')
    adult = (editor / 'people_adult.inc').read_text(encoding='utf-8').split('};')[0]
    allowed = set(re.findall(r'0x([A-F0-9]{16})ULL', adult))
    fit = {name: 3 - int(sex) for name, sex in re.findall(r'\{"(\w+)", ([12])[,}]', tags)}
    faces = {}
    hair = {}
    with (refs.parent / 'creator-catalog.tsv').open(encoding='utf-8-sig') as catalog:
        for model, key, outfit, _, item, category, slot, *_ in csv.reader(catalog, delimiter='\t'):
            if (model not in allowed and not (key == 'cs_mandy' and slot == 'hair')) or key not in fit or slot not in ('heads', 'hair') or int(item, 16) == 0:
                continue
            name = re.sub(r'^(cs_|[au]_[fm]_[ymo]_)', '', key).replace('_', ' ').title()
            if slot == 'heads':
                faces.setdefault(model, (item, name, fit[key]))
            else:
                hair.setdefault((item, fit[key]), (name, model))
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
    out.write('constexpr Style styles[] = {\n')
    for (item, who), (name, model) in hair.items():
        if not any(int(style[0], 16) == int(item, 16) for style in styles):
            styles.append(('0x' + item, str(who), '31', name, 'Characters', model))
    for item, who, cat, name, origin, model in sorted(styles, key=lambda style: (style[4] == 'Characters', style[3])):
        color = 'true' if cat == '32' else 'false'
        out.write(f'    {{{item}, {who}, {color}, {json.dumps(name, ensure_ascii=False)}, "{origin}", 0x{model}ULL}},\n')
    out.write('};\n')
