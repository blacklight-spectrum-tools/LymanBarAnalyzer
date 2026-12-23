#include "SpectrumView.h"
#include "Skin.h"
#include "../PluginProcessor.h"
#include "../Palette.h"
#include "BlacklightLookAndFeel.h"
#include "GuideZones.h"

// Aviso de choque: magenta (eleccion de Ivan, 9 dic), que no se confunda con el fantasma (durazno)
#ifndef LYMAN_CLASH_COLOUR
 #define LYMAN_CLASH_COLOUR 0xffFF4FB0
#endif
static const juce::Colour clashColour ((juce::uint32) LYMAN_CLASH_COLOUR);

#ifndef JucePlugin_VersionString
 #define JucePlugin_VersionString "dev"   // solo en el harness de pruebas
#endif

namespace
{
    constexpr float tiltSlopes[] = { 0.0f, 3.0f, 4.5f };   // dB por octava, pivote 1 kHz
    const char* const tiltNames[] = { "0", "3 dB", "4.5 dB", "Custom" };
    const char* const viewNames[] = { "Sum", "M/S" };
    const char* const styleNames[] = { "Bars", "Curve" };

    constexpr double holdMs          = 1000.0;   // peak hold: tiempo quieto
    constexpr float  holdFallDbPerS  = 15.0f;    // y luego cae a esta velocidad
    constexpr float  meterFallDbPerS = 24.0f;
    constexpr double numericHoldMs   = 2000.0;   // el numero de pico se sostiene 2 s
}

SpectrumView::SpectrumView (BarSpectrumAnalyzerAudioProcessor& p)
    : audioProcessor (p)
{
    static_assert (numBars == BarSpectrumAnalyzerAudioProcessor::numBars, "numero de barras");

    holdDb.fill (-100.0f);
    holdTime.fill (0.0);
    curveHoldMid.assign  ((size_t) BarSpectrumAnalyzerAudioProcessor::numCurvePoints, -100.0f);
    curveHoldSide.assign ((size_t) BarSpectrumAnalyzerAudioProcessor::numCurvePoints, -100.0f);
    frozenCurveMid.assign  ((size_t) BarSpectrumAnalyzerAudioProcessor::numCurvePoints, -100.0f);
    frozenCurveSide.assign ((size_t) BarSpectrumAnalyzerAudioProcessor::numCurvePoints, -100.0f);

    setOpaque (true);                                  // dibuja su parte del chasis
    referenceSlider.getProperties().set ("blkSkin", true);
    referenceSlider.setSliderStyle (juce::Slider::LinearHorizontal);
    referenceSlider.setRange (-60.0, 0.0, 0.1);
    referenceSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, 64, 22);
    addAndMakeVisible (referenceSlider);

    referenceLabel.setText ("Compression reference (dB)", juce::dontSendNotification);
    referenceLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (referenceLabel);

    referenceAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (
        audioProcessor.apvts, "referenceDb", referenceSlider);

    // Tilt: tres botones tipo segmento, ligados al parametro "tilt"
    tiltLabel.setText ("TILT", juce::dontSendNotification);
    tiltLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    ThemeStyle::dimLabel (tiltLabel);
    tiltLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (tiltLabel);

    for (int i = 0; i < 4; ++i)
    {
        auto& b = tiltButtons[(size_t) i];
        b.setButtonText (tiltNames[i]);
        styleSegment (b, i, 4);
        if (i < 3)
            b.onClick = [this, i]
            {
                setTiltCustom (false);
                if (tiltAttachment != nullptr) tiltAttachment->setValueAsCompleteGesture ((float) i);
            };
        else
            b.onClick = [this]
            {
                if (! tiltCustomShown) { setTiltCustom (true); return; }
                // Ya estaba en Custom: abre el editor (tras el tiempo de doble clic,
                // porque doble clic = regresar al preset)
                const int token = ++tiltEditorToken;
                juce::Component::SafePointer<SpectrumView> safe (this);
                juce::Timer::callAfterDelay (juce::MouseEvent::getDoubleClickTimeout() + 30, [safe, token]
                {
                    if (safe != nullptr && safe->tiltEditorToken == token)
                        safe->showTiltEditor();
                });
            };
        b.onRightClick = [this] { setTiltCustom (true); showTiltEditor(); };
        if (i == 3)
            b.onDoubleClick = [this] { ++tiltEditorToken; setTiltCustom (false); };
        addAndMakeVisible (b);
    }

    if (auto* tiltParam = audioProcessor.apvts.getParameter ("tilt"))
    {
        tiltAttachment = std::make_unique<juce::ParameterAttachment> (
            *tiltParam, [this] (float v) { tiltPresetShown = (int) std::round (v); refreshTiltButtons(); });
        tiltAttachment->sendInitialUpdate();
    }
    if (auto* customParam = audioProcessor.apvts.getParameter ("tiltCustom"))
    {
        tiltCustomAttachment = std::make_unique<juce::ParameterAttachment> (
            *customParam, [this] (float v) { tiltCustomShown = v > 0.5f; refreshTiltButtons(); });
        tiltCustomAttachment->sendInitialUpdate();
    }

    // Vista: Sum (solo Mid, como siempre) o M/S (Mid + Side superpuestos)
    viewLabel.setText ("VIEW", juce::dontSendNotification);
    viewLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    ThemeStyle::dimLabel (viewLabel);
    viewLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (viewLabel);

    for (int i = 0; i < 2; ++i)
    {
        auto& b = viewButtons[(size_t) i];
        b.setButtonText (viewNames[i]);
        styleSegment (b, i, 2);
        b.onClick = [this, i] { if (viewAttachment != nullptr) viewAttachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }

    if (auto* viewParam = audioProcessor.apvts.getParameter ("view"))
    {
        viewAttachment = std::make_unique<juce::ParameterAttachment> (
            *viewParam, [this] (float v) { setViewButtons ((int) std::round (v)); });
        viewAttachment->sendInitialUpdate();
    }

    // Estilo: barras, curva o ambas (solo cambia el dibujo)
    styleLabel.setText ("STYLE", juce::dontSendNotification);
    styleLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    ThemeStyle::dimLabel (styleLabel);
    styleLabel.setJustificationType (juce::Justification::centredLeft);
    addAndMakeVisible (styleLabel);

    for (int i = 0; i < 2; ++i)
    {
        auto& b = styleButtons[(size_t) i];
        b.setButtonText (styleNames[i]);
        styleSegment (b, i, 2);
        b.onClick = [this, i] { if (styleAttachment != nullptr) styleAttachment->setValueAsCompleteGesture ((float) i); };
        addAndMakeVisible (b);
    }

    if (auto* styleParam = audioProcessor.apvts.getParameter ("style"))
    {
        styleAttachment = std::make_unique<juce::ParameterAttachment> (
            *styleParam, [this] (float v) { setStyleButtons ((int) std::round (v)); });
        styleAttachment->sendInitialUpdate();
    }

    styleSegment (freezeButton, 0, 1);
    freezeButton.setTooltip ("Freeze the display to study it (meters keep running)");
    freezeButton.onClick = [this] { setFrozen (! frozen); };
    addAndMakeVisible (freezeButton);

    styleSegment (holdButton, 0, 1);
    holdButton.setTooltip ("Hold: capture the average of the next 3 seconds as \"before\" and keep it as a faint line. "
                           "Change your mix and compare: the live graph is the \"after\". "
                           "The capture is level-matched to the live signal. Click again to clear.");
    holdButton.onClick = [this] { toggleBefore(); };
    addAndMakeVisible (holdButton);

    // Guide: zonas por instrumento (se prende y apaga; no estorba si no se usa)
    styleSegment (guideButton, 0, 1);
    guideButton.setTooltip ("Guide: show instrument zones above the graph (what each zone does, "
                            "and how much it passes the reference)");
    guideButton.onClick = [this] { setGuide (! guideOn); };
    addAndMakeVisible (guideButton);

    // Fantasma: otro Lyman del proyecto encima de este
    styleSegment (ghostButton, 0, 1);
    ghostButton.setTooltip ("Ghost: overlay the spectrum of another Lyman in this project "
                            "(e.g. the bass over the kick) to see where they clash");
    ghostButton.onClick = [this] { showGhostMenu(); };
    addAndMakeVisible (ghostButton);
    ghostCurve.assign ((size_t) BarSpectrumAnalyzerAudioProcessor::numCurvePoints, -100.0f);

    instrumentButton.setTooltip ("Guide zones for this instrument. Click to change.");
    instrumentButton.onClick = [this] { showInstrumentMenu(); };
    addChildComponent (instrumentButton);

    // Skin 1.7: las etiquetas van grabadas en el metal (se dibujan en paintDecor)
    for (auto* l : { &referenceLabel, &tiltLabel, &viewLabel, &styleLabel })
        l->setVisible (false);

    const auto& state = audioProcessor.apvts.state;
    guideChoice = juce::jlimit (0, GuideZones::numInstruments, (int) state.getProperty ("guideInstrument", 0));
    setGuide ((bool) state.getProperty ("guide", false));
}

void SpectrumView::setGuide (bool on)
{
    guideOn = on;
    audioProcessor.apvts.state.setProperty ("guide", on, nullptr);
    guideButton.setToggleState (on, juce::dontSendNotification);
    instrumentButton.setVisible (on);
    guideHoverPos.reset();
    resized();
    repaint();
}

int SpectrumView::currentInstrument()
{
    if (guideChoice > 0)
        return guideChoice - 1;

    // Automatico: por el nombre de la pista (solo se recalcula si cambia)
    const auto name = audioProcessor.getTrackName();
    const bool onMaster = audioProcessor.isOnMaster();
    if (name != lastTrackName || onMaster != lastOnMaster)
    {
        lastTrackName  = name;
        lastOnMaster   = onMaster;
        autoInstrument = onMaster ? GuideZones::mix : GuideZones::detect (name);
    }
    return autoInstrument;
}

void SpectrumView::showInstrumentMenu()
{
    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());
    menu.addSectionHeader ("Guide zones");

    const auto autoName = juce::String (GuideZones::instruments[guideChoice == 0 ? currentInstrument() : autoInstrument].menuName);
    menu.addItem (1, "Auto (track name): " + autoName, true, guideChoice == 0);
    menu.addSeparator();
    for (int i = 0; i < GuideZones::numInstruments; ++i)
        menu.addItem (10 + i, GuideZones::instruments[i].menuName, true, guideChoice == i + 1);

    juce::Component::SafePointer<SpectrumView> safeThis (this);
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&instrumentButton),
                        [safeThis] (int result)
                        {
                            if (safeThis == nullptr || result == 0)
                                return;
                            safeThis->guideChoice = result == 1 ? 0 : result - 9;
                            safeThis->audioProcessor.apvts.state.setProperty ("guideInstrument", safeThis->guideChoice, nullptr);
                            safeThis->repaint();
                        });
}

void SpectrumView::setFrozen (bool shouldFreeze)
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    if (shouldFreeze && ! frozen)
    {
        for (int i = 0; i < numBars; ++i)
        {
            frozenBars[(size_t) i]     = audioProcessor.getBarLevelDb (i);
            frozenSideBars[(size_t) i] = audioProcessor.getSideLevelDb (i);
            frozenPhaseRisk[(size_t) i] = audioProcessor.isBandPhaseRisk (i);
        }
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            frozenCurveMid[(size_t) i]  = audioProcessor.getCurveDb (i, false);
            frozenCurveSide[(size_t) i] = audioProcessor.getCurveDb (i, true);
        }
        frozenPeakCount = audioProcessor.getPeaks (frozenPeaks);
    }
    else if (! shouldFreeze && frozen)
    {
        // Al soltar, el hold normal vuelve a contar desde ahora
        holdTime.fill (juce::Time::getMillisecondCounterHiRes());
    }
    frozen = shouldFreeze;
    freezeButton.setToggleState (frozen, juce::dontSendNotification);
    repaint();
}

void SpectrumView::resetPeaks()
{
    holdDb.fill (-100.0f);
    std::fill (curveHoldMid.begin(),  curveHoldMid.end(),  -100.0f);
    std::fill (curveHoldSide.begin(), curveHoldSide.end(), -100.0f);
    repaint();
}

float SpectrumView::barDb (int i) const     { return frozen ? frozenBars[(size_t) i]     : audioProcessor.getBarLevelDb (i); }
float SpectrumView::sideBarDb (int i) const { return frozen ? frozenSideBars[(size_t) i] : audioProcessor.getSideLevelDb (i); }
bool SpectrumView::phaseRisk (int i) const { return frozen ? frozenPhaseRisk[(size_t) i] : audioProcessor.isBandPhaseRisk (i); }

int SpectrumView::bandAt (float hz) const
{
    for (int i = 0; i < numBars; ++i)
        if (hz < audioProcessor.getBandFrequency (i + 1))
            return i;
    return numBars - 1;
}

float SpectrumView::curveDb (int i, bool side) const
{
    if (frozen)
        return side ? frozenCurveSide[(size_t) i] : frozenCurveMid[(size_t) i];
    return audioProcessor.getCurveDb (i, side);
}

juce::String SpectrumView::noteName (float hz)
{
    static const char* names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
    const double midi  = 69.0 + 12.0 * std::log2 (hz / 440.0);
    const int    n     = (int) std::lround (midi);
    const int    cents = (int) std::lround ((midi - n) * 100.0);
    const int    octave = n / 12 - 1;
    juce::String s = juce::String (names[((n % 12) + 12) % 12]) + juce::String (octave);
    if (cents != 0)
        s << " " << (cents > 0 ? "+" : "") << cents << juce::String (juce::CharPointer_UTF8 ("\xc2\xa2"));
    return s;
}

void GearButton::paintButton (juce::Graphics& g, bool highlighted, bool down)
{
    // Skin 1.7 (opcion "A+" aprobada): engrane suelto + "SETTINGS" grabado.
    // Reposo: gris tenue. Mouse encima: se encienden con halo lavanda.
    // Clic: se hunde un poco y se pone morado. Todo el boton es zona de clic.
    const float k = Skin::scaleOf (*this);
    auto r = getLocalBounds().toFloat();
    const float dy = down ? 0.7f * k : 0.0f;
    const float outer = 10.7f * k;
    const juce::Point<float> c (r.getX() + outer + 1.0f, r.getCentreY() + dy);
    const float inner = outer * 0.74f;
    constexpr int teeth = 8;

    juce::Path gear;
    for (int t = 0; t < teeth; ++t)
    {
        const float a  = juce::MathConstants<float>::twoPi * (float) t / (float) teeth;
        const float hw = juce::MathConstants<float>::pi / (float) teeth;
        const float angles[] = { a - hw * 0.45f, a + hw * 0.45f, a + hw * 0.75f, a + 2.0f * hw - hw * 0.75f };
        const float radii[]  = { outer, outer, inner, inner };
        for (int i = 0; i < 4; ++i)
        {
            const juce::Point<float> pt (c.x + radii[i] * std::sin (angles[i]), c.y - radii[i] * std::cos (angles[i]));
            if (t == 0 && i == 0) gear.startNewSubPath (pt); else gear.lineTo (pt);
        }
    }
    gear.closeSubPath();
    gear.addEllipse (c.x - outer * 0.32f, c.y - outer * 0.32f, outer * 0.64f, outer * 0.64f);
    gear.setUsingNonZeroWinding (false);

    const auto colour = down ? juce::Colour (176, 160, 214) : highlighted ? juce::Colour (240, 232, 255) : juce::Colour (165, 155, 180);
    auto textArea = r.withLeft (c.x + outer + 5.0f * k).translated (0.0f, dy);
    const auto font = Skin::grotesk (10.6f * k);

    if (highlighted && ! down)
    {
        juce::DropShadow glow (Skin::lav.withAlpha (0.9f), juce::roundToInt (7.0f * k), {});
        glow.drawForPath (g, gear);
        glow.drawForPath (g, gear);
        g.setFont (font);
        g.setColour (Skin::lav.withAlpha (0.25f));
        for (int i = 0; i < 6; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 6.0f;
            g.drawText ("SETTINGS", textArea.translated (1.6f * k * std::cos (a), 1.6f * k * std::sin (a)), juce::Justification::centredLeft, false);
        }
    }

    // Sombra (relieve) y engrane
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillPath (gear, juce::AffineTransform::translation (0.0f, 1.0f * k));
    g.setColour (colour);
    g.fillPath (gear);

    Skin::drawEngraved (g, "SETTINGS", textArea, font, colour, juce::Justification::centredLeft);
}

namespace
{
    // Corazon dibujado a mano (sin depender de que la fuente tenga el simbolo)
    std::unique_ptr<juce::Drawable> heartIcon()
    {
        juce::Path p;
        p.startNewSubPath (6.0f, 11.0f);
        p.cubicTo (-1.5f, 5.5f, 0.5f, -0.5f, 6.0f, 3.0f);
        p.cubicTo (11.5f, -0.5f, 13.5f, 5.5f, 6.0f, 11.0f);
        p.closeSubPath();

        auto d = std::make_unique<juce::DrawablePath>();
        d->setPath (p);
        d->setFill (Palette::barOver);
        return d;
    }

    const char* const supportUrl = "https://ko-fi.com/blacklightspectrumtools";
}

