#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <functional>

class PresetManager : private juce::AudioProcessorValueTreeState::Listener
{
public:
    static inline const juce::Identifier presetNameProperty  { "activePresetName" };
    static inline const juce::Identifier presetDirtyProperty { "activePresetDirty" };

    explicit PresetManager (juce::AudioProcessorValueTreeState& apvtsRef)
        : apvts (apvtsRef)
    {
        auto dir = getPresetDirectory();
        if (! dir.exists())
            dir.createDirectory();

        refreshPresetList();

        for (auto* param : apvts.processor.getParameters())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                apvts.addParameterListener (ranged->getParameterID(), this);
        }

        if (! apvts.state.hasProperty (presetNameProperty))
            apvts.state.setProperty (presetNameProperty, "Init / Custom", nullptr);

        if (! apvts.state.hasProperty (presetDirtyProperty))
            apvts.state.setProperty (presetDirtyProperty, false, nullptr);
    }

    ~PresetManager() override
    {
        for (auto* param : apvts.processor.getParameters())
        {
            if (auto* ranged = dynamic_cast<juce::RangedAudioParameter*> (param))
                apvts.removeParameterListener (ranged->getParameterID(), this);
        }
    }

    static juce::File getPresetDirectory()
    {
       #if JUCE_WINDOWS
        return juce::File::getSpecialLocation (juce::File::userDocumentsDirectory)
            .getChildFile ("VST3 Presets")
            .getChildFile ("Hanging Puppet Audio")
            .getChildFile ("Maple");
       #elif JUCE_MAC
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
            .getChildFile ("Library")
            .getChildFile ("Audio")
            .getChildFile ("Presets")
            .getChildFile ("Hanging Puppet Audio")
            .getChildFile ("Maple");
       #else
        return juce::File::getSpecialLocation (juce::File::userHomeDirectory)
            .getChildFile (".clap")
            .getChildFile ("presets")
            .getChildFile ("Hanging Puppet Audio")
            .getChildFile ("Maple");
       #endif
    }

    void refreshPresetList()
{
    presetFiles.clear();
    auto dir = getPresetDirectory();
    if (dir.exists())
    {
        dir.findChildFiles (presetFiles, juce::File::findFiles, false, "*.xml");
        presetFiles.sort();
    }
}

    int getNumPresets() const noexcept { return presetFiles.size(); }

    juce::String getPresetName (int index) const
    {
        if (juce::isPositiveAndBelow (index, presetFiles.size()))
            return presetFiles[index].getFileNameWithoutExtension();
        return "Init / Custom";
    }

    juce::String getCurrentPresetName() const
    {
        return apvts.state.getProperty (presetNameProperty, "Init / Custom").toString();
    }

    bool isCurrentPresetDirty() const
    {
        return static_cast<bool> (apvts.state.getProperty (presetDirtyProperty, false));
    }

    juce::String getDisplayTitle() const
    {
        const auto name = getCurrentPresetName();
        return isCurrentPresetDirty() ? (name + " *") : name;
    }

    int getCurrentPresetIndex() const
    {
        const auto current = getCurrentPresetName();
        for (int i = 0; i < presetFiles.size(); ++i)
        {
            if (presetFiles[i].getFileNameWithoutExtension() == current)
                return i;
        }
        return -1;
    }

    void savePreset (const juce::String& name)
    {
        const auto rawName   = name.trim();
        const auto cleanName = juce::File::createLegalFileName (rawName);
        if (cleanName.isEmpty())
            return;

        auto dir = getPresetDirectory();
        if (! dir.exists())
            dir.createDirectory();

        {
            const ScopedLoadGuard guard (isApplyingPreset);
            apvts.state.setProperty (presetNameProperty, rawName, nullptr);
            apvts.state.setProperty (presetDirtyProperty, false, nullptr);
        }

        auto state = apvts.copyState();
        if (auto xml = state.createXml())
        {
            auto targetFile = dir.getChildFile (cleanName + ".xml");
            xml->writeTo (targetFile);
            refreshPresetList();
        }

        notifyListeners();
    }

    void loadPreset (int index)
    {
        if (! juce::isPositiveAndBelow (index, presetFiles.size()))
            return;

        auto xml = juce::XmlDocument::parse (presetFiles[index]);
        if (xml == nullptr || ! xml->hasTagName (apvts.state.getType()))
            return;

        auto loadedTree = juce::ValueTree::fromXml (*xml);
        if (! loadedTree.isValid())
            return;

        const juce::String resolvedName = presetFiles[index].getFileNameWithoutExtension();

        {
            const ScopedLoadGuard guard (isApplyingPreset);
            loadedTree.setProperty (presetNameProperty, resolvedName, nullptr);
            loadedTree.setProperty (presetDirtyProperty, false, nullptr);
            apvts.replaceState (loadedTree);
        }

        notifyListeners();
    }

    void loadNextPreset()
    {
        if (presetFiles.isEmpty())
            return;
        const int idx = getCurrentPresetIndex();
        loadPreset ((idx < 0) ? 0 : (idx + 1) % presetFiles.size());
    }

    void loadPreviousPreset()
    {
        if (presetFiles.isEmpty())
            return;
        const int idx = getCurrentPresetIndex();
        const int prev = (idx <= 0) ? (presetFiles.size() - 1) : (idx - 1);
        loadPreset (prev);
    }

    void restoreStateFromXml (const juce::XmlElement& xml)
    {
        if (! xml.hasTagName (apvts.state.getType()))
            return;

        auto restored = juce::ValueTree::fromXml (xml);
        if (! restored.isValid())
            return;

        if (! restored.hasProperty (presetNameProperty))
            restored.setProperty (presetNameProperty, "Init / Custom", nullptr);

        if (! restored.hasProperty (presetDirtyProperty))
            restored.setProperty (presetDirtyProperty, false, nullptr);

        {
            const ScopedLoadGuard guard (isApplyingPreset);
            apvts.replaceState (restored);
        }

        notifyListeners();
    }

    std::function<void()> onPresetChanged;

private:
    struct ScopedLoadGuard
    {
        explicit ScopedLoadGuard (std::atomic<bool>& flagRef) : flag (flagRef)
        {
            flag.store (true, std::memory_order_seq_cst);
        }
        ~ScopedLoadGuard()
        {
            flag.store (false, std::memory_order_seq_cst);
        }
        std::atomic<bool>& flag;
    };

    void parameterChanged (const juce::String&, float) override
    {
        if (isApplyingPreset.load (std::memory_order_seq_cst))
            return;

        if (! isCurrentPresetDirty())
        {
            apvts.state.setProperty (presetDirtyProperty, true, nullptr);
            notifyListeners();
        }
    }

    void notifyListeners()
    {
        if (onPresetChanged)
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread())
                onPresetChanged();
            else
                juce::MessageManager::callAsync ([safeFn = onPresetChanged]() { if (safeFn) safeFn(); });
        }
    }

    juce::AudioProcessorValueTreeState& apvts;
    juce::Array<juce::File> presetFiles;
    std::atomic<bool> isApplyingPreset { false };
};