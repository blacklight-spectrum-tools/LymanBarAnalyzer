#include "MasterView.h"
#include "../PluginProcessor.h"
#include "../Palette.h"
#include "BlacklightLookAndFeel.h"
#include "Skin.h"

namespace
{
    constexpr float scaleMin = -24.0f, scaleMax = -6.0f;   // escala de sonoridad (LUFS)

    // Objetivos de normalizacion para musica (nov 2026). Spotify sube las
    // canciones mas bajitas (limitado por los picos); YouTube y Apple Music
    // solo bajan; las demas no publican si suben.
    struct PlatformInfo { const char* name; float target; int boost; };
    constexpr PlatformInfo platforms[] = {
        { "Spotify",        -14.0f, 1 },
        { "YouTube",        -14.0f, 0 },
        { "Apple Music",    -16.0f, 0 },
        { "Amazon / TIDAL", -14.0f, 2 },
        { "Deezer",         -15.0f, 2 },
    };

    // En el master el limite es -1 dBTP (streaming); en un canal se pide
    // un poco mas de margen para que el master tenga espacio
    juce::Colour tpColour (float db, bool onMaster)
    {
        if (db > 0.0f)                         return Palette::danger;
        if (db > (onMaster ? -1.0f : -3.0f))   return Palette::warn;
        return Palette::ok;
    }
}

MasterView::MasterView (BarSpectrumAnalyzerAudioProcessor& p)
    : processor (p),
      level (p.getLevelMeter()),
      truePeak (p.getTruePeakMeter())
{
    setOpaque (true);
    ThemeStyle::segment (resetButton);
    resetButton.onClick = [this]
    {
        level.requestLoudnessReset();
        truePeak.requestReset();
    };
    resetButton.setTooltip ("Restart Integrated, LRA, maximums, True Peak and clip count");
    addAndMakeVisible (resetButton);

    ThemeStyle::segment (checkButton);
    checkButton.setClickingTogglesState (true);
    checkButton.setTooltip ("Everything Lyman measured, in one list: what lights up and where to look");
    checkButton.onClick = [this] { setQuickCheck (checkButton.getToggleState()); };
    addAndMakeVisible (checkButton);
    quickCheck = processor.quickCheckOn.load();
    checkButton.setToggleState (quickCheck, juce::dontSendNotification);

    // Donde esta Lyman: automatico (nombre de la pista) o a mano
    roleLabel.setText ("ON", juce::dontSendNotification);
    roleLabel.setFont (juce::FontOptions (11.0f, juce::Font::bold));
    roleLabel.setJustificationType (juce::Justification::centredRight);
    ThemeStyle::dimLabel (roleLabel);
    addChildComponent (roleLabel);                 // 1.7: grabado en el metal (paintDecor)

    int index = 0;
    for (auto* b : { &roleAuto, &roleMaster, &roleChannel })
    {
        b->setClickingTogglesState (true);
        b->setRadioGroupId (2001);
        ThemeStyle::segment (*b);
        b->setConnectedEdges ((index > 0 ? juce::Button::ConnectedOnLeft : 0)
                            | (index < 2 ? juce::Button::ConnectedOnRight : 0));
        b->onClick = [this, index]
        {
            processor.setTrackRole (index);
            refreshRole();
            repaint();
        };
        addAndMakeVisible (b);
        ++index;
    }
    roleAuto.setTooltip ("Use the track name sent by the DAW (\"Master\" = master)");
    roleMaster.setTooltip ("Lyman is on the master: show what streaming platforms do");
    roleChannel.setTooltip ("Lyman is on a channel (vocal, beat, bus...): compare channels instead");

    refreshRole();
}

void MasterView::refreshRole()
{
    master    = processor.isOnMaster();
    trackName = processor.getTrackName();

    const int role = processor.getTrackRole();
    roleAuto.setToggleState    (role == BarSpectrumAnalyzerAudioProcessor::roleAuto,    juce::dontSendNotification);
    roleMaster.setToggleState  (role == BarSpectrumAnalyzerAudioProcessor::roleMaster,  juce::dontSendNotification);
    roleChannel.setToggleState (role == BarSpectrumAnalyzerAudioProcessor::roleChannel, juce::dontSendNotification);

    // En automatico, el boton dice lo que se detecto
    if (role == BarSpectrumAnalyzerAudioProcessor::roleAuto)
        roleAuto.setButtonText (trackName.isEmpty() ? "Auto" : "Auto: " + juce::String (master ? "master" : "channel"));
    else
        roleAuto.setButtonText ("Auto");
}

juce::String MasterView::formatLufs (float v)
{
    return v <= -69.9f ? juce::String ("--") : juce::String (v, 1);
}

juce::String MasterView::formatTime (double seconds)
{
    const int s = (int) seconds;
    return juce::String (s / 60) + ":" + juce::String (s % 60).paddedLeft ('0', 2);
}