void SpectrumView::showSettingsMenu (juce::Component& target, juce::Component* parent)
{
    auto& apvts = audioProcessor.apvts;
    auto current = [&apvts] (const char* id) { return (int) std::round (apvts.getRawParameterValue (id)->load()); };

    // Dos columnas: a la izquierda la lectura, a la derecha escucha y colores
    juce::PopupMenu menu;
    menu.setLookAndFeel (&target.getLookAndFeel());

    menu.addSectionHeader ("Curve speed");
    const char* speeds[] = { "Fast (0.25 s)", "Normal (1 s)", "Slow (3 s)" };
    for (int i = 0; i < 3; ++i)
        menu.addItem (1 + i, speeds[i], true, current ("curveSpeed") == i);

    menu.addSectionHeader ("Vertical range");
    const char* ranges[] = { "60 dB", "72 dB", "84 dB" };
    for (int i = 0; i < 3; ++i)
        menu.addItem (11 + i, ranges[i], true, current ("range") == i);

    menu.addSectionHeader ("Graph top");
    const char* tops[] = { "0 dBFS (real headroom)", "-6 dB", "-12 dB", "-18 dB" };
    for (int i = 0; i < 4; ++i)
        menu.addItem (61 + i, tops[i], true, current ("top") == i);

    menu.addSectionHeader ("Peak hold");
    menu.addItem (21, "Normal (1 s)", true, current ("peakHold") == 0);
    menu.addItem (22, "Infinite (whole song)", true, current ("peakHold") == 1);
    menu.addItem (23, "Reset peaks (double-click)");

    menu.addColumnBreak();

    const auto& look = Palette::settings();
    if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        // El standalone no saca audio: en lugar del boton de escucha, la ventana
        menu.addSectionHeader ("Window");
        menu.addItem (47, "Keep window on top", true, look.alwaysOnTop);
    }
    else
    {
        menu.addSectionHeader ("Listen button");
        menu.addItem (31, "Mono", true, current ("listenMode") == 0);
        menu.addItem (32, "Side only", true, current ("listenMode") == 1);
    }

    menu.addSectionHeader ("Display");
    menu.addItem (41, "Blacklight", true, look.theme == Palette::blacklightTheme);
    menu.addItem (42, "Graphite (neutral)", true, look.theme == Palette::graphiteTheme);
    menu.addItem (43, "Dim (dark room)", true, look.theme == Palette::dimTheme);
    menu.addItem (44, "Colour-blind safe alerts", true, look.colourBlind);
    menu.addItem (45, "Large readings (for video)", true, look.largeReadings);
    menu.addItem (46, "Clean metal (no scratches)", true, look.cleanMetal);

    menu.addSeparator();
    menu.addItem (53, "User manual");
    juce::PopupMenu::Item support ("Support Lyman (Ko-fi)");
    support.setID (51).setImage (heartIcon());
    menu.addItem (std::move (support));
    // Lyman nunca se conecta a internet: esto solo abre la pagina de descarga
    // en el navegador, donde se ve la version mas nueva
    menu.addItem (52, "Check for updates (you have " + juce::String (JucePlugin_VersionString) + ")");

    auto setChoice = [&apvts] (const char* id, int index)
    {
        if (auto* param = apvts.getParameter (id))
        {
            param->beginChangeGesture();
            param->setValueNotifyingHost (param->convertTo0to1 ((float) index));
            param->endChangeGesture();
        }
    };

    juce::Component::SafePointer<SpectrumView> safeThis (this);
    auto options = juce::PopupMenu::Options().withTargetComponent (&target);
    if (parent != nullptr)
        options = options.withParentComponent (parent);

    menu.showMenuAsync (options,
                        [setChoice, safeThis] (int result)
                        {
                            const auto& s = Palette::settings();

                            if (result >= 1 && result <= 3)        setChoice ("curveSpeed", result - 1);
                            else if (result >= 11 && result <= 13) setChoice ("range", result - 11);
                            else if (result >= 61 && result <= 64) setChoice ("top", result - 61);
                            else if (result == 21 || result == 22)
                            {
                                setChoice ("peakHold", result - 21);
                                if (safeThis != nullptr) safeThis->resetPeaks();
                            }
                            else if (result == 23 && safeThis != nullptr) safeThis->resetPeaks();
                            else if (result == 31 || result == 32)       setChoice ("listenMode", result - 31);
                            else if (result >= 41 && result <= 43)       Palette::setTheme (result - 41, s.colourBlind);
                            else if (result == 44)                       Palette::setTheme (s.theme, ! s.colourBlind);
                            else if (result == 45)                       Palette::setLargeReadings (! s.largeReadings);
                            else if (result == 46)                       Palette::setCleanMetal (! s.cleanMetal);
                            else if (result == 47)                       Palette::setAlwaysOnTop (! s.alwaysOnTop);
                            else if (result == 51)                       juce::URL (supportUrl).launchInDefaultBrowser();
                            else if (result == 52)                       juce::URL ("https://blacklightspectrumtools.com/upd").launchInDefaultBrowser();
                            else if (result == 53)
                            {
                                // Manual en el idioma del sistema (solo abre el navegador; Lyman no se conecta)
                                const bool es = juce::SystemStats::getUserLanguage().startsWithIgnoreCase ("es");
                                juce::URL (es ? "https://blacklightspectrumtools.com/lyman/manual/"
                                              : "https://blacklightspectrumtools.com/en/lyman/manual/").launchInDefaultBrowser();
                            }
                        });
}

void SpectrumView::setStyleButtons (int index)
{
    for (int i = 0; i < 2; ++i)
        styleButtons[(size_t) i].setToggleState (i == index, juce::dontSendNotification);
}

void SpectrumView::styleSegment (juce::TextButton& b, int index, int count)
{
    b.setClickingTogglesState (false);
    ThemeStyle::segment (b);
    b.setConnectedEdges ((index > 0 ? juce::Button::ConnectedOnLeft : 0)
                       | (index < count - 1 ? juce::Button::ConnectedOnRight : 0));
}

void SpectrumView::setViewButtons (int index)
{
    for (int i = 0; i < 2; ++i)
        viewButtons[(size_t) i].setToggleState (i == index, juce::dontSendNotification);
}

SpectrumView::~SpectrumView() = default;

float SpectrumView::fs (float size) const { return Palette::fs (size) * juce::jmax (1.0f, k); }

void SpectrumView::setTiltButtons (int index)
{
    tiltPresetShown = index;
    refreshTiltButtons();
}

void SpectrumView::refreshTiltButtons()
{
    for (int i = 0; i < 3; ++i)
        tiltButtons[(size_t) i].setToggleState (! tiltCustomShown && i == tiltPresetShown, juce::dontSendNotification);
    tiltButtons[3].setToggleState (tiltCustomShown, juce::dontSendNotification);

    const float slope = audioProcessor.apvts.getRawParameterValue ("tiltSlope")->load();
    const float pivot = audioProcessor.apvts.getRawParameterValue ("tiltPivot")->load();
    tiltButtons[3].setTooltip ("Custom tilt (for experts): " + juce::String (slope, 1) + " dB/oct, pivot "
                               + (pivot >= 1000.0f ? juce::String (pivot / 1000.0f, 1) + " kHz" : juce::String (juce::roundToInt (pivot)) + " Hz")
                               + ". Click again (or right-click TILT) to edit. Double-click to go back to the preset.");
    repaint();
}

float SpectrumView::currentTilt() const
{
    if (audioProcessor.apvts.getRawParameterValue ("tiltCustom")->load() > 0.5f)
        return audioProcessor.apvts.getRawParameterValue ("tiltSlope")->load();
    return tiltSlopes[juce::jlimit (0, 2, (int) std::round (audioProcessor.apvts.getRawParameterValue ("tilt")->load()))];
}

namespace
{
    // Ultimo Custom usado: sirve de predeterminado en instancias nuevas
    void loadCustomDefault (float& slope, float& pivot)
    {
        juce::PropertiesFile file (Palette::settingsOptions());
        slope = (float) file.getDoubleValue ("customTiltSlope", 4.5);
        pivot = (float) file.getDoubleValue ("customTiltPivot", 1000.0);
    }

    void saveCustomDefault (float slope, float pivot)
    {
        juce::PropertiesFile file (Palette::settingsOptions());
        file.setValue ("customTiltSlope", slope);
        file.setValue ("customTiltPivot", pivot);
        file.saveIfNeeded();
    }

    void setParam (juce::AudioProcessorValueTreeState& apvts, const char* id, float value)
    {
        if (auto* p = apvts.getParameter (id))
        {
            p->beginChangeGesture();
            p->setValueNotifyingHost (p->convertTo0to1 (value));
            p->endChangeGesture();
        }
    }

    /** Editor de la pendiente manual: dB/oct y pivote. */
    class TiltEditor : public juce::Component
    {
    public:
        TiltEditor (juce::AudioProcessorValueTreeState& s, juce::LookAndFeel& lnf) : apvts (s)
        {
            // El LookAndFeel del plugin antes de crear las cajitas de valor
            // (asi salen como displays naranjas y no como cajas blancas)
            setLookAndFeel (&lnf);
            for (auto* sl : { &slope, &pivot })
            {
                addAndMakeVisible (*sl);
                sl->getProperties().set ("blkSkin", true);
                sl->setSliderStyle (juce::Slider::LinearHorizontal);
                sl->setTextBoxStyle (juce::Slider::TextBoxRight, false, 96, 34);
                sl->lookAndFeelChanged();
            }
            slopeAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "tiltSlope", slope);
            pivotAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, "tiltPivot", pivot);
            slope.setTextValueSuffix (" dB");
            pivot.setTextValueSuffix (" Hz");
            slope.setDoubleClickReturnValue (true, 4.5);
            pivot.setDoubleClickReturnValue (true, 1000.0);
            setSize (380, 140);
        }

        ~TiltEditor() override
        {
            saveCustomDefault ((float) slope.getValue(), (float) pivot.getValue());
            setLookAndFeel (nullptr);
        }

        void paint (juce::Graphics& g) override
        {
            Skin::drawEngraved (g, "CUSTOM TILT", { 12.0f, 6.0f, 250.0f, 20.0f }, Skin::grotesk (16.0f), Skin::text, juce::Justification::centredLeft);
            Skin::drawEngraved (g, "SLOPE  (dB/oct)", { 12.0f, 34.0f, 250.0f, 16.0f }, Skin::grotesk (12.5f), Skin::textDim, juce::Justification::centredLeft);
            Skin::drawEngraved (g, "PIVOT", { 12.0f, 84.0f, 250.0f, 16.0f }, Skin::grotesk (12.5f), Skin::textDim, juce::Justification::centredLeft);
        }

        void resized() override
        {
            slope.setBounds (8, 50, getWidth() - 14, 34);
            pivot.setBounds (8, 100, getWidth() - 14, 34);
        }

    private:
        juce::AudioProcessorValueTreeState& apvts;
        juce::Slider slope, pivot;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> slopeAtt, pivotAtt;
    };
}

void SpectrumView::setTiltCustom (bool on)
{
    if (on && audioProcessor.apvts.getRawParameterValue ("tiltCustom")->load() < 0.5f)
    {
        // Instancia sin tocar: arranca con el ultimo Custom que uso el usuario
        const float s = audioProcessor.apvts.getRawParameterValue ("tiltSlope")->load();
        const float p = audioProcessor.apvts.getRawParameterValue ("tiltPivot")->load();
        if (std::abs (s - 4.5f) < 0.01f && std::abs (p - 1000.0f) < 0.5f)
        {
            float ds = 4.5f, dp = 1000.0f;
            loadCustomDefault (ds, dp);
            setParam (audioProcessor.apvts, "tiltSlope", ds);
            setParam (audioProcessor.apvts, "tiltPivot", dp);
        }
    }
    setParam (audioProcessor.apvts, "tiltCustom", on ? 1.0f : 0.0f);
    refreshTiltButtons();
}

void SpectrumView::showTiltEditor()
{
    auto* editor = findParentComponentOfClass<juce::AudioProcessorEditor>();
    auto content = std::make_unique<TiltEditor> (audioProcessor.apvts, getLookAndFeel());
    auto& target = tiltButtons[3];
    auto area = editor != nullptr ? editor->getLocalArea (&target, target.getLocalBounds())
                                  : target.getScreenBounds();
    juce::CallOutBox::launchAsynchronously (std::move (content), area, editor);
}

juce::String SpectrumView::frequencyLabel (float hz)
{
    if (hz >= 1000.0f)
        return juce::String ((int) (hz / 1000.0f)) + "k";
    return juce::String ((int) hz);
}

juce::String SpectrumView::formatDb (float db)
{
    if (db <= -70.0f) return "--";
    return (db > 0.0f ? "+" : "") + juce::String (db, 1);
}

void SpectrumView::resized()
{
    // Medidas del render (ventana de 845 x 555, cabecera de 67): todo se escala
    // con k. Lo de la izquierda se mide desde la izquierda y lo de la derecha
    // desde la derecha; en ventanas mas anchas crece el hueco del centro y la
    // pantalla.
    k = Skin::scaleOf (*this);
    decorDirty = true;
    const float W = (float) getWidth(), H = (float) getHeight();
    auto L  = [this] (float v) { return v * k; };                     // desde la izquierda
    auto Rx = [this, W] (float v) { return W - (845.0f - v) * k; };   // desde la derecha
    auto Y  = [this] (float v) { return (v - 67.0f) * k; };           // y del render (ventana) -> vista

    // Botones de acrilico: el componente incluye la sombra de la pieza
    const float btnBody = 24.0f * k, btnH = btnBody * 84.0f / 72.0f;
    auto button = [&] (juce::Component& c, float x0, float x1)
    {
        const float m = (btnH - btnBody) * 0.5f;
        c.setBounds (juce::Rectangle<float>::leftTopRightBottom (x0 - m * 182.0f / 84.0f * 0.5f, Y (131.0f) - m,
                                                                 x1 + m * 182.0f / 84.0f * 0.5f, Y (131.0f) - m + btnH).toNearestInt());
    };

    // Fila 1: "Compression reference (dB)", ranura + display, PEAK y LUFS S
    refLabelArea  = { L (37.0f), Y (88.0f), L (205.0f), 23.0f * k };
    lufsDisplay   = { Rx (760.0f), Y (88.3f), 64.0f * k, 22.3f * k };
    lufsLabelArea = { Rx (690.0f), Y (88.3f), 60.0f * k, 22.3f * k };
    peakDisplay   = { Rx (623.0f), Y (88.3f), 62.0f * k, 22.3f * k };
    peakLabelArea = { Rx (555.0f), Y (88.3f), 58.0f * k, 22.3f * k };
    {
        const float dispW = 62.0f * k * 196.0f / 186.0f, dispH = 22.3f * k * 75.0f / 67.0f;
        const float right = Rx (537.0f) + 5.0f * k / 3.0f;
        const float left  = juce::jmin (L (251.0f), right - dispW - 60.0f * k);
        referenceSlider.setTextBoxStyle (juce::Slider::TextBoxRight, false, juce::roundToInt (dispW), juce::roundToInt (dispH));
        referenceSlider.setBounds (juce::Rectangle<float>::leftTopRightBottom (left, Y (99.5f) - dispH * 0.5f, right, Y (99.5f) + dispH * 0.5f).toNearestInt());
    }

    // Fila 2: TILT (4) | VIEW (2) | STYLE (2) ...  Freeze | Hold | Ghost | Guide
    tiltLabelArea  = { L (36.0f), Y (131.0f), L (64.0f) - L (36.0f), btnBody };
    viewLabelArea  = { L (284.0f), Y (131.0f), 32.0f * k, btnBody };
    styleLabelArea = { L (426.0f), Y (131.0f), 40.0f * k, btnBody };
    {
        const float xs[] = { 66.0f, 115.0f, 162.3f, 212.6f, 274.6f };
        for (int i = 0; i < 4; ++i)
            button (tiltButtons[(size_t) i], L (xs[i]), L (xs[i + 1] - 2.3f));
        tiltTray = juce::Rectangle<float>::leftTopRightBottom (L (62.0f), Y (127.7f), L (278.3f), Y (158.3f));

        button (viewButtons[0], L (316.7f), L (363.3f));
        button (viewButtons[1], L (365.7f), L (410.0f));
        viewTray = juce::Rectangle<float>::leftTopRightBottom (L (313.0f), Y (127.7f), L (413.7f), Y (158.3f));

        button (styleButtons[0], L (467.7f), L (513.3f));
        button (styleButtons[1], L (515.7f), L (568.3f));
        styleTray = juce::Rectangle<float>::leftTopRightBottom (L (464.0f), Y (127.7f), L (572.0f), Y (158.3f));

        // De izquierda a derecha: Freeze | Hold | Ghost | Guide (desde la derecha)
        const float ts[] = { 580.7f, 641.3f, 702.0f, 763.3f, 822.0f };
        juce::TextButton* toggles[] = { &freezeButton, &holdButton, &ghostButton, &guideButton };
        for (int i = 0; i < 4; ++i)
            button (*toggles[i], Rx (ts[i]), Rx (ts[i + 1] - 4.7f));
    }

    // Pantalla con visera y medidor con su visera (abajo de las filas)
    const float top = Y (169.3f), bottom = H - 28.0f * k;
    meterBezel  = juce::Rectangle<float>::leftTopRightBottom (Rx (780.7f), top, Rx (827.3f), bottom + 9.0f * k);
    screenBezel = juce::Rectangle<float>::leftTopRightBottom (L (30.0f), top, meterBezel.getX() - 6.7f * k, bottom);
    glassArea   = screenBezel.reduced (Skin::bezelRing (k));
    meterGlass  = meterBezel.reduced (Skin::bezelRing (k) * 0.62f);

    auto inside = glassArea.reduced (8.0f * k, 6.0f * k);

    // Tira de zonas (solo con Guide): dentro del vidrio, arriba de la grafica
    guideArea = {};
    const float dbCol = Palette::big (28.0f, 38.0f) * k;
    if (guideOn)
    {
        auto strip = inside.removeFromTop (Palette::big (20.0f, 26.0f) * k);
        inside.removeFromTop (8.0f * k);
        instrumentButton.setBounds (juce::Rectangle<float> (strip.getX() - 2.0f * k, strip.getY() + 1.0f, dbCol + 2.0f * k, strip.getHeight() - 2.0f).toNearestInt());
        guideArea = strip.withTrimmedLeft (dbCol);
    }

    auto plot = inside;
    plot.removeFromBottom (Palette::big (20.0f, 26.0f) * k);   // etiquetas de frecuencia
    plot.removeFromLeft (dbCol);                                 // etiquetas de dB
    plot.removeFromRight (6.0f * k);
    plot.removeFromTop (6.0f * k);
    plotArea = plot;
    readoutArea = {};

    // Medidor dentro de su vidrio, con el foco de CLIP abajo
    auto mg = meterGlass.reduced (4.0f * k, 5.0f * k);
    clipArea  = mg.removeFromBottom (14.0f * k);
    mg.removeFromBottom (6.0f * k);
    meterArea = mg;
}

