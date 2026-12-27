
#include "pilot/Pilot.hpp"
#include "pilot/Motion.hpp"
#include "render/Effect.hpp"
#include "game/Game.hpp"
#include "render/Overlay.hpp"
#include <Spore/Simulator/cVehicle.h>
#include <Spore/Simulator/cCommodityNode.h>
#include <Spore/Simulator/cCreatureAnimal.h>
#include <cstddef>
#include <cmath>
#include <cstring>

using namespace Simulator;
using vm::V3;

namespace pilot {
namespace {
enum class Mode { Idle, Entering, Active, Exiting };

constexpr int kMouseLeft = 1000, kMouseMiddle = 1001, kMouseRight = 1002;

constexpr uint32_t kCursorAttack = 0x3570021;
constexpr uint32_t kCursorDefault = 0x1002;
constexpr uint32_t kCursorNone = 0x1001;

constexpr uint32_t kCursorGoodieHut = 0x56e3a22;
constexpr float kMouseDegreesPerPixel = 0.25f;
constexpr float kEnterSeconds = 1.0f, kExitSeconds = 0.8f, kPilotVignette = 0.22f;
constexpr DWORD kDoubleClickMs = 450, kDoubleShiftMs = 400;
constexpr uint32_t kDrivenFrameColor = 0xffff2020;
constexpr DWORD kSkyNameDelayMs = 250;
constexpr float kLookUpMax = 1.25f;
constexpr float kClickSlop = 4.0f;
constexpr float kMarkerScale = 0.7f;
constexpr float kCruiseHeight = 70.0f, kAirClearance = 15.0f, kSqueeze = 0.12f, kHardRam = 0.15f, kRub = 0.05f;

bool IsActionCursor(uint32_t id) {
    switch (id) {
    case 0x3570021:
    case 0x3febe41:
    case 0x5d53800:
        return true;
    }
    return false;
}

struct State {
    Mode mode = Mode::Idle;
    cVehicle* veh = nullptr;
    cSpatialObject* sp = nullptr;
    const void* lock = nullptr;
    int loco = 0, purpose = 0;

    V3 pos, vel;
    V3 fwd{0, 1, 0};
    float ground = 0, cruise = 0, bound = 3, probeSide = 1;
    motion::Style style = motion::Style::Ground;
    motion::Spec spec;
    motion::Body body;
    V3 lf{0, 1, 0}, lu{0, 0, 1};
    bool transposed = false;

    float camYaw = 0, camPitch = 0.36f, zoom = 1, baseDist = 20, lookH = 2;
    V3 camPos, camTarget;
    bool camInit = false;
    game::CamXf from, last;
    bool haveLast = false;
    float t = 0, dur = 1;
    App::cViewer* viewer = nullptr;

    bool swallowBtn[8] = {};
    bool swallowKey[256] = {};
    bool orbit = false;
    int orbitVk = VK_MBUTTON;
    float orbitMoved = 0;
    DWORD orbitTick = 0;
    POINT anchor{};
    int wheel = 0;
    const void* lastClickVeh = nullptr;
    DWORD lastClickTick = 0;
    float lastClickX = 0, lastClickY = 0;
    bool shiftWas = false, escWas = false;
    DWORD lastShiftTick = 0;

    bool firing = false;
    const void* fireTarget = nullptr;
    const void* orderTarget = nullptr;
    DWORD lastFireTick = 0, lastSelectCheck = 0;
    cGameData* hover = nullptr;
    const char16_t* skyName = nullptr;
    DWORD skySince = 0;
    bool hoverValid = false;
    int actKey = 0;

    uint32_t nativeCursor = kCursorDefault;
    DWORD nativeCursorTick = 0;
    uint32_t forcedCursor = 0;

    float arrowAngle = -vm::kPi / 2;

    float time = 0, animSpeed = 0;
    float wet = 0, wetTimer = 0;

    cGameData* dock = nullptr;
    DWORD dockTick = 0;
    cGameData* raid = nullptr;
    V3 raidAt;
    float raidReach = 0;
    bool raidDocking = false;
    DWORD raidScan = 0;
    const void* triedHut = nullptr;
    V3 triedHutAt;
    float triedHutReach = 0;
    const void* refusedTarget = nullptr;

    bool ownAct = false;
    bool uiOrderSet = false;
    const void* uiOrder = nullptr;
    DWORD rolloverTick = 0;
    DWORD rolloverClickTick = 0;
    bool cinematic = false;
    int activeCamera = -2;
    int pilotCamera = -2;

