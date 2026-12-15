namespace fs = std::filesystem;
fs::path modsPath;
KeroItem terrainSwitch;
const char* archiveState = "Unavailable";

int terrainSetting() {
    std::error_code ec;
    const auto folder = modsPath / L"rpf";
    if (fs::file_size(folder / L"common.rpf", ec) != 6701168 || ec) return -1;
    for (fs::directory_iterator it(folder, ec), end; !ec && it != end; it.increment(ec))
        if (it->path().filename() != L"common.rpf") return -1;
    if (ec) return -1;
    const bool active = fs::is_regular_file(modsPath / L"vicerpf_mods.dll", ec);
    const bool inactive = fs::is_regular_file(modsPath / L"vicerpf_mods.dll.disabled", ec);
    return active == inactive ? -1 : int(active);
}

void changeTerrain(void*, int32_t value) {
    const bool target = value != 0;
    const int current = terrainSetting();
    const auto on = modsPath / L"vicerpf_mods.dll";
    const auto off = modsPath / L"vicerpf_mods.dll.disabled";
    if (current < 0 || (current != int(target) &&
        !MoveFileW((target ? off : on).c_str(), (target ? on : off).c_str()))) {
        archiveState = "Change failed - check mod files";
        if (terrainSwitch) api->item_set_toggle(api->context, terrainSwitch, current < 0 ? !target : current);
        return;
    }
    archiveState = target ? "Asphalt at next launch" : "Stock at next launch";
}

void showTerrainSetting(void*, char* text, uint32_t size) {
    std::snprintf(text, size, "%s", archiveState);
}

void showLoader(void*, char* text, uint32_t size) {
    std::snprintf(text, size, "%s", GetModuleHandleW(L"vicerpf_mods.dll") ? "Loaded" : "Inactive");
}

bool addTerrainSetting(KeroMenu menu) {
    wchar_t path[32768];
    const DWORD n = GetModuleFileNameW(reinterpret_cast<HMODULE>(&__ImageBase), path, _countof(path));
    if (!n || n >= _countof(path)) return false;
    modsPath = fs::path(path).parent_path();
    const int current = terrainSetting();
    if (current < 0) return true;
    archiveState = current ? "Asphalt at next launch" : "Stock at next launch";
    terrainSwitch = api->add_toggle(api->context, menu, "Asphalt Everywhere (restart)",
        "Apply tarmac physics to 127 surfaces and 28 tyre profiles. Restart the game after changing.",
        current, changeTerrain, nullptr);
    if (!api->add_info(api->context, menu, "ViceRPF this session",
        "Shows whether the terrain loader is running.", showLoader, nullptr)) return false;
    return terrainSwitch && api->add_info(api->context, menu, "Next launch",
        "Terrain and tyre tables load at startup.", showTerrainSetting, nullptr);
}
