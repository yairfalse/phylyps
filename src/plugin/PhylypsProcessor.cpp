#include "plugin/PhylypsProcessor.h"
#include "plugin/PhylypsEditor.h"

namespace {
constexpr std::uint32_t stateMagic = 0x50485931; // 'PHY1'
constexpr int stateVersion = 1;
} // namespace

PhylypsAudioProcessor::PhylypsAudioProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(),
                                     true)) {
    mode = new juce::AudioParameterChoice(
        juce::ParameterID("mode", 1), "Mode",
        juce::StringArray{"Crush", "Fold", "Metal", "Stutter"}, 0);
    addParameter(mode);
    parameters_.push_back(mode);

    auto addFloat = [&](juce::AudioParameterFloat*& slot, const char* id,
                        const char* name, float minimum, float maximum,
                        float defaultValue) {
        slot = new juce::AudioParameterFloat(
            juce::ParameterID(id, 1), name,
            juce::NormalisableRange<float>(minimum, maximum), defaultValue);
        addParameter(slot);
        parameters_.push_back(slot);
    };
    addFloat(amount, "amount", "Amount", 0.0F, 1.0F, 0.5F);
    addFloat(character, "character", "Character", 0.0F, 1.0F, 0.5F);
    addFloat(tone, "tone", "Tone", 0.0F, 1.0F, 0.5F);
    addFloat(mix, "mix", "Mix", 0.0F, 1.0F, 1.0F);
    addFloat(output, "output", "Output", -24.0F, 12.0F, 0.0F);
}

void PhylypsAudioProcessor::prepareToPlay(double sampleRate, int) {
    hostSampleRate_ = sampleRate;
    fallbackPpq_ = 0.0;
    destructor_.prepare(sampleRate);
}

bool PhylypsAudioProcessor::isBusesLayoutSupported(
    const BusesLayout& layouts) const {
    return layouts.getMainInputChannelSet() == juce::AudioChannelSet::stereo()
           && layouts.getMainOutputChannelSet()
                  == juce::AudioChannelSet::stereo();
}

void PhylypsAudioProcessor::processBlock(juce::AudioBuffer<float>& audio,
                                         juce::MidiBuffer& midi) {
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    const auto numSamples = audio.getNumSamples();
    if (numSamples <= 0 || audio.getNumChannels() < 2)
        return;

    phylyps::TransportInfo transport;
    transport.ppq = fallbackPpq_;
    if (const auto* playHead = getPlayHead()) {
        if (const auto position = playHead->getPosition()) {
            transport.bpm = position->getBpm().orFallback(transport.bpm);
            transport.ppq = position->getPpqPosition().orFallback(transport.ppq);
            transport.playing = position->getIsPlaying();
        }
    }

    phylyps::Settings settings;
    settings.mode = mode->getIndex();
    settings.amount = amount->get();
    settings.character = character->get();
    settings.tone = tone->get();
    settings.mix = mix->get();
    settings.outputDb = output->get();

    destructor_.process(audio.getWritePointer(0), audio.getWritePointer(1),
                        numSamples, settings, transport);
    fallbackPpq_ += numSamples * transport.bpm / (60.0 * hostSampleRate_);
}

void PhylypsAudioProcessor::getStateInformation(juce::MemoryBlock& destination) {
    juce::MemoryOutputStream stream(destination, false);
    stream.writeInt(static_cast<int>(stateMagic));
    stream.writeInt(stateVersion);
    stream.writeInt(static_cast<int>(parameters_.size()));
    for (auto* parameter : parameters_) {
        stream.writeString(parameter->getParameterID());
        stream.writeFloat(parameter->getValue());
    }
}

void PhylypsAudioProcessor::setStateInformation(const void* data,
                                                int sizeInBytes) {
    if (data == nullptr || sizeInBytes <= 0)
        return;
    juce::MemoryInputStream stream(data, static_cast<std::size_t>(sizeInBytes),
                                   false);
    if (static_cast<std::uint32_t>(stream.readInt()) != stateMagic
        || stream.readInt() != stateVersion)
        return;
    const auto entries = stream.readInt();
    for (int entry = 0; entry < entries && !stream.isExhausted(); ++entry) {
        const auto id = stream.readString();
        const auto normalized = juce::jlimit(0.0F, 1.0F, stream.readFloat());
        for (auto* parameter : parameters_)
            if (parameter->getParameterID() == id) {
                parameter->setValueNotifyingHost(normalized);
                break;
            }
    }
}

juce::AudioProcessorEditor* PhylypsAudioProcessor::createEditor() {
    return new PhylypsAudioProcessorEditor(*this);
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new PhylypsAudioProcessor();
}
