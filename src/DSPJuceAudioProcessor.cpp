#include "DSPJuceAudioProcessor.h"
#include "PluginEditor.h"

//==============================================================================
juce::AudioProcessorValueTreeState::ParameterLayout DSPJuceAudioProcessor::createParameterLayout() {
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{PARAM_ID_MACRO1, 1}, "Macro 1", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{PARAM_ID_MACRO2, 1}, "Macro 2", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{PARAM_ID_MACRO3, 1}, "Macro 3", 0.0f, 1.0f, 0.0f));
    layout.add(std::make_unique<juce::AudioParameterFloat>(
        juce::ParameterID{PARAM_ID_MACRO4, 1}, "Macro 4", 0.0f, 1.0f, 0.0f));

    return layout;
}

//==============================================================================
DSPJuceAudioProcessor::DSPJuceAudioProcessor()
    : AudioProcessor(BusesProperties()
                     .withInput("Input", juce::AudioChannelSet::stereo(), true)
                     .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      parameters(*this, nullptr, "Parameters", createParameterLayout()) {
    
    // Initialize default formats for plugin hosting
    formatManager.addDefaultFormats();

    // Cache macro parameters
    macroParams[0] = parameters.getRawParameterValue(PARAM_ID_MACRO1);
    macroParams[1] = parameters.getRawParameterValue(PARAM_ID_MACRO2);
    macroParams[2] = parameters.getRawParameterValue(PARAM_ID_MACRO3);
    macroParams[3] = parameters.getRawParameterValue(PARAM_ID_MACRO4);

    // Initialize mapping table to -1 (unmapped)
    for (auto& mapping : parameterMappings)
        mapping.store(-1);
}

DSPJuceAudioProcessor::~DSPJuceAudioProcessor() {
    unloadPlugin();
}

//==============================================================================
void DSPJuceAudioProcessor::prepareToPlay(double sampleRate, int samplesPerBlock) {
    const juce::ScopedLock sl(getCallbackLock());

    if (hostedPluginInstance != nullptr)
    {
        hostedPluginInstance->setBusesLayout(getBusesLayout());
        hostedPluginInstance->prepareToPlay(sampleRate, samplesPerBlock);
    }
}

void DSPJuceAudioProcessor::releaseResources() {
    const juce::ScopedLock sl(getCallbackLock());

    if (hostedPluginInstance != nullptr)
        hostedPluginInstance->releaseResources();
}

bool DSPJuceAudioProcessor::isBusesLayoutSupported(const BusesLayout &layouts) const {
    if (layouts.getMainInputChannelSet() != juce::AudioChannelSet::stereo()
     || layouts.getMainOutputChannelSet() != juce::AudioChannelSet::stereo())
        return false;
    return true;
}

void DSPJuceAudioProcessor::processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midiMessages) {
    juce::ScopedNoDenormals noDenormals;

    // Clear unused output channels
    auto totalNumInputChannels = getTotalNumInputChannels();
    auto totalNumOutputChannels = getTotalNumOutputChannels();
    for (auto i = totalNumInputChannels; i < totalNumOutputChannels; ++i)
        buffer.clear(i, 0, buffer.getNumSamples());

    const juce::ScopedLock sl(getCallbackLock());

    if (hostedPluginInstance != nullptr)
    {
        // Inject macro parameters into hosted plugin
        auto hostedParams = hostedPluginInstance->getParameters();
        for (int i = 0; i < 4; ++i)
        {
            int targetParamIndex = parameterMappings[i].load(std::memory_order_relaxed);
            if (targetParamIndex >= 0 && targetParamIndex < hostedParams.size())
            {
                if (auto* param = hostedParams[targetParamIndex])
                {
                    float macroValue = macroParams[i]->load();
                    param->setValueNotifyingHost(macroValue);
                }
            }
        }

        // Delegate processing to the hosted plugin
        hostedPluginInstance->processBlock(buffer, midiMessages);
    }
    // Else: bypass processing (input is passed through to output automatically)
}

//==============================================================================
juce::AudioProcessorEditor *DSPJuceAudioProcessor::createEditor() {
    return new DSPJuceAudioProcessorEditor(*this);
}

//==============================================================================
int DSPJuceAudioProcessor::getNumPrograms() {
    const juce::ScopedLock sl(getCallbackLock());
    return hostedPluginInstance != nullptr ? hostedPluginInstance->getNumPrograms() : 1;
}

int DSPJuceAudioProcessor::getCurrentProgram() {
    const juce::ScopedLock sl(getCallbackLock());
    return hostedPluginInstance != nullptr ? hostedPluginInstance->getCurrentProgram() : 0;
}

void DSPJuceAudioProcessor::setCurrentProgram(int index) {
    const juce::ScopedLock sl(getCallbackLock());
    if (hostedPluginInstance != nullptr)
        hostedPluginInstance->setCurrentProgram(index);
}

const juce::String DSPJuceAudioProcessor::getProgramName(int index) {
    const juce::ScopedLock sl(getCallbackLock());
    return hostedPluginInstance != nullptr ? hostedPluginInstance->getProgramName(index) : "Default";
}

void DSPJuceAudioProcessor::changeProgramName(int index, const juce::String &newName) {
    const juce::ScopedLock sl(getCallbackLock());
    if (hostedPluginInstance != nullptr)
        hostedPluginInstance->changeProgramName(index, newName);
}

