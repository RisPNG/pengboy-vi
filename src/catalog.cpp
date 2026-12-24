#include "catalog.hpp"

namespace victory {
namespace records {
#include "catalog.inc"
}

namespace catalog {
const std::span<const Choice> allVehicles{records::vehicles}, vehicles = allVehicles.first(records::spawnCount);
const std::span<const Choice> weapons{records::weapons}, items{records::items}, weather{records::weather};
const std::span<const Control> controls{records::controls};
const std::span<const BodyPreset> presets{records::presets};
const std::span<const Face> faces{records::faces};
const std::span<const Tone> tones{records::tones};
const std::span<const Style> styles{records::styles};
const std::span<const Key> clothingCategories{records::clothingCategories};
const std::span<const Garment> wardrobe{records::wardrobe};
}
}