    cVehicle* pending = nullptr;
};

State S;

DWORD Now() {
    return GetTickCount();
}

bool Down(int vk) {
    return (GetAsyncKeyState(vk) & 0x8000) != 0;
}

bool Piloting() {
    return S.mode == Mode::Entering || S.mode == Mode::Active;
}

bool UsesHeldFire() {
    return S.purpose == kVehicleMilitary && S.loco == kVehicleAir;
}

float Wrap(float a) {
    while (a > vm::kPi)
        a -= 2 * vm::kPi;
    while (a < -vm::kPi)
        a += 2 * vm::kPi;
    return a;
}

game::CamXf Blend(const game::CamXf& a, const game::CamXf& b, float e) {
    game::CamXf r;
    r.pos = vm::Lerp(a.pos, b.pos, e);
    r.rot = vm::ToMatrix(vm::Slerp(vm::ToQuat(a.rot), vm::ToQuat(b.rot), e));
    float s = vm::Len(game::ToSurface(r.pos)) + 1.5f;
    if (vm::Len(r.pos) < s)
        r.pos = vm::Norm(r.pos) * s;
    return r;
}

void RestoreCursor() {
    if (S.forcedCursor) {
        game::SetNativeCursor(S.nativeCursor && S.nativeCursor != kCursorNone ? S.nativeCursor : kCursorDefault);
        S.forcedCursor = 0;
    }
}

uint32_t WantedCursor() {
    if (S.orbit)
        return kCursorDefault;
    if (game::PieMenuOpen() || S.purpose == kVehicleEconomic)
        return 0;
    if (S.hoverValid && game::IsCityHall(S.hover))
        return kCursorAttack;
    if (S.hoverValid)
        return IsActionCursor(S.nativeCursor) && Now() - S.nativeCursorTick < 300 ? S.nativeCursor : kCursorAttack;
    return 0;
}

void UpdateCursor() {
    uint32_t want = WantedCursor();
    if (want) {
        if (game::ActiveCursorId() != want && game::SetNativeCursor(want))
            S.forcedCursor = want;
    } else {
        RestoreCursor();
    }
}

void InitAxes() {
    V3 pos = game::Position(S.sp);
    V3 up = vm::Norm(pos);
    vm::M3 m0 = vm::ToMatrix(game::Orientation(S.sp));
    V3 dir = game::Direction(S.sp);
    bool dirOk = vm::Finite(dir) && vm::Len(dir) > 0.5f;
    const V3 axes[3] = {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}};
    float bestScore = -1;
    int bestConv = 0, bestAxis = 1;
    float bestSign = 1;
    if (dirOk) {
        for (int conv = 0; conv < 2; ++conv) {
            vm::M3 mc = conv ? vm::Transposed(m0) : m0;
            V3 l = vm::ToLocal(mc, vm::Norm(dir));
            float c[3] = {l.x, l.y, l.z};
            for (int k = 0; k < 3; ++k)
                if (std::fabs(c[k]) > bestScore) {
                    bestScore = std::fabs(c[k]);
                    bestConv = conv;
                    bestAxis = k;
                    bestSign = c[k] < 0 ? -1.0f : 1.0f;
                }
        }
    }
    S.transposed = bestConv == 1;
    S.lf = axes[bestAxis] * bestSign;
    vm::M3 mc = S.transposed ? vm::Transposed(m0) : m0;
    V3 lu = vm::ToLocal(mc, up);
    float c[3] = {lu.x, lu.y, lu.z};
    int upAxis = bestAxis == 2 ? 1 : 2;
    float upBest = std::fabs(c[upAxis]) * 2.0f, upSign = c[upAxis] < 0 ? -1.0f : 1.0f;
    for (int k = 0; k < 3; ++k)
        if (k != bestAxis && std::fabs(c[k]) > upBest) {
            upBest = std::fabs(c[k]);
            upAxis = k;
            upSign = c[k] < 0 ? -1.0f : 1.0f;
        }
    S.lu = axes[upAxis] * upSign;
    V3 f = dirOk ? dir : vm::ToWorld(mc, S.lf);
    S.fwd = vm::Norm(vm::Flatten(f, up), vm::Norm(vm::Flatten({0, 0, 1}, up), {1, 0, 0}));
}

vm::Q BuildOrientation(const V3& up, const V3& fwd) {
    vm::M3 a = vm::M3::FromRows(vm::Cross(S.lf, S.lu), S.lf, S.lu);
    vm::M3 b = vm::M3::FromRows(vm::Norm(vm::Cross(fwd, up)), fwd, up);
    vm::M3 m = vm::Mul(vm::Transposed(a), b);
    if (S.transposed)
        m = vm::Transposed(m);
    return vm::ToQuat(m);
}

V3 Ground(const V3& p) {
    return S.loco == kVehicleLand ? vm::Norm(p) * game::HeightAt(p) : game::ToSurface(p);
}

float Height(const V3& p) {
    float r = vm::Len(Ground(p));
    return std::isfinite(r) ? r : S.body.rest - S.ground;
}

motion::Style StyleOf(cVehicle* v, float height) {
    uint32_t hint = v->mLocomotionHint;
    if (v->mLocomotion == kVehicleWater)
        return motion::Style::Ship;
    if (v->mLocomotion == kVehicleAir)
        return hint & 1 ? motion::Style::Flat : (hint & 2 ? motion::Style::Copter : motion::Style::Plane);
    return !(hint & 4) && height > 1.5f ? motion::Style::Hover : motion::Style::Ground;
}

void RefreshSpec() {
    S.style = StyleOf(S.veh, S.ground);
    float top = S.veh->mStandardSpeed, turn = S.veh->mTurnRate;
    if (!(top >= 3.0f && top < 500.0f))
        top = S.loco == kVehicleAir ? 22.0f : (S.loco == kVehicleWater ? 12.0f : 14.0f);
    if (top == S.spec.top && S.style == S.spec.style)
        return;
    S.spec = motion::SpecFor(S.style, top, S.bound);
    float native = S.loco == kVehicleLand ? vm::kPi : vm::kPi / 2;
    if (turn > 0.1f && turn < native)
        S.spec.yaw *= std::fmax(turn / native, 0.4f);
}

void SyncMotion() {
    S.pos = game::Position(S.sp);
    S.vel = {0, 0, 0};
    V3 up = vm::Norm(S.pos), dir = game::Direction(S.sp);
    if (vm::Finite(dir) && vm::Len(vm::Flatten(dir, up)) > 0.1f)
        S.fwd = vm::Norm(vm::Flatten(dir, up), S.fwd);
    vm::M3 m = vm::ToMatrix(game::Orientation(S.sp));
    V3 bodyUp = vm::Norm(vm::ToWorld(S.transposed ? vm::Transposed(m) : m, S.lu), up);
    S.body = motion::Body{};
    S.body.r = S.body.rest = vm::Len(S.pos);
    S.body.up = vm::Finite(bodyUp) && vm::Dot(bodyUp, up) > 0.1f ? bodyUp : up;
    if (motion::Flies(S.style)) {
        S.body.pitch = std::asin(vm::Clamp(-vm::Dot(S.body.up, S.fwd), -1, 1));
        S.body.roll = std::asin(vm::Clamp(vm::Dot(S.body.up, vm::Cross(S.fwd, up)), -1, 1));
    }
}

void HoldMotion() {
    float r = S.body.r;
    V3 up = S.body.up;
    S.body = motion::Body{};
    S.body.r = S.body.rest = r;
    S.body.up = up;
}

void InitMotion() {
    S.pos = game::Position(S.sp);
    float r = vm::Len(S.pos), surface = vm::Len(Ground(S.pos)), water = game::WaterLevel();
    S.ground = 0;
    if (S.loco == kVehicleLand)
        S.ground = vm::Clamp(r - surface, -1.0f, 4.0f);
    else if (S.loco == kVehicleWater)
        S.ground = vm::Clamp(r - surface, -2.0f, 2.0f);
    else
        S.cruise = water > 0 ? vm::Clamp(r - water, 20.0f, kCruiseHeight) : vm::Clamp(r - surface, 8.0f, 150.0f);
    S.bound = vm::Clamp(game::BoundingRadius(S.sp), 1.0f, 20.0f);
    S.spec.top = 0;
    RefreshSpec();
    SyncMotion();
    S.wet = S.wetTimer = 0;
    S.dock = nullptr;
}

void InitCamera() {
    S.baseDist = vm::Clamp(S.bound * 7.0f, 14.0f, 90.0f) * (S.loco == kVehicleAir ? 1.25f : 1.0f);
    S.lookH = S.bound * 0.9f + 1.0f;
    S.camYaw = 0;
    S.camPitch = S.loco == kVehicleAir ? 0.30f : 0.36f;
    S.zoom = 1;
    S.camInit = false;
    S.wheel = 0;
}

bool CityBlocks(const V3& from, const V3& to, V3* center = nullptr) {
    V3 cs[8];
    float rs[8];
    int n = game::CityObstacles(to, cs, rs, 8);
    for (int i = 0; i < n; ++i) {
        float R = rs[i] + S.bound * 0.6f + 1.0f;
        float d1 = vm::Len(to - cs[i]), d0 = vm::Len(from - cs[i]);
        if (d1 < R && d1 < d0 - 1e-4f) {
            if (center)
                *center = cs[i];
            return true;
        }
    }
    return false;
}

bool ShipStepBlocked(const V3& from, const V3& to) {
    V3 up = vm::Norm(to);
    V3 dir = vm::Norm(vm::Flatten(to - from, up), S.fwd);
    V3 nose = to + dir * (S.bound * 0.5f);
    if (game::IsInWater(from))
        return !game::IsInWater(to) || !game::IsInWater(nose);
    return game::IsInWater(to) ? false : game::HeightAt(to) >= game::HeightAt(from);
}

V3 ShoreNormal(const V3& from, const V3& to) {
    const float d = 3.0f;
    V3 up = vm::Norm(to);
    V3 dir = vm::Norm(vm::Flatten(to - from, up), S.fwd), side = vm::Cross(dir, up);
    V3 nose = to + dir * (S.bound * 0.5f);
    float along = game::HeightAt(nose + dir * d) - game::HeightAt(nose - dir * d);
    float across = game::HeightAt(nose + side * d) - game::HeightAt(nose - side * d);
    V3 rise = dir * along + side * across;
    return vm::Finite(rise) ? vm::Norm(rise * -1.0f, V3{}) : V3{};
}

struct Obstacle {
    cVehicle* vehicle = nullptr;
    V3 normal;
};

bool Blocked(const V3& from, const V3& to, Obstacle* hit = nullptr) {
    Obstacle met;
    if (!hit)
        hit = &met;
    *hit = Obstacle{};
    if (game::VehicleStepBlocked(S.veh, from, to, S.transposed, &hit->vehicle, &hit->normal))
        return true;
    V3 city;
    if (S.loco == kVehicleLand && CityBlocks(from, to, &city)) {
        hit->normal = vm::Norm(vm::Flatten(from - city, vm::Norm(from)), V3{});
        return true;
    }
    if (S.loco != kVehicleLand && S.loco != kVehicleWater)
        return false;
    float len = vm::Len(to - from);
    int n = len > 1.0f ? int(std::ceil(len / 1.0f)) : 1;
    if (n > 12)
        n = 12;
    V3 a = from;
    for (int i = 1; i <= n; ++i) {
        V3 b = vm::Lerp(from, to, float(i) / float(n));
        if (S.loco == kVehicleWater && ShipStepBlocked(a, b)) {
            hit->normal = ShoreNormal(a, b);
            return true;
        }
        if (game::SceneryStepBlocked(S.veh, a, b, S.transposed, &hit->normal))
            return true;
        a = b;
    }
    return false;
}

constexpr DWORD kTouchGapMs = 350, kGrindMs = 1200, kPushRamMs = 2000, kRamMs = 1000, kRamWindowMs = 12000,
                kRetreatMs = 2000, kVoiceMs = 5000, kForgetMs = 20000;
constexpr int kRamsForAttack = 3;
constexpr float kTouchDamage = 0.02f;

struct Contact {
    cVehicle* other = nullptr;
    DWORD seen = 0, hit = 0, retreat = 0, ram = 0, push = 0;
    DWORD rams[kRamsForAttack] = {};
    int nextRam = 0;
};

struct Contacts {
    Contact list[16];
    cVehicle* pending[8] = {};
    bool pendingRam[8] = {}, pendingHard[8] = {};
    int pendingCount = 0;
    DWORD voice = 0;
} C;

void CrewCallsIn(DWORD now) {
    if (now - C.voice > kVoiceMs) {
        C.voice = now;
        game::PlayTakeFire(S.veh);
    }
}

void NoteContact(cVehicle* other, bool ram, bool hard = true) {
    if (!other || other == S.veh)
        return;
    for (int i = 0; i < C.pendingCount; ++i)
        if (C.pending[i] == other) {
            C.pendingRam[i] |= ram;
            C.pendingHard[i] |= ram && hard;
            return;
        }
    if (C.pendingCount == 8)
        return;
    other->AddRef();
    C.pending[C.pendingCount] = other;
    C.pendingRam[C.pendingCount] = ram;
    C.pendingHard[C.pendingCount++] = ram && hard;
}

Contact* FindContact(cVehicle* other) {
    Contact* free = nullptr;
    Contact* oldest = &C.list[0];
    for (auto& c : C.list) {
        if (c.other == other)
            return &c;
        if (!c.other && !free)
            free = &c;
        if (int(c.seen - oldest->seen) < 0)
            oldest = &c;
    }
    Contact* c = free ? free : oldest;
    if (c->other)
        c->other->Release();
    *c = Contact{};
    other->AddRef();
    c->other = other;
    return c;
}

void Collide(cVehicle* other, Contact& c, bool attack, DWORD now) {
    auto* otherSp = game::Spatial(other);
    float otherBound = vm::Clamp(game::BoundingRadius(otherSp), 1.0f, 20.0f);
    V3 at = game::ContactPoint(S.veh, other, S.transposed);
    game::CollisionSparks(at, S.pos - game::Position(otherSp),
                          vm::Clamp(std::fmin(S.bound, otherBound) * 0.15f, 0.3f, 0.8f));
    uint32_t me = game::PlayerPoliticalID(), them = other->cGameData::mPoliticalID;
    game::VehicleDamage(other, kTouchDamage, attack && them != me ? me : uint32_t(-1), at, attack, kCollision);
    bool hurtSelf = game::VehicleDamage(S.veh, kTouchDamage, uint32_t(-1), at, attack, kCollision);
    if (hurtSelf)
        CrewCallsIn(now);
    bool hostile = game::HostileToPlayer(other, S.veh);
    bool busy = them == me && game::HasOrders(other);
    if (!hostile && !busy && game::VehicleAlive(other) && now - c.retreat > kRetreatMs) {
        if (game::Retreat(other, S.pos, vm::Clamp((S.bound + otherBound) * 4.0f, 30.0f, 80.0f)))
            c.retreat = now;
    }
}

void Touch(cVehicle* other, bool ram, bool hard, DWORD now) {
    Contact& c = *FindContact(other);
    bool fresh = now - c.seen > kTouchGapMs;
    c.seen = now;
    if (ram)
        c.push = now;
    game::CollisionScrape(other, game::ContactPoint(S.veh, other, S.transposed));
    if (!fresh && now - c.hit < kGrindMs)
        return;
    c.hit = now;
    ram = c.push && now - c.push <= kTouchGapMs && now - c.ram >= (fresh && hard ? kRamMs : kPushRamMs);
    if (ram) {
        c.ram = now;
        c.rams[c.nextRam++ % kRamsForAttack] = now;
    }
    bool attack = ram;
    for (DWORD t : c.rams)
        attack = attack && t && now - t <= kRamWindowMs;
    Collide(other, c, attack, now);
}

void ProcessContacts() {
    DWORD now = Now();
    for (int i = 0; i < C.pendingCount; ++i) {
        cVehicle* other = C.pending[i];
        if ((S.mode == Mode::Active || S.mode == Mode::Entering) && !S.cinematic && S.veh &&
            game::VehicleAlive(S.veh) && game::VehicleAlive(other))
            Touch(other, C.pendingRam[i], C.pendingHard[i], now);
        other->Release();
    }
    C.pendingCount = 0;
    for (auto& c : C.list)
        if (c.other && now - c.seen > kForgetMs) {
            c.other->Release();
            c = Contact{};
        }
}

void UpdateWater(float dt) {
    float water = game::WaterLevel(), bottom = 0, top = 0;
    bool wet = S.loco == kVehicleLand && water > 0 && game::VehicleHeightSpan(S.veh, S.transposed, bottom, top) &&
               water > bottom;
    float was = S.wet;
    S.wet = wet ? vm::Clamp((water - bottom) / (top - bottom), 0.0f, 1.0f) : 0.0f;
    if (S.wet < 0.05f) {
        S.wetTimer = 0;
        return;
    }
    DWORD now = Now();
    if (was < 0.05f)
        CrewCallsIn(now);
    S.wetTimer += dt;
    float interval = 1.0f - 0.75f * S.wet;
    if (S.wetTimer < interval)
        return;
    S.wetTimer = std::fmin(S.wetTimer - interval, interval);
    if (game::VehicleDamage(S.veh, 0.01f + 0.05f * S.wet, uint32_t(-1), S.pos, true, kDrowning))
        CrewCallsIn(now);
}

void ClearContacts() {
    for (int i = 0; i < C.pendingCount; ++i)
        C.pending[i]->Release();
    C.pendingCount = 0;
    for (auto& c : C.list)
        if (c.other) {
            c.other->Release();
            c = Contact{};
        }
}

motion::Keys ReadKeys() {
    motion::Keys keys;
    if (game::GameHasFocus()) {
        keys.throttle = float((Down('W') || Down(VK_UP)) ? 1 : 0) - float((Down('S') || Down(VK_DOWN)) ? 1 : 0);
        keys.steer = float((Down('D') || Down(VK_RIGHT)) ? 1 : 0) - float((Down('A') || Down(VK_LEFT)) ? 1 : 0);
    }
    return keys;
}

float Footprint() {
    return vm::Clamp(S.bound * 0.75f, 2.0f, 8.0f);
}

motion::Surroundings Feel(const motion::Keys& keys, float dt, float& reach) {
    motion::Surroundings around;
    around.grip = S.body.grip;
    reach = 1;
    if (S.loco != kVehicleLand)
        return around;
    float slow = 0.01f * S.spec.top, d = Footprint();
    bool back = S.body.ahead < -slow || (S.body.ahead <= slow && keys.throttle < 0);
    float grade = (Height(S.pos + S.fwd * (back ? -d : d)) - Height(S.pos)) / d;
    grade = vm::Clamp(grade, -motion::kSteepest, motion::kSteepest);
    S.body.grade += (grade - S.body.grade) * vm::Approach(dt, 0.1f);
    float dry = 1.0f - S.wet;
    around.grade = S.body.grade * dry;
    around.limit = std::fmin(motion::SlopeLimit(around.grade), 1.0f - 0.75f * S.wet);
    reach = vm::Lerp(1.0f, motion::SlopeReach(std::fmax(grade, S.body.grade)), S.body.grip * dry);
    return around;
}

V3 Swing(const V3& pos, const V3& up, V3& fwd) {
    float angle = std::atan2(vm::Dot(vm::Cross(S.fwd, fwd), up), vm::Dot(S.fwd, fwd));
    V3 push;
    cVehicle* hit = nullptr;
    float depth = std::fabs(angle) < 1e-5f ? 0.0f : game::TurnContact(S.veh, pos, angle, S.transposed, push, &hit);
    if (!(depth > 0))
        return pos;
    if (hit)
        NoteContact(hit, false);
    if (!Blocked(pos, pos + push))
        return pos + push;
    if (depth < kSqueeze * S.bound)
        return pos;
    fwd = S.fwd;
    S.body.yawRate = 0;
    return pos;
}

V3 ProbeNormal(const V3& at, const V3& rest, const V3& up) {
    for (float angle : {0.35f, 0.7f, 1.05f, 1.4f})
        for (float side : {S.probeSide, -S.probeSide}) {
            V3 along = vm::Rotate(rest, up, angle * side) * std::cos(angle);
            if (!Blocked(at, at + along)) {
                S.probeSide = side;
                return vm::Norm(along - rest, V3{});
            }
        }
    return {};
}

V3 VelocityOf(cVehicle* v) {
    V3 velocity{v->mVelocity.x, v->mVelocity.y, v->mVelocity.z};
    return vm::Finite(velocity) ? velocity : V3{};
}

V3 Advance(V3 at, V3 rest, V3& velocity, const V3& up) {
    V3 before;
    for (int pass = 0; pass < 3 && vm::Len(rest) > 1e-5f; ++pass) {
        Obstacle hit;
        if (!Blocked(at, at + rest, &hit))
            return at + rest;
        if (pass && !Blocked(at, at + rest - before * 0.002f))
            return at + rest - before * 0.002f;
        float free = 0, stop = 1;
        for (int i = 0; i < 5 && vm::Len(rest) * (stop - free) > 0.02f; ++i) {
            float mid = (free + stop) * 0.5f;
            Obstacle nearer;
            if (Blocked(at, at + rest * mid, &nearer)) {
                stop = mid;
                hit = nearer;
            } else {
                free = mid;
            }
        }
        at += rest * free;
        rest = rest * (1.0f - free);
        V3 normal = hit.normal;
        if (!(vm::Dot(normal, rest) < 0) || vm::Dot(normal, before) > 0.995f)
            normal = ProbeNormal(at, rest, up);
        if (!pass)
            S.body.wall = normal;
        S.body.touch = 1;
        V3 leaving;
        bool slides = vm::Dot(normal, normal) > 0.5f;
        if (hit.vehicle) {
            leaving = normal * std::fmin(0.0f, vm::Dot(VelocityOf(hit.vehicle), normal));
            float into = -vm::Dot(velocity - leaving, normal), speed = vm::Len(velocity), slow = 0.1f * S.spec.top;
            bool hard = into > kHardRam * S.spec.top, rubs = slides && speed > slow && into < kRub * speed;
            NoteContact(hit.vehicle, hard || (!rubs && vm::Len(leaving) < slow), hard);
        }
        velocity = slides ? leaving + motion::Deflect(velocity - leaving, normal) : V3{};
        rest = slides ? motion::Deflect(rest, normal) : V3{};
        if (pass && vm::Dot(rest, before) < -0.02f * vm::Len(rest)) {
            velocity = {};
            return at;
        }
        if (vm::Dot(rest, rest) > 1e-10f)
            rest += normal * 0.002f;
        before = normal;
    }
    return at;
}

void RideOver(const V3& next, const V3& up, const V3& right, float reach, float dt) {
    auto& b = S.body;
    float here = Height(next), sag = S.style == motion::Style::Hover ? S.ground * 0.5f : motion::kSag;
    if (S.loco == kVehicleWater) {
        motion::Settle(b, S.spec, here + S.ground, 0, here + S.ground - sag, up, up, dt);
        return;
    }
    float d = Footprint();
    V3 at[4] = {next + S.fwd * d, next - S.fwd * d, next + right * d, next - right * d};
    float h[4];
    for (int i = 0; i < 4; ++i) {
        h[i] = Height(at[i]);
        at[i] = vm::Norm(at[i]) * h[i];
    }
    float rest = (here * 2 + h[0] + h[1] + h[2] + h[3]) / 6.0f + S.ground;
    float ahead = vm::Clamp((h[0] - h[1]) / (2 * d), -motion::kSteepest, motion::kSteepest);
    float side = vm::Clamp((h[2] - h[3]) / (2 * d), -motion::kSteepest, motion::kSteepest);
    V3 normal = vm::Norm(vm::Cross(at[2] - at[3], at[0] - at[1]), up);
    motion::Settle(b, S.spec, rest, (b.ahead * ahead + b.side * side) * reach, here + S.ground - sag, normal, up, dt);
}

float CruiseRadius(const V3& p) {
    float surface = Height(p), water = game::WaterLevel();
    return std::fmax((water > 0 ? water : surface) + S.cruise, surface + std::fmin(kAirClearance, S.cruise));
}

motion::Skyline LookAhead(const V3& pos, const V3& velocity) {
    motion::Skyline sky;
    sky.here = CruiseRadius(pos);
    const float ahead[3] = {0.6f, 1.4f, 2.6f};
    for (int i = 0; i < 3; ++i) {
        sky.when[i] = ahead[i];
        float half = S.body.yawRate * ahead[i] * 0.5f, chord = std::fabs(half) > 0.01f ? std::sin(half) / half : 1.0f;
        sky.there[i] = CruiseRadius(pos + vm::Rotate(velocity, vm::Norm(pos), half) * (ahead[i] * chord));
    }
    return sky;
}

void WritePose(const V3& up, const V3& right) {
    V3 bodyUp = motion::Flies(S.style) ? up : S.body.up;
    if (S.style == motion::Style::Ship) {
        bodyUp = vm::Rotate(bodyUp, S.fwd, 0.025f * std::sin(S.time * 1.3f));
        bodyUp = vm::Rotate(bodyUp, right, 0.018f * std::sin(S.time * 0.9f + 1.0f));
    }
    bodyUp = vm::Rotate(bodyUp, right, S.body.pitch);
    bodyUp = vm::Rotate(bodyUp, S.fwd, S.body.roll);
    game::RawSetPosition(S.sp, S.pos);
    game::RawSetOrientation(S.sp, BuildOrientation(bodyUp, vm::Norm(vm::Flatten(S.fwd, bodyUp), S.fwd)));
    S.veh->mVelocity.x = S.vel.x;
    S.veh->mVelocity.y = S.vel.y;
    S.veh->mVelocity.z = S.vel.z;
    S.veh->mIdlePosition.x = S.pos.x;
    S.veh->mIdlePosition.y = S.pos.y;
    S.veh->mIdlePosition.z = S.pos.z;
}

void Drive(float dt) {
    auto& b = S.body;
    V3 pos = S.pos, up = vm::Norm(pos);
    S.fwd = vm::Norm(vm::Flatten(S.fwd, up), vm::Norm(vm::Flatten({0, 0, 1}, up), {1, 0, 0}));
    S.vel = {0, 0, 0};
    S.animSpeed = 0;
    if (!(dt > 0)) {
        WritePose(up, vm::Cross(S.fwd, up));
        return;
    }
    RefreshSpec();
    motion::Keys keys = ReadKeys();
    float reach = 1;
    motion::Surroundings around = Feel(keys, dt, reach);
    motion::Skyline sky;
    if (motion::Flies(S.style)) {
        sky = LookAhead(pos, S.fwd * b.ahead + vm::Cross(S.fwd, up) * b.side);
        float need = motion::ClimbNeeded(sky, b.r, 0), most = motion::kClimbMax * S.spec.top;
        around.limit = need > most ? std::fmax(most / need, 0.1f) : 1.0f;
    }

    if (b.touch > 0.05f && !Blocked(pos, pos - b.wall * 0.4f))
        b.touch = 0;
    float before = b.ahead;
    V3 fwd = S.fwd;
    V3 path = motion::Travel(b, S.spec, keys, around, up, fwd, dt);
    V3 wanted = fwd * b.ahead + vm::Cross(fwd, up) * b.side, velocity = wanted;
    V3 next = Advance(Swing(pos, up, fwd), path * reach, velocity, up);
    V3 right = vm::Cross(fwd, up);
    b.ahead = vm::Dot(velocity, fwd);
    b.side = vm::Dot(velocity, right);
    b.accel = (b.ahead - before) / dt;
    motion::Impact(b, S.spec, wanted - velocity, fwd, right, dt);
    S.time += dt;

    V3 nUp = vm::Norm(next);
    S.fwd = vm::Norm(vm::Flatten(fwd, nUp), fwd);
    right = vm::Cross(S.fwd, nUp);
    if (motion::Flies(S.style))
        motion::Cruise(b, S.spec, sky, Height(next) + vm::Clamp(S.bound, 3.0f, 12.0f), dt);
    else
        RideOver(next, nUp, right, reach, dt);
    V3 moved = nUp * b.r;
    if (!vm::Finite(moved) || !std::isfinite(b.ahead + b.side + b.yawRate + b.climb + b.pitch + b.roll) ||
        !vm::Finite(b.up)) {
        SyncMotion();
        return;
    }
    S.pos = moved;
    S.vel = vm::Flatten(next - pos, nUp) * (1.0f / dt) + nUp * b.climb;
    float speed = vm::Len(S.vel), most = S.spec.top * 1.5f;
    bool wedged = b.wedged >= motion::kWedged && speed < 0.1f * S.spec.top;
    if (speed < 0.1f || wedged)
        S.vel = {0, 0, 0};
    else if (speed > most)
        S.vel = S.vel * (most / speed);
    S.animSpeed = std::fmax(wedged ? 0.0f : std::fabs(b.ahead), std::fabs(b.yawRate) * S.bound * 0.5f);
    WritePose(nUp, right);
}

void KeepRolling(const V3& velocity) {
    if (vm::Finite(velocity))
        S.body.ahead = vm::Clamp(vm::Dot(velocity, S.fwd), 0.0f, S.spec.top);
}

void Park() {
    if (!S.lock || S.loco != kVehicleLand || !game::InCiv() || !game::PlanetReady() || !game::VehicleAlive(S.veh))
        return;
    V3 up = vm::Norm(S.pos), right = vm::Cross(S.fwd, up);
    HoldMotion();
    for (int i = 0; i < 40; ++i)
        RideOver(S.pos, up, right, 1, 0.1f);
    S.pos = up * S.body.r;
    S.vel = {0, 0, 0};
    WritePose(up, right);
}

void UpdateClaim() {
    if (S.dock && game::CurrentOrderTarget(S.veh) != S.dock)
        S.dock = nullptr;
}

bool TypeValid(cGameData* obj) {
    if (!obj || obj->mbIsDestroyed)
        return false;
    uint32_t me = game::PlayerPoliticalID();
    uint32_t pid = obj->mPoliticalID;
    if (auto* v = game::AsVehicle(obj))
        return pid != me && game::VehicleAlive(v);
    if (game::Cast(obj, cCreatureAnimal::TYPE))
        return pid != me;
    if (game::Cast(obj, 0xE9CB8BA) || game::Cast(obj, 0x436F315))
        return pid != me && pid != uint32_t(-1);
    if (game::Cast(obj, 0x403DF5F))
        return pid != me;
    return false;
}

void EnsureSelected(bool force) {
    DWORD now = Now();
    if (!force && now - S.lastSelectCheck < 400)
        return;
    S.lastSelectCheck = now;
    if (!game::IsSelected(S.sp) || game::SelectedCount() != 1)
        game::SelectOnly(S.sp);
}

bool IsClaimTarget(cGameData* t) {
    if (!t)
        return false;
    return game::Cast(t, cCommodityNode::TYPE) && t->mPoliticalID == uint32_t(-1);
}

float TargetRingRadius(cSpatialObject* target, bool claim) {
    return claim ? game::ClaimRadius() : vm::Clamp(game::BoundingRadius(target) * 1.15f, 2.5f, 45.0f);
}

int EconomicSpiceRange(cGameData* target, const V3& position) {
    if (!target || target->mbIsDestroyed || !game::Cast(target, cCommodityNode::TYPE))
        return -1;
    bool claim = IsClaimTarget(target);
    if (!claim && !game::EconomicTarget(S.veh, target))
        return -1;
    auto* spatial = static_cast<cSpatialObject*>(game::Cast(target, 0x1186577));
    if (!spatial)
        return -1;
    if (claim)
        return vm::Len(game::Position(spatial) - position) <= game::ClaimRadius() ? 1 : 0;
    return vm::InsideGroundRing(position, game::ToSurface(game::Position(spatial)), TargetRingRadius(spatial, false))
               ? 1
               : 0;
}

int InActionRange(cGameData* t) {
    if (!t)
        return -1;
    if (S.purpose == kVehicleEconomic)
        return EconomicSpiceRange(t, S.pos);
    if (S.purpose == kVehicleCultural && !IsClaimTarget(t)) {
        t = game::FaithTarget(S.veh, t);
        if (!t)
            return 0;
    }
    auto* ts = static_cast<cSpatialObject*>(game::Cast(t, 0x1186577));
    if (IsClaimTarget(t)) {
        if (!ts)
            return -1;
        return vm::Len(game::Position(ts) - S.pos) <= game::ClaimRadius() ? 1 : 0;
    }
    float minR = 0, maxR = 0;
    if (!game::WeaponRange(S.veh, minR, maxR))
        return -1;
    int in = game::InWeaponRange(S.veh, t);
    if (in >= 0)
        return in;
    if (!ts)
        return -1;
    return vm::Len(game::Position(ts) - S.pos) <= maxR ? 1 : 0;
}

uint32_t ActionRangeColor(cGameData* target) {
    const uint32_t neutral = 0x90D8ECFF, inside = 0xD860FF7A, outside = 0xE0FF9A3C;
    int in = InActionRange(target);
    return in < 0 ? neutral : (in ? inside : outside);
}

bool CityHallAttackable(cGameData* hall) {
    uint32_t pid = hall ? uint32_t(hall->mPoliticalID) : uint32_t(-1);
    if (!game::IsCityHall(hall) || hall->mbIsDestroyed || pid == uint32_t(-1) || pid == game::PlayerPoliticalID())
        return false;
    auto* city = game::CityOf(hall);
    if (S.purpose == kVehicleCultural)
        return game::CityConvertible(city);
    return S.purpose == kVehicleMilitary && game::CityDefenseless(city);
}

bool Fire(cGameData* target) {
    if (!target || !S.veh)
        return false;
    if (game::EconomicTarget(S.veh, target)) {
        EnsureSelected(true);
        S.ownAct = true;
        bool accepted = game::Act(S.veh, target, S.actKey);
        S.ownAct = false;
        return accepted;
    }
    if (game::IsCityHall(target)) {
        EnsureSelected(true);
        S.ownAct = true;
        bool accepted = game::AttackCity(S.veh, game::CityOf(target));
        S.ownAct = false;
        if (!accepted)
            return false;
        S.orderTarget = game::CurrentOrderTarget(S.veh);
        S.fireTarget = target;
        S.lastFireTick = Now();
        S.dock = nullptr;
        return true;
    }
    if (IsClaimTarget(target)) {
        if (game::StartClaim(target, S.veh)) {
            S.fireTarget = target;
            S.lastFireTick = Now();
            return true;
        }
    }
    EnsureSelected(true);
    S.ownAct = true;
    bool faith = S.purpose == kVehicleCultural && !IsClaimTarget(target);
    bool accepted = faith ? game::AttackFaith(S.veh, target) : game::Act(S.veh, target, S.actKey);
    S.ownAct = false;
    if (!accepted)
        return false;
    S.orderTarget = game::CurrentOrderTarget(S.veh);
    S.fireTarget = target;
    S.lastFireTick = Now();
    S.dock = IsClaimTarget(target) && S.orderTarget ? target : nullptr;
    S.dockTick = Now();
    return true;
}

bool TryFire(cGameData* target) {
    if (S.purpose == kVehicleEconomic && !IsClaimTarget(target) && !game::EconomicTarget(S.veh, target))
        return false;
    int range = InActionRange(target);
    bool spice = S.purpose == kVehicleEconomic && target && game::Cast(target, cCommodityNode::TYPE);
    if (range == 0 || (spice && range != 1)) {
        if (S.refusedTarget != target) {
            game::PlayRefusal();
            S.refusedTarget = target;
        }
        return false;
    }
    S.refusedTarget = nullptr;
    return Fire(target);
}

void AttackPress() {
    cGameData* target = S.hoverValid ? S.hover : nullptr;
    S.refusedTarget = nullptr;
    if (UsesHeldFire()) {
        S.firing = true;
        if (target)
            TryFire(target);
    } else if (target) {
        TryFire(target);
    }
}

void AttackRelease() {
    if (UsesHeldFire() && S.firing) {
        S.firing = false;
        S.fireTarget = nullptr;
        if (S.veh)
            game::ClearOrders(S.veh);
    }
}

void UpdateAim() {
    bool overUI = game::PieMenuOpen() || (game::MouseOverUI() && !game::OverCityRollover());
    S.hover = overUI ? nullptr : game::PickHovered();
    if (S.hover && game::AsVehicle(S.hover) == S.veh)
        S.hover = nullptr;
    bool nativeFresh = Now() - S.nativeCursorTick < 300;
    S.hoverValid = S.hover && (nativeFresh ? IsActionCursor(S.nativeCursor) : TypeValid(S.hover));
    if (S.hover && game::IsCityHall(S.hover))
        S.hoverValid = CityHallAttackable(S.hover);
    if (game::EconomicTarget(S.veh, S.hover))
        S.hoverValid = game::EconomicMenuUsable();

    if (UsesHeldFire() && S.firing) {
        if (!Down(VK_LBUTTON) || !game::GameHasFocus()) {
            AttackRelease();
        } else if (S.hoverValid && S.hover != S.fireTarget && Now() - S.lastFireTick > 250) {
            TryFire(S.hover);
        } else if (S.fireTarget && !game::CurrentOrderTarget(S.veh) && S.hoverValid && Now() - S.lastFireTick > 400) {
            TryFire(S.hover);
        } else if (S.fireTarget && InActionRange(static_cast<cGameData*>(const_cast<void*>(S.fireTarget))) == 0 &&
                   game::CurrentOrderTarget(S.veh) == S.fireTarget) {
            game::ClearOrders(S.veh);
            S.fireTarget = nullptr;
        }
    }

    cGameData* t = game::CurrentOrderTarget(S.veh);
    bool ui = S.uiOrderSet && t && (!S.uiOrder || t == S.uiOrder);
    bool mine = t && (ui || t == S.raid || t == S.dock || (t == S.orderTarget && (!UsesHeldFire() || S.firing)));
    if (t && !mine)
        game::ClearOrders(S.veh);
    EnsureSelected(false);
    UpdateCursor();
}

void UpdateRaid() {
    if (S.raid) {
        cGameData* t = game::CurrentOrderTarget(S.veh);
        bool over = t != S.raid || S.raid->mbIsDestroyed;
        if (!over && vm::Len(S.raidAt - S.pos) <= S.raidReach + 6.0f)
            return;
        if (!over)
            game::ClearOrders(S.veh);
        S.raid->Release();
        S.raid = nullptr;
        return;
    }
    if (S.triedHut && vm::Len(S.triedHutAt - S.pos) > S.triedHutReach + 6.0f)
        S.triedHut = nullptr;
    DWORD now = Now();
    if (int(now - S.raidScan) < 150)
        return;
    S.raidScan = now;
    V3 c;
    float r = 0;
    cGameData* hut = game::NearestTribeHut(S.pos, c, r);
    float reach = S.bound + r + 1.5f;
    if (!hut || hut == S.triedHut || vm::Len(c - S.pos) > reach)
        return;
    S.triedHut = hut;
    S.triedHutAt = c;
    S.triedHutReach = reach;
    EnsureSelected(true);
    S.ownAct = true;
    game::Act(S.veh, hut, S.actKey);
    S.ownAct = false;
    if (cGameData* t = game::CurrentOrderTarget(S.veh)) {
        t->AddRef();
        S.raid = t;
        S.raidAt = c;
        S.raidReach = reach;
    }
}

bool MovementKey(int vk) {
    return vk == 'W' || vk == 'A' || vk == 'S' || vk == 'D' || vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT ||
           vk == VK_RIGHT;
}

void CancelTradeForManualDrive() {
    if (!Piloting() || S.cinematic || !S.veh || !S.sp || S.purpose != kVehicleEconomic || !game::GameHasFocus())
        return;
    int kind = game::CurrentOrderKind(S.veh);
    if (kind != game::kOrderTrade && kind != game::kOrderProposeTrade)
        return;
    S.uiOrderSet = false;
    S.uiOrder = nullptr;
    S.rolloverClickTick = 0;
    S.orderTarget = nullptr;
    S.fireTarget = nullptr;
    S.firing = false;
    V3 rolling = VelocityOf(S.veh);
    game::ClearOrders(S.veh);
    if (S.raidDocking) {
        SyncMotion();
        KeepRolling(rolling);
    }
    S.raidDocking = false;
    S.lock = S.sp;
    game::StopMovement(S.sp);
}

bool RaidDocking() {
    bool want = false, hands = false;
    if (S.mode == Mode::Active || S.raidDocking) {
        hands = game::GameHasFocus() && (Down('W') || Down('A') || Down('S') || Down('D') || Down(VK_UP) ||
                                         Down(VK_DOWN) || Down(VK_LEFT) || Down(VK_RIGHT));
        if (hands)
            CancelTradeForManualDrive();
        cGameData* live = game::CurrentOrderTarget(S.veh);
        if (S.uiOrderSet && (!live || (S.uiOrder && live != S.uiOrder))) {
            S.uiOrderSet = false;
        }
        cGameData* t = hands ? nullptr : live;
        if (t && S.uiOrderSet && (!S.uiOrder || t == S.uiOrder)) {
            want = true;
        } else if (t && t == S.raid) {
            want = vm::Len(S.raidAt - S.pos) <= S.raidReach;
        } else if (t && t == S.dock && Now() - S.dockTick > 1500) {
            auto* node = static_cast<cCommodityNode*>(game::Cast(S.dock, cCommodityNode::TYPE));
            want = node && !node->mConstructingVehicle.get() &&
                   vm::Len(game::Position(static_cast<cSpatialObject*>(node)) - S.pos) <= game::ClaimRadius() + 2.0f;
        }
    }
    if (want != S.raidDocking) {
        S.raidDocking = want;
        S.lock = want ? nullptr : S.sp;
        if (!want) {
            SyncMotion();
            if (hands)
                KeepRolling(VelocityOf(S.veh));
        }
    }
    if (S.raidDocking) {
        SyncMotion();
        S.vel = VelocityOf(S.veh);
    }
    return S.raidDocking;
}

void GroundRing(const V3& center, float radius, bool onGround, V3* out) {
    V3 up = vm::Norm(center);
    V3 a = vm::Norm(vm::Cross(S.fwd, up), {1, 0, 0});
    V3 b = vm::Norm(vm::Cross(up, a));
    float cr = vm::Len(center);
    for (int i = 0; i <= overlay::kRingPoints; ++i) {
        float th = 2 * vm::kPi * float(i) / float(overlay::kRingPoints);
        V3 q = center + (a * std::cos(th) + b * std::sin(th)) * radius;
        if (onGround) {
            float s = vm::Len(game::ToSurface(q));
            out[i] = vm::Norm(q) * (s + 0.6f);
        } else {
            out[i] = vm::Norm(q) * cr;
        }
    }
}

void UpdateOverlay() {
    static V3 pts[overlay::kRingPoints + 1];
    float minR = 0, maxR = 0;
    bool weapon = game::WeaponRange(S.veh, minR, maxR);
    bool claim = S.hoverValid && IsClaimTarget(S.hover);
    auto* ringTarget = S.hoverValid ? S.hover : nullptr;
    auto* ts = ringTarget ? static_cast<cSpatialObject*>(game::Cast(ringTarget, 0x1186577)) : nullptr;

    uint32_t status = ActionRangeColor(S.hoverValid ? S.hover : nullptr);

    if (weapon) {
        V3 groundPt = game::ToSurface(S.pos);
        float h = vm::Len(S.pos) - vm::Len(groundPt);
        float rh = maxR > h ? std::sqrt(maxR * maxR - h * h) : 0.0f;
        if (rh >= 1.0f)
            GroundRing(groundPt, rh, true, pts);
        else
            GroundRing(S.pos, maxR, false, pts);
        overlay::SetRing(overlay::kRingRange, pts, overlay::kRingPoints + 1, claim ? 0x50D8ECFF : status, 2.6f);
        if (minR > 2.0f && minR < maxR && rh >= 1.0f) {
            float rmin = minR > h ? std::sqrt(minR * minR - h * h) : 0.0f;
            if (rmin >= 1.0f) {
                GroundRing(groundPt, rmin, true, pts);
                overlay::SetRing(overlay::kRingMinRange, pts, overlay::kRingPoints + 1, 0x50FFFFFF, 1.5f);
            } else {
                overlay::SetRing(overlay::kRingMinRange, nullptr, 0, 0, 0);
            }
        } else {
            overlay::SetRing(overlay::kRingMinRange, nullptr, 0, 0, 0);
        }
    } else {
        overlay::SetRing(overlay::kRingRange, nullptr, 0, 0, 0);
        overlay::SetRing(overlay::kRingMinRange, nullptr, 0, 0, 0);
    }

    if (ts) {
        float r = TargetRingRadius(ts, claim);
        V3 tp = game::Position(ts), ground = game::ToSurface(tp);
        bool airborne = !claim && vm::Len(tp) - vm::Len(ground) > game::BoundingRadius(ts) + 3.0f;
        if (airborne)
            GroundRing(tp, r, false, pts);
        else
            GroundRing(ground, r, true, pts);
        overlay::SetRing(overlay::kRingTarget, pts, overlay::kRingPoints + 1, status | 0xFF000000, claim ? 2.6f : 2.0f);
    } else if (S.dock) {
        auto* ds = static_cast<cSpatialObject*>(game::Cast(S.dock, 0x1186577));
        if (ds) {
            GroundRing(game::ToSurface(game::Position(ds)), game::ClaimRadius(), true, pts);
            overlay::SetRing(overlay::kRingTarget, pts, overlay::kRingPoints + 1, 0xD860FF7A, 2.6f);
        }
    } else {
        overlay::SetRing(overlay::kRingTarget, nullptr, 0, 0, 0);
    }

    game::MinimapIcon icon{};
    bool haveIcon = !overlay::ArrowSpriteFailed() && game::MinimapCameraIcon(icon);
    if (!haveIcon && !overlay::ArrowSpriteFailed()) {
        icon = {234.0f / 256, 25.0f / 256, 253.0f / 256, 48.0f / 256, 19 * 0.8f, 23 * 0.8f};
        haveIcon = true;
    }
    icon.w *= kMarkerScale;
    icon.h *= kMarkerScale;
    float x0, y0;
    if (haveIcon && game::MinimapPoint(S.pos, x0, y0)) {
        float k = 0.03f * vm::Len(S.pos);
        float x1, y1;
        if (game::MinimapPoint(S.pos + S.fwd * k, x1, y1) && std::fabs(x1 - x0) + std::fabs(y1 - y0) > 0.05f &&
            std::fabs(x1 - x0) + std::fabs(y1 - y0) < 80.0f)
            S.arrowAngle = std::atan2(y1 - y0, x1 - x0);
        else if (game::MinimapPoint(S.pos - S.fwd * k, x1, y1) && std::fabs(x1 - x0) + std::fabs(y1 - y0) > 0.05f &&
                 std::fabs(x1 - x0) + std::fabs(y1 - y0) < 80.0f)
            S.arrowAngle = std::atan2(y0 - y1, x0 - x1);
        overlay::SetArrow(true, x0, y0, S.arrowAngle, icon.u0, icon.v0, icon.u1, icon.v1, icon.w, icon.h);
    } else {
        overlay::SetArrow(false, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    }
}

void ClearSkyName() {
    S.skyName = nullptr;
    game::HideNameTooltip();
}

void UpdateSkyName() {
    const char16_t* name = nullptr;
    if (S.mode == Mode::Active && !S.cinematic && !S.orbit && !S.hover && game::GameHasFocus() && !game::MouseOverUI())
        name = game::SkyPlanetUnderMouse(S.viewer);
    DWORD now = Now();
    if (name != S.skyName) {
        S.skyName = name;
        S.skySince = now;
    }
    if (name && now - S.skySince >= kSkyNameDelayMs)
        game::ShowNameTooltip(name);
    else
        game::HideNameTooltip();
}

void UpdateOrbit(float dt) {
    if (S.orbit) {
        if (!Down(S.orbitVk) || !game::GameHasFocus()) {
            S.orbit = false;
        } else {
            POINT p;
            if (GetCursorPos(&p)) {
                float dx = float(p.x - S.anchor.x), dy = float(p.y - S.anchor.y);
                S.orbitMoved += std::fabs(dx) + std::fabs(dy);
                SetCursorPos(S.anchor.x, S.anchor.y);
                float k = kMouseDegreesPerPixel * vm::kPi / 180.0f;
                S.camYaw = Wrap(S.camYaw - dx * k);
                S.camPitch = vm::Clamp(S.camPitch + dy * k, -kLookUpMax, 1.35f);
            }
        }
    } else if (S.mode == Mode::Active && (S.raidDocking || S.body.ahead > S.spec.top * 0.25f)) {
        S.camYaw *= std::exp(-dt / 1.4f);
    }
    if (S.wheel) {
        S.zoom = vm::Clamp(S.zoom * std::pow(0.88f, float(S.wheel) / 120.0f), 0.4f, 2.8f);
        S.wheel = 0;
    }
}

game::CamXf PilotCamera(float dt) {
    V3 up = vm::Norm(S.pos);
    V3 dirFlat = vm::Rotate(S.fwd, up, S.camYaw);
    float p = S.camPitch;
    float dist = S.baseDist * S.zoom;
    V3 target = S.pos + up * S.lookH;
    V3 lookDir = vm::Norm(dirFlat * std::cos(p) - up * std::sin(p));
    V3 want, aim;
    if (p >= 0) {
        want = target - lookDir * dist;
        aim = target;
    } else {
        float t = vm::Clamp(-p / kLookUpMax, 0.0f, 1.0f);
        float orbitP = p * 0.3f;
        V3 orbitDir = vm::Norm(dirFlat * std::cos(orbitP) - up * std::sin(orbitP));
        float d = dist * (1.0f - 0.35f * t);
        want = target - orbitDir * d;
        aim = want + lookDir * d;
    }
    float s = vm::Len(game::ToSurface(want)) + 2.0f;
    if (vm::Len(want) < s)
        want = vm::Norm(want) * s;
    if (!S.camInit) {
        S.camPos = want;
        S.camTarget = aim;
        S.camInit = true;
    } else {
        S.camPos = vm::Lerp(S.camPos, want, vm::Approach(dt, 0.08f));
        S.camTarget = vm::Lerp(S.camTarget, aim, vm::Approach(dt, 0.035f));
        s = vm::Len(game::ToSurface(S.camPos)) + 1.0f;
        if (vm::Len(S.camPos) < s)
            S.camPos = vm::Norm(S.camPos) * s;
    }
    game::CamXf xf;
    xf.pos = S.camPos;
    xf.rot = vm::LookFrame(S.camTarget - S.camPos, vm::Norm(S.camPos));
    return xf;
}

struct Listeners {
    float gameRot[2][9];
    bool haveRot[2] = {};
    bool own = false;
} L;

V3 ListenerWanted(int index) {
    if (index == 0)
        return S.pos;
    return S.haveLast ? S.last.pos : S.pos;
}

void FeedListeners() {
    vm::M3 rot = S.haveLast ? S.last.rot : vm::LookFrame(S.fwd, vm::Norm(S.pos));
    L.own = true;
    game::SetListener(0, ListenerWanted(0), rot);
    game::SetListener(1, ListenerWanted(1), rot);
    L.own = false;
}

void Unlock() {
    S.lock = nullptr;
    S.cinematic = false;
    if (S.veh) {
        game::TintVehicleListFrame(S.veh, 0);
        if (S.firing)
            game::ClearOrders(S.veh);
        if (game::VehicleAlive(S.veh)) {
            game::SuppressAutoCombat(S.veh, false);
            S.veh->mIdlePosition.x = S.pos.x;
            S.veh->mIdlePosition.y = S.pos.y;
            S.veh->mIdlePosition.z = S.pos.z;
            S.veh->mVelocity.x = S.veh->mVelocity.y = S.veh->mVelocity.z = 0;
            game::StopMovement(S.sp);
        }
        S.veh->Release();
    }
    S.veh = nullptr;
    S.sp = nullptr;
    S.firing = false;
    S.fireTarget = nullptr;
    S.orderTarget = nullptr;
    S.orbit = false;
    S.hover = nullptr;
    S.hoverValid = false;
    S.vel = {0, 0, 0};
    S.dock = nullptr;
    if (S.raid)
        S.raid->Release();
    S.raid = nullptr;
    S.raidDocking = false;
    S.triedHut = nullptr;
    S.uiOrderSet = false;
    S.uiOrder = nullptr;
    S.ownAct = false;
    S.animSpeed = 0;
    S.body = motion::Body{};
    ClearContacts();
    game::WantCityRolloverHidden(false);
    overlay::Clear();
    ClearSkyName();
}

void ForceIdle() {
    if (S.mode == Mode::Idle)
        return;
    Unlock();
    RestoreCursor();
    fx::Off();
    S.mode = Mode::Idle;
}

void Enter(cVehicle* v) {
    if (Piloting() && v == S.veh)
        return;
    game::CamXf start;
    bool haveStart = false;
    if (S.mode == Mode::Idle) {
        haveStart = S.viewer && game::ReadViewer(S.viewer, start);
        S.pilotCamera = S.activeCamera;
    } else {
        start = S.last;
        haveStart = S.haveLast;
        Park();
        Unlock();
    }
    S.veh = v;
    v->AddRef();
    S.sp = game::Spatial(v);
    S.loco = v->mLocomotion;
    S.purpose = v->mPurpose;
    V3 rolling = VelocityOf(v);
    game::ClearOrders(v);
    game::StopMovement(S.sp);
    InitAxes();
    InitMotion();
    KeepRolling(rolling);
    InitCamera();
    S.lock = S.sp;
    game::SelectOnly(S.sp);
    S.from = start;
    S.t = 0;
    S.dur = kEnterSeconds;
    S.mode = haveStart ? Mode::Entering : Mode::Active;
    S.shiftWas = Down(VK_SHIFT);
    S.escWas = Down(VK_ESCAPE);
    S.lastShiftTick = 0;
    S.forcedCursor = 0;
    fx::Ensure();
}

void BeginExit(bool flight) {
    if (!Piloting())
        return;
    S.lastShiftTick = 0;
    if (!flight && S.veh && game::VehicleAlive(S.veh)) {
        V3 up = vm::Norm(S.pos);
        game::PlanetCameraFlyTo(S.pos, vm::Rotate(S.fwd, up, S.camYaw), true);
    }
    Park();
    Unlock();
    RestoreCursor();
    if (flight && S.haveLast && S.viewer) {
        S.from = S.last;
        S.t = 0;
        S.dur = kExitSeconds;
        S.mode = Mode::Exiting;
        fx::Ensure();
    } else {
        fx::Off();
        S.mode = Mode::Idle;
    }
}

void RequestEnter(cVehicle* v) {
    if (S.pending)
        S.pending->Release();
    v->AddRef();
    S.pending = v;
}

void IdleShift() {
    bool sh = S.mode == Mode::Idle && game::GameHasFocus() && Down(VK_SHIFT);
    if (sh && !S.shiftWas) {
        DWORD now = Now();
        if (S.lastShiftTick && now - S.lastShiftTick <= kDoubleShiftMs) {
            S.lastShiftTick = 0;
            if (cVehicle* v = game::SelectedPlayerVehicle())
                RequestEnter(v);
        } else {
            S.lastShiftTick = now;
        }
    }
    S.shiftWas = sh;
}

void StartCinematic() {
    if (S.cinematic)
        return;
    S.cinematic = true;
    S.orbit = false;
    S.hover = nullptr;
    S.hoverValid = false;
    if (S.lock)
        HoldMotion();
    if (S.firing) {
        S.firing = false;
        S.fireTarget = nullptr;
    }
    RestoreCursor();
    overlay::Clear();
    ClearSkyName();
    fx::Set(0, 1, 0);
    game::WantCityRolloverHidden(false);
    for (auto& k : S.swallowKey)
        k = false;
    for (auto& b : S.swallowBtn)
        b = false;
}

bool OtherView() {
    return game::CinematicPlaying() || game::CityEditorOpen() ||
           (S.pilotCamera >= 0 && S.activeCamera != S.pilotCamera);
}

bool UpdateCinematic() {
    bool playing = OtherView();
    if (playing) {
        StartCinematic();
    } else if (S.cinematic) {
        S.cinematic = false;
        game::CamXf native;
        if (S.viewer && game::ReadViewer(S.viewer, native)) {
            S.from = native;
            S.t = 0;
            S.dur = kEnterSeconds;
            S.mode = Mode::Entering;
            fx::Ensure();
        }
        S.escWas = Down(VK_ESCAPE);
        S.shiftWas = Down(VK_SHIFT);
        S.lastShiftTick = 0;
    }
    if (S.cinematic && S.lock)
        Drive(0);
    else if (S.cinematic)
        SyncMotion();
    return S.cinematic;
}

bool Validate() {
    return game::InCiv() && game::PlanetReady() && S.veh && game::VehicleAlive(S.veh) &&
           S.veh->cGameData::mPoliticalID == game::PlayerPoliticalID();
}

bool ControlledKey(int vk) {
    if ((vk >= '0' && vk <= '9') || (vk >= VK_NUMPAD0 && vk <= VK_NUMPAD9))
        return true;
    switch (vk) {
    case 'W':
    case 'A':
    case 'S':
    case 'D':
    case VK_SHIFT:
    case VK_LSHIFT:
    case VK_RSHIFT:
    case VK_UP:
    case VK_DOWN:
    case VK_LEFT:
    case VK_RIGHT:
    case VK_SPACE:
        return true;
    }
    return false;
}
}

bool OnKeyDown(int vk) {
    if (S.cinematic)
        return false;
    if (vk == VK_ESCAPE) {
        if (Piloting())
            BeginExit(false);
        return false;
    }
    if (Piloting() && ControlledKey(vk)) {
        if (MovementKey(vk))
            CancelTradeForManualDrive();
        if (vk >= 0 && vk < 256)
            S.swallowKey[vk] = true;
        return true;
    }
    return false;
}

bool OnKeyUp(int vk) {
    if (vk >= 0 && vk < 256 && S.swallowKey[vk]) {
        S.swallowKey[vk] = false;
        return true;
    }
    return false;
}

namespace {
bool SwitchClick(float x, float y) {
    cVehicle* v = game::MouseOverUI() ? nullptr : game::PlayerVehicle(game::PickHovered());
    if (v == S.veh)
        v = nullptr;
    DWORD now = Now();
    if (v && v == S.lastClickVeh && now - S.lastClickTick <= kDoubleClickMs && std::fabs(x - S.lastClickX) < 30 &&
        std::fabs(y - S.lastClickY) < 30) {
        S.lastClickVeh = nullptr;
        RequestEnter(v);
        return true;
    }
    S.lastClickVeh = v;
    S.lastClickTick = now;
    S.lastClickX = x;
    S.lastClickY = y;
    return v != nullptr;
}
}

bool OnMouseDown(int button, float x, float y) {
    int idx = button - 1000;
    if (S.cinematic)
        return false;
    if (Piloting()) {
        if (game::PieMenuOpen() || game::MouseOverUI()) {
            if (idx >= 0 && idx < 8)
                S.swallowBtn[idx] = false;
            return false;
        }
        if (idx >= 0 && idx < 8)
            S.swallowBtn[idx] = true;
        if (button == kMouseMiddle || button == kMouseRight) {
            S.orbit = true;
            S.orbitVk = button == kMouseMiddle ? VK_MBUTTON : VK_RBUTTON;
            S.orbitMoved = 0;
            S.orbitTick = Now();
            GetCursorPos(&S.anchor);
        } else if (S.mode == Mode::Active && button == kMouseLeft) {
            if (!SwitchClick(x, y))
                AttackPress();
        }
        return true;
    }
    if (button != kMouseLeft || !game::InCiv())
        return false;
    cVehicle* v = game::PlayerVehicle(game::PickHovered());
    DWORD now = Now();
    if (v && v == S.lastClickVeh && now - S.lastClickTick <= kDoubleClickMs && std::fabs(x - S.lastClickX) < 12 &&
        std::fabs(y - S.lastClickY) < 12) {
        S.lastClickVeh = nullptr;
        S.swallowBtn[0] = true;
        RequestEnter(v);
        return true;
    }
    S.lastClickVeh = v;
    S.lastClickTick = now;
    S.lastClickX = x;
    S.lastClickY = y;
    return false;
}

bool OnMouseUp(int button) {
    int idx = button - 1000;
    if (idx < 0 || idx >= 8 || !S.swallowBtn[idx])
        return false;
    S.swallowBtn[idx] = false;
    if (button == kMouseLeft) {
        AttackRelease();
    } else if (button == kMouseMiddle || button == kMouseRight) {
        bool click =
            button == kMouseRight && S.orbitVk == VK_RBUTTON && S.orbitMoved <= kClickSlop && Now() - S.orbitTick < 400;
        if ((button == kMouseMiddle) == (S.orbitVk == VK_MBUTTON))
            S.orbit = false;
        if (click && S.mode == Mode::Active && S.veh) {
            game::ClearOrders(S.veh);
            if (S.purpose == kVehicleCultural)
                game::StopFaithWeapon(S.veh);
            S.firing = false;
            S.fireTarget = nullptr;
            S.orderTarget = nullptr;
        }
    }
    return true;
}

bool OnMouseMove(uint32_t& state) {
    if (Piloting() && !S.cinematic) {
        for (int i = 0; i < 3; ++i)
            if (S.swallowBtn[i])
                state &= ~uint32_t(8 << i);
    }
    return false;
}

bool OnMouseWheel(int delta) {
    if (!Piloting() || S.cinematic)
        return false;
    S.wheel += delta;
    return true;
}

void AfterCivUpdate(float realSeconds) {
    float realDt = vm::Clamp(std::isfinite(realSeconds) ? realSeconds : 0.0f, 0.0f, 0.1f);

    if (S.pending) {
        cVehicle* v = S.pending;
        S.pending = nullptr;
        if (game::InCiv() && game::PlayerVehicle(v) == v)
            Enter(v);
        v->Release();
    }
    if (!Piloting()) {
        IdleShift();
        return;
    }
    if (!Validate()) {
        BeginExit(game::InCiv());
        return;
    }
    game::TintVehicleListFrame(S.veh, kDrivenFrameColor);
    if (UpdateCinematic())
        return;

    bool focus = game::GameHasFocus();
    bool esc = focus && Down(VK_ESCAPE);
    if (esc && !S.escWas) {
        S.escWas = esc;
        BeginExit(false);
        return;
    }
    S.escWas = esc;
    bool sh = focus && Down(VK_SHIFT);
    if (sh && !S.shiftWas) {
        DWORD now = Now();
        if (S.lastShiftTick && now - S.lastShiftTick <= kDoubleShiftMs) {
            S.shiftWas = sh;
            BeginExit(true);
            return;
        }
        S.lastShiftTick = now;
    }
    S.shiftWas = sh;

    game::SuppressAutoCombat(S.veh, true);
    float simDt = realDt * float(game::ConvertDeltaMs(100)) / 100.0f;
    UpdateClaim();
    V3 heading = S.fwd;
    if (!RaidDocking())
        Drive(simDt);
    else
        S.camYaw =
            Wrap(S.camYaw - std::atan2(vm::Dot(vm::Cross(heading, S.fwd), vm::Norm(S.pos)), vm::Dot(heading, S.fwd)));
    ProcessContacts();
    UpdateWater(simDt);
    if (S.hover && game::IsCityHall(S.hover))
        S.rolloverTick = Now();
    if (focus && Down(VK_LBUTTON) && game::OverCityRollover())
        S.rolloverClickTick = Now();
    bool keepRollover =
        S.rolloverTick && (Now() - S.rolloverTick < 400 || (game::OverCityRollover() && Now() - S.rolloverTick < 8000));
    game::WantCityRolloverHidden(S.mode == Mode::Active && !keepRollover);
    if (S.mode == Mode::Active && !keepRollover)
        game::HideCityRollover();
    UpdateOrbit(realDt);
    if (S.mode == Mode::Active) {
        UpdateAim();
        UpdateRaid();
        UpdateOverlay();
        UpdateSkyName();
    } else {
        overlay::Clear();
        ClearSkyName();
    }

    game::CamXf xf = PilotCamera(realDt);
    if (S.mode == Mode::Entering) {
        S.t += realDt;
        float u = vm::Clamp(S.t / S.dur, 0, 1);
        float e = vm::EaseInOutCubic(u);
        xf = Blend(S.from, xf, e);
        fx::Set(std::sin(vm::kPi * u), 1.0f, kPilotVignette * e);
        if (u >= 1) {
            S.mode = Mode::Active;
            fx::DropCapture();
            fx::Set(0, 1, kPilotVignette);
        }
    } else {
        fx::Set(0, 1, kPilotVignette);
    }
    if (S.viewer) {
        game::WriteViewer(S.viewer, xf);
        S.last = xf;
        S.haveLast = true;
    }
    game::SetShadowFocus(S.pos, xf.pos);
    FeedListeners();
}

bool FreezeNativeCamera(int activeCamera) {
    S.activeCamera = activeCamera;
    if (!Piloting())
        return false;
    if (OtherView())
        StartCinematic();
    return !S.cinematic;
}

void CameraFrame(App::cViewer* viewer, int deltaMs, bool nativeRan) {
    if (viewer) {
        S.viewer = viewer;
        overlay::SetViewer(viewer);
    }
    if (Piloting()) {
        if (!S.cinematic)
            FeedListeners();
        return;
    }
    if (!nativeRan || S.mode != Mode::Exiting || !S.viewer)
        return;
    game::CamXf native;
    if (!game::ReadViewer(S.viewer, native)) {
        ForceIdle();
        return;
    }
    float dt = vm::Clamp(float(deltaMs) / 1000.0f, 0.0f, 0.1f);
    S.t += dt;
    float u = vm::Clamp(S.t / S.dur, 0, 1);
    float e = vm::EaseInOutCubic(u);
    game::CamXf out = Blend(S.from, native, e);
    game::WriteViewer(S.viewer, out);
    S.last = out;
    fx::Set(std::sin(vm::kPi * u), -1.0f, kPilotVignette * (1 - e));
    if (u >= 1) {
        S.mode = Mode::Idle;
        fx::Off();
    }
}

void OnAppUpdate() {
    game::UpdateCollisionSparks();
    if (S.mode == Mode::Idle) {
        if (S.pending && !game::InCiv()) {
            S.pending->Release();
            S.pending = nullptr;
        }
        return;
    }
    if (!game::InCiv())
        ForceIdle();
}

void OnCivMessage(uint32_t id, void* msg) {
    if (id == game::kMsgPosseDoubleClick) {
        cVehicle* v = game::PlayerVehicle(game::MessageObject(msg));
        if (v)
            RequestEnter(v);
    } else if (id == game::kMsgActOnObject) {
        int key = game::MessageKey(msg);
        if (!Piloting())
            S.actKey = key;
    }
}

bool BlockVehicleWrite(const void* spatial) {
    return S.lock && spatial == S.lock;
}

bool LimitOtherVehicleMove(const void* spatial, const float* position, float allowed[3]) {
    if (!Piloting() || !S.lock || !S.veh || S.cinematic || spatial == S.sp || !position)
        return false;
    V3 limit;
    cVehicle* other =
        game::ForeignVehicleStepBlocked(S.veh, spatial, {position[0], position[1], position[2]}, S.transposed, limit);
    if (!other)
        return false;
    NoteContact(other, false);
    allowed[0] = limit.x;
    allowed[1] = limit.y;
    allowed[2] = limit.z;
    return true;
}

bool MoveAnimationSpeed(const void* state, const void* model, float standard, float& out) {
    if (!S.lock || !S.sp || !S.veh)
        return false;
    bool owner = game::MoveAnimationOwner(state) == S.sp, own = model == S.sp->mpModel.get();
    if (!owner && !own)
        return false;
    out = S.animSpeed;
    if (game::ContinuousMoveAnimation(S.veh) && standard > 0) {
        float k = S.loco == kVehicleAir ? 0.4f : (S.loco == kVehicleWater ? 0.1f : 0.3f);
        out = standard * (k + (1 - k) * vm::Clamp(out / standard, 0, 1));
    }
    return true;
}

bool VelocityFor(const void* locomotive, float out[3]) {
    if (!S.lock || locomotive != S.lock)
        return false;
    out[0] = S.vel.x;
    out[1] = S.vel.y;
    out[2] = S.vel.z;
    return true;
}

uint32_t FilterCursor(uint32_t id) {
    S.nativeCursor = id;
    S.nativeCursorTick = Now();
    if (S.mode != Mode::Active || S.cinematic)
        return id;
    if (id == kCursorGoodieHut)
        return kCursorDefault;
    uint32_t want = WantedCursor();
    if (!want)
        return id;
    S.forcedCursor = want;
    return want;
}

bool RefuseCombatTarget(const void* combatant, const void* target) {
    if (!target || !Piloting() || !S.veh)
        return false;
    if (combatant != static_cast<const void*>(static_cast<cCombatant*>(S.veh)))
        return false;
    if (game::CurrentOrderTarget(S.veh))
        return false;
    return true;
}

bool RefuseOrder(const void* vehicle, const void* target, int kind, uint32_t va) {
    if (!Piloting() || !S.veh || vehicle != S.veh)
        return false;
    if (S.purpose == kVehicleEconomic && kind == game::kOrderBribeNode) {
        auto* node = static_cast<cGameData*>(const_cast<void*>(target));
        if (!S.sp || !game::EconomicTarget(S.veh, node) || EconomicSpiceRange(node, game::Position(S.sp)) != 1) {
            game::PlayRefusal();
            return true;
        }
    }
    if (S.ownAct)
        return false;
    if (S.purpose == kVehicleEconomic && S.uiOrderSet && target && target == S.uiOrder && kind == game::kOrderTrade &&
        game::IsTradeContinuationCaller(va) && game::CurrentOrderTarget(S.veh) == target &&
        game::CurrentOrderKind(S.veh) == game::kOrderProposeTrade)
        return false;
    if ((va >= 0xcf2000 && va < 0xcf8000) || (S.rolloverClickTick && Now() - S.rolloverClickTick < 600)) {
        S.uiOrderSet = true;
        S.uiOrder = target;
        return false;
    }
    return true;
}

bool ListenerOverride(int index, const float* gamePos, const float* gameRot, float pos[3], float rot[9],
                      bool& replaceRot) {
    replaceRot = false;
    if (index < 0 || index > 1 || !gamePos)
        return false;
    if (!L.own && gameRot) {
        std::memcpy(L.gameRot[index], gameRot, sizeof(L.gameRot[index]));
        L.haveRot[index] = true;
    }
    if (!Piloting() || !S.veh || S.cinematic)
        return false;
    V3 p = ListenerWanted(index);
    if (!vm::Finite(p))
        return false;
    pos[0] = p.x;
    pos[1] = p.y;
    pos[2] = p.z;
    if (L.haveRot[1]) {
        std::memcpy(rot, L.gameRot[1], sizeof(L.gameRot[1]));
        replaceRot = true;
    }
    return true;
}
}

