#include "PluginEditor.h"

namespace
{
juce::String fr (const char* s) { return juce::String::fromUTF8 (s); }

juce::String num (float v, int decimals, bool plus = false)
{
    if (std::abs (v) < 0.5f * std::pow (10.0f, (float) -decimals)) v = 0.0f;
    auto s = juce::String (std::abs (v), decimals).replaceCharacter ('.', ',');
    if (v < 0) return fr ("\xe2\x88\x92") + s;
    return (plus && v > 0 ? "+" : "") + s;
}

const char* shapeName[2] = { "shelf", "cloche" };
const char* shapeText[2] = {
    "Shelf. Baisse tout ce qui est au-dessus de la fréquence, en pente douce (1er ordre) : pas de bosse ni de creux autour de la fréquence. "
    "Le choix naturel pour calmer des aigus fatigants dans l'ensemble.",
    "Cloche. Ne baisse qu'une zone autour de la fréquence (une octave environ). Pour des sibilantes ou une zone dure précise, "
    "en laissant l'air au-dessus intact."
};
const char* stereoName[3] = { "lié", "m/s", "side seul" };
const char* stereoText[3] = {
    "Lié. Une seule réduction pour les deux canaux, détectée sur la moyenne des deux : l'image stéréo ne bouge pas, "
    "et un élément placé d'un seul côté ne fait pas tout baisser.",
    "M/S. Le centre et les côtés sont traités séparément, chacun avec sa propre détection.",
    "Side seul. Seuls les aigus des côtés sont réduits, le centre reste intact. Utile pour le vinyle : "
    "les aigus stéréo sont les plus difficiles à graver."
};
}

TameView::TameView (TameProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);

    setupKnob (thrKnob, "threshold", "seuil",
               fr ("Niveau des aigus au-delà duquel Tame commence à les réduire. Règle-le pour que la réduction reste "
                   "autour de 0 à 1 dB la plupart du temps et monte seulement sur les passages fatigants. "
                   "L'écoute Delta aide à vérifier qu'on ne touche qu'aux sons voulus."));
    setupKnob (freqKnob, "freq", fr ("fréquence"),
               fr ("Fréquence à partir de laquelle (Shelf) ou autour de laquelle (Cloche) les aigus sont détectés et réduits. "
                   "5 à 8 kHz pour les sibilantes, 8 à 12 kHz pour les hats et les cymbales."));
    setupKnob (attKnob, "attack", "attaque",
               fr ("En positif : délai avant que la réduction s'applique. L'attaque des sons passe intacte et seul leur sustain "
                   "est baissé ; les gros excès (plus de 4 dB) sont quand même attrapés tout de suite. "
                   "À 0 : réaction immédiate. En négatif : anticipation, la réduction tombe avant le son "
                   "(ajoute autant de latence, compensée par le séquenceur)."));

    setupKnob (maxKnob, "maxgr", fr ("réduction max"),
               fr ("Réduction maximale : quoi qu'il arrive, les aigus ne baissent jamais de plus que cette valeur. "
                   "2 à 3 dB sur un master, davantage sur une voix ou une piste seule."));

    // header
    presetBox.addItemList (TameProcessor::presetNames(), 1);
    presetBox.setTextWhenNothingSelected ("Presets");
    presetBox.setTooltip (fr ("Presets d'usine : points de départ. Tips et Bypass sont conservés."));
    presetBox.onChange = [this]
    {
        const int id = presetBox.getSelectedId();
        if (id > 0) proc.applyPreset (id - 1);
        presetBox.setSelectedId (0, juce::dontSendNotification);
    };
    addAndMakeVisible (presetBox);

    for (int s = 0; s < 2; ++s)
    {
        abBtn[s].setButtonText (s == 0 ? "a" : "b");
        abBtn[s].setTooltip (fr ("Comparateur A/B : deux mémoires de réglages. Le réglage en cours est mémorisé quand tu bascules."));
        abBtn[s].onClick = [this, s] { proc.selectAB (s); };
        addAndMakeVisible (abBtn[s]);
    }
    copyBtn.setButtonText (fr ("a \xe2\x86\x92 b"));
    copyBtn.setTooltip (fr ("Copie le réglage en cours dans l'autre mémoire."));
    copyBtn.onClick = [this] { proc.copyToOtherSlot(); };
    addAndMakeVisible (copyBtn);

    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, ui::deep);
    bypassBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    bypassBtn.setTooltip (fr ("Bypass : signal d'origine, latence compensée et sans clic."));
    addAndMakeVisible (bypassBtn);
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, "bypass", bypassBtn);

    tipsBtn.setButtonText ("tips");
    tipsBtn.setTooltip (fr ("Affiche les info-bulles."));
    addAndMakeVisible (tipsBtn);
    tipsAtt = std::make_unique<ButtonAtt> (proc.apvts, "tips", tipsBtn);

    for (int i = 0; i < 2; ++i)
    {
        shapeBtn[i].setButtonText (shapeName[i]);
        shapeBtn[i].setTooltip (fr (shapeText[i]));
        shapeBtn[i].onClick = [this, i] { setParam ("shape", (float) i); };
        shapeBtn[i].getProperties().set ("seg", true);
        addAndMakeVisible (shapeBtn[i]);
    }
    for (int i = 0; i < 3; ++i)
    {
        stereoBtn[i].setButtonText (fr (stereoName[i]));
        stereoBtn[i].setTooltip (fr (stereoText[i]));
        stereoBtn[i].onClick = [this, i] { setParam ("stereo", (float) i); };
        stereoBtn[i].getProperties().set ("seg", true);
        addAndMakeVisible (stereoBtn[i]);
    }

    deltaBtn.setButtonText ("delta");
    deltaBtn.setTooltip (fr ("N'écoute que ce que Tame retire. Doit ressembler à des queues de sibilantes et de cymbales, "
                             "sans attaques franches ni musique reconnaissable."));
    addAndMakeVisible (deltaBtn);
    deltaAtt = std::make_unique<ButtonAtt> (proc.apvts, "delta", deltaBtn);

    bypassBtn.setButtonText ("bypass");
    setOpaque (true);
    setSize (baseW, baseH);
    startTimerHz (30);
}

TameView::~TameView()
{
    stopTimer();
    tooltipWindow.reset();
    setLookAndFeel (nullptr);
}

void TameView::setupKnob (Knob& k, const juce::String& paramId, const juce::String& title, const juce::String& tip)
{
    k.paramId = paramId; k.title = title;
    k.slider.setRotaryParameters (juce::MathConstants<float>::pi * -0.75f, juce::MathConstants<float>::pi * 0.75f, true);
    k.slider.setTooltip (tip);
    k.slider.setMouseDragSensitivity (220);
    k.slider.setVelocityBasedMode (false);
    addAndMakeVisible (k.slider);
    k.att = std::make_unique<SliderAtt> (proc.apvts, paramId, k.slider);
    if (auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.apvts.getParameter (paramId)))
        k.slider.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.slider.onValueChange = [this] { repaint(); };
}

void TameView::setParam (const juce::String& id, float value)
{
    if (auto* prm = proc.apvts.getParameter (id))
    {
        prm->beginChangeGesture();
        prm->setValueNotifyingHost (prm->convertTo0to1 (value));
        prm->endChangeGesture();
    }
}

float TameView::param (const juce::String& id) const { return proc.apvts.getRawParameterValue (id)->load(); }

juce::String TameView::paramText (const juce::String& id) const
{
    if (auto* prm = proc.apvts.getParameter (id)) return prm->getCurrentValueAsText();
    return {};
}

void TameView::resized()
{
    // ---- top bar: the preset menu takes the width left by the buttons
    const int hy = 14, hh = 30, gap = 6;
    auto bar = juce::Rectangle<int> (16, hy, baseW - 32, hh);
    auto left  = [&] (juce::Component& c, int w) { c.setBounds (bar.removeFromLeft (w)); bar.removeFromLeft (gap); };
    auto right = [&] (juce::Component& c, int w) { c.setBounds (bar.removeFromRight (w)); bar.removeFromRight (gap); };
    left (abBtn[0], 34); left (abBtn[1], 34); left (copyBtn, 62);
    right (bypassBtn, 70); right (tipsBtn, 49);
    presetBox.setBounds (bar);

    // ---- knobs: centre and cap radius
    auto knob = [] (Knob& k, int cx, int cy, int R)
    {
        const int s = juce::roundToInt ((float) R * ui::knobSpan);
        k.slider.setBounds (cx - s / 2, cy - s / 2, s, s);
        k.radius = R;
    };
    knob (thrKnob, 134, 262, 60);
    knob (freqKnob, 290, 150, 27);
    knob (attKnob, 398, 150, 27);
    knob (maxKnob, 344, 300, 27);

    grPanel = { 486, 62, 236, 314 };
    maxRect = { 626, 322, 90, 46 };

    // ---- segments
    auto segment = [] (juce::TextButton* b, std::initializer_list<int> widths, int x, juce::Rectangle<int>& track)
    {
        track = { x, 422, 0, 30 };
        for (int w : widths) { b++->setBounds (track.getRight(), track.getY(), w, track.getHeight()); track.setWidth (track.getWidth() + w); }
    };
    segment (shapeBtn, { 58, 66 }, 24, shapeTrack);
    segment (stereoBtn, { 42, 48, 82 }, 322, stereoTrack);
    outTrack = { 666, 422, 58, 30 };
    deltaBtn.setBounds (outTrack);
}

void TameView::timerCallback()
{
    const int shp = juce::jlimit (0, 1, (int) param ("shape")), st = juce::jlimit (0, 2, (int) param ("stereo"));
    for (int i = 0; i < 2; ++i) shapeBtn[i].setToggleState (i == shp, juce::dontSendNotification);
    for (int i = 0; i < 3; ++i) stereoBtn[i].setToggleState (i == st, juce::dontSendNotification);
    abBtn[0].setToggleState (proc.currentAB == 0, juce::dontSendNotification);
    abBtn[1].setToggleState (proc.currentAB == 1, juce::dontSendNotification);

    const bool tips = param ("tips") > 0.5f;
    if (tips && tooltipWindow == nullptr) tooltipWindow = std::make_unique<juce::TooltipWindow> (this, 600);
    else if (! tips && tooltipWindow != nullptr) tooltipWindow.reset();

    // fast rise, ~0.3 s fall: readable without hiding short events
    auto follow = [] (float& v, float target) { v = target > v ? target : v + 0.2f * (target - v); };
    follow (grA, proc.engine.grA.load());
    follow (grB, proc.engine.grB.load());

    juce::int64 state = 0;
    for (int v : { juce::roundToInt (grA * 10), juce::roundToInt (grB * 10), juce::roundToInt (proc.engine.grMaxDb.load() * 10),
                   st, proc.getLatencySamples() })
        state = state * 1000003 + v;
    if (state != meterState) { meterState = state; repaint (grPanel); }
}

void TameView::mouseDown (const juce::MouseEvent& e)
{
    if (maxRect.contains (e.getPosition())) proc.engine.resetMax = true;   // the held maximum
}

// ---------------------------------------------------------------- painting
void TameView::drawKnobCaption (juce::Graphics& g, const Knob& k)
{
    using namespace juce;
    const auto c = k.slider.getBounds().getCentre();
    const float R = (float) k.radius;
    const bool big = R > 40.0f;
    g.setColour (ui::ink);
    g.setFont (ui::font (big ? 16.0f : 14.0f, 2));
    g.drawText (k.title, Rectangle<int> (c.x - 70, c.y - roundToInt (R * 1.4f) - 26, 140, 20), Justification::centred, false);

    const Rectangle<int> box (c.x - 46, c.y + roundToInt (R * 1.12f) + 6, 92, 26);
    g.setColour (ui::field);
    g.fillRoundedRectangle (box.toFloat(), 6.0f);
    g.setColour (ui::ink);
    g.setFont (ui::font (big ? 17.0f : 14.0f, 2));
    g.drawText (paramText (k.paramId), box, Justification::centred, false);
}

void TameView::drawSegment (juce::Graphics& g, juce::Rectangle<int> track, const juce::String& title)
{
    g.setColour (ui::veil);
    if (track != outTrack) g.fillRoundedRectangle (track.toFloat(), (float) track.getHeight() * 0.5f);
    g.setColour (ui::ink);
    g.setFont (ui::font (13.0f, 2));
    g.drawText (title, track.getX() + 4, track.getY() - 23, 120, 18, juce::Justification::centredLeft, false);
}

// Gain reduction meter (what the sound really loses), one LED per dB down to 15 dB, like the LED ladders of
// Maselec units. One column when linked, Mid and Side in M/S, Side alone in Side mode. The held maximum
// stays half lit until it is reset.
void TameView::drawMeter (juce::Graphics& g)
{
    using namespace juce;
    g.setColour (ui::panel);
    g.fillRoundedRectangle (grPanel.toFloat(), 14.0f);

    const int st = (int) param ("stereo");
    const float mx = proc.engine.grMaxDb.load();
    constexpr int numLeds = 15;
    const float now = st == 0 ? grA : st == 1 ? jmax (grA, grB) : grB;

    struct Col { float gr; const char* label; };
    Col cols[2]; int nCols = 0;
    if (st != 2) cols[nCols++] = { grA, st == 1 ? "mid" : "" };
    if (st != 0) cols[nCols++] = { grB, "side" };

    const bool named = st != 0;                                                   // room for the column names
    const float x0 = (float) grPanel.getX() + 40, full = 84.0f, top = (float) grPanel.getY() + (named ? 36.0f : 18.0f);
    const float pitch = ((float) grPanel.getBottom() - 18.0f - 11.0f - top) / (float) (numLeds - 1), ledH = 11.0f;
    const float ledW = nCols == 1 ? full : (full - 8.0f) * 0.5f;

    g.setFont (ui::font (12.0f, 1));
    g.setColour (ui::ink);
    for (int k : { 1, 3, 6, 9, 12, 15 })
        g.drawText (String (k), Rectangle<float> (x0 - 32, top + (float) (k - 1) * pitch - 2, 24, ledH + 4), Justification::centredRight, false);

    for (int c = 0; c < nCols; ++c)
    {
        const float x = x0 + (float) c * (ledW + 8.0f);
        if (named)
        {
            g.setColour (ui::ink);
            g.setFont (ui::font (12.0f, 2));
            g.drawText (cols[c].label, Rectangle<float> (x - 6, top - 21, ledW + 12, 15), Justification::centred, false);
        }
        for (int k = 1; k <= numLeds; ++k)
        {
            const bool lit = cols[c].gr >= (float) k - 0.5f;
            const bool held = ! lit && mx > 0.05f && k == jlimit (1, numLeds, roundToInt (mx));
            g.setColour (lit ? ui::deep : held ? ui::deep.withAlpha (0.5f) : ui::off);
            g.fillRoundedRectangle (x, top + (float) (k - 1) * pitch, ledW, ledH, ledH * 0.5f);
        }
    }

    // readouts
    const int rx = 626, rw = 92;
    auto line = [&] (const String& t, int y, float size, int weight, Colour col)
    {
        g.setColour (col);
        g.setFont (ui::font (size, weight));
        g.drawText (t, rx, y, rw, roundToInt (size * 1.3f), Justification::centredLeft, false);
    };
    line (fr ("instant"), 77, 14.0f, 2, ui::ink);
    line (num (-now, 1), 95, 34.0f, 2, ui::ink);
    line ("dB", 139, 13.0f, 1, ui::ink);
    if (const int lat = proc.getLatencySamples(); lat > 0)                        // only when the attack looks ahead
    {
        const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
        line ("latence", 224, 13.0f, 1, ui::ink);
        line (num ((float) (lat * 1000.0 / sr), 1) + " ms", 241, 16.0f, 2, ui::ink);
    }
    line ("max", 322, 14.0f, 1, ui::deep);
    line (mx > 0.05f ? num (-mx, 1) : String (fr ("\xe2\x80\x93")), 339, 22.0f, 2, ui::deep);
}

void TameView::paint (juce::Graphics& g)
{
    using namespace juce;
    ui::drawBackground (g, getLocalBounds().toFloat());

    g.setColour (ui::deep);
    g.setFont (ui::font (50.0f, 3, -0.02f));
    g.drawText ("tame", 30, 48, 220, 64, Justification::centredLeft, false);
    g.setColour (ui::ink);
    g.setFont (ui::font (13.0f, 1));
    g.drawText ("dietcoke audio", 32, 112, 160, 17, Justification::centredLeft, false);

    for (auto* k : { &thrKnob, &freqKnob, &attKnob, &maxKnob }) drawKnobCaption (g, *k);
    drawMeter (g);
    drawSegment (g, shapeTrack, "forme");
    drawSegment (g, stereoTrack, fr ("stéréo"));
    drawSegment (g, outTrack, fr ("écoute"));
}
