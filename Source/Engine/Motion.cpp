#include "Motion.h"

#include <algorithm>
#include <cmath>

namespace wv
{
namespace
{
constexpr float kPi = 3.14159265358979323846f;

float clamp01 (float v) { return juce::jlimit (0.0f, 1.0f, v); }

float smoothstep (float t) { return t * t * (3.0f - 2.0f * t); }

float hash (int x, int y)
{
    juce::uint32 h = (juce::uint32) (x * 374761393 + y * 668265263);
    h = (h ^ (h >> 13)) * 1274126177u;
    h ^= h >> 16;
    return (float) (h & 0x00ffffffu) / 16777215.0f;
}

float wrap01 (float v)
{
    v -= std::floor (v);
    return v;
}

float lerp (float a, float b, float t) { return a + (b - a) * t; }
} // namespace

float MotionEngine::noise2 (float x, float y) const
{
    const int xi = (int) std::floor (x);
    const int yi = (int) std::floor (y);
    const float tx = smoothstep (x - (float) xi);
    const float ty = smoothstep (y - (float) yi);
    const float a = hash (xi, yi);
    const float b = hash (xi + 1, yi);
    const float c = hash (xi, yi + 1);
    const float d = hash (xi + 1, yi + 1);
    return lerp (lerp (a, b, tx), lerp (c, d, tx), ty);
}

void MotionEngine::prepare (juce::uint32 seed, int newMode)
{
    seedValue = seed == 0 ? 1u : seed;
    mode = juce::jlimit (0, kNumMotionModes - 1, newMode);
    reset();
}

void MotionEngine::reset()
{
    rng.reseed (seedValue);
    simTime = 0.0f;
    stepAccum = 0.0f;
    frame = 0;
    flashBody = -1;
    bodyCount = 0;
    nodeCount = 0;
    linkCount = 0;
    rulesInit = false;
    ruleClock = 0.0f;
    growClock = 0.0f;
    growthNode = 0;
    initialised = false;
    grid.fill (0.0f);
    gridB.fill (0.0f);
    gridC.fill (0.0f);
    velX.fill (0.0f);
    velY.fill (0.0f);
    terrain.fill (0.0f);
    nodeTmp.fill (0.0f);
    pendingTriggerCount = 0;
    triggerGlow.fill (0.0f);
    bodyPrevX.fill (0.0f);
    bodyPrevY.fill (0.0f);
    for (auto& n : nodes) n = {};
    for (auto& l : links) l = { 0, 0 };
    snap = {};
    snap.mode = mode;
}

void MotionEngine::setMode (int newMode)
{
    mode = juce::jlimit (0, kNumMotionModes - 1, newMode);
    reset();
    snap.mode = mode;
}

void MotionEngine::initBodies (const SystemParams& params)
{
    bodyCount = juce::jlimit (1, kMaxBodies, params.bodies);
    for (int i = 0; i < bodyCount; ++i)
    {
        auto& b = bodies[(size_t) i];
        b.x = rng.range (0.08f, 0.92f);
        b.y = rng.range (0.08f, 0.92f);
        b.vx = rng.range (-0.3f, 0.3f);
        b.vy = rng.range (-0.3f, 0.3f);
        b.value = rng.next();
        b.phase = rng.range (0.0f, kPi * 2.0f);
        b.polarity = rng.chance (0.5f) ? 1 : -1;
        b.active = true;
        b.ringPrev = -1.0f;
    }

    if (mode >= (int) MotionMode::Rules && mode <= (int) MotionMode::Video)
    {
        grid.fill (0.0f);
        gridB.fill (0.0f);
        gridC.fill (0.0f);
    }
    if (mode == (int) MotionMode::Rules)
    {
        const float density = params.motion[4];
        for (auto& c : grid) c = rng.chance (0.06f + density * 0.35f) ? 1.0f : 0.0f;
        rulesInit = true;
    }
    if (mode == (int) MotionMode::Fluid || mode == (int) MotionMode::Video
        || mode == (int) MotionMode::Erosion)
    {
        for (int y = 0; y < kGrid; ++y)
            for (int x = 0; x < kGrid; ++x)
            {
                const float nx = (float) x / (float) (kGrid - 1);
                const float ny = (float) y / (float) (kGrid - 1);
                grid[(size_t) (y * kGrid + x)] = 0.5f + 0.5f *
                    std::sin (nx * 9.0f + std::sin (ny * 5.0f)) * 0.4f;
            }
    }
    if (mode == (int) MotionMode::Erosion)
        for (auto& t : terrain) t = rng.next() * 0.6f;

    if (mode >= (int) MotionMode::Neural && mode <= (int) MotionMode::Markov)
    {
        nodeCount = juce::jlimit (4, kMaxNodes, 10 + params.listeners * 2);
        for (int i = 0; i < nodeCount; ++i)
        {
            auto& n = nodes[(size_t) i];
            const float a = (float) i / (float) nodeCount * kPi * 2.0f;
            n.x = 0.5f + std::cos (a) * 0.34f + rng.range (-0.05f, 0.05f);
            n.y = 0.5f + std::sin (a) * 0.34f + rng.range (-0.05f, 0.05f);
            n.value = rng.next();
            n.phase = (float) i / (float) nodeCount;
        }
        if (mode == (int) MotionMode::Neural)
            makeLinks (nodeCount * 2, 3, 0.6f);
        else
            makeLinks (nodeCount, 1, 1.0f);
    }
    if (mode == (int) MotionMode::Branch || mode == (int) MotionMode::Mycelium)
    {
        nodeCount = 1;
        nodes[0] = { 0.5f, 0.92f, 0.8f, 0.0f, (float) (-juce::MathConstants<float>::halfPi), -1 };
        linkCount = 0;
        growthNode = 0;
        if (mode == (int) MotionMode::Branch)
            for (int i = 0; i < 12; ++i) branchStep (params);
    }
    if (mode == (int) MotionMode::Crystal)
    {
        grid.fill (0.0f);
        gridC.fill (0.0f);
        for (int i = 0; i < 6; ++i)
            gridC[(size_t) ((kGrid / 2 + rng.rangeInt (-3, 3)) * kGrid + (kGrid / 2 + rng.rangeInt (-3, 3)))] = 1.0f;
    }
    if (mode == (int) MotionMode::Forest)
    {
        for (int i = 0; i < 6 + (int) (params.motion[2] * 8.0f); ++i)
            grid[(size_t) (rng.rangeInt (2, kGrid - 3) * kGrid + rng.rangeInt (2, kGrid - 3))] = 1.0f;
    }
    if (mode == (int) MotionMode::Ripple)
    {
        grid.fill (0.0f);
        gridB.fill (0.0f);
    }
}

void MotionEngine::makeLinks (int count, int span, float probability)
{
    linkCount = 0;
    if (nodeCount < 2) return;
    for (int i = 0; i < count && linkCount < (int) links.size(); ++i)
    {
        const int a = rng.rangeInt (0, nodeCount - 1);
        int b = a;
        for (int tries = 0; tries < 8 && b == a; ++tries)
            b = (a + rng.rangeInt (-span, span) + nodeCount) % nodeCount;
        if (b == a || ! rng.chance (probability)) continue;
        links[(size_t) linkCount++] = { a, b };
    }
}

void MotionEngine::advance (const SystemParams& params, float dt)
{
    dt = juce::jlimit (0.0f, 0.1f, dt);
    if (dt <= 0.0f) return;
    simTime += dt;

    const int target = juce::jlimit (1, kMaxBodies, params.bodies);
    if (! initialised || (bodyCount != target && mode <= (int) MotionMode::Field))
    {
        initBodies (params);
        initialised = true;
    }
    if (mode <= (int) MotionMode::Field)
    {
        if (bodyCount != target)
        {
            bodyCount = target;
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                b.x = rng.range (0.08f, 0.92f); b.y = rng.range (0.08f, 0.92f);
                b.vx = b.vy = 0.0f; b.phase = rng.range (0.0f, kPi * 2.0f);
            }
        }
        updateVector (params, dt);
        /* motion trails live in the grid for the vector view */
        for (auto& c : grid) c *= 0.965f;
        for (int i = 0; i < bodyCount; ++i)
        {
            const auto& b = bodies[(size_t) i];
            const int gx = juce::jlimit (0, kGrid - 1, (int) (b.x * (float) (kGrid - 1)));
            const int gy = juce::jlimit (0, kGrid - 1, (int) (b.y * (float) (kGrid - 1)));
            grid[(size_t) (gy * kGrid + gx)] = juce::jmin (1.0f, grid[(size_t) (gy * kGrid + gx)] + 0.5f);
        }
    }
    else if (mode >= (int) MotionMode::Rules && mode <= (int) MotionMode::Video)
    {
        updateCell (params, dt);
    }
    else if (mode >= (int) MotionMode::Neural && mode <= (int) MotionMode::Markov)
    {
        updateNetwork (params, dt);
    }
    else
    {
        updateNature (params, dt);
    }

