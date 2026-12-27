#include "PluginEditor.h"
#include "Presets.h"

juce::AudioProcessorEditor* RockMachineProcessor::createEditor() { return new RockMachineEditor (*this); }

namespace
{
constexpr float barY0 = 8.0f, barY1 = 56.0f, bx0 = 92.0f, bx1 = 612.0f;
constexpr float totalH = lay::H + wmui::kTop + wmui::kFoot;
}

RockMachineEditor::RockMachineEditor (RockMachineProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p)
{
    bg = skin::image ("wm_bg.jpg");
    menuLaf.setColourScheme (juce::LookAndFeel_V4::getMidnightColourScheme());
    menuLaf.setColour (juce::PopupMenu::backgroundColourId, juce::Colour (0xff161514));
    menuLaf.setColour (juce::PopupMenu::highlightedBackgroundColourId, juce::Colour (0xff6a3fa0));
    menuLaf.setColour (juce::PopupMenu::textColourId, wmui::ink);
    tips.setLookAndFeel (&menuLaf);

    content.setSize ((int) lay::W, (int) totalH);
    addAndMakeVisible (content);

    const char* names[4] = { "RATE", "WIDTH", "TUNE", "FEEDBACK" };
    const int ids[4] = { P::rate, P::width, P::tune, P::feedback };
    const char* tipsTxt[4] = { "RATE: sweep speed (no effect in FILTER MATRIX and DOUBLE TRACK)",
                               "WIDTH: how far the sweep goes (and the TUNE range in FILTER MATRIX)",
                               "TUNE / DELAY: delay time or comb position - reversed like the original: fully clockwise = shortest",
                               "FEEDBACK: intensity / number of repeats. Fully up it can squeal or roar (normal, back it off)" };
    for (int i = 0; i < 4; ++i)
    {
        auto k = std::make_unique<wmui::Pot> (i, names[i], popup);
        content.addAndMakeVisible (*k);
        atts.push_back (std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, P::idStr (ids[i]), *k));
        auto* prm = proc.apvts.getParameter (P::idStr (ids[i]));
        k->setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
        k->setTooltip (tipsTxt[i]);
        pots.push_back (std::move (k));
    }
    modeKnob.get = [this] { return juce::roundToInt (proc.param (P::mode)); };
    modeKnob.set = [this] (int m) { wmui::Param { proc, P::mode }.set ((float) m); };
    modeKnob.onMenu = [this] { showModeMenu(); };
    modeKnob.setTooltip ("MODE: FILTER MATRIX / FLANGE / CHORUS / DOUBLE TRACK (click = next, drag or wheel, right-click = list)");
    content.addAndMakeVisible (modeKnob);
    blend.get = [this] { return proc.param (P::blend) > 0.5f; };
    blend.set = [this] (bool v) { wmui::Param { proc, P::blend }.set (v ? 1.0f : 0.0f); };
    blend.setTooltip ("BLEND: up = dry + effect mixed, down = effect only (pure vibrato in CHORUS)");
    content.addAndMakeVisible (blend);
    content.addAndMakeVisible (foot);
    foot.onPress = [this] { wmui::Param { proc, P::on }.set (proc.param (P::on) > 0.5f ? 0.0f : 1.0f); };
    content.addAndMakeVisible (led);

    // header: presets
    const int bh = (int) (barY1 - barY0) - 8;
    prev.setBounds ((int) bx0 + 6, (int) barY0 + 4, 30, bh);
    next.setBounds ((int) bx0 + 36, (int) barY0 + 4, 30, bh);
    name.setBounds ((int) bx0 + 68, (int) barY0 + 4, 300, bh);
    save.setBounds ((int) bx1 - 72, (int) barY0 + 4, 64, bh);
    name.just = juce::Justification::centredLeft; name.size = 21.0f;
    prev.onClick = [this] { stepPreset (-1); };
    next.onClick = [this] { stepPreset (1); };
    name.onClick = [this] { showPresetMenu(); };
    save.onClick = [this] { savePreset(); };
    prev.setTooltip ("Previous preset"); next.setTooltip ("Next preset");
    name.setTooltip ("Presets: factory, yours, save, load");
    save.setTooltip ("Save your settings as a preset");
    for (auto* b : { &prev, &next, &name, &save }) content.addAndMakeVisible (*b);

    // footer: input, noise gate (on/off + threshold), output
    const int fy = (int) (lay::H + wmui::kTop) + 16;
    inTrim  = std::make_unique<wmui::Trim> (wmui::Param { proc, P::inGain }, "INPUT");
    outTrim = std::make_unique<wmui::Trim> (wmui::Param { proc, P::outGain }, "OUTPUT");
    gateTrim = std::make_unique<wmui::Trim> (wmui::Param { proc, P::gate }, "GATE", true);
    inTrim->setBounds (14, fy, 160, 42);
    gateBtn.setBounds (186, fy, 92, 42);
    gateTrim->setBounds (282, fy, 230, 42);
    outTrim->setBounds ((int) lay::W - 174, fy, 160, 42);
    gateBtn.size = 18.0f;
    gateBtn.onClick = [this] { wmui::Param { proc, P::gateOn }.set (proc.param (P::gateOn) > 0.5f ? 0.0f : 1.0f); };
    gateBtn.setTooltip ("Noise gate on / off (cuts the hiss between notes)");
    inTrim->setTooltip ("Input gain (drag, double-click = 0 dB)");
    outTrim->setTooltip ("Output gain (drag, double-click = 0 dB)");
    gateTrim->setTooltip ("Noise gate threshold (drag, double-click = -62 dB). Raise it if you hear hiss between notes.");
    content.addAndMakeVisible (*inTrim); content.addAndMakeVisible (*outTrim);
    content.addAndMakeVisible (*gateTrim); content.addAndMakeVisible (gateBtn);
    content.addChildComponent (popup);

    setResizable (true, true);
    const double ratio = lay::W / totalH;
    getConstrainer()->setFixedAspectRatio (ratio);
    setResizeLimits ((int) (lay::W * 0.5f), (int) (totalH * 0.5f), (int) (lay::W * 1.6f), (int) (totalH * 1.6f));
    const int h = juce::jlimit ((int) (totalH * 0.5f), (int) (totalH * 0.85f),
                                (int) ((juce::Desktop::getInstance().getDisplays().getPrimaryDisplay() != nullptr
                                        ? juce::Desktop::getInstance().getDisplays().getPrimaryDisplay()->userArea.getHeight() : 1000) * 0.82));
    setSize ((int) std::round (h * ratio), h);
    timerCallback();
    startTimerHz (30);
}

