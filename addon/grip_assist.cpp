#define NOMINMAX
#include "kerosene_addon.h"
#include "natives.h"
#include <algorithm>
#include <cmath>
#include <iterator>
#include <cstdio>
#include <filesystem>
#include <cstring>
#include <Xinput.h>
#pragma comment(lib, "user32.lib")
#pragma comment(lib, "Xinput.lib")
extern "C" IMAGE_DOS_HEADER __ImageBase;




namespace {
constexpr uint32_t supportedBuild = 1794606036u;
constexpr uint64_t roadQuery = 0x03AC94F6EDA40B54ull;
constexpr uint64_t speedVector = 0x95BE623A0D24F67Eull;
constexpr uint64_t vehicleClass = 0xB9A1D69F41F0839Eull;
const KeroseneApiV1* api;
KeroItem enableItem, asphaltItem, dirtItem;
bool enabled;
int asphalt, dirt;
const char* status = "Off";

bool carClass(int id) {
    // Exclude motorcycles, cycles, watercraft, aircraft and trains.
    return id >= 0 && id <= 29 && id != 8 && id != 13 && id != 14 &&
           id != 15 && id != 16 && id != 21;
}

bool correctSlide(Vector3& velocity, Vector3 forward, int level, double dt) {
    if (level <= 0 || level > 10 || !(dt > 0 && dt <= 0.15)) return false;
    const float length = std::hypot(forward.x, forward.y);
    if (!(length > 0.85f && length < 1.05f) || !std::isfinite(velocity.z)) return false;
    const float rightX = forward.y / length;
    const float rightY = -forward.x / length;
    const float sideways = velocity.x * rightX + velocity.y * rightY;
    const float along = velocity.y * rightX - velocity.x * rightY;
    if (!std::isfinite(sideways) || !std::isfinite(along) ||
        std::abs(along) < 0.6f || std::abs(sideways) <= 0.04f) return false;

    // Redirect slip into the heading without bleeding horizontal speed on turns.
    const float gain = float(level) / 10.f;
    const float elapsed = float(std::min(dt, .1));
    const float slip = std::abs(sideways);
    const float correction = level == 10
        ? std::min(slip, 85.f * elapsed)
        : std::min(slip * -std::expm1(-42.f * gain * elapsed), 48.f * gain * elapsed);
    const float lateral = std::copysign(slip - correction, sideways);
    const float retained = std::min(correction * (2.f * slip - correction), along * along * .25f);
    const float forwardSpeed = std::copysign(std::sqrt(along * along + retained), along);
    velocity.x = rightX * lateral - rightY * forwardSpeed;
    velocity.y = rightY * lateral + rightX * forwardSpeed;
    return true;
}

constexpr uint64_t groundQuery = 0x004F7197441A49C1ull;
struct Surface { uint32_t hash; int kind; };
constexpr Surface materials[] = {
#include "surfaces.inc"
};
struct TerrainScale { uint32_t hash; float factor; };
constexpr TerrainScale scales[] = {
#include "asphalt_live.inc"
};
uint32_t groundHash;
bool liveAsphalt;
Vehicle adjusted{};
KeroItem asphaltEverywhereItem;
const char* terrainStatus = "Off";

void clearTerrain() {
    if (adjusted.valid() && ENTITY::DOES_ENTITY_EXIST(adjusted)) {
        VEHICLE::SET_VEHICLE_FRICTION_OVERRIDE(adjusted, 1.f);
        VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(adjusted, 1.f);
    }
    adjusted = {};
    terrainStatus = liveAsphalt ? "Stock" : "Off";
}

int mode, sampled;
bool canSample;
double remaining;
Vector3 lastPos;
const char* modes[] = {"Auto", "Asphalt", "Off-road"};
int surface(Vector3 pos, double dt) {
    if (mode && !liveAsphalt) return mode;
    if (!canSample) return 0;
    remaining -= dt;
    if (remaining > 0 && dt > 0 && std::abs(pos.z-lastPos.z)<1 &&
        std::hypot(pos.x-lastPos.x,pos.y-lastPos.y)<4) return sampled;
    lastPos = pos;
    remaining = liveAsphalt ? 0 : .1;
    sampled = 0;
    groundHash = 0;
    alignas(16) float height[4]{};
    alignas(16) uint32_t material[4]{}, flags[4]{};
    if (vh::invoke<BOOL>(groundQuery, pos, 1, 0, &height[0], &material[0], &flags[0]) &&
        std::abs(height[0]-pos.z) < 3.f) {
        groundHash = material[0];
        auto it = std::lower_bound(std::begin(materials), std::end(materials), material[0],
            [](Surface s, uint32_t h){ return s.hash < h; });
        if (it != std::end(materials) && it->hash == material[0]) sampled = it->kind;
    }
    return sampled;
}
void setAsphaltEverywhere(void*, int32_t value) {
    liveAsphalt = value != 0;
    remaining = 0;
    clearTerrain();
}
void displayTerrain(void*, char* out, uint32_t capacity) {
    std::snprintf(out, capacity, "%s", terrainStatus);
}
bool updateTerrain(Vehicle car) {
    if (adjusted != car) clearTerrain();
    auto entry = std::lower_bound(std::begin(scales), std::end(scales), groundHash,
        [](TerrainScale s, uint32_t h) { return s.hash < h; });
    if (entry == std::end(scales) || entry->hash != groundHash) {
        clearTerrain();
        return false;
    }
    VEHICLE::SET_VEHICLE_FRICTION_OVERRIDE(car, entry->factor);
    // Approximate rolling resistance compensation while throttle is applied.
    VEHICLE::SET_VEHICLE_CHEAT_POWER_INCREASE(car, 1.f + .65f * (entry->factor - 1.f));
    adjusted = car;
    terrainStatus = "Active on loose ground";
    return true;
}
void selectMode(void*, int32_t n) {
    mode = std::clamp<int>(n,0,2);
    remaining = 0;
}

int brakeStrength = 5;
bool brakeEnabled;
KeroItem brakeItem;
void setBrakes(void*, int32_t value) { brakeEnabled = value != 0; }

bool gameHasFocus() {
    DWORD foreground = 0;
    GetWindowThreadProcessId(GetForegroundWindow(), &foreground);
    return foreground == GetCurrentProcessId();
}

bool readController(XINPUT_GAMEPAD& pad) {
    using PadReader = BOOL(WINAPI*)(XINPUT_GAMEPAD*);
    static const PadReader readPad = [] {
        auto module = GetModuleHandleW(L"ViceHook.dll");
        auto address = module ? GetProcAddress(module, "getPadState") : nullptr;
        PadReader fn{};
        std::memcpy(&fn, &address, sizeof fn);
        return fn;
    }();
    if (readPad && readPad(&pad)) return true;
    XINPUT_STATE state{};
    if (XInputGetState(0, &state) != ERROR_SUCCESS) return false;
    pad = state.Gamepad;
    return true;
}

float brakeInput() {
    if (!gameHasFocus()) return 0;
    if (GetAsyncKeyState('S') & 0x8000) return 1.f;
    XINPUT_GAMEPAD pad{};
    return readController(pad) ? std::clamp((float(pad.bLeftTrigger) - 30.f) / 225.f, 0.f, 1.f) : 0.f;
}

bool brake(Vector3& v, Vector3 forward, float pressure, double dt) {
    if (!(pressure > 0 && dt > 0 && dt <= .15 && brakeStrength > 0)) return false;
    const float speed = std::hypot(v.x,v.y);
    // LT/S doubles as reverse. Allow reversing freely at a stop.
    if (!(speed > .25f && std::isfinite(speed) && v.x*forward.x + v.y*forward.y > .25f))
        return false;
    const float scale = std::max(0.f, 1.f - 2.f * brakeStrength * pressure * float(dt) / speed);
    v.x *= scale;
    v.y *= scale;
    return true;
}

// Inspired by Kerosene v0.12.1 Grip (ACDevkit, Gamen0ut).
// Use the original slip before Grip Assist redirects velocity.
KeroItem downforceItem;
bool adaptiveDownforce;
int downforceStrength = 5;
Vehicle timedCar{};
uint32_t lastGameTime;

void setDownforce(void*, int32_t value) {
    adaptiveDownforce = value != 0;
    timedCar = {};
}

float downforceImpulse(Vector3 velocity, Vector3 forward, float pressure, double dt) {
    if (!(dt > 0 && dt <= .15) || downforceStrength <= 0) return 0;
    const float speed = std::hypot(velocity.x,velocity.y);
    const float length = std::hypot(forward.x,forward.y);
    if (!std::isfinite(speed) || speed < 2.f || !(length > .65f && length < 1.05f)) return 0;
    const float lateral = std::abs(velocity.x*forward.y - velocity.y*forward.x) / length;
    const float slip = std::min(1.f, lateral / (.18f * speed));
    const float demand = std::max(slip, pressure);
    const float ramp = std::min(1.f, speed / 24.f);
    const float acceleration = 1.962f * downforceStrength * ramp * ramp * (.2f + .8f*demand);
    return acceleration * float(std::min(dt,.1));
}

void applyDownforce(Vehicle car, Vector3 velocity, Vector3 forward, float pressure) {
    const uint32_t now = uint32_t(MISC::GET_GAME_TIMER());
    const uint32_t elapsed = now - lastGameTime;
    lastGameTime = now;
    if (timedCar != car) {
        timedCar = car;
        return;
    }
    const float impulse = downforceImpulse(velocity, forward, pressure, elapsed / 1000.0);
    if (impulse > 0 && VEHICLE::IS_VEHICLE_ON_ALL_WHEELS(car)) {
        const Vector3 localImpulse{0.f, 0.f, -impulse, 0.f};
        ENTITY::APPLY_FORCE_TO_ENTITY_CENTER_OF_MASS(car, 1, localImpulse, FALSE, TRUE, TRUE, FALSE);
    }
}

char detail[128];
double reportIn;
unsigned attempts, matched;
#include "heavy_car.inc"

void tick(void*, double dt) {
    if (!enabled && !heavyEnabled && !liveAsphalt && !brakeEnabled && !adaptiveDownforce) return;
    status = "Waiting for driver";
    const Ped player = PLAYER::PLAYER_PED_ID();
    if (!player.valid() || !ENTITY::DOES_ENTITY_EXIST(player)) {
        timedCar = {};
        releaseCar();
        clearTerrain();
        return;
    }
    const Vehicle car = PED::GET_VEHICLE_PED_IS_USING(player, FALSE);
    const bool driving = car.valid() && ENTITY::DOES_ENTITY_EXIST(car) &&
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(car, -1) == player &&
        carClass(vh::invoke<int>(vehicleClass, car));
    // Check an abrupt ejection before discarding the previous car's velocity.
    if (!driving && heavyEnabled && beltedDriver == player && protectedCar.valid() &&
        (!car.valid() || car == protectedCar) && ENTITY::DOES_ENTITY_EXIST(protectedCar)) {
        const auto velocity = vh::invoke<Vector3>(speedVector,protectedCar,FALSE);
        protectDriver(player,protectedCar,velocity,dt,false);
        if (VEHICLE::GET_PED_IN_VEHICLE_SEAT(protectedCar,-1) == player) return;
    }
    if (!driving) timedCar = {};
    if (!driving) {
        releaseCar();
        clearTerrain();
        return;
    }
    if (heavyEnabled) heavyTick(player, car, dt);
    if (!enabled && !liveAsphalt && !brakeEnabled && !adaptiveDownforce) {
        status = "Off";
        return;
    }
    status = "Paused";
    static const bool checkWater = nativeExists(0x53BB98DC221A3EDAull) != FALSE;
    static const bool checkTilt = nativeExists(0xAE9F3C41A9C67419ull) != FALSE;
    static const bool checkFrozen = nativeExists(0xA848BFF0F7C2B682ull) != FALSE;
    if (ENTITY::IS_ENTITY_IN_AIR(car) || (checkWater && ENTITY::IS_ENTITY_IN_WATER(car)) ||
        (checkTilt && ENTITY::GET_ENTITY_UPRIGHT_VALUE(car) < .45f) ||
        (checkFrozen && ENTITY::_IS_ENTITY_FROZEN(car))) {
        timedCar = {};
        clearTerrain();
        return;
    }

    const float input = (brakeEnabled || adaptiveDownforce) ? brakeInput() : 0.f;
    const float pressure = brakeEnabled ? input : 0.f;
    Vector3 pos{};
    int actual = 0;
    if (enabled || liveAsphalt) {
        pos = ENTITY::GET_ENTITY_COORDS(car, FALSE);
        actual = surface(pos,dt);
        if (liveAsphalt) updateTerrain(car);
    }
    if (!enabled && !pressure && !adaptiveDownforce) {
        status = "Off";
        return;
    }
    const int kind = mode ? mode : actual;
    const bool road = enabled && (kind ? kind == 1 : vh::invoke<bool>(roadQuery,pos));
    const int level = enabled ? (road ? asphalt : dirt) : 0;
    status = !enabled ? "Driving assists" : mode ? modes[mode] : kind ? (road ? "Road material" : "Off-road material")
                                      : (road ? "Road (map)" : "Off-road (map)");
    const char* label = status;
    status = detail;
    if (!level && !pressure && !adaptiveDownforce) {
        std::snprintf(detail,sizeof detail,"%s | zero strength",label);
        return;
    }
    const Vector3 before = vh::invoke<Vector3>(speedVector, car, FALSE);
    Vector3 velocity = before;
    const auto forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(car);
    if (adaptiveDownforce) applyDownforce(car, before, forward, input);
    if (!level && !pressure) {
        status = "Grip Assist off";
        return;
    }
    reportIn -= dt;
    const bool corrected = correctSlide(velocity, forward, level, dt);
    const bool braking = brake(velocity, forward, pressure, dt);
    if (corrected || braking) {
        ENTITY::SET_ENTITY_VELOCITY(car, velocity);
        ++attempts;
        const auto after = vh::invoke<Vector3>(speedVector, car, FALSE);
        const float delta = std::hypot(before.x-velocity.x,before.y-velocity.y);
        const float error = std::hypot(after.x-velocity.x,after.y-velocity.y);
        const bool ok = error <= delta * .25f && delta > .00001f;
        if (ok) ++matched;
        std::snprintf(detail,sizeof detail,"%s | %s %.2f m/s", label,
            ok ? "Applied" : "Unconfirmed", delta);
    } else {
        std::snprintf(detail,sizeof detail,"%s | idle",label);
    }
    if (reportIn <= 0 && api->log) {
        char line[256];
        std::snprintf(line,sizeof line,"%s level=%d dt=%.4f v=%.3f,%.3f forward=%.3f,%.3f writes=%u immediate_matches=%u",
            detail,level,dt,before.x,before.y,forward.x,forward.y,attempts,matched);
        api->log(api->context,KEROSENE_LOG_INFO,line);
        reportIn = 3;
        matched = attempts = 0;
    }
}

void toggle(void*, int32_t value) {
    remaining = 0;
    reportIn = 0;
    matched = attempts = 0;
    enabled = value != 0;
    status = enabled ? "Waiting for driver" : "Off";
}
void setLevel(void* data, int32_t value) {
    *static_cast<int*>(data) = std::clamp<int>(value, 0, 10);
}
void maxBoth(void*) {
    asphalt = dirt = 10;
    api->item_set_int(api->context, asphaltItem, asphalt);
    api->item_set_int(api->context, dirtItem, dirt);
    toggle(nullptr, 1);
    api->item_set_toggle(api->context, enableItem, 1);
}
#include "archive_control.inc"

void effectsOff(void*, const KeroEventV1*) {
    if (terrainSwitch) {
        changeTerrain(nullptr, 0);
        if (terrainSetting() == 0) api->item_set_toggle(api->context, terrainSwitch, 0);
    }
    setAsphaltEverywhere(nullptr, 0);
    if (asphaltEverywhereItem) api->item_set_toggle(api->context, asphaltEverywhereItem, 0);
    setDownforce(nullptr,0);
    if (downforceItem) api->item_set_toggle(api->context,downforceItem,0);
    setBrakes(nullptr, 0);
    if (brakeItem) api->item_set_toggle(api->context, brakeItem, 0);
    enableWeight(nullptr,0);
    if (weightItem) api->item_set_toggle(api->context,weightItem,0);
    setHeavy(nullptr, 0);
    if (heavyItem) api->item_set_toggle(api->context, heavyItem, 0);
    toggle(nullptr, 0);
    api->item_set_toggle(api->context, enableItem, 0);
}
void display(void*, char* out, uint32_t capacity) {
    std::snprintf(out, capacity, "%s", status);
}


}