    updateListeners (params);
    updateTrigger (params);
    publish (params);
    ++frame;
}

int MotionEngine::takeTriggers (MotionTrigger* out, int maxCount) noexcept
{
    const int n = juce::jmin (pendingTriggerCount, juce::jmax (0, maxCount));
    for (int i = 0; i < n; ++i) out[i] = pendingTriggers[(size_t) i];
    pendingTriggerCount = 0;
    return n;
}

void MotionEngine::updateTrigger (const SystemParams& params)
{
    const float cx = params.field.observerX;
    const float cy = params.field.observerY;
    const float radius = juce::jlimit (0.04f, 0.49f, 0.05f + params.trigger.ring * 0.44f);

    for (int i = 0; i < juce::jmin (bodyCount, kMaxBodies); ++i)
    {
        triggerGlow[(size_t) i] *= 0.92f;
        auto& b = bodies[(size_t) i];
        const float d = std::sqrt ((b.x - cx) * (b.x - cx) + (b.y - cy) * (b.y - cy));
        if (! b.active)
        {
            b.ringPrev = d;
            continue;
        }

        if (params.trigger.enabled && b.ringPrev >= 0.0f)
        {
            const float band = juce::jlimit (0.002f, 0.12f, params.trigger.width * 0.25f);
            const float outer = radius + band;
            const float inner = juce::jmax (0.01f, radius - band);
            const bool outward = b.ringPrev < outer && d >= outer;
            const bool inward  = b.ringPrev > inner && d <= inner;
            const bool hit = params.trigger.direction == 0 ? outward
                           : params.trigger.direction == 1 ? inward
                                                           : (outward || inward);
            if (hit && rng.chance (juce::jlimit (0.0f, 1.0f, params.trigger.probability)))
            {
                if (pendingTriggerCount < (int) pendingTriggers.size())
                    pendingTriggers[(size_t) pendingTriggerCount++] = { i, clamp01 (b.value), inward };
                triggerGlow[(size_t) i] = 1.0f;
                flashBody = i;
            }
        }

        b.ringPrev = d;
    }

    for (int i = bodyCount; i < kMaxBodies; ++i) triggerGlow[(size_t) i] *= 0.92f;
}

