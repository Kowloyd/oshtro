// =============================================================================
//  OSHTRO — PluginEditor.cpp
// =============================================================================
#include "PluginEditor.h"

#include "Palette.h"

#include <map>

namespace oshtro::gui
{
namespace
{
constexpr int kLegendMargin = 12;   // knob components extend sideways so scale legends are never clipped

VintageKnob::Style styleFor (layout::ControlType t)
{
    switch (t)
    {
        case layout::ControlType::KnobLarge: return VintageKnob::Style::Large;
        case layout::ControlType::KnobSmall: return VintageKnob::Style::Small;
        case layout::ControlType::Selector:  return VintageKnob::Style::Selector;
        case layout::ControlType::KnobMedium:
        case layout::ControlType::ToggleButton:
        case layout::ControlType::LayerSelect: break;
    }
    return VintageKnob::Style::Medium;
}

juce::Rectangle<int> toJuce (const layout::Rect& r) { return { r.x, r.y, r.w, r.h }; }
} // namespace

// =======================================================================================================================
//  FrontPanel
// =======================================================================================================================
FrontPanel::FrontPanel (OshtroProcessor& p) : proc (p)
{
    setSize (layout::kWidth, layout::kHeight);
    addAndMakeVisible (background);
    background.setBounds (getLocalBounds());

    const auto& L = layout::getLayout();

    PresetBar::Callbacks cb;
    cb.step = [this] (int delta)
    {
        auto& pm = proc.getPresets();
        const int cur = proc.getCurrentPresetIndex();
        proc.loadPreset (delta > 0 ? pm.nextIndex (cur) : pm.previousIndex (cur));
        refreshPresetDisplay();
    };
    cb.browse = [this] (juce::Component& anchor) { browsePresets (anchor); };
    cb.save = [this] { savePresetDialog(); };
    cb.rename = [this] { renamePresetDialog(); };
    cb.remove = [this] { deletePresetDialog(); };
    presetBar = std::make_unique<PresetBar> (std::move (cb));
    addAndMakeVisible (*presetBar);
    presetBar->setBounds (toJuce (L.presetBar));

    addAndMakeVisible (learnButton);
    learnButton.setBounds (toJuce (L.learnButton).expanded (BacklitButton::kHalo));
    learnButton.setTooltip ("MIDI Learn: switch on, click a knob, move a controller. Right-click a knob to remove its CC.");
    learnButton.onClick = [this]
    {
        if (! learnButton.getToggleState()) proc.getMidiMap().cancelLearn();
        refreshLearnDecorations();
    };

    addAndMakeVisible (midiLamp);
    midiLamp.setBounds (toJuce (L.midiLamp));
    addAndMakeVisible (voiceMeter);
    voiceMeter.setBounds (toJuce (L.voiceMeter));

    buildControls();
    selectLayer (proc.uiSelectedLayer);
    refreshPresetDisplay();
    refreshLearnDecorations();
}

FrontPanel::~FrontPanel()
{
    // attachments must go before the controls they are bound to
    sliderAttachments.clear();
    buttonAttachments.clear();
}

void FrontPanel::buildControls()
{
    for (const auto& s : layout::getLayout().sections)
    {
        for (const auto& c : s.controls)
        {
            if (c.type == layout::ControlType::LayerSelect)
            {
                auto b = std::make_unique<BacklitButton> (c.layerIndex == 0 ? "I" : "II", BacklitButton::Kind::Radio, 1001);
                b->setSubCaption (c.layerIndex == 0 ? "UPPER" : "LOWER");
                b->setBounds (toJuce (c.knob).expanded (BacklitButton::kHalo));
                b->setTooltip (c.layerIndex == 0 ? "Edit layer I (upper)" : "Edit layer II (lower)");
                const int layer = c.layerIndex;
                b->onClick = [this, layer] { selectLayer (layer); };
                addAndMakeVisible (*b);
                layerButtons[c.layerIndex] = std::move (b);
            }
            else if (c.type == layout::ControlType::ToggleButton)
            {
                addToggle (c);
            }
            else if (s.perLayer)
            {
                addKnob (s, c, 0);
                addKnob (s, c, 1);
            }
            else
            {
                addKnob (s, c, -1);
            }
        }
    }
}

VintageKnob& FrontPanel::addKnob (const layout::Section& s, const layout::Control& c, int layer)
{
    const std::string id = layout::parameterIdFor (s, c, layer < 0 ? 0 : layer);
    const int idx = findParameter (id);
    jassert (idx >= 0);
    const auto& def = parameterDefs()[(size_t) idx];

    KnobEntry e;
    e.paramIndex = idx;
    e.layer = layer;
    e.knob = std::make_unique<VintageKnob> (def, styleFor (c.type), juce::String (c.label));
    auto& knob = *e.knob;

    const auto cell = toJuce (c.bounds);
    knob.setBounds (cell.expanded (kLegendMargin, 0));
    knob.setHitArea (cell.translated (-knob.getX(), -knob.getY()));
    knob.setKnobArea (toJuce (c.knob).translated (-knob.getX(), -knob.getY()));
    knob.onLearnClick = [this] (VintageKnob& k, bool right) { return handleLearnClick (k, right); };
    addAndMakeVisible (knob);

    sliderAttachments.push_back (std::make_unique<SliderAttachment> (proc.getState(), juce::String (id), knob));
    knob.setDoubleClickReturnValue (true, def.defaultValue);

    knobs.push_back (std::move (e));
    return knob;
}

void FrontPanel::addToggle (const layout::Control& c)
{
    const int idx = findParameter (c.param);
    jassert (idx >= 0);
    auto b = std::make_unique<BacklitButton> (juce::String (c.label), BacklitButton::Kind::Toggle);
    b->setBounds (toJuce (c.knob).expanded (BacklitButton::kHalo));
    b->setTooltip (c.param == "mpe"
                       ? juce::String ("MPE: per-note pitch bend (48 st), pressure and timbre (CC74) on channels 2-16; channel 1 = master")
                       : juce::String (parameterDefs()[(size_t) idx].name));
    addAndMakeVisible (*b);
    buttonAttachments.push_back (std::make_unique<ButtonAttachment> (proc.getState(), juce::String (c.param), *b));
    toggles.push_back (std::move (b));
}

void FrontPanel::selectLayer (int layer)
{
    selectedLayer = juce::jlimit (0, 1, layer);
    proc.uiSelectedLayer = selectedLayer;
    for (auto& e : knobs)
        if (e.layer >= 0) e.knob->setVisible (e.layer == selectedLayer);
    for (int l = 0; l < 2; ++l)
        if (layerButtons[l] != nullptr) layerButtons[l]->setToggleState (l == selectedLayer, juce::dontSendNotification);
    background.setSelectedLayer (selectedLayer);
}

// -----------------------------------------------------------------------------------------------------------------------
//  MIDI learn
// -----------------------------------------------------------------------------------------------------------------------
bool FrontPanel::handleLearnClick (VintageKnob& knob, bool rightClick)
{
    if (! learnButton.getToggleState()) return false;
    const int idx = findParameter (knob.getDefinition().id);
    auto& map = proc.getMidiMap();
    if (rightClick) { map.clearParameter (idx); map.cancelLearn(); }
    else map.armLearn (idx);
    refreshLearnDecorations();
    return true;
}

void FrontPanel::refreshLearnDecorations()
{
    const auto& map = proc.getMidiMap();
    const bool learnMode = learnButton.getToggleState();
    const int target = map.getLearnTarget();
    for (auto& e : knobs)
        e.knob->setLearnState (e.paramIndex == target, learnMode ? map.getCCForParameter (e.paramIndex) : -1);
    learnButton.setBlinking (target >= 0);
    anyArmed = target >= 0;
}

// -----------------------------------------------------------------------------------------------------------------------
//  Periodic refresh (60 Hz)
// -----------------------------------------------------------------------------------------------------------------------
void FrontPanel::refresh()
{
    const int activity = proc.getMidiActivity();
    lampLevel = activity != lastMidiActivity ? 1.0f : lampLevel * 0.9f;   // 60 Hz refresh
    lastMidiActivity = activity;
    midiLamp.setBrightness (lampLevel);

    const auto& state = proc.getState();
    const int mode = juce::roundToInt (state.getRawParameterValue ("voice_mode")->load());
    const int poly = juce::roundToInt (state.getRawParameterValue ("voices")->load());
    voiceMeter.setVoices (proc.getActiveVoices(), mode == 1 ? 1 : poly);

    const int target = proc.getMidiMap().getLearnTarget();
    if (target != lastLearnTarget)
    {
        refreshLearnDecorations();   // a CC arrived and completed the learn, or learn was (re)armed
        lastLearnTarget = target;
    }
    if (anyArmed)
        for (auto& e : knobs)
            if (e.paramIndex == target) e.knob->repaint();   // pulsing ring

    for (auto& e : knobs)
        if (e.knob->isVisible()) e.knob->animate();

    refreshPresetDisplay();
}

// -----------------------------------------------------------------------------------------------------------------------
//  Presets
// -----------------------------------------------------------------------------------------------------------------------
void FrontPanel::refreshPresetDisplay()
{
    presetBar->setPreset (proc.getCurrentPresetName(), proc.getCurrentPresetCategory(), proc.isCurrentPresetFactory(),
                          proc.isPresetModified());
}

void FrontPanel::browsePresets (juce::Component& anchor)
{
    auto& pm = proc.getPresets();
    pm.rescan();
    const auto& list = pm.getPresets();

    juce::PopupMenu menu;
    std::map<std::string, juce::PopupMenu> byCategory;
    std::vector<std::string> order;
    for (size_t i = 0; i < list.size(); ++i)
    {
        const auto& info = list[i];
        const auto key = info.category + (info.isFactory ? "" : " (User)");
        if (byCategory.find (key) == byCategory.end()) order.push_back (key);
        byCategory[key].addItem (static_cast<int> (i) + 1, juce::String (info.name), true,
                                 static_cast<int> (i) == proc.getCurrentPresetIndex());
    }
    menu.addSectionHeader ("PRESETS");
    for (const auto& key : order) menu.addSubMenu (juce::String (key), byCategory[key]);

    juce::Component::SafePointer<FrontPanel> safe (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&anchor),
                        [safe] (int result)
                        {
                            if (safe == nullptr || result <= 0) return;
                            safe->proc.loadPreset (result - 1);
                            safe->refreshPresetDisplay();
                        });
}