RockMachineEditor::~RockMachineEditor()
{
    tips.setLookAndFeel (nullptr);
    stopTimer();
}

void RockMachineEditor::paint (juce::Graphics& g) { g.fillAll (juce::Colours::black); }

void RockMachineEditor::resized()
{
    const float s = (float) getHeight() / totalH;
    content.setTransform (juce::AffineTransform::scale (s));
}

void RockMachineEditor::Content::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0b0b0b));
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    g.drawImage (ed.bg, juce::Rectangle<float> (0.0f, wmui::kTop, lay::W, lay::H));
    // soft fade of the floor into the header / footer strips
    g.setGradientFill (juce::ColourGradient (juce::Colour (0xff0b0b0b), 0.0f, wmui::kTop, juce::Colour (0x000b0b0b), 0.0f, wmui::kTop + 26.0f, false));
    g.fillRect (0.0f, wmui::kTop, lay::W, 26.0f);
    g.setGradientFill (juce::ColourGradient (juce::Colour (0x000b0b0b), 0.0f, wmui::kTop + lay::H - 26.0f, juce::Colour (0xff0b0b0b), 0.0f, wmui::kTop + lay::H, false));
    g.fillRect (0.0f, wmui::kTop + lay::H - 26.0f, lay::W, 26.0f);
    wmui::gaffer (g, { bx0, barY0, bx1 - bx0, barY1 - barY0 }, 1.3f);
    g.setColour (juce::Colours::white.withAlpha (0.12f));
    g.drawVerticalLine ((int) bx1 - 78, barY0 + 10.0f, barY1 - 10.0f);
    const float fy = lay::H + wmui::kTop + 14.0f;
    wmui::gaffer (g, { 182.0f, fy, 334.0f, 46.0f }, 2.1f);
}