void SpectrumView::paintDecor (juce::Graphics& g)
{
    // Chasis (la parte que cae detras de esta pestana)
    if (auto* parent = getParentComponent())
        Skin::drawChassis (g, parent->getWidth(), parent->getHeight(), getPosition());

    const auto text = Skin::text, dim = Skin::textDim;
    Skin::drawEngraved (g, "Compression reference (dB)", refLabelArea, Skin::grotesk (16.0f * k), text, juce::Justification::centredLeft);
    Skin::drawEngraved (g, "PEAK", peakLabelArea, Skin::grotesk (14.0f * k), text, juce::Justification::centredRight);
    Skin::drawEngraved (g, "LUFS S", lufsLabelArea, Skin::grotesk (14.0f * k), text, juce::Justification::centredRight);
    Skin::drawEngraved (g, "TILT", tiltLabelArea, Skin::grotesk (11.0f * k), dim.brighter (0.2f), juce::Justification::centredLeft);
    Skin::drawEngraved (g, "VIEW", viewLabelArea, Skin::grotesk (11.0f * k), dim.brighter (0.2f), juce::Justification::centredLeft);
    Skin::drawEngraved (g, "STYLE", styleLabelArea, Skin::grotesk (11.0f * k), dim.brighter (0.2f), juce::Justification::centredLeft);

    Skin::drawTray (g, tiltTray, k);
    Skin::drawTray (g, viewTray, k);
    Skin::drawTray (g, styleTray, k);

    Skin::drawDisplayBox (g, peakDisplay);
    Skin::drawDisplayBox (g, lufsDisplay);

    Skin::drawBezel (g, screenBezel, k);
    Skin::drawBezel (g, meterBezel, k * 0.62f);
}

void SpectrumView::mouseDown (const juce::MouseEvent& e)
{
    // Clic en el foco de clip (o en el medidor) para apagarlo
    if (clipArea.expanded (2.0f).contains (e.position) || meterArea.contains (e.position))
        audioProcessor.getLevelMeter().resetClip();

    // Escuchar: clic sostenido en una zona de Guide, o Ctrl + clic en la grafica
    if (guideOn && guideArea.contains (e.position) && zoneAt (e.position.x) >= 0)
        zoneListen = ZoneListen::guide;
    else if (plotArea.contains (e.position) && e.mods.isCommandDown())
        zoneListen = ZoneListen::cursor;
    else
        return;
    updateZoneListen (e.position);
}

void SpectrumView::mouseUp (const juce::MouseEvent&)
{
    if (zoneListen != ZoneListen::none)
    {
        zoneListen = ZoneListen::none;
        audioProcessor.stopZoneListen();
    }
}

void SpectrumView::updateZoneListen (juce::Point<float> p)
{
    const auto plot = plotArea;
    const float x  = juce::jlimit (plot.getX(), plot.getRight(), p.x);
    const float t  = (x - plot.getX()) / plot.getWidth();
    float hz = 20.0f * std::pow (1000.0f, t);

    if (zoneListen == ZoneListen::guide)
    {
        // Al arrastrar por la tira se pasa de una zona a otra
        const int z = zoneAt (x);
        if (z < 0) return;
        const auto& zone = GuideZones::instruments[currentInstrument()].zones[z];
        zoneListenName = zone.name;
        audioProcessor.startZoneListen (zone.lo, zone.hi);
        return;
    }

    // Ctrl + clic: en Barras, la banda de esa barra; en Curve, 1/3 de octava
    // alrededor del cursor (o del pico mas cercano, como la lectura)
    const bool showBars = audioProcessor.apvts.getRawParameterValue ("style")->load() < 0.5f;
    if (showBars)
    {
        const int band = juce::jlimit (0, numBars - 1, (int) (t * (float) numBars));
        zoneListenName = "Band";
        audioProcessor.startZoneListen (audioProcessor.getBandFrequency (band), audioProcessor.getBandFrequency (band + 1));
        return;
    }
    if (! juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown())
    {
        const int n = frozen ? frozenPeakCount : audioProcessor.getPeaks (peakBuf);
        const auto& peaks = frozen ? frozenPeaks : peakBuf;
        float best = 1.0f / 3.0f;
        for (int i = 0; i < n; ++i)
        {
            const float d = std::abs (std::log2 (peaks[(size_t) i].hz / hz));
            if (d < best && peaks[(size_t) i].db > minDb) { best = d; hz = peaks[(size_t) i].hz; }
        }
    }
    zoneListenName = "Cursor";
    audioProcessor.startZoneListen (hz / std::exp2 (1.0f / 6.0f), hz * std::exp2 (1.0f / 6.0f));
}

float SpectrumView::zoneShare (const float* db, float lo, float hi, bool& ok) const
{
    // Energia de cada barra (nivel calibrado, sin tilt); una barra que cae
    // en parte dentro de la zona cuenta en proporcion (en octavas).
    double inside = 0.0, total = 0.0;
    for (int i = 0; i < numBars; ++i)
    {
        const float b0 = audioProcessor.getBandFrequency (i), b1 = audioProcessor.getBandFrequency (i + 1);
        if (! std::isfinite (db[i]) || db[i] < -100.0f) continue;
        const double e = std::pow (10.0, (double) db[i] / 10.0);
        total += e;
        const float o0 = juce::jmax (b0, lo), o1 = juce::jmin (b1, hi);
        if (o1 > o0)
            inside += e * (std::log (o1 / o0) / std::log (b1 / b0));
    }
    ok = total > std::pow (10.0, -80.0 / 10.0);          // con silencio no hay porcentaje
    return ok ? (float) (inside / total) : 0.0f;
}