void MotionEngine::updateVector (const SystemParams& params, float dt)
{
    const float st = juce::jlimit (0.0f, 3.0f, dt * 60.0f);
    const float speed = 0.2f + params.motion[0] * 1.6f;

    switch ((MotionMode) mode)
    {
        case MotionMode::Gravity:
        {
            const float pull = params.motion[2];
            const float damp = 1.0f - params.motion[3] * 0.06f;
            const float orbit = params.motion[4];
            const float mass = 0.35f + params.motion[1] * 0.9f;
            const float cx = 0.5f + std::sin (simTime * 0.31f) * 0.18f;
            const float cy = 0.5f + std::cos (simTime * 0.23f) * 0.16f;
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                const float dx = cx - b.x, dy = cy - b.y;
                const float d2 = juce::jmax (0.004f, dx * dx + dy * dy);
                const float f = (0.55f + pull) * 0.012f / d2;
                const float d = std::sqrt (d2) + 1.0e-5f;
                b.vx += (dx / d) * f * st / mass + (-dy / d) * orbit * 0.012f * st;
                b.vy += (dy / d) * f * st / mass + (dx / d) * orbit * 0.012f * st;
                b.vx *= damp; b.vy *= damp;
                b.x += b.vx * speed * st * 0.16f;
                b.y += b.vy * speed * st * 0.16f;
                if (b.x < 0.02f || b.x > 0.98f) { b.vx *= -0.8f; b.x = juce::jlimit (0.02f, 0.98f, b.x); }
                if (b.y < 0.02f || b.y > 0.98f) { b.vy *= -0.8f; b.y = juce::jlimit (0.02f, 0.98f, b.y); }
                b.phase += dt * (0.4f + b.aux);
                b.value = clamp01 (0.5f + 0.5f * std::sin (std::atan2 (dy, dx) * 1.5f + b.phase));
            }
            break;
        }
        case MotionMode::Chaos:
        {
            const float chaos = params.motion[1];
            const float spread = 0.22f + params.motion[2] * 0.35f;
            const float drift = params.motion[5];
            const float a = 1.2f + chaos * 1.3f;
            const float bb = 1.5f + chaos * 1.1f;
            const float c = 1.7f + std::sin (simTime * (0.05f + drift * 0.2f)) * 0.7f;
            const float d = 1.3f + chaos * 0.9f;
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                const float px = b.x * 6.0f - 3.0f + b.phase * 0.02f;
                const float py = b.y * 6.0f - 3.0f;
                const float nx = std::sin (a * py) + c * std::cos (a * px);
                const float ny = std::sin (bb * px) + d * std::cos (bb * py);
                b.x = clamp01 (0.5f + std::tanh (nx * 0.42f) * spread);
                b.y = clamp01 (0.5f + std::tanh (ny * 0.42f) * spread);
                b.value = clamp01 (0.5f + 0.5f * std::sin (nx * ny * 0.6f + simTime * 0.7f + b.phase));
            }
            break;
        }
        case MotionMode::Flock:
        {
            const float vision = 0.08f + params.motion[4] * 0.28f;
            const float coh = params.motion[1], sep = params.motion[2], ali = params.motion[3];
            const float jitter = params.motion[5];
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                float cx = 0.0f, cy = 0.0f, avx = 0.0f, avy = 0.0f, sx = 0.0f, sy = 0.0f;
                int n = 0;
                for (int j = 0; j < bodyCount; ++j)
                {
                    if (j == i) continue;
                    const auto& o = bodies[(size_t) j];
                    const float dx = o.x - b.x, dy = o.y - b.y;
                    const float dist = std::sqrt (dx * dx + dy * dy);
                    if (dist < vision)
                    {
                        cx += o.x; cy += o.y; avx += o.vx; avy += o.vy;
                        if (dist > 1.0e-4f && dist < vision * 0.45f)
                        {
                            sx -= dx / dist / dist * 0.0012f;
                            sy -= dy / dist / dist * 0.0012f;
                        }
                        ++n;
                    }
                }
                if (n > 0)
                {
                    cx /= (float) n; cy /= (float) n; avx /= (float) n; avy /= (float) n;
                    b.vx += ((cx - b.x) * coh * 0.02f + (avx - b.vx) * ali * 0.03f + sx * sep * 60.0f) * st;
                    b.vy += ((cy - b.y) * coh * 0.02f + (avy - b.vy) * ali * 0.03f + sy * sep * 60.0f) * st;
                }
                b.vx += (rng.next() - 0.5f) * jitter * 0.05f;
                b.vy += (rng.next() - 0.5f) * jitter * 0.05f;
                b.vx *= 0.97f; b.vy *= 0.97f;
                b.x += b.vx * speed * st * 0.12f;
                b.y += b.vy * speed * st * 0.12f;
                if (b.x < 0.03f || b.x > 0.97f) b.vx *= -1.0f;
                if (b.y < 0.03f || b.y > 0.97f) b.vy *= -1.0f;
                b.x = juce::jlimit (0.03f, 0.97f, b.x);
                b.y = juce::jlimit (0.03f, 0.97f, b.y);
                b.value = clamp01 (0.5f + 0.5f * std::tanh (b.vx * 2.0f + b.vy));
            }
            break;
        }
        case MotionMode::Swarm:
        {
            const float attract = params.motion[1], noise = params.motion[2];
            const float spread = params.motion[3], inertia = params.motion[4];
            const float pulse = params.motion[5];
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                const float cx = 0.5f + std::sin (simTime * 0.2f) * 0.15f;
                const float cy = 0.5f + std::cos (simTime * 0.17f) * 0.15f;
                b.vx += (cx - b.x) * attract * 0.02f * st + (rng.next() - 0.5f) * noise * 0.12f * st;
                b.vy += (cy - b.y) * attract * 0.02f * st + (rng.next() - 0.5f) * noise * 0.12f * st;
                b.vx *= inertia * 0.985f; b.vy *= inertia * 0.985f;
                b.x = clamp01 (b.x + b.vx * speed * st * 0.09f + (b.x - 0.5f) * spread * 0.002f);
                b.y = clamp01 (b.y + b.vy * speed * st * 0.09f + (b.y - 0.5f) * spread * 0.002f);
                b.phase += dt * (0.5f + pulse * 3.0f);
                b.value = clamp01 (0.5f + 0.5f * std::sin (b.phase + (float) i * 0.7f));
            }
            break;
        }
        case MotionMode::Janus:
        {
            const float duality = params.motion[1], pull = params.motion[2];
            const float sw = params.motion[3], twist = params.motion[4];
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                const float ax = b.polarity > 0 ? 0.28f : 0.72f;
                const float ay = 0.5f + std::sin (simTime * 0.6f + b.phase) * 0.22f * duality;
                const float dx = ax - b.x, dy = ay - b.y;
                const float d = std::sqrt (dx * dx + dy * dy) + 1.0e-4f;
                b.vx += (dx / d) * pull * 0.025f * st + (-dy / d) * twist * 0.015f * st;
                b.vy += (dy / d) * pull * 0.025f * st + (dx / d) * twist * 0.015f * st;
                b.vx *= 0.96f; b.vy *= 0.96f;
                b.x += b.vx * speed * st * 0.1f;
                b.y += b.vy * speed * st * 0.1f;
                if ((b.polarity > 0 && b.x > 0.5f + rng.next() * sw * 0.05f)
                    || (b.polarity < 0 && b.x < 0.5f - rng.next() * sw * 0.05f))
                {
                    b.polarity = -b.polarity;
                    b.vx *= -0.4f;
                    flashBody = i;
                }
                b.x = juce::jlimit (0.02f, 0.98f, b.x);
                b.y = juce::jlimit (0.02f, 0.98f, b.y);
                b.value = clamp01 (b.polarity > 0 ? 0.5f + b.x * 0.5f : 0.5f - b.x * 0.5f);
            }
            break;
        }
        case MotionMode::Field:
        default:
        {
            const float scale = 1.0f + params.motion[1] * 5.0f;
            const float swirl = params.motion[2];
            const float turb = params.motion[3];
            const float drift = params.motion[4];
            for (int i = 0; i < bodyCount; ++i)
            {
                auto& b = bodies[(size_t) i];
                const float nx = b.x * scale + simTime * drift * 0.1f;
                const float ny = b.y * scale;
                const float a = noise2 (nx, ny) * kPi * 2.0f + swirl * kPi;
                b.vx += std::cos (a) * 0.02f * st + (rng.next() - 0.5f) * turb * 0.03f * st;
                b.vy += std::sin (a) * 0.02f * st + (rng.next() - 0.5f) * turb * 0.03f * st;
                b.vx *= 0.97f; b.vy *= 0.97f;
                b.x += b.vx * speed * st * 0.1f;
                b.y += b.vy * speed * st * 0.1f;
                if (b.x < 0.02f) { b.x = 0.02f; b.vx = std::abs (b.vx); }
                if (b.x > 0.98f) { b.x = 0.98f; b.vx = -std::abs (b.vx); }
                if (b.y < 0.02f) { b.y = 0.02f; b.vy = std::abs (b.vy); }
                if (b.y > 0.98f) { b.y = 0.98f; b.vy = -std::abs (b.vy); }
                b.value = noise2 (b.x * scale * 0.7f, b.y * scale * 0.7f + simTime * 0.1f);
            }
            break;
        }
    }
}

