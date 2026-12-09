#include "PhaseView.h"
#include "../PluginProcessor.h"
#include "../Palette.h"
#include "BlacklightLookAndFeel.h"
#include "Skin.h"

namespace
{
    const juce::Identifier gonioScaleId { "gonioScale" };   // 0 = Auto, 1 = Level
    constexpr float levelRangeDb = 48.0f;                   // escala Level: centro = -48 dB, borde = 0 dBFS
    constexpr float balanceRangeDb = 6.0f;                  // el medidor de balance va de -6 a +6 dB
}

PhaseView::PhaseView (BarSpectrumAnalyzerAudioProcessor& p)
    : apvts (p.apvts),
      phase (p.getPhaseAnalyzer()),
      stereo (p.getStereoAnalyzer()),
      bufL ((size_t) scopePoints, 0.0f),
      bufR ((size_t) scopePoints, 0.0f)
{
    setOpaque (true);
    ThemeStyle::segment (resetButton);
    resetButton.onClick = [this] { phase.requestReset(); };
    addAndMakeVisible (resetButton);

    // Escala del goniometro: AUTO (la figura llena el circulo) o LEVEL
    // (la distancia al centro muestra el nivel real; el borde es 0 dBFS)
    const char* const names[] = { "AUTO", "LEVEL" };
    for (int i = 0; i < 2; ++i)
    {
        auto& b = scaleButtons[(size_t) i];
        b.setButtonText (names[i]);
        ThemeStyle::segment (b);
        b.setConnectedEdges (i == 0 ? juce::Button::ConnectedOnRight : juce::Button::ConnectedOnLeft);
        b.onClick = [this, i] { setScaleMode (i); };
        addAndMakeVisible (b);
    }

    setScaleMode (getScaleMode());
}

PhaseView::~PhaseView() = default;

int PhaseView::getScaleMode() const
{
    return juce::jlimit (0, 1, (int) apvts.state.getProperty (gonioScaleId, 0));
}

void PhaseView::setScaleMode (int mode)
{
    apvts.state.setProperty (gonioScaleId, mode, nullptr);
    for (int i = 0; i < 2; ++i)
        scaleButtons[(size_t) i].setToggleState (i == mode, juce::dontSendNotification);
    repaint();
}

