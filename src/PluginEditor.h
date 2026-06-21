#pragma once

#include "DSPJuceAudioProcessor.h"
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_basics/juce_gui_basics.h>

//==============================================================================
/**
 * @brief Custom LookAndFeel that implements a premium dark theme.
 */
class ModernLookAndFeel : public juce::LookAndFeel_V4
{
public:
    ModernLookAndFeel()
    {
        // Premium Dark Theme Palette (HSL tailored colors)
        setColour(juce::ResizableWindow::backgroundColourId, juce::Colour(0xFF111219)); // Dark navy charcoal
        
        // Buttons
        setColour(juce::TextButton::buttonColourId, juce::Colour(0xFF1C1E2B)); // Muted slate-blue
        setColour(juce::TextButton::buttonOnColourId, juce::Colour(0xFF6F32E5)); // Vivid violet
        setColour(juce::TextButton::textColourOffId, juce::Colour(0xFFDCDFEA)); // Soft white
        setColour(juce::TextButton::textColourOnId, juce::Colours::white);
        
        // ComboBoxes
        setColour(juce::ComboBox::backgroundColourId, juce::Colour(0xFF1C1E2B));
        setColour(juce::ComboBox::textColourId, juce::Colour(0xFFDCDFEA));
        setColour(juce::ComboBox::outlineColourId, juce::Colour(0xFF32364A)); // Slate outline
        setColour(juce::ComboBox::buttonColourId, juce::Colour(0xFF232637));
        setColour(juce::ComboBox::arrowColourId, juce::Colour(0xFFBB86FC)); // Bright purple arrow
        
        // Popup Menus
        setColour(juce::PopupMenu::backgroundColourId, juce::Colour(0xFF151722));
        setColour(juce::PopupMenu::textColourId, juce::Colour(0xFFDCDFEA));
        setColour(juce::PopupMenu::highlightedBackgroundColourId, juce::Colour(0xFF6F32E5));
        setColour(juce::PopupMenu::highlightedTextColourId, juce::Colours::white);
        
        // Labels
        setColour(juce::Label::textColourId, juce::Colour(0xFFBB86FC));
    }
    
    void drawButtonBackground(juce::Graphics& g, juce::Button& button, const juce::Colour& backgroundColour,
                               bool shouldDrawButtonAsHighlighted, bool shouldDrawButtonAsDown) override
    {
        auto bounds = button.getLocalBounds().toFloat();
        auto cornerSize = 5.0f;
        
        juce::Colour fillColour = backgroundColour;
        if (shouldDrawButtonAsDown)
            fillColour = fillColour.darker(0.2f);
        else if (shouldDrawButtonAsHighlighted)
            fillColour = fillColour.brighter(0.15f);
            
        g.setColour(fillColour);
        g.fillRoundedRectangle(bounds, cornerSize);
        
        g.setColour(button.findColour(juce::ComboBox::outlineColourId).withAlpha(0.4f));
        g.drawRoundedRectangle(bounds, cornerSize, 1.0f);
    }
    
    void drawComboBox(juce::Graphics& g, int width, int height, bool isButtonDown,
                      int buttonX, int buttonY, int buttonW, int buttonH,
                      juce::ComboBox& box) override
    {
        juce::ignoreUnused(isButtonDown, buttonX, buttonY, buttonW, buttonH);
        
        auto cornerSize = 5.0f;
        auto bounds = juce::Rectangle<int>(width, height).toFloat();
        
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, cornerSize);
        
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, cornerSize, 1.0f);
        
        auto arrowColour = box.findColour(juce::ComboBox::arrowColourId);
        g.setColour(arrowColour);
        
        juce::Path p;
        p.startNewSubPath(width - 18.0f, height * 0.46f);
        p.lineTo(width - 14.0f, height * 0.54f);
        p.lineTo(width - 10.0f, height * 0.46f);
        g.strokePath(p, juce::PathStrokeType(1.5f, juce::PathStrokeType::mitered, juce::PathStrokeType::rounded));
    }
};

//==============================================================================
/**
 * @brief Floating window container for hosted VST3 editors.
 */
class HostedPluginWindow : public juce::DocumentWindow
{
public:
    HostedPluginWindow(const juce::String& name, std::unique_ptr<juce::AudioProcessorEditor> editor)
        : DocumentWindow(name,
                          juce::Desktop::getInstance().getDefaultLookAndFeel()
                              .findColour(juce::ResizableWindow::backgroundColourId),
                          DocumentWindow::allButtons)
    {
        setUsingNativeTitleBar(true);
        setContentOwned(editor.release(), true);
        setResizable(true, true);
        centreWithSize(getWidth(), getHeight());
        setVisible(true);
    }
    
    ~HostedPluginWindow() override = default;

    void closeButtonPressed() override
    {
        if (onClose != nullptr)
            onClose();
    }
    
    std::function<void()> onClose;

private:
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(HostedPluginWindow)
};

//==============================================================================
/**
 * @brief Editor GUI for the VDJ VST Wrapper.
 */
class DSPJuceAudioProcessorEditor : public juce::AudioProcessorEditor,
                                    public juce::ChangeListener
{
public:
    explicit DSPJuceAudioProcessorEditor(DSPJuceAudioProcessor &processor);
    ~DSPJuceAudioProcessorEditor() override;

    //==============================================================================
    void paint(juce::Graphics &g) override;
    void resized() override;

    // ChangeListener implementation
    void changeListenerCallback(juce::ChangeBroadcaster *source) override;

private:
    DSPJuceAudioProcessor &audioProcessor;

    // Styling
    ModernLookAndFeel modernLookAndFeel;

    // Core Controls
    juce::TextButton loadButton{"Load VST3..."};
    juce::TextButton showGuiButton{"Show Plugin GUI"};
    juce::Label pluginNameLabel;
    
    juce::Label macroLabels[4];
    juce::ComboBox macroComboBoxes[4];

    // File Browser
    std::unique_ptr<juce::FileChooser> fileChooser;

    // Floating window for hosted VST3 GUI
    std::unique_ptr<HostedPluginWindow> hostedWindow;

    // Helper functions
    void setupControls();
    void updateComboBoxes();
    void openHostedPluginWindow();
    void closeHostedPluginWindow();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(DSPJuceAudioProcessorEditor)
};