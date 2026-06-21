#include "PluginEditor.h"

//==============================================================================
DSPJuceAudioProcessorEditor::DSPJuceAudioProcessorEditor(DSPJuceAudioProcessor &processor)
    : AudioProcessorEditor(processor), audioProcessor(processor) {
    
    // Apply our custom look and feel
    setLookAndFeel(&modernLookAndFeel);

    // Register as a change listener to the processor
    audioProcessor.addChangeListener(this);

    setupControls();
    updateComboBoxes();

    setSize(500, 320);
}

DSPJuceAudioProcessorEditor::~DSPJuceAudioProcessorEditor() {
    // Clean up ChangeListener
    audioProcessor.removeChangeListener(this);

    // Clean up floating VST3 editor window before we lose the components
    closeHostedPluginWindow();

    // Reset LookAndFeel to prevent dangling pointer
    setLookAndFeel(nullptr);
}

//==============================================================================
void DSPJuceAudioProcessorEditor::setupControls() {
    addAndMakeVisible(loadButton);
    addAndMakeVisible(showGuiButton);
    
    addAndMakeVisible(pluginNameLabel);
    pluginNameLabel.setFont(juce::Font(14.0f, juce::Font::bold));
    pluginNameLabel.setColour(juce::Label::textColourId, juce::Colour(0xFFDCDFEA));
    pluginNameLabel.setJustificationType(juce::Justification::centredLeft);

    loadButton.onClick = [this]() {
        juce::File defaultDir = juce::File::getSpecialLocation(juce::File::userHomeDirectory);
        juce::String lastDir = audioProcessor.getLastDirectoryPath();
        
        if (lastDir.isNotEmpty())
        {
            defaultDir = juce::File(lastDir);
        }
        else
        {
            juce::File vst3StandardDir("C:\\Program Files\\Common Files\\VST3");
            if (vst3StandardDir.exists())
                defaultDir = vst3StandardDir;
        }

        fileChooser = std::make_unique<juce::FileChooser>(
            "Select VST3 Plugin...",
            defaultDir,
            "*.vst3"
        );

        fileChooser->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [this](const juce::FileChooser& chooser) {
                auto result = chooser.getResult();
                if (result.exists())
                {
                    // Save last visited directory path
                    audioProcessor.setLastDirectoryPath(result.getParentDirectory().getFullPathName());
                    audioProcessor.loadPlugin(result.getFullPathName());
                }
            });
    };

    showGuiButton.onClick = [this]() {
        openHostedPluginWindow();
    };

    for (int i = 0; i < 4; ++i) {
        addAndMakeVisible(macroLabels[i]);
        macroLabels[i].setText("Macro " + juce::String(i + 1), juce::dontSendNotification);
        macroLabels[i].setFont(juce::Font(14.0f, juce::Font::bold));
        macroLabels[i].setJustificationType(juce::Justification::centredLeft);
        macroLabels[i].setColour(juce::Label::textColourId, juce::Colour(0xFFBB86FC));

        addAndMakeVisible(macroComboBoxes[i]);
        macroComboBoxes[i].addItem("Not Mapped", 1);
        
        macroComboBoxes[i].onChange = [this, i]() {
            int selectedId = macroComboBoxes[i].getSelectedId();
            int paramIndex = (selectedId >= 2) ? (selectedId - 2) : -1;
            audioProcessor.setMapping(i, paramIndex);
        };
    }
}

