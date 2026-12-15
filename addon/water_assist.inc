KeroItem walkWaterItem, driveWaterItem;
bool walkWater, driveWater;
const char* waterStatus = "Off";
Entity waterEntity{};
float vehicleLift = .65f;

void setWater(void* setting, int32_t value) {
    *static_cast<bool*>(setting) = value != 0;
    waterStatus = walkWater || driveWater ? "Waiting for water" : "Off";
    waterEntity = {};
}
void showWater(void*, char* out, uint32_t size) {
    std::snprintf(out, size, "%s", waterStatus);
}

bool waterContact(float surface, float z, float ground, bool haveGround, float lift) {
    return std::isfinite(surface) && std::isfinite(z) &&
           (!haveGround || (std::isfinite(ground) && ground < surface - .18f)) &&
           z >= surface - 2.5f && z <= surface + lift + .7f;
}

float waterVehicleLift(Vehicle car) {
    if (!nativeExists(0x2FAB58182347222Aull)) return .65f;
    const auto model = vh::invoke<uint64_t>(0x6DEF2C9A2589560Cull, car);
    alignas(16) float low[8]{}, high[8]{};
    vh::invoke<void>(0x2FAB58182347222Aull, model, reinterpret_cast<Any>(low),
                     reinterpret_cast<Any>(high));
    return std::isfinite(low[2]) && low[2] < -.25f && low[2] > -4.f ? -low[2] : .65f;
}

float axisWithDeadZone(SHORT input) {
    return std::abs(int(input)) < 7500 ? 0.f : float(input) / 32768.f;
}

bool waterTick(Ped player, Vehicle car, bool driving, double dt) {
    if (!walkWater && !driveWater) return false;
    waterStatus = "Waiting for water";
    const bool inVehicle = car.valid() && ENTITY::DOES_ENTITY_EXIST(car);
    if ((inVehicle && (!driving || !driveWater)) ||
        (!inVehicle && !walkWater) || ENTITY::IS_ENTITY_DEAD(player)) return false;
    const Entity target = inVehicle ? Entity(car) : Entity(player);
    if (target != waterEntity) {
        vehicleLift = inVehicle ? waterVehicleLift(car) : 1.f;
        waterEntity = target;
    }
    const auto pos = ENTITY::GET_ENTITY_COORDS(target, FALSE);
    auto probe = pos;
    probe.z += 2.f;
    alignas(16) float height[4]{}, ground[4]{};
    alignas(16) uint32_t material[4]{}, flags[4]{};
    if (!WATER::GET_WATER_HEIGHT_NO_WAVES(probe, reinterpret_cast<Any>(height))) return false;
    const bool haveGround = vh::invoke<BOOL>(groundQuery, probe, 1, 0,
                                            &ground[0], &material[0], &flags[0]) != FALSE;
    if (!waterContact(height[0], pos.z, ground[0], haveGround, vehicleLift)) return false;
    auto velocity = vh::invoke<Vector3>(speedVector, target, FALSE);
    auto forward = ENTITY::GET_ENTITY_FORWARD_VECTOR(target);
    const float length = std::hypot(forward.x,forward.y);
    if (!(dt > 0 && dt < .2 && length > .1f && std::isfinite(velocity.x) &&
          std::isfinite(velocity.y))) return false;
    forward.x /= length;
    forward.y /= length;

    XINPUT_GAMEPAD pad{};
    float throttle = 0, steer = 0;
    if (gameHasFocus()) {
        readController(pad);
        auto key = [](int v) { return (GetAsyncKeyState(v) & 0x8000) ? 1.f : 0.f; };
        throttle = inVehicle ? (float(pad.bRightTrigger) - pad.bLeftTrigger) / 255.f
                             : axisWithDeadZone(pad.sThumbLY);
        throttle = std::clamp(throttle + key('W') - key('S'), -1.f, 1.f);
        steer = std::clamp(axisWithDeadZone(pad.sThumbLX) + key('D') - key('A'), -1.f, 1.f);
    }
    const float elapsed = float(dt);
    if (inVehicle) {
        if (std::hypot(velocity.x,velocity.y) > 1.f && std::abs(steer) > .05f) {
            const float along = forward.x * velocity.x + forward.y * velocity.y;
            const float heading = std::atan2(-forward.x, forward.y) -
                                  steer * 1.15f * elapsed * (along < -.5f ? -1.f : 1.f);
            ENTITY::SET_ENTITY_HEADING(car, heading);
            forward.x = -std::sin(heading);
            forward.y = std::cos(heading);
        }
        const float blend = std::min(1.f, elapsed * (std::abs(throttle) > .12f ? 1.25f : .45f));
        const float desired = throttle * (throttle >= 0 ? 24.f : 7.f);
        velocity.x += (forward.x * desired - velocity.x) * blend;
        velocity.y += (forward.y * desired - velocity.y) * blend;
    } else {
        const float speed = 5.f / std::max(1.f, std::hypot(throttle,steer));
        velocity.x = speed * (forward.x * throttle + forward.y * steer);
        velocity.y = speed * (forward.y * throttle - forward.x * steer);
    }
    const float error = height[0] + vehicleLift - pos.z;
    if (error > .23f) {
        auto rise = pos;
        rise.z += error;
        ENTITY::SET_ENTITY_COORDS(target, rise, FALSE, FALSE, FALSE, FALSE, -1.f);
        velocity.z = 0;
    } else {
        velocity.z = std::clamp(8.f * error, -2.f, 1.5f);
    }
    ENTITY::SET_ENTITY_VELOCITY(target, velocity);
    waterStatus = inVehicle ? "Driving on water" : "Walking on water";
    return true;
}
