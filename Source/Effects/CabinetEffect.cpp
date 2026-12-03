#include "CabinetEffect.h"

namespace
{
    class CabinetFileEditor : public juce::Component
    {
    public:
        explicit CabinetFileEditor(CabinetEffect& e) : effect(e)
        {
            loadButton.onClick = [this]
            {
                chooser = std::make_unique<juce::FileChooser>(
                    "Select an Impulse Response file...", effect.getIRFile(), "*.wav;*.aiff;*.flac");
                chooser->launchAsync(juce::FileBrowserComponent::openMode
                                         | juce::FileBrowserComponent::canSelectFiles,
                    [this](const juce::FileChooser& fc)
                    {
                        if (fc.getResult().existsAsFile())
                        {
                            effect.loadIRFromFile(fc.getResult());
                            refresh();
                        }
                    });
            };
            addAndMakeVisible(loadButton);
            addAndMakeVisible(fileLabel);
            refresh();
            setSize(220, 64);
        }

        void resized() override
        {
            auto area = getLocalBounds();
            loadButton.setBounds(area.removeFromTop(30).removeFromLeft(110));
            fileLabel.setBounds(area.removeFromTop(28));
        }

    private:
        void refresh()
        {
            const auto file = effect.getIRFile();
            juce::String text = file == juce::File() ? juce::String("No IR loaded") : file.getFileName();
            if (file != juce::File() && !effect.isIRLoaded())
                text << " (missing)";
            fileLabel.setText(text, juce::dontSendNotification);
        }

        CabinetEffect& effect;
        juce::TextButton loadButton { "Load IR..." };
        juce::Label fileLabel;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}

std::unique_ptr<juce::Component> CabinetEffect::createExtraEditor()
{
    return std::make_unique<CabinetFileEditor>(*this);
}

std::unique_ptr<juce::XmlElement> CabinetEffect::createStateXml() const
{
    auto xml = EffectBase::createStateXml();
    xml->setAttribute("irFile", irFile.getFullPathName());
    return xml;
}

void CabinetEffect::restoreStateFromXml(const juce::XmlElement& xml)
{
    EffectBase::restoreStateFromXml(xml);

    const auto path = xml.getStringAttribute("irFile");
    if (juce::File::isAbsolutePath(path))
    {
        irFile = juce::File(path);      // kept even if missing, so it is not lost on save
        if (irFile.existsAsFile())
            loadIRFromFile(irFile);
    }
}

void CabinetEffect::loadIRFromFile(const juce::File& file)
{
    convolution.loadImpulseResponse(
        file,
        juce::dsp::Convolution::Stereo::yes,
        juce::dsp::Convolution::Trim::yes,
        0);  // 0 = use full IR length

    irFile = file;
    irLoaded.store(true);
}

void CabinetEffect::prepareToPlay(double sampleRate, int blockSize)
{
    currentSpec.sampleRate = sampleRate;
    currentSpec.maximumBlockSize = static_cast<juce::uint32>(blockSize);
    currentSpec.numChannels = 2;

    dryBuffer.setSize(2, blockSize);
    convolution.prepare(currentSpec);
}

void CabinetEffect::process(juce::AudioBuffer<float>& buffer, int startSample, int numSamples)
{
    if (!isEnabled() || !irLoaded.load() || numSamples > dryBuffer.getNumSamples())
        return;

    const int channels = juce::jmin(buffer.getNumChannels(), dryBuffer.getNumChannels());
    const float wetMix = juce::jlimit(0.0f, 1.0f, mix.get());
    const float dryMix = 1.0f - wetMix;

    for (int ch = 0; ch < channels; ++ch)
        dryBuffer.copyFrom(ch, 0, buffer, ch, startSample, numSamples);

    juce::dsp::AudioBlock<float> block(buffer.getArrayOfWritePointers(),
                                       static_cast<size_t>(channels),
                                       static_cast<size_t>(startSample),
                                       static_cast<size_t>(numSamples));

    juce::dsp::ProcessContextReplacing<float> context(block);
    convolution.process(context);

    for (int ch = 0; ch < channels; ++ch)
    {
        buffer.applyGain(ch, startSample, numSamples, wetMix);
        buffer.addFrom(ch, startSample, dryBuffer, ch, 0, numSamples, dryMix);
    }
}

void CabinetEffect::reset()
{
    convolution.reset();
}

void CabinetEffect::releaseResources()
{
    convolution.reset();
}