void DSPJuceAudioProcessorEditor::updateComboBoxes() {
    // If the plugin changed/unloaded, destroy the active window first
    closeHostedPluginWindow();

    auto* instance = audioProcessor.getHostedInstance();
    bool hasPlugin = (instance != nullptr);

    if (hasPlugin)
    {
        juce::File file(audioProcessor.getLoadedPluginPath());
        pluginNameLabel.setText(file.getFileNameWithoutExtension(), juce::dontSendNotification);
        showGuiButton.setEnabled(instance->hasEditor());
    }
    else
    {
        pluginNameLabel.setText("No VST3 loaded", juce::dontSendNotification);
        showGuiButton.setEnabled(false);
    }

    // Populate all 4 ComboBoxes with the hosted parameters
    for (int i = 0; i < 4; ++i)
    {
        macroComboBoxes[i].clear(juce::dontSendNotification);
        macroComboBoxes[i].addItem("Not Mapped", 1);

        if (hasPlugin)
        {
            auto params = instance->getParameters();
            for (int p = 0; p < params.size(); ++p)
            {
                juce::String name = params[p]->getName(128);
                if (name.isEmpty())
                    name = "Param " + juce::String(p);
                
                macroComboBoxes[i].addItem(name, p + 2);
            }

            // Restore current mapping
            int mappedIndex = audioProcessor.getMapping(i);
            if (mappedIndex >= 0 && mappedIndex < params.size())
            {
                macroComboBoxes[i].setSelectedId(mappedIndex + 2, juce::dontSendNotification);
            }
            else
            {
                macroComboBoxes[i].setSelectedId(1, juce::dontSendNotification);
            }
            macroComboBoxes[i].setEnabled(true);
        }
        else
        {
            macroComboBoxes[i].setSelectedId(1, juce::dontSendNotification);
            macroComboBoxes[i].setEnabled(false);
        }
    }
}

void DSPJuceAudioProcessorEditor::openHostedPluginWindow() {
    if (hostedWindow != nullptr)
    {
        hostedWindow->toFront(true);
        return;
    }

    if (auto* instance = audioProcessor.getHostedInstance())
    {
        if (instance->hasEditor())
        {
            auto editor = std::unique_ptr<juce::AudioProcessorEditor>(instance->createEditor());
            if (editor != nullptr)
            {
                hostedWindow = std::make_unique<HostedPluginWindow>(instance->getName(), std::move(editor));
                
                // Bind closing action to destroy the unique_ptr cleanly
                hostedWindow->onClose = [this]() { hostedWindow.reset(); };
            }
        }
    }
}

void DSPJuceAudioProcessorEditor::closeHostedPluginWindow() {
    hostedWindow.reset();
}

//==============================================================================
void DSPJuceAudioProcessorEditor::changeListenerCallback(juce::ChangeBroadcaster *source) {
    if (source == &audioProcessor)
    {
        updateComboBoxes();
    }
}

//==============================================================================
void DSPJuceAudioProcessorEditor::paint(juce::Graphics &g) {
    // Fill deep dark background
    g.fillAll(findColour(juce::ResizableWindow::backgroundColourId));

    // Draw header background block
    auto bounds = getLocalBounds().toFloat();
    auto headerBounds = bounds.removeFromTop(75.0f);
    
    juce::ColourGradient headerGradient(
        juce::Colour(0xFF1B1C27), headerBounds.getTopLeft(),
        juce::Colour(0xFF11121A), headerBounds.getBottomLeft(), false);
    g.setGradientFill(headerGradient);
    g.fillRect(headerBounds);

    // Separator line under header
    g.setColour(juce::Colour(0xFF32364A).withAlpha(0.5f));
    g.drawHorizontalLine(75, 0.0f, bounds.getWidth());

    // Accent container around macro routing section
    g.setColour(juce::Colour(0xFF32364A).withAlpha(0.2f));
    g.drawRoundedRectangle(bounds.reduced(12.0f).withTop(90.0f), 6.0f, 1.5f);
}

void DSPJuceAudioProcessorEditor::resized() {
    auto bounds = getLocalBounds().reduced(20);

    // Layout Header: Buttons & Status label
    auto topRow = bounds.removeFromTop(40);
    loadButton.setBounds(topRow.removeFromLeft(120));
    topRow.removeFromLeft(10);
    showGuiButton.setBounds(topRow.removeFromLeft(125));
    topRow.removeFromLeft(15);
    pluginNameLabel.setBounds(topRow);

    bounds.removeFromTop(20); // spacing

    // Layout Macro drop-downs
    int rowHeight = 32;
    int rowSpacing = 12;

    for (int i = 0; i < 4; ++i)
    {
        auto row = bounds.removeFromTop(rowHeight);
        macroLabels[i].setBounds(row.removeFromLeft(80));
        row.removeFromLeft(10);
        macroComboBoxes[i].setBounds(row);
        bounds.removeFromTop(rowSpacing);
    }
}