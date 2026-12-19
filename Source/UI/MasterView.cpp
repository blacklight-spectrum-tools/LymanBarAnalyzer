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
    if (decorDirty || ! decor.isValid() || decorScale != phys || decorMaster != master)
    {
        decorMaster = master;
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
