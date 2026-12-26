#include "Skin.h"
#include "BinaryData.h"
#include "../Palette.h"

namespace Skin
{
namespace
{
    juce::Image img (const void* data, int size) { return juce::ImageCache::getFromMemory (data, size); }

    // Medidas de las piezas (px de la imagen)
    constexpr float btnMargin = 6.0f, btnBodyH = 72.0f, btnCap = 30.0f;    // btn_*.png 182x84
    constexpr float tabMargin = 6.0f, tabBodyH = 76.0f, tabCap = 30.0f;    // tab_*.png 340x88
    constexpr float dispMx = 5.0f, dispMy = 4.0f, dispBodyH = 67.0f;       // display_blank.png 196x75
    constexpr float bezCorner = 96.0f, bezOuterR = 56.0f, bezInnerR = 36.0f, bezRing = 29.0f;
    constexpr float chassisCorner = 150.0f;                                // marco del chasis
}

namespace { juce::Image makeWear (int W, int H, float sz, float many, juce::int64 seed); }

Resources::Resources()
{
    chassis  = img (BinaryData::chassis_jpg, BinaryData::chassis_jpgSize);
    chassisClean = img (BinaryData::chassis_clean_jpg, BinaryData::chassis_clean_jpgSize);
    btnLit   = img (BinaryData::btn_lit_png, BinaryData::btn_lit_pngSize);
    btnUnlit = img (BinaryData::btn_unlit_png, BinaryData::btn_unlit_pngSize);
    tabLit   = img (BinaryData::tab_lit_png, BinaryData::tab_lit_pngSize);
    tabUnlit = img (BinaryData::tab_unlit_png, BinaryData::tab_unlit_pngSize);
    display  = img (BinaryData::display_blank_png, BinaryData::display_blank_pngSize);
    thumb    = img (BinaryData::slider_thumb_png, BinaryData::slider_thumb_pngSize);
    bezTL    = img (BinaryData::bezel_tl_png, BinaryData::bezel_tl_pngSize);
    bezTop   = img (BinaryData::bezel_top_png, BinaryData::bezel_top_pngSize);
    bezLeft  = img (BinaryData::bezel_left_png, BinaryData::bezel_left_pngSize);
    logo     = img (BinaryData::logo_png, BinaryData::logo_pngSize);
    logoClean = img (BinaryData::logo_clean_png, BinaryData::logo_clean_pngSize);   // sin desgaste, para "Clean metal"

    grotesk  = juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceGrotesk700_ttf, BinaryData::SpaceGrotesk700_ttfSize);
    mono     = juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceMonoRegular_ttf, BinaryData::SpaceMonoRegular_ttfSize);
    monoBold = juce::Typeface::createSystemTypefaceFor (BinaryData::SpaceMonoBold_ttf, BinaryData::SpaceMonoBold_ttfSize);
}

namespace
{
    // Graphite: el mismo metal sin el violeta (gris grafito, apenas frio).
    // Dim: el mismo color con menos brillo.
    juce::Image recolour (const juce::Image& src, bool gray, float gain)
    {
        juce::Image out = src.createCopy();
        out.duplicateIfShared();
        juce::Image::BitmapData bd (out, juce::Image::BitmapData::readWrite);
        for (int y = 0; y < bd.height; ++y)
            for (int x = 0; x < bd.width; ++x)
            {
                const auto c = bd.getPixelColour (x, y);
                float r = c.getFloatRed(), gr = c.getFloatGreen(), b = c.getFloatBlue();
                if (gray)
                {
                    const float l = 0.299f * r + 0.587f * gr + 0.114f * b;
                    r = l * 0.97f; gr = l * 1.0f; b = l * 1.07f;
                }
                bd.setPixelColour (x, y, juce::Colour::fromFloatRGBA (juce::jmin (1.0f, r * gain), juce::jmin (1.0f, gr * gain),
                                                                      juce::jmin (1.0f, b * gain), c.getFloatAlpha()));
            }
        return out;
    }
    int variantNow() { return juce::jlimit (0, 2, Palette::settings().theme) * 2 + (Palette::cleanMetal() ? 1 : 0); }
    bool grayNow()   { return Palette::settings().theme == Palette::graphiteTheme; }
}