void SpectrumView::drawZoneListen (juce::Graphics& g)
{
    zoneInfoInGuide = false;
    if (! audioProcessor.isZoneListening())
    {
        zoneShareSmooth = zoneGhostSmooth = -1.0f;
        zoneBox = {};
        return;
    }
    const auto plot = plotArea;
    const float lo = audioProcessor.getZoneLo(), hi = audioProcessor.getZoneHi();
    auto xFor = [&] (float hzv) { return plot.getX() + juce::jlimit (0.0f, 1.0f, std::log (hzv / 20.0f) / std::log (1000.0f)) * plot.getWidth(); };
    const float x0 = xFor (lo), x1 = xFor (hi);

    // Lo que queda fuera se oscurece; la franja que suena queda marcada
    g.setColour (Palette::background.withAlpha (0.55f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (plot.getX(), plot.getY(), x0, plot.getBottom()));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x1, plot.getY(), plot.getRight(), plot.getBottom()));
    g.setColour (Palette::warn.withAlpha (0.8f));
    g.drawVerticalLine ((int) x0, plot.getY(), plot.getBottom());
    g.drawVerticalLine ((int) x1, plot.getY(), plot.getBottom());

    auto fmt = [] (float f) { return f < 1000.0f ? juce::String (juce::roundToInt (f)) + " Hz" : juce::String (f / 1000.0f, f < 10000.0f ? 1 : 0) + " kHz"; };
    const juce::String what = zoneListenName.isNotEmpty() && zoneListenName != "Band" && zoneListenName != "Cursor" ? zoneListenName + "  " : juce::String();
    const juce::String label = "LISTENING  " + what + fmt (lo) + " - " + fmt (hi);

    // Cuanto pesa esa zona: % de la energia de las barras y dB contra el total.
    // Sin numeros "correctos": solo dice cuanto pesa aqui (y en el fantasma).
    std::array<float, numBars> mine {};
    for (int i = 0; i < numBars; ++i) mine[(size_t) i] = barDb (i);
    bool okMine = false, okGhost = false;
    const float shareNow = zoneShare (mine.data(), lo, hi, okMine);
    const float ghostNow = ghostValid ? zoneShare (ghostBars.data(), lo, hi, okGhost) : 0.0f;
    const bool newZone = std::abs (lo - zoneShareLo) > 0.5f || std::abs (hi - zoneShareHi) > 0.5f;
    zoneShareLo = lo; zoneShareHi = hi;
    const float a = frozen ? 1.0f : 0.07f;                // ~0.5 s a 30 cuadros por segundo
    auto smooth = [&] (float& s, float now, bool ok) { if (! ok) { s = -1.0f; return; } s = (newZone || s < 0.0f) ? now : s + a * (now - s); };
    smooth (zoneShareSmooth, shareNow, okMine);
    smooth (zoneGhostSmooth, ghostNow, okGhost && ghostValid);

    auto pct = [] (float f) { return f >= 0.0995f ? juce::String (juce::roundToInt (f * 100.0f)) + "%" : juce::String (f * 100.0f, 1) + "%"; };
    auto rel = [] (float f) { return juce::String (10.0f * std::log10 (juce::jmax (f, 1.0e-6f)), 1) + " dB vs total"; };
    juce::String line2;
    if (zoneShareSmooth >= 0.0f)
        line2 = pct (zoneShareSmooth) + (audioProcessor.isOnMaster() ? " of the mix" : " of this channel") + "   " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + "   " + rel (zoneShareSmooth);
    else
        line2 = "no signal";
    juce::String line3;
    if (ghostValid && zoneGhostSmooth >= 0.0f)
    {
        line3 = "Ghost " + ghostLabel.toUpperCase() + ":  " + pct (zoneGhostSmooth) + " in this zone";
        const float zc = zoneClash (lo, hi);
        if (zc >= clashShow)
            line3 += "   " + juce::String::charToString ((juce::juce_wchar) 0x00B7) + "   same time " + juce::String (juce::roundToInt (zc * 100.0f)) + "%";
    }

    zoneInfo2 = line2; zoneInfo3 = line3;
    // Escuchando desde la tira de Guide: el peso va dentro del cuadro de esa
    // zona (que ya esta arriba, a un lado). Un solo cuadro, nada encimado.
    if (zoneListen == ZoneListen::guide && guideOn && guideHoverPos.has_value() && zoneAt (guideHoverPos->x) >= 0)
    {
        zoneInfoInGuide = true;
        return;
    }

    const float k = Palette::big (1.0f, 1.35f);
    const auto f1 = juce::FontOptions (12.5f * k, juce::Font::bold).withKerningFactor (0.06f);
    const auto f2 = juce::FontOptions (11.5f * k);
    const float w = juce::jmax (juce::GlyphArrangement::getStringWidth (juce::Font (f1), label),
                                juce::GlyphArrangement::getStringWidth (juce::Font (f2), line2),
                                line3.isNotEmpty() ? juce::GlyphArrangement::getStringWidth (juce::Font (f2), line3) : 0.0f) + 20.0f;
    const float lh = 17.0f * k, h = 8.0f * k + lh * (line3.isNotEmpty() ? 3.0f : 2.0f);
    // Donde ponerlo: a un lado de la zona (nunca encima de lo que suena) y
    // arriba de las barras de ese tramo, para no tapar ninguna.
    const float tilt = currentTilt();
    auto contentTop = [&] (float xa, float xb)
    {
        float top = plot.getBottom();
        for (int i = 0; i < numBars; ++i)
        {
            const float b0 = audioProcessor.getBandFrequency (i), b1 = audioProcessor.getBandFrequency (i + 1);
            if (xFor (b1) < xa || xFor (b0) > xb) continue;
            const float off = tilt * std::log2 (std::sqrt (b0 * b1) / pivotHz);
            float db = juce::jmax (barDb (i), holdDb[(size_t) i]);
            db = juce::jmax (db, sideBarDb (i));
            if (ghostValid) db = juce::jmax (db, ghostBars[(size_t) i]);
            top = juce::jmin (top, juce::jmap (juce::jlimit (minDb, maxDb, db + off), minDb, maxDb, plot.getBottom(), plot.getY()));
        }
        return top;
    };
    const float gap = 8.0f * k, topLimit = plot.getY() + 26.0f * k;      // arriba queda la leyenda (Ghost / Mid / Side)
    juce::Rectangle<float> box;
    if (newZone || zoneBox.isEmpty() || std::abs (zoneBox.getWidth() - w) > 1.0f || std::abs (zoneBox.getHeight() - h) > 1.0f)
    {
        // Zona nueva: elegir lado y altura una vez
        float bestOverlap = 1.0e9f;
        for (const float left : { x0 - gap - w, x1 + gap, juce::jlimit (plot.getX(), plot.getRight() - w, (x0 + x1) * 0.5f - w * 0.5f) })
        {
            if (left < plot.getX() + 2.0f || left + w > plot.getRight() - 2.0f) continue;
            const float ct = contentTop (left, left + w);
            const float y = juce::jmax (topLimit, juce::jmin (ct - gap - h, plot.getBottom() - h - 4.0f * k));
            const float overlap = juce::jmax (0.0f, y + h - ct);
            if (overlap < bestOverlap - 0.5f) { bestOverlap = overlap; box = { left, y, w, h }; }
        }
        if (box.isEmpty())   // zona casi tan ancha como la grafica: arriba al centro
            box = juce::Rectangle<float> (w, h).withCentre ({ plot.getCentreX(), topLimit + h * 0.5f });
    }
    else
    {
        // Misma zona: se queda quieto; solo sube si una barra lo alcanza (nunca baja)
        box = zoneBox;
        const float ct = contentTop (box.getX(), box.getRight());
        if (box.getBottom() + gap > ct)
            box.setY (juce::jmax (topLimit, ct - gap - h));
    }
    zoneBox = box;
    g.setColour (Palette::panel.withAlpha (0.95f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (Palette::warn);
    g.drawRoundedRectangle (box, 4.0f, 1.2f);
    auto rows = box.reduced (0.0f, 4.0f * k);
    g.setFont (f1);
    g.drawText (label, rows.removeFromTop (lh), juce::Justification::centred);
    g.setFont (f2);
    g.setColour (Palette::text);
    g.drawText (line2, rows.removeFromTop (lh), juce::Justification::centred);
    if (line3.isNotEmpty())
    {
        g.setColour (juce::Colour (0xffFFA66B));             // durazno, como el fantasma
        g.drawText (line3, rows.removeFromTop (lh), juce::Justification::centred);
    }
    g.setFont (juce::FontOptions (11.0f));
}

void SpectrumView::mouseDoubleClick (const juce::MouseEvent& e)
{
    // Doble clic en la grafica: reiniciar los picos (sobre todo en hold infinito)
    if (plotArea.contains (e.position))
        resetPeaks();
}

void SpectrumView::mouseMove (const juce::MouseEvent& e)
{
    if (plotArea.contains (e.position)) hoverPos = e.position;
    else                                hoverPos.reset();

    if (guideOn && guideArea.contains (e.position)) guideHoverPos = e.position;
    else                                            guideHoverPos.reset();
}

void SpectrumView::mouseDrag (const juce::MouseEvent& e)
{
    mouseMove (e);
    if (zoneListen != ZoneListen::none)
        updateZoneListen (e.position);
}
void SpectrumView::mouseExit (const juce::MouseEvent&)   { hoverPos.reset(); guideHoverPos.reset(); }

void SpectrumView::paint (juce::Graphics& g)
{
    // Fondo fijo (chasis, visera, bandejas): se arma una vez por tamano
    const float phys = Skin::physicalScale (g);
    if (decorDirty || ! decor.isValid() || decorScale != phys)
    {
        decor = juce::Image (juce::Image::RGB, juce::jmax (1, juce::roundToInt ((float) getWidth() * phys)),
                             juce::jmax (1, juce::roundToInt ((float) getHeight() * phys)), true);
        juce::Graphics dg (decor);
        dg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        dg.addTransform (juce::AffineTransform::scale (phys));
        paintDecor (dg);
        decorScale = phys;
        decorDirty = false;
    }
    g.drawImageTransformed (decor, juce::AffineTransform::scale (1.0f / phys));

    const double now = juce::Time::getMillisecondCounterHiRes();
    const float  dt  = lastPaintMs > 0.0 ? (float) juce::jmin (0.2, (now - lastPaintMs) / 1000.0) : 0.0f;
    lastPaintMs = now;
    frameDt = dt;

    const auto plot = plotArea;
    const float barGap   = juce::jmax (1.0f, plot.getWidth() * 0.004f);
    const float barWidth = (plot.getWidth() - barGap * (float) (numBars - 1)) / (float) numBars;

    static constexpr float ranges[] = { -60.0f, -72.0f, -84.0f };
    static constexpr float tops[]   = { 0.0f, -6.0f, -12.0f, -18.0f };
    maxDb = tops[juce::jlimit (0, 3, (int) std::round (audioProcessor.apvts.getRawParameterValue ("top")->load()))];
    minDb = maxDb + ranges[juce::jlimit (0, 2, (int) std::round (audioProcessor.apvts.getRawParameterValue ("range")->load()))];

    const float refDb = audioProcessor.apvts.getRawParameterValue ("referenceDb")->load();
    const float tilt = currentTilt();
    pivotHz = audioProcessor.apvts.getRawParameterValue ("tiltCustom")->load() > 0.5f
                ? audioProcessor.apvts.getRawParameterValue ("tiltPivot")->load() : 1000.0f;
    const bool  showSide = audioProcessor.apvts.getRawParameterValue ("view")->load() > 0.5f;
    const bool  showBars = audioProcessor.apvts.getRawParameterValue ("style")->load() < 0.5f;
    const bool  infiniteHold = audioProcessor.apvts.getRawParameterValue ("peakHold")->load() > 0.5f;

    auto dbToY = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY());
    };

    // Las bandas son logaritmicas de 20 Hz a 20 kHz
    auto freqToX = [&] (float hz)
    {
        const float t = std::log (hz / 20.0f) / std::log (1000.0f);
        return plot.getX() + t * plot.getWidth();
    };

    g.setFont (juce::FontOptions (fs (11.0f)));
    const float dbLabelW = Palette::big (30.0f, 40.0f), labelH = Palette::big (14.0f, 19.0f);

    // Rejilla de dB cada 12 dB, desde el techo
    for (int db = (int) maxDb; db >= (int) minDb; db -= 12)
    {
        const float y = dbToY ((float) db);
        g.setColour (Palette::grid.withAlpha (0.6f));
        g.drawHorizontalLine ((int) y, plot.getX(), plot.getRight());
        // Techo abajo de 0 dBFS: su numero va en amarillo (aviso discreto)
        g.setColour (db == (int) maxDb && maxDb < 0.0f ? Palette::warn : Palette::textDim);
        g.drawText (juce::String (db), juce::Rectangle<float> (plot.getX() - dbLabelW - 4.0f, y - labelH * 0.5f, dbLabelW, labelH),
                    juce::Justification::centredRight);
    }

    // Barras, peak hold y dB por encima de la referencia
    const bool compactNumbers = barWidth < Palette::big (21.0f, 30.0f);
    updatePlanckLink();

    // Curva: sombras (Mid, y Side encima en M/S) y "+dB" por zona
    if (! showBars)
    {
        drawCurve (g, false, tilt, refDb);
        if (showSide)
            drawCurve (g, true, tilt, refDb);
    }

    for (int i = 0; i < numBars && showBars; ++i)
    {
        // Centro de la banda (media geometrica) para aplicar el tilt
        const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
        const float tiltOff = tilt * std::log2 (centreHz / pivotHz);
        const float raw = barDb (i);
        const float db  = raw + tiltOff;

        const float x   = plot.getX() + (float) i * (barWidth + barGap);
        const float top = dbToY (db);
        const bool over = db > refDb;

        g.setColour (over ? Palette::barOver : Palette::barNormal);
        g.fillRoundedRectangle (juce::Rectangle<float> (x, top, barWidth, plot.getBottom() - top),
                                juce::jmin (2.0f, barWidth * 0.25f));

        // Si el tilt empuja una banda con sonido real por debajo de la grafica,
        // una flechita lo indica: "aqui hay sonido, solo que queda abajo".
        if (db < minDb && raw > -80.0f)
        {
            const float cx = x + barWidth * 0.5f, by = plot.getBottom() - 3.0f;
            const float hw = juce::jmin (5.0f, barWidth * 0.35f);
            juce::Path arrow;
            arrow.addTriangle (cx - hw, by - hw, cx + hw, by - hw, cx, by);
            g.setColour (Palette::barNormal);
            g.fillPath (arrow);
        }

        // Peak hold: normal = quieto 1 s y luego baja; infinito = no baja.
        // Congelado: no cambia. Se guarda sin tilt y se dibuja con tilt.
        auto& hold = holdDb[(size_t) i];
        if (! frozen)
        {
            if (raw >= hold)
            {
                hold = raw;
                holdTime[(size_t) i] = now;
            }
            else if (! infiniteHold && now - holdTime[(size_t) i] > holdMs)
            {
                hold = juce::jmax (raw, hold - holdFallDbPerS * dt);
            }
        }
        const float holdShown = hold + tiltOff;

        if (holdShown > minDb + 1.0f)
        {
            g.setColour (Palette::text.withAlpha (0.9f));
            const float holdH = Palette::big (2.0f, 3.0f);
            g.fillRect (x, dbToY (holdShown) - holdH * 0.5f, barWidth, holdH);
        }

        // Vista M/S: el canal Side como barra angosta cian encima de la Mid
        if (showSide)
        {
            const float sideDb  = sideBarDb (i) + tiltOff;
            const float sideTop = dbToY (sideDb);
            const float sideW   = juce::jmax (2.0f, barWidth * 0.5f);

            if (sideDb > minDb)
            {
                g.setColour (Palette::side.withAlpha (0.9f));
                g.fillRoundedRectangle (juce::Rectangle<float> (x + (barWidth - sideW) * 0.5f, sideTop,
                                                                sideW, plot.getBottom() - sideTop),
                                        juce::jmin (2.0f, sideW * 0.25f));
            }
        }

        // Fase por banda: punto rojo arriba de todo lo de esta barra
        if (phaseRisk (i))
        {
            float yTop = juce::jmin (top, dbToY (holdShown));
            if (showSide)
                yTop = juce::jmin (yTop, dbToY (sideBarDb (i) + tiltOff));
            const float dotY = juce::jmax (plot.getY() + 5.0f, yTop - (over ? 24.0f : 9.0f));
            g.setColour (Palette::danger);
            g.fillEllipse (x + barWidth * 0.5f - 3.5f, dotY - 3.5f, 7.0f, 7.0f);
        }

        // Cuantos dB pasa la referencia (el dato para el threshold del compresor)
        if (over && ! planckLabelsBand (i))
        {
            const float amount = db - refDb;
            const auto text = "+" + (compactNumbers ? juce::String (juce::roundToInt (amount))
                                                    : juce::String (amount, 1));
            const float textH = Palette::big (13.0f, 18.0f);
            const float textY = juce::jmax (plot.getY(), juce::jmin (top, dbToY (holdShown)) - textH - 3.0f);

            g.setColour (Palette::barOver);
            g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
            g.drawText (text, juce::Rectangle<float> (x - 10.0f, textY, barWidth + 20.0f, textH),
                        juce::Justification::centred);
            g.setFont (juce::FontOptions (fs (11.0f)));
        }
    }

    // Eje de frecuencias: valores redondos en su posicion real. Si una
    // etiqueta no cabe junto a la anterior se omite (nunca se corta).
    const float ticks[] = { 30.0f, 50.0f, 100.0f, 200.0f, 500.0f,
                            1000.0f, 2000.0f, 5000.0f, 10000.0f, 20000.0f };
    const float labelW  = Palette::big (34.0f, 44.0f);
    float lastRight = -1.0e9f;

    for (float hz : ticks)
    {
        const float x = freqToX (hz);
        auto box = juce::Rectangle<float> (x - labelW * 0.5f, plot.getBottom() + 6.0f, labelW, labelH);

        if (box.getX() < plot.getX() - 4.0f)          box.setX (plot.getX() - 4.0f);
        if (box.getRight() > plot.getRight() + 4.0f)  box.setX (plot.getRight() + 4.0f - labelW);

        if (box.getX() < lastRight + 6.0f)
            continue;

        g.setColour (Palette::grid);
        g.drawVerticalLine ((int) x, plot.getBottom(), plot.getBottom() + 4.0f);
        g.setColour (Palette::textDim);
        g.drawText (frequencyLabel (hz), box, juce::Justification::centred);
        lastRight = box.getRight();
    }

    // Linea horizontal de referencia (umbral objetivo de compresion)
    g.setColour (Palette::referenceLine);
    if (Palette::large())
        g.fillRect (plot.getX(), dbToY (refDb) - 1.0f, plot.getWidth(), 2.0f);
    else
        g.drawHorizontalLine ((int) dbToY (refDb), plot.getX(), plot.getRight());

    // Leyenda de la vista M/S
    if (showSide)
    {
        const float k = Palette::big (1.0f, 1.35f);
        auto legend = juce::Rectangle<float> (plot.getRight() - 118.0f * k, plot.getY() + 6.0f, 118.0f * k, 14.0f * k);
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        g.setColour (Palette::barNormal);
        g.fillRect (legend.getX(), legend.getCentreY() - 4.0f * k, 8.0f * k, 8.0f * k);
        g.drawText ("MID", legend.withTrimmedLeft (12.0f * k).withWidth (40.0f * k), juce::Justification::centredLeft);
        g.setColour (Palette::side);
        g.fillRect (legend.getX() + 56.0f * k, legend.getCentreY() - 4.0f * k, 8.0f * k, 8.0f * k);
        g.drawText ("SIDE", legend.withTrimmedLeft (68.0f * k), juce::Justification::centredLeft);
    }

    // Fase por banda: tira roja sobre el eje en las bandas que se cancelarian
    // en mono (en barras y en curva, en Sum y en M/S)
    for (int i = 0; i < numBars; ++i)
    {
        if (! phaseRisk (i))
            continue;
        float x0, x1;
        if (showBars)
        {
            x0 = plot.getX() + (float) i * (barWidth + barGap);
            x1 = x0 + barWidth;
        }
        else
        {
            x0 = freqToX (audioProcessor.getBandFrequency (i));
            x1 = freqToX (audioProcessor.getBandFrequency (i + 1));
        }
        g.setColour (Palette::danger);
        g.fillRect (juce::Rectangle<float> (x0, plot.getBottom() - 4.0f, x1 - x0, 4.0f));
    }

    // Choque con el fantasma: tira durazno rayada (arriba de la de fase) en
    // las bandas donde los dos suenan fuertes al mismo tiempo
    if (ghostValid)
    {
        const float sk = Palette::big (1.0f, 1.35f);
        const float sh = 9.0f * sk, sy = plot.getBottom() - 4.0f - 2.0f - sh;
        for (int i = 0; i < numBars; ++i)
        {
            const float f = clashFrac[(size_t) i];
            if (f < clashShow)
                continue;
            float x0, x1;
            if (showBars) { x0 = plot.getX() + (float) i * (barWidth + barGap); x1 = x0 + barWidth; }
            else          { x0 = freqToX (audioProcessor.getBandFrequency (i)); x1 = freqToX (audioProcessor.getBandFrequency (i + 1)); }
            const auto r = juce::Rectangle<float> (x0, sy, x1 - x0, sh);
            const float a = 1.0f;   // solo marca DONDE hay choque; el cuanto va en el texto al pasar el mouse
            const juce::Colour peach = clashColour;
            // Fondo oscuro para que se lea encima de las barras (en FL se perdia)
            g.setColour (juce::Colour (0xe0120818));
            g.fillRect (r);
            g.setColour (peach.withAlpha (a * 0.30f));
            g.fillRect (r);
            g.setColour (peach.withAlpha (a));
            g.drawRect (r, 1.0f);
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (r.toNearestInt());
            g.setColour (peach.withAlpha (a));
            for (float x = r.getX() - sh; x < r.getRight(); x += 4.0f * sk)
                g.drawLine (x, r.getBottom(), x + sh, r.getY(), 1.6f * sk);
        }
    }

    // Leyenda de las marcas de abajo (1.7): solo cuando hay alguna, en el
    // segundo renglon de la derecha (el primero es GHOST / MID SIDE)
    {
        bool anyRisk = false, anyClash = false;
        for (int i = 0; i < numBars; ++i)
        {
            anyRisk  = anyRisk  || phaseRisk (i);
            anyClash = anyClash || (ghostValid && clashFrac[(size_t) i] >= clashShow);
        }
        if (anyRisk || anyClash)
        {
            const float lk = Palette::big (1.0f, 1.35f);
            g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
            const juce::String riskText = "PHASE RISK", clashText = "CLASH";
            const float sw = 8.0f * lk, pad = 4.0f * lk, gapItems = 12.0f * lk;
            auto itemW = [&] (const juce::String& t) { return sw + pad + juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t); };
            const float total = (anyRisk ? itemW (riskText) : 0.0f) + (anyClash ? itemW (clashText) : 0.0f)
                              + (anyRisk && anyClash ? gapItems : 0.0f);
            const float rowY = plot.getY() + 6.0f + 14.0f * lk + 3.0f * lk, rowH = 14.0f * lk;
            float x = plot.getRight() - total;
            const float cy = rowY + rowH * 0.5f;

            if (anyClash)
            {
                const juce::Colour peach = clashColour;
                const auto sq = juce::Rectangle<float> (x, cy - sw * 0.5f, sw, sw);
                g.setColour (peach.withAlpha (0.35f));
                g.fillRect (sq);
                {
                    juce::Graphics::ScopedSaveState ss (g);
                    g.reduceClipRegion (sq.toNearestInt());
                    g.setColour (peach);
                    for (float hx = sq.getX() - sw; hx < sq.getRight(); hx += 3.0f * lk)
                        g.drawLine (hx, sq.getBottom(), hx + sw, sq.getY(), 1.2f * lk);
                }
                g.setColour (peach);
                g.drawText (clashText, juce::Rectangle<float> (x + sw + pad, rowY, itemW (clashText) - sw - pad + 2.0f, rowH),
                            juce::Justification::centredLeft);
                x += itemW (clashText) + gapItems;
            }
            if (anyRisk)
            {
                g.setColour (Palette::danger);
                g.fillEllipse (x + 0.5f, cy - 3.5f * lk, 7.0f * lk, 7.0f * lk);
                g.drawText (riskText, juce::Rectangle<float> (x + sw + pad, rowY, itemW (riskText) - sw - pad + 2.0f, rowH),
                            juce::Justification::centredLeft);
            }
            g.setFont (juce::FontOptions (11.0f));
        }
    }

    // Congelado: aviso en la esquina de la grafica
    if (frozen)
    {
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        g.setColour (Palette::barOver);
        g.drawText ("FROZEN", juce::Rectangle<float> (plot.getX() + 8.0f, plot.getY() + 6.0f, 110.0f, labelH),
                    juce::Justification::centredLeft);
        g.setFont (juce::FontOptions (11.0f));
    }

    updateGhost (! showBars);
    updateClash();
    drawGhost (g, tilt, showBars, showSide);
    drawPlanckLink (g, tilt, showBars, refDb);
    updateBeforeCapture();
    drawBefore (g, tilt, showBars);

    // Techo abajo de 0 dBFS: las barras que lo rebasan se marcan arriba (hay
    // espacio real hasta el clip; solo no caben en la grafica)
    if (maxDb < 0.0f)
    {
        if (showBars)
        {
            g.setColour (Palette::warn);
            for (int i = 0; i < numBars; ++i)
            {
                const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
                const float db = barDb (i) + tilt * std::log2 (centreHz / pivotHz);
                if (db > maxDb + 0.5f)
                    g.fillRect (juce::Rectangle<float> (plot.getX() + (float) i * (barWidth + barGap), plot.getY(), barWidth, 3.0f));
            }
        }
    }

    if (guideOn)
        drawGuideStrip (g, tilt, refDb, showBars);

    drawZoneListen (g);
    // Mientras se escucha una zona, la lectura del mouse se esconde (estorbaba
    // con el aviso; la franja ya dice que suena)
    if (noteFamily && ! showBars && ! audioProcessor.isZoneListening())
        drawNoteFamily (g, tilt);
    if (! audioProcessor.isZoneListening())
        drawHover (g, tilt, refDb, showBars, showSide, barWidth, barGap);

    if (guideOn)
        drawGuideInfo (g, tilt, refDb, showBars);

    drawLevelMeter (g);
    drawReadouts (g);
}

