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

const char* shapeName[2] = { "Shelf", "Cloche" };
const char* shapeText[2] = {
    "Shelf. Baisse tout ce qui est au-dessus de la fréquence, en pente douce (1er ordre) : pas de bosse ni de creux autour de la fréquence. "
    "Le choix naturel pour calmer des aigus fatigants dans l'ensemble.",
    "Cloche. Ne baisse qu'une zone autour de la fréquence (une octave environ). Pour des sibilantes ou une zone dure précise, "
    "en laissant l'air au-dessus intact."
};
const char* stereoName[3] = { "Lié", "M/S", "Side seul" };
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

    setupKnob (thrKnob, "threshold", "SEUIL",
               fr ("Niveau des aigus au-delà duquel Tame commence à les réduire. Règle-le pour que la réduction reste "
                   "autour de 0 à 1 dB la plupart du temps et monte seulement sur les passages fatigants. "
                   "L'écoute Delta aide à vérifier qu'on ne touche qu'aux sons voulus."));
    setupKnob (freqKnob, "freq", fr ("FRÉQUENCE"),
               fr ("Fréquence à partir de laquelle (Shelf) ou autour de laquelle (Cloche) les aigus sont détectés et réduits. "
                   "5 à 8 kHz pour les sibilantes, 8 à 12 kHz pour les hats et les cymbales."));
    setupKnob (attKnob, "attack", "ATTAQUE",
               fr ("En positif : délai avant que la réduction s'applique. L'attaque des sons passe intacte et seul leur sustain "
                   "est baissé ; les gros excès (plus de 4 dB) sont quand même attrapés tout de suite. "
                   "À 0 : réaction immédiate. En négatif : anticipation, la réduction tombe avant le son "
                   "(ajoute autant de latence, compensée par le séquenceur)."));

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
        abBtn[s].setButtonText (s == 0 ? "A" : "B");
        abBtn[s].setTooltip (fr ("Comparateur A/B : deux mémoires de réglages. Le réglage en cours est mémorisé quand tu bascules."));
        abBtn[s].onClick = [this, s] { proc.selectAB (s); };
        addAndMakeVisible (abBtn[s]);
    }
    copyBtn.setButtonText (fr ("A \xe2\x86\x92 B"));
    copyBtn.setTooltip (fr ("Copie le réglage en cours dans l'autre mémoire."));
    copyBtn.onClick = [this] { proc.copyToOtherSlot(); };
    addAndMakeVisible (copyBtn);

    bypassBtn.setClickingTogglesState (true);
    bypassBtn.setColour (juce::TextButton::buttonOnColourId, ui::bypassOn);
    bypassBtn.setColour (juce::TextButton::textColourOnId, juce::Colours::white);
    bypassBtn.setTooltip (fr ("Bypass : signal d'origine, latence compensée et sans clic."));
    addAndMakeVisible (bypassBtn);
    bypassAtt = std::make_unique<ButtonAtt> (proc.apvts, "bypass", bypassBtn);

    tipsBtn.setButtonText ("Tips");
    tipsBtn.setTooltip (fr ("Affiche les info-bulles."));
    addAndMakeVisible (tipsBtn);
    tipsAtt = std::make_unique<ButtonAtt> (proc.apvts, "tips", tipsBtn);

    for (int i = 0; i < 2; ++i)
    {
        shapeBtn[i].setButtonText (shapeName[i]);
        shapeBtn[i].setTooltip (fr (shapeText[i]));
        shapeBtn[i].onClick = [this, i] { setParam ("shape", (float) i); };
        addAndMakeVisible (shapeBtn[i]);
    }
    for (int i = 0; i < 3; ++i)
    {
        stereoBtn[i].setButtonText (fr (stereoName[i]));
        stereoBtn[i].setTooltip (fr (stereoText[i]));
        stereoBtn[i].onClick = [this, i] { setParam ("stereo", (float) i); };
        addAndMakeVisible (stereoBtn[i]);
    }

    deltaBtn.setButtonText ("Delta");
    deltaBtn.setTooltip (fr ("N'écoute que ce que Tame retire. Doit ressembler à des queues de sibilantes et de cymbales, "
                             "sans attaques franches ni musique reconnaissable."));
    addAndMakeVisible (deltaBtn);
    deltaAtt = std::make_unique<ButtonAtt> (proc.apvts, "delta", deltaBtn);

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
    // ---- header (right to left)
    const int hy = 14, hh = 28;
    int x = baseW - 20;
    auto place = [&] (juce::Component& c, int w, int gap) { x -= w; c.setBounds (x, hy, w, hh); x -= gap; };
    place (tipsBtn, 54, 12);
    place (bypassBtn, 78, 22);
    place (copyBtn, 58, 8);
    place (abBtn[1], 32, 6);
    place (abBtn[0], 32, 10);
    place (presetBox, 140, 0);

    // ---- panels
    limPanel = { 20, 70, 262, 316 };
    grPanel = { 296, 70, 344, 316 };
    optPanel = { 20, 400, 620, 104 };
    display = { 312, 98, 140, 272 };

    thrKnob.slider.setBounds (151 - 66, 112, 132, 132);
    freqKnob.slider.setBounds (90 - 31, 292, 62, 62);
    attKnob.slider.setBounds (212 - 31, 292, 62, 62);

    shapeCol = { 36, 436, 200, 60 };
    stereoCol = { 272, 436, 300, 60 };
    outCol = { 468, 322, 156, 48 };
    for (int i = 0; i < 2; ++i) shapeBtn[i].setBounds (shapeCol.getX() + i * 100, 456, 96, 28);
    for (int i = 0; i < 3; ++i) stereoBtn[i].setBounds (stereoCol.getX() + i * 100, 456, 96, 28);
    deltaBtn.setBounds (outCol.getX(), outCol.getY() + 20, outCol.getWidth(), 26);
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
    repaint();
}