const juce::Image& chassisImage()
{
    auto& R = res();
    const int v = variantNow();
    auto& im = R.chassisVar[v];
    if (! im.isValid())
    {
        const auto& base = (v % 2 == 1 && R.chassisClean.isValid()) ? R.chassisClean : R.chassis;
        const int theme = v / 2;
        im = theme == Palette::graphiteTheme ? recolour (base, true, 1.0f)
           : theme == Palette::dimTheme      ? recolour (base, false, 0.72f)
                                             : base;
    }
    return im;
}

float scaleOf (const juce::Component& c)
{
    const juce::Component* top = c.findParentComponentOfClass<juce::AudioProcessorEditor>();
    if (top == nullptr)
        top = &c;
    if (top->getWidth() <= 0 || top->getHeight() <= 0)
        return 1.0f;
    return juce::jlimit (0.6f, 2.4f, juce::jmin ((float) top->getWidth() / designW, (float) top->getHeight() / designH));
}

//==============================================================================
void drawNine (juce::Graphics& g, const juce::Image& im, juce::Rectangle<float> dst,
               float l, float t, float r, float b, float s)
{
    if (! im.isValid() || dst.isEmpty())
        return;

    const float iw = (float) im.getWidth(), ih = (float) im.getHeight();
    const float sx[] = { 0.0f, l, iw - r, iw };
    const float sy[] = { 0.0f, t, ih - b, ih };
    // Si el destino es mas chico que las orillas, se encogen las orillas
    const float fx = juce::jmin (1.0f, dst.getWidth()  / ((l + r) * s));
    const float fy = juce::jmin (1.0f, dst.getHeight() / ((t + b) * s));
    const float dx[] = { dst.getX(), dst.getX() + l * s * fx, dst.getRight() - r * s * fx, dst.getRight() };
    const float dy[] = { dst.getY(), dst.getY() + t * s * fy, dst.getBottom() - b * s * fy, dst.getBottom() };

    for (int j = 0; j < 3; ++j)
        for (int i = 0; i < 3; ++i)
        {
            const float w = dx[i + 1] - dx[i], h = dy[j + 1] - dy[j];
            const float swi = sx[i + 1] - sx[i], shj = sy[j + 1] - sy[j];
            if (w <= 0.0f || h <= 0.0f || swi <= 0.0f || shj <= 0.0f)
                continue;
            g.drawImageTransformed (im.getClippedImage ({ (int) sx[i], (int) sy[j], (int) swi, (int) shj }),
                                    juce::AffineTransform::scale (w / swi, h / shj).translated (dx[i], dy[j]));
        }
}

//==============================================================================
void drawChassis (juce::Graphics& g, int windowW, int windowH, juce::Point<int> origin)
{
    auto& R = res();
    const float phys = physicalScale (g);
    const float k = juce::jlimit (0.6f, 2.4f, juce::jmin ((float) windowW / designW, (float) windowH / designH));

    if (R.cacheW != windowW || R.cacheH != windowH || R.cacheScale != phys || R.cacheVariant != variantNow() || ! R.chassisCache.isValid())
    {
        const int pw = juce::roundToInt ((float) windowW * phys), ph = juce::roundToInt ((float) windowH * phys);
        R.chassisCache = juce::Image (juce::Image::RGB, juce::jmax (1, pw), juce::jmax (1, ph), false);
        juce::Graphics cg (R.chassisCache);
        cg.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
        cg.addTransform (juce::AffineTransform::scale (phys));
        R.cacheVariant = variantNow();
        drawNine (cg, chassisImage(), { 0.0f, 0.0f, (float) windowW, (float) windowH },
                  chassisCorner, chassisCorner, chassisCorner, chassisCorner, k / srcPerPx);
        // Piel gastada: el desgaste tambien en la placa de adentro, no solo en el contorno
        // (una sola textura grande estirada a la ventana: sin repetirse como copia y pega)
        if (! Palette::cleanMetal())
        {
            if (! R.wearPlate.isValid()) R.wearPlate = makeWear (1536, 1008, 1.45f, 2.8f, 9071);
            cg.setOpacity (0.85f);
            cg.drawImage (R.wearPlate, { 0.0f, 0.0f, (float) windowW, (float) windowH }, juce::RectanglePlacement::stretchToFit);
            cg.setOpacity (1.0f);
        }
        R.cacheW = windowW; R.cacheH = windowH; R.cacheScale = phys;
    }

    g.drawImageTransformed (R.chassisCache, juce::AffineTransform::scale (1.0f / phys)
                                               .translated ((float) -origin.x, (float) -origin.y));
}

