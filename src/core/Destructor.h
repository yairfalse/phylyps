#pragma once

#include "core/Dsp.h"

#include <array>
#include <cstdint>
#include <vector>

namespace phylyps {

enum class Mode : int { crush, fold, metal, stutter };

struct Settings {
    int mode{0};           // Mode enum
    float amount{0.5F};    // 0..1 macro: how destroyed
    float character{0.5F}; // 0..1 macro: which flavour of destroyed
    float tone{0.5F};      // 0 dark .. 0.5 flat .. 1 thin
    float mix{1.0F};       // 0 = bit-exact passthrough
    float outputDb{0.0F};  // -24..12
    std::uint64_t seed{777};
};

struct TransportInfo {
    double bpm{120.0};
    double ppq{0.0};
    bool playing{false};
};

// The destruction box: one mode at a time, two macro knobs, everything
// deterministic. CRUSH decimates, FOLD reflects, METAL rings, STUTTER
// repeats division slots decided by hash of the timeline.
class Destructor {
public:
    void prepare(double sampleRate);
    void reset() noexcept;
    void process(float* left, float* right, int numSamples,
                 const Settings& settings,
                 const TransportInfo& transport) noexcept;

private:
    struct CrushChannel {
        float held{0.0F};
        double counter{0.0};
        std::uint64_t holdIndex{0};
    };
    struct CombChannel {
        std::array<std::vector<float>, 3> buffers;
        std::array<std::size_t, 3> indices{};
        std::array<dub::OnePole, 3> damping;
    };

    float processCrush(float input, CrushChannel& channel,
                       const Settings& settings) noexcept;
    float processFold(float input, dub::OnePole& dcBlocker,
                      const Settings& settings) noexcept;
    float processMetal(float input, CombChannel& channel,
                       const Settings& settings) noexcept;
    float processStutter(float input, std::vector<float>& ring,
                         std::size_t& writeIndex, double ppqNow,
                         const Settings& settings,
                         const TransportInfo& transport) noexcept;
    float processTone(float input, dub::OnePole& tilt,
                      const Settings& settings) noexcept;

    double sampleRate_{44100.0};
    CrushChannel crushLeft_, crushRight_;
    dub::OnePole foldDcLeft_, foldDcRight_;
    CombChannel combLeft_, combRight_;
    std::vector<float> stutterLeft_{1, 0.0F};
    std::vector<float> stutterRight_{1, 0.0F};
    std::size_t stutterWriteLeft_{0};
    std::size_t stutterWriteRight_{0};
    dub::OnePole tiltLeft_, tiltRight_;
    dub::Smoother outputSmoother_;
    int currentMode_{-1}; // -1: adopt the first requested mode without a fade
    float switchRamp_{1.0F};
};

} // namespace phylyps