//==============================================================================
bool DSPJuceAudioProcessor::loadPlugin(const juce::String& filePath) {
    unloadPlugin(); // Cleanly unload first

    if (filePath.isEmpty())
        return false;

    juce::File file(filePath);
    if (!file.exists())
    {
        DBG("Plugin file does not exist: " + filePath);
        return false;
    }

    // Populate plugin description
    juce::PluginDescription desc;
    desc.fileOrIdentifier = filePath;
    desc.pluginFormatName = "VST3";

    juce::String errorMessage;
    std::unique_ptr<juce::AudioPluginInstance> newInstance;

    // Search and load using the VST3 format
    for (auto* format : formatManager.getFormats())
    {
        if (format->getName() == "VST3" && format->fileMightContainThisPluginType(filePath))
        {
            newInstance = format->createInstanceFromDescription(desc, getSampleRate(), getBlockSize(), errorMessage);
            if (newInstance != nullptr)
                break;
        }
    }

    if (newInstance == nullptr)
    {
        DBG("Failed to create plugin instance: " + errorMessage);
        return false;
    }

    // Configure layout and prepare
    newInstance->setBusesLayout(getBusesLayout());
    newInstance->prepareToPlay(getSampleRate(), getBlockSize());

    // Swap under the callback lock
    std::unique_ptr<juce::AudioPluginInstance> oldInstance;
    {
        const juce::ScopedLock sl(getCallbackLock());
        oldInstance = std::move(hostedPluginInstance);
        hostedPluginInstance = std::move(newInstance);
        loadedPluginPath = filePath;

        // Set the hosted plugin's latency to synchronize the wrapper
        setLatencySamples(hostedPluginInstance->getLatencySamples());
    }

    // oldInstance will go out of scope and destroy here, outside the lock, on the Message Thread.

    updateHostDisplay();
    sendChangeMessage();

    return true;
}

void DSPJuceAudioProcessor::unloadPlugin() {
    std::unique_ptr<juce::AudioPluginInstance> oldInstance;
    {
        const juce::ScopedLock sl(getCallbackLock());
        oldInstance = std::move(hostedPluginInstance);
        loadedPluginPath = "";
        setLatencySamples(0);

        for (auto& mapping : parameterMappings)
            mapping.store(-1);
    }

    // oldInstance is deleted outside the lock here

    updateHostDisplay();
    sendChangeMessage();
}

int DSPJuceAudioProcessor::getMapping(int macroIndex) const {
    if (macroIndex >= 0 && macroIndex < 4)
        return parameterMappings[macroIndex].load();
    return -1;
}

void DSPJuceAudioProcessor::setMapping(int macroIndex, int paramIndex) {
    if (macroIndex >= 0 && macroIndex < 4)
    {
        parameterMappings[macroIndex].store(paramIndex);
        updateHostDisplay();
    }
}

//==============================================================================
void DSPJuceAudioProcessor::getStateInformation(juce::MemoryBlock &destData) {
    auto state = parameters.copyState();

    // Store custom wrapper properties
    state.setProperty("loadedPluginPath", loadedPluginPath, nullptr);
    state.setProperty("lastDirectoryPath", lastDirectoryPath, nullptr);
    state.setProperty("map0", parameterMappings[0].load(), nullptr);
    state.setProperty("map1", parameterMappings[1].load(), nullptr);
    state.setProperty("map2", parameterMappings[2].load(), nullptr);
    state.setProperty("map3", parameterMappings[3].load(), nullptr);

    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    if (xml != nullptr)
        copyXmlToBinary(*xml, destData);
}

void DSPJuceAudioProcessor::setStateInformation(const void *data, int sizeInBytes) {
    std::unique_ptr<juce::XmlElement> xmlState(getXmlFromBinary(data, sizeInBytes));

    if (xmlState != nullptr && xmlState->hasTagName(parameters.state.getType()))
    {
        auto tree = juce::ValueTree::fromXml(*xmlState);
        parameters.replaceState(tree);

        juce::String vst3Path = tree.getProperty("loadedPluginPath", "").toString();
        juce::String lastDir = tree.getProperty("lastDirectoryPath", "").toString();

        int map0 = tree.getProperty("map0", -1);
        int map1 = tree.getProperty("map1", -1);
        int map2 = tree.getProperty("map2", -1);
        int map3 = tree.getProperty("map3", -1);

        lastDirectoryPath = lastDir;

        parameterMappings[0].store(map0);
        parameterMappings[1].store(map1);
        parameterMappings[2].store(map2);
        parameterMappings[3].store(map3);

        if (vst3Path.isNotEmpty())
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread())
            {
                loadPlugin(vst3Path);
                parameterMappings[0].store(map0);
                parameterMappings[1].store(map1);
                parameterMappings[2].store(map2);
                parameterMappings[3].store(map3);
            }
            else
            {
                juce::MessageManager::callAsync([this, vst3Path, map0, map1, map2, map3]() {
                    loadPlugin(vst3Path);
                    parameterMappings[0].store(map0);
                    parameterMappings[1].store(map1);
                    parameterMappings[2].store(map2);
                    parameterMappings[3].store(map3);
                });
            }
        }
        else
        {
            if (juce::MessageManager::getInstance()->isThisTheMessageThread())
            {
                unloadPlugin();
            }
            else
            {
                juce::MessageManager::callAsync([this]() { unloadPlugin(); });
            }
        }
    }
}
