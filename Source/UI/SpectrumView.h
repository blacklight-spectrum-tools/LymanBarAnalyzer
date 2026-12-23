#pragma once
#include "../SpectrumPeak.h"
#include "../LymanLink.h"
#include "../BlacklightLink.h"
#include <JuceHeader.h>
#include <array>
#include <optional>

class BarSpectrumAnalyzerAudioProcessor;

/** Boton de engrane (configuracion): dibujado a mano, sin depender de fuentes. */
class GearButton : public juce::Button
{
public:
    GearButton() : juce::Button ("Settings") {}

    void paintButton (juce::Graphics& g, bool highlighted, bool down) override;
};

/** Boton de TILT con clic derecho y doble clic (para "Custom"). */
class TiltButton : public juce::TextButton
{
public:
    std::function<void()> onRightClick, onDoubleClick;
    void mouseDown (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) { onRightClick(); return; }
        juce::TextButton::mouseDown (e);
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        if (e.mods.isPopupMenu() && onRightClick) return;
        juce::TextButton::mouseUp (e);
    }
    void mouseDoubleClick (const juce::MouseEvent&) override { if (onDoubleClick) onDoubleClick(); }
};

/**
    Pestana "Spectrum": barras por banda, linea de referencia de compresion,
    inclinacion (tilt), dB por encima de la referencia, peak hold por barra
    y medidor de nivel L/R con pico, RMS, LUFS de corto plazo y clip.
*/
class SpectrumView : public juce::Component
{
public:
    explicit SpectrumView (BarSpectrumAnalyzerAudioProcessor&);

    // Prueba de concepto: curva "filamento" (el color sigue la energia, se calienta rapido y se enfria lento)
    bool filamentCurve = false;
    bool filamentViolet = false;   // variante "luz negra": violeta oscuro -> lila -> blanco
    juce::Rectangle<float> getPlotAreaForTest() const { return plotArea; }
    bool noteFamily = false;       // prototipo: al pasar el mouse por un pico, marca su familia de armonicos
    ~SpectrumView() override;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

    static constexpr int numBars = 28;

    void setFrozen (bool shouldFreeze);
    void resetPeaks();

    // Menu del engrane (el boton vive en la cabecera, junto al logo).
    // parent solo se usa en pruebas, para dibujar el menu dentro de la ventana.
    void showSettingsMenu (juce::Component& target, juce::Component* parent = nullptr);

    // Para pruebas / capturas: posicion del mouse y zona de la grafica
    void setHoverPosition (std::optional<juce::Point<float>> p, bool exact = false) { hoverPos = p; hoverExact = exact; }
    juce::Rectangle<float> getPlotArea() const { return plotArea; }
    juce::Rectangle<float> getGuideArea() const { return guideArea; }
    void setGuideHover (std::optional<juce::Point<float>> p) { guideHoverPos = p; }

private:
    static juce::String frequencyLabel (float hz);
    static juce::String formatDb (float db);
    void setTiltButtons (int index);
    void setViewButtons (int index);
    void setStyleButtons (int index);
    static void styleSegment (juce::TextButton&, int index, int count);

    void drawReadouts (juce::Graphics&);
    void drawLevelMeter (juce::Graphics&);
    void drawCurve (juce::Graphics&, bool side, float tilt, float refDb);
    void drawHover (juce::Graphics&, float tilt, float refDb, bool showBars, bool showSide,
                    float barWidth, float barGap);

    // Guide: zonas por instrumento en una tira arriba de la grafica
    void setGuide (bool on);
    int  currentInstrument();                  // indice en GuideZones::instruments
    void showInstrumentMenu();
    float zoneOverRef (float lo, float hi, float tilt, float refDb, bool showBars) const;
    void drawGuideStrip (juce::Graphics&, float tilt, float refDb, bool showBars);
    void drawGuideInfo (juce::Graphics&, float tilt, float refDb, bool showBars);
    int  zoneAt (float x);

    // Datos que se dibujan: en vivo, o la foto tomada al congelar
    float barDb (int i) const;
    float sideBarDb (int i) const;
    float curveDb (int i, bool side) const;
    bool  phaseRisk (int i) const;
    int   bandAt (float hz) const;
    static juce::String noteName (float hz);

    BarSpectrumAnalyzerAudioProcessor& audioProcessor;

