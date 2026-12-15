// Included inside the add-on namespace. All game calls run on the script thread.
KeroItem heavyItem, weightItem;
bool customWeight;
int massRatio = 25;
void enableWeight(void*, int32_t value) { customWeight = value != 0; }
void changeWeight(void*, int32_t value) { massRatio = std::clamp<int>(value,1,50); }
float mass() { return customWeight ? float(massRatio) : 15.f; }

bool traceAvailable() {
    static const bool ok = nativeExists(0x5CE1AA79C886F927ull) && nativeExists(0xAEF704E212175383ull);
    return ok;
}
bool traceContact(Entity ignore, Vector3 from, Vector3 to, Entity& other) {
    if (!traceAvailable()) return false;
    int h = SHAPETEST::START_EXPENSIVE_SYNCHRONOUS_SHAPE_TEST_LOS_PROBE(from,to,-1,ignore,7);
    alignas(16) uint64_t hit[2]{}, end[2]{}, normal[2]{}, ent[2]{};
    if (!h || vh::invoke<uint32_t>(0xAEF704E212175383ull,h,hit,end,normal,ent,FALSE)!=2 ||
        !(hit[0]&255)) return false;
    other.a=ent[0]; other.b=ent[1];
    return true;
}
int drama = 5;
bool heavyEnabled;
Vehicle protectedCar{};
bool restoreDamage, restoreTyres;
Vector3 previousVelocity{};
double protectionTimer;
unsigned impacts;
struct RecentHit {
    Entity car{};
    double seconds{};
};
RecentHit recent[24];

// Driver protection belongs to a single driver/car pair. Keep the health
// baseline current outside impacts so ordinary damage is never banked.
Ped beltedDriver{};
int lastDriverHealth;
double crashWindow;
unsigned recoveredHits;

void releaseDriver() {
    if (beltedDriver.valid() && ENTITY::DOES_ENTITY_EXIST(beltedDriver)) {
        if (nativeExists(0xE4B883B7859ACA96ull))
            PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(beltedDriver, 0);
        if (nativeExists(0xA95AB1D54ED7C88Full))
            PED::SET_PED_CAN_RAGDOLL(beltedDriver, TRUE);
    }
    beltedDriver = {};
    lastDriverHealth = 0;
    crashWindow = 0;
}

void protectDriver(Ped player, Vehicle car, Vector3 velocity, double dt, bool seated) {
    if (beltedDriver != player) {
        releaseDriver();
        if (!seated) return;
        beltedDriver = player;
    }
    if (seated) {
        if (nativeExists(0xE4B883B7859ACA96ull))
            PED::SET_PED_CAN_BE_KNOCKED_OFF_VEHICLE(player, 1);
        if (nativeExists(0xA95AB1D54ED7C88Full))
            PED::SET_PED_CAN_RAGDOLL(player, FALSE);
    }
    const float delta = std::hypot(velocity.x - previousVelocity.x,
                                   velocity.y - previousVelocity.y);
    const bool continuous = dt > 0 && dt < .25;
    crashWindow = continuous ? std::max(0., crashWindow - dt) : 0.;
    const bool contact = continuous && nativeExists(0x38B06F0020E78AE1ull) &&
                         ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING(car);
    if (contact && (delta > 2.f || std::hypot(previousVelocity.x,previousVelocity.y) > 6.f))
        crashWindow = .14;

    if (nativeExists(0x158C3F087DC97878ull) && nativeExists(0x742054EA53D89812ull)) {
        int health = ENTITY::GET_ENTITY_HEALTH(player);
        if (health > 0 && health < lastDriverHealth && crashWindow > 0 &&
            !ENTITY::IS_ENTITY_DEAD(player)) {
            ENTITY::SET_ENTITY_HEALTH(player,lastDriverHealth,Entity{},FALSE,FALSE);
            health = lastDriverHealth;
            ++recoveredHits;
        }
        lastDriverHealth = health;
    }
    if (seated || crashWindow <= 0 || !nativeExists(0xA7E3A4AAB81B1688ull) ||
        !nativeExists(0x61E3F9C208A4F29Dull) || !PED::IS_PED_RAGDOLL(player) ||
        ENTITY::IS_ENTITY_DEAD(player) || ENTITY::IS_ENTITY_DEAD(car) ||
        VEHICLE::GET_PED_IN_VEHICLE_SEAT(car,-1).valid()) return;
    if (nativeExists(0xDFBB49C9BCC22001ull) && PED::IS_PED_JUMPING_OUT_OF_VEHICLE(player)) return;
    const auto driverPos = ENTITY::GET_ENTITY_COORDS(player,FALSE);
    const auto carPos = ENTITY::GET_ENTITY_COORDS(car,FALSE);
    if (std::hypot(driverPos.x-carPos.x,driverPos.y-carPos.y,driverPos.z-carPos.z) < 6.f)
        PED::SET_PED_INTO_VEHICLE(player,car,-1);
}

void releaseCar() {
    releaseDriver();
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
    impacts = recoveredHits = 0;
}