void SpectrumView::drawHover (juce::Graphics& g, float tilt, float refDb, bool showBars, bool showSide,
                              float barWidth, float barGap)
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    if (! hoverPos.has_value() || ! plotArea.contains (*hoverPos))
        return;

    const auto plot = plotArea;
    auto dbToY = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY());
    };

    float x = hoverPos->x;
    float snappedHz = 0.0f;
    // Shift = lectura fija donde esta el mouse (se revisa al momento, aunque
    // el mouse no se mueva; en un plugin no siempre llegan eventos de teclado)
    const bool exact = hoverExact || juce::ModifierKeys::getCurrentModifiersRealtime().isShiftDown();
    bool fixedShown = false;
    juce::StringArray lines;
    float midShown = -200.0f, sideShown = -200.0f;

    if (showBars)
    {
        // Barras: la banda bajo el mouse
        const int i = juce::jlimit (0, numBars - 1, (int) ((x - plot.getX()) / (barWidth + barGap)));
        const float loHz = audioProcessor.getBandFrequency (i), hiHz = audioProcessor.getBandFrequency (i + 1);
        const float tiltOff = tilt * std::log2 (std::sqrt (loHz * hiHz) / pivotHz);
        const float bx = plot.getX() + (float) i * (barWidth + barGap);
        x = bx + barWidth * 0.5f;
        midShown  = barDb (i) + tiltOff;
        sideShown = sideBarDb (i) + tiltOff;

        g.setColour (Palette::text.withAlpha (0.10f));
        g.fillRect (juce::Rectangle<float> (bx - 1.0f, plot.getY(), barWidth + 2.0f, plot.getHeight()));

        const juce::String dash (juce::CharPointer_UTF8 ("\xe2\x80\x93"));
        lines.add (hiHz < 1000.0f ? juce::String (juce::roundToInt (loHz)) + dash + juce::String (juce::roundToInt (hiHz)) + " Hz"
                                  : juce::String (loHz / 1000.0f, loHz < 10000.0f ? 2 : 1) + dash
                                      + juce::String (hiHz / 1000.0f, hiHz < 10000.0f ? 2 : 1) + " kHz");
    }
    else
    {
        // Curva: el valor de la curva en la frecuencia del mouse, o en el pico
        // mas cercano (hasta 1/3 de octava) para leer su frecuencia y nota
        // exactas. Shift = exactamente donde esta el mouse.
        const float t0  = juce::jlimit (0.0f, 1.0f, (x - plot.getX()) / plot.getWidth());
        float hz = 20.0f * std::pow (1000.0f, t0);
        float peakLevel = -200.0f;
        if (! exact)
        {
            const int n = frozen ? frozenPeakCount : audioProcessor.getPeaks (peakBuf);
            const auto& peaks = frozen ? frozenPeaks : peakBuf;
            float bestDist = 1.0f / 3.0f;
            for (int i = 0; i < n; ++i)
            {
                const float d = std::abs (std::log2 (peaks[(size_t) i].hz / hz));
                if (d < bestDist && peaks[(size_t) i].db > minDb)
                {
                    bestDist  = d;
                    peakLevel = peaks[(size_t) i].db;
                    snappedHz = peaks[(size_t) i].hz;
                }
            }
            if (peakLevel > -200.0f)
            {
                // Mismo pico (menos de ~60 cents de diferencia): se promedia en
                // escala de notas para que los cents no bailen; otro pico o una
                // nota nueva: la lectura salta directo.
                if (shownPeakHz > 0.0f && std::abs (std::log2 (snappedHz / shownPeakHz)) < 0.05f && ! frozen)
                    shownPeakHz = std::exp2 (std::log2 (shownPeakHz) + 0.12f * (std::log2 (snappedHz) - std::log2 (shownPeakHz)));
                else
                    shownPeakHz = snappedHz;
                hz = shownPeakHz;
            }
            else
            {
                shownPeakHz = 0.0f;
            }
        }
        const bool  onPeak = peakLevel > -200.0f;
        const float t   = juce::jlimit (0.0f, 1.0f, std::log (hz / 20.0f) / std::log (1000.0f));
        x = plot.getX() + t * plot.getWidth();
        const float pos = t * (float) (P::numCurvePoints - 1);
        const int   k   = juce::jlimit (0, P::numCurvePoints - 2, (int) pos);
        const float f   = pos - (float) k;
        const float tiltOff = tilt * std::log2 (hz / pivotHz);
        auto valueAt = [&] (bool side) { return curveDb (k, side) + (curveDb (k + 1, side) - curveDb (k, side)) * f; };
        midShown  = onPeak ? peakLevel + tiltOff : valueAt (false) + tiltOff;
        sideShown = valueAt (true) + tiltOff;

        const juce::String hzText = hz < 100.0f ? juce::String (hz, 1) + " Hz"
                                  : hz < 1000.0f ? juce::String (juce::roundToInt (hz)) + " Hz"
                                                 : juce::String (hz / 1000.0f, 2) + " kHz";
        // En el sub las notas estan a 2-3 Hz una de otra: la nota es aproximada
        const juce::String approx = hz < 60.0f ? juce::String (juce::CharPointer_UTF8 ("\xe2\x89\x88")) : juce::String();
        fixedShown = exact;
        lines.add ((onPeak ? "Peak " : exact ? "Fixed " : "") + hzText + "   " + approx + noteName (hz));
        if (onPeak && hz < 60.0f)
            lines.add ("(approx. note in the sub)");
    }

    // Lineas: vertical en la frecuencia; horizontal desde el punto de la
    // senal hasta la escala de dB (se lee el nivel real, no el del mouse)
    const float midY = dbToY (midShown);
    g.setColour (fixedShown ? Palette::barOver.withAlpha (0.75f) : Palette::text.withAlpha (0.35f));
    g.drawVerticalLine ((int) x, plot.getY(), plot.getBottom());
    if (midShown > minDb)
        g.drawHorizontalLine ((int) midY, plot.getX(), x);

    auto dot = [&] (float y, juce::Colour c)
    {
        g.setColour (Palette::background);
        g.fillEllipse (x - 4.5f, y - 4.5f, 9.0f, 9.0f);
        g.setColour (c);
        g.fillEllipse (x - 3.0f, y - 3.0f, 6.0f, 6.0f);
    };
    if (showSide && sideShown > minDb) dot (dbToY (sideShown), Palette::side);
    if (midShown > minDb)              dot (midY, Palette::barOver);

    auto dbText = [] (float v) { return v <= -99.0f ? juce::String ("--") : juce::String (v, 1) + " dB"; };
    lines.add ((showSide ? "Mid  " : "") + dbText (midShown));
    if (showSide)
        lines.add ("Side " + dbText (sideShown));

    // M/S: distancia Side-Mid ya restada, y que significa. En una banda,
    // M^2 - S^2 = L*R, asi que la correlacion de esa zona sale de los dos
    // niveles; mismos limites y palabras que la pestana Phase.
    juce::String gapLine, verdict;
    juce::Colour verdictColour = Palette::textDim;
    if (showSide && midShown > -99.0f && sideShown > -99.0f)
    {
        const float gap = midShown - sideShown;          // el tilt se cancela
        gapLine = "Side " + juce::String (std::abs (gap), 1) + (gap >= 0.0f ? " dB below Mid" : " dB above Mid");

        const float ratio = std::pow (10.0f, -gap / 10.0f);  // potencia Side / Mid
        const float corr  = (1.0f - ratio) / (1.0f + ratio);
        if (corr >= 0.9f)                            { verdict = "Mostly mono";              verdictColour = Palette::ok; }
        else if (corr >= PhaseAnalyzer::warnBelow)   { verdict = "Stereo, mono-safe";        verdictColour = Palette::ok; }
        else if (corr >= PhaseAnalyzer::dangerBelow) { verdict = "Wide - check in mono";     verdictColour = Palette::warn; }
        else                                         { verdict = "Phase cancellation risk";  verdictColour = Palette::danger; }
    }

    // Banda marcada por el aviso de fase: veredicto sostenido + que revisar
    const int   hoverBand = showBars ? juce::jlimit (0, numBars - 1, (int) ((hoverPos->x - plot.getX()) / (barWidth + barGap)))
                                     : bandAt (20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (hoverPos->x - plot.getX()) / plot.getWidth())));
    const bool  bandRisk  = phaseRisk (hoverBand);
    if (bandRisk)
    {
        verdict = "Phase cancellation risk";
        verdictColour = Palette::danger;
    }

    juce::String refLine;
    if (midShown > -99.0f)
    {
        const float diff = midShown - refDb;
        refLine = (diff >= 0.0f ? "+" + juce::String (diff, 1) + " over ref" : juce::String (diff, 1) + " below ref");
    }
    const bool bandClash = ghostValid && clashFrac[(size_t) hoverBand] >= clashShow;
    if (std::abs (tilt) > 0.01f)
        lines.add ("(tilt " + juce::String (tilt, 1) + " dB/oct"
                   + (std::abs (pivotHz - 1000.0f) > 0.5f ? " @ " + frequencyLabel (pivotHz) + "Hz" : juce::String()) + ")");

    // Cuadro junto al cursor, siempre dentro de la grafica
    const float k = Palette::big (1.0f, 1.35f);
    const float rowH = 15.0f * k;
    g.setFont (juce::FontOptions (fs (11.5f)));
    const int rows = lines.size() + (refLine.isNotEmpty() ? 1 : 0) + (gapLine.isNotEmpty() ? 1 : 0)
                   + (verdict.isNotEmpty() ? 1 : 0) + (bandRisk ? 1 : 0) + (bandClash ? 2 : 0);
    const float w = ((gapLine.isNotEmpty() || bandRisk || bandClash) ? 232.0f : (lines[0].startsWith ("Peak") || lines[0].startsWith ("Fixed")) ? 190.0f : 150.0f) * k, h = 8.0f + rowH * (float) rows;
    float bx = hoverPos->x + 14.0f, by = hoverPos->y + 14.0f;
    if (bx + w > plot.getRight()) bx = hoverPos->x - 14.0f - w;
    if (by + h > plot.getBottom()) by = hoverPos->y - 14.0f - h;
    const auto box = juce::Rectangle<float> (bx, juce::jmax (plot.getY(), by), w, h);

    g.setColour (Palette::panel.withAlpha (0.94f));
    g.fillRoundedRectangle (box, 4.0f);
    // Fija (Shift): borde lila y la primera linea en "pastilla" lila, para
    // que se distinga de un vistazo de la lectura que brinca al pico
    g.setColour (fixedShown ? Palette::barOver : Palette::grid);
    g.drawRoundedRectangle (box, 4.0f, fixedShown ? 1.6f : 1.0f);

    auto row = box.reduced (8.0f, 4.0f).withHeight (rowH);
    for (int i = 0; i < lines.size(); ++i)
    {
        const bool isSide = lines[i].startsWith ("Side");
        if (i == 0 && fixedShown)
        {
            g.setColour (Palette::barOver);
            g.fillRoundedRectangle (row.expanded (4.0f, 0.0f).reduced (0.0f, 1.0f), 3.0f);
            g.setColour (Palette::background);
        }
        else
        {
            g.setColour (i == 0 ? Palette::text : isSide ? Palette::side : lines[i].startsWith ("(") ? Palette::textDim : Palette::barOver);
        }
        g.drawText (lines[i], row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
    }
    if (gapLine.isNotEmpty())
    {
        g.setColour (Palette::text);
        g.drawText (gapLine, row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
    }
    if (verdict.isNotEmpty())
    {
        g.setColour (verdictColour);
        g.drawText (verdict, row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
    }
    if (bandRisk)
    {
        g.setColour (Palette::textDim);
        g.drawText ("Check: polarity, L/R delay, widener", row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
    }
    if (bandClash)
    {
        g.setColour (clashColour);
        g.drawText ("Loud at the same time as " + ghostLabel.toUpperCase() + ": "
                    + juce::String (juce::roundToInt (clashFrac[(size_t) hoverBand] * 100.0f)) + "%", row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
        g.setColour (Palette::textDim);
        g.drawText ("Sidechain or EQ makes them take turns", row, juce::Justification::centredLeft);
        row.translate (0.0f, rowH);
    }
    if (refLine.isNotEmpty())
    {
        g.setColour (midShown > refDb ? Palette::barOver : Palette::textDim);
        g.drawText (refLine, row, juce::Justification::centredLeft);
    }
    g.setFont (juce::FontOptions (11.0f));
}

juce::Colour SpectrumView::filamentColour (float heat) const
{
    // Escala de cuerpo negro de la serie: rojo apagado -> naranja -> amarillo -> casi blanco
    static const juce::Colour warm[] = { juce::Colour (0xff4a1206), juce::Colour (0xffb8300e), juce::Colour (0xffff7a1a),
                                         juce::Colour (0xffffc35a), juce::Colour (0xfffff3dc) };
    // Variante luz negra (la marca): violeta oscuro -> morado -> lila -> casi blanco
    static const juce::Colour uv[] = { juce::Colour (0xff2a1250), juce::Colour (0xff5a2aa8), juce::Colour (0xff9a6cf0),
                                       juce::Colour (0xffd8c0ff), juce::Colour (0xfffaf4ff) };
    const auto* stops = filamentViolet ? uv : warm;
    const float x = juce::jlimit (0.0f, 1.0f, heat) * 4.0f;
    const int i = juce::jmin (3, (int) x);
    return stops[i].interpolatedWith (stops[i + 1], x - (float) i);
}

// La familia de la nota: el pico bajo el mouse, su fundamental y sus armonicos.
// Ensena que un pico en 220 Hz puede ser parte del mismo bajo de 55 Hz.
void SpectrumView::drawNoteFamily (juce::Graphics& g, float tilt)
{
    if (! hoverPos.has_value() || ! plotArea.contains (*hoverPos)) return;
    const auto plot = plotArea;
    auto freqToX = [&] (float hz) { return plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth(); };
    auto dbToY   = [&] (float db) { return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY()); };

    const int n = frozen ? frozenPeakCount : audioProcessor.getPeaks (peakBuf);
    const auto& peaks = frozen ? frozenPeaks : peakBuf;
    if (n <= 0) return;

    // 1) el pico mas cercano al mouse (hasta 1/3 de octava)
    const float mouseHz = 20.0f * std::pow (1000.0f, juce::jlimit (0.0f, 1.0f, (hoverPos->x - plot.getX()) / plot.getWidth()));
    int hov = -1; float best = 1.0f / 3.0f;
    for (int i = 0; i < n; ++i)
    {
        const float d = std::abs (std::log2 (peaks[(size_t) i].hz / mouseHz));
        if (d < best && peaks[(size_t) i].db > minDb) { best = d; hov = i; }
    }
    if (hov < 0) return;
    const float fHov = peaks[(size_t) hov].hz, dbHov = peaks[(size_t) hov].db;

    // pico que coincide con una frecuencia (tolerancia ~1/4 de semitono + margen de la FFT en graves)
    auto findPeak = [&] (float hz) -> int
    {
        const float tol = juce::jmax (0.015f, 0.8f / hz);   // relativo (~1/4 de semitono; en graves, ~1 Hz)
        int r = -1; float bd = tol;
        for (int i = 0; i < n; ++i)
        {
            const float d = std::abs (peaks[(size_t) i].hz / hz - 1.0f);
            if (d < bd) { bd = d; r = i; }
        }
        return r;
    };

    // 2) la fundamental: de los divisores 1..6, el que explica mejor la serie (fraccion de armonicos
    //    1..8 presentes), con pico propio y no mucho mas bajo que el pico del mouse
    float f0 = fHov; int harmonicOfHov = 1; float bestFrac = -1.0f;
    for (int k = 1; k <= 6; ++k)
    {
        const float cand = fHov / (float) k;
        if (cand < 20.0f) break;
        const int pi = k == 1 ? hov : findPeak (cand);
        if (pi < 0 || peaks[(size_t) pi].db < dbHov - 24.0f) continue;
        const float base = peaks[(size_t) pi].hz;
        int present = 0, expected = 0;
        for (int m = 1; m <= 8 && base * (float) m < 20000.0f; ++m)
        {
            ++expected;
            const int hpi = findPeak (base * (float) m);
            if (hpi >= 0 && peaks[(size_t) hpi].db > peaks[(size_t) pi].db - 45.0f) ++present;
        }
        const float frac = expected > 0 ? (float) present / (float) expected : 0.0f;
        if (frac > bestFrac + 0.05f || (frac >= bestFrac - 0.05f && k > harmonicOfHov && frac >= 0.6f))
        { bestFrac = frac; f0 = base; harmonicOfHov = k; }
    }
    if (bestFrac < 0.5f) { f0 = fHov; harmonicOfHov = 1; }
    const float f0Db = peaks[(size_t) juce::jmax (0, findPeak (f0))].db;

    // 3) dibujar la familia: punto lleno = armonico presente, aro = falta
    const auto famCol = Palette::side;   // cian: se distingue del lila de las barras/curva
    int found = 0;
    for (int m = 1; m <= 10 && f0 * (float) m < 20000.0f; ++m)
    {
        const float hz = f0 * (float) m;
        const float x = freqToX (hz);
        const int pi = findPeak (hz);
        if (pi >= 0 && peaks[(size_t) pi].db > f0Db - 45.0f)
        {
            ++found;
            const float y = dbToY (peaks[(size_t) pi].db + tilt * std::log2 (peaks[(size_t) pi].hz / pivotHz));
            g.setColour (famCol.withAlpha (0.18f));
            g.drawVerticalLine (juce::roundToInt (x), y, plot.getBottom());
            const float r = m == 1 ? 5.0f : 3.6f;
            g.setColour (famCol);
            g.fillEllipse (x - r, y - r, r * 2, r * 2);
            if (m <= 8)
            {
                g.setFont (juce::FontOptions (fs (9.5f), juce::Font::bold));
                // la etiqueta va abajo del punto, para no chocar con los "+dB" de arriba
                g.drawText (m == 1 ? juce::String ("1") : juce::String::charToString (0x00d7) + juce::String (m),
                            juce::Rectangle<float> (x - 14.0f, y + r + 2.0f, 28.0f, 12.0f), juce::Justification::centred, false);
            }
        }
        else if (m <= 8)
        {
            g.setColour (famCol.withAlpha (0.45f));
            g.drawEllipse (x - 3.0f, plot.getBottom() - 9.0f, 6.0f, 6.0f, 1.0f);
        }
    }

    // 4) explicacion
    const juce::String note = noteName (f0);
    const juce::String f0Txt = f0 < 1000.0f ? juce::String (juce::roundToInt (f0)) : frequencyLabel (f0);
    juce::String l1 = "HARMONIC FAMILY  " + note + "  " + f0Txt + " Hz  ·  " + juce::String (found) + " harmonics";
    juce::String l2;
    if (harmonicOfHov > 1)
    {
        static const char* ord[] = { "", "1st", "2nd", "3rd", "4th", "5th", "6th" };
        l2 = juce::String (bestFrac < 0.75f ? "Probably: this" : "This") + " peak (" + juce::String (juce::roundToInt (fHov)) + " Hz) is the " + ord[harmonicOfHov] + " harmonic of " + note
           + ": part of the same sound, not a separate problem.";
    }
    else
        l2 = "Dots = its harmonics. Cutting one changes the tone of this note.";
    g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
    const float w = juce::jmax (juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), l1),
                                juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), l2)) + 20.0f;
    const auto box = juce::Rectangle<float> (plot.getRight() - w - 8.0f, plot.getY() + 8.0f, w, 36.0f);
    g.setColour (Palette::background.withAlpha (0.85f)); g.fillRoundedRectangle (box, 4.0f);
    g.setColour (famCol.withAlpha (0.6f)); g.drawRoundedRectangle (box, 4.0f, 1.0f);
    g.setColour (famCol); g.drawText (l1, box.withHeight (18.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
    g.setFont (juce::FontOptions (fs (10.0f)));
    g.setColour (Palette::text); g.drawText (l2, box.withTrimmedTop (17.0f).withHeight (17.0f).reduced (10.0f, 0.0f), juce::Justification::centredLeft, false);
}

void SpectrumView::drawCurve (juce::Graphics& g, bool side, float tilt, float refDb)
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    const auto plot = plotArea;

    auto dbToY = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb - 6.0f, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY());
    };
    auto freqToX = [&] (float hz)
    {
        return plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth();
    };

    // Puntos de la curva (con tilt). La linea pasa EXACTAMENTE por cada
    // punto medido: curvas tipo Catmull-Rom con los puntos de control
    // limitados entre sus vecinos, asi nunca dibuja picos que no existen.
    std::array<float, P::numCurvePoints> dbs;
    std::array<juce::Point<float>, P::numCurvePoints> pts;
    for (int i = 0; i < P::numCurvePoints; ++i)
    {
        const float hz = P::getCurveFrequency (i);
        dbs[(size_t) i] = curveDb (i, side) + tilt * std::log2 (hz / pivotHz);
        pts[(size_t) i] = { freqToX (hz), juce::jmin (plot.getBottom(), dbToY (dbs[(size_t) i])) };
    }

    juce::Path line;
    line.startNewSubPath (pts[0]);
    for (int i = 1; i < P::numCurvePoints; ++i)
    {
        const auto p0 = pts[(size_t) juce::jmax (0, i - 2)], p1 = pts[(size_t) i - 1];
        const auto p2 = pts[(size_t) i], p3 = pts[(size_t) juce::jmin (P::numCurvePoints - 1, i + 1)];
        const float lo = juce::jmin (p1.y, p2.y), hi = juce::jmax (p1.y, p2.y);
        juce::Point<float> c1 (p1.x + (p2.x - p0.x) / 6.0f, juce::jlimit (lo, hi, p1.y + (p2.y - p0.y) / 6.0f));
        juce::Point<float> c2 (p2.x - (p3.x - p1.x) / 6.0f, juce::jlimit (lo, hi, p2.y - (p3.y - p1.y) / 6.0f));
        line.cubicTo (c1, c2, p2);
    }

    juce::Path area (line);
    area.lineTo (plot.getRight(), plot.getBottom());
    area.lineTo (plot.getX(), plot.getBottom());
    area.closeSubPath();

    g.saveState();
    g.reduceClipRegion (plot.toNearestInt());

    // Sombra: relleno que se desvanece hacia abajo y un borde suave
    const auto base = side ? Palette::side : Palette::barNormal;
    g.setGradientFill (juce::ColourGradient (base.withAlpha (side ? 0.40f : 0.70f), 0.0f, plot.getY(),
                                             base.withAlpha (side ? 0.08f : 0.18f), 0.0f, plot.getBottom(), false));
    g.fillPath (area);

    if (! side)
    {
        // Lo que pasa la referencia, resaltado (el dato para comprimir)
        const float refY = dbToY (refDb);
        g.saveState();
        g.reduceClipRegion (juce::Rectangle<float>::leftTopRightBottom (plot.getX(), plot.getY(), plot.getRight(), refY).toNearestInt());
        g.setColour (Palette::barOver.withAlpha (0.85f));
        g.fillPath (area);
        g.restoreState();
    }

    if (filamentCurve && ! side)
    {
        // Filamento: un solo degradado horizontal; el color de cada punto sale de su energia
        // con la escala de cuerpo negro. Calor: sube rapido, baja lento (como el alambre).
        juce::ColourGradient grad (filamentColour (0.0f), plot.getX(), 0.0f, filamentColour (0.0f), plot.getRight(), 0.0f, false);
        grad.clearColours();
        for (int i = 0; i < P::numCurvePoints; i += 3)
        {
            // el maximo del tramo, para que un pico angosto no se quede apagado
            float peakDb = dbs[(size_t) i];
            for (int j = juce::jmax (0, i - 1); j <= juce::jmin (P::numCurvePoints - 1, i + 1); ++j) peakDb = juce::jmax (peakDb, dbs[(size_t) j]);
            const float target = juce::jlimit (0.0f, 1.0f, (peakDb - (refDb - 30.0f)) / 34.0f);
            auto& h = filamentHeat[(size_t) i];
            h = target > h ? h + (target - h) * 0.5f : juce::jmax (target, h - 0.035f);
            grad.addColour (juce::jlimit (0.0, 1.0, (double) ((pts[(size_t) i].x - plot.getX()) / plot.getWidth())), filamentColour (h));
        }
        // Resplandor falso: dos trazos anchos y transparentes debajo (sin desenfoque real)
        g.setGradientFill (grad);
        g.setOpacity (0.20f);
        g.strokePath (line, juce::PathStrokeType (5.0f, juce::PathStrokeType::mitered, juce::PathStrokeType::butt));
        g.setOpacity (1.0f);
        g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    else
    {
        g.setColour ((side ? Palette::side : Palette::barOver).withAlpha (0.9f));
        g.strokePath (line, juce::PathStrokeType (1.2f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Hold infinito: linea fina con el maximo de la curva en toda la cancion
    if (audioProcessor.apvts.getRawParameterValue ("peakHold")->load() > 0.5f)
    {
        auto& holds = side ? curveHoldSide : curveHoldMid;
        juce::Path maxLine;
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            const float hz = P::getCurveFrequency (i);
            if (! frozen)
                holds[(size_t) i] = juce::jmax (holds[(size_t) i], curveDb (i, side));
            const juce::Point<float> pt (freqToX (hz), juce::jmin (plot.getBottom(), dbToY (holds[(size_t) i] + tilt * std::log2 (hz / pivotHz))));
            if (i == 0) maxLine.startNewSubPath (pt); else maxLine.lineTo (pt);
        }
        g.setColour ((side ? Palette::side : Palette::text).withAlpha (0.55f));
        g.strokePath (maxLine, juce::PathStrokeType (0.8f));
    }
    g.restoreState();

    // "+dB" una vez por cada zona que pasa la referencia, en su punto mas alto
    if (! side)
    {
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        const float k = Palette::big (1.0f, 1.35f);
        float lastRight = -1.0e9f;
        int labels = 0;
        for (int i = 0; i < P::numCurvePoints && labels < 8; )
        {
            if (dbs[(size_t) i] <= refDb) { ++i; continue; }
            int best = i;
            while (i < P::numCurvePoints && dbs[(size_t) i] > refDb)
            {
                if (dbs[(size_t) i] > dbs[(size_t) best]) best = i;
                ++i;
            }
            const float amount = dbs[(size_t) best] - refDb;
            if (amount < 0.5f) continue;
            const auto p = pts[(size_t) best];
            auto box = juce::Rectangle<float> (p.x - 20.0f * k, juce::jmax (plot.getY(), p.y - 17.0f * k), 40.0f * k, 13.0f * k);
            if (box.getX() < lastRight + 2.0f) continue;
            g.setColour (Palette::barOver);
            g.drawText ("+" + juce::String (amount, 1), box, juce::Justification::centred);
            lastRight = box.getRight();
            ++labels;
        }
        g.setFont (juce::FontOptions (11.0f));
    }
}

void SpectrumView::drawLevelMeter (juce::Graphics& g)
{
    auto& meter = audioProcessor.getLevelMeter();
    const double now = juce::Time::getMillisecondCounterHiRes();
    const float dt = frameDt;   // segundos desde el cuadro anterior

    // Medidor segmentado: dos columnas (L y R) de rayas horizontales,
    // RMS como relleno y el pico como una raya brillante.
    const float colGap = 4.0f;
    const float colW   = (meterArea.getWidth() - colGap) * 0.5f;
    const float pitch  = 4.0f, segH = 3.0f;

    // El medidor L/R siempre va en dBFS reales (0 arriba), aunque la grafica
    // tenga el techo mas abajo: sus zonas (-1 dB rojo) son absolutas.
    const float mMax = 0.0f, mMin = minDb - maxDb;
    auto dbToY = [&] (float db)
    {
        return juce::jmap (juce::jlimit (mMin, mMax, db), mMin, mMax, meterArea.getBottom(), meterArea.getY());
    };

    auto dbForY = [&] (float y)
    {
        return juce::jmap (y, meterArea.getBottom(), meterArea.getY(), mMin, mMax);
    };

    // Zonas de intensidad: morado (bajo), lila (-12 a -6), amarillo (-6 a -1),
    // rojo (arriba de -1 dB, el limite que piden las plataformas).
    auto zoneColour = [] (float db)
    {
        if (db > -1.0f)  return Palette::danger;
        if (db > -6.0f)  return Palette::warn;
        if (db > -12.0f) return Palette::barOver;
        return Palette::barNormal;
    };

    float freshPeak = -100.0f;

    for (int c = 0; c < 2; ++c)
    {
        const float pkDb = juce::Decibels::gainToDecibels (meter.takePeak (c), -100.0f);
        freshPeak = juce::jmax (freshPeak, pkDb);

        auto& shown = meterPeakDb[(size_t) c];
        shown = pkDb > shown ? pkDb : juce::jmax (pkDb, shown - meterFallDbPerS * dt);

        const float rms  = meter.getRmsDb (c);
        const float x    = meterArea.getX() + (float) c * (colW + colGap);
        const float rmsY = dbToY (rms);
        const float pkY  = dbToY (shown);

        for (float y = meterArea.getBottom() - segH; y >= meterArea.getY(); y -= pitch)
        {
            const bool lit  = y >= rmsY;
            const auto zone = zoneColour (dbForY (y + segH * 0.5f));
            // Apagadas, las zonas de -6 y -1 dB se ven tenues: siempre se sabe
            // donde empieza lo caliente.
            g.setColour (lit ? zone
                             : (zone == Palette::warn || zone == Palette::danger ? zone.withAlpha (0.16f)
                                                                                 : Palette::panel.withAlpha (0.6f)));
            g.fillRect (x, y, colW, segH);
        }

        if (shown > mMin)
        {
            const auto zone = zoneColour (shown);
            g.setColour (zone == Palette::barNormal ? Palette::text : zone);
            g.fillRect (x, pkY - 1.0f, colW, 2.0f);
        }
    }

    // El numero de pico se sostiene 2 s y despues sigue al pico actual
    if (freshPeak >= numericPeakDb || now - numericPeakTime > numericHoldMs)
    {
        numericPeakDb   = freshPeak;
        numericPeakTime = now;
    }

    // Foco de clip: se queda encendido hasta darle clic
    const bool clipped = meter.hasClipped();
    const float rr = clipArea.getHeight() * 0.3f;
    g.setColour (clipped ? Palette::danger : juce::Colour (0xff0C0A14));
    g.fillRoundedRectangle (clipArea, rr);
    g.setColour (clipped ? Palette::danger.brighter (0.3f) : Skin::lav.withAlpha (0.45f));
    g.drawRoundedRectangle (clipArea.reduced (0.5f), rr, juce::jmax (1.0f, 0.8f * k));
    g.setColour (clipped ? juce::Colour (0xff1A0A0A) : Skin::lav.withAlpha (0.8f));
    g.setFont (Skin::grotesk (clipArea.getHeight() * 0.72f));
    g.drawText ("CLIP", clipArea, juce::Justification::centred);
}

void SpectrumView::drawReadouts (juce::Graphics& g)
{
    // Displays de filamento (la caja va en el fondo fijo): PEAK y LUFS S
    auto& meter = audioProcessor.getLevelMeter();
    const float lufs = meter.getLufsShort();
    const float glow = juce::jmax (0.8f, peakDisplay.getHeight() * 0.035f);
    const auto font = Skin::monoBold (peakDisplay.getHeight() * Palette::big (0.80f, 0.92f));
    const auto just = juce::Justification::centredRight;
    Skin::drawGlowText (g, formatDb (numericPeakDb), peakDisplay.reduced (peakDisplay.getHeight() * 0.28f, 0.0f),
                        font, numericPeakDb > -1.0f ? Palette::danger : Skin::orange, just, glow);
    Skin::drawGlowText (g, formatDb (lufs), lufsDisplay.reduced (lufsDisplay.getHeight() * 0.28f, 0.0f),
                        font, Skin::orange, just, glow);
}

//==============================================================================
// Guide: zonas por instrumento

namespace
{
    juce::String hzText (float hz)
    {
        if (hz >= 1000.0f)
        {
            const float k = hz / 1000.0f;
            return (std::abs (k - std::round (k)) < 0.05f ? juce::String ((int) std::round (k)) : juce::String (k, 1)) + "k";
        }
        return juce::String ((int) std::round (hz));
    }
}

int SpectrumView::zoneAt (float x)
{
    const auto& inst = GuideZones::instruments[currentInstrument()];
    const auto plot = plotArea;
    for (int z = 0; z < inst.numZones; ++z)
    {
        const auto& zone = inst.zones[z];
        const float x0 = plot.getX() + std::log (zone.lo / 20.0f) / std::log (1000.0f) * plot.getWidth();
        const float x1 = plot.getX() + std::log (zone.hi / 20.0f) / std::log (1000.0f) * plot.getWidth();
        if (x >= x0 && x <= x1)
            return z;
    }
    return -1;
}

// Cuanto pasa la referencia lo mas alto de la zona (negativo = queda abajo)
float SpectrumView::zoneOverRef (float lo, float hi, float tilt, float refDb, bool showBars) const
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    float best = -200.0f;

    if (showBars)
    {
        for (int i = 0; i < numBars; ++i)
        {
            const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
            if (centreHz < lo || centreHz > hi)
                continue;
            best = juce::jmax (best, barDb (i) + tilt * std::log2 (centreHz / pivotHz));
        }
    }
    else
    {
        for (int k = 0; k < P::numCurvePoints; ++k)
        {
            const float hz = P::getCurveFrequency (k);
            if (hz < lo || hz > hi)
                continue;
            best = juce::jmax (best, curveDb (k, false) + tilt * std::log2 (hz / pivotHz));
        }
    }
    return best <= -150.0f ? -200.0f : best - refDb;
}

void SpectrumView::drawGuideStrip (juce::Graphics& g, float tilt, float refDb, bool showBars)
{
    const int instIndex = currentInstrument();
    const auto& inst = GuideZones::instruments[instIndex];
    instrumentButton.setButtonText (inst.tag);

    const auto plot  = plotArea;
    const auto strip = guideArea.withX (plot.getX()).withWidth (plot.getWidth());
    const int hovered = guideHoverPos.has_value() ? zoneAt (guideHoverPos->x) : -1;

    auto xFor = [&] (float hz) { return plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth(); };

    // Fondo de la tira
    g.setColour (Palette::panel.withAlpha (0.35f));
    g.fillRoundedRectangle (strip, 3.0f);

    for (int z = 0; z < inst.numZones; ++z)
    {
        const auto& zone = inst.zones[z];
        auto r = juce::Rectangle<float>::leftTopRightBottom (xFor (zone.lo) + 1.0f, strip.getY(),
                                                            xFor (zone.hi) - 1.0f, strip.getBottom());
        const bool over = zoneOverRef (zone.lo, zone.hi, tilt, refDb, showBars) > 0.0f;
        const bool isHovered = z == hovered;

        // Tonos de la paleta alternados (nada de amarillo/rojo: son de los avisos)
        g.setColour (isHovered ? Palette::grid : (z % 2 == 0 ? Palette::panel : Palette::panel.interpolatedWith (Palette::grid, 0.35f)));
        g.fillRoundedRectangle (r, 3.0f);

        // La zona se enciende cuando algo suyo pasa la referencia
        if (over)
        {
            g.setColour (Palette::barOver);
            g.fillRoundedRectangle (r.withHeight (2.0f), 1.0f);
        }

        g.setColour (over ? Palette::barOver : (isHovered ? Palette::text : Palette::textDim));
        const auto font = juce::FontOptions (fs (10.5f), over ? juce::Font::bold : juce::Font::plain);
        g.setFont (font);
        const auto textArea = r.reduced (3.0f, 0.0f);
        juce::String label (zone.name);
        if (juce::GlyphArrangement::getStringWidth (font, label) > textArea.getWidth())
            label = zone.shortName;
        if (juce::GlyphArrangement::getStringWidth (font, label) <= textArea.getWidth() + 2.0f)
            g.drawText (label, textArea, juce::Justification::centred, false);
    }

    // Zona bajo el mouse: sus limites bajan hasta el eje (ahi se leen los Hz)
    if (hovered >= 0)
    {
        const auto& zone = inst.zones[hovered];
        const float x0 = xFor (zone.lo), x1 = xFor (zone.hi);
        g.setColour (Palette::barOver.withAlpha (0.05f));
        g.fillRect (juce::Rectangle<float>::leftTopRightBottom (x0, plot.getY(), x1, plot.getBottom()));

        const float dashes[] = { 3.0f, 3.0f };
        g.setColour (Palette::text.withAlpha (0.55f));
        for (float x : { x0, x1 })
            g.drawDashedLine (juce::Line<float> (x, strip.getBottom(), x, plot.getBottom() + 4.0f), dashes, 2, 1.0f);

        // Hz de los limites junto al eje
        const juce::FontOptions hzFont (fs (10.0f), juce::Font::bold);
        const float hzH = Palette::big (13.0f, 17.0f);
        g.setFont (hzFont);
        g.setColour (Palette::text);
        for (float hz : { zone.lo, zone.hi })
        {
            const float x = xFor (hz);
            auto box = juce::Rectangle<float> (x - 26.0f, plot.getBottom() - hzH - 3.0f, 52.0f, hzH)
                           .constrainedWithin (plot);
            g.setColour (Palette::background.withAlpha (0.85f));
            g.fillRoundedRectangle (box.withSizeKeepingCentre (juce::GlyphArrangement::getStringWidth (hzFont, hzText (hz)) + 8.0f, hzH), 3.0f);
            g.setColour (Palette::text);
            g.drawText (hzText (hz), box, juce::Justification::centred);
        }
    }
}

void SpectrumView::drawGuideInfo (juce::Graphics& g, float tilt, float refDb, bool showBars)
{
    if (! guideHoverPos.has_value())
        return;
    const int z = zoneAt (guideHoverPos->x);
    if (z < 0)
        return;

    const auto& zone = GuideZones::instruments[currentInstrument()].zones[z];
    const float over = zoneOverRef (zone.lo, zone.hi, tilt, refDb, showBars);

    struct Line { juce::String text; juce::Colour colour; bool bold; };
    juce::Array<Line> lines;
    lines.add ({ juce::String (zone.name).toUpperCase() + "   " + hzText (zone.lo) + " - " + hzText (zone.hi) + " Hz", Palette::text, true });
    lines.add ({ zone.what, Palette::textDim, false });
    lines.add ({ "Too much: " + juce::String (zone.tooMuch), Palette::text, false });
    if (juce::String (zone.tooLittle).isNotEmpty())
        lines.add ({ "Too little: " + juce::String (zone.tooLittle), Palette::text, false });
    if (over > -150.0f)
        lines.add ({ over > 0.0f ? "+" + juce::String (over, 1) + " dB over ref"
                                 : juce::String (-over, 1) + " dB below ref",
                     over > 0.0f ? Palette::barOver : Palette::textDim, over > 0.0f });

    const bool listeningHere = zoneInfoInGuide && audioProcessor.isZoneListening();
    if (listeningHere)
    {
        lines.insert (0, { "LISTENING", Palette::warn, true });
        lines.add ({ zoneInfo2, Palette::warn, false });
        if (zoneInfo3.isNotEmpty())
            lines.add ({ zoneInfo3, juce::Colour (0xffFFA66B), false });
    }

    const juce::FontOptions font (fs (12.0f)), bold (fs (12.0f), juce::Font::bold);
    float w = 0.0f;
    for (const auto& l : lines)
        w = juce::jmax (w, juce::GlyphArrangement::getStringWidth (l.bold ? bold : font, l.text));
    const float lineH = Palette::big (16.0f, 21.0f);
    auto box = juce::Rectangle<float> (0.0f, 0.0f, w + 20.0f, lineH * (float) lines.size() + 12.0f);

    // Al lado de la zona (nunca encima de sus barras): a la derecha si la
    // zona esta en la mitad izquierda, a la izquierda si no
    const auto plot = plotArea;
    auto xFor = [&] (float hz) { return plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth(); };
    const float x0 = xFor (zone.lo), x1 = xFor (zone.hi);
    const bool toRight = (x0 + x1) * 0.5f < plot.getCentreX();
    box.setPosition (toRight ? x1 + 10.0f : x0 - 10.0f - box.getWidth(), plot.getY() + 6.0f);
    box = box.constrainedWithin (plot.reduced (4.0f));

    g.setColour (Palette::background.withAlpha (0.94f));
    g.fillRoundedRectangle (box, 4.0f);
    g.setColour (listeningHere ? Palette::warn : Palette::grid);
    g.drawRoundedRectangle (box, 4.0f, listeningHere ? 1.2f : 1.0f);

    auto text = box.reduced (10.0f, 6.0f);
    for (const auto& l : lines)
    {
        g.setColour (l.colour);
        g.setFont (l.bold ? bold : font);
        g.drawText (l.text, text.removeFromTop (lineH), juce::Justification::centredLeft, false);
    }
}

// --- Fantasma (Blacklight Link) ----------------------------------------------
static const juce::Colour ghostColour (0xffFFA66B);   // durazno: distinto del lila (Mid) y el cian (Side)

void SpectrumView::showGhostMenu()
{
    const auto peers = audioProcessor.getLinkPeers();
    const int current = audioProcessor.ghostId.load();

    juce::PopupMenu menu;
    menu.setLookAndFeel (&getLookAndFeel());      // skin de la serie (sin esto sale el menu gris de JUCE)
    menu.addSectionHeader ("Ghost: show another Lyman over this one");
    menu.addItem (1, "Off", true, current == 0);
    if (peers.empty())
        menu.addItem (2, "Open Lyman on another channel to compare it here", false, false);
    for (size_t i = 0; i < peers.size(); ++i)
        menu.addItem (100 + (int) i, peers[i].name, true, peers[i].id == current);

    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&ghostButton),
                        [this, peers] (int result)
                        {
                            if (result == 1)
                            {
                                audioProcessor.ghostId.store (0);
                                audioProcessor.apvts.state.setProperty ("ghostName", juce::String(), nullptr);
                            }
                            else if (result >= 100 && result - 100 < (int) peers.size())
                            {
                                const auto& p = peers[(size_t) (result - 100)];
                                audioProcessor.ghostId.store (p.id);
                                audioProcessor.apvts.state.setProperty ("ghostName", p.name, nullptr);
                            }
                            repaint();
                        });
}