void MasterView::resized()
{
    // Medidas de la vista previa aprobada (render a 3x, ventana de 845 x 555)
    k = Skin::scaleOf (*this);
    decorDirty = true;
    const float W = (float) getWidth(), H = (float) getHeight();

    // Izquierda: sonoridad
    const float X = 36.7f * k, X2 = W * 0.533f;
    const float LW = X2 - 30.0f * k - X;
    loudTitle  = { X, 16.7f * k, LW, 12.0f * k };
    bigDisplay = { X, 33.3f * k, 156.7f * k, 56.7f * k };
    intLabel   = { X + 173.3f * k, 40.0f * k, LW - 173.3f * k, 14.0f * k };
    intSub     = { X + 173.3f * k, 55.0f * k, LW - 173.3f * k, 13.0f * k };
    marksRow   = { X, 102.0f * k, LW, 11.0f * k };
    loudSlot   = { X, 116.0f * k, LW, 14.7f * k };
    ticksRow   = { X, 134.0f * k, LW, 11.0f * k };
    const float cw = (LW - 3.0f * 10.0f * k) / 4.0f;
    for (int i = 0; i < 4; ++i)
    {
        statLabels[i]   = { X + (float) i * (cw + 10.0f * k), 158.0f * k, cw, 12.0f * k };
        statDisplays[i] = { X + (float) i * (cw + 10.0f * k), 172.0f * k, cw, 28.0f * k };
    }
    hintRect = { X, 216.7f * k, LW, 40.0f * k };

    // Abajo: Reset a la izquierda; "ON  Auto | Master | Channel" a la derecha
    const float body = 25.3f * k, bh = body * 84.0f / 72.0f, by = H - 61.3f * k;
    auto place = [&] (juce::Component& c, float x0, float w)
    {
        const float m = (bh - body) * 0.5f;
        c.setBounds (juce::Rectangle<float> (x0 - m, by - m, w + 2.0f * m, bh).toNearestInt());
    };
    place (resetButton, X, 76.7f * k);
    place (checkButton, X + 76.7f * k + 8.0f * k, 104.0f * k);
    const float rx = W - 23.0f * k - 3.0f * 76.0f * k - 2.0f * 2.3f * k;
    place (roleAuto,    rx, 76.0f * k);
    place (roleMaster,  rx + 78.3f * k, 76.0f * k);
    place (roleChannel, rx + 156.6f * k, 76.0f * k);
    roleLabelArea = { rx - 46.0f * k, by, 38.0f * k, body };
    if (hintRect.getBottom() > by - 8.0f * k)
        hintRect = hintRect.withBottom (by - 8.0f * k);

    // Derecha: True Peak, PLR y plataformas
    const float RW = W - 25.0f * k - X2;
    tpTitle      = { X2, 16.7f * k, RW, 12.0f * k };
    tpDisplay    = { X2, 33.3f * k, 140.0f * k, 42.7f * k };
    clipsDisplay = { X2 + RW - 40.0f * k, 33.3f * k, 40.0f * k, 42.7f * k };
    tpLed        = juce::Rectangle<float>::leftTopRightBottom (X2 + 154.0f * k, 33.3f * k, clipsDisplay.getX() - 6.0f * k, 76.0f * k);
    plrTitle     = { X2, 100.0f * k, RW, 12.0f * k };
    plrDisplay   = { X2, 116.0f * k, 100.0f * k, 33.3f * k };
    plrLed       = { X2 + 114.0f * k, 116.0f * k, RW - 114.0f * k, 33.3f * k };
    streamTitle  = { X2, 170.7f * k, RW, 12.0f * k };
    const float sTop = 185.3f * k;
    streamBezel  = juce::Rectangle<float>::leftTopRightBottom (X2 - 3.3f * k, sTop, X2 + RW + 3.3f * k,
                                                               juce::jmax (sTop + 60.0f * k, juce::jmin (sTop + 173.4f * k, by - 14.0f * k)));
    streamGlass  = streamBezel.reduced (Skin::bezelRing (k));

    loudArea = {}; tpArea = {}; plrArea = {}; streamArea = streamGlass.reduced (14.0f * k, 10.0f * k);

    // Revision rapida: toda la columna derecha en una sola visera
    checkTitle = tpTitle;
    checkBezel = juce::Rectangle<float>::leftTopRightBottom (X2 - 3.3f * k, 33.3f * k, X2 + RW + 3.3f * k,
                                                             juce::jmax (33.3f * k + 120.0f * k, by - 14.0f * k));
    checkGlass = checkBezel.reduced (Skin::bezelRing (k));
    auto inner = checkGlass.reduced (12.0f * k, 8.0f * k);
    const float rowsH = juce::jmin (7.0f * 30.0f * k, inner.getHeight() * 0.62f);
    checkRows = inner.removeFromTop (rowsH);
    inner.removeFromTop (8.0f * k);
    checkInfo = inner;
}