void TameView::mouseDown (const juce::MouseEvent& e)
{
    if (maxRect.contains (e.getPosition())) proc.engine.resetMax = true;
}

// ---------------------------------------------------------------- painting
void TameView::drawPanel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& title)
{
    auto rf = r.toFloat();
    g.setColour (ui::faceHi.withAlpha (0.55f));
    g.fillRoundedRectangle (rf, 5.0f);
    g.setColour (ui::line.withAlpha (0.75f));
    g.drawRoundedRectangle (rf.reduced (0.5f), 5.0f, 1.0f);
    g.setColour (juce::Colours::white.withAlpha (0.6f));
    g.drawLine (rf.getX() + 5.0f, rf.getY() + 1.5f, rf.getRight() - 5.0f, rf.getY() + 1.5f, 1.0f);
    g.setColour (ui::ink);
    g.setFont (ui::font (12.0f, 3, 0.22f));
    g.drawText (title, r.getX() + 16, r.getY() + 10, 300, 16, juce::Justification::centredLeft);
}

static void caption (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    const auto f = ui::font (9.5f, 3, 0.18f);
    const int w = (int) std::ceil (juce::GlyphArrangement::getStringWidth (f, text));
    g.setColour (ui::sub);
    g.setFont (f);
    g.drawText (text, r.getX(), r.getY(), w + 2, 14, juce::Justification::centredLeft);
    g.setColour (ui::lineSoft);
    g.drawHorizontalLine (r.getY() + 7, (float) (r.getX() + w + 8), (float) r.getRight());
}

void TameView::drawKnobCaption (juce::Graphics& g, const Knob& k, int titleSize, int valueSize)
{
    auto b = k.slider.getBounds();
    g.setColour (ui::sub);
    g.setFont (ui::font ((float) titleSize, 3, 0.13f));
    g.drawText (k.title, b.getCentreX() - 60, b.getY() - titleSize - 6, 120, titleSize + 4, juce::Justification::centred);
    g.setColour (ui::ink);
    g.setFont (ui::font ((float) valueSize, 2));
    g.drawText (paramText (k.paramId), b.getCentreX() - 60, b.getBottom() + 1, 120, valueSize + 6, juce::Justification::centred);
}