//==============================================================================
void drawAcrylic (juce::Graphics& g, juce::Rectangle<float> body, bool lit, bool tab, bool hover, bool down)
{
    auto& R = res();
    if (grayNow() && ! R.btnUnlitGray.isValid())
    {
        R.btnUnlitGray = recolour (R.btnUnlit, true, 1.0f);
        R.tabUnlitGray = recolour (R.tabUnlit, true, 1.0f);
    }
    // En Graphite los apagados van grises; los encendidos conservan el lila (es el acento)
    const auto& unlitBtn = grayNow() ? R.btnUnlitGray : R.btnUnlit;
    const auto& unlitTab = grayNow() ? R.tabUnlitGray : R.tabUnlit;
    const auto& im = tab ? (lit ? R.tabLit : unlitTab) : (lit ? R.btnLit : unlitBtn);
    const float bodyH = tab ? tabBodyH : btnBodyH, margin = tab ? tabMargin : btnMargin, cap = tab ? tabCap : btnCap;
    const float s = body.getHeight() / bodyH;

    if (down)
        body = body.translated (0.0f, 1.0f);
    auto dst = body.expanded (margin * s);
    drawNine (g, im, dst, cap, 0.0f, cap, 0.0f, s);
    // drawNine sin orillas verticales: centro estirado a lo alto completo
    if (hover && ! lit)
    {
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRoundedRectangle (body.reduced (2.0f * s), 10.0f * s);
    }
    if (down)
    {
        g.setColour (juce::Colours::black.withAlpha (0.12f));
        g.fillRoundedRectangle (body.reduced (2.0f * s), 10.0f * s);
    }
}

namespace
{
    // Textura de desgaste: rayones finos casi horizontales (como el chasis), algunos golpes
    // cortos en otros angulos, polvo y raspones. Semilla fija: siempre sale igual. Se repite sin costura.
    // W x H: tamano de la textura. sz: grosor y largo de las rayas. many: cuantas (por area).
    juce::Image makeWear (int W, int H, float sz, float many, juce::int64 seed)
    {
        juce::Image t (juce::Image::ARGB, W, H, true);
        juce::Graphics g (t);
        juce::Random r (seed);
        auto line = [&] (float x, float y, float len, float ang, float a, float w)
        {
            g.setColour (juce::Colours::white.withAlpha (a));
            const float dx = len * sz * std::cos (ang), dy = len * sz * std::sin (ang);
            for (int ox = -1; ox <= 1; ++ox)
                for (int oy = -1; oy <= 1; ++oy)
                    g.drawLine (x + ox * W, y + oy * H, x + dx + ox * W, y + dy + oy * H, w * sz);
        };
        auto dot = [&] (float x, float y, float rad, float a)
        {
            g.setColour (juce::Colours::white.withAlpha (a));
            rad *= sz;
            for (int ox = -1; ox <= 1; ++ox)
                for (int oy = -1; oy <= 1; ++oy)
                    g.fillEllipse (x - rad + ox * W, y - rad + oy * H, rad * 2.0f, rad * 2.0f);
        };
        auto n = [&] (int base) { return juce::roundToInt ((float) base * many); };
        // Desgaste de uso, no decoracion (Ivan, 26 dic: "son muchos y parece a proposito"):
        // casi todo son rayitas finas y tenues en la direccion del cepillado (horizontal),
        // polvo muy leve y unos pocos roces cortos, mas hacia las orillas que al centro.
        auto edgeY = [&] { const float u = r.nextFloat(); return (r.nextFloat() < 0.5f ? u * u : 1.0f - u * u) * (float) H; };
        for (int i = 0; i < n (70); ++i)    // rayitas de cepillado, largas y muy tenues
            line (r.nextFloat() * W, r.nextFloat() * H, 30.0f + r.nextFloat() * 160.0f, (r.nextFloat() - 0.5f) * 0.05f,
                  0.03f + r.nextFloat() * 0.06f, 0.5f + r.nextFloat() * 0.3f);
        for (int i = 0; i < n (12); ++i)    // roces cortos, casi horizontales, cerca de las orillas
            line (r.nextFloat() * W, edgeY(), 5.0f + r.nextFloat() * 14.0f, (r.nextFloat() - 0.5f) * 0.4f,
                  0.08f + r.nextFloat() * 0.10f, 0.6f);
        for (int i = 0; i < n (90); ++i)    // polvo leve
            dot (r.nextFloat() * W, r.nextFloat() * H, 0.3f + r.nextFloat() * 0.5f, 0.05f + r.nextFloat() * 0.12f);
        return t;
    }
}

