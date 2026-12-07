#include "CabinetEffect.h"
#include "BinaryData.h"

namespace
{
    constexpr const char* defaultIR = "Res Red Giant X.wav";

    class CabinetFileEditor : public juce::Component
    {
    public:
        explicit CabinetFileEditor(CabinetEffect& e) : effect(e)
        {
            // Item ids: 1 = none, built-ins from 2 up, 1000 = the user's own file.
            presetBox.setTextWhenNothingSelected("Choose a cabinet");
            juce::String lastSection;
            const auto& irs = CabinetEffect::getBuiltInIRs();
            for (int i = 0; i < (int) irs.size(); ++i)
            {
                if (lastSection != irs[(size_t) i].section)
                {
                    if (lastSection.isNotEmpty())
                        presetBox.addSeparator();
                    lastSection = irs[(size_t) i].section;
                    presetBox.addSectionHeading(lastSection);
                }
                presetBox.addItem(irs[(size_t) i].label, i + 2);
            }
            presetBox.onChange = [this]
            {
                const int index = presetBox.getSelectedId() - 2;
                const auto& list = CabinetEffect::getBuiltInIRs();
                if (juce::isPositiveAndBelow(index, (int) list.size()))
                {
                    effect.loadBuiltInIR(list[(size_t) index].fileName);
                    refresh();
                }
            };
            addAndMakeVisible(presetBox);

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
            setSize(280, 70);
        }

        void resized() override
        {
            auto area = getLocalBounds();
            presetBox.setBounds(area.removeFromTop(30));
            area.removeFromTop(6);
            auto row = area.removeFromTop(30);
            loadButton.setBounds(row.removeFromLeft(110));
            row.removeFromLeft(6);
            fileLabel.setBounds(row);
        }

    private:
        void refresh()
        {
            const auto builtIn = effect.getBuiltInIRName();
            const auto& irs = CabinetEffect::getBuiltInIRs();
            int selected = 0;
            for (int i = 0; i < (int) irs.size(); ++i)
                if (builtIn == irs[(size_t) i].fileName)
                    selected = i + 2;
            presetBox.setSelectedId(selected, juce::dontSendNotification);

            const auto file = effect.getIRFile();
            juce::String text;
            if (file != juce::File())
            {
                text = file.getFileName();
                if (!effect.isIRLoaded())
                    text << " (missing)";
            }
            else if (builtIn.isEmpty())
            {
                text = "No IR loaded";
            }
            fileLabel.setText(text, juce::dontSendNotification);
            fileLabel.setTooltip(file.getFullPathName());
        }

        CabinetEffect& effect;
        juce::ComboBox presetBox;
        juce::TextButton loadButton { "Load IR file..." };
        juce::Label fileLabel;
        std::unique_ptr<juce::FileChooser> chooser;
    };
}

CabinetEffect::CabinetEffect()
{
    loadBuiltInIR(defaultIR);
}