    juce::Slider referenceSlider;
    juce::Label  referenceLabel;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> referenceAttachment;

    juce::Label tiltLabel;
    std::array<TiltButton, 4> tiltButtons;          // 0 / 3 dB / 4.5 dB / Custom
    std::unique_ptr<juce::ParameterAttachment> tiltAttachment, tiltCustomAttachment;
    int  tiltPresetShown = 0;
    bool tiltCustomShown = false;
    void refreshTiltButtons();
    void setTiltCustom (bool on);
    void showTiltEditor();
    float currentTilt() const;                      // dB/oct que se dibujan
    float pivotHz = 1000.0f;
    int tiltEditorToken = 0;                        // pivote del tilt (Custom puede moverlo)

    juce::Label viewLabel;
    std::array<juce::TextButton, 2> viewButtons;
    std::unique_ptr<juce::ParameterAttachment> viewAttachment;

    juce::Label styleLabel;
    std::array<juce::TextButton, 2> styleButtons;
    std::unique_ptr<juce::ParameterAttachment> styleAttachment;

    // Freeze: congela la grafica para estudiarla (los medidores siguen vivos)
    juce::TextButton freezeButton { "Freeze" };

    // Hold "antes" (1.7): captura la grafica y la deja encima como linea
    // tenue; la grafica en vivo es el "despues". Volumen igualado.
    juce::TextButton holdButton { "Hold" };
    float beforeOffsetDb = 0.0f;                    // ajuste de volumen (suavizado)
    // Captura promediada: Hold junta ~3 s de senal (barras y curva, en
    // potencia) en lugar de un solo instante, para no depender de si en ese
    // cuadro pegaba el kick o no. Los cuadros en silencio no cuentan.
    static constexpr float beforeAverageS = 3.0f;
    bool   beforeCapturing = false;
    float  beforeCapturedS = 0.0f, beforeElapsedS = 0.0f;
    bool   beforeCurveLive = false;                 // la curva ya venia calculandose (vista Curve)
    int    beforeCurveFrames = 0;
    float  beforeCurveS = 0.0f;                     // tiempo que se sumo de curva
    std::array<double, numBars> beforeBarPow {};
    std::vector<double> beforeCurvePow;
    void updateBeforeCapture();
    void toggleBefore();
    void drawBefore (juce::Graphics&, float tilt, bool showBars);

    // Skin 1.7: lo que no cambia (chasis, bandejas, visera, etiquetas) se
    // dibuja una vez en una imagen y se reutiliza en cada cuadro
    float k = 1.0f;
    juce::Rectangle<float> screenBezel, meterBezel, glassArea, meterGlass;
    juce::Rectangle<float> refLabelArea, peakLabelArea, lufsLabelArea, peakDisplay, lufsDisplay;
    juce::Rectangle<float> tiltTray, viewTray, styleTray, tiltLabelArea, viewLabelArea, styleLabelArea;
    juce::Image decor;
    float decorScale = 0.0f;
    bool decorDirty = true;
    void paintDecor (juce::Graphics&);
    // Letra de la grafica: crece con la ventana (nunca mas chica que en la 1.6)
    float fs (float size) const;
    bool frozen = false;
    std::array<float, numBars> frozenBars {}, frozenSideBars {};
    std::array<bool, numBars>  frozenPhaseRisk {};
    std::vector<float> frozenCurveMid, frozenCurveSide;

    // Lectura al pasar el mouse por la grafica. En la curva brinca al pico
    // mas cercano (Shift = leer exactamente donde esta el mouse).
    std::optional<juce::Point<float>> hoverPos;
    bool hoverExact = false;                   // solo para el harness de video; en vivo manda Shift
    SpectrumPeaks peakBuf {}, frozenPeaks {};
    int frozenPeakCount = 0;
    float shownPeakHz = 0.0f;