void PhaseView::resized()
{
    // Medidas de la vista previa aprobada (render a 3x, ventana de 845 x 555)
    k = Skin::scaleOf (*this);
    decorDirty = true;
    const float W = (float) getWidth(), H = (float) getHeight();

    // Izquierda: goniometro dentro de la visera cromada
    const float top = 12.0f * k, bottom = H - 23.0f * k;
    const float side = juce::jmin (bottom - top, W * 0.52f);
    bezel     = { 32.0f * k, top, side * 0.95f, bottom - top };
    glassArea = bezel.reduced (Skin::bezelRing (k));
    const float scopeSide = juce::jmin (glassArea.getWidth(), glassArea.getHeight()) - 56.0f * k;
    scopeArea = juce::Rectangle<float> (scopeSide, scopeSide).withCentre (glassArea.getCentre().translated (0.0f, 2.0f * k));

    // AUTO / LEVEL dentro del vidrio, abajo a la izquierda
    const float bBody = 19.3f * k, bH = bBody * 84.0f / 72.0f, bW = 43.3f * k;
    const float bx = glassArea.getX() + 14.0f * k, by = glassArea.getBottom() - 12.0f * k - bBody;
    scaleTray = { bx - 3.0f * k, by - 3.0f * k, 2.0f * bW + 2.3f * k + 6.0f * k, bBody + 6.0f * k };
    for (int i = 0; i < 2; ++i)
        scaleButtons[(size_t) i].setBounds (juce::Rectangle<float> (bx + (float) i * (bW + 2.3f * k) - (bH - bBody) * 0.5f,
                                                                    by - (bH - bBody) * 0.5f, bW + (bH - bBody), bH).toNearestInt());

    // Derecha: correlacion, min/max, graves en mono, balance
    const float X = bezel.getRight() + 28.0f * k, RW = juce::jmax (120.0f, W - 25.0f * k - X);
    auto row = [&] (float y, float h) { return juce::Rectangle<float> (X, y * k, RW, h * k); };

    titleArea  = row (16.7f, 12.0f);
    valueArea  = { X, 33.0f * k, 133.0f * k, 42.7f * k };
    statusArea = { X + 150.0f * k, 33.0f * k, RW - 150.0f * k, 42.7f * k };
    meterArea  = row (90.0f, 14.7f);
    ticksArea  = row (106.0f, 12.0f);

    minLabel   = { X, 124.0f * k, 22.0f * k, 23.3f * k };
    minDisplay = { X + 23.3f * k, 124.0f * k, 70.0f * k, 23.3f * k };
    maxLabel   = { X + 103.0f * k, 124.0f * k, 28.0f * k, 23.3f * k };
    maxDisplay = { X + 133.3f * k, 124.0f * k, 70.0f * k, 23.3f * k };
    holdArea   = {};
    {
        const float rx = X + 213.0f * k, rw = juce::jmax (60.0f * k, X + RW - rx), body = 23.3f * k, hh = body * 84.0f / 72.0f;
        resetButton.setBounds (juce::Rectangle<float> (rx - (hh - body), 124.0f * k - (hh - body) * 0.5f, rw + (hh - body), hh).toNearestInt());
    }

    lowTitleArea  = row (173.3f, 12.0f);
    lowStatusArea = row (186.0f, 21.3f).withWidth (RW - 80.0f * k);
    lowDisplay    = { X + RW - 70.0f * k, 184.0f * k, 70.0f * k, 23.3f * k };

    balTitleArea = row (226.7f, 12.0f);
    balMeterArea = row (243.3f, 14.7f);
    balTicksArea = row (259.0f, 12.0f);

    hintArea = row (286.7f, 40.0f);
    if (hintArea.getBottom() > H - 10.0f * k)
        hintArea = {};
}

void PhaseView::paintDecor (juce::Graphics& g)
{
    if (auto* parent = getParentComponent())
        Skin::drawChassis (g, parent->getWidth(), parent->getHeight(), getPosition());

    Skin::drawBezel (g, bezel, k);
    Skin::drawTray (g, scaleTray, k * 0.8f);

    Skin::drawEngraved (g, "STEREO PHASE CORRELATION", titleArea, Skin::grotesk (11.5f * k), Skin::text, juce::Justification::centredLeft);
    Skin::drawDisplayBox (g, valueArea);
    Skin::drawEngraved (g, "MIN", minLabel, Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredLeft);
    Skin::drawEngraved (g, "MAX", maxLabel, Skin::grotesk (10.5f * k), Skin::textDim, juce::Justification::centredLeft);
    Skin::drawDisplayBox (g, minDisplay);
    Skin::drawDisplayBox (g, maxDisplay);
    Skin::drawEngraved (g, "LOW END  < 120 Hz", lowTitleArea, Skin::grotesk (11.5f * k), Skin::text, juce::Justification::centredLeft);
    Skin::drawDisplayBox (g, lowDisplay);
    Skin::drawEngraved (g, "L/R BALANCE", balTitleArea, Skin::grotesk (11.5f * k), Skin::text, juce::Justification::centredLeft);

    if (! hintArea.isEmpty())
    {
        g.setColour (Skin::textDim);
        g.setFont (Skin::mono (10.5f * k));
        g.drawFittedText ("Green: mono-safe.  Yellow: very wide, check in mono.\n"
                          "Red: parts of the mix cancel out when summed to mono.\n"
                          "Low end should stay mono. Min / max keep the extremes.",
                          hintArea.toNearestInt(), juce::Justification::topLeft, 4, 0.9f);
    }
}

float PhaseView::meterX (float correlation) const
{
    const float in = juce::jmax (1.5f, meterArea.getHeight() * 0.14f);   // borde de la ranura
    return juce::jmap (juce::jlimit (-1.0f, 1.0f, correlation), -1.0f, 1.0f,
                       meterArea.getX() + in, meterArea.getRight() - in);
}

