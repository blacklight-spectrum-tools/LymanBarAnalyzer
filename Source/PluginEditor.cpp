#include "PluginEditor.h"
#include "Palette.h"
#include "UI/Logo.h"
#include "UI/Skin.h"

#if JucePlugin_Build_Standalone
 #include <juce_audio_plugin_client/Standalone/juce_StandaloneFilterWindow.h>
#endif

namespace
{
    constexpr int defaultWidth  = 845, defaultHeight = 555;   // 1.7: mismo tamano que Planck
    constexpr int minWidth      = 640, minHeight     = 420;
    constexpr int maxWidth      = 1920, maxHeight    = 1200;

    const juce::Identifier uiWidthId  { "uiWidth" };
    const juce::Identifier uiHeightId { "uiHeight" };
}

BarSpectrumAnalyzerAudioProcessorEditor::BarSpectrumAnalyzerAudioProcessorEditor (BarSpectrumAnalyzerAudioProcessor& p)
    : AudioProcessorEditor (&p),
      audioProcessor (p),
      listenButton (p.apvts),
      spectrumView (p),
      phaseView (p),
      masterView (p)
{
    setLookAndFeel (&lookAndFeel);
    tooltipWindow.setLookAndFeel (&lookAndFeel);
    themeVersion = Palette::version();
    ++audioProcessor.editorsOpen;

    // Pestanas: botones que se comportan como grupo de radio
    int index = 0;
    for (auto* tab : { &spectrumTab, &phaseTab, &masterTab })
    {
        tab->setClickingTogglesState (true);
        tab->setRadioGroupId (1001);
        ThemeStyle::segment (*tab);
        tab->getProperties().set ("blkTab", true);
        tab->onClick = [this, index] { showTab (index); };
        addAndMakeVisible (tab);
        ++index;
    }

    settingsButton.setTooltip ("Settings: curve speed, range, peak hold, listen mode, colours, large readings");
    settingsButton.setMouseCursor (juce::MouseCursor::PointingHandCursor);
    settingsButton.onClick = [this] { spectrumView.showSettingsMenu (settingsButton); };
    addAndMakeVisible (settingsButton);
    addAndMakeVisible (listenButton);

   #if JucePlugin_Build_Standalone
    if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
    {
        // Standalone: no hay salida de audio (ver processBlock), asi que la
        // entrada no hace retroalimentacion y no necesita el aviso de "muted".
        // Sin salida tampoco tiene sentido el boton MONO.
        listenButton.setVisible (false);
        if (auto* holder = juce::StandalonePluginHolder::getInstance())
            holder->getMuteInputValue().setValue (false);
    }
   #endif

    addChildComponent (spectrumView);
    addChildComponent (phaseView);
    addChildComponent (masterView);
    masterView.onGoToTab = [this] (int i) { showTab (i); };

    showTab (juce::jlimit (0, 2, audioProcessor.lastTab.load()));

    // Ventana redimensionable (esquina inferior derecha o desde el DAW).
    // El tamano se guarda con el proyecto y se recupera al reabrir.
    const auto& state = audioProcessor.apvts.state;
    int w = juce::jlimit (minWidth,  maxWidth,  (int) state.getProperty (uiWidthId,  defaultWidth));
    int h = juce::jlimit (minHeight, maxHeight, (int) state.getProperty (uiHeightId, defaultHeight));
    if (w == 820 && h == 500)          // tamano por defecto de la 1.6: pasa al nuevo
    {
        w = defaultWidth;
        h = defaultHeight;
    }

    setResizable (true, true);
    setResizeLimits (minWidth, minHeight, maxWidth, maxHeight);
    setSize (w, h);

    dcShown = audioProcessor.getLevelMeter().getDcOffset() > LevelMeter::dcWarnLevel;
    listenShown = listenButton.isOn();
    masterTab.setButtonText (masterView.showsMaster() ? "Master" : "Loudness");
    startTimerHz (30);
}