void heavyStatus(void*, char* out, uint32_t size) {
    if (!heavyEnabled) std::snprintf(out, size, "Off");
    else if (!protectedCar.valid()) std::snprintf(out, size, "Waiting for driver");
    else std::snprintf(out, size, "Belted | %u impacts | %u HP saves", impacts, recoveredHits);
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
    // Default mass ratio 15:1 and restitution 0.18. Subtract the impulse
    // already delivered by the solver before adding any extra speed.
    // Level 5 preserves the original response. Higher levels exaggerate the impulse.
    const float multiplier = drama <= 5 ? .2f * drama : 1.f + .35f * (drama - 5);
    const float target = project(prior) + multiplier * 1.18f * (mass() / (mass()+1.f)) * closing;
    const float extra = std::clamp(target - project(current), 0.f, 48.f + 8.f * std::max(0, drama - 5));
    if (!std::isfinite(extra) || !std::isfinite(current.z)) return false;
    current.x += normal.x * extra;
    current.y += normal.y * extra;
    return true;
}

struct TrafficSample { Entity car; Vector3 velocity; };
TrafficSample samples[68]{};
size_t sampleCount;

bool pushTraffic(Ped player, Vehicle car, Vector3 incoming) {
    Vehicle cars[64]{};
    const size_t count = traffic(player, cars);
    TrafficSample next[68]{};
    size_t seen = 0;
    const auto here = ENTITY::GET_ENTITY_COORDS(car, FALSE);
    bool hit = false;
    auto consider = [&](Entity other) {
        if (!other.valid() || other == car || !ENTITY::DOES_ENTITY_EXIST(other)) return;
        for (size_t j=0; j<seen; ++j) if (next[j].car==other) return;
        if (!ENTITY::IS_ENTITY_A_VEHICLE(other)) {
            if (!ENTITY::IS_ENTITY_AN_OBJECT(other) || !ENTITY::DOES_ENTITY_HAVE_PHYSICS(other)
                || ENTITY::IS_ENTITY_STATIC(other) || ENTITY::IS_ENTITY_ATTACHED(other)) return;
        }
        if (nativeExists(0xA848BFF0F7C2B682ull) && ENTITY::_IS_ENTITY_FROZEN(other)) return;
        auto offset = ENTITY::GET_ENTITY_COORDS(other, FALSE);
        offset.x -= here.x;
        offset.y -= here.y;
        if (std::hypot(offset.x,offset.y) > 18.f) return;
        auto velocity = vh::invoke<Vector3>(speedVector, other, FALSE);
        next[seen++] = {other, velocity};
        if (!ENTITY::IS_ENTITY_TOUCHING_ENTITY(car, other)) return;
        auto slot = std::find_if(std::begin(recent), std::end(recent),
            [&](const RecentHit& h) { return h.seconds > 0 && h.car == other; });
        if (slot != std::end(recent)) {
            slot->seconds = .25;
            return;
        }
        auto prior = velocity;
        for (size_t j = 0; j < sampleCount; ++j)
            if (samples[j].car == other) prior = samples[j].velocity;
        if (!impactVelocity(incoming, offset, prior, velocity)) return;
        ENTITY::SET_ENTITY_VELOCITY(other, velocity);
        slot = std::min_element(std::begin(recent), std::end(recent),
            [](const RecentHit& a, const RecentHit& b) { return a.seconds < b.seconds; });
        *slot = {other, .25};
        ++impacts;
        hit = true;
    };
    for (size_t i=0; i<count; ++i) consider(cars[i]);
    // The nearby list omits props. Only probe on a collision, including reverse.
    const float speed = std::hypot(incoming.x,incoming.y);
    static const bool probes = traceAvailable() && nativeExists(0x38B06F0020E78AE1ull)
        && nativeExists(0x5C8A0210F5D85AB9ull) && nativeExists(0x4D5F4AE35AED4C0Eull)
        && nativeExists(0x5F09479E79B97520ull) && nativeExists(0x40A63F48119529C5ull);
    if (probes && speed>1.f && std::isfinite(speed) && ENTITY::HAS_ENTITY_COLLIDED_WITH_ANYTHING(car)) {
        const float x=incoming.x/speed, y=incoming.y/speed;
        for (int ray=0; ray<4; ++ray) {
            const float lateral = ray==1 ? -.8f : ray==2 ? .8f : 0.f;
            auto from=here;
            if (ray==3) from.z+=.35f;
            else { from.x+=lateral*y; from.y-=lateral*x; from.z-=.22f; }
            auto to=from;
            to.x+=x*5.f; to.y+=y*5.f;
            Entity contact{};
            if (traceContact(car,from,to,contact)) consider(contact);
        }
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
    protectDriver(player, car, now, dt, true);
    if (drama && dt > 0 && dt < .2 && !ENTITY::IS_ENTITY_IN_AIR(car) &&
        pushTraffic(player, car, previousVelocity)) {
        if (customWeight) {
            const float keep = mass()/(mass()+1.f);
            now.x += (previousVelocity.x-now.x)*keep;
            now.y += (previousVelocity.y-now.y)*keep;
            if (now.z > previousVelocity.z) now.z += (previousVelocity.z-now.z)*keep;
        } else {
            now.x = previousVelocity.x;
            now.y = previousVelocity.y;
        }

        ENTITY::SET_ENTITY_VELOCITY(car, now);
    }
    previousVelocity = now;
}
