#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_dsp/juce_dsp.h>

/**
 * @brief AudioProcessor for both plugin and standalone builds
 *
 * This processor provides an example audio synthesizer with frequency and gain controls.
 * It demonstrates modern JUCE patterns including:
 * - Real-time audio processing with juce::dsp modules
 * - AudioProcessorValueTreeState for parameter management
 * - Proper audio resource management
 * - Cross-platform plugin/standalone compatibility
 */
class DSPJuceAudioProcessor : public juce::AudioProcessor,
                              public juce::ChangeBroadcaster {
public:
    //==============================================================================
    DSPJuceAudioProcessor();
    ~DSPJuceAudioProcessor() override;

    //==============================================================================
    // AudioProcessor implementation
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout &layouts) const override;
    void processBlock(juce::AudioBuffer<float> &buffer, juce::MidiBuffer &midiMessages) override;

    //==============================================================================
    // Editor creation
    juce::AudioProcessorEditor *createEditor() override;
    bool hasEditor() const override { return true; }

    //==============================================================================
    // Program and state management
    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram(int index) override;
    const juce::String getProgramName(int index) override;
    void changeProgramName(int index, const juce::String &newName) override;

    //==============================================================================
    // State save/restore
    void getStateInformation(juce::MemoryBlock &destData) override;
    void setStateInformation(const void *data, int sizeInBytes) override;

    //==============================================================================
    // Parameter management using AudioProcessorValueTreeState
    juce::AudioProcessorValueTreeState parameters;

    // Parameter IDs
    static constexpr const char *PARAM_ID_MACRO1 = "macro1";
    static constexpr const char *PARAM_ID_MACRO2 = "macro2";
    static constexpr const char *PARAM_ID_MACRO3 = "macro3";
    static constexpr const char *PARAM_ID_MACRO4 = "macro4";

    //==============================================================================
    // VST3 Hosting API
    bool loadPlugin(const juce::String& filePath);
    void unloadPlugin();

    int getMapping(int macroIndex) const;
    void setMapping(int macroIndex, int paramIndex);

    juce::AudioPluginInstance* getHostedInstance() const { return hostedPluginInstance.get(); }

    juce::String getLoadedPluginPath() const { return loadedPluginPath; }
    juce::String getLastDirectoryPath() const { return lastDirectoryPath; }
    void setLastDirectoryPath(const juce::String& dir) { lastDirectoryPath = dir; }

private:
    //==============================================================================
    // Create parameter layout for APVTS
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    //==============================================================================
    // Hosting Setup
    juce::AudioPluginFormatManager formatManager;
    std::unique_ptr<juce::AudioPluginInstance> hostedPluginInstance;

    // Thread-safe mapping table (stores target parameter index of the hosted plugin)
    std::atomic<int> parameterMappings[4];

    // Paths
    juce::String loadedPluginPath;
    juce::String lastDirectoryPath;

    // Cached macro parameters
    const std::atomic<float>* macroParams[4] = { nullptr };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DSPJuceAudioProcessor)
};