// Gain reduction meter, one LED per dB down to 15 dB (the engine's maximum), like the LED ladders of
// Maselec units. One column when linked, Mid and Side in M/S, Side alone in Side mode. The held maximum
// stays outlined until it is reset.
void TameView::drawMeter (juce::Graphics& g)
{
    using namespace juce;
    ui::drawDisplay (g, display.toFloat(), 4.0f);
    const int st = (int) param ("stereo");
    const float mx = proc.engine.grMaxDb.load();
    constexpr int numLeds = 15;
    const float top = (float) display.getY() + 30, pitch = 15.6f, ledH = 9.0f, ledW = 28.0f;

    struct Col { float gr; const char* label; };
    Col cols[2]; int nCols = 0;
    if (st == 0)      cols[nCols++] = { grA, "L+R" };
    else if (st == 1) { cols[nCols++] = { grA, "MID" }; cols[nCols++] = { grB, "SIDE" }; }
    else              cols[nCols++] = { grB, "SIDE" };

    // dB scale
    g.setFont (ui::font (9.0f, 2));
    for (int k : { 1, 3, 6, 9, 12, 15 })
    {
        g.setColour (ui::dispSub);
        g.drawText (String (k), display.getX() + 6, (int) (top + (k - 1) * pitch + ledH * 0.5f) - 6, 22, 12, Justification::centredRight);
    }

    const float x0 = nCols == 1 ? (float) display.getX() + 64 : (float) display.getX() + 46;
    for (int c = 0; c < nCols; ++c)
    {
        const float x = x0 + c * (ledW + 14);
        g.setColour (ui::dispSub);
        g.setFont (ui::font (8.5f, 3, 0.1f));
        g.drawText (cols[c].label, (int) x - 10, (int) top - 18, (int) ledW + 20, 12, Justification::centred);
        for (int k = 1; k <= numLeds; ++k)
        {
            const auto r = Rectangle<float> (x, top + (k - 1) * pitch, ledW, ledH);
            const Colour on = k > 9 ? ui::warn : ui::amber;
            if (cols[c].gr >= k - 0.5f)
            {
                g.setColour (on.withAlpha (0.25f));
                g.fillRoundedRectangle (r.expanded (2.0f), 3.0f);
                g.setColour (on);
                g.fillRoundedRectangle (r, 2.0f);
            }
            else
            {
                g.setColour (ui::dispLine);
                g.fillRoundedRectangle (r, 2.0f);
                if (mx > 0.05f && k == jlimit (1, numLeds, roundToInt (mx)))
                {
                    g.setColour (on.withAlpha (0.8f));
                    g.drawRoundedRectangle (r.reduced (0.5f), 2.0f, 1.0f);
                }
            }
        }
    }

    // readouts, on the face
    const float now = st == 0 ? grA : st == 1 ? std::max (grA, grB) : grB;
    const int lat = proc.getLatencySamples();
    const double sr = proc.getSampleRate() > 0 ? proc.getSampleRate() : 48000.0;
    struct R { const char* label; String value; Colour col; };
    const R rd[3] = { { "RÉDUCTION", num (-now, 1) + " dB", ui::ink },
                      { "MAX", mx > 0.05f ? num (-mx, 1) + " dB" : String (fr ("\xe2\x80\x94")), mx > 0.05f ? ui::ink : ui::sub },
                      { "LATENCE", lat > 0 ? num ((float) (lat * 1000.0 / sr), 1) + " ms" : String ("0"), ui::ink } };
    const int rx = 468, rw = 156;
    for (int i = 0; i < 3; ++i)
    {
        const int y = 104 + i * 64;
        g.setColour (ui::sub);
        g.setFont (ui::font (9.5f, 3, 0.16f));
        g.drawText (fr (rd[i].label), rx, y, rw, 12, Justification::centredLeft);
        g.setColour (rd[i].col);
        g.setFont (ui::font (18.0f, 2));
        g.drawText (rd[i].value, rx, y + 14, rw, 24, Justification::centredLeft);
    }
    maxRect = { rx, 166, rw, 56 };
    g.setColour (ui::sub.withAlpha (0.8f));
    g.setFont (ui::font (8.5f, 2, 0.04f));
    g.drawText (fr ("clic pour remettre à zéro"), rx, 206, rw, 12, Justification::centredLeft);
}

void TameView::paint (juce::Graphics& g)
{
    using namespace juce;
    g.setGradientFill (ColourGradient (Colour (0xffdedcd7), 0, 0, Colour (0xffd1cfca), 0, (float) baseH, false));
    g.fillAll();

    // header
    g.setColour (ui::ink);
    g.setFont (ui::font (15.0f, 3, 0.3f));
    g.drawText ("TAME", 20, 14, 120, 28, Justification::centredLeft);
    const int tw = (int) std::ceil (GlyphArrangement::getStringWidth (ui::font (15.0f, 3, 0.3f), "TAME"));
    g.setColour (ui::sub);
    g.setFont (ui::font (11.0f, 2));
    g.drawText ("Dietcoke audio", 20 + tw + 8, 15, 120, 28, Justification::centredLeft);
    g.setColour (ui::lineSoft);
    g.drawHorizontalLine (56, 20.0f, (float) baseW - 20.0f);
    g.setColour (Colours::white.withAlpha (0.6f));
    g.drawHorizontalLine (57, 20.0f, (float) baseW - 20.0f);

    drawPanel (g, limPanel, "LIMITEUR");
    {
        auto b = thrKnob.slider.getBounds();
        g.setColour (ui::sub);
        g.setFont (ui::font (10.0f, 3, 0.14f));
        g.drawText ("SEUIL", b.getCentreX() - 60, b.getY() - 14, 120, 12, Justification::centred);
        g.setColour (ui::ink);
        g.setFont (ui::font (16.0f, 2));
        g.drawText (paramText ("threshold"), b.getCentreX() - 60, b.getBottom() - 2, 120, 22, Justification::centred);
        drawKnobCaption (g, freqKnob, 10, 12);
        drawKnobCaption (g, attKnob, 10, 12);
    }

    drawPanel (g, grPanel, fr ("RÉDUCTION"));
    drawMeter (g);
    caption (g, outCol.withHeight (14), "SORTIE");

    drawPanel (g, optPanel, "OPTIONS");
    caption (g, shapeCol.withHeight (14), "FORME");
    caption (g, stereoCol.withHeight (14), fr ("STÉRÉO"));
}
