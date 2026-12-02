#pragma once

#include "Model.h"
#include <array>

namespace wv
{
struct VisBody
{
    float x = 0.5f, y = 0.5f, value = 0.5f;
    bool active = true;
};

struct VisNode
{
    float x = 0.5f, y = 0.5f, value = 0.5f;
};

struct MotionTrigger
{
    int body = 0;
    float strength = 0.5f;
    bool inward = false;
};

struct MotionSnapshot
{
    int mode = 0, category = 0;
    std::array<float, kGrid * kGrid> grid {};
    std::array<VisBody, kMaxBodies> bodies {};
    int bodyCount = 0;
    std::array<VisNode, kMaxNodes> nodes {};
    int nodeCount = 0;
    std::array<int, 160> linkA {}, linkB {};
    int linkCount = 0;
    float time = 0.0f;
    int flash = -1;

    /* field + ring */
    std::array<float, kMaxBodies> triggerGlow {};
    float ringRadius = 0.30f;
    float observerX = 0.5f, observerY = 0.5f;
    float boundaryMorph = 0.0f, boundaryScale = 0.60f;
    float boundarySpin = 0.0f, boundaryWarp = 0.0f;
    bool fieldEnabled = true;
};

/* A self-contained simulation for one motion mode. It runs on the audio
   thread and publishes a fixed-size snapshot for the editor. */
class MotionEngine
{
public:
    void prepare (juce::uint32 seed, int mode);
    void reset();
    void setMode (int newMode);
    void advance (const SystemParams& params, float dt);
    const MotionSnapshot& getSnapshot() const noexcept { return snap; }

    /* Ring crossings since the last call. Audio thread only. */
    int takeTriggers (MotionTrigger* out, int maxCount) noexcept;

private:
    void initBodies (const SystemParams&);
    void updateVector (const SystemParams&, float dt);
    void updateCell (const SystemParams&, float dt);
    void updateNetwork (const SystemParams&, float dt);
    void updateNature (const SystemParams&, float dt);
    void updateListeners (const SystemParams&);
    void updateTrigger (const SystemParams&);
    void publish (const SystemParams&);
    void ensureSeed();

    int mode = 0;
    juce::uint32 seedValue = 1;
    Rng rng { 1 };
    float simTime = 0.0f;
    float stepAccum = 0.0f;
    int frame = 0;
    int flashBody = -1;
    bool initialised = false;

    struct Body
    {
        float x = 0.5f, y = 0.5f, vx = 0.0f, vy = 0.0f;
        float value = 0.5f, phase = 0.0f, aux = 0.0f;
        int polarity = 1;
        bool active = true;
        float ringPrev = -1.0f;
    };
    std::array<Body, kMaxBodies> bodies {};
    int bodyCount = 0;

    std::array<MotionTrigger, kMaxBodies> pendingTriggers {};
    int pendingTriggerCount = 0;
    std::array<float, kMaxBodies> triggerGlow {};
    std::array<float, kMaxBodies> bodyPrevX {}, bodyPrevY {};

    std::array<float, kGrid * kGrid> grid {}, gridB {}, gridC {};
    std::array<float, kGrid * kGrid> velX {}, velY {};
    bool rulesInit = false;
    float ruleClock = 0.0f;

    struct Node
    {
        float x = 0.5f, y = 0.5f, value = 0.0f, vel = 0.0f, phase = 0.0f;
        int state = 0;
    };
    std::array<Node, kMaxNodes> nodes {};
    int nodeCount = 0;
    std::array<std::array<int, 2>, 160> links {};
    int linkCount = 0;
    std::array<float, kMaxNodes> nodeTmp {};

    /* nature */
    std::array<float, kGrid * kGrid> terrain {};
    float growClock = 0.0f;
    int growthNode = 0;

    MotionSnapshot snap;

    float noise2 (float x, float y) const;
    void makeLinks (int count, int span, float probability);
    void sampleGridListeners (const SystemParams&);
    void branchStep (const SystemParams&);
};
} // namespace wv