const std::vector<CabinetEffect::BuiltInIR>& CabinetEffect::getBuiltInIRs()
{
    // From the free Barefoot, Psycho and Red Giant packs ("free to share, not for resale").
    static const std::vector<BuiltInIR> list {
        { "Res Barefoot 1.wav",  "PRS 1x12 - Celestion V30",       "V30 - B906 1" },
        { "Res Barefoot 2.wav",  "PRS 1x12 - Celestion V30",       "V30 - B906 2" },
        { "Res Barefoot 3.wav",  "PRS 1x12 - Celestion V30",       "V30 - B906 3" },
        { "Res Barefoot 4.wav",  "PRS 1x12 - Celestion V30",       "V30 - B906 4" },
        { "Res Barefoot 5.wav",  "PRS 1x12 - Celestion V30",       "V30 - MPM1000 1" },
        { "Res Barefoot 6.wav",  "PRS 1x12 - Celestion V30",       "V30 - MPM1000 2" },
        { "Res Barefoot 7.wav",  "PRS 1x12 - Celestion V30",       "V30 - MPM1000 3" },
        { "Res Barefoot 8.wav",  "PRS 1x12 - Celestion V30",       "V30 - MPM1000 4" },
        { "Res Barefoot 9.wav",  "Hiwatt combo",                   "Hiwatt - B906 1" },
        { "Res Barefoot X.wav",  "Hiwatt combo",                   "Hiwatt - B906 2" },
        { "Res Psycho 1.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - B906 1" },
        { "Res Psycho 2.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - B906 2" },
        { "Res Psycho 3.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - B906 3" },
        { "Res Psycho 4.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - E935 1" },
        { "Res Psycho 5.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - E935 2" },
        { "Res Psycho 6.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - E935 3" },
        { "Res Psycho 7.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - MPM1000 1" },
        { "Res Psycho 8.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - MPM1000 2" },
        { "Res Psycho 9.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - MPM1000 3" },
        { "Res Psycho X.wav",    "PRS 1x12 - Celestion Seventy 80", "Seventy 80 - Blend" },
        { "Res Red Giant 1.wav", "Zilla 1x12 - Celestion Redback", "Redback - B906 1" },
        { "Res Red Giant 2.wav", "Zilla 1x12 - Celestion Redback", "Redback - B906 2" },
        { "Res Red Giant 3.wav", "Zilla 1x12 - Celestion Redback", "Redback - B906 3" },
        { "Res Red Giant 4.wav", "Zilla 1x12 - Celestion Redback", "Redback - SM48 1" },
        { "Res Red Giant 5.wav", "Zilla 1x12 - Celestion Redback", "Redback - SM48 2" },
        { "Res Red Giant 6.wav", "Zilla 1x12 - Celestion Redback", "Redback - SM48 3" },
        { "Res Red Giant 7.wav", "Zilla 1x12 - Celestion Redback", "Redback - MPM1000 1" },
        { "Res Red Giant 8.wav", "Zilla 1x12 - Celestion Redback", "Redback - MPM1000 2" },
        { "Res Red Giant 9.wav", "Zilla 1x12 - Celestion Redback", "Redback - MPM1000 3" },
        { "Res Red Giant X.wav", "Zilla 1x12 - Celestion Redback", "Redback - Blend" },
    };
    return list;
}

std::unique_ptr<juce::Component> CabinetEffect::createExtraEditor()
{
    return std::make_unique<CabinetFileEditor>(*this);
}

std::unique_ptr<juce::XmlElement> CabinetEffect::createStateXml() const
{
    auto xml = EffectBase::createStateXml();
    if (builtInName.isNotEmpty())
        xml->setAttribute("irBuiltIn", builtInName);
    xml->setAttribute("irFile", irFile.getFullPathName());
    return xml;
}

void CabinetEffect::restoreStateFromXml(const juce::XmlElement& xml)
{
    EffectBase::restoreStateFromXml(xml);

    const auto builtIn = xml.getStringAttribute("irBuiltIn");
    if (builtIn.isNotEmpty() && loadBuiltInIR(builtIn))
        return;

    const auto path = xml.getStringAttribute("irFile");
    if (juce::File::isAbsolutePath(path))
    {
        irFile = juce::File(path);      // kept even if missing, so it is not lost on save
        builtInName.clear();
        if (irFile.existsAsFile())
            loadIRFromFile(irFile);
        else
            irLoaded.store(false);
    }
}

bool CabinetEffect::loadBuiltInIR(const juce::String& fileName)
{
    for (int i = 0; i < BinaryData::namedResourceListSize; ++i)
    {
        if (fileName != BinaryData::originalFilenames[i])
            continue;

        int size = 0;
        const auto* data = BinaryData::getNamedResource(BinaryData::namedResourceList[i], size);
        if (data == nullptr || size <= 0)
            return false;

        convolution.loadImpulseResponse(data, static_cast<size_t>(size),
                                        juce::dsp::Convolution::Stereo::yes,
                                        juce::dsp::Convolution::Trim::yes,
                                        0);
        builtInName = fileName;
        irFile = juce::File();
        irLoaded.store(true);
        return true;
    }
    return false;
}

void CabinetEffect::loadIRFromFile(const juce::File& file)
{
    convolution.loadImpulseResponse(
        file,
        juce::dsp::Convolution::Stereo::yes,
        juce::dsp::Convolution::Trim::yes,
        0);  // 0 = use full IR length

    irFile = file;
    builtInName.clear();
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