juce::Colour PhaseView::colourFor (PhaseAnalyzer::Status s)
{
    switch (s)
    {
        case PhaseAnalyzer::Status::ok:       return Palette::ok;
        case PhaseAnalyzer::Status::warn:     return Palette::warn;
        case PhaseAnalyzer::Status::danger:   return Palette::danger;
        case PhaseAnalyzer::Status::noSignal: break;
    }
    return Palette::idle;
}

juce::Colour PhaseView::colourFor (StereoAnalyzer::Status s)
{
    switch (s)
    {
        case StereoAnalyzer::Status::ok:       return Palette::ok;
        case StereoAnalyzer::Status::warn:     return Palette::warn;
        case StereoAnalyzer::Status::danger:   return Palette::danger;
        case StereoAnalyzer::Status::noSignal: break;
    }
    return Palette::idle;
}

juce::String PhaseView::textFor (PhaseAnalyzer::Status s)
{
    switch (s)
    {
        case PhaseAnalyzer::Status::ok:       return "Mono-safe";
        case PhaseAnalyzer::Status::warn:     return "Wide - check in mono";
        case PhaseAnalyzer::Status::danger:   return "Phase cancellation risk";
        case PhaseAnalyzer::Status::noSignal: break;
    }
    return "No signal";
}

juce::String PhaseView::formatCorrelation (float c)
{
    return (c >= 0.0f ? "+" : "") + juce::String (c, 2);
}

void PhaseView::paint (juce::Graphics& g)
{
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

    const bool  signal = phase.isSignalPresent();
    const float corr   = phase.getCorrelation();
    const auto  status = PhaseAnalyzer::statusFor (corr, signal);

    drawGoniometer (g);

    const float glow = juce::jmax (0.8f, valueArea.getHeight() * 0.035f);
    Skin::drawGlowText (g, signal ? formatCorrelation (corr) : juce::String ("--"),
                        valueArea.reduced (valueArea.getHeight() * 0.28f, 0.0f),
                        Skin::monoBold (valueArea.getHeight() * 0.78f), Skin::orange, juce::Justification::centredRight, glow);

    drawCorrelationMeter (g, corr, signal);
    drawLed (g, statusArea, colourFor (status), textFor (status), status != PhaseAnalyzer::Status::noSignal, 14.0f * k);
    drawHold (g);
    drawLowEnd (g);
    drawBalance (g);
}

