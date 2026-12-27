#pragma once
#include "PluginProcessor.h"
#include "UI/WM.h"

class RockMachineEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit RockMachineEditor (RockMachineProcessor&);
    ~RockMachineEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
public:
    void refreshNow() { timerCallback(); }
private:
    void showPresetMenu();
    void stepPreset (int d);
    void savePreset();
    void loadPresetFile();

    struct Content : public juce::Component
    {
        explicit Content (RockMachineEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override;
        RockMachineEditor& ed;
    };

    RockMachineProcessor& proc;
    juce::Image bg;
    Content content { *this };
    wmui::ValuePopup popup;
    std::vector<std::unique_ptr<wmui::Pot>> pots;
    wmui::ModeKnob modeKnob;
    wmui::Toggle blend;
    void showModeMenu();
    std::vector<std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment>> atts;
    wmui::Led led;
    wmui::Footswitch foot;
    wmui::Button prev { "<" }, next { ">" }, name { "" }, save { "SAVE" }, gateBtn { "" };
    std::unique_ptr<wmui::Trim> inTrim, outTrim, gateTrim;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::TooltipWindow tips { this, 700 };
    juce::String shownPreset;
    float shownState[3] { -1e9f, -1e9f, -1e9f };
    int shownGate = -1;
    float ledLevel = -1.0f;
    juce::LookAndFeel_V4 menuLaf;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (RockMachineEditor)
};