void drawWear (juce::Graphics& g, const juce::Path& area, juce::Rectangle<float> bounds, float k, float strength)
{
    if (Palette::cleanMetal() || strength <= 0.0f) return;
    auto& R = res();
    if (! R.wear.isValid()) R.wear = makeWear (512, 512, 1.0f, 1.0f, 1742);
    // Escala con la ventana; cada pieza toma otra parte de la textura (segun su posicion)
    const float s = juce::jmax (0.5f, 0.8f * k);
    juce::FillType ft (R.wear, juce::AffineTransform::scale (s).translated (bounds.getX() * 0.37f + bounds.getY() * 1.7f,
                                                                           bounds.getY() * 0.61f + bounds.getX() * 0.23f));
    ft.setOpacity (juce::jlimit (0.0f, 1.0f, strength));
    juce::Graphics::ScopedSaveState ss (g);
    g.setFillType (ft);
    g.fillPath (area);
}

//==============================================================================
void drawTray (juce::Graphics& g, juce::Rectangle<float> r, float k)
{
    const float rad = 24.0f / srcPerPx * k;
    g.setColour (juce::Colour (0xff100C18));
    g.fillRoundedRectangle (r, rad);
    g.setColour (juce::Colour (0xff08060C));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, juce::jmax (1.0f, k));

    // Sombra interior arriba y brillo del bisel abajo
    juce::Graphics::ScopedSaveState ss (g);
    juce::Path clip; clip.addRoundedRectangle (r, rad);
    g.reduceClipRegion (clip);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.55f), 0.0f, r.getY(),
                                             juce::Colours::transparentBlack, 0.0f, r.getY() + 5.0f * k, false));
    g.fillRect (r.withHeight (6.0f * k));
    g.setColour (juce::Colour (0x8C463E56));
    g.fillRect (r.withTop (r.getBottom() - juce::jmax (1.0f, 0.7f * k)).reduced (rad * 0.8f, 0.0f));

    // Piel gastada: rayones suaves en la bandeja y mas marcados en el borde (los botones van encima)
    drawWear (g, clip, r, k, 0.7f);
    juce::Path rim; rim.addRoundedRectangle (r, rad);
    rim.setUsingNonZeroWinding (false);
    rim.addRoundedRectangle (r.reduced (2.5f * k), juce::jmax (0.0f, rad - 2.5f * k));
    drawWear (g, rim, r.translated (37.0f, 11.0f), k, 1.0f);
}

