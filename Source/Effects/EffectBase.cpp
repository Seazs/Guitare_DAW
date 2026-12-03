#include "EffectBase.h"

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

    return xml;
}

void EffectBase::restoreStateFromXml(const juce::XmlElement& xml)
{
    setEnabled(xml.getBoolAttribute("enabled", true));

    for (auto* child : xml.getChildWithTagNameIterator("PARAM"))
        for (auto& p : parameters)
            if (p->id == child->getStringAttribute("id"))
                p->set((float) child->getDoubleAttribute("value", p->defaultValue));
}