namespace
{
/** Runs an AlertWindow asynchronously and hands the window to `onResult` before deleting it. */
void runDialog (std::unique_ptr<juce::AlertWindow> window, std::function<void (int, juce::AlertWindow&)> onResult)
{
    auto* w = window.release();
    w->enterModalState (true, juce::ModalCallbackFunction::create ([w, onResult] (int result)
    {
        std::unique_ptr<juce::AlertWindow> owner (w);   // deleted when this callback returns
        if (onResult) onResult (result, *w);
    }), false);
}

void showError (const juce::String& message)
{
    juce::AlertWindow::showMessageBoxAsync (juce::MessageBoxIconType::WarningIcon, "OSHTRO", message);
}
} // namespace

void FrontPanel::savePresetDialog()
{
    auto w = std::make_unique<juce::AlertWindow> ("SAVE PRESET", "Stores the complete state: both layers and all global sections.",
                                                  juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    const bool factory = proc.isCurrentPresetFactory();
    w->addTextEditor ("name", factory ? proc.getCurrentPresetName() + " Copy" : proc.getCurrentPresetName(), "Name");
    w->addTextEditor ("category", proc.getCurrentPresetCategory(), "Category");
    w->addButton ("SAVE", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<FrontPanel> safe (this);
    runDialog (std::move (w), [safe] (int result, juce::AlertWindow& aw)
    {
        if (safe == nullptr || result != 1) return;
        juce::String error;
        if (! safe->proc.savePreset (aw.getTextEditorContents ("name"), aw.getTextEditorContents ("category"), error))
            showError (error);
        safe->refreshPresetDisplay();
    });
}

void FrontPanel::renamePresetDialog()
{
    if (proc.isCurrentPresetFactory() || proc.getCurrentPresetIndex() < 0) { showError ("Factory presets cannot be renamed."); return; }
    auto w = std::make_unique<juce::AlertWindow> ("RENAME PRESET", juce::String(), juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addTextEditor ("name", proc.getCurrentPresetName(), "New name");
    w->addButton ("RENAME", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<FrontPanel> safe (this);
    runDialog (std::move (w), [safe] (int result, juce::AlertWindow& aw)
    {
        if (safe == nullptr || result != 1) return;
        juce::String error;
        if (! safe->proc.renameCurrentPreset (aw.getTextEditorContents ("name"), error)) showError (error);
        safe->refreshPresetDisplay();
    });
}

void FrontPanel::deletePresetDialog()
{
    if (proc.isCurrentPresetFactory() || proc.getCurrentPresetIndex() < 0) { showError ("Factory presets cannot be deleted."); return; }
    auto w = std::make_unique<juce::AlertWindow> ("DELETE PRESET",
                                                  "Delete \"" + proc.getCurrentPresetName() + "\" from disk? This cannot be undone.",
                                                  juce::MessageBoxIconType::WarningIcon, this);
    w->setLookAndFeel (&getLookAndFeel());
    w->addButton ("DELETE", 1);
    w->addButton ("CANCEL", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    juce::Component::SafePointer<FrontPanel> safe (this);
    runDialog (std::move (w), [safe] (int result, juce::AlertWindow&)
    {
        if (safe == nullptr || result != 1) return;
        juce::String error;
        if (! safe->proc.deleteCurrentPreset (error)) showError (error);
        safe->refreshPresetDisplay();
    });
}

// =======================================================================================================================
//  OshtroEditor
// =======================================================================================================================
OshtroEditor::OshtroEditor (OshtroProcessor& p) : juce::AudioProcessorEditor (&p), proc (p)
{
    setLookAndFeel (&lookAndFeel);
    panel = std::make_unique<FrontPanel> (proc);
    addAndMakeVisible (*panel);

    setResizable (true, true);
    setResizeLimits (layout::kWidth * 7 / 10, layout::kHeight * 7 / 10, layout::kWidth * 2, layout::kHeight * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio (static_cast<double> (layout::kWidth) / static_cast<double> (layout::kHeight));
    setSize (layout::kWidth, layout::kHeight);
    startTimerHz (60);
}

OshtroEditor::~OshtroEditor()
{
    stopTimer();
    panel.reset();
    setLookAndFeel (nullptr);
}

void OshtroEditor::paint (juce::Graphics& g)
{
    g.fillAll (palette::background);
}

void OshtroEditor::resized()
{
    const float scale = static_cast<float> (getWidth()) / static_cast<float> (layout::kWidth);
    panel->setBounds (0, 0, layout::kWidth, layout::kHeight);
    panel->setTransform (juce::AffineTransform::scale (scale));
}

void OshtroEditor::timerCallback()
{
    panel->refresh();
}

} // namespace oshtro::gui
