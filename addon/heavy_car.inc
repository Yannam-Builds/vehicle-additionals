// Included inside the add-on namespace. All game calls run on the script thread.
KeroItem heavyItem;
int drama = 5;
bool heavyEnabled;
Vehicle protectedCar{};
bool restoreDamage, restoreTyres;
Vector3 previousVelocity{};
double protectionTimer;
unsigned impacts;
struct RecentHit {
    Vehicle car{};
    double seconds{};
};
RecentHit recent[24];

void releaseCar() {
    if (protectedCar.valid() && ENTITY::DOES_ENTITY_EXIST(protectedCar)) {
        if (restoreDamage) {
            ENTITY::SET_ENTITY_INVINCIBLE(protectedCar, FALSE);
            VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(protectedCar, TRUE);
        }
        if (restoreTyres) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(protectedCar, TRUE);
    }
    protectedCar = Vehicle{};
    for (auto& hit : recent) hit = {};
    previousVelocity = {};
    protectionTimer = 0;
}

void setHeavy(void*, int32_t value) {
    heavyEnabled = value != 0;
    if (!heavyEnabled) releaseCar();
    impacts = 0;
}

void heavyStatus(void*, char* out, uint32_t size) {
    if (!heavyEnabled) std::snprintf(out, size, "Off");
    else if (!protectedCar.valid()) std::snprintf(out, size, "Waiting for driver");
    else std::snprintf(out, size, "Protected | %u impacts", impacts);
}

// Kerosene's nearby vehicle list contains a five-word header and 16-byte handles.
// Snapshot the list before calling any additional game natives.
size_t traffic(Ped player, Vehicle (&cars)[64]) {
    alignas(16) uint64_t buffer[8]{};
    PED::GET_PED_NEARBY_VEHICLES(player, reinterpret_cast<Any>(buffer));
    const auto address = buffer[0];
    if (address < 65536 || address > UINTPTR_MAX - 0x1000) return 0;
    uint64_t count{};
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address + 16),
                           &count, sizeof count, nullptr) || count > 512 || !count) return 0;
    count = std::min<uint64_t>(count, std::size(cars));
    static_assert(sizeof(Vehicle) == 16);
    if (!ReadProcessMemory(GetCurrentProcess(), reinterpret_cast<void*>(address + 40),
                           cars, count * sizeof(Vehicle), nullptr)) return 0;
    return count;
}

// A heavy body transfers momentum along the horizontal contact normal.
// The engine keeps control of suspension, vertical motion and rotation.
bool impactVelocity(Vector3 incoming, Vector3 normal, Vector3 prior, Vector3& current) {
    const float distance = std::hypot(normal.x, normal.y);
    if (!(distance > .1f && distance < 20.f)) return false;
    normal.x /= distance;
    normal.y /= distance;
    auto project = [&](Vector3 v) { return v.x * normal.x + v.y * normal.y; };
    const float approach = project(incoming);
    const float closing = approach - project(prior);
    if (!(approach > 1.f && closing > .8f && closing < 180.f)) return false;
    // Effective mass ratio 15:1 and restitution 0.18. Subtract the impulse
    // already delivered by the solver before adding any extra speed.
    // Level 5 preserves the original response. Higher levels exaggerate the impulse.
    const float multiplier = drama <= 5 ? .2f * drama : 1.f + .35f * (drama - 5);
    const float target = project(prior) + multiplier * 1.18f * (15.f / 16.f) * closing;
    const float extra = std::clamp(target - project(current), 0.f, 48.f + 8.f * std::max(0, drama - 5));
    if (!std::isfinite(extra) || !std::isfinite(current.z)) return false;
    current.x += normal.x * extra;
    current.y += normal.y * extra;
    return true;
}

struct TrafficSample { Vehicle car; Vector3 velocity; };
TrafficSample samples[64]{};
size_t sampleCount;

bool pushTraffic(Ped player, Vehicle car, Vector3 incoming) {
    Vehicle cars[64]{};
    const size_t count = traffic(player, cars);
    TrafficSample next[64]{};
    size_t seen = 0;
    const auto here = ENTITY::GET_ENTITY_COORDS(car, FALSE);
    bool hit = false;
    for (size_t i = 0; i < count; ++i) {
        const auto other = cars[i];
        if (!other.valid() || other == car || !ENTITY::DOES_ENTITY_EXIST(other) ||
            !ENTITY::IS_ENTITY_A_VEHICLE(other)) continue;
        auto offset = ENTITY::GET_ENTITY_COORDS(other, FALSE);
        offset.x -= here.x;
        offset.y -= here.y;
        if (std::hypot(offset.x,offset.y) > 18.f) continue;
        auto velocity = vh::invoke<Vector3>(speedVector, other, FALSE);
        next[seen++] = {other, velocity};
        if (!ENTITY::IS_ENTITY_TOUCHING_ENTITY(car, other) ||
            !carClass(vh::invoke<int>(vehicleClass, other))) continue;
        auto slot = std::find_if(std::begin(recent), std::end(recent),
            [&](const RecentHit& h) { return h.seconds > 0 && h.car == other; });
        if (slot != std::end(recent)) {
            slot->seconds = .25;
            continue;
        }
        auto prior = velocity;
        for (size_t j = 0; j < sampleCount; ++j)
            if (samples[j].car == other) prior = samples[j].velocity;
        if (!impactVelocity(incoming, offset, prior, velocity)) continue;
        ENTITY::SET_ENTITY_VELOCITY(other, velocity);
        slot = std::min_element(std::begin(recent), std::end(recent),
            [](const RecentHit& a, const RecentHit& b) { return a.seconds < b.seconds; });
        *slot = {other, .25};
        ++impacts;
        hit = true;
    }
    std::copy_n(next, seen, samples);
    sampleCount = seen;
    return hit;
}

void heavyTick(Ped player, Vehicle car, double dt) {
    if (protectedCar != car) {
        releaseCar();
        sampleCount = 0;
        protectedCar = car;
        restoreDamage = ENTITY::GET_ENTITY_CAN_BE_DAMAGED(car) != FALSE;
        restoreTyres = VEHICLE::GET_VEHICLE_TYRES_CAN_BURST(car) != FALSE;
    }
    protectionTimer -= dt;
    if (protectionTimer <= 0) {
        if (restoreDamage) {
            ENTITY::SET_ENTITY_INVINCIBLE(car, TRUE);
            VEHICLE::SET_VEHICLE_CAN_BE_VISIBLY_DAMAGED(car, FALSE);
        }
        if (restoreTyres) VEHICLE::SET_VEHICLE_TYRES_CAN_BURST(car, FALSE);
        protectionTimer = .5;
    }
    for (auto& hit : recent) hit.seconds -= dt;
    Vector3 now = vh::invoke<Vector3>(speedVector, car, FALSE);
    if (drama && dt > 0 && dt < .2 && !ENTITY::IS_ENTITY_IN_AIR(car) &&
        pushTraffic(player, car, previousVelocity)) {
        now.x = previousVelocity.x;
        now.y = previousVelocity.y;

        ENTITY::SET_ENTITY_VELOCITY(car, now);
    }
    previousVelocity = now;
}