void RockMachineEditor::timerCallback()
{
    const float target = proc.param (P::on) > 0.5f ? 1.0f : 0.0f;
    const float l = ledLevel < 0.0f ? target : ledLevel + (target - ledLevel) * 0.6f;
    if (std::abs (l - ledLevel) > 0.002f) { ledLevel = l; led.level = l; led.repaint(); }
    const auto nm = proc.getPresetName();
    if (nm != shownPreset) { shownPreset = nm; name.text = nm.toUpperCase(); name.repaint(); }
    const int gt = proc.param (P::gateOn) > 0.5f ? 1 : 0;
    if (gt != shownGate) { shownGate = gt; gateBtn.text = gt ? "GATE ON" : "GATE OFF"; gateBtn.repaint(); gateTrim->setAlpha (gt ? 1.0f : 0.45f); }
    // repaint only what changed (host automation, presets): nothing is redrawn while the pedal just sits there
    modeKnob.refresh();
    blend.refresh();
    const float st[3] { proc.param (P::inGain), proc.param (P::outGain), proc.param (P::gate) };
    if (st[0] != shownState[0]) inTrim->repaint();
    if (st[1] != shownState[1]) outTrim->repaint();
    if (st[2] != shownState[2]) gateTrim->repaint();
    std::copy (st, st + 3, shownState);
}

void RockMachineEditor::showModeMenu()
{
    juce::PopupMenu m;
    m.setLookAndFeel (&menuLaf);
    const int cur = juce::roundToInt (proc.param (P::mode));
    for (int i = 0; i < 4; ++i) m.addItem (i + 1, Choices::modes[i].toUpperCase(), true, i == cur);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&modeKnob), [this] (int r) { if (r > 0) wmui::Param { proc, P::mode }.set ((float) (r - 1)); });
}

// ---- presets ------------------------------------------------------------------------
void RockMachineEditor::stepPreset (int d)
{
    const int nf = (int) getFactoryPresets().size();
    auto user = proc.userPresets();
    const int n = nf + user.size();
    int cur = proc.getCurrentProgram();
    if (proc.currentUserPreset().existsAsFile())
        cur = nf + user.indexOf (proc.currentUserPreset());
    cur = ((cur + d) % n + n) % n;
    if (cur < nf) proc.setCurrentProgram (cur);
    else proc.loadPresetFromFile (user[cur - nf]);
}

void RockMachineEditor::showPresetMenu()
{
    juce::PopupMenu m, mine;
    m.setLookAndFeel (&menuLaf);
    m.addSectionHeader ("FACTORY");
    const auto& presets = getFactoryPresets();
    const bool userActive = proc.currentUserPreset().existsAsFile();
    for (int i = 0; i < (int) presets.size(); ++i)
        m.addItem (i + 1, presets[(size_t) i].name, true, ! userActive && i == proc.getCurrentProgram());
    auto user = proc.userPresets();
    m.addSeparator();
    m.addSectionHeader ("MY PRESETS");
    if (user.isEmpty()) m.addItem (-1, "(none yet - use SAVE)", false);
    for (int i = 0; i < user.size(); ++i)
        m.addItem (500 + i, user[i].getFileNameWithoutExtension(), true, user[i] == proc.currentUserPreset());
    m.addSeparator();
    m.addItem (1000, "Save preset...");
    m.addItem (1001, "Load preset file...");
    m.addItem (1002, "Open presets folder");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&name).withMinimumWidth (260), [this, user] (int r)
    {
        if (r <= 0) return;
        if (r < 500) proc.setCurrentProgram (r - 1);
        else if (r < 1000) { if (r - 500 < user.size()) proc.loadPresetFromFile (user[r - 500]); }
        else if (r == 1000) savePreset();
        else if (r == 1001) loadPresetFile();
        else RockMachineProcessor::userPresetFolder().startAsProcess();
    });
}

void RockMachineEditor::savePreset()
{
    auto dir = RockMachineProcessor::userPresetFolder();
    chooser = std::make_unique<juce::FileChooser> ("Save preset", dir.getChildFile (proc.getPresetName()).withFileExtension ("wmpreset"), "*.wmpreset");
    chooser->launchAsync (juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles | juce::FileBrowserComponent::warnAboutOverwriting,
                          [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f == juce::File()) return;
        f = f.withFileExtension ("wmpreset");
        if (proc.savePresetToFile (f)) proc.loadPresetFromFile (f);
    });
}

void RockMachineEditor::loadPresetFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Load preset", RockMachineProcessor::userPresetFolder(), "*.wmpreset");
    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles, [this] (const juce::FileChooser& fc)
    {
        auto f = fc.getResult();
        if (f.existsAsFile()) proc.loadPresetFromFile (f);
    });
}

