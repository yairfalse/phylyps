#include "core/Destructor.h"

#include <cassert>
#include <cmath>
#include <iostream>
#include <set>
#include <vector>

using namespace phylyps;

namespace {

constexpr double sampleRate = 48000.0;

std::vector<float> sineInput(int numSamples, double hz) {
    std::vector<float> wave(static_cast<std::size_t>(numSamples));
    for (int index = 0; index < numSamples; ++index)
        wave[static_cast<std::size_t>(index)] = static_cast<float>(
            std::sin(2.0 * 3.14159265358979 * hz * index / sampleRate) * 0.7);
    return wave;
}

void mixZeroIsBitExactPassthrough() {
    Destructor destructor;
    destructor.prepare(sampleRate);
    Settings settings;
    settings.mode = 1; // fold, heavily driven
    settings.amount = 1.0F;
    settings.mix = 0.0F;
    const auto input = sineInput(4800, 220.0);
    auto left = input;
    auto right = input;
    destructor.process(left.data(), right.data(), 4800, settings, {});
    assert(left == input);
    assert(right == input);
}

void crushCollapsesLevelCount() {
    const auto distinctLevels = [](float amount) {
        Destructor destructor;
        destructor.prepare(sampleRate);
        Settings settings;
        settings.mode = 0;
        settings.amount = amount;
        settings.character = 0.0F;
        settings.tone = 0.5F;
        auto left = sineInput(48000, 110.0);
        auto right = left;
        destructor.process(left.data(), right.data(), 48000, settings, {});
        std::set<int> levels;
        for (auto value : left)
            levels.insert(static_cast<int>(std::lround(value * 100000.0F)));
        return levels.size();
    };
    assert(distinctLevels(0.95F) < distinctLevels(0.1F) / 4);
}

void foldIsBoundedAndDcFree() {
    Destructor destructor;
    destructor.prepare(sampleRate);
    Settings settings;
    settings.mode = 1;
    settings.amount = 1.0F;
    settings.character = 0.8F;
    auto left = sineInput(96000, 55.0);
    auto right = left;
    destructor.process(left.data(), right.data(), 96000, settings, {});
    auto sum = 0.0;
    for (auto value : left) {
        assert(std::isfinite(value));
        assert(std::abs(value) < 4.0F);
        sum += value;
    }
    assert(std::abs(sum / 96000.0) < 0.02); // DC removed
}

void metalRingsAfterTheInputStops() {
    Destructor destructor;
    destructor.prepare(sampleRate);
    Settings settings;
    settings.mode = 2;
    settings.amount = 0.9F;
    settings.character = 0.7F;
    std::vector<float> left(48000, 0.0F), right(48000, 0.0F);
    left[0] = right[0] = 1.0F;
    destructor.process(left.data(), right.data(), 48000, settings, {});
    auto tailEnergy = 0.0;
    for (int frame = 24000; frame < 48000; ++frame) {
        assert(std::isfinite(left[static_cast<std::size_t>(frame)]));
        tailEnergy += std::abs(left[static_cast<std::size_t>(frame)]);
    }
    assert(tailEnergy > 1.0); // still ringing half a second later
}

void stutterMatchesAcrossBufferPartitions() {
    const auto render = [](int blockSize) {
        Destructor destructor;
        destructor.prepare(sampleRate);
        Settings settings;
        settings.mode = 3;
        settings.amount = 0.7F;
        settings.character = 0.5F;
        const auto input = sineInput(96000, 220.0);
        auto left = input;
        auto right = input;
        for (int start = 0; start < 96000; start += blockSize) {
            const auto count = std::min(blockSize, 96000 - start);
            TransportInfo transport{120.0,
                                    static_cast<double>(start) * 120.0
                                        / (60.0 * sampleRate),
                                    true};
            destructor.process(left.data() + start, right.data() + start,
                               count, settings, transport);
        }
        return left;
    };
    const auto coarse = render(512);
    const auto fine = render(97);
    assert(coarse == fine);
}

void renderIsDeterministic() {
    const auto render = [] {
        Destructor destructor;
        destructor.prepare(sampleRate);
        Settings settings;
        settings.mode = 0;
        settings.amount = 0.8F;
        settings.character = 0.9F;
        auto left = sineInput(24000, 165.0);
        auto right = left;
        destructor.process(left.data(), right.data(), 24000, settings, {});
        // Switch modes mid-stream: the crossfade must be deterministic too.
        settings.mode = 2;
        auto more = sineInput(24000, 165.0);
        auto moreRight = more;
        destructor.process(more.data(), moreRight.data(), 24000, settings, {});
        left.insert(left.end(), more.begin(), more.end());
        for (auto value : left)
            assert(std::isfinite(value));
        return left;
    };
    assert(render() == render());
}

} // namespace

int main() {
    mixZeroIsBitExactPassthrough();
    crushCollapsesLevelCount();
    foldIsBoundedAndDcFree();
    metalRingsAfterTheInputStops();
    stutterMatchesAcrossBufferPartitions();
    renderIsDeterministic();
    std::cout << "Phylyps core tests passed\n";
}
