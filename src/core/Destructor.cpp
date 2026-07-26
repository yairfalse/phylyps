#include "core/Destructor.h"

#include <algorithm>
#include <cmath>

namespace phylyps {
namespace {

std::uint64_t mix64(std::uint64_t value) noexcept {
    value += 0x9e3779b97f4a7c15ULL;
    value = (value ^ (value >> 30U)) * 0xbf58476d1ce4e5b9ULL;
    value = (value ^ (value >> 27U)) * 0x94d049bb133111ebULL;
    return value ^ (value >> 31U);
}

float unitHash(std::uint64_t seed, std::uint64_t index,
               std::uint64_t domain) noexcept {
    auto identity = seed;
    identity ^= mix64(index + domain);
    return static_cast<float>(mix64(identity) >> 40U) * (1.0F / 16777216.0F);
}

// Division slot lengths in beats: 1/4, 1/8, 1/16, 1/32.
double divisionBeats(float character) noexcept {
    const auto step = std::clamp(static_cast<int>(character * 3.999F), 0, 3);
    return 1.0 / static_cast<double>(1 << step);
}

} // namespace

void Destructor::prepare(double sampleRate) {
    sampleRate_ = sampleRate;
    for (auto* channel : {&combLeft_, &combRight_})
        for (auto& buffer : channel->buffers)
            buffer.assign(static_cast<std::size_t>(sampleRate * 0.035) + 8,
                          0.0F);
    stutterLeft_.assign(static_cast<std::size_t>(sampleRate * 2.2) + 8, 0.0F);
    stutterRight_.assign(stutterLeft_.size(), 0.0F);
    foldDcLeft_.setCutoff(10.0F, sampleRate);
    foldDcRight_.setCutoff(10.0F, sampleRate);
    outputSmoother_.setTime(0.02F, sampleRate);
    reset();
}

void Destructor::reset() noexcept {
    crushLeft_ = {};
    crushRight_ = {};
    foldDcLeft_.reset();
    foldDcRight_.reset();
    for (auto* channel : {&combLeft_, &combRight_}) {
        for (auto& buffer : channel->buffers)
            std::fill(buffer.begin(), buffer.end(), 0.0F);
        channel->indices = {};
        for (auto& damping : channel->damping)
            damping.reset();
    }
    std::fill(stutterLeft_.begin(), stutterLeft_.end(), 0.0F);
    std::fill(stutterRight_.begin(), stutterRight_.end(), 0.0F);
    stutterWriteLeft_ = stutterWriteRight_ = 0;
    tiltLeft_.reset();
    tiltRight_.reset();
    outputSmoother_.reset();
    currentMode_ = -1;
    switchRamp_ = 1.0F;
}

float Destructor::processCrush(float input, CrushChannel& channel,
                               const Settings& settings) noexcept {
    channel.counter -= 1.0;
    if (channel.counter <= 0.0) {
        const auto baseHold = 1.0 + static_cast<double>(settings.amount) * 63.0;
        const auto jitter = (unitHash(settings.seed, channel.holdIndex++,
                                      0x1000ULL)
                                 * 2.0F
                             - 1.0F)
                            * settings.character * 0.8F;
        channel.counter += std::max(1.0, baseHold * (1.0 + jitter));

        const auto bits = 16.0F - settings.amount * 14.5F;
        const auto levels = std::pow(2.0F, bits) * 0.5F;
        channel.held = std::round(input * levels) / levels;
    }
    return channel.held;
}

float Destructor::processFold(float input, dub::OnePole& dcBlocker,
                              const Settings& settings) noexcept {
    const auto preGain = 1.0F + settings.amount * 29.0F;
    const auto driven = input * preGain + settings.character * 0.8F;
    // Closed-form triangle fold (period 4): exact for any drive level.
    const auto phase = driven * 0.25F + 0.25F;
    const auto value = 4.0F * std::abs(phase - std::floor(phase) - 0.5F) - 1.0F;
    return (value - dcBlocker.process(value)) * 0.8F;
}

float Destructor::processMetal(float input, CombChannel& channel,
                               const Settings& settings) noexcept {
    // Comb tunings: unison at zero spread, inharmonic cluster at full.
    const std::array<float, 3> ratios{1.0F,
                                      1.0F + settings.character * 0.53F,
                                      1.0F + settings.character * 1.27F};
    const auto feedback = 0.7F + settings.amount * 0.29F;
    auto output = 0.0F;
    for (std::size_t comb = 0; comb < 3; ++comb) {
        auto& buffer = channel.buffers[comb];
        auto& index = channel.indices[comb];
        const auto frequency = 92.0F * ratios[comb];
        const auto delaySamples = std::clamp(
            static_cast<std::size_t>(sampleRate_ / frequency),
            static_cast<std::size_t>(8), buffer.size() - 2);
        const auto readIndex = (index + buffer.size() - delaySamples)
                               % buffer.size();
        channel.damping[comb].setCutoff(5200.0F, sampleRate_);
        const auto recycled = channel.damping[comb].process(buffer[readIndex]);
        const auto value = input + recycled * feedback;
        buffer[index] = value;
        index = index + 1 == buffer.size() ? 0 : index + 1;
        output += recycled;
    }
    return dub::saturate(output * (0.4F + settings.amount * 0.5F), 1.8F);
}

float Destructor::processStutter(float input, std::vector<float>& ring,
                                 std::size_t& writeIndex, double ppqNow,
                                 const Settings& settings,
                                 const TransportInfo& transport) noexcept {
    ring[writeIndex] = input;
    const auto beats = divisionBeats(settings.character);
    const auto slot = static_cast<std::uint64_t>(
        std::max(0.0, std::floor(ppqNow / beats)));
    const auto repeat = unitHash(settings.seed, slot, 0x2000ULL)
                        < settings.amount;

    auto output = input;
    if (repeat) {
        const auto delaySamples = static_cast<std::size_t>(
            beats * 60.0 / std::clamp(transport.bpm, 20.0, 400.0)
            * sampleRate_);
        if (delaySamples > 0 && delaySamples < ring.size())
            output = ring[(writeIndex + ring.size() - delaySamples)
                          % ring.size()];
    }
    writeIndex = writeIndex + 1 == ring.size() ? 0 : writeIndex + 1;
    return output;
}

float Destructor::processTone(float input, dub::OnePole& tilt,
                              const Settings& settings) noexcept {
    tilt.setCutoff(820.0F, sampleRate_);
    const auto low = tilt.process(input);
    if (settings.tone < 0.5F)
        return input + (low - input) * (0.5F - settings.tone) * 2.0F;
    return input + (-low) * (settings.tone - 0.5F) * 2.0F;
}

void Destructor::process(float* left, float* right, int numSamples,
                         const Settings& settings,
                         const TransportInfo& transport) noexcept {
    const auto mode = std::clamp(settings.mode, 0, 3);
    if (currentMode_ < 0)
        currentMode_ = mode; // nothing has sounded yet: no fade needed
    const auto outputTarget = std::pow(10.0F, settings.outputDb * 0.05F);
    const auto mix = std::clamp(settings.mix, 0.0F, 1.0F);
    const auto rampStep = static_cast<float>(1.0 / (0.015 * sampleRate_));

    for (int frame = 0; frame < numSamples; ++frame) {
        // Click-free mode switch: fade the wet path out, switch, fade in.
        if (mode != currentMode_) {
            switchRamp_ -= rampStep;
            if (switchRamp_ <= 0.0F) {
                currentMode_ = mode;
                switchRamp_ = 0.0F;
            }
        } else if (switchRamp_ < 1.0F) {
            switchRamp_ = std::min(1.0F, switchRamp_ + rampStep);
        }

        const auto ppqNow = transport.ppq
                            + static_cast<double>(frame)
                                  * std::clamp(transport.bpm, 20.0, 400.0)
                                  / (60.0 * sampleRate_);
        const auto dryLeft = left[frame];
        const auto dryRight = right[frame];

        auto wetLeft = dryLeft;
        auto wetRight = dryRight;
        switch (static_cast<Mode>(currentMode_)) {
            case Mode::crush:
                wetLeft = processCrush(dryLeft, crushLeft_, settings);
                wetRight = processCrush(dryRight, crushRight_, settings);
                break;
            case Mode::fold:
                wetLeft = processFold(dryLeft, foldDcLeft_, settings);
                wetRight = processFold(dryRight, foldDcRight_, settings);
                break;
            case Mode::metal:
                wetLeft = processMetal(dryLeft, combLeft_, settings);
                wetRight = processMetal(dryRight, combRight_, settings);
                break;
            case Mode::stutter:
                wetLeft = processStutter(dryLeft, stutterLeft_,
                                         stutterWriteLeft_, ppqNow, settings,
                                         transport);
                wetRight = processStutter(dryRight, stutterRight_,
                                          stutterWriteRight_, ppqNow, settings,
                                          transport);
                break;
        }
        wetLeft = processTone(wetLeft, tiltLeft_, settings) * switchRamp_;
        wetRight = processTone(wetRight, tiltRight_, settings) * switchRamp_;

        const auto outputGain = outputSmoother_.process(outputTarget);
        left[frame] = (dryLeft + (wetLeft - dryLeft) * mix) * outputGain;
        right[frame] = (dryRight + (wetRight - dryRight) * mix) * outputGain;
    }
}

} // namespace phylyps