void SpectrumView::updateClash()
{
    if (! ghostValid)
    {
        clashFrac.fill (0.0f);
        clashLastT = -1;
        return;
    }
    if (frozen)
        return;
    const juce::int64 now = audioProcessor.latestHistoryTime();
    if (now < 0 || now == clashLastT)        // sin play: se queda lo ultimo que se midio
        return;
    clashLastT = now;

    const double sr = audioProcessor.getSampleRate() > 0.0 ? audioProcessor.getSampleRate() : 48000.0;
    const juce::int64 from = now - (juce::int64) (3.0 * sr), tol = (juce::int64) (0.012 * sr);
    audioProcessor.copyHistory (histMine, from, now);
    if (! audioProcessor.copyGhostHistory (audioProcessor.ghostId.load(), histGhost, from - tol, now + tol) || histMine.size() < 20 || histGhost.size() < 20)
        return;

    // Parejas: cada cuadro propio con el del fantasma mas cercano en la cancion
    std::vector<std::pair<const float*, const float*>> pairs;
    pairs.reserve (histMine.size());
    size_t j = 0;
    for (const auto& m : histMine)
    {
        while (j + 1 < histGhost.size() && std::abs (histGhost[j + 1].t - m.t) <= std::abs (histGhost[j].t - m.t))
            ++j;
        if (std::abs (histGhost[j].t - m.t) <= tol)
            pairs.push_back ({ m.db.data(), histGhost[j].db.data() });
    }
    if (pairs.size() < 20)
        return;

    std::array<float, numBars> peaksA, peaksB;
    float maxA = -200.0f, maxB = -200.0f;
    for (int b = 0; b < numBars; ++b)
    {
        float pa = -200.0f, pb = -200.0f;
        for (const auto& p : pairs) { pa = juce::jmax (pa, p.first[b]); pb = juce::jmax (pb, p.second[b]); }
        peaksA[(size_t) b] = pa; peaksB[(size_t) b] = pb;
        maxA = juce::jmax (maxA, pa); maxB = juce::jmax (maxB, pb);
    }

    for (int b = 0; b < numBars; ++b)
    {
        const float peakA = peaksA[(size_t) b], peakB = peaksB[(size_t) b];
        float now01 = 0.0f;
        // Solo bandas que importan en LOS DOS sonidos (a menos de 18 dB de su
        // banda mas fuerte: no cuenta la orilla de un filtro ni un armonico
        // perdido), y que ninguno sea un fondo lejano del otro
        if (peakA > -50.0f && peakB > -50.0f && peakA >= maxA - 18.0f && peakB >= maxB - 18.0f && std::abs (peakA - peakB) < 18.0f)
        {
            // "Fuerte" = a menos de 6 dB de su maximo en esa banda. Se mide
            // contra el que suena menos tiempo: un kick corto sobre un bajo
            // sostenido choca en cada golpe (100%); con sidechain el bajo baja
            // justo en el golpe y el choque cae a casi 0.
            const float thA = juce::jmax (-50.0f, peakA - 6.0f), thB = juce::jmax (-50.0f, peakB - 6.0f);
            int both = 0, nA = 0, nB = 0;
            for (const auto& p : pairs)
            {
                const bool a = p.first[b] >= thA, c = p.second[b] >= thB;
                both += (a && c) ? 1 : 0;
                nA += a ? 1 : 0;
                nB += c ? 1 : 0;
            }
            // Un roce de unos milisegundos en el ataque (el sidechain tambien
            // tarda en entrar) no cuenta: cada sonido tiene que estar fuerte en
            // esa banda al menos ~12% del tiempo
            const int shorter = juce::jmin (nA, nB);
            const int minFrames = juce::jmax (8, (int) (0.12f * (float) pairs.size()));
            now01 = shorter >= minFrames ? (float) both / (float) shorter : 0.0f;
        }
        auto& f = clashFrac[(size_t) b];
        f += 0.12f * (now01 - f);              // ~0.3 s de suavizado
    }
}