//==============================================================================
juce::Rectangle<float> drawBezel (juce::Graphics& g, juce::Rectangle<float> r, float k)
{
    auto& R = res();
    const float s  = k / srcPerPx;
    const float c  = juce::jmin (bezCorner * s, r.getWidth() * 0.5f, r.getHeight() * 0.5f);
    const float cs = c / bezCorner;            // escala real de la esquina
    const float outerR = bezOuterR * cs, innerR = bezInnerR * s, ring = bezRing * s;

    // Sombra bajo la visera
    {
        juce::Path p; p.addRoundedRectangle (r.translated (0.0f, 3.0f * k), outerR);
        juce::DropShadow (juce::Colours::black.withAlpha (0.55f), juce::roundToInt (6.0f * k), {}).drawForPath (g, p);
    }

    juce::Graphics::ScopedSaveState ss (g);
    juce::Path outer; outer.addRoundedRectangle (r, outerR);
    g.reduceClipRegion (outer);

    const float x0 = r.getX(), y0 = r.getY(), x1 = r.getRight(), y1 = r.getBottom();
    const float midW = juce::jmax (1.0f, r.getWidth() - 2.0f * c), midH = juce::jmax (1.0f, r.getHeight() - 2.0f * c);
    const float tw = (float) R.bezTop.getWidth(), th = (float) R.bezTop.getHeight();
    const float lw = (float) R.bezLeft.getWidth(), lh = (float) R.bezLeft.getHeight();

    using AT = juce::AffineTransform;
    // Bordes: arriba / abajo (espejo) / izquierda / derecha (espejo)
    g.drawImageTransformed (R.bezTop,  AT::scale (midW / tw, c / th).translated (x0 + c, y0));
    g.drawImageTransformed (R.bezTop,  AT::scale (midW / tw, -c / th).translated (x0 + c, y1));
    g.drawImageTransformed (R.bezLeft, AT::scale (c / lw, midH / lh).translated (x0, y0 + c));
    g.drawImageTransformed (R.bezLeft, AT::scale (-c / lw, midH / lh).translated (x1, y0 + c));
    // Esquinas (la superior izquierda del render, espejeada)
    g.drawImageTransformed (R.bezTL, AT::scale (cs, cs).translated (x0, y0));
    g.drawImageTransformed (R.bezTL, AT::scale (-cs, cs).translated (x1, y0));
    g.drawImageTransformed (R.bezTL, AT::scale (cs, -cs).translated (x0, y1));
    g.drawImageTransformed (R.bezTL, AT::scale (-cs, -cs).translated (x1, y1));

    // La luz viene de arriba: abajo y a la derecha el cromo es un poco mas oscuro
    g.setColour (juce::Colours::black.withAlpha (0.18f));
    g.fillRect (r.withTop (y1 - c));
    g.setColour (juce::Colours::black.withAlpha (0.08f));
    g.fillRect (r.withLeft (x1 - c).withTrimmedBottom (c));

    // Piel gastada: solo en el cromo (el vidrio se pinta encima y queda limpio para leer)
    drawWear (g, outer, r, k, 0.8f);

    // Vidrio
    auto gl = r.reduced (ring);
    juce::Path glassPath; glassPath.addRoundedRectangle (gl, innerR);
    const bool gray = grayNow();       // Graphite: vidrio grafito (sin azul)
    g.setGradientFill (juce::ColourGradient (gray ? juce::Colour (0xff17181C) : juce::Colour (0xff12122C), 0.0f, gl.getY(),
                                             gray ? juce::Colour (0xff0A0B0D) : glass, 0.0f, gl.getY() + gl.getHeight() * 0.55f, false));
    g.fillPath (glassPath);
    g.reduceClipRegion (glassPath);
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.75f), 0.0f, gl.getY(),
                                             juce::Colours::transparentBlack, 0.0f, gl.getY() + 7.0f * k, false));
    g.fillRect (gl.withHeight (8.0f * k));
    g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.45f), gl.getX(), 0.0f,
                                             juce::Colours::transparentBlack, gl.getX() + 5.0f * k, 0.0f, false));
    g.fillRect (gl.withWidth (6.0f * k));
    return gl;
}

//==============================================================================
void drawDisplayBox (juce::Graphics& g, juce::Rectangle<float> r)
{
    const float s = r.getHeight() / dispBodyH;
    drawNine (g, res().display, r.expanded (dispMx * s, dispMy * s), 22.0f, 6.0f, 22.0f, 6.0f, s);
}