void PhaseView::drawGoniometer (juce::Graphics& g)
{
    const auto  centre = scopeArea.getCentre();
    const float radius = scopeArea.getWidth() * 0.5f - 4.0f;
    const bool  levelMode = getScaleMode() == 1;

    // Guias sobre el vidrio: circulo, eje M (vertical), eje S (horizontal), diagonales L/R
    const auto guide = Skin::lav.withMultipliedBrightness (0.8f);

    // En modo LEVEL, anillos cada 12 dB (borde = 0 dBFS)
    if (levelMode)
    {
        g.setFont (juce::FontOptions (10.0f));
        for (int db = -12; db > -(int) levelRangeDb; db -= 12)
        {
            const float rr = radius * (1.0f + (float) db / levelRangeDb);
            g.setColour (Palette::grid.withAlpha (0.45f));
            g.drawEllipse (centre.x - rr, centre.y - rr, rr * 2.0f, rr * 2.0f, 1.0f);
            g.setColour (Palette::textDim.withAlpha (0.8f));
            g.drawText (juce::String (db), juce::Rectangle<float> (centre.x + 3.0f, centre.y - rr, 28.0f, 12.0f),
                        juce::Justification::centredLeft);
        }
    }

    const float lw = juce::jmax (1.0f, k);
    g.setColour (guide.withAlpha (0.6f));
    g.drawEllipse (scopeArea.reduced (4.0f), lw);
    g.setColour (guide.withAlpha (0.42f));
    g.drawLine (centre.x, centre.y - radius, centre.x, centre.y + radius, lw * 0.8f);
    g.drawLine (centre.x - radius, centre.y, centre.x + radius, centre.y, lw * 0.8f);
    g.setColour (guide.withAlpha (0.18f));
    g.drawEllipse (juce::Rectangle<float> (radius, radius).withCentre (centre), lw * 0.8f);

    const float d = radius * 0.7071f;
    g.setColour (guide.withAlpha (0.27f));
    g.drawLine (centre.x - d, centre.y - d, centre.x + d, centre.y + d, lw * 0.8f);
    g.drawLine (centre.x + d, centre.y - d, centre.x - d, centre.y + d, lw * 0.8f);

    g.setColour (guide.withAlpha (0.85f));
    g.setFont (Skin::monoBold (14.0f * k));
    const float lb = 16.0f * k, off = 15.0f * k;
    g.drawText ("M", juce::Rectangle<float> (lb, lb).withCentre ({ centre.x, centre.y - radius - off }), juce::Justification::centred);
    g.drawText ("L", juce::Rectangle<float> (lb, lb).withCentre ({ centre.x - (radius + off) * 0.7071f, centre.y - (radius + off) * 0.7071f }), juce::Justification::centred);
    g.drawText ("R", juce::Rectangle<float> (lb, lb).withCentre ({ centre.x + (radius + off) * 0.7071f, centre.y - (radius + off) * 0.7071f }), juce::Justification::centred);

    // Persistencia ("fosforo"): los puntos se dibujan en una imagen que se
    // desvanece en ~0.5 s, asi la figura no parpadea en los huecos entre notas.
    const int imgW = juce::roundToInt (scopeArea.getWidth()), imgH = juce::roundToInt (scopeArea.getHeight());
    if (! trail.isValid() || trail.getWidth() != imgW || trail.getHeight() != imgH || trailMode != (int) levelMode)
    {
        trail = juce::Image (juce::Image::ARGB, juce::jmax (1, imgW), juce::jmax (1, imgH), true);
        trailMode = (int) levelMode;
    }

    const double now = juce::Time::getMillisecondCounterHiRes();
    const float  dt  = lastTrailMs > 0.0 ? (float) juce::jmin (0.25, (now - lastTrailMs) / 1000.0) : 0.0f;
    lastTrailMs = now;
    trail.multiplyAllAlphas (std::pow (0.05f, dt / 0.5f));    // queda 5 % despues de 0.5 s

    if (! phase.isSignalPresent())
    {
        trail.clear (trail.getBounds());
        g.setColour (Palette::idle);
        g.setFont (Skin::grotesk (14.0f * k));
        g.drawText ("No signal", scopeArea, juce::Justification::centred);
        return;
    }

    phase.copyScope (bufL.data(), bufR.data(), scopePoints);

    float peak = 0.0f;
    for (int i = 0; i < scopePoints; ++i)
    {
        const float l = bufL[(size_t) i], r = bufR[(size_t) i];
        peak = juce::jmax (peak, std::abs (l), std::abs (r));
    }

    // En un hueco entre notas no hay nada nuevo que dibujar: la imagen solo se
    // desvanece y la ganancia automatica se queda quieta (no se dispara).
    if (peak > 1.0e-3f)
    {
        juce::Graphics tg (trail);
        tg.setColour (Palette::barOver.withAlpha (0.6f));
        const float cx = (float) imgW * 0.5f, cy = (float) imgH * 0.5f;

        if (levelMode)
        {
            // Distancia al centro en escala logaritmica: borde = 0 dBFS, centro = -48 dB
            for (int i = 0; i < scopePoints; ++i)
            {
                const float l = bufL[(size_t) i], r = bufR[(size_t) i];
                const float sx = (r - l) * 0.5f, my = (l + r) * 0.5f;
                const float len = std::sqrt (sx * sx + my * my);
                if (len < 1.0e-6f)
                    continue;

                const float db = juce::Decibels::gainToDecibels (len, -levelRangeDb);
                const float rr = juce::jlimit (0.0f, 1.0f, 1.0f + db / levelRangeDb);
                tg.fillRect (cx + sx / len * rr * radius - 0.75f, cy - my / len * rr * radius - 0.75f, 1.5f, 1.5f);
            }
        }
        else
        {
            // Rotacion de 45 grados: mono (L = R) dibuja una linea vertical,
            // fase invertida (L = -R) una horizontal.
            float figure = 0.0f;
            for (int i = 0; i < scopePoints; ++i)
            {
                const float l = bufL[(size_t) i], r = bufR[(size_t) i];
                const float sx = (r - l) * 0.7071f, my = (l + r) * 0.7071f;
                figure = juce::jmax (figure, std::sqrt (sx * sx + my * my));
            }

            // Ganancia automatica: la figura llena el circulo sin importar el volumen
            const float target = juce::jlimit (0.5f, 200.0f, 0.9f / juce::jmax (figure, 1.0e-4f));
            displayGain += (target < displayGain ? 0.5f : 0.05f) * (target - displayGain);

            for (int i = 0; i < scopePoints; ++i)
            {
                const float l = bufL[(size_t) i], r = bufR[(size_t) i];
                float x = (r - l) * 0.7071f * displayGain;
                float y = (l + r) * 0.7071f * displayGain;

                const float len = std::sqrt (x * x + y * y);
                if (len > 1.0f) { x /= len; y /= len; }

                tg.fillRect (cx + x * radius - 0.75f, cy - y * radius - 0.75f, 1.5f, 1.5f);
            }
        }
    }

    g.drawImageAt (trail, juce::roundToInt (scopeArea.getX()), juce::roundToInt (scopeArea.getY()));
}