void MotionEngine::updateCell (const SystemParams& params, float dt)
{
    const float rate = 0.05f + params.motion[0] * 1.5f;

    switch ((MotionMode) mode)
    {
        case MotionMode::Rules:
        {
            ruleClock += dt;
            const float interval = 1.0f / juce::jmax (0.2f, rate * 4.0f);
            if (ruleClock >= interval)
            {
                ruleClock -= interval;
                gridB = grid;
                const int survive = 2 + (int) std::round (params.motion[1] * 2.0f);
                const int birth = 2 + (int) std::round (params.motion[2] * 2.0f);
                const float mutation = params.motion[3];
                for (int y = 0; y < kGrid; ++y)
                    for (int x = 0; x < kGrid; ++x)
                    {
                        int n = 0;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                            {
                                if (dx == 0 && dy == 0) continue;
                                const int xx = (x + dx + kGrid) % kGrid;
                                const int yy = (y + dy + kGrid) % kGrid;
                                n += gridB[(size_t) (yy * kGrid + xx)] > 0.5f ? 1 : 0;
                            }
                        const bool alive = gridB[(size_t) (y * kGrid + x)] > 0.5f;
                        bool next = alive ? (n >= survive && n <= survive + 2) : (n >= birth && n <= birth + 1);
                        if (rng.chance (mutation * 0.02f)) next = ! next;
                        grid[(size_t) (y * kGrid + x)] = next ? 1.0f : 0.0f;
                    }
                if (ruleClock < 0.0f) ruleClock = 0.0f;
            }
            const float blur = params.motion[5];
            if (blur > 0.01f)
            {
                gridB = grid;
                for (int y = 0; y < kGrid; ++y)
                    for (int x = 0; x < kGrid; ++x)
                    {
                        float sum = 0.0f;
                        for (int dy = -1; dy <= 1; ++dy)
                            for (int dx = -1; dx <= 1; ++dx)
                                sum += gridB[(size_t) (((y + dy + kGrid) % kGrid) * kGrid + ((x + dx + kGrid) % kGrid))];
                        grid[(size_t) (y * kGrid + x)] = lerp (grid[(size_t) (y * kGrid + x)], sum / 9.0f, blur * 0.5f);
                    }
            }
            break;
        }
        case MotionMode::Fractals:
        {
            stepAccum += dt;
            if (stepAccum < 0.045f) return;
            stepAccum = 0.0f;
            const float zoom = 0.8f + params.motion[1] * 24.0f;
            const float julia = params.motion[2];
            const float warp = params.motion[3];
            const float detail = params.motion[4];
            const float drift = params.motion[5];
            const float t = simTime * (0.05f + drift * 0.15f);
            const float cx = -0.6f + std::sin (t) * 0.25f * warp;
            const float cy = std::cos (t * 0.8f) * 0.2f * warp;
            const float jr = std::sin (t * 0.6f) * 0.7f * julia;
            const float ji = std::cos (t * 0.4f) * 0.7f * julia;
            const int maxIter = 10 + (int) (detail * 26.0f);
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    float zr = (float) x / (float) kGrid * 2.0f - 1.0f;
                    float zi = (float) y / (float) kGrid * 2.0f - 1.0f;
                    zr = zr / zoom * 2.0f + cx;
                    zi = zi / zoom * 2.0f + cy;
                    int it = 0;
                    for (; it < maxIter; ++it)
                    {
                        const float zr2 = zr * zr - zi * zi + jr;
                        const float zi2 = 2.0f * zr * zi + ji;
                        zr = zr2; zi = zi2;
                        if (zr * zr + zi * zi > 4.0f) break;
                    }
                    grid[(size_t) (y * kGrid + x)] = (float) it / (float) maxIter;
                }
            break;
        }
        case MotionMode::Fluid:
        {
            const float speed = params.motion[0];
            const float visc = params.motion[1];
            const float diffusion = params.motion[2];            const float force = params.motion[3];
            const float vort = params.motion[4];
            const float damp = 0.9f + params.motion[5] * 0.09f;
            /* inject a moving force */
            const float px = 0.5f + std::sin (simTime * 0.9f) * 0.28f;
            const float py = 0.5f + std::cos (simTime * 0.7f) * 0.28f;
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    const float dx = (float) x / (float) kGrid - px;
                    const float dy = (float) y / (float) kGrid - py;
                    const float d2 = dx * dx + dy * dy;
                    const float g = std::exp (-d2 * 70.0f) * force;
                    velX[(size_t) (y * kGrid + x)] += -dy * g * speed * 3.0f;
                    velY[(size_t) (y * kGrid + x)] += dx * g * speed * 3.0f;
                }
            /* advect density (semi-Lagrangian) */
            gridB = grid;
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    float vx = velX[(size_t) (y * kGrid + x)] * speed * 0.6f;
                    float vy = velY[(size_t) (y * kGrid + x)] * speed * 0.6f;
                    const float sx = juce::jlimit (0.0f, (float) (kGrid - 1), (float) x - vx * 1.5f);
                    const float sy = juce::jlimit (0.0f, (float) (kGrid - 1), (float) y - vy * 1.5f);
                    const int x0 = (int) sx, y0 = (int) sy;
                    const int x1 = juce::jmin (kGrid - 1, x0 + 1), y1 = juce::jmin (kGrid - 1, y0 + 1);
                    const float tx = sx - (float) x0, ty = sy - (float) y0;
                    const float a = lerp (gridB[(size_t) (y0 * kGrid + x0)], gridB[(size_t) (y0 * kGrid + x1)], tx);
                    const float b = lerp (gridB[(size_t) (y1 * kGrid + x0)], gridB[(size_t) (y1 * kGrid + x1)], tx);
                    grid[(size_t) (y * kGrid + x)] = lerp (a, b, ty) * damp;
                }
            /* diffuse + swirl */
            gridB = grid;
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    const float c = gridB[(size_t) (y * kGrid + x)];
                    const float n = gridB[(size_t) (((y + 1) % kGrid) * kGrid + x)];
                    const float s = gridB[(size_t) (((y - 1 + kGrid) % kGrid) * kGrid + x)];
                    const float e = gridB[(size_t) (y * kGrid + (x + 1) % kGrid)];
                    const float w = gridB[(size_t) (y * kGrid + (x - 1 + kGrid) % kGrid)];
                    float v = c + (n + s + e + w - 4.0f * c) * (0.02f + diffusion * 0.1f);
                    v += (n - s) * vort * 0.15f;
                    grid[(size_t) (y * kGrid + x)] = juce::jlimit (0.0f, 1.5f, v);
                }
            const float velDamp = 0.995f - visc * 0.02f;
            for (auto& vx : velX) vx *= velDamp;
            for (auto& vy : velY) vy *= velDamp;
            break;
        }
        case MotionMode::Ripple:
        {
            const float freq = 0.03f + params.motion[1] * 0.18f;
            const float damp = 0.999f - params.motion[2] * 0.02f;
            const int sources = juce::jlimit (1, 6, (int) std::round (params.motion[3]));
            const float interference = params.motion[4];
            stepAccum += dt;
            const float interval = 0.5f / juce::jmax (0.2f, params.motion[0] * 2.0f);
            if (stepAccum > interval)
            {
                stepAccum = 0.0f;
                for (int s = 0; s < sources; ++s)
                {
                    const float a = (float) s / (float) sources * kPi * 2.0f + simTime * 0.3f;
                    const int sx = juce::jlimit (0, kGrid - 1, (int) ((0.5f + std::cos (a) * 0.36f) * (float) kGrid));
                    const int sy = juce::jlimit (0, kGrid - 1, (int) ((0.5f + std::sin (a) * 0.36f) * (float) kGrid));
                    grid[(size_t) (sy * kGrid + sx)] = 1.0f;
                }
            }
            gridC.fill (0.0f);
            for (int y = 1; y < kGrid - 1; ++y)
                for (int x = 1; x < kGrid - 1; ++x)
                {
                    const float c = grid[(size_t) (y * kGrid + x)];
                    const float sum = grid[(size_t) ((y + 1) * kGrid + x)] + grid[(size_t) ((y - 1) * kGrid + x)]
                                    + grid[(size_t) (y * kGrid + x + 1)] + grid[(size_t) (y * kGrid + x - 1)];
                    float next = (2.0f * c - gridB[(size_t) (y * kGrid + x)] + (sum - 4.0f * c) * freq) * damp;
                    if (interference > 0.0f)
                        next += (sum - 4.0f * c) * interference * 0.08f;
                    gridC[(size_t) (y * kGrid + x)] = juce::jlimit (-1.0f, 1.0f, next);
                }
            grid.swap (gridC);
            gridB.swap (gridC);
            for (auto& c : grid) c = juce::jlimit (0.0f, 1.0f, 0.5f + c * 0.5f);
            break;
        }
        case MotionMode::Texture:
        {
            const float scale = 2.0f + params.motion[1] * 10.0f;
            const float contrast = params.motion[2];
            const float evolve = params.motion[3];
            const float octaves = params.motion[4];
            const float warp = params.motion[5];
            const float t = simTime * (0.1f + params.motion[0] * 0.6f);
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    const float nx = (float) x / (float) kGrid * scale;
                    const float ny = (float) y / (float) kGrid * scale;
                    float v = noise2 (nx + t * evolve, ny - t * 0.3f);
                    if (octaves > 0.33f) v = v * 0.65f + noise2 (nx * 2.1f - t, ny * 2.1f + t) * 0.35f;
                    if (octaves > 0.66f) v = v * 0.8f + noise2 (nx * 4.3f + t * 2.0f, ny * 4.3f) * 0.2f;
                    if (warp > 0.01f) v = lerp (v, noise2 (nx + v * 4.0f * warp, ny + v * 3.0f * warp), 0.5f);
                    grid[(size_t) (y * kGrid + x)] = clamp01 ((v - 0.5f) * (1.0f + contrast * 2.5f) + 0.5f);
                }
            break;
        }
        case MotionMode::Video:
        default:
        {
            const float scan = params.motion[1];
            const float shift = params.motion[2];
            const float noise = params.motion[3];
            const float chroma = params.motion[4];
            const float fb = params.motion[5];
            const float t = simTime * (0.2f + params.motion[0]);
            gridB = grid;
            for (int y = 0; y < kGrid; ++y)
                for (int x = 0; x < kGrid; ++x)
                {
                    const float nx = (float) x / (float) kGrid;
                    const float ny = (float) y / (float) kGrid;
                    float v = 0.5f + 0.5f * std::sin (nx * 18.0f + t * 3.0f + std::sin (ny * 12.0f + t));
                    v += 0.3f * std::sin (ny * 40.0f + t * 6.0f) * scan;
                    v += (noise2 (nx * 30.0f + t * 10.0f, ny * 30.0f) - 0.5f) * noise;
                    const int sx = (x + (int) (shift * 8.0f)) % kGrid;
                    v = lerp (v, gridB[(size_t) (y * kGrid + sx)], fb * 0.8f);
                    if (chroma > 0.01f)
                    {
                        const int sx2 = (x + (int) (chroma * 4.0f)) % kGrid;
                        v = lerp (v, gridB[(size_t) (y * kGrid + sx2)], chroma * 0.35f);
                    }
                    grid[(size_t) (y * kGrid + x)] = clamp01 (v);
                }
            break;
        }
    }
}