void drawGlowText (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, const juce::Font& f,
                   juce::Colour c, juce::Justification j, float glow)
{
    g.setFont (f);
    if (glow > 0.0f)
    {
        // Halo barato: copias tenues alrededor (se dibuja 30 veces por segundo)
        g.setColour (c.withAlpha (0.10f));
        for (int i = 0; i < 8; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * (float) i / 8.0f;
            g.drawText (t, r.translated (glow * std::cos (a), glow * std::sin (a)), j, false);
        }
        g.setColour (c.withAlpha (0.08f));
        for (int i = 0; i < 8; ++i)
        {
            const float a = juce::MathConstants<float>::twoPi * ((float) i + 0.5f) / 8.0f;
            g.drawText (t, r.translated (2.0f * glow * std::cos (a), 2.0f * glow * std::sin (a)), j, false);
        }
    }
    g.setColour (c);
    g.drawText (t, r, j, false);
}

void drawDisplay (juce::Graphics& g, juce::Rectangle<float> r, const juce::String& t, const juce::Font& f,
                  juce::Colour c, juce::Justification j)
{
    drawDisplayBox (g, r);
    const float padX = r.getHeight() * 0.28f;
    drawGlowText (g, t, r.reduced (padX, 0.0f), f, c, j, juce::jmax (0.8f, r.getHeight() * 0.035f));
}

//==============================================================================
void drawSlot (juce::Graphics& g, juce::Rectangle<float> r, const std::vector<Zone>& zones,
               float marker, const std::vector<float>& ticks)
{
    const float h = r.getHeight(), rad = h * 0.5f, in = juce::jmax (1.5f, h * 0.14f);
    g.setColour (juce::Colour (0xff06050E));
    g.fillRoundedRectangle (r, rad);
    g.setColour (juce::Colour (0xff020206));
    g.drawRoundedRectangle (r.reduced (0.5f), rad, juce::jmax (1.0f, h * 0.07f));

    const auto inner = r.reduced (in);
    {
        juce::Graphics::ScopedSaveState ss (g);
        juce::Path clip; clip.addRoundedRectangle (inner, inner.getHeight() * 0.5f);
        g.reduceClipRegion (clip);
        for (auto& z : zones)
        {
            g.setColour (z.colour.withAlpha (0.47f));
            g.fillRect (juce::Rectangle<float>::leftTopRightBottom (inner.getX() + z.from * inner.getWidth(), inner.getY(),
                                                                    inner.getX() + z.to * inner.getWidth(), inner.getBottom()));
        }
        g.setGradientFill (juce::ColourGradient (juce::Colours::black.withAlpha (0.6f), 0.0f, r.getY(),
                                                 juce::Colours::transparentBlack, 0.0f, r.getY() + h * 0.4f, false));
        g.fillRect (r);
    }

    g.setColour (juce::Colour::fromRGBA (150, 140, 170, 120));
    for (float t : ticks)
    {
        const float x = inner.getX() + t * inner.getWidth();
        g.drawLine (x, inner.getY(), x, inner.getBottom(), juce::jmax (1.0f, h * 0.05f));
    }

    if (marker >= 0.0f)
    {
        const float x = inner.getX() + juce::jlimit (0.0f, 1.0f, marker) * inner.getWidth();
        const float w = juce::jmax (2.0f, h * 0.2f), ext = h * 0.18f;
        auto bar = juce::Rectangle<float> (x - w * 0.5f, r.getY() - ext, w, h + 2.0f * ext);
        g.setColour (lav.withAlpha (0.25f));
        g.fillRoundedRectangle (bar.expanded (w * 1.2f, w * 0.6f), w);
        g.setColour (juce::Colour (0xffECE4FA));
        g.fillRoundedRectangle (bar, w * 0.4f);
    }
}

void drawLed (juce::Graphics& g, juce::Point<float> c, float r, juce::Colour col, bool on)
{
    if (on)
    {
        juce::ColourGradient halo (col.withAlpha (0.45f), c.x, c.y, col.withAlpha (0.0f), c.x + r * 2.6f, c.y, true);
        g.setGradientFill (halo);
        g.fillEllipse (juce::Rectangle<float> (r * 5.2f, r * 5.2f).withCentre (c));
    }
    g.setColour (juce::Colour (0xff14101A));
    g.fillEllipse (juce::Rectangle<float> (2.0f * r + 4.0f, 2.0f * r + 4.0f).withCentre (c));
    g.setColour (juce::Colour (0xff5A5464));
    g.drawEllipse (juce::Rectangle<float> (2.0f * r + 4.0f, 2.0f * r + 4.0f).withCentre (c), 1.0f);
    const auto body = on ? col : col.withMultipliedBrightness (0.25f);
    juce::ColourGradient bg (body.brighter (0.35f), c.x - r * 0.3f, c.y - r * 0.4f, body.darker (0.25f), c.x + r, c.y + r, true);
    g.setGradientFill (bg);
    g.fillEllipse (juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c));
    g.setColour (juce::Colours::white.withAlpha (on ? 0.45f : 0.12f));
    g.fillEllipse (c.x - r * 0.55f, c.y - r * 0.75f, r * 0.7f, r * 0.55f);
}