void PhaseView::drawCorrelationMeter (juce::Graphics& g, float correlation, bool signal)
{
    // Ranura: rojo (-1 a -0.3), amarillo (-0.3 a +0.3), verde (+0.3 a +1)
    auto t = [] (float c) { return (c + 1.0f) * 0.5f; };
    Skin::drawSlot (g, meterArea,
                    { { 0.0f, t (PhaseAnalyzer::dangerBelow), Palette::danger },
                      { t (PhaseAnalyzer::dangerBelow), t (PhaseAnalyzer::warnBelow), Palette::warn },
                      { t (PhaseAnalyzer::warnBelow), 1.0f, Palette::ok } },
                    signal ? t (juce::jlimit (-1.0f, 1.0f, correlation)) : -1.0f, { 0.5f });

    // Marcas de minimo y maximo retenidos
    if (phase.hasHold())
    {
        g.setColour (Skin::text.withAlpha (0.85f));
        const float s = 4.5f * k;
        for (float v : { phase.getMinHold(), phase.getMaxHold() })
        {
            const float x = meterX (v);
            juce::Path tri;
            tri.addTriangle (x - s, meterArea.getY() - s * 1.8f, x + s, meterArea.getY() - s * 1.8f, x, meterArea.getY() - s * 0.4f);
            g.fillPath (tri);
        }
    }

    g.setColour (Skin::textDim);
    g.setFont (Skin::mono (11.5f * k));
    const float x0 = meterArea.getX(), x1 = meterArea.getRight(), xz = meterArea.getCentreX();
    g.drawText ("-1", juce::Rectangle<float> (x0, ticksArea.getY(), 30.0f * k, ticksArea.getHeight()), juce::Justification::centredLeft);
    g.drawText ("0",  juce::Rectangle<float> (xz - 15.0f * k, ticksArea.getY(), 30.0f * k, ticksArea.getHeight()), juce::Justification::centred);
    g.drawText ("+1", juce::Rectangle<float> (x1 - 30.0f * k, ticksArea.getY(), 30.0f * k, ticksArea.getHeight()), juce::Justification::centredRight);
}

void PhaseView::drawLed (juce::Graphics& g, juce::Rectangle<float> row, juce::Colour colour,
                         const juce::String& text, bool lit, float textSize)
{
    const float r = textSize * 0.4f;
    Skin::drawLed (g, { row.getX() + r + 2.0f * k, row.getCentreY() }, r, colour, lit);
    g.setColour (lit ? colour : Skin::textDim);
    g.setFont (Skin::grotesk (textSize * 1.1f));
    g.drawFittedText (text, row.withTrimmedLeft (2.0f * r + 9.0f * k).toNearestInt(), juce::Justification::centredLeft, 1, 0.8f);
}

