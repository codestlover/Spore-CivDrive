
#pragma once
#include "math/VMath.hpp"

namespace motion {
using vm::V3;

enum class Style { Ground, Hover, Ship, Plane, Flat, Copter };

struct Spec {
    Style style = Style::Ground;
    float top = 12;
    float pedal = 0.1f, accel = 1.5f, fade = 0.6f, coast = 1.0f, brake = 2.4f, reverse = 0.5f;
    float yaw = 2.2f, pivot = 0.6f, fast = 0.7f, yawTime = 0.09f, slip = 0.06f;
    float heave = 13, heaveDamp = 0.8f, tilt = 12, tiltDamp = 0.85f, follow = 1;
    float body = 9, bodyDamp = 0.5f, squat = 0.05f, squatMax = 0.08f, bank = -0.05f, bankMax = 0.08f;
};

struct Keys {
    float throttle = 0, steer = 0;
};

struct Surroundings {
    float limit = 1, grade = 0, grip = 1;
};

struct Body {
    float ahead = 0, side = 0, pedal = 0, yawRate = 0, accel = 0, grade = 0, grip = 1, touch = 0;
    float r = 0, rest = 0, climb = 0;
    V3 up{0, 0, 1}, upRate, wall;
    float pitch = 0, pitchRate = 0, roll = 0, rollRate = 0;
    float glance = 0;
    int wedged = 0;
};

constexpr float kStep = 1.0f / 120.0f, kGravity = 60.0f;
constexpr float kSlopePull = 0.85f, kSlopeSlow = 0.55f, kSteepest = 4.0f, kMaxTilt = 0.96f;
constexpr float kSag = 0.25f, kFriction = 0.1f, kTouchTime = 0.2f, kScrub = 4.0f;
constexpr float kRiseMax = 0.5f, kGlanceMax = 1.25f, kGlanceRate = 1.3f;
constexpr int kWedged = 8;
constexpr float kClimbMax = 0.7f, kSinkMax = 0.45f, kClimbTime = 0.22f, kLevelTime = 0.45f, kClimbPitch = 0.7f,
                kClimbPitchMax = 0.45f;

inline bool Flies(Style style) {
    return style == Style::Plane || style == Style::Flat || style == Style::Copter;
}

inline Spec SpecFor(Style style, float top, float bound) {
    Spec s;
    s.style = style;
    s.top = top;
    if (style == Style::Hover) {
        s.pedal = 0.2f;
        s.coast = 0.7f;
        s.brake = 2.0f;
        s.yawTime = 0.14f;
        s.slip = 0.2f;
        s.heave = 7;
        s.tilt = 6;
        s.follow = 0.4f;
        s.body = 6;
        s.bodyDamp = 0.7f;
        s.squat = -0.06f;
        s.bank = 0.1f;
        s.bankMax = 0.12f;
    } else if (style == Style::Ship) {
        s.pedal = 0.25f;
        s.accel = 1.15f;
        s.fade = 0.55f;
        s.coast = 0.55f;
        s.brake = 1.5f;
        s.yaw = 1.55f;
        s.pivot = 0.4f;
        s.fast = 0.8f;
        s.yawTime = 0.2f;
        s.slip = 0.25f;
        s.heave = 6;
        s.tilt = 5;
        s.follow = 0;
        s.body = 4.5f;
        s.squat = 0.07f;
        s.bank = -0.06f;
    } else if (Flies(style)) {
        s.pedal = 0.2f;
        s.accel = 1.1f;
        s.fade = 0.5f;
        s.coast = 0.7f;
        s.brake = 1.8f;
        s.yaw = 1.6f;
        s.pivot = style == Style::Copter ? 1.0f : 0.7f;
        s.fast = 0.8f;
        s.yawTime = 0.18f;
        s.slip = 0.28f;
        s.follow = 0;
        s.body = 4.5f;
        s.bodyDamp = 0.9f;
        s.squat = style == Style::Copter ? -0.3f : -0.04f;
        s.squatMax = style == Style::Copter ? 0.35f : 0.06f;
        s.bank = style == Style::Plane ? 1.0f : (style == Style::Copter ? 0.6f : 0.0f);
        s.bankMax = style == Style::Plane ? 0.75f : 0.45f;
    }
    float heft = std::sqrt(vm::Clamp(bound / 4.0f, 0.75f, 1.8f));
    s.accel /= heft;
    s.yawTime *= heft;
    s.body /= heft;
    return s;
}

inline int Steps(float dt) {
    return int(vm::Clamp(std::ceil(dt / kStep - 0.01f), 1, 64));
}

inline void Spring(float& x, float& rate, float target, float frequency, float damping, float dt) {
    rate += ((target - x) * frequency * frequency - rate * 2.0f * damping * frequency) * dt;
    x += rate * dt;
}

inline float SlopeShare(float grade) {
    return grade / std::sqrt(1.0f + grade * grade);
}

inline float SlopeLimit(float grade) {
    return 1.0f - kSlopeSlow * SlopeShare(std::fmax(grade, 0.0f));
}

inline float SlopeReach(float grade) {
    float reach = 1.0f / std::sqrt(1.0f + grade * grade);
    return grade > 0 ? reach : std::fmax(reach, 0.75f);
}

inline float TurnRate(const Spec& s, float speed) {
    float x = vm::Clamp(std::fabs(speed) / s.top, 0, 1);
    float rate = s.pivot + (1.0f - s.pivot) * vm::Smooth(x / 0.35f);
    return s.yaw * rate * (1.0f + (s.fast - 1.0f) * vm::Smooth((x - 0.35f) / 0.65f));
}

inline void Press(Body& b, const Spec& s, const Keys& keys, float dt) {
    if (keys.throttle == 0 || keys.throttle * b.pedal < 0)
        b.pedal = 0;
    b.pedal += vm::Clamp(keys.throttle - b.pedal, -dt / s.pedal, dt / s.pedal);
}

inline void Accelerate(Body& b, const Spec& s, const Surroundings& around, float dt) {
    float push = std::fabs(b.pedal), limit = s.top * around.limit;
    bool back = push > 0 ? b.pedal < 0 : b.ahead < 0;
    float way = back ? -1.0f : 1.0f, speed = b.ahead * way;
    float most = back ? limit * s.reverse : std::sqrt(std::fmax(limit * limit - b.side * b.side, 0.0f));
    float rise = s.top * kSlopePull * SlopeShare(around.grade) * around.grip;
    float x = most > 1e-3f ? vm::Clamp(speed / most, 0, 1) : 1.0f;
    if (push > 0 && speed < 0) {
        float brake = std::fmax(s.brake * push, s.coast * 1.4f) * std::fmax(around.grip, 0.1f);
        speed = std::fmin(s.top * s.accel * push * around.grip * dt, speed + s.top * brake * dt);
    } else if (push > 0 && speed <= most) {
        float force = s.top * s.accel * push * (1.0f - s.fade * x * x) * around.grip;
        speed = std::fmin(most, speed + std::fmax(force - rise, force * 0.35f) * dt);
    } else {
        float drag = s.top * s.coast * (0.6f + 0.8f * x) * std::fmax(around.grip, 0.1f);
        float over = std::fmax(speed - most, 0.0f), least = push > 0 ? most : 0.0f;
        speed = std::fmax(least, speed - (std::fmax(drag + rise, drag * 0.35f) + over * 4.0f) * dt);
    }
    b.ahead = speed * way;
}

inline float Glance(const Body& b, const V3& fwd, const V3& up) {
    float into = std::asin(vm::Clamp(-vm::Dot(b.wall, fwd), -1, 1));
    if (into <= 0 || into > kGlanceMax)
        return 0;
    float turn = std::fmin(into * 3.0f, kGlanceRate) * b.touch;
    return vm::Dot(vm::Cross(fwd, b.wall), up) > 0 ? turn : -turn;
}

inline float Turn(Body& b, const Spec& s, const Keys& keys, const Surroundings& around, const V3& up, const V3& fwd,
                  float dt) {
    bool back = b.ahead < -0.02f * s.top || (keys.throttle < 0 && b.ahead <= 0.02f * s.top);
    float want = -keys.steer * TurnRate(s, b.ahead) * (back ? -1.0f : 1.0f);
    if (keys.steer == 0 && keys.throttle != 0) {
        want = Glance(b, fwd * keys.throttle, up);
        b.wedged += want * b.glance < 0;
        b.glance = want != 0 ? want : b.glance;
        want = b.wedged < kWedged ? want : 0.0f;
    } else {
        b.wedged = 0;
    }
    b.yawRate += (want - b.yawRate) * vm::Approach(dt, s.yawTime / std::fmax(around.grip, 0.4f));
    float angle = b.yawRate * dt, c = std::cos(angle), n = std::sin(angle);
    float ahead = b.ahead * c - b.side * n, side = b.side * c + b.ahead * n;
    b.ahead = ahead;
    b.side = side * std::exp(-dt * around.grip / (s.slip * (1.0f + kScrub * b.touch)));
    return angle;
}

inline V3 Travel(Body& b, const Spec& s, const Keys& keys, const Surroundings& around, const V3& up, V3& fwd,
                 float dt) {
    V3 path;
    if (!(dt > 0))
        return path;
    int n = Steps(dt);
    float h = dt / float(n);
    for (int i = 0; i < n; ++i) {
        Press(b, s, keys, h);
        Accelerate(b, s, around, h);
        fwd = vm::Norm(vm::Rotate(fwd, up, Turn(b, s, keys, around, up, fwd, h)), fwd);
        path += (fwd * b.ahead + vm::Cross(fwd, up) * b.side) * h;
    }
    b.touch *= std::exp(-dt / kTouchTime);
    if (b.touch < 0.05f || std::fabs(b.ahead) > 0.25f * s.top)
        b.wedged = 0;
    if (keys.throttle == 0 && std::fabs(b.ahead) + std::fabs(b.side) < 0.004f * s.top)
        b.ahead = b.side = 0;
    if (keys.steer == 0 && std::fabs(b.yawRate) < 0.004f)
        b.yawRate = 0;
    return path;
}

inline V3 Deflect(const V3& v, const V3& normal) {
    float into = -vm::Dot(v, normal);
    if (into <= 0)
        return v;
    V3 along = v + normal * into;
    float speed = vm::Len(along);
    return speed > 1e-6f ? along * std::fmax(0.0f, 1.0f - kFriction * into / speed) : V3{};
}

inline void Impact(Body& b, const Spec& s, const V3& lost, const V3& fwd, const V3& right, float dt) {
    float hit = vm::Len(lost), push = s.top * s.accel * dt;
    if (hit <= push)
        return;
    float k = s.body * 1.6f / s.top * (hit - push) / hit;
    b.pitchRate -= vm::Clamp(vm::Dot(lost, fwd), -s.top, s.top) * k * std::fmin(std::fabs(s.squat), 0.08f);
    b.rollRate += vm::Clamp(vm::Dot(lost, right), -s.top, s.top) * k * std::fmin(std::fabs(s.bank), 0.08f);
}

inline V3 LimitTilt(const V3& n, const V3& up) {
    if (vm::Dot(n, up) >= std::cos(kMaxTilt))
        return n;
    V3 flat = vm::Norm(vm::Flatten(n, up), V3{});
    return vm::Norm(up * std::cos(kMaxTilt) + flat * std::sin(kMaxTilt), up);
}

inline void Lean(Body& b, const Spec& s, float pitch, float dt) {
    float lateral = b.ahead * b.yawRate;
    float roll = Flies(s.style) ? std::atan(lateral / kGravity) : lateral / s.top;
    pitch += vm::Clamp(b.accel / s.top * s.squat, -s.squatMax, s.squatMax);
    roll = vm::Clamp(-roll * s.bank, -s.bankMax, s.bankMax);
    Spring(b.pitch, b.pitchRate, pitch * b.grip, s.body, s.bodyDamp, dt);
    Spring(b.roll, b.rollRate, roll * b.grip, s.body, s.bodyDamp, dt);
}

inline void Settle(Body& b, const Spec& s, float rest, float flow, float least, const V3& normal, const V3& up,
                   float dt) {
    int n = Steps(dt);
    float h = dt / float(n), from = b.rest, most = kRiseMax * s.top;
    flow = std::fmin(flow, most);
    V3 lie = vm::Norm(vm::Lerp(up, LimitTilt(normal, up), s.follow), up);
    for (int i = 0; i < n; ++i) {
        float target = from + (rest - from) * float(i + 1) / float(n);
        float push = (target - b.r) * s.heave * s.heave + (flow - b.climb) * 2.0f * s.heaveDamp * s.heave;
        b.climb = std::fmin(b.climb + std::fmax(push, -kGravity) * h, most);
        b.r += b.climb * h;
        b.grip = 1.0f - vm::Smooth((b.r - std::fmax(target, least) - 0.2f) / 0.8f);
        V3 aim = vm::Lerp(b.up, lie, b.grip);
        b.upRate += ((aim - b.up) * (s.tilt * s.tilt) - b.upRate * (2.0f * s.tiltDamp * s.tilt)) * h;
        b.up = vm::Norm(b.up + b.upRate * h, up);
        Lean(b, s, 0, h);
    }
    if (b.r < least) {
        b.r = least;
        b.climb = std::fmax(b.climb, flow);
    }
    b.rest = rest;
}

struct Skyline {
    float here = 0, there[3] = {}, when[3] = {};
};

inline float ClimbNeeded(const Skyline& sky, float r, float passed) {
    float need = (sky.here - r) / kLevelTime;
    for (int i = 0; i < 3; ++i)
        if (sky.there[i] > sky.here)
            need = std::fmax(need, (sky.there[i] - r) / std::fmax(sky.when[i] - passed, 0.2f));
    return need;
}

inline void Cruise(Body& b, const Spec& s, const Skyline& sky, float least, float dt) {
    int n = Steps(dt);
    float h = dt / float(n);
    b.grip = 1;
    for (int i = 0; i < n; ++i) {
        float want = vm::Clamp(ClimbNeeded(sky, b.r, h * float(i)), -kSinkMax * s.top, kClimbMax * s.top);
        b.climb += (want - b.climb) * vm::Approach(h, kClimbTime);
        b.r += b.climb * h;
        float pitch = std::atan2(b.climb, std::fmax(std::fabs(b.ahead), 0.6f * s.top)) * kClimbPitch;
        Lean(b, s, vm::Clamp(pitch, -kClimbPitchMax, kClimbPitchMax), h);
    }
    if (b.r < least) {
        b.r = least;
        b.climb = std::fmax(b.climb, 0.0f);
    }
    b.rest = b.r;
}
}