void MasterView::setQuickCheck (bool on)
{
    quickCheck = on;
    processor.quickCheckOn.store (on);
    checkButton.setToggleState (on, juce::dontSendNotification);
    hoverRow = -1;
    decorDirty = true;
    repaint();
}

void MasterView::paintDecor (juce::Graphics& g)
{
    if (auto* parent = getParentComponent())
        Skin::drawChassis (g, parent->getWidth(), parent->getHeight(), getPosition());

    const auto title = Skin::grotesk (11.5f * k);
    Skin::drawEngraved (g, "LOUDNESS  (LUFS)", loudTitle, title, Skin::text, juce::Justification::centredLeft);
    Skin::drawDisplayBox (g, bigDisplay);
    Skin::drawEngraved (g, "INTEGRATED", intLabel, Skin::grotesk (13.0f * k), Skin::text, juce::Justification::centredLeft);
    const char* names[] = { "MOMENTARY", "SHORT-TERM", "LRA", "MAX S" };
    for (int i = 0; i < 4; ++i)
    {
        Skin::drawEngraved (g, names[i], statLabels[i], Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredLeft);
        Skin::drawDisplayBox (g, statDisplays[i]);
    }
    if (! hintRect.isEmpty() && hintRect.getHeight() >= 24.0f * k)
    {
        g.setColour (Skin::textDim);
        g.setFont (Skin::mono (10.5f * k));
        g.drawFittedText (decorMaster ? "Integrated is what streaming platforms use. Press Reset, then play "
                                        "the song from start to end.  LRA: how much the volume moves between "
                                        "soft and loud parts."
                                      : "On a channel, LUFS tells how loud this element is. Compare it with "
                                        "other channels (vocal vs. beat), not with streaming targets.  LRA: "
                                        "how much its volume moves.",
                          hintRect.toNearestInt(), juce::Justification::topLeft, 3, 0.9f);
    }

    if (decorCheck)
    {
        Skin::drawEngraved (g, "QUICK CHECK  (what Lyman measured)", checkTitle, title, Skin::text, juce::Justification::centredLeft);
        Skin::drawBezel (g, checkBezel, k);
        Skin::drawEngraved (g, "ON", roleLabelArea, Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredRight);
        return;
    }

    Skin::drawEngraved (g, "TRUE PEAK  (max)", tpTitle, title, Skin::text, juce::Justification::centredLeft);
    Skin::drawEngraved (g, "CLIPS", tpTitle, Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredRight);
    Skin::drawDisplayBox (g, tpDisplay);
    Skin::drawDisplayBox (g, clipsDisplay);
    Skin::drawEngraved (g, "PLR  (dynamics: True Peak - Integrated)", plrTitle, title, Skin::text, juce::Justification::centredLeft);
    Skin::drawDisplayBox (g, plrDisplay);
    Skin::drawEngraved (g, decorMaster ? "STREAMING  (what each platform does)" : "CHANNEL", streamTitle, title, Skin::text,
                        juce::Justification::centredLeft);
    Skin::drawBezel (g, streamBezel, k);
    Skin::drawEngraved (g, "ON", roleLabelArea, Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredRight);
}

