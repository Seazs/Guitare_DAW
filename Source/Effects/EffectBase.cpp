#include "EffectBase.h"
#include <cmath>

const MidiBinding* MidiBindings::find(const juce::String& key) const
{
    for (const auto& binding : list)
        if (binding.key == key)
            return &binding;
    return nullptr;
}

void MidiBindings::set(const MidiBinding& binding)
{
    remove(binding.key);
    list.push_back(binding);
}

void MidiBindings::remove(const juce::String& key)
{
    for (size_t i = list.size(); i-- > 0;)
        if (list[i].key == key)
            list.erase(list.begin() + (int) i);
}

void MidiBindings::writeTo(juce::XmlElement& xml) const
{
    for (const auto& binding : list)
    {
        auto* child = xml.createNewChildElement("MIDI_BINDING");
        child->setAttribute("key", binding.key);
        child->setAttribute("channel", binding.channel);
        child->setAttribute("number", binding.number);
        child->setAttribute("note", binding.isNote);
    }
}

void MidiBindings::readFrom(const juce::XmlElement& xml)
{
    list.clear();
    for (auto* child : xml.getChildWithTagNameIterator("MIDI_BINDING"))
    {
        MidiBinding binding;
        binding.key = child->getStringAttribute("key");
        binding.channel = child->getIntAttribute("channel", 1);
        binding.number = child->getIntAttribute("number");
        binding.isNote = child->getBoolAttribute("note");
        set(binding);
    }
}

void EffectBase::applyMidiValue(const juce::String& key, float value)
{
    for (auto& p : parameters)
    {
        if (p->id == key)
        {
            const float raw = p->minimum + value * (p->maximum - p->minimum);
            p->set(p->minimum + std::round((raw - p->minimum) / p->step) * p->step);
        }
    }
}

EffectParameter& EffectBase::addParameter(const juce::String& id, const juce::String& name,
                                          float minimum, float maximum, float step, float defaultValue,
                                          const juce::String& suffix)
{
    auto p = std::make_unique<EffectParameter>();
    p->id = id;
    p->name = name;
    p->suffix = suffix;
    p->minimum = minimum;
    p->maximum = maximum;
    p->step = step;
    p->defaultValue = defaultValue;
    p->value.store(defaultValue);
    parameters.push_back(std::move(p));
    return *parameters.back();
}

EffectParameter& EffectBase::addChoice(const juce::String& id, const juce::String& name,
                                       const juce::StringArray& choices, int defaultIndex)
{
    auto& p = addParameter(id, name, 0.0f, (float) (choices.size() - 1), 1.0f, (float) defaultIndex);
    p.choices = choices;
    return p;
}

std::unique_ptr<juce::XmlElement> EffectBase::createStateXml() const
{
    auto xml = std::make_unique<juce::XmlElement>("EFFECT");
    xml->setAttribute("type", getTypeId());
    xml->setAttribute("enabled", isEnabled());

    for (const auto& p : parameters)
    {
        auto* child = xml->createNewChildElement("PARAM");
        child->setAttribute("id", p->id);
        child->setAttribute("value", p->get());
    }

    midiBindings.writeTo(*xml);
    return xml;
}

void EffectBase::restoreStateFromXml(const juce::XmlElement& xml)
{
    setEnabled(xml.getBoolAttribute("enabled", true));
    midiBindings.readFrom(xml);

    for (auto* child : xml.getChildWithTagNameIterator("PARAM"))
        for (auto& p : parameters)
            if (p->id == child->getStringAttribute("id"))
                p->set((float) child->getDoubleAttribute("value", p->defaultValue));
}