void MotionEngine::updateNetwork (const SystemParams& params, float dt)
{
    const float rate = 0.1f + params.motion[0] * 2.0f;
    if (nodeCount < 2) return;
    const float st = juce::jlimit (0.0f, 3.0f, dt * 60.0f);

    switch ((MotionMode) mode)
    {
        case MotionMode::Neural:
        {
            const float threshold = 0.25f + params.motion[1] * 0.5f;
            const float decay = 0.75f + params.motion[2] * 0.2f;
            const float input = params.motion[4];
            const float noise = params.motion[5];
            for (int i = 0; i < nodeCount; ++i) nodeTmp[(size_t) i] = 0.0f;
            for (int i = 0; i < linkCount; ++i)
            {
                const int a = links[(size_t) i][0], b = links[(size_t) i][1];
                nodeTmp[(size_t) b] += nodes[(size_t) a].value * 0.25f;
            }
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                n.value = n.value * decay + nodeTmp[(size_t) i];
                if (rng.chance (input * 0.02f * st)) n.value += 0.6f;
                n.value += (rng.next() - 0.5f) * noise * 0.05f;
                if (n.value > threshold && rng.chance (0.08f * st))
                {
                    n.value = 0.0f;
                    if (flashBody < 0) flashBody = i;
                }
                n.value = juce::jlimit (0.0f, 1.5f, n.value);
            }
            break;
        }
        case MotionMode::Circuit:
        {
            const float resistance = 0.2f + params.motion[1] * 0.8f;
            const float cap = 0.2f + params.motion[2] * 0.8f;
            const float drive = params.motion[3];
            const float coupling = params.motion[4];
            const float chaos = params.motion[5];
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                const auto& p = nodes[(size_t) ((i + nodeCount - 1) % nodeCount)];
                const auto& q = nodes[(size_t) ((i + 1) % nodeCount)];
                const float force = (0.5f - n.value) * resistance * 4.0f
                                  + (p.value + q.value - 2.0f * n.value) * coupling * 3.0f;
                n.vel += force * cap * st * 0.12f;
                n.vel *= (1.0f - resistance * 0.04f);
                n.value += n.vel * st * 0.05f;
                n.value += (rng.next() - 0.5f) * chaos * 0.03f;
                n.value = juce::jlimit (0.0f, 1.2f, n.value);
                if (drive > 0.5f) n.value = std::tanh (n.value * (1.0f + drive * 3.0f)) * 0.7f;
            }
            break;
        }
        case MotionMode::Pulse:
        {
            const float interval = 1.0f / juce::jmax (0.2f, rate * 4.0f);
            stepAccum += dt;
            if (stepAccum > interval)
            {
                stepAccum = 0.0f;
                auto& n = nodes[(size_t) (frame % nodeCount)];
                n.value = 1.0f;
                flashBody = frame % nodeCount;
            }
            const float decay = 0.55f + params.motion[4] * 0.4f;
            const float jitter = params.motion[5];
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                if (n.value > 0.35f && rng.chance (0.4f * st))
                {
                    const int next = (i + 1) % nodeCount;
                    nodes[(size_t) next].value = juce::jmin (1.2f, nodes[(size_t) next].value + n.value * (1.0f - jitter * 0.5f));
                }
                n.value *= decay;
                n.phase += dt;
            }
            break;
        }
        case MotionMode::Tension:
        {
            const float stiff = params.motion[1];
            const float damp = params.motion[2];
            const float grav = params.motion[3];
            const float coupling = params.motion[4];
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                const float left = i > 0 ? nodes[(size_t) (i - 1)].value : 0.5f;
                const float right = i < nodeCount - 1 ? nodes[(size_t) (i + 1)].value : 0.5f;
                const float force = -(n.value - n.phase) * stiff * 0.08f
                                  + (left + right - 2.0f * n.value) * coupling * 0.06f
                                  + grav * 0.01f;
                n.vel += force * st;
                n.vel *= (1.0f - damp * 0.06f);
                n.value += n.vel * st * 0.1f;
                if (rng.chance (0.002f * st)) n.vel += rng.range (-0.6f, 0.6f);
                n.value = juce::jlimit (0.0f, 1.0f, n.value);
            }
            break;
        }
        case MotionMode::Markov:
        default:
        {
            const int states = juce::jlimit (2, juce::jmin (12, nodeCount), (int) std::round (params.motion[5] * 6.0f) + 2);
            const float interval = 1.0f / juce::jmax (0.2f, rate * 2.0f);
            stepAccum += dt;
            if (stepAccum > interval)
            {
                stepAccum = 0.0f;
                const int cur = juce::jlimit (0, states - 1, (int) (nodes[0].phase * (float) states));
                int next = (cur + rng.rangeInt (1, states - 1)) % states;
                if (rng.chance (params.motion[3] * 0.5f + 0.25f)) next = rng.rangeInt (0, states - 1);
                nodes[0].phase = (float) next / (float) states;
                flashBody = next;
            }
            const float smooth = params.motion[4];
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                const bool active = i == (int) (nodes[0].phase * (float) states);
                n.value = lerp (n.value, active ? 1.0f : 0.18f, 0.08f + smooth * 0.2f);
            }
            break;
        }
    }
}

