#pragma once
#include <JuceHeader.h>

/**
    Skin de la serie Blacklight (Lyman 1.7).

    Lyman se estira libremente y tiene tres pestanas, asi que el skin no es una
    imagen fija (como Planck) sino piezas que se estiran:
      - chasis de metal con el marco de la serie (9-slice),
      - visera cromada alrededor de las pantallas (9-slice),
      - botones de acrilico (3-slice) sobre bandeja hundida,
      - displays de filamento naranja (9-slice),
      - ranuras con marcador de luz y LEDs de estado.

    Medidas de referencia: ventana de 845 x 555 px logicos; las piezas vienen
    del render a 3x (2536 x 1664). Todo se escala con k = scaleOf (componente).
*/
namespace Skin
{
    constexpr float designW = 845.0f, designH = 555.0f;
    constexpr float srcPerPx = 3.0f;            // px del render por px logico a k = 1

    // Colores de la serie (no dependen del tema de la grafica)
    const juce::Colour text      { 0xffCDC4D6 };   // texto grabado claro
    const juce::Colour textDim   { 0xff968CA2 };
    const juce::Colour orange    { 0xffF4A076 };   // digitos de filamento
    const juce::Colour lav       { 0xffC4B2F0 };
    const juce::Colour litText   { 0xff281E3C };   // texto sobre acrilico encendido
    const juce::Colour unlitText { 0xffDED6E8 };
    const juce::Colour glass     { 0xff04051A };
    const juce::Colour ok        { 0xff6ED68C };
    const juce::Colour amber     { 0xffE8B85C };
    const juce::Colour red       { 0xffE26060 };
    const juce::Colour teal      { 0xff5ABEAA };

    struct Resources : public juce::DeletedAtShutdown
    {
        Resources();
        ~Resources() override { clearSingletonInstance(); }

        juce::Image chassis, chassisClean, btnLit, btnUnlit, tabLit, tabUnlit, display, thumb,
                    bezTL, bezTop, bezLeft, logo, logoClean;
        // Rayones y polvo para la piel gastada (se generan la primera vez, siempre iguales)
        juce::Image wear, wearPlate;
        // Copias reducidas del logo. Viven aqui y NO en una variable static de funcion:
        // en Windows una imagen static se libera al descargar la DLL (dentro del candado del
        // cargador de Windows) y eso puede dejar colgado al DAW al quitar Lyman o al cerrarlo.
        struct LogoCopy { const juce::Image* from = nullptr; juce::Image img; };
        LogoCopy logoCache[4];
        int logoNext = 0;
        // Variantes por tema y acabado (se arman la primera vez que se piden)
        juce::Image chassisVar[6], btnUnlitGray, tabUnlitGray;
        juce::Typeface::Ptr grotesk, mono, monoBold;

        // Chasis ya escalado al tamano de la ventana (se dibuja muchas veces)
        juce::Image chassisCache;
        int cacheW = 0, cacheH = 0, cacheVariant = -1;
        float cacheScale = 0.0f;

        JUCE_DECLARE_SINGLETON_SINGLETHREADED_MINIMAL_INLINE (Resources)
    };

    inline Resources& res() { return *Resources::getInstance(); }

    /** Chasis del tema y acabado actuales (Blacklight / Graphite / Dim, gastado o limpio). */
    const juce::Image& chassisImage();

    /** Desgaste (rayones, polvo) dentro de un area. No hace nada con "Clean metal".
        Va en bandejas y en el cromo de las viseras, nunca encima de lo que se lee. */
    void drawWear (juce::Graphics&, const juce::Path& area, juce::Rectangle<float> bounds, float k, float strength);

    /** Escala del skin para un componente (segun el tamano de la ventana). */
    float scaleOf (const juce::Component& c);

    inline juce::Font grotesk  (float h) { return juce::Font (juce::FontOptions (res().grotesk).withHeight (h)); }
    inline juce::Font mono     (float h) { return juce::Font (juce::FontOptions (res().mono).withHeight (h)); }
    inline juce::Font monoBold (float h) { return juce::Font (juce::FontOptions (res().monoBold).withHeight (h)); }

    /** Factor de pixeles fisicos (pantallas HiDPI) del contexto actual. */
    inline float physicalScale (juce::Graphics& g) { return juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()); }

    /** Dibuja el chasis (marco + metal) cubriendo una ventana de w x h; area = parte a dibujar. */
    void drawChassis (juce::Graphics&, int windowW, int windowH, juce::Point<int> originInWindow);

    /** 9-slice: insets en px de la imagen; destScale = px destino por px de imagen. */
    void drawNine (juce::Graphics&, const juce::Image&, juce::Rectangle<float> dst,
                   float l, float t, float r, float b, float destScale);

    /** Boton de acrilico (encendido / apagado). r = cuerpo del boton (sin sombra). */
    void drawAcrylic (juce::Graphics&, juce::Rectangle<float> body, bool lit, bool tab, bool hover, bool down);

    /** Bandeja hundida donde se sientan los botones. */
    void drawTray (juce::Graphics&, juce::Rectangle<float>, float k);

    /** Visera cromada con vidrio; devuelve el rectangulo del vidrio. */
    juce::Rectangle<float> drawBezel (juce::Graphics&, juce::Rectangle<float>, float k);
    inline float bezelRing (float k) { return 29.0f / srcPerPx * k; }

    /** Display de filamento: caja negra con digitos naranjas y halo. */
    void drawDisplayBox (juce::Graphics&, juce::Rectangle<float>);
    void drawGlowText (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&,
                       juce::Colour, juce::Justification, float glow);
    void drawDisplay (juce::Graphics&, juce::Rectangle<float>, const juce::String&, const juce::Font&,
                      juce::Colour = orange, juce::Justification = juce::Justification::centredRight);

    /** Ranura horizontal hundida con zonas de color tenues y un marcador (0..1, <0 = sin marcador). */
    struct Zone { float from, to; juce::Colour colour; };
    void drawSlot (juce::Graphics&, juce::Rectangle<float>, const std::vector<Zone>& zones,
                   float marker, const std::vector<float>& ticks = {});

    /** LED redondo con halo. */
    void drawLed (juce::Graphics&, juce::Point<float> centre, float r, juce::Colour, bool on);

    /** Texto grabado en el metal (sombra oscura arriba). */
    void drawEngraved (juce::Graphics&, const juce::String&, juce::Rectangle<float>, const juce::Font&,
                       juce::Colour, juce::Justification);

    /** Logo de la serie (identico en todos los plugins). */
    void drawLogo (juce::Graphics&, juce::Rectangle<float>, juce::Colour);
}