float SpectrumView::zoneClash (float lo, float hi) const
{
    float best = 0.0f;
    for (int i = 0; i < numBars; ++i)
    {
        const float b0 = audioProcessor.getBandFrequency (i), b1 = audioProcessor.getBandFrequency (i + 1);
        if (b1 > lo && b0 < hi)
            best = juce::jmax (best, clashFrac[(size_t) i]);
    }
    return best;
}

void SpectrumView::updateGhost (bool wantCurve)
{
    int id = audioProcessor.ghostId.load();
    const juce::String savedName = audioProcessor.apvts.state.getProperty ("ghostName", juce::String()).toString();

    // Al abrir un proyecto el fantasma se busca por nombre (los numeros de
    // instancia cambian cada vez que se abre el DAW)
    if (id == 0 && savedName.isNotEmpty())
        for (const auto& p : audioProcessor.getLinkPeers())
            if (p.name == savedName) { id = p.id; audioProcessor.ghostId.store (id); break; }

    ghostButton.setToggleState (id != 0 || savedName.isNotEmpty(), juce::dontSendNotification);

    if (id == 0)
    {
        ghostValid = false;
        ghostLabel = savedName.isNotEmpty() ? savedName + " (not open)" : juce::String();
        return;
    }
    if (frozen)                  // congelado: el fantasma tambien se queda quieto
        return;

    juce::String name;
    ghostValid = audioProcessor.readGhost (id, ghostBars.data(), wantCurve ? ghostCurve.data() : nullptr, &name);
    if (ghostValid)
    {
        ghostLabel = name;
        if (name != savedName)   // la pista cambio de nombre: guardar el nuevo
            audioProcessor.apvts.state.setProperty ("ghostName", name, nullptr);
    }
    else
    {
        audioProcessor.ghostId.store (0);   // esa instancia se cerro: se buscara por nombre
        ghostLabel = savedName + " (not open)";
    }
}

void SpectrumView::drawGhost (juce::Graphics& g, float tilt, bool showBars, bool showSide)
{
    if (ghostLabel.isEmpty())
        return;

    using P = BarSpectrumAnalyzerAudioProcessor;
    const auto plot = plotArea;
    auto dbToY = [&] (float db)
    {
        return juce::jmap (juce::jlimit (minDb - 6.0f, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY());
    };

    if (ghostValid && showBars)
    {
        const float barGap   = juce::jmax (1.0f, plot.getWidth() * 0.004f);
        const float barWidth = (plot.getWidth() - barGap * (float) (numBars - 1)) / (float) numBars;
        const float corner   = juce::jmin (2.0f, barWidth * 0.25f);
        for (int i = 0; i < numBars; ++i)
        {
            const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
            const float off  = tilt * std::log2 (centreHz / pivotHz);
            const float mine = barDb (i) + off;
            const float gh   = ghostBars[(size_t) i] + off;
            const float x    = plot.getX() + (float) i * (barWidth + barGap);

            // Lo que comparten (debajo de los dos): tinte durazno suave
            const float shared = juce::jmin (mine, gh);
            if (shared > minDb)
            {
                const float sy = dbToY (shared);
                juce::Path sp;
                sp.addRoundedRectangle (x, sy, barWidth, plot.getBottom() - sy, corner);
                g.setColour (ghostColour.withAlpha (0.16f));
                g.fillPath (sp);
            }

            // Contorno del otro canal
            if (gh > minDb)
            {
                const float top = dbToY (gh);
                g.setColour (ghostColour.withAlpha (0.9f));
                g.drawRoundedRectangle (juce::Rectangle<float> (x + 0.75f, top + 0.75f, barWidth - 1.5f, plot.getBottom() - top - 0.75f), corner, 1.2f);
                g.fillRect (juce::Rectangle<float> (x, top - 1.0f, barWidth, 2.5f));
            }
        }
    }
    else if (ghostValid)
    {
        std::array<float, P::numCurvePoints> mine, gh;
        std::array<float, P::numCurvePoints> xs;
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            const float hz  = P::getCurveFrequency (i);
            const float off = tilt * std::log2 (hz / pivotHz);
            mine[(size_t) i] = curveDb (i, false) + off;
            gh[(size_t) i]   = ghostCurve[(size_t) i] + off;
            xs[(size_t) i]   = plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth();
        }
        auto yOf = [&] (float db) { return juce::jmin (plot.getBottom(), dbToY (db)); };

        // Zona compartida (debajo de las dos curvas): tinte suave
        juce::Path shared;
        shared.startNewSubPath (xs[0], plot.getBottom());
        for (int i = 0; i < P::numCurvePoints; ++i)
            shared.lineTo (xs[(size_t) i], yOf (juce::jmin (mine[(size_t) i], gh[(size_t) i])));
        shared.lineTo (xs[(size_t) P::numCurvePoints - 1], plot.getBottom());
        shared.closeSubPath();
        g.setColour (ghostColour.withAlpha (0.14f));
        g.fillPath (shared);

        // Linea del otro canal con un brillo suave
        // (sin el tramo pegado al piso: donde el otro canal no suena no se dibuja)
        juce::Path line;
        bool drawing = false;
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            const bool audible = gh[(size_t) i] > minDb + 0.5f
                              || (i > 0 && gh[(size_t) i - 1] > minDb + 0.5f)
                              || (i + 1 < P::numCurvePoints && gh[(size_t) i + 1] > minDb + 0.5f);
            if (! audible) { drawing = false; continue; }
            if (! drawing) { line.startNewSubPath (xs[(size_t) i], yOf (gh[(size_t) i])); drawing = true; }
            else           line.lineTo (xs[(size_t) i], yOf (gh[(size_t) i]));
        }
        g.setColour (ghostColour.withAlpha (0.18f));
        g.strokePath (line, juce::PathStrokeType (5.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.setColour (ghostColour.withAlpha (0.95f));
        g.strokePath (line, juce::PathStrokeType (1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // Leyenda en el mismo renglon que MID/SIDE (a su izquierda), para no apilar
    const float k = Palette::big (1.0f, 1.35f);
    g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
    const juce::String text = "GHOST: " + ghostLabel.toUpperCase();
    const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), text);
    const float right = plot.getRight() - (showSide ? 118.0f * k + 14.0f * k : 0.0f);
    const auto legend = juce::Rectangle<float> (right - tw - 14.0f * k, plot.getY() + 6.0f, tw + 14.0f * k, 14.0f * k);
    g.setColour (ghostValid ? ghostColour : Palette::textDim);
    g.drawRect (juce::Rectangle<float> (legend.getX(), legend.getCentreY() - 4.0f * k, 8.0f * k, 8.0f * k), 1.5f);
    g.drawText (text, legend.withTrimmedLeft (12.0f * k), juce::Justification::centredLeft);
}

//==============================================================================
// Hold "antes" (1.7)

namespace
{
    // Energia total de las barras (dB): para igualar el volumen de la captura
    float totalEnergyDb (const float* bars, int n)
    {
        double e = 0.0;
        for (int i = 0; i < n; ++i)
            if (bars[i] > -100.0f)
                e += std::pow (10.0, bars[i] / 10.0);
        return e > 0.0 ? (float) (10.0 * std::log10 (e)) : -200.0f;
    }

    const juce::Colour beforeColour (0xff8EF0C8);   // menta: distinta del pico (gris), del fantasma (durazno) y del Side (cian)
}

void SpectrumView::toggleBefore()
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    auto& b = audioProcessor.before;
    const bool showBars = audioProcessor.apvts.getRawParameterValue ("style")->load() < 0.5f;

    if (b.valid || beforeCapturing)
    {
        // Otro clic: borrar la captura (o cancelar la que se esta juntando)
        b.valid = false;
        beforeCapturing = false;
    }
    else if (frozen)
    {
        // Congelado: no hay senal que promediar; se toma la foto congelada.
        // En Barras la curva congelada no estaba al dia: se dibuja en escalones.
        for (int i = 0; i < numBars; ++i)
            b.bars[(size_t) i] = barDb (i);
        b.hasCurve = ! showBars;
        b.curve.resize ((size_t) P::numCurvePoints);
        for (int i = 0; i < P::numCurvePoints; ++i)
            b.curve[(size_t) i] = curveDb (i, false);
        b.valid = true;
        beforeOffsetDb = 0.0f;
    }
    else
    {
        // Empezar a juntar ~3 s (ver updateBeforeCapture)
        beforeCapturing = true;
        beforeCapturedS = beforeElapsedS = 0.0f;
        beforeCurveLive = ! showBars;
        beforeCurveFrames = 0;
        beforeCurveS = 0.0f;
        beforeBarPow.fill (0.0);
        beforeCurvePow.assign ((size_t) P::numCurvePoints, 0.0);
        audioProcessor.requestCurve();
    }
    holdButton.setToggleState (b.valid || beforeCapturing, juce::dontSendNotification);
    repaint();
}

void SpectrumView::updateBeforeCapture()
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    if (! beforeCapturing)
        return;

    // Mientras se junta, la curva se calcula aunque la vista este en Barras.
    // Si no venia calculandose, sus primeros cuadros arrancan de cero: se
    // ignoran 0.3 s antes de sumarla.
    audioProcessor.requestCurve();
    const float dt = frameDt > 0.0f ? frameDt : 1.0f / 30.0f;
    beforeElapsedS += dt;

    double total = 0.0;
    for (int i = 0; i < numBars; ++i)
    {
        const float db = barDb (i);
        if (db > -100.0f)
            total += std::pow (10.0, db / 10.0);
    }
    if (total <= std::pow (10.0, -90.0 / 10.0))
        return;                                  // silencio (o en pausa): no cuenta

    for (int i = 0; i < numBars; ++i)
    {
        const float db = barDb (i);
        if (db > -100.0f)
            beforeBarPow[(size_t) i] += std::pow (10.0, db / 10.0) * dt;
    }
    const bool curveReady = beforeCurveLive || beforeElapsedS > 0.3f;
    if (curveReady)
    {
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            const float db = curveDb (i, false);
            if (db > -100.0f)
                beforeCurvePow[(size_t) i] += std::pow (10.0, db / 10.0) * dt;
        }
        ++beforeCurveFrames;
        beforeCurveS += dt;
    }
    beforeCapturedS += dt;

    if (beforeCapturedS < beforeAverageS)
        return;

    // Listo: promedio en potencia -> dB
    auto& b = audioProcessor.before;
    for (int i = 0; i < numBars; ++i)
    {
        const double p = beforeBarPow[(size_t) i] / (double) beforeCapturedS;
        b.bars[(size_t) i] = p > 0.0 ? (float) (10.0 * std::log10 (p)) : -100.0f;
    }
    b.curve.resize ((size_t) P::numCurvePoints);
    const double curveS = (double) beforeCurveS;
    for (int i = 0; i < P::numCurvePoints; ++i)
    {
        // La curva pudo empezar 0.3 s despues: se divide entre su propio tiempo
        double p = beforeCurvePow[(size_t) i];
        b.curve[(size_t) i] = p > 0.0 ? (float) (10.0 * std::log10 (p / juce::jmax (1.0e-3, curveS))) : -100.0f;
    }
    b.hasCurve = beforeCurveFrames > 0;
    b.valid = true;
    beforeCapturing = false;
    beforeOffsetDb = 0.0f;
}