void MotionEngine::branchStep (const SystemParams& params)
{
    if (nodeCount >= kMaxNodes - 1) return;
    const int parent = juce::jmax (0, nodeCount - 1 - rng.rangeInt (0, 7));
    auto& p = nodes[(size_t) parent];
    const float base = -juce::MathConstants<float>::halfPi + (p.phase + juce::MathConstants<float>::halfPi) * 0.55f;
    const float angle = juce::jlimit (-juce::MathConstants<float>::pi + 0.25f, -0.25f,
                                      base + rng.range (-0.55f, 0.55f));
    const float len = 0.045f + params.motion[2] * 0.06f;
    Node n;
    n.x = juce::jlimit (0.04f, 0.96f, p.x + std::cos (angle) * len);
    n.y = juce::jlimit (0.04f, 0.96f, p.y + std::sin (angle) * len - params.motion[4] * 0.01f);
    n.value = clamp01 (1.0f - (float) nodeCount / (float) kMaxNodes);
    n.phase = angle;
    n.state = parent;
    nodes[(size_t) nodeCount] = n;
    if (linkCount < (int) links.size())
        links[(size_t) linkCount++] = { parent, nodeCount };
    ++nodeCount;
    growthNode = nodeCount - 1;
    growClock = 0.0f;
}