BarSpectrumAnalyzerAudioProcessorEditor::~BarSpectrumAnalyzerAudioProcessorEditor()
{
    stopTimer();
    --audioProcessor.editorsOpen;
    tooltipWindow.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void BarSpectrumAnalyzerAudioProcessorEditor::showTab (int index)
{
    currentTab = index;
    audioProcessor.lastTab.store (index);

    spectrumTab.setToggleState (index == 0, juce::dontSendNotification);
    phaseTab.setToggleState    (index == 1, juce::dontSendNotification);
    masterTab.setToggleState   (index == 2, juce::dontSendNotification);

    spectrumView.setVisible (index == 0);
    phaseView.setVisible    (index == 1);
    masterView.setVisible   (index == 2);
}

void BarSpectrumAnalyzerAudioProcessorEditor::timerCallback()
{
    // Cambio de tema (desde esta ventana o desde otra instancia de Lyman)
    if (themeVersion != Palette::version())
    {
        themeVersion = Palette::version();
        lookAndFeel.refreshColours();
        ThemeStyle::refreshTree (*this);
        spectrumView.resized();          // lecturas grandes: cambia el acomodo
        phaseView.resized();
        masterView.resized();
        sendLookAndFeelChange();
        repaint();
    }

    // Standalone: "Keep window on top" (menu de ajustes)
    if (audioProcessor.wrapperType == juce::AudioProcessor::wrapperType_Standalone)
        if (auto* top = getTopLevelComponent(); top != nullptr && top != this
                && top->isAlwaysOnTop() != Palette::settings().alwaysOnTop)
            top->setAlwaysOnTop (Palette::settings().alwaysOnTop);

    // Solo se redibuja la pestana visible
    if (currentTab == 0)      spectrumView.repaint();
    else if (currentTab == 1) phaseView.repaint();
    else                      masterView.repaint();

    // Boton de escucha (puede prenderlo un pad MIDI) y su aviso grande
    listenButton.refresh();
    if (listenButton.isOn() != listenShown || audioProcessor.isZoneListening() != zoneShown)
    {
        listenShown = listenButton.isOn();
        zoneShown   = audioProcessor.isZoneListening();
        repaint();
    }

    // En que pista esta (el DAW puede mandar o cambiar el nombre en cualquier
    // momento). En un canal, la pestana Master se llama "Loudness".
    if (++roleTicks >= 10)
    {
        roleTicks = 0;
        masterView.refreshRole();
        masterTab.setButtonText (masterView.showsMaster() ? "Master" : "Loudness");
    }

    // Aviso de DC offset en la cabecera (visible en cualquier pestana)
    const bool dc = audioProcessor.getLevelMeter().getDcOffset() > LevelMeter::dcWarnLevel;
    if (dc != dcShown)
    {
        dcShown = dc;
        repaint (dcArea.expanded (4));
    }
}

void BarSpectrumAnalyzerAudioProcessorEditor::resized()
{
    k = Skin::scaleOf (*this);
    headerHeight = juce::roundToInt (67.0f * k);
    const float W = (float) getWidth();

    // Pestanas de acrilico en su bandeja (izquierda)
    tabTray = { 27.0f * k, 25.0f * k, 339.0f * k, 30.5f * k };
    const float tabH = 25.3f * k * 88.0f / 76.0f;           // cuerpo + sombra de la pieza
    const float tabY = 40.0f * k - tabH * 0.5f;
    const float tabW = 109.5f * k, tabGap = 2.0f * k;
    float x = 30.0f * k;
    for (auto* tab : { &spectrumTab, &phaseTab, &masterTab })
    {
        tab->setBounds (juce::Rectangle<float> (x, tabY, tabW, tabH).toNearestInt());
        x += tabW + tabGap;
    }

    // Derecha: logo (identico en toda la serie), SETTINGS y MONO
    logoArea = { W - 162.0f * k, 23.0f * k, 127.0f * k, 34.0f * k };
    const float setW = 74.0f * k;
    settingsButton.setBounds (juce::Rectangle<float> (logoArea.getX() - 16.0f * k - setW, 25.0f * k, setW, 30.0f * k).toNearestInt());
    const float monoH = 25.0f * k * 84.0f / 72.0f, monoW = 58.0f * k * 182.0f / 170.0f;
    listenButton.setBounds (juce::Rectangle<float> ((float) settingsButton.getX() - 6.0f * k - monoW,
                                                    40.0f * k - monoH * 0.5f, monoW, monoH).toNearestInt());

    // Entre las pestanas y MONO: "LYMAN  BAR ANALYZER" (o los avisos)
    const auto& rightNeighbour = listenButton.isVisible() ? (juce::Component&) listenButton : (juce::Component&) settingsButton;
    titleArea = juce::Rectangle<float>::leftTopRightBottom (tabTray.getRight() + 20.0f * k, 22.0f * k,
                                                            (float) rightNeighbour.getX() - 10.0f * k, 58.0f * k);
    dcArea = titleArea.toNearestInt();
    compactLogo = false;

    auto area = getLocalBounds().withTrimmedTop (headerHeight);
    spectrumView.setBounds (area);
    phaseView.setBounds (area);
    masterView.setBounds (area);

    audioProcessor.apvts.state.setProperty (uiWidthId,  getWidth(),  nullptr);
    audioProcessor.apvts.state.setProperty (uiHeightId, getHeight(), nullptr);
}

void BarSpectrumAnalyzerAudioProcessorEditor::paint (juce::Graphics& g)
{
    Skin::drawChassis (g, getWidth(), getHeight(), {});
    Skin::drawTray (g, tabTray, k);

    // Linea grabada bajo la cabecera
    const float ly = (float) headerHeight - 2.0f * k;
    const float lx0 = 30.0f * k, lx1 = (float) getWidth() - 24.0f * k;
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (lx0, ly, lx1, ly + juce::jmax (1.0f, 0.7f * k)));
    g.setColour (juce::Colours::white.withAlpha (0.07f));
    g.fillRect (juce::Rectangle<float>::leftTopRightBottom (lx0, ly + juce::jmax (1.0f, 0.7f * k), lx1, ly + 2.0f * juce::jmax (1.0f, 0.7f * k)));

    Skin::drawLogo (g, logoArea, juce::Colour (177, 164, 155));

    const bool listening = listenShown || zoneShown;
    auto t = titleArea;

    if (dcShown && ! listening)
    {
        // Aviso de DC offset: la onda esta corrida del cero (suele venir de un
        // sample o de un plugin). Come headroom y hace "clics" al cortar.
        auto pill = t.withSizeKeepingCentre (juce::jmin (t.getWidth(), 210.0f * k), 22.0f * k);
        g.setColour (Palette::warn.withAlpha (0.16f));
        g.fillRoundedRectangle (pill, pill.getHeight() * 0.5f);
        g.setColour (Palette::warn);
        g.drawRoundedRectangle (pill, pill.getHeight() * 0.5f, 1.0f);
        g.setFont (Skin::grotesk (11.5f * k));
        g.drawFittedText (pill.getWidth() > 170.0f * k ? "DC OFFSET - high-pass at ~20 Hz" : "DC OFFSET",
                          pill.toNearestInt(), juce::Justification::centred, 1);
    }
    else if (listening)
    {
        // Mientras se escucha (Mono / Side / una zona), el titulo se vuelve el aviso
        const juce::String what = zoneShown ? "ZONE SOLO" : listenButton.isSideMode() ? "SIDE ONLY" : "MONO CHECK";
        Skin::drawGlowText (g, what, t.withTrimmedBottom (t.getHeight() * 0.42f), Skin::grotesk (17.0f * k),
                            Palette::warn, juce::Justification::bottomLeft, 1.0f * k);
        Skin::drawEngraved (g, "OFF ON EXPORT", t.withTrimmedTop (t.getHeight() * 0.6f), Skin::grotesk (10.0f * k),
                            Palette::warn.withAlpha (0.8f), juce::Justification::topLeft);
    }
    else if (t.getWidth() > 60.0f * k)
    {
        const auto big = Skin::grotesk (19.5f * k), small = Skin::grotesk (10.6f * k);
        const float bw = juce::GlyphArrangement::getStringWidth (big, "LYMAN");
        Skin::drawEngraved (g, "LYMAN", t.withWidth (bw + 2.0f), big, juce::Colour (200, 192, 210), juce::Justification::centredLeft);
        if (t.getWidth() > bw + 12.0f * k + juce::GlyphArrangement::getStringWidth (small, "BAR ANALYZER"))
            Skin::drawEngraved (g, "BAR ANALYZER", t.withTrimmedLeft (bw + 12.0f * k).translated (0.0f, 1.0f * k), small,
                                juce::Colour (178, 170, 190), juce::Justification::centredLeft);
    }
}

void BarSpectrumAnalyzerAudioProcessorEditor::paintOverChildren (juce::Graphics& g)
{
    // Mientras se escucha en Mono / Side (lo unico que cambia el sonido), la
    // ventana entera lleva un marco amarillo: imposible no verlo, y no tapa
    // ninguna lectura. El texto del aviso va en el lugar del logo.
    if (! listenButton.isOn())
        return;

    g.setColour (Palette::warn);
    g.drawRect (getLocalBounds(), juce::jmax (2, juce::roundToInt (3.0f * k)));
}
