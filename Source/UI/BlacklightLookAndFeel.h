#pragma once
#include <JuceHeader.h>
#include "../Palette.h"
#include "Skin.h"

/**
    Ayudas para que los controles sigan el tema de color en vivo.

    Los botones de segmento (pestanas, Tilt, View, Style...) y las etiquetas
    tenues se marcan una vez; al cambiar de tema, refreshTree() les vuelve a
    poner los colores del tema nuevo.
*/
namespace ThemeStyle
{
    inline void applySegment (juce::Component& b)
    {
        b.setColour (juce::TextButton::buttonColourId,   Palette::background);
        b.setColour (juce::TextButton::buttonOnColourId, Palette::panel);
        b.setColour (juce::TextButton::textColourOffId,  Palette::textDim);
        b.setColour (juce::TextButton::textColourOnId,   Palette::barOver);
    }

    inline void segment (juce::Button& b)
    {
        b.getProperties().set ("blkSegment", true);
        applySegment (b);
    }

    inline void dimLabel (juce::Label& l)
    {
        l.getProperties().set ("blkDim", true);
        l.setColour (juce::Label::textColourId, Palette::textDim);
    }

    inline void refreshTree (juce::Component& root)
    {
        for (auto* c : root.getChildren())
        {
            if (c->getProperties().contains ("blkSegment"))
                applySegment (*c);
            if (c->getProperties().contains ("blkDim"))
                c->setColour (juce::Label::textColourId, Palette::textDim);
            refreshTree (*c);
        }
    }
}

/**
    Colores de los controles estandar de JUCE con la paleta del plugin,
    mas el menu del engrane y las ayudas (tooltips) con el estilo de la marca:
    panel oscuro con borde fino, titulos en versalitas, punto lila en la
    opcion activa y una linea lila arriba, como la marca.
*/
class BlacklightLookAndFeel : public juce::LookAndFeel_V4
{
public:
    BlacklightLookAndFeel()
    {
        Palette::ensureLoaded();
        refreshColours();
    }

    // Se vuelve a llamar al cambiar de tema
    void refreshColours()
    {
        setColour (juce::ResizableWindow::backgroundColourId, Palette::background);

        setColour (juce::TextButton::buttonColourId,   Palette::panel);
        setColour (juce::TextButton::buttonOnColourId, Palette::grid);
        setColour (juce::TextButton::textColourOffId,  Palette::text);
        setColour (juce::TextButton::textColourOnId,   Palette::barOver);
        setColour (juce::ComboBox::outlineColourId,    Palette::grid);

        setColour (juce::Slider::thumbColourId,             Palette::barOver);
        setColour (juce::Slider::trackColourId,             Palette::barNormal);
        setColour (juce::Slider::backgroundColourId,        Palette::panel);
        setColour (juce::Slider::textBoxTextColourId,       Palette::text);
        setColour (juce::Slider::textBoxBackgroundColourId, Palette::panel);
        setColour (juce::Slider::textBoxOutlineColourId,    Palette::grid);
        setColour (juce::TextEditor::highlightColourId,     Palette::grid);
        setColour (juce::TextEditor::focusedOutlineColourId, Palette::barNormal);
        setColour (juce::CaretComponent::caretColourId,     Palette::barOver);

        setColour (juce::Label::textColourId, Palette::text);

        // Menu del engrane (el fondo opaco hace la ventana opaca: esquinas rectas)
        setColour (juce::PopupMenu::backgroundColourId,            Palette::background);
        setColour (juce::PopupMenu::textColourId,                  Palette::text);
        setColour (juce::PopupMenu::headerTextColourId,            Palette::textDim);
        setColour (juce::PopupMenu::highlightedBackgroundColourId, Palette::panel);
        setColour (juce::PopupMenu::highlightedTextColourId,       Palette::barOver);

        setColour (juce::TooltipWindow::backgroundColourId, Palette::background);
        setColour (juce::TooltipWindow::textColourId,       Palette::text);
        setColour (juce::TooltipWindow::outlineColourId,    Palette::grid);
    }


    //==========================================================================
    // Skin 1.7: botones de acrilico, display naranja y ranura con perilla

    // Medidas del acrilico: cuerpo 72 px + sombra 6 px arriba y abajo (pieza del render)
    static juce::Rectangle<float> acrylicBody (juce::Rectangle<float> bounds, bool tab)
    {
        const float bodyH = tab ? 76.0f : 72.0f, margin = 6.0f;
        const float s = bounds.getHeight() / (bodyH + 2.0f * margin);
        return bounds.reduced (margin * s);
    }

