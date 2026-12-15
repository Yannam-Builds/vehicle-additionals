#define VICEHOOK_BUILDING
#include "grip_assist.cpp"
#include <cassert>
#include <cstring>
#include <fstream>

uint64_t current, cells[16];
int count, writes;
int forceCalls;
int driverHealth=200, reseats;
bool harness, canRagdoll=true, thrown, seatEmpty, jumping;
uint32_t clockMs;
bool submerged, wheelsDown=true;
float upright=1.f;
uint32_t terrain;
float power=1;
float friction=1;
uint64_t lastReset;
bool onRoad = true, driving = true, airborne = false;
Vector3 result;
bool echoWrite;
uint64_t myCar = 456;
bool touching, armored, burstable = true, visibleDamage = true;
int launches, propHits;
bool collision, fixedProp;
Vector3 simulatedVelocity{0, 25, 0, 0};
void nativeInit(uint64_t id) { current = id; count = 0; }
void nativePush64(uint64_t cell) { cells[count++] = cell; }
BOOL nativeExists(uint64_t) { return TRUE; }
uint64_t* nativeCall() {
    static uint64_t ret[16];
    std::memset(ret, 0, sizeof ret);
    Vector3 vector{};
    switch (current) {
    case 0xE4B883B7859ACA96ull: harness=cells[2]==1; break;
    case 0xA95AB1D54ED7C88Full: canRagdoll=cells[2]!=0; break;
    case 0x158C3F087DC97878ull: ret[0]=driverHealth; break;
    case 0x742054EA53D89812ull:
        assert(cells[0]==123 && count==7);
        driverHealth=int(cells[2]);
        break;
    case 0xA7E3A4AAB81B1688ull: ret[0]=thrown; break;
    case 0xDFBB49C9BCC22001ull: ret[0]=jumping; break;
    case 0x61E3F9C208A4F29Dull:
        assert(seatEmpty && cells[0]==123 && cells[2]==myCar);
        ++reseats;
        driving=true;
        seatEmpty=false;
        break;
    case 0x582C0998B0981713ull: ret[0]=clockMs; break;
    case 0x53BB98DC221A3EDAull: ret[0]=submerged; break;
    case 0xAE9F3C41A9C67419ull: std::memcpy(ret,&upright,sizeof upright); break;
    case 0xACCB24C8CE258313ull:
        std::memcpy(&vector,cells+3,16);
        assert(vector.z<0 && vector.x==0 && vector.y==0);
        ++forceCalls;
        break;
    case 0x6471F11FF69D8A77ull: ret[0] = 123; break;
    case 0xD1F0E9882BD42914ull: ret[0] = 1; break;
    case 0xE5D157829F6B52FEull: ret[0] = myCar; break;
    case 0x8F49AC9944BF22DDull: ret[0] = driving ? 123 : seatEmpty ? 0 : 789; break;
    case 0x0D0FFA028A20618Cull: ret[0] = !armored; break;
    case 0x04A118052839F2CCull: ret[0] = burstable; break;
    case 0x3BD903475A3C78C9ull: armored = cells[2] != 0; break;
    case 0x17EEABE3B407ECE5ull: visibleDamage = cells[2] != 0; break;
    case 0xCAEF901A142F5B16ull: burstable = cells[2] != 0; break;
    case 0x05DEF27D30079634ull: {
        static uint64_t list[] = {0,0,2,0,0,456,0,987,0};
        list[5] = myCar;
        *reinterpret_cast<uint64_t*>(cells[2]) = reinterpret_cast<uint64_t>(list);
        break;
    }
    case 0x38B06F0020E78AE1ull: ret[0]=collision; break;
    case 0x5CE1AA79C886F927ull: ret[0]=collision; break;
    case 0xAEF704E212175383ull:
        *reinterpret_cast<uint64_t*>(cells[1])=1;
        *reinterpret_cast<uint64_t*>(cells[4])=888;
        ret[0]=2; break;
    case 0x5C8A0210F5D85AB9ull:
    case 0x4D5F4AE35AED4C0Eull: ret[0]=cells[0]==888; break;
    case 0x5F09479E79B97520ull: ret[0]=fixedProp; break;
    case 0x40A63F48119529C5ull:
    case 0x18AFB44582A4E077ull:
    case 0xA848BFF0F7C2B682ull: break;
    case 0xA03313B33C26950Bull: ret[0] = cells[0]!=888; break;
    case 0xB3C37BDC65DCFB59ull:
        assert(cells[0] == myCar && (cells[2] == 987 || cells[2]==888));
        ret[0] = cells[2]==888 ? collision : touching;
        break;
    case 0x080B82B65DBB2DCFull:
        std::memcpy(&friction, cells+2, sizeof friction);
        if (friction == 1) lastReset=cells[0];
        break;
    case 0xAD41E5E73182066Bull:
        std::memcpy(&power,cells+2,sizeof power);
        break;
    case vehicleClass: ret[0] = cells[0]==987 ? 8 : 7; break;
    case 0xD69AB11FF2A2EE6Aull: ret[0] = wheelsDown; break;
    case 0xB68DFF497791C813ull: ret[0] = airborne; break;
    case 0x6C660BB25792A0F9ull:
        if (cells[0] == 987 || cells[0]==888) { vector.y=4; std::memcpy(ret,&vector,16); }
        break;
    case groundQuery:
        assert(count==7 && cells[2]==1 && cells[3]==0);
        *reinterpret_cast<float*>(cells[4])=0;
        *reinterpret_cast<uint32_t*>(cells[5])=terrain;
        *reinterpret_cast<uint32_t*>(cells[6])=0;
        ret[0]=1; break;
    case roadQuery: ret[0] = onRoad; break;
    case speedVector: vector = cells[0]==888 ? Vector3{} : cells[0]==987 ? Vector3{2,0,-1,0} : heavyEnabled ? simulatedVelocity : echoWrite && writes ? result : Vector3{4, 25, -2, 0}; std::memcpy(ret, &vector, 16); break;
    case 0xA44F6468DBED263Full: vector = {0, 1, 0, 0}; std::memcpy(ret, &vector, 16); break;
    case 0x91692E90E3664484ull:
        if (cells[0]==888) { ++propHits; break; }
        if (cells[0] == 987) {
            std::memcpy(&vector, cells + 2, 16);
            assert(vector.z == -1 && vector.y > 25 && vector.x == 2);
            ++launches;
            break;
        }
        assert(count == 4 && cells[0] == myCar);
        std::memcpy(&result, cells + 2, 16);
        ++writes;
        break;
    default: assert(false);
    }
    return ret;
}
int main(int argc, char** argv) {
    KeroseneApiV1 host{};
    host.item_set_int = [](void*, KeroItem, int32_t) { return 0; };
    host.item_set_toggle = host.item_set_int;
    api = &host;
    tick(nullptr, .033);
    assert(writes == 0);
    maxBoth(nullptr);
    assert(enabled && asphalt == 10 && dirt == 10);
    tick(nullptr, .033);
    assert(writes == 1 && result.x < 2.5f && result.y > 25 && std::abs(std::hypot(result.x,result.y)-std::hypot(4.f,25.f))<.001f && result.z == -2);
    assert(std::strstr(status,"Unconfirmed"));
    setLevel(&dirt, 0);
    onRoad = false;
    tick(nullptr, .033);
    assert(writes == 1);
    setLevel(&dirt, 10);
    tick(nullptr, .033);
    assert(writes == 2);
    driving = false;
    tick(nullptr, .033);
    driving = true;
    airborne = true;
    tick(nullptr, .033);
    airborne = false;
    effectsOff(nullptr, nullptr);
    tick(nullptr, .033);
    assert(writes == 2);
    canSample=true;
    maxBoth(nullptr);
    dirt=0;
    onRoad=true;
    terrain=0xd4fac01du;
    tick(nullptr,.033);
    assert(writes==2 && sampled==2);
    terrain=0x03a8480du;
    onRoad=false;
    tick(nullptr,.12);
    assert(writes==3 && sampled==1);
    selectMode(nullptr,2);
    tick(nullptr,.033);
    assert(writes==3);
    selectMode(nullptr,1);
    tick(nullptr,.033);
    assert(writes==4);
    selectMode(nullptr,0);
    terrain=0;
    tick(nullptr,.033);
    assert(writes==4 && sampled==0);
    echoWrite=true;
    selectMode(nullptr,1);
    tick(nullptr,.033);
    assert(writes==5 && matched==1 && std::strstr(status,"Applied"));
    Vector3 slight{.1f,1,0,0};
    assert(correctSlide(slight,{0,1,0,0},10,.033) && slight.x<.1f && slight.x>=0);
    for (int level = 0; level <= 10; ++level) {
        for (int speed = -100; speed <= 100; ++speed) {
            Vector3 v{25, float(speed), 3, 0};
            correctSlide(v, {1,0,0,0}, level, .02);
            assert(v.x >= 25 && std::hypot(v.x,v.y) <= std::hypot(25.f,float(speed))+.001f && v.z == 3 && std::abs(v.y) <= std::abs(float(speed)));
            if (!level) assert(v.y == speed);
        }
    }
    effectsOff(nullptr, nullptr);
    Vector3 stopping{0,10,2,0};
    assert(!brake(stopping,{0,1,0,0},0,.1));
    assert(brake(stopping,{0,1,0,0},1,.1) && stopping.y==9 && stopping.z==2);
    assert(!brake(stopping,{0,-1,0,0},1,.1));
    Vector3 mild{}, strong{};
    assert(impactVelocity({15,0,0,0},{1,0,0,0},{},mild));
    drama=10;
    assert(impactVelocity({15,0,0,0},{1,0,0,0},{},strong));
    assert(strong.x > mild.x * 2 && strong.z == 0);
    drama=5;
    std::puts("PASS: braking, reverse, collision intensity and vertical velocity");
    Vector3 side{0,3,-2,0};
    assert(impactVelocity({20,0,0,0},{3,2,0,0},side,side));
    assert(side.x>0 && side.y>3 && side.z==-2);
    assert(!impactVelocity({10,0,0,0},{1,0,0,0},{12,0,0,0},side));
    assert(!impactVelocity({10,0,0,0},{-1,0,0,0},{},side));
    Vector3 slow{};
    assert(impactVelocity({2,0,0,0},{1,0,0,0},{},slow) && slow.x<3);
    setHeavy(nullptr, 1);
    tick(nullptr, .03);
    tick(nullptr, .03);
    assert(armored && !burstable && !visibleDamage && !launches);
    touching = true;
    simulatedVelocity.y = 1;
    tick(nullptr, .03);
    assert(result.y == 25 && launches == 1 && impacts == 1);
    tick(nullptr, .03);
    assert(launches == 1);
    myCar = 555;
    tick(nullptr, .03);
    assert(protectedCar.a == myCar && armored && !burstable);
    driving = false;
    tick(nullptr, .03);
    assert(!armored && burstable && visibleDamage);
    driving = true;
    tick(nullptr, .03);
    effectsOff(nullptr, nullptr);
    assert(!heavyEnabled && !armored && burstable && visibleDamage);
    std::puts("PASS: protection, contact only, speed recovery, cooldown, switch, exit and off");
    terrain=0xd4fac01du;
    setAsphaltEverywhere(nullptr,1);
    tick(nullptr,.033);
    assert(friction==1.25f && power>1 && adjusted.a==myCar);
    selectMode(nullptr,0);
    toggle(nullptr,1);
    dirt=0;
    int beforeWrites=writes;
    tick(nullptr,.033);
    assert(writes==beforeWrites && power>1);
    toggle(nullptr,0);
    setAsphaltEverywhere(nullptr,0);
    assert(friction==1 && power==1 && !adjusted.valid());
    setAsphaltEverywhere(nullptr,1);
    tick(nullptr,.033);
    lastReset=0;
    myCar=777;
    tick(nullptr,.033);
    assert(lastReset==555 && adjusted.a==777);
    terrain=0x03a8480du;
    tick(nullptr,.12);
    assert(friction==1 && lastReset==777);
    terrain=0xd4fac01du;
    tick(nullptr,.12);
    assert(friction==1.25f);
    driving=false;
    tick(nullptr,.033);
    assert(friction==1);
    driving=true;
    tick(nullptr,.033);
    effectsOff(nullptr,nullptr);
    assert(!liveAsphalt && friction==1);
    std::puts("PASS: live friction on dirt, instant disable, car switch, road, exit, all off");
    touching=false;
    simulatedVelocity={0,25,0,0};
    setHeavy(nullptr,1);
    enableWeight(nullptr,1);
    changeWeight(nullptr,100);
    assert(mass()==50);
    tick(nullptr,.03);
    collision=true;
    fixedProp=true;
    tick(nullptr,.03);
    assert(propHits==0);
    fixedProp=false;
    simulatedVelocity={0,0,7,0};
    tick(nullptr,.03);
    assert(propHits==1 && result.y>24 && result.y<25 && result.z<.2f);
    tick(nullptr,.03);
    assert(propHits==1);
    collision=false;
    effectsOff(nullptr,nullptr);
    assert(!customWeight && mass()==15);
    std::puts("PASS: non-car target, movable prop, static filter, weight and bounce");
    const Vector3 straight{0,25,0,0}, ahead{0,1,0,0};
    const float cruise = downforceImpulse(straight,ahead,0,.03);
    assert(cruise > 0 && downforceImpulse(straight,ahead,1,.03)>4*cruise);
    assert(downforceImpulse({6,25,0,0},ahead,0,.03)>4*cruise);
    assert(downforceImpulse(straight,ahead,1,.5)==0);
    assert(downforceImpulse(straight,ahead,0,.06)==2*cruise);
    setDownforce(nullptr,1);
    auto step = [] { clockMs+=33; tick(nullptr,.033); };
    step();
    step();
    assert(forceCalls==1);
    tick(nullptr,.033);
    wheelsDown=false;
    step();
    wheelsDown=true;
    airborne=true;
    step();
    airborne=false;
    submerged=true;
    step();
    submerged=false;
    upright=.1f;
    step();
    upright=1;
    step();
    assert(forceCalls==1);
    step();
    assert(forceCalls==2);
    effectsOff(nullptr,nullptr);
    step();
    assert(forceCalls==2 && !adaptiveDownforce);
    std::puts("PASS: adaptive force, braking, slip, timer, pause, wheels, air, water, roll and shutdown");
    myCar=456;
    simulatedVelocity={0,25,0,0};
    setHeavy(nullptr,1);
    step();
    assert(harness && !canRagdoll);
    driverHealth=185;
    step();
    assert(driverHealth==185);
    collision=true;
    simulatedVelocity.y=0;
    driverHealth=145;
    step();
    assert(driverHealth==185 && recoveredHits==1);
    driving=false;
    thrown=true;
    seatEmpty=true;
    step();
    assert(reseats==1 && driving);
    step();
    driving=false;
    seatEmpty=true;
    jumping=true;
    step();
    assert(reseats==1 && !harness && canRagdoll);
    driving=true;
    jumping=false;
    seatEmpty=false;
    thrown=false;
    collision=false;
    step();
    effectsOff(nullptr,nullptr);
    assert(!harness && canRagdoll && !beltedDriver.valid());
    std::puts("PASS: wall damage, unrelated health drop, ejection, voluntary exit and harness cleanup");
    if (argc == 2) {
        modsPath = argv[1];
        fs::create_directories(modsPath / "rpf");
        std::ofstream(modsPath / "rpf/common.rpf").put('x');
        fs::resize_file(modsPath / "rpf/common.rpf", 6701168);
        std::ofstream(modsPath / "vicerpf_mods.dll.disabled").put('v');
        assert(terrainSetting()==0);
        changeTerrain(nullptr,1);
        assert(terrainSetting()==1);
        changeTerrain(nullptr,0);
        assert(terrainSetting()==0);
        std::ofstream(modsPath / "rpf/conflict.rpf").put('x');
        changeTerrain(nullptr,1);
        assert(terrainSetting()==-1 && fs::exists(modsPath / "vicerpf_mods.dll.disabled"));
        std::puts("PASS: archive on, off, conflict");
    }
    std::puts("PASS: routing, max both, zero, passenger, airborne, effects off, 2211 velocity cases");
}