void PhaseView::drawHold (juce::Graphics& g)
{
    const bool has = phase.hasHold();
    const auto f = Skin::monoBold (minDisplay.getHeight() * 0.78f);
    const float glow = juce::jmax (0.8f, minDisplay.getHeight() * 0.035f);
    for (int i = 0; i < 2; ++i)
    {
        const auto& box = i == 0 ? minDisplay : maxDisplay;
        const float v = i == 0 ? phase.getMinHold() : phase.getMaxHold();
        Skin::drawGlowText (g, has ? formatCorrelation (v) : juce::String ("--"), box.reduced (box.getHeight() * 0.28f, 0.0f),
                            f, Skin::orange, juce::Justification::centredRight, glow);
    }
}

void PhaseView::drawLowEnd (juce::Graphics& g)
{
    const bool  present = stereo.hasLowSignal();
    const float corr    = stereo.getLowCorrelation();
    const auto  status  = StereoAnalyzer::lowStatusFor (corr, present);

    Skin::drawGlowText (g, present ? formatCorrelation (corr) : juce::String ("--"),
                        lowDisplay.reduced (lowDisplay.getHeight() * 0.28f, 0.0f),
                        Skin::monoBold (lowDisplay.getHeight() * 0.78f), Skin::orange, juce::Justification::centredRight,
                        juce::jmax (0.8f, lowDisplay.getHeight() * 0.035f));

    juce::String text = "No low end";
    if (status == StereoAnalyzer::Status::ok)     text = "Mono";
    if (status == StereoAnalyzer::Status::warn)   text = "Slightly wide";
    if (status == StereoAnalyzer::Status::danger) text = "Stereo bass - make it mono";

    drawLed (g, lowStatusArea, colourFor (status), text, present, 12.5f * k);
}

void PhaseView::drawBalance (juce::Graphics& g)
{
    const bool  present = stereo.hasBalanceSignal();
    const float db      = stereo.getBalanceDb();
    const auto  status  = StereoAnalyzer::balanceStatusFor (db, present);

    juce::String value = "--";
    if (present)
        value = std::abs (db) < 0.1f ? juce::String ("Centred")
                                     : (db > 0.0f ? "R +" : "L +") + juce::String (std::abs (db), 1) + " dB";

    g.setFont (Skin::grotesk (11.5f * k));
    g.setColour (present ? colourFor (status) : Skin::textDim);
    g.drawText (value, balTitleArea, juce::Justification::centredRight);

    // Ranura de -6 a +6 dB con zonas simetricas (verde al centro)
    auto t = [] (float v) { return (juce::jlimit (-balanceRangeDb, balanceRangeDb, v) + balanceRangeDb) / (2.0f * balanceRangeDb); };
    const float lean = StereoAnalyzer::balanceLeaningDb, cen = StereoAnalyzer::balanceCentredDb;
    Skin::drawSlot (g, balMeterArea,
                    { { 0.0f, t (-lean), Palette::danger }, { t (-lean), t (-cen), Palette::warn },
                      { t (-cen), t (cen), Palette::ok }, { t (cen), t (lean), Palette::warn }, { t (lean), 1.0f, Palette::danger } },
                    present ? t (db) : -1.0f, { 0.5f });

    g.setColour (Skin::textDim);
    g.setFont (Skin::mono (11.5f * k));
    g.drawText ("L", balTicksArea.withWidth (20.0f * k), juce::Justification::centredLeft);
    g.drawText ("0", juce::Rectangle<float> (balTicksArea.getCentreX() - 10.0f * k, balTicksArea.getY(), 20.0f * k, balTicksArea.getHeight()),
                juce::Justification::centred);
    g.drawText ("R", balTicksArea.withTrimmedLeft (balTicksArea.getWidth() - 20.0f * k), juce::Justification::centredRight);
}