void drawEngraved (juce::Graphics& g, const juce::String& t, juce::Rectangle<float> r, const juce::Font& f,
                   juce::Colour c, juce::Justification j)
{
    g.setFont (f);
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawText (t, r.translated (0.0f, -juce::jmax (0.6f, f.getHeight() * 0.05f)), j, false);
    g.setColour (c);
    g.drawText (t, r, j, false);
}

namespace
{
    // Reduce una imagen a w x h en mitades sucesivas (cada mitad promedia 2x2 pixeles) y un
    // ultimo paso corto. Reducir 3x de un jalon salta pixeles y las letras delgadas del logo
    // ("SPECTRUM TOOLS") salen cortadas (apunte de Ivan, 11 dic).
    juce::Image downscaleSmooth (const juce::Image& src, int w, int h)
    {
        // Nunca menos de 1x1: con 0 el ciclo no terminaba (la imagen llegaba a 0x0 y 0/2 >= 0 siempre)
        w = juce::jmax (1, w); h = juce::jmax (1, h);
        juce::Image cur = src;
        while (cur.isValid() && cur.getWidth() / 2 >= w && cur.getHeight() / 2 >= h)
            cur = cur.rescaled (cur.getWidth() / 2, cur.getHeight() / 2, juce::Graphics::highResamplingQuality);
        if (cur.getWidth() != w || cur.getHeight() != h)
            cur = cur.rescaled (w, h, juce::Graphics::highResamplingQuality);
        return cur;
    }
}

void drawLogo (juce::Graphics& g, juce::Rectangle<float> r, juce::Colour c)
{
    // Con "Clean metal (no scratches)" el logo tambien va limpio (apunte de Ivan, 11 dic)
    auto& L = Palette::cleanMetal() ? res().logoClean : res().logo;
    if (! L.isValid() || r.isEmpty())
        return;

    // Mismo acomodo que RectanglePlacement::centred, alineado a pixeles fisicos de la pantalla
    const float scale = juce::jmax (0.01f, g.getInternalContext().getPhysicalPixelScaleFactor());
    auto dest = juce::RectanglePlacement (juce::RectanglePlacement::centred)
                    .appliedTo (L.getBounds().toFloat(), r);
    const int pw = juce::jmax (1, juce::roundToInt (dest.getWidth() * scale));
    const int ph = juce::jmax (1, juce::roundToInt (dest.getHeight() * scale));
    dest = { std::round (dest.getX() * scale) / scale, std::round (dest.getY() * scale) / scale,
             (float) pw / scale, (float) ph / scale };

    // Copias reducidas en cache (solo se pinta en el hilo de la interfaz). Guarda varias para
    // que dos ventanas de Lyman de distinto tamano no se pisen; se rehace si cambia el tamano,
    // la escala de pantalla o el logo (normal / limpio)
    auto& R = res();
    const juce::Image* hit = nullptr;
    for (auto& e : R.logoCache)
        if (e.from == &L && e.img.getWidth() == pw && e.img.getHeight() == ph)
            hit = &e.img;
    if (hit == nullptr)
    {
        auto& e = R.logoCache[R.logoNext];
        R.logoNext = (R.logoNext + 1) % 4;
        e.from = &L;
        e.img = (pw < L.getWidth()) ? downscaleSmooth (L, pw, ph) : L.rescaled (pw, ph, juce::Graphics::highResamplingQuality);
        hit = &e.img;
    }

    g.setColour (c);
    g.drawImage (*hit, dest, juce::RectanglePlacement::stretchToFit, true);
}
}