void MasterView::paint (juce::Graphics& g)
{
    const float phys = Skin::physicalScale (g);
    if (decorDirty || ! decor.isValid() || decorScale != phys || decorMaster != master || decorCheck != quickCheck)
    {
        decorMaster = master;
        decorCheck  = quickCheck;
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

    drawLoudness (g);
    if (quickCheck)
    {
        drawQuickCheck (g);
        return;
    }
    drawTruePeak (g);
    drawPlr (g);
    if (master) drawStreaming (g);
    else        drawChannel (g);
}

void MasterView::drawLed (juce::Graphics& g, juce::Rectangle<float> row, juce::Colour c, const juce::String& text)
{
    // row: zona a la derecha de un display; LED + texto (y una segunda linea si la hay)
    const float r = 5.6f * k;
    Skin::drawLed (g, { row.getX() + r + 2.0f * k, row.getCentreY() }, r, c, c != Palette::idle);
    auto t = row.withTrimmedLeft (2.0f * r + 10.0f * k);
    g.setColour (c == Palette::idle ? Skin::textDim : c);
    g.setFont (Skin::grotesk (13.5f * k));
    g.drawFittedText (text, t.toNearestInt(), juce::Justification::centredLeft, 2, 0.8f);
}

namespace
{
    void displayText (juce::Graphics& g, juce::Rectangle<float> box, const juce::String& t, float size = 0.78f,
                      juce::Justification j = juce::Justification::centredRight)
    {
        auto f = Skin::monoBold (box.getHeight() * size);
        const float maxW = box.getWidth() - box.getHeight() * 0.5f;
        const float w = juce::GlyphArrangement::getStringWidth (f, t);
        if (w > maxW && w > 0.0f)
            f = Skin::monoBold (box.getHeight() * size * juce::jmax (0.5f, maxW / w));
        Skin::drawGlowText (g, t, box.reduced (box.getHeight() * 0.28f, 0.0f), f, Skin::orange, j,
                            juce::jmax (0.8f, box.getHeight() * 0.035f));
    }
}

void MasterView::drawLoudness (juce::Graphics& g)
{
    const float I     = level.getLufsIntegrated();
    const double secs = level.getIntegratedSeconds();
    const bool  hasI  = I > -69.9f;

    displayText (g, bigDisplay, formatLufs (I));
    g.setColour (Skin::textDim);
    g.setFont (Skin::mono (11.0f * k));
    g.drawText ((master ? "whole song  " : "since reset  ") + formatTime (secs), intSub, juce::Justification::centredLeft);

    // Ranura -24..-6 con los objetivos de las plataformas
    auto t = [] (float v) { return (juce::jlimit (scaleMin, scaleMax, v) - scaleMin) / (scaleMax - scaleMin); };
    const float in = juce::jmax (1.5f, loudSlot.getHeight() * 0.14f);
    auto xFor = [&] (float v) { return loudSlot.getX() + in + t (v) * (loudSlot.getWidth() - 2.0f * in); };
    std::vector<Skin::Zone> zones;
    if (master)
        zones.push_back ({ t (-16.0f), t (-14.0f), Palette::ok });
    Skin::drawSlot (g, loudSlot, zones, hasI ? t (I) : -1.0f, master ? std::vector<float> { t (-16.0f), t (-14.0f) } : std::vector<float> {});

    const float S = level.getLufsShort();
    if (S > -69.9f)
    {
        g.setColour (Skin::textDim);
        g.fillRect (xFor (S) - 0.75f * k, loudSlot.getY() + in, 1.5f * k, loudSlot.getHeight() - 2.0f * in);
    }

    g.setFont (Skin::mono (11.0f * k));
    g.setColour (Skin::textDim);
    for (float v = scaleMin; v <= scaleMax + 0.01f; v += 2.0f)
    {
        auto r = juce::Rectangle<float> (xFor (v) - 16.0f * k, ticksRow.getY(), 32.0f * k, ticksRow.getHeight());
        const auto just = v <= scaleMin ? juce::Justification::centredLeft
                        : (v >= scaleMax ? juce::Justification::centredRight : juce::Justification::centred);
        if (v <= scaleMin) r.setX (loudSlot.getX());
        if (v >= scaleMax) r.setX (loudSlot.getRight() - r.getWidth());
        g.drawText (juce::String ((int) v), r, just);
    }
    if (master)
    {
        g.drawText ("Apple -16", juce::Rectangle<float> (xFor (-16.0f) - 80.0f * k, marksRow.getY(), 78.0f * k, marksRow.getHeight()),
                    juce::Justification::centredRight);
        g.drawText ("-14 Spotify / YouTube", juce::Rectangle<float> (xFor (-14.0f) + 3.0f * k, marksRow.getY(), 160.0f * k, marksRow.getHeight()),
                    juce::Justification::centredLeft);
    }

    const juce::String values[] = {
        formatLufs (level.getLufsMomentary()),
        formatLufs (S),
        hasI && secs >= 3.0 ? juce::String (level.getLoudnessRange(), 1) + " LU" : juce::String ("--"),
        formatLufs (level.getMaxShort())
    };
    for (int i = 0; i < 4; ++i)
        displayText (g, statDisplays[i], values[i]);
}

static float roundTp (float tp) { return std::round (tp * 10.0f) / 10.0f; }

void MasterView::drawTruePeak (juce::Graphics& g)
{
    const float tp = truePeak.getMaxDb();
    const bool has = tp > -99.0f;
    displayText (g, tpDisplay, has ? (tp > 0.0f ? "+" : "") + juce::String (tp, 1) + " dBTP" : juce::String ("--"), 0.62f);

    const int clips = truePeak.getClipCount();
    displayText (g, clipsDisplay, juce::String (clips), 0.62f, juce::Justification::centred);

    if (! has)                      drawLed (g, tpLed, Palette::idle,   "No signal");
    else if (master && tp > 0.0f)   drawLed (g, tpLed, Palette::danger, "Clipping - lower the limiter ceiling");
    // 1.7.1: el aviso usa el mismo redondeo que el numero en pantalla (y que la
    // tabla de streaming), asi -1.0 nunca sale "arriba" en un lado y "abajo" en otro
    else if (master && roundTp (tp) > -1.0f)  drawLed (g, tpLed, Palette::warn, "Above -1 dBTP - may distort on streaming");
    else if (master)                drawLed (g, tpLed, Palette::ok,     "Safe for streaming (at or below -1 dBTP)");
    else if (tp > 0.0f)             drawLed (g, tpLed, Palette::danger, "Over 0 dB - lower this channel");
    else if (tp > -3.0f)            drawLed (g, tpLed, Palette::warn,   "Little headroom on this channel");
    else                            drawLed (g, tpLed, Palette::ok,     "Headroom OK on this channel");
    juce::ignoreUnused (tpColour);
}

void MasterView::drawPlr (juce::Graphics& g)
{
    const float I  = level.getLufsIntegrated();
    const float tp = truePeak.getMaxDb();
    const bool  ok = I > -69.9f && tp > -99.0f && level.getIntegratedSeconds() >= 3.0;
    const float plr = tp - I;

    displayText (g, plrDisplay, ok ? juce::String (plr, 1) + " dB" : juce::String ("--"), 0.7f);

    if (! ok)             drawLed (g, plrLed, Palette::idle,   "Play a few seconds");
    else if (! master)
    {
        // En un canal no hay "bueno" o "malo": un bajo denso esta bien.
        drawLed (g, plrLed, Skin::lav, plr >= 12.0f ? "Very dynamic (lots of transients)"
                                     : plr >= 7.0f  ? "Moderately compressed"
                                                    : "Very dense (heavily compressed)");
    }
    else if (plr >= 9.0f) drawLed (g, plrLed, Palette::ok,     "Healthy dynamics");
    else if (plr >= 7.0f) drawLed (g, plrLed, Palette::warn,   "Dense - check the punch");
    else                  drawLed (g, plrLed, Palette::danger, "Over-compressed - little punch left");
}

void MasterView::drawStreaming (juce::Graphics& g)
{
    auto a = streamArea;
    const float I  = level.getLufsIntegrated();
    const float tp = truePeak.getMaxDb();
    const bool  hasI = I > -69.9f && level.getIntegratedSeconds() >= 3.0;

    const int count = (int) std::size (platforms);
    const float rowH = juce::jmin (27.3f * k, a.getHeight() / (float) count) - 0.01f;
    int rowIndex = 0;

    for (const auto& pl : platforms)
    {
        if (a.getHeight() < rowH) break;
        auto row = a.removeFromTop (rowH);
        if (rowIndex++ > 0)
        {
            g.setColour (juce::Colour (0xff3C365A));
            g.fillRect (row.getX(), row.getY(), row.getWidth(), juce::jmax (1.0f, 0.4f * k));
        }
        g.setFont (Skin::grotesk (12.5f * k));
        g.setColour (juce::Colour (214, 204, 236));
        g.drawText (pl.name, row.removeFromLeft (110.0f * k), juce::Justification::centredLeft);
        g.setFont (Skin::monoBold (12.5f * k));
        g.setColour (Skin::orange);
        g.drawText (juce::String ((int) pl.target), row.removeFromLeft (40.0f * k), juce::Justification::centredLeft);
        g.setFont (Skin::mono (11.5f * k));

        juce::String text = "--";
        juce::Colour colour = juce::Colour (150, 140, 172);
        if (hasI)
        {
            const float diff = pl.target - I;   // negativo: te bajan
            if (diff < -0.05f)
            {
                text   = "turned down " + juce::String (diff, 1) + " dB";
                colour = diff < -4.0f ? Palette::warn : juce::Colour (226, 218, 240);
            }
            else if (diff <= 0.05f)
            {
                text = "on target";
                colour = Palette::ok;
            }
            else if (pl.boost == 1)
            {
                // Spotify sube, pero sin pasar de -1 dBTP. Mismo redondeo que el
                // indicador de True Peak (1.7.1)
                const float tpR   = roundTp (tp);
                const float room  = juce::jmax (0.0f, -1.0f - tpR);
                const float boost = juce::jmin (diff, room);
                if (boost < 0.05f)
                    text = tpR > -1.0f ? "no boost: peaks above -1 dBTP"
                                       : "no boost: peaks already at -1 dBTP";
                else
                    text = "turned up +" + juce::String (boost, 1) + " dB" + (boost < diff - 0.05f ? " (limited by peaks)" : "");
            }
            else if (pl.boost == 0)
            {
                text = "plays " + juce::String (diff, 1) + " dB quieter (no boost)";
            }
            else
            {
                text = "may play quieter";
            }
        }
        g.setColour (colour);
        g.drawFittedText (text, row.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }
}

void MasterView::drawChannel (juce::Graphics& g)
{
    auto a = streamArea;

    if (trackName.isNotEmpty())
    {
        g.setColour (Skin::orange);
        g.setFont (Skin::monoBold (12.5f * k));
        g.drawFittedText (trackName.toUpperCase(), a.removeFromTop (18.0f * k).toNearestInt(), juce::Justification::centredLeft, 1);
        a.removeFromTop (6.0f * k);
    }
    g.setColour (juce::Colour (214, 204, 236));
    g.setFont (Skin::mono (11.5f * k));
    g.drawFittedText ("Streaming platforms measure the whole song, so their table only "
                      "shows on the master.\n\n"
                      "Here: compare LUFS between channels to balance them, and keep a few "
                      "dB of True Peak headroom so the master has room.",
                      a.toNearestInt(), juce::Justification::topLeft, 8);
}

//==============================================================================
// Revision rapida (1.8)
//==============================================================================
std::vector<MasterView::CheckRow> MasterView::buildChecks() const
{
    std::vector<CheckRow> rows;
    const auto idle = Palette::idle;

    // --- True Peak (toda la cancion) ---
    {
        const float tp = truePeak.getMaxDb();
        const int clips = truePeak.getClipCount();
        CheckRow r { "True Peak", "--", "No signal yet", {}, idle };
        if (tp > -99.0f)
        {
            r.value = (tp > 0.0f ? "+" : "") + juce::String (tp, 1) + " dBTP";
            if (clips > 0) r.value << "  " << clips << (clips == 1 ? " clip" : " clips");
            const float tpR = roundTp (tp);
            if (master)
            {
                r.colour  = tp > 0.0f ? Palette::danger : (tpR > -1.0f ? Palette::warn : Palette::ok);
                r.verdict = tp > 0.0f ? "Over 0 dB: clipping" : (tpR > -1.0f ? "Above -1 dBTP" : "At or below -1 dBTP");
            }
            else
            {
                r.colour  = tp > 0.0f ? Palette::danger : (tp > -3.0f ? Palette::warn : Palette::ok);
                r.verdict = tp > 0.0f ? "Over 0 dB on this channel" : (tp > -3.0f ? "Little headroom" : "Headroom left for the master");
            }
        }
        r.why = master ? "The highest peak, including the ones between samples. Platforms convert to MP3/AAC, "
                         "and peaks above -1 dBTP can distort in that step. Where to look: the ceiling of "
                         "the last limiter, or a true-peak limiter."
                       : "This channel's highest peak. A few dB of space here leaves room for the master "
                         "and its processing. Where to look: this channel's fader or its last plugin.";
        rows.push_back (r);
    }

    const float I = level.getLufsIntegrated();
    const bool hasI = I > -69.9f && level.getIntegratedSeconds() >= 3.0;

    // --- Volumen (master: lo que hacen las plataformas; canal: solo describe) ---
    {
        CheckRow r { master ? "Loudness" : "Level", hasI ? juce::String (I, 1) + " LUFS" : juce::String ("--"),
                     "Play a few seconds", {}, idle };
        if (hasI && master)
        {
            const float diff = -14.0f - I;     // Spotify / YouTube
            if (diff < -0.05f)
            {
                r.verdict = "Turned down " + juce::String (-diff, 1) + " dB on streaming";
                r.colour  = diff < -4.0f ? Palette::warn : Palette::ok;
            }
            else if (diff <= 0.05f) { r.verdict = "On the streaming target"; r.colour = Palette::ok; }
            else                    { r.verdict = "Quieter than -14: YouTube won't raise it"; r.colour = Palette::ok; }
        }
        else if (hasI)
        {
            r.verdict = "Compare it with your other channels";
            r.judged  = false;
        }
        r.why = master ? "Integrated loudness of what you played since Reset. Spotify and YouTube play songs "
                         "near -14 LUFS: a louder master is turned down, so the extra loudness doesn't arrive, "
                         "but the compression does. If that density is the sound you want, it's a valid choice."
                       : "How loud this element is. On a channel there is no target: compare it with the "
                         "other channels (vocal against beat) to balance them.";
        rows.push_back (r);
    }

    // --- Dinamica (PLR) ---
    {
        const float tp = truePeak.getMaxDb();
        const bool ok = hasI && tp > -99.0f;
        const float plr = tp - I;
        CheckRow r { "Dynamics (PLR)", ok ? juce::String (plr, 1) + " dB" : juce::String ("--"), "Play a few seconds", {}, idle };
        if (ok && master)
        {
            r.colour  = plr >= 9.0f ? Palette::ok : (plr >= 7.0f ? Palette::warn : Palette::danger);
            r.verdict = plr >= 9.0f ? "Room for the hits" : (plr >= 7.0f ? "Dense: check the punch" : "Very dense: little punch left");
        }
        else if (ok)
        {
            r.judged  = false;
            r.verdict = plr >= 12.0f ? "Very dynamic" : (plr >= 7.0f ? "Moderately compressed" : "Very dense");
        }
        r.why = "How far the peaks rise above the average loudness. Little distance means the hits "
                "(kick, snare) barely stand out. Where to look: the limiter and the compressors "
                "on the master or on the drums.";
        rows.push_back (r);
    }

    // --- Movimiento (LRA): solo describe ---
    {
        CheckRow r { "Movement (LRA)", hasI ? juce::String (level.getLoudnessRange(), 1) + " LU" : juce::String ("--"),
                     hasI ? "Soft-to-loud range of the song" : "Play a few seconds", {}, idle };
        r.judged = false;
        r.why = "How much the volume changes between soft and loud parts. There's no right value: a ballad "
                "moves more than a club track. Compare it with a reference song of the same style.";
        rows.push_back (r);
    }

    auto& stereo = processor.getStereoAnalyzer();
    auto& phase  = processor.getPhaseAnalyzer();
    auto fmtCorr = [] (float c) { return (c >= 0.0f ? "+" : "") + juce::String (c, 2); };

    // --- Graves en mono ---
    {
        const bool present = stereo.hasLowSignal();
        const float c = stereo.getLowCorrelation();
        const auto st = StereoAnalyzer::lowStatusFor (c, present);
        CheckRow r { "Low end (mono)", present ? fmtCorr (c) : juce::String ("--"), "No low end", {}, idle };
        r.now = true; r.tab = 1;
        if (st == StereoAnalyzer::Status::ok)     { r.colour = Palette::ok;     r.verdict = "Mono"; }
        if (st == StereoAnalyzer::Status::warn)   { r.colour = Palette::warn;   r.verdict = "Slightly wide"; }
        if (st == StereoAnalyzer::Status::danger) { r.colour = Palette::danger; r.verdict = "Stereo bass"; }
        r.why = "How alike left and right are below 120 Hz. Wide bass loses power on mono speakers and in "
                "clubs. Where to look: stereo wideners or reverbs on the bass and kick.";
        rows.push_back (r);
    }

    // --- Fase ---
    {
        const bool present = phase.isSignalPresent();
        const float c = phase.getCorrelation();
        const auto st = PhaseAnalyzer::statusFor (c, present);
        CheckRow r { "Phase", present ? fmtCorr (c) : juce::String ("--"), "No signal", {}, idle };
        r.now = true; r.tab = 1;
        if (st == PhaseAnalyzer::Status::ok)     { r.colour = Palette::ok;     r.verdict = "Mono-safe"; }
        if (st == PhaseAnalyzer::Status::warn)   { r.colour = Palette::warn;   r.verdict = "Wide: check in mono"; }
        if (st == PhaseAnalyzer::Status::danger) { r.colour = Palette::danger; r.verdict = "Cancellation risk"; }
        r.why = "Whether left and right add up or cancel when summed to mono (phones, some speakers). "
                "Wide reverbs and pads are normal; below zero, parts can disappear. Where to look: "
                "polarity, a delay between L and R, wideners.";
        rows.push_back (r);
    }

    // --- Balance L/R ---
    {
        const bool present = stereo.hasBalanceSignal();
        const float db = stereo.getBalanceDb();
        const auto st = StereoAnalyzer::balanceStatusFor (db, present);
        CheckRow r { "Balance L/R", "--", "No signal", {}, idle };
        r.now = true; r.tab = 1;
        if (present)
            r.value = std::abs (db) < 0.1f ? juce::String ("0.0 dB") : (db > 0.0f ? "R +" : "L +") + juce::String (std::abs (db), 1) + " dB";
        const juce::String side = db > 0.0f ? "right" : "left";
        if (st == StereoAnalyzer::Status::ok)     { r.colour = Palette::ok;     r.verdict = "Centred"; }
        if (st == StereoAnalyzer::Status::warn)   { r.colour = Palette::warn;   r.verdict = "Leaning " + side; }
        if (st == StereoAnalyzer::Status::danger) { r.colour = Palette::danger; r.verdict = "Leans " + side; }
        r.why = "Whether one side is louder overall. A song can lean on purpose for a moment; if it stays "
                "there, look at pans and at sounds that only live on one side.";
        rows.push_back (r);
    }
    return rows;
}

int MasterView::rowAt (juce::Point<float> p) const
{
    if (! quickCheck || ! checkRows.contains (p)) return -1;
    const float rowH = checkRows.getHeight() / 7.0f;
    return juce::jlimit (0, 6, (int) ((p.y - checkRows.getY()) / rowH));
}

void MasterView::mouseMove (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position);
    if (r != hoverRow) { hoverRow = r; repaint (checkBezel.toNearestInt()); }
    setMouseCursor (r >= 0 && buildChecks()[(size_t) r].tab >= 0 ? juce::MouseCursor::PointingHandCursor
                                                                  : juce::MouseCursor::NormalCursor);
}

void MasterView::mouseExit (const juce::MouseEvent&)
{
    if (hoverRow != -1) { hoverRow = -1; repaint (checkBezel.toNearestInt()); }
}

void MasterView::mouseUp (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position);
    if (r < 0 || ! onGoToTab) return;
    const int tab = buildChecks()[(size_t) r].tab;
    if (tab >= 0) onGoToTab (tab);
}