void MotionEngine::updateNature (const SystemParams& params, float dt)
{
    switch ((MotionMode) mode)
    {
        case MotionMode::Branch:
        {
            growClock += dt;
            const float interval = 1.0f / juce::jmax (0.2f, params.motion[0] * 20.0f);
            if (growClock > interval)
            {
                growClock = 0.0f;
                branchStep (params);
            }
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                n.value *= 0.995f;
                n.vel *= 0.98f;
                if (rng.chance (0.03f)) n.vel += 0.5f;
                n.value = clamp01 (n.value + n.vel * 0.1f);
                if (n.value > 0.98f) n.vel = -std::abs (n.vel) * 0.3f;
            }
            grid.fill (0.0f);
            for (int i = 0; i < linkCount; ++i)
            {
                const auto& a = nodes[(size_t) links[(size_t) i][0]];
                const auto& b = nodes[(size_t) links[(size_t) i][1]];
                const int steps = 8;
                for (int s = 0; s < steps; ++s)
                {
                    const float t = (float) s / (float) steps;
                    const int gx = juce::jlimit (0, kGrid - 1, (int) ((a.x + (b.x - a.x) * t) * (float) kGrid));
                    const int gy = juce::jlimit (0, kGrid - 1, (int) ((a.y + (b.y - a.y) * t) * (float) kGrid));
                    grid[(size_t) (gy * kGrid + gx)] = juce::jmax (grid[(size_t) (gy * kGrid + gx)], b.value);
                }
            }
            break;
        }
        case MotionMode::Forest:
        {
            growClock += dt;
            if (growClock > 1.0f / juce::jmax (0.2f, params.motion[0] * 8.0f))
            {
                growClock = 0.0f;
                gridB = grid;
                const float competition = params.motion[1];
                const float light = params.motion[3];
                const float decay = params.motion[4];
                const float spread = params.motion[5];
                for (int y = 0; y < kGrid; ++y)
                    for (int x = 0; x < kGrid; ++x)
                    {
                        const int idx = y * kGrid + x;
                        float v = gridB[(size_t) idx];
                        const float fert = noise2 ((float) x * 0.12f, (float) y * 0.12f);
                        if (v > 0.3f && rng.chance (0.02f + spread * 0.08f + light * 0.05f))
                        {
                            const int dx = rng.rangeInt (-1, 1), dy = rng.rangeInt (-1, 1);
                            const int nx = (x + dx + kGrid) % kGrid, ny = (y + dy + kGrid) % kGrid;
                            grid[(size_t) (ny * kGrid + nx)] = juce::jmin (1.2f, grid[(size_t) (ny * kGrid + nx)] + 0.4f);
                        }
                        if (v > 0.0f)
                        {
                            v *= (1.0f - decay * 0.02f);
                            v += fert * 0.006f * light;
                            v -= competition * 0.002f * (1.0f - fert);
                        }
                        gridB[(size_t) idx] = juce::jlimit (0.0f, 1.2f, v);
                    }
                grid = gridB;
            }
            const float seed = params.motion[2];
            if (rng.chance (0.002f + seed * 0.01f))
                grid[(size_t) (rng.rangeInt (1, kGrid - 2) * kGrid + rng.rangeInt (1, kGrid - 2))] = 1.0f;
            break;
        }
        case MotionMode::Crystal:
        {
            growClock += dt;
            if (growClock > 1.0f / juce::jmax (0.2f, params.motion[0] * 18.0f))
            {
                growClock = 0.0f;
                const float temp = params.motion[2];
                const float growth = 0.01f + params.motion[0] * 0.06f;
                const int symmetry = juce::jlimit (2, 6, (int) std::round (params.motion[1]));
                gridB = gridC;
                for (int y = 0; y < kGrid; ++y)
                    for (int x = 0; x < kGrid; ++x)
                    {
                        if (gridB[(size_t) (y * kGrid + x)] < 0.5f) continue;
                        for (int k = 0; k < symmetry; ++k)
                        {
                            if (! rng.chance (growth * 0.25f + temp * 0.02f)) continue;
                            const float a = (float) k / (float) symmetry * juce::MathConstants<float>::twoPi
                                          + (float) y * 0.04f;
                            const int nx = x + (int) std::round (std::cos (a) * (1.0f + params.motion[4] * 2.0f));
                            const int ny = y + (int) std::round (std::sin (a) * (1.0f + params.motion[4] * 2.0f));
                            if (nx < 0 || ny < 0 || nx >= kGrid || ny >= kGrid) continue;
                            gridC[(size_t) (ny * kGrid + nx)] = 0.7f + rng.next() * 0.3f;
                        }
                    }
                const float decay = 0.998f - params.motion[5] * 0.01f;
                for (auto& c : gridC) c *= decay;
            }
            grid = gridC;
            break;
        }
        case MotionMode::Mycelium:
        {
            growClock += dt;
            const float interval = 0.08f / juce::jmax (0.2f, params.motion[0] * 2.0f);
            if (growClock > interval && nodeCount < kMaxNodes - 1)
            {
                growClock = 0.0f;
                const int parent = rng.rangeInt (0, nodeCount - 1);
                auto& p = nodes[(size_t) parent];
                const float ang = rng.range (0.0f, kPi * 2.0f);
                Node n;
                n.x = juce::jlimit (0.03f, 0.97f, p.x + std::cos (ang) * rng.range (0.02f, 0.08f));
                n.y = juce::jlimit (0.03f, 0.97f, p.y + std::sin (ang) * rng.range (0.02f, 0.08f));
                n.value = p.value * 0.9f;
                n.phase = p.phase + 0.1f;
                n.state = parent;
                nodes[(size_t) nodeCount] = n;
                if (linkCount < (int) links.size())
                    links[(size_t) linkCount++] = { parent, nodeCount };
                ++nodeCount;
                const int gx = juce::jlimit (0, kGrid - 1, (int) (n.x * (float) kGrid));
                const int gy = juce::jlimit (0, kGrid - 1, (int) (n.y * (float) kGrid));
                grid[(size_t) (gy * kGrid + gx)] = 0.8f;
            }
            for (int i = 0; i < nodeCount; ++i)
            {
                auto& n = nodes[(size_t) i];
                n.phase += dt * (0.5f + params.motion[4]);
                n.value = clamp01 (0.35f + 0.65f * (0.5f + 0.5f * std::sin (n.phase * 2.0f - (float) i * 0.2f)));
            }
            for (auto& c : grid) c *= 0.997f;
            break;
        }
        case MotionMode::Erosion:
        default:
        {
            growClock += dt;
            if (growClock > 0.02f)
            {
                growClock = 0.0f;
                const float rain = params.motion[1];
                const float hardness = params.motion[2];
                const float flow = params.motion[3];
                const float evap = params.motion[4];
                const float deposit = params.motion[5];
                const int drops = 1 + (int) (rain * 7.0f);
                for (int d = 0; d < drops; ++d)
                {
                    float px = (float) rng.rangeInt (1, kGrid - 2);
                    float py = (float) rng.rangeInt (1, kGrid - 2);
                    float water = 1.0f;
                    float sed = 0.0f;
                    for (int s = 0; s < 24 && water > 0.01f; ++s)
                    {
                        const int ix = (int) px, iy = (int) py;
                        const int idx = iy * kGrid + ix;
                        float gx = terrain[(size_t) (idx + 1)] - terrain[(size_t) (idx - 1)];
                        float gy = terrain[(size_t) (idx + kGrid)] - terrain[(size_t) (idx - kGrid)];
                        const float len = std::sqrt (gx * gx + gy * gy) + 1.0e-4f;
                        gx /= len; gy /= len;
                        px = juce::jlimit (1.0f, (float) (kGrid - 2), px - gx * flow * 2.0f);
                        py = juce::jlimit (1.0f, (float) (kGrid - 2), py - gy * flow * 2.0f);
                        const int ix2 = (int) px, iy2 = (int) py;
                        const int idx2 = iy2 * kGrid + ix2;
                        const float cap = (1.0f - hardness) * 0.06f;
                        if (sed < cap)
                        {
                            const float take = juce::jmin (cap - sed, terrain[(size_t) idx2] * 0.1f + 0.001f);
                            terrain[(size_t) idx2] -= take;
                            sed += take;
                        }
                        else
                        {
                            const float drop = juce::jmin (sed, deposit * 0.02f);
                            terrain[(size_t) idx2] += drop;
                            sed -= drop;
                        }
                        water *= (1.0f - evap * 0.1f);
                    }
                }
                for (int i = 0; i < kGrid * kGrid; ++i)
                    terrain[(size_t) i] = juce::jlimit (0.0f, 1.0f, terrain[(size_t) i] * 0.9998f + 0.00002f);
            }
            grid = terrain;
            break;
        }
    }
}

