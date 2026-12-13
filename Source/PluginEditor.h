#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"
#include "Look.h"

// The whole interface at a fixed base size; the editor scales it.
class TameView : public juce::Component, private juce::Timer
{
public:
    explicit TameView (TameProcessor&);
    ~TameView() override;
    static constexpr int baseW = 980, baseH = 524;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    using SliderAtt = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAtt = juce::AudioProcessorValueTreeState::ButtonAttachment;

    struct Knob
    {
        juce::Slider slider { juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::NoTextBox };
        std::unique_ptr<SliderAtt> att;
        juce::String paramId, title;
    };

    void timerCallback() override;
    void setupKnob (Knob&, const juce::String& paramId, const juce::String& title, const juce::String& tip);
    void setParam (const juce::String& id, float value);
    float param (const juce::String& id) const;
    juce::String paramText (const juce::String& id) const;

    void drawPanel (juce::Graphics&, juce::Rectangle<int>, const juce::String& title);
    void drawKnobCaption (juce::Graphics&, const Knob&, int titleSize, int valueSize);
    void drawAnalysis (juce::Graphics&, juce::Rectangle<int> display);
    float response (float f, float grDb) const;

    TameProcessor& proc;
    HardwareLookAndFeel lnf;

    Knob thrKnob, freqKnob, attKnob;

    juce::ComboBox presetBox;
    juce::TextButton abBtn[2], copyBtn, bypassBtn { "Bypass" }, shapeBtn[2], stereoBtn[3];
    juce::ToggleButton tipsBtn, deltaBtn;
    std::unique_ptr<ButtonAtt> tipsAtt, deltaAtt, bypassAtt;
    std::unique_ptr<juce::TooltipWindow> tooltipWindow;

    juce::Rectangle<int> limPanel, anaPanel, optPanel, display, shapeCol, stereoCol, outCol, maxRect;

    // smoothed values for display
    float grA = 0, grB = 0, hfLevel = -100;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (TameView)
};

// Resizable editor: keeps the aspect ratio and scales the view.
class TameEditor : public juce::AudioProcessorEditor
{
public:
    explicit TameEditor (TameProcessor& p) : AudioProcessorEditor (&p), proc (p), view (p)
    {
        const float scale = juce::jlimit (0.6f, 1.6f, proc.uiScale);
        addAndMakeVisible (view);
        setResizable (true, true);
        setResizeLimits ((int) (TameView::baseW * 0.6f), (int) (TameView::baseH * 0.6f),
                         (int) (TameView::baseW * 1.6f), (int) (TameView::baseH * 1.6f));
        if (auto* c = getConstrainer()) c->setFixedAspectRatio ((double) TameView::baseW / TameView::baseH);
        setSize ((int) std::round (TameView::baseW * scale), (int) std::round (TameView::baseH * scale));
        ready = true;
    }

    void resized() override
    {
        const float s = (float) getWidth() / (float) TameView::baseW;
        view.setTransform (juce::AffineTransform::scale (s));
        if (ready) proc.uiScale = s;
    }

    bool ready = false;
    TameProcessor& proc;
    TameView view;
};
