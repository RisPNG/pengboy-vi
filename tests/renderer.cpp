#include "engine.hpp"

extern "C" __declspec(dllexport) bool WINAPI hustler_refresh_vertices_v1(uint64_t address, uint64_t length) {
    return address == 0x100000010 && length == 0x200000020;
}

extern "C" __declspec(dllexport) void WINAPI hustler_suppress_vignette_v1(bool hide) {
    scene.vignetteHidden = hide;
}