void MotionEngine::sampleGridListeners (const SystemParams& params)
{
    const int count = juce::jlimit (1, kMaxBodies, juce::jmax (1, params.listeners));
    bodyCount = count;
    for (int i = 0; i < count; ++i)
    {
        auto& b = bodies[(size_t) i];
        b.x = ((float) i + 0.5f) / (float) count;
        const int col = juce::jlimit (0, kGrid - 1, (int) (b.x * (float) kGrid));
        float sum = 0.0f, peak = 0.0f;
        int peakY = kGrid / 2;
        for (int y = 0; y < kGrid; ++y)
        {
            const float v = grid[(size_t) (y * kGrid + col)];
            sum += v;
            if (v > peak) { peak = v; peakY = y; }
        }
        b.value = clamp01 (peak);
        b.y = juce::jlimit (0.05f, 0.95f, 0.5f + (0.5f - (float) peakY / (float) kGrid) * 0.8f);
        b.phase += 0.01f;
        b.active = peak > 0.05f;
    }
}

void MotionEngine::updateListeners (const SystemParams& params)
{
    if (mode <= (int) MotionMode::Field)
        return;

    if (mode >= (int) MotionMode::Neural && mode <= (int) MotionMode::Markov)
    {
        const int count = juce::jlimit (1, kMaxBodies, nodeCount);
        bodyCount = count;
        for (int i = 0; i < count; ++i)
        {
            auto& b = bodies[(size_t) i];
            const auto& n = nodes[(size_t) i];
            b.x = n.x; b.y = n.y;
            b.value = clamp01 (n.value);
            b.phase = n.phase;
            b.active = n.value > 0.08f;
        }
        return;
    }

    if (mode == (int) MotionMode::Branch || mode == (int) MotionMode::Mycelium)
    {
        const int count = juce::jlimit (1, kMaxBodies, nodeCount);
        bodyCount = count;
        for (int i = 0; i < count; ++i)
        {
            auto& b = bodies[(size_t) i];
            const auto& n = nodes[(size_t) i];
            b.x = n.x; b.y = n.y;
            b.value = clamp01 (n.value);
            b.phase = n.phase;
            b.active = true;
        }
        return;
    }

    sampleGridListeners (params);
}

void MotionEngine::publish (const SystemParams& params)
{
    snap.mode = mode;
    snap.category = (int) motionDef ((MotionMode) mode).category;
    snap.grid = grid;
    snap.time = simTime;
    snap.bodyCount = juce::jlimit (0, kMaxBodies, bodyCount);
    for (int i = 0; i < snap.bodyCount; ++i)
    {
        const auto& b = bodies[(size_t) i];
        snap.bodies[(size_t) i] = { juce::jlimit (0.0f, 1.0f, b.x), juce::jlimit (0.0f, 1.0f, b.y),
                                    clamp01 (b.value), b.active };
    }
    snap.nodeCount = juce::jlimit (0, kMaxNodes, nodeCount);
    for (int i = 0; i < snap.nodeCount; ++i)
    {
        const auto& n = nodes[(size_t) i];
        snap.nodes[(size_t) i] = { juce::jlimit (0.0f, 1.0f, n.x), juce::jlimit (0.0f, 1.0f, n.y), clamp01 (n.value) };
    }
    snap.linkCount = juce::jlimit (0, (int) snap.linkA.size(), linkCount);
    for (int i = 0; i < snap.linkCount; ++i)
    {
        snap.linkA[(size_t) i] = links[(size_t) i][0];
        snap.linkB[(size_t) i] = links[(size_t) i][1];
    }
    snap.flash = flashBody;
    flashBody = -1;

    for (int i = 0; i < kMaxBodies; ++i)
        snap.triggerGlow[(size_t) i] = clamp01 (triggerGlow[(size_t) i]);
    snap.ringRadius = juce::jlimit (0.04f, 0.49f, 0.05f + params.trigger.ring * 0.44f);
    snap.observerX = juce::jlimit (0.0f, 1.0f, params.field.observerX);
    snap.observerY = juce::jlimit (0.0f, 1.0f, params.field.observerY);
    snap.boundaryMorph = juce::jlimit (0.0f, 1.0f, params.field.boundaryMorph);
    snap.boundaryScale = juce::jlimit (0.1f, 1.0f, params.field.boundaryScale);
    snap.boundarySpin = params.field.boundarySpin;
    snap.boundaryWarp = juce::jlimit (0.0f, 1.0f, params.field.boundaryWarp);
    snap.fieldEnabled = params.field.enabled;

    /* keep the visualisation responsive to listener settings */
    juce::ignoreUnused (params);
}
} // namespace wv