    // Escuchar una zona: clic sostenido en una zona de Guide, o Ctrl + clic
    // (Cmd en Mac) en la grafica, con barrido al arrastrar
    enum class ZoneListen { none, guide, cursor };
    ZoneListen zoneListen = ZoneListen::none;
    juce::String zoneListenName;
    void updateZoneListen (juce::Point<float> p);
    void drawZoneListen (juce::Graphics&);
    // Peso de la zona que se escucha (1.7): que parte de la energia de las
    // barras cae en esa franja, en este canal y en el fantasma. Suavizado.
    float zoneShare (const float* db, float lo, float hi, bool& ok) const;
    float zoneShareSmooth = -1.0f, zoneGhostSmooth = -1.0f, zoneShareLo = 0.0f, zoneShareHi = 0.0f;
    juce::Rectangle<float> zoneBox;                 // fijo mientras se escucha la misma zona (solo sube si una barra lo alcanza)
    juce::String zoneInfo2, zoneInfo3;              // lineas del peso; en Guide van dentro del cuadro de la zona
    bool zoneInfoInGuide = false;                  // lectura del pico, suavizada (~0.3 s)

    // Fantasma (Blacklight Link, 1.6): el espectro de otro Lyman del mismo
    // DAW encima de este, para ver donde chocan (p. ej. kick y bajo)
    juce::TextButton ghostButton { "Ghost" };
    std::array<float, numBars> ghostBars {};
    std::vector<float> ghostCurve;
    bool ghostValid = false;
    juce::String ghostLabel;
    void showGhostMenu();
    void updateGhost (bool wantCurve);
    // Aviso de choque "al mismo tiempo" (1.7): por banda, que parte del
    // tiempo este canal y el fantasma suenan fuertes a la vez (0..1, suavizado)
    void updateClash();
    float zoneClash (float lo, float hi) const;
    std::array<float, numBars> clashFrac {};
    juce::int64 clashLastT = -1;
    std::vector<LymanHistFrame> histMine, histGhost;
    static constexpr float clashShow = 0.35f;   // desde aqui se marca la banda
    void drawGhost (juce::Graphics&, float tilt, bool showBars, bool showSide);

    // Blacklight Link con Planck (1.8): al mover una perilla de Planck, Lyman
    // pinta lo que sube (lila) y lo que baja (cian), con el numero; se
    // desvanece 1-2 s despues de soltar. Mismo canal = sobre las barras;
    // otro canal (o vista Curve) = curva del cambio alrededor de la referencia.
    juce::SharedResourcePointer<blacklight::link::Bus> linkBus;
    std::array<float, numBars> planckBand {};
    std::array<float, 240> filamentHeat {};       // calor por punto de la curva (0..1)
    juce::Colour filamentColour (float heat) const;
    void drawNoteFamily (juce::Graphics&, float tilt);
    std::array<float, blacklight::link::kPoints> planckCurve {};
    float planckAlpha = 0.0f;
    bool  planckSameTrack = false;
    juce::String planckTrack;
    juce::uint32 linkRetryMs = 0;
    void updatePlanckLink();
    void drawPlanckLink (juce::Graphics&, float tilt, bool showBars, float refDb);
    bool planckLabelsBand (int i) const { return planckAlpha > 0.05f && planckSameTrack && std::abs (planckBand[(size_t) i]) >= 0.5f; }

    // Guide (zonas por instrumento). Se guarda con el proyecto.
    juce::TextButton guideButton { "Guide" };
    juce::TextButton instrumentButton;
    bool guideOn = false;
    int  guideChoice = 0;                      // 0 = auto (nombre de la pista), 1.. = a mano
    juce::String lastTrackName;
    bool lastOnMaster = true;
    int  autoInstrument = 0;
    std::optional<juce::Point<float>> guideHoverPos;

    // Zonas calculadas en resized()
    juce::Rectangle<float> plotArea, readoutArea, meterArea, clipArea, guideArea;

    // Peak hold por barra y de la curva (nivel medido, sin tilt)
    std::array<float, numBars>  holdDb {};
    std::array<double, numBars> holdTime {};
    std::vector<float> curveHoldMid, curveHoldSide;     // maximo de la curva (hold infinito)

    // Balistica del medidor
    std::array<float, 2> meterPeakDb { -100.0f, -100.0f };
    float  numericPeakDb = -100.0f;
    double numericPeakTime = 0.0;
    double lastPaintMs = 0.0;
    float  frameDt = 0.0f;

    float minDb = -60.0f;                    // fondo de la grafica (parametro "range")
    float maxDb = 0.0f;                      // techo de la grafica (parametro "top"; 0 dBFS por defecto)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (SpectrumView)
};