    void drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour& bg,
                               bool highlighted, bool down) override
    {
        const bool tab = b.getProperties().contains ("blkTab");
        if (! tab && ! b.getProperties().contains ("blkSegment"))
        {
            LookAndFeel_V4::drawButtonBackground (g, b, bg, highlighted, down);
            return;
        }
        const bool lit = b.getToggleState();
        Skin::drawAcrylic (g, acrylicBody (b.getLocalBounds().toFloat(), tab), lit, tab,
                           highlighted && b.isEnabled(), down && b.isEnabled());
    }

    void drawButtonText (juce::Graphics& g, juce::TextButton& b, bool, bool down) override
    {
        const bool tab = b.getProperties().contains ("blkTab");
        if (! tab && ! b.getProperties().contains ("blkSegment"))
        {
            LookAndFeel_V4::drawButtonText (g, b, false, down);
            return;
        }
        auto body = acrylicBody (b.getLocalBounds().toFloat(), tab);
        if (down) body = body.translated (0.0f, 1.0f);
        const bool lit = b.getToggleState();
        auto colour = lit ? Skin::litText : Skin::unlitText;
        if (b.getProperties().contains ("blkAccent") && ! lit)
            colour = Skin::lav;
        if (! b.isEnabled()) colour = colour.withMultipliedAlpha (0.45f);
        float h = body.getHeight() * (tab ? 0.66f : 0.56f);
        auto f = Skin::grotesk (h);
        // Que quepa: si el texto es mas ancho que el boton, se achica
        const float maxW = body.getWidth() - body.getHeight() * 0.45f;
        const float w = juce::GlyphArrangement::getStringWidth (f, b.getButtonText());
        if (w > maxW && w > 0.0f)
            f = Skin::grotesk (h * juce::jmax (0.6f, maxW / w));
        g.setFont (f);
        g.setColour (colour);
        g.drawText (b.getButtonText(), body, juce::Justification::centred, false);
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        if (s.getProperties().contains ("blkSkin"))
        {
            l->getProperties().set ("blkDisplay", true);
            l->setColour (juce::Label::backgroundColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::Label::textColourId, Skin::orange);
            l->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff0A0810));
            l->setColour (juce::TextEditor::textColourId, Skin::orange);
            l->setColour (juce::TextEditor::outlineColourId, juce::Colours::transparentBlack);
            l->setColour (juce::TextEditor::focusedOutlineColourId, Skin::lav);
            l->setJustificationType (juce::Justification::centredRight);
        }
        return l;
    }

    void drawLabel (juce::Graphics& g, juce::Label& l) override
    {
        if (! l.getProperties().contains ("blkDisplay"))
        {
            LookAndFeel_V4::drawLabel (g, l);
            return;
        }
        auto r = l.getLocalBounds().toFloat();
        const float s = r.getHeight() / 75.0f;               // pieza de 75 px con margen
        auto body = r.reduced (5.0f * s, 4.0f * s);
        Skin::drawDisplayBox (g, body);
        if (! l.isBeingEdited())
            Skin::drawGlowText (g, l.getText(), body.reduced (body.getHeight() * 0.28f, 0.0f),
                                Skin::monoBold (body.getHeight() * 0.78f), Skin::orange,
                                juce::Justification::centredRight, juce::jmax (0.8f, body.getHeight() * 0.035f));
    }

    juce::Font getLabelFont (juce::Label& l) override
    {
        if (l.getProperties().contains ("blkDisplay"))
            return Skin::monoBold (l.getHeight() * 0.62f);
        return LookAndFeel_V4::getLabelFont (l);
    }

    void drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle style, juce::Slider& s) override
    {
        if (! s.getProperties().contains ("blkSkin"))
        {
            LookAndFeel_V4::drawLinearSlider (g, x, y, w, h, pos, minPos, maxPos, style, s);
            return;
        }
        auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
        const float grooveH = juce::jmax (4.0f, h * 0.32f);
        auto groove = r.withSizeKeepingCentre (r.getWidth(), grooveH);
        Skin::drawSlot (g, groove, {}, -1.0f);
        // Perilla del render (con su sombra)
        const float d = juce::jmin ((float) h * 1.15f, grooveH * 3.3f);
        auto& im = Skin::res().thumb;
        g.drawImage (im, juce::Rectangle<float> (d, d).withCentre ({ pos, groove.getCentreY() + d * 0.04f }),
                     juce::RectanglePlacement::stretchToFit);
    }

    int getSliderThumbRadius (juce::Slider& s) override
    {
        if (s.getProperties().contains ("blkSkin"))
            return juce::jmax (6, juce::roundToInt (s.getHeight() * 0.36f));
        return LookAndFeel_V4::getSliderThumbRadius (s);
    }

    //==========================================================================
    // Menu del engrane

    // Skin 1.7: menus, ayudas y el globo de Custom con el metal de la serie

    /** Metal del chasis (zona lisa del render) para fondos de ventanitas. */
    static void fillMetal (juce::Graphics& g, juce::Rectangle<float> r)
    {
        const auto& im = Skin::chassisImage();
        if (im.isValid())
            g.drawImage (im, r.getX(), r.getY(), r.getWidth(), r.getHeight(),
                         420, 620, juce::jmin (1100, im.getWidth() - 420), juce::jmin (720, im.getHeight() - 620));
        else
        {
            g.setColour (juce::Colour (0xff2E2638));
            g.fillRect (r);
        }
        // Un poco mas oscuro que el chasis para que el texto resalte
        g.setColour (juce::Colours::black.withAlpha (0.28f));
        g.fillRect (r);
    }

    static void drawMetalFrame (juce::Graphics& g, juce::Rectangle<float> r)
    {
        g.setColour (juce::Colour (0xff0A0810));
        g.drawRect (r, 1.5f);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.drawRect (r.reduced (1.5f), 1.0f);
    }

    juce::Font getPopupMenuFont() override
    {
        return Skin::grotesk (16.0f);
    }

    int getPopupMenuBorderSize() override { return 8; }

    void drawPopupMenuBackground (juce::Graphics& g, int width, int height) override
    {
        const auto r = juce::Rectangle<float> ((float) width, (float) height);
        fillMetal (g, r);
        drawMetalFrame (g, r);
        // Filamento lila arriba (la marca)
        g.setColour (Skin::lav.withAlpha (0.25f));
        g.fillRect (r.withHeight (5.0f));
        g.setColour (Skin::lav.withAlpha (0.9f));
        g.fillRect (r.withHeight (2.0f));
    }

    void drawPopupMenuColumnSeparatorWithOptions (juce::Graphics& g, const juce::Rectangle<int>& bounds,
                                                  const juce::PopupMenu::Options&) override
    {
        auto line = bounds.withSizeKeepingCentre (1, bounds.getHeight() - 16).toFloat();
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (line);
        g.setColour (juce::Colours::white.withAlpha (0.07f));
        g.fillRect (line.translated (1.0f, 0.0f));
    }

    int getPopupMenuColumnSeparatorWidthWithOptions (const juce::PopupMenu::Options&) override { return 17; }

    void getIdealPopupMenuItemSize (const juce::String& text, bool isSeparator, int standardMenuItemHeight,
                                    int& idealWidth, int& idealHeight) override
    {
        if (isSeparator)
        {
            idealWidth  = 50;
            idealHeight = 11;
            return;
        }

        juce::ignoreUnused (standardMenuItemHeight);
        idealHeight = itemHeight + 3;
        idealWidth  = juce::GlyphArrangement::getStringWidthInt (getPopupMenuFont(), text) + 60;
    }

    void getIdealPopupMenuSectionHeaderSizeWithOptions (const juce::String& text, int,
                                                        int& idealWidth, int& idealHeight,
                                                        const juce::PopupMenu::Options&) override
    {
        idealHeight = 30;
        idealWidth  = juce::GlyphArrangement::getStringWidthInt (headerFont(), text.toUpperCase()) + 30;
    }

    void drawPopupMenuSectionHeader (juce::Graphics& g, const juce::Rectangle<int>& area,
                                     const juce::String& sectionName) override
    {
        auto r = area.reduced (12, 0).withTrimmedTop (10).toFloat();
        Skin::drawEngraved (g, sectionName.toUpperCase(), r, headerFont(), Skin::textDim, juce::Justification::centredLeft);
    }

    void drawPopupMenuItem (juce::Graphics& g, const juce::Rectangle<int>& area,
                            bool isSeparator, bool isActive, bool isHighlighted, bool isTicked,
                            bool hasSubMenu, const juce::String& text, const juce::String& shortcutKeyText,
                            const juce::Drawable* icon, const juce::Colour* textColourToUse) override
    {
        juce::ignoreUnused (shortcutKeyText);

        if (isSeparator)
        {
            // Linea grabada en el metal
            auto line = area.reduced (12, 0).withSizeKeepingCentre (area.getWidth() - 24, 1).toFloat();
            g.setColour (juce::Colours::black.withAlpha (0.6f));
            g.fillRect (line);
            g.setColour (juce::Colours::white.withAlpha (0.07f));
            g.fillRect (line.translated (0.0f, 1.0f));
            return;
        }

        auto r = area.toFloat().reduced (5.0f, 2.0f);
        const bool lit = isHighlighted && isActive;

        // Opcion bajo el mouse = boton de acrilico encendido
        if (lit)
            Skin::drawAcrylic (g, r, true, false, false, false);

        // LED lila en la opcion activa (o el icono del item, si trae)
        auto mark = r.removeFromLeft (26.0f);
        if (icon != nullptr)
            icon->drawWithin (g, mark.withSizeKeepingCentre (12.0f, 12.0f), juce::RectanglePlacement::centred, 1.0f);
        else if (isTicked)
            Skin::drawLed (g, mark.getCentre(), 3.6f, lit ? Skin::litText : Skin::lav, true);

        auto colour = textColourToUse != nullptr ? *textColourToUse : Skin::unlitText;
        if (isTicked)  colour = Skin::lav;
        if (lit)       colour = Skin::litText;
        if (! isActive) colour = Skin::textDim.withMultipliedAlpha (0.6f);

        g.setColour (colour);
        g.setFont (getPopupMenuFont());
        g.drawFittedText (text, r.toNearestInt().withTrimmedRight (hasSubMenu ? 18 : 8),
                          juce::Justification::centredLeft, 1);

        if (hasSubMenu)
        {
            const float x = r.getRight() - 12.0f, cy = r.getCentreY();
            juce::Path p;
            p.startNewSubPath (x, cy - 4.0f);
            p.lineTo (x + 4.0f, cy);
            p.lineTo (x, cy + 4.0f);
            g.strokePath (p, juce::PathStrokeType (1.8f));
        }
    }

    //==========================================================================
    // Globo de "Custom" (CallOutBox): metal con filo lila

    void drawCallOutBoxBackground (juce::CallOutBox& box, juce::Graphics& g,
                                   const juce::Path& path, juce::Image& cachedImage) override
    {
        if (cachedImage.isNull())
        {
            cachedImage = juce::Image (juce::Image::ARGB, box.getWidth(), box.getHeight(), true);
            juce::Graphics g2 (cachedImage);
            juce::DropShadow (juce::Colours::black.withAlpha (0.7f), 10, { 0, 3 }).drawForPath (g2, path);
        }
        g.setColour (juce::Colours::black);
        g.drawImageAt (cachedImage, 0, 0);

        {
            juce::Graphics::ScopedSaveState ss (g);
            g.reduceClipRegion (path);
            fillMetal (g, box.getLocalBounds().toFloat());
        }
        g.setColour (juce::Colour (0xff0A0810));
        g.strokePath (path, juce::PathStrokeType (2.0f));
        g.setColour (Skin::lav.withAlpha (0.55f));
        g.strokePath (path, juce::PathStrokeType (1.0f));
    }

    int getCallOutBoxBorderSize (const juce::CallOutBox&) override { return 20; }
    float getCallOutBoxCornerSize (const juce::CallOutBox&) override { return 10.0f; }

    //==========================================================================
    // Ayudas al pasar el mouse

    juce::Rectangle<int> getTooltipBounds (const juce::String& tipText, juce::Point<int> screenPos,
                                           juce::Rectangle<int> parentArea) override
    {
        const auto layout = tooltipLayout (tipText);
        const int w = (int) std::ceil (layout.getWidth())  + tipPadX * 2 + 3;
        const int h = (int) std::ceil (layout.getHeight()) + tipPadY * 2;

        return juce::Rectangle<int> (screenPos.x > parentArea.getCentreX() ? screenPos.x - (w + 12) : screenPos.x + 20,
                                     screenPos.y > parentArea.getCentreY() ? screenPos.y - (h + 8)  : screenPos.y + 18,
                                     w, h)
                 .constrainedWithin (parentArea);
    }

    void drawTooltip (juce::Graphics& g, const juce::String& text, int width, int height) override
    {
        const auto r = juce::Rectangle<float> ((float) width, (float) height);
        fillMetal (g, r);
        drawMetalFrame (g, r);
        g.setColour (Skin::lav.withAlpha (0.25f));
        g.fillRect (r.withWidth (5.0f));
        g.setColour (Skin::lav.withAlpha (0.9f));
        g.fillRect (r.withWidth (2.0f));               // filamento lila a la izquierda

        tooltipLayout (text).draw (g, r.withTrimmedLeft ((float) tipPadX + 3.0f)
                                       .withTrimmedRight ((float) tipPadX)
                                       .reduced (0.0f, (float) tipPadY));
    }

private:
    static juce::Font headerFont()
    {
        return Skin::grotesk (12.5f).withExtraKerningFactor (0.08f);
    }

    static juce::TextLayout tooltipLayout (const juce::String& text)
    {
        juce::AttributedString s;
        s.setJustification (juce::Justification::topLeft);
        s.setLineSpacing (2.0f);
        s.append (text, Skin::grotesk (14.5f), Skin::unlitText);

        // Corta a tipMaxWidth y luego ajusta el ancho a la linea mas larga
        juce::TextLayout layout;
        layout.createLayout (s, (float) tipMaxWidth);

        float widest = 0.0f;
        for (auto& line : layout)
            widest = juce::jmax (widest, line.getLineBoundsX().getLength());

        layout.createLayout (s, std::ceil (widest) + 1.0f);
        return layout;
    }

    static constexpr int itemHeight  = 24;
    static constexpr int tipMaxWidth = 300;
    static constexpr int tipPadX = 10, tipPadY = 7;
};