extern "C" {
KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_info(KeroseneAddonInfoV1* out) {
    if (!out || out->size < sizeof(*out)) return KEROSENE_BAD_ARG;
    out->abi_major = KEROSENE_ADDON_ABI_MAJOR;
    out->abi_minor = KEROSENE_ADDON_ABI_MINOR;
    out->flags = 0;
    std::snprintf(out->id, sizeof out->id, "local.vehicle-additionals");
    std::snprintf(out->name, sizeof out->name, "Vehicle Additionals");
    std::snprintf(out->version, sizeof out->version, "0.1.0");
    return KEROSENE_OK;
}

KEROSENE_EXPORT int32_t KEROSENE_CALL kerosene_addon_init(const KeroseneApiV1* host) {
    if (!host || !KEROSENE_API_HAS(host, subscribe) || host->abi_major != 1)
        return KEROSENE_UNSUPPORTED_ABI;
    if (host->game_build != supportedBuild) return KEROSENE_ERROR;
    api = host;
    canSample = nativeExists(groundQuery) != FALSE;
    mode = 0;
    auto ctx = api->context;
    for (auto id : {roadQuery, speedVector, vehicleClass}) {
        if (!nativeExists(id)) {
            api->log(ctx, KEROSENE_LOG_ERROR, "Missing driving query");
            return KEROSENE_ERROR;
        }
    }
    toggle(nullptr, 0);
    asphalt = dirt = 10;
    const auto menu = api->menu_create(ctx, "Vehicle Additionals");
    if (!menu) return KEROSENE_ERROR;
    heavyItem = api->add_toggle(ctx, menu, "Heavy Car",
        "Belt the driver, recover crash damage and push vehicles and loose props.",
        0, setHeavy, nullptr);
    if (!heavyItem || !api->add_info(ctx, menu, "Heavy Car status",
        "Counts vehicle and prop impacts while driving.", heavyStatus, nullptr)) return KEROSENE_ERROR;
    weightItem = api->add_toggle(ctx,menu,"Custom weight",
        "Simulate extra inertia during Heavy Car impacts.",0,enableWeight,nullptr);
    const auto ratioItem = api->add_int(ctx,menu,"Collision weight",
        "Effective mass relative to the struck body. Higher keeps more speed and limits bounce.",
        massRatio,1,50,1,"%dx",changeWeight,nullptr);
    if (!weightItem || !ratioItem) return KEROSENE_ERROR;
    const auto dramaItem = api->add_int(ctx, menu, "Collision drama",
        "0 protection only, 5 original, 10 strongest horizontal push.",
        drama, 0, 10, 1, "%d/10", setLevel, &drama);
    if (nativeExists(0xACCB24C8CE258313ull) && nativeExists(0x582C0998B0981713ull) &&
        nativeExists(0xD69AB11FF2A2EE6Aull) && nativeExists(0x53BB98DC221A3EDAull) &&
        nativeExists(0xAE9F3C41A9C67419ull)) {
        downforceItem = api->add_toggle(ctx,menu,"Adaptive downforce",
            "More pressure on the tyres during slides and braking. Set Kerosene Grip to 1x.",
            0,setDownforce,nullptr);
        const auto strength = api->add_int(ctx,menu,"Downforce strength",
            "0 disables extra force. 10 adds up to 2g with all wheels grounded.",
            downforceStrength,0,10,1,"%d/10",setLevel,&downforceStrength);
        if (!downforceItem || !strength) return KEROSENE_ERROR;
        if (KEROSENE_API_HAS(api,item_set_saved) && api->item_set_saved)
            api->item_set_saved(ctx,strength,1);
    }
    brakeItem = api->add_toggle(ctx, menu, "Brake Assist",
        "Hold LT or S while driving forward for extra braking.", 0, setBrakes, nullptr);
    const auto strengthItem = api->add_int(ctx, menu, "Brake strength",
        "Extra deceleration proportional to trigger pressure.",
        brakeStrength, 0, 10, 1, "%d/10", setLevel, &brakeStrength);
    if (!dramaItem || !brakeItem || !strengthItem) return KEROSENE_ERROR;
    if (KEROSENE_API_HAS(api, item_set_saved) && api->item_set_saved) {
        api->item_set_saved(ctx, ratioItem, 1);
        api->item_set_saved(ctx, dramaItem, 1);
        api->item_set_saved(ctx, strengthItem, 1);
    }
    if (!addTerrainSetting(menu)) return KEROSENE_ERROR;
    if (canSample && nativeExists(0x080B82B65DBB2DCFull) && nativeExists(0xAD41E5E73182066Bull)) {
        asphaltEverywhereItem = api->add_toggle(ctx, menu, "Loose terrain boost (live)",
            "Live tyre friction and power compensation for the car you drive on loose surfaces.",
            0, setAsphaltEverywhere, nullptr);
        if (!asphaltEverywhereItem || !api->add_info(ctx, menu, "Boost status",
            "Applies to your current car.", displayTerrain, nullptr)) return KEROSENE_ERROR;
    }
    enableItem = api->add_toggle(ctx, menu, "Grip Assist",
        "Reduce sideways sliding in the car you drive. Shop ratings stay stock.", 0, toggle, nullptr);
    asphaltItem = api->add_int(ctx, menu, "Asphalt assist", "Strength on road surfaces. Zero disables it.",
        asphalt, 0, 10, 1, "%d/10", setLevel, &asphalt);
    if (asphaltItem && KEROSENE_API_HAS(api, item_set_saved) && api->item_set_saved)
        api->item_set_saved(ctx, asphaltItem, 1);
    dirtItem = api->add_int(ctx, menu, "Off-road assist", "Strength on loose surfaces. Zero disables it.",
        dirt, 0, 10, 1, "%d/10", setLevel, &dirt);
    if (dirtItem && KEROSENE_API_HAS(api, item_set_saved) && api->item_set_saved)
        api->item_set_saved(ctx, dirtItem, 1);
    if (!api->add_list || !api->add_list(ctx, menu, "Surface", "Automatic or force a slider.", modes, 3, 0, selectMode, nullptr)) return KEROSENE_ERROR;
    if (!enableItem || !asphaltItem || !dirtItem ||
        !api->add_action(ctx, menu, "Max both", "Enable both assists at 10/10.", maxBoth, nullptr) ||
        !api->add_info(ctx, menu, "Status", "Auto checks ground material, then falls back to the map.", display, nullptr) ||
        !api->subscribe(ctx, KEROSENE_EVENT_EFFECTS_OFF, effectsOff, nullptr)) return KEROSENE_ERROR;
    return api->register_tick(ctx, tick, nullptr);
}
}

extern "C" KEROSENE_EXPORT void KEROSENE_CALL kerosene_addon_shutdown() { clearTerrain(); releaseCar(); }