void SpectrumView::drawBefore (juce::Graphics& g, float tilt, bool showBars)
{
    using P = BarSpectrumAnalyzerAudioProcessor;
    const auto& b = audioProcessor.before;
    holdButton.setToggleState (b.valid || beforeCapturing, juce::dontSendNotification);
    if (beforeCapturing)
    {
        // Mientras junta los 3 s: solo la leyenda con el avance
        const float lw = juce::jmax (1.2f, 1.3f * k);
        const float lh = Palette::big (14.0f, 19.0f) * k;
        auto legend = juce::Rectangle<float> (plotArea.getX() + 8.0f * k, plotArea.getY() + 6.0f * k + (frozen ? lh + 2.0f : 0.0f), 300.0f * k, lh);
        g.setColour (beforeColour.withAlpha (0.95f));
        g.fillRect (juce::Rectangle<float> (legend.getX(), legend.getCentreY() - 0.75f * lw, 5.0f * k, 1.5f * lw));
        g.fillRect (juce::Rectangle<float> (legend.getX() + 7.0f * k, legend.getCentreY() - 0.75f * lw, 5.0f * k, 1.5f * lw));
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        const juce::String txt = beforeCapturedS > 0.0f
            ? "BEFORE  capturing " + juce::String (juce::jmin (beforeCapturedS, beforeAverageS), 1) + " / " + juce::String (beforeAverageS, 0) + " s"
            : juce::String ("BEFORE  waiting for signal...");
        g.drawText (txt, legend.withTrimmedLeft (17.0f * k), juce::Justification::centredLeft);
        return;
    }
    if (! b.valid)
        return;

    // Igualar volumen: la captura se sube o baja para que su energia total sea
    // la de la senal en vivo (asi se compara el tono, no el volumen)
    std::array<float, numBars> live {};
    for (int i = 0; i < numBars; ++i)
        live[(size_t) i] = barDb (i);
    const float eLive = totalEnergyDb (live.data(), numBars);
    const float eCap  = totalEnergyDb (b.bars.data(), numBars);
    const float target = (eLive > -90.0f && eCap > -90.0f) ? juce::jlimit (-24.0f, 24.0f, eLive - eCap) : beforeOffsetDb;
    const float a = juce::jlimit (0.0f, 1.0f, frameDt / 0.5f);           // ~0.5 s de suavizado
    beforeOffsetDb += (target - beforeOffsetDb) * (frameDt > 0.0f ? a : 1.0f);
    const float off = beforeOffsetDb;

    const auto plot = plotArea;
    auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY()); };
    const float lineW = juce::jmax (1.2f, 1.3f * k);

    if (showBars)
    {
        const float barGap   = juce::jmax (1.0f, plot.getWidth() * 0.004f);
        const float barWidth = (plot.getWidth() - barGap * (float) (numBars - 1)) / (float) numBars;
        for (int i = 0; i < numBars; ++i)
        {
            const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
            const float db = b.bars[(size_t) i] + off + tilt * std::log2 (centreHz / pivotHz);
            if (db <= minDb + 0.5f)
                continue;
            const float x = plot.getX() + (float) i * (barWidth + barGap), y = dbToY (db);
            // Tapa de la barra "antes" (raya) con un brillo suave
            g.setColour (beforeColour.withAlpha (0.16f));
            g.fillRect (juce::Rectangle<float> (x - 1.0f, y - 2.5f * lineW, barWidth + 2.0f, 5.0f * lineW));
            // Raya punteada (la del pico es continua y gris)
            g.setColour (beforeColour.withAlpha (0.95f));
            const float seg = juce::jmax (3.0f, barWidth / 5.0f);
            for (float sx = x; sx < x + barWidth - 0.5f; sx += seg * 1.6f)
                g.fillRect (juce::Rectangle<float> (sx, y - lineW * 0.75f, juce::jmin (seg, x + barWidth - sx), lineW * 1.5f));
        }
    }
    else
    {
        // Cada tramo audible por separado (asi la linea punteada no une tramos)
        std::vector<juce::Path> pieces;
        bool drawing = false;
        for (int i = 0; i < P::numCurvePoints; ++i)
        {
            const float hz = P::getCurveFrequency (i);
            float raw;
            if (b.hasCurve)
                raw = b.curve[(size_t) i];
            else
            {
                // Captura hecha en Barras: escalones por banda
                const int band = bandAt (hz);
                raw = band >= 0 ? b.bars[(size_t) band] : -100.0f;
            }
            const float db = raw + off + tilt * std::log2 (hz / pivotHz);
            const float x = plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth();
            if (db <= minDb + 0.5f) { drawing = false; continue; }
            if (! drawing) { pieces.emplace_back(); pieces.back().startNewSubPath (x, dbToY (db)); drawing = true; }
            else           pieces.back().lineTo (x, dbToY (db));
        }
        const float dashes[] = { 6.0f * lineW, 4.0f * lineW };
        juce::PathStrokeType stroke (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
        for (auto& line : pieces)
        {
            g.setColour (beforeColour.withAlpha (0.14f));
            g.strokePath (line, juce::PathStrokeType (4.5f * lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
            juce::Path dashed;
            stroke.createDashedStroke (dashed, line, dashes, 2);
            g.setColour (beforeColour.withAlpha (0.9f));
            g.fillPath (dashed);
        }
    }

    // Leyenda arriba a la izquierda (debajo de FROZEN si esta congelado)
    const float lh = Palette::big (14.0f, 19.0f) * k;
    auto legend = juce::Rectangle<float> (plot.getX() + 8.0f * k, plot.getY() + 6.0f * k + (frozen ? lh + 2.0f : 0.0f), 260.0f * k, lh);
    g.setColour (beforeColour.withAlpha (0.95f));
    g.fillRect (juce::Rectangle<float> (legend.getX(), legend.getCentreY() - 0.75f * lineW, 5.0f * k, 1.5f * lineW));
    g.fillRect (juce::Rectangle<float> (legend.getX() + 7.0f * k, legend.getCentreY() - 0.75f * lineW, 5.0f * k, 1.5f * lineW));
    g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
    const juce::String txt = "BEFORE" + (std::abs (off) >= 0.1f ? "  (level matched " + juce::String (off > 0 ? "+" : "") + juce::String (off, 1) + " dB)"
                                                                 : juce::String());
    g.drawText (txt, legend.withTrimmedLeft (17.0f * k), juce::Justification::centredLeft);
}

//==============================================================================
// Blacklight Link con Planck (1.8)

void SpectrumView::updatePlanckLink()
{
    using namespace blacklight::link;
    planckAlpha = 0.0f;

    if (! linkBus->isOpen())
    {
        const auto t = juce::Time::getMillisecondCounter();
        if (t - linkRetryMs < 2000) return;          // reintenta abrir el buzon cada 2 s
        linkRetryMs = t;
        if (! linkBus->tryOpen()) return;
    }

    const auto now = nowMs();
    const auto myTrack = audioProcessor.getTrackName();
    Snapshot s, best;
    bool found = false, bestSame = false;
    juce::int64 bestAge = 0;

    for (int i = 0; i < kSlots; ++i)
    {
        if (! linkBus->read (i, s, now)) continue;
        if (s.product != kPlanck || (s.flags & hasCurve) == 0 || (s.flags & bypassed) != 0) continue;
        const auto age = now - s.lastEditMs;
        if (s.lastEditMs <= 0 || age < -500 || age > 2000) continue;
        const bool same = myTrack.isNotEmpty() && s.trackName() == myTrack;
        // El del mismo canal gana; despues, el que se movio mas reciente
        if (! found || (same && ! bestSame) || (same == bestSame && age < bestAge))
        {
            best = s; found = true; bestSame = same; bestAge = age;
        }
    }
    if (! found) return;

    // Lleno mientras se mueve y 1 s despues; luego se desvanece en 1 s
    planckAlpha = bestAge <= 1000 ? 1.0f : juce::jlimit (0.0f, 1.0f, 1.0f - (float) (bestAge - 1000) / 1000.0f);
    planckSameTrack = bestSame;
    planckTrack = best.trackName();
    std::copy (std::begin (best.curveDb), std::end (best.curveDb), planckCurve.begin());

    // Cambio por banda de Lyman: promedio de los puntos de la curva dentro de la banda
    for (int b = 0; b < numBars; ++b)
    {
        const float lo = audioProcessor.getBandFrequency (b), hi = audioProcessor.getBandFrequency (b + 1);
        double sum = 0.0; int n = 0;
        for (int q = 0; q < kPoints; ++q)
        {
            const float f = pointHz (q);
            if (f >= lo && f < hi) { sum += best.curveDb[q]; ++n; }
        }
        if (n == 0)   // banda mas angosta que la separacion de puntos: interpolar en el centro
        {
            const float c = std::sqrt (lo * hi);
            const float pos = std::log (c / 20.0f) / std::log (1000.0f) * (float) (kPoints - 1);
            const int k0 = juce::jlimit (0, kPoints - 1, (int) pos), k1 = juce::jmin (kPoints - 1, k0 + 1);
            const float t = pos - (float) k0;
            sum = best.curveDb[k0] * (1.0f - t) + best.curveDb[k1] * t; n = 1;
        }
        planckBand[(size_t) b] = (float) (sum / n);
    }
}

void SpectrumView::drawPlanckLink (juce::Graphics& g, float tilt, bool showBars, float refDb)
{
    using namespace blacklight::link;
    if (planckAlpha <= 0.0f) return;
    const float a = planckAlpha;
    const auto plot = plotArea;
    const juce::Colour boostCol = Palette::barOver, cutCol = Palette::side;

    auto dbToY = [&] (float db) { return juce::jmap (juce::jlimit (minDb, maxDb, db), minDb, maxDb, plot.getBottom(), plot.getY()); };
    auto freqToX = [&] (float hz) { return plot.getX() + std::log (hz / 20.0f) / std::log (1000.0f) * plot.getWidth(); };
    const float sk = Palette::big (1.0f, 1.35f);
    auto numText = [] (float d) { return (d > 0.0f ? "+" : juce::String (juce::CharPointer_UTF8 ("\xe2\x88\x92"))) + juce::String (std::abs (d), 1); };

    if (showBars && planckSameTrack)
    {
        const float barGap   = juce::jmax (1.0f, plot.getWidth() * 0.004f);
        const float barWidth = (plot.getWidth() - barGap * (float) (numBars - 1)) / (float) numBars;
        const float textH = Palette::big (13.0f, 18.0f);
        for (int i = 0; i < numBars; ++i)
        {
            const float d = planckBand[(size_t) i];
            if (std::abs (d) < 0.3f) continue;
            const float centreHz = std::sqrt (audioProcessor.getBandFrequency (i) * audioProcessor.getBandFrequency (i + 1));
            const float db  = barDb (i) + tilt * std::log2 (centreHz / pivotHz);
            if (db <= minDb) continue;
            const float x = plot.getX() + (float) i * (barWidth + barGap);
            const float top = dbToY (db);
            float labelTop = top;
            if (d > 0.0f)
            {
                // Lo que Planck le sumo a esta banda: la punta de la barra, rayada
                const auto r = juce::Rectangle<float> (x, top, barWidth, juce::jmax (1.5f, dbToY (db - d) - top));
                g.setColour (boostCol.withAlpha (0.9f * a));
                g.fillRect (r);
                juce::Graphics::ScopedSaveState ss (g);
                g.reduceClipRegion (r.toNearestInt());
                g.setColour (juce::Colours::white.withAlpha (0.45f * a));
                for (float hx = r.getX() - r.getHeight(); hx < r.getRight(); hx += 4.0f * sk)
                    g.drawLine (hx, r.getBottom(), hx + r.getHeight(), r.getY(), 1.2f * sk);
                // Donde estaria la barra sin Planck
                g.setColour (juce::Colours::white.withAlpha (0.85f * a));
                g.fillRect (r.getX(), r.getBottom() - 0.75f * sk, r.getWidth(), 1.5f * sk);
            }
            else
            {
                // Lo que Planck le quito: caja cian vacia encima de la barra
                const float y0 = dbToY (db - d);   // d < 0: arriba de la barra
                const auto r = juce::Rectangle<float> (x, y0, barWidth, juce::jmax (1.5f, top - y0));
                g.setColour (cutCol.withAlpha (0.18f * a));
                g.fillRect (r);
                g.setColour (cutCol.withAlpha (0.95f * a));
                g.drawRect (r, 1.2f * sk);
                labelTop = y0;
            }
            if (std::abs (d) >= 0.5f)
            {
                g.setColour ((d > 0.0f ? boostCol : cutCol).withAlpha (a));
                g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
                g.drawText (numText (d), juce::Rectangle<float> (x - 12.0f, juce::jmax (plot.getY(), labelTop - textH - 3.0f), barWidth + 24.0f, textH),
                            juce::Justification::centred);
            }
        }
    }
    else
    {
        // Curva del cambio alrededor de la linea de referencia: arriba lila (sube), abajo cian (baja)
        juce::Path line, area;
        const float yRef = dbToY (refDb);
        float maxUp = 0.0f, maxDown = 0.0f, upHz = 0.0f, downHz = 0.0f;
        for (int p = 0; p < kPoints; ++p)
        {
            const float d = planckCurve[(size_t) p];
            const float x = freqToX (pointHz (p)), y = dbToY (refDb + d);
            if (p == 0) { line.startNewSubPath (x, y); area.startNewSubPath (x, yRef); }
            line.lineTo (x, y); area.lineTo (x, y);
            if (d > maxUp)   { maxUp = d;   upHz = pointHz (p); }
            if (d < maxDown) { maxDown = d; downHz = pointHz (p); }
        }
        area.lineTo (plot.getRight(), yRef); area.closeSubPath();
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<float> (plot.getX(), plot.getY(), plot.getWidth(), yRef - plot.getY()).toNearestInt());
            g.setColour (boostCol.withAlpha (0.30f * a)); g.fillPath (area);
            g.setColour (boostCol.withAlpha (a));         g.strokePath (line, juce::PathStrokeType (2.0f * sk));
        }
        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (juce::Rectangle<float> (plot.getX(), yRef, plot.getWidth(), plot.getBottom() - yRef).toNearestInt());
            g.setColour (cutCol.withAlpha (0.25f * a)); g.fillPath (area);
            g.setColour (cutCol.withAlpha (a));         g.strokePath (line, juce::PathStrokeType (2.0f * sk));
        }
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        const float textH = Palette::big (13.0f, 18.0f);
        // Etiqueta con fondo oscuro para que se lea encima de las barras
        auto tag = [&] (const juce::String& t, juce::Colour c, float hz, float y)
        {
            const float tw = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 12.0f * sk;
            const auto r = juce::Rectangle<float> (juce::jlimit (plot.getX() + 2.0f, plot.getRight() - tw - 2.0f, freqToX (hz) - tw * 0.5f),
                                                   juce::jlimit (plot.getY() + 2.0f, plot.getBottom() - textH - 2.0f, y), tw, textH);
            g.setColour (Palette::background.withAlpha (0.78f * a)); g.fillRoundedRectangle (r, 3.0f * sk);
            g.setColour (c.withAlpha (a)); g.drawText (t, r, juce::Justification::centred, false);
        };
        if (maxUp >= 0.5f)
            tag (numText (maxUp) + " dB  " + frequencyLabel (upHz) + "Hz", boostCol, upHz, dbToY (refDb + maxUp) - textH - 4.0f);
        if (maxDown <= -0.5f)
            tag (numText (maxDown) + " dB  " + frequencyLabel (downHz) + "Hz", cutCol, downHz, dbToY (refDb + maxDown) + 4.0f);
    }

    // Leyenda arriba a la izquierda: de donde viene y que significa cada color
    {
        g.setFont (juce::FontOptions (fs (10.5f), juce::Font::bold));
        const float rowH = 14.0f * sk, sw = 8.0f * sk, gap = 4.0f * sk;
        float x = plot.getX() + 8.0f;
        const float y = plot.getY() + 6.0f + (frozen ? rowH + 2.0f : 0.0f);
        const juce::String who = "PLANCK" + (planckTrack.isNotEmpty() && ! planckSameTrack ? " " + juce::String (juce::CharPointer_UTF8 ("\xc2\xb7")) + " " + planckTrack.toUpperCase() : juce::String());
        auto item = [&] (const juce::String& t, juce::Colour c, bool box)
        {
            if (box) { g.setColour (c.withAlpha (a)); g.fillRect (x, y + rowH * 0.5f - sw * 0.5f, sw, sw); x += sw + gap; }
            g.setColour (c.withAlpha (a));
            const float w = juce::GlyphArrangement::getStringWidth (g.getCurrentFont(), t) + 2.0f;
            g.drawText (t, juce::Rectangle<float> (x, y, w, rowH), juce::Justification::centredLeft);
            x += w + 10.0f * sk;
        };
        item (who, Palette::text, false);
        item ("BOOST", boostCol, true);
        item ("CUT", cutCol, true);
        g.setFont (juce::FontOptions (11.0f));
    }
}