void MasterView::drawQuickCheck (juce::Graphics& g)
{
    const auto rows = buildChecks();
    const float rowH = checkRows.getHeight() / (float) rows.size();
    const float r = 5.0f * k;
    const float labelW = checkRows.getWidth() * 0.34f, valueW = checkRows.getWidth() * 0.27f;

    for (size_t i = 0; i < rows.size(); ++i)
    {
        const auto& c = rows[i];
        auto row = juce::Rectangle<float> (checkRows.getX(), checkRows.getY() + (float) i * rowH, checkRows.getWidth(), rowH);
        if ((int) i == hoverRow)
        {
            g.setColour (Skin::lav.withAlpha (0.10f));
            g.fillRoundedRectangle (row.expanded (6.0f * k, 0.0f), 4.0f * k);
        }
        else if (i > 0)
        {
            g.setColour (juce::Colour (0xff3C365A));
            g.fillRect (row.getX(), row.getY(), row.getWidth(), juce::jmax (1.0f, 0.4f * k));
        }

        // LED: el mismo color que el medidor; sin juicio, un aro tenue
        const juce::Point<float> led { row.getX() + r + 1.0f * k, row.getCentreY() };
        if (c.judged && c.colour != Palette::idle)
            Skin::drawLed (g, led, r, c.colour, true);
        else
        {
            g.setColour (Skin::textDim.withAlpha (0.7f));
            g.drawEllipse (led.x - r, led.y - r, 2.0f * r, 2.0f * r, juce::jmax (1.0f, 1.1f * k));
        }
        row.removeFromLeft (2.0f * r + 10.0f * k);

        g.setFont (Skin::grotesk (12.5f * k));
        g.setColour (juce::Colour (214, 204, 236));
        g.drawText (c.label, row.removeFromLeft (labelW - 2.0f * r - 10.0f * k), juce::Justification::centredLeft);

        auto vbox = row.removeFromLeft (valueW);
        g.setFont (Skin::monoBold (12.0f * k));
        g.setColour (Skin::orange);
        g.drawFittedText (c.value, vbox.toNearestInt(), juce::Justification::centredLeft, 1, 0.75f);
        if (c.now)
        {
            g.setFont (Skin::mono (9.0f * k));
            g.setColour (Skin::textDim);
            const float w = juce::GlyphArrangement::getStringWidth (Skin::monoBold (12.0f * k), c.value);
            g.drawText ("now", juce::Rectangle<float> (vbox.getX() + w + 4.0f * k, vbox.getY(), 30.0f * k, vbox.getHeight()),
                        juce::Justification::centredLeft);
        }

        g.setFont (Skin::mono (11.0f * k));
        g.setColour (c.judged && c.colour != Palette::idle ? (c.colour == Palette::ok ? juce::Colour (226, 218, 240) : c.colour)
                                                           : juce::Colour (170, 160, 190));
        g.drawFittedText (c.verdict, row.toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
    }

    // Debajo: el porque de la linea senalada, o la nota general
    auto info = checkInfo;
    g.setColour (juce::Colour (0xff3C365A));
    g.fillRect (info.getX(), info.getY() - 4.0f * k, info.getWidth(), juce::jmax (1.0f, 0.6f * k));
    info.removeFromTop (4.0f * k);
    if (hoverRow >= 0 && hoverRow < (int) rows.size())
    {
        const auto& c = rows[(size_t) hoverRow];
        g.setFont (Skin::grotesk (12.5f * k));
        g.setColour (Skin::orange);
        g.drawText (c.label.toUpperCase(), info.removeFromTop (18.0f * k), juce::Justification::centredLeft);
        auto foot = info.removeFromBottom (16.0f * k);
        g.setFont (Skin::mono (11.0f * k));
        g.setColour (juce::Colour (214, 204, 236));
        g.drawFittedText (c.why, info.toNearestInt(), juce::Justification::topLeft, 6, 0.9f);
        g.setColour (Skin::lav);
        g.setFont (Skin::mono (10.5f * k));
        g.drawText (c.tab == 1 ? "Click to open the Phase tab" : (c.now ? "" : "Since the last Reset"),
                    foot, juce::Justification::centredLeft);
    }
    else
    {
        g.setFont (Skin::mono (11.0f * k));
        g.setColour (juce::Colour (190, 180, 210));
        g.drawFittedText ("Point at a line to see what it measures and where to look.\n\n"
                          "The lights are the same ones each meter already shows: a typical zone, "
                          "not a rule. Your ears decide.",
                          info.toNearestInt(), juce::Justification::topLeft, 6, 0.9f);
    }
}
