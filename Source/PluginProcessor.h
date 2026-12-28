#pragma once
#include "SpectrumPeak.h"
#include <JuceHeader.h>
#include <array>
#include <atomic>
#include "Analysis/PhaseAnalyzer.h"
#include "Analysis/LevelMeter.h"
#include "Analysis/StereoAnalyzer.h"
#include "Analysis/LowBandBank.h"
#include "Analysis/TruePeakMeter.h"
#include "LymanLink.h"
#include <memory>
#include <vector>

/**
    Analizador de espectro de referencia en BARRAS (como un analizador clasico, pero
    con niveles por banda en vez de curva continua), con pestana de fase
    estereo (goniometro + correlacion).

    No modifica el audio: solo lo mide. Pensado para insertarse justo
    ANTES de un compresor, para decidir con mas precision en que
    bandas de frecuencia y a que nivel (dB) fijar el umbral.
*/
class BarSpectrumAnalyzerAudioProcessor : public juce::AudioProcessor
{
public:
    static constexpr int   numBars    = 28;          // cantidad de barras mostradas
    static constexpr float lowSplitHz = 240.0f;      // debajo: banco de filtros; arriba: FFT
    static constexpr int   numCurvePoints = 240;     // puntos de la vista en curva (20 Hz a 20 kHz, ~1/24 oct)

    BarSpectrumAnalyzerAudioProcessor();
    ~BarSpectrumAnalyzerAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override { return true; }
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    // --- Acceso para la interfaz ---
    float getBarLevelDb (int barIndex) const  { return barLevels[(size_t) barIndex].load(); }
    float getSideLevelDb (int barIndex) const { return sideLevels[(size_t) barIndex].load(); }
    float getBandFrequency (int edgeIndex) const { return bandEdgesHz[(size_t) edgeIndex]; }

    // Aviso de fase por banda: true si esa banda se cancelaria en mono
    // (Side mas fuerte que Mid de forma sostenida, con energia real)
    bool  isBandPhaseRisk (int barIndex) const   { return phaseRisk[(size_t) barIndex].load(); }

    // Vista en curva: mas puntos que las barras (1/12 de octava aprox.)
    float getCurveDb (int point, bool side) const
    {
        return (side ? curveSide : curveMid)[(size_t) point].load();
    }
    // Pide calcular la curva un momento aunque la vista este en Barras
    // (la usa Hold para capturar barras y curva a la vez)
    void requestCurve() const noexcept { ghostCurveWantedMs.store (juce::Time::currentTimeMillis()); }
    static float getCurveFrequency (int point)
    {
        return 20.0f * std::pow (1000.0f, (float) point / (float) (numCurvePoints - 1));
    }
    // Picos de la curva (para la lectura con el mouse): frecuencia exacta
    // interpolada entre divisiones de la FFT grande y su nivel calibrado.
    // Se actualizan solo mientras alguien ve la curva.
    static constexpr int maxPeaks = maxSpectrumPeaks;
    int getPeaks (SpectrumPeaks& out) const
    {
        const int n = juce::jlimit (0, maxPeaks, numPeaks.load());
        for (int i = 0; i < n; ++i)
            out[(size_t) i] = SpectrumPeak { peakHz[(size_t) i].load(), peakDb[(size_t) i].load() };
        return n;
    }

    // Escuchar una zona (clic en una zona de Guide, o Ctrl + clic en la
    // grafica): solo suena esa franja mientras se mantiene el clic. No es un
    // parametro: no se guarda, no se automatiza y nunca suena al exportar.
    void startZoneListen (float loHz, float hiHz)
    {
        if (wrapperType == wrapperType_Standalone) return;   // sin salida de audio
        zoneLo.store (loHz); zoneHi.store (hiHz); zoneOn.store (true);
    }
    void stopZoneListen()                         { zoneOn.store (false); }
    bool isZoneListening() const                  { return zoneOn.load() || zoneSounding.load(); }
    float getZoneLo() const                       { return zoneLo.load(); }
    float getZoneHi() const                       { return zoneHi.load(); }

    PhaseAnalyzer& getPhaseAnalyzer() noexcept { return phaseAnalyzer; }
    LevelMeter&    getLevelMeter() noexcept    { return levelMeter; }
    StereoAnalyzer& getStereoAnalyzer() noexcept { return stereoAnalyzer; }
    TruePeakMeter&  getTruePeakMeter() noexcept  { return truePeak; }

    juce::AudioProcessorValueTreeState apvts;

    // Pestana abierta la ultima vez (para que el editor la recuerde al reabrirse)
    std::atomic<int> lastTab { 0 };
    std::atomic<bool> quickCheckOn { false };   // 1.8: Revision rapida abierta

    // Ventanas abiertas (la curva solo se calcula si alguien la esta viendo)
    std::atomic<int> editorsOpen { 0 };

    // --- En que pista esta Lyman (pestana Master) ------------------------
    // El DAW manda el nombre de la pista (VST3; en FL: "Master", "Insert 3"...).
    // Si no lo manda, o se equivoca, el usuario elige a mano.
    enum TrackRole { roleAuto = 0, roleMaster, roleChannel };

    void updateTrackProperties (const TrackProperties&) override;
    juce::String getTrackName() const;
    int  getTrackRole() const;                 // lo que eligio el usuario
    void setTrackRole (int role);
    bool isOnMaster() const;                   // decision final (hilo de la interfaz)
    static bool looksLikeMaster (const juce::String& trackName);

    // --- Blacklight Link (1.6): fantasma de otra instancia de Lyman -------
    // Cada Lyman se anota en una lista comun del DAW. La vista de uno puede
    // dibujar encima el espectro de otro (p. ej. el bajo sobre el kick) para
    // ver donde chocan. Solo lectura: nadie toca el audio de nadie.
    struct LinkPeer { int id; juce::String name; };
    int getLinkId() const noexcept { return linkId; }
    juce::String getLinkName() const;              // nombre de la pista o "Lyman N"
    std::vector<LinkPeer> getLinkPeers() const;     // las demas instancias
    // Copia las barras (Mid) y, si se pide, la curva de otra instancia.
    // Devuelve false si esa instancia ya no existe. Hilo de la interfaz.
    bool readGhost (int id, float* bars, float* curve, juce::String* name) const;

    // --- Historia corta para el aviso de choque "al mismo tiempo" (1.7) ----
    // Cada Lyman guarda sus barras de los ultimos segundos marcadas con la
    // posicion de la cancion (samples del DAW). Asi dos canales se comparan
    // en el mismo instante aunque un plugin tenga latencia. Solo con play.
    using HistFrame = LymanHistFrame;
    static constexpr int histFrames = 1024;                 // ~10 s a un cuadro cada 10 ms
    // Copia los cuadros con t en [fromT, toT] (en orden). Hilo de la interfaz.
    void copyHistory (std::vector<HistFrame>& out, juce::int64 fromT, juce::int64 toT) const;
    bool copyGhostHistory (int id, std::vector<HistFrame>& out, juce::int64 fromT, juce::int64 toT) const;
    juce::int64 latestHistoryTime() const noexcept;

    // Fantasma elegido en esta instancia (0 = ninguno). No es parametro; el
    // nombre se guarda en el estado para volver a encontrarlo al abrir.
    std::atomic<int> ghostId { 0 };

    // Hold "antes" (1.7): una captura de la grafica que se queda encima como
    // linea tenue. Solo en memoria (mientras el proyecto esta abierto), nunca
    // se guarda. La usa solo el editor (hilo de la interfaz).
    struct BeforeCapture
    {
        bool valid = false, hasCurve = false;
        std::array<float, 28> bars {};
        std::vector<float> curve;
    };
    BeforeCapture before;

private:
    juce::SharedResourcePointer<LymanLink> link;
    int linkId = 0;
    std::array<HistFrame, histFrames> hist;
    std::atomic<int> histWrite { 0 };
    std::array<float, 28> rawBarDb = [] { std::array<float, 28> a; a.fill (-100.0f); return a; }();   // barras sin suavizar (solo hilo de audio)
    juce::int64 histLastT = -1;
    void pushHistory (juce::int64 t);
    // Otra instancia que nos muestra como fantasma en Curve pide la curva
    // aunque esta no tenga ventana abierta (marca de tiempo, ms)
    mutable std::atomic<juce::int64> ghostCurveWantedMs { 0 };

    struct SpectrumChannel
    {
        std::vector<float> fifo;
        std::vector<float> data;
    };

    juce::SpinLock prepareLock;          // prepareToPlay contra processBlock
    juce::CriticalSection trackLock;
    juce::String trackName;

    void pushSamplesForFFT (float mid, float side);
    void analyse (const float* left, const float* right, int numChannels, int numSamples);
    void computeBars (SpectrumChannel&, int lowChannel, std::array<std::atomic<float>, numBars>& levels);
    void updatePhaseRisk();
    void computeCurveSpectrum (bool restart);
    void computeCurve (const std::vector<float>& avgPower, std::array<std::atomic<float>, numCurvePoints>& curve);
    void updatePeaks (const std::vector<float>& avgPower);
    float averagingCoefficient (int hopSamples) const;
    void setupAnalysis (double sampleRate);

    // El tamano de la FFT crece con la frecuencia de muestreo (2048 a 44.1/48 kHz,
    // 4096 a 88.2/96 kHz, 8192 a 176.4/192 kHz) para que cada cajon siga
    // midiendo ~23 Hz y la ventana dure ~43 ms.
    int fftSize = 2048;
    std::unique_ptr<juce::dsp::FFT> fft;
    std::unique_ptr<juce::dsp::WindowingFunction<float>> window;

    LowBandBank lowBank;
    int numLowBands = 0;

    SpectrumChannel midChannel, sideChannel;   // Mid = (L+R)/2, Side = (L-R)/2
    int  fifoIndex  = 0;
    bool blockReady = false;

    // Vista en curva: su propia FFT, 8 veces mas grande que la de las barras
    // (16384 a 44.1/48 kHz -> divisiones de ~2.9 Hz, ventana de ~340 ms), con
    // el espectro PROMEDIADO en energia (como la mayoria de los analizadores) para que la forma se vea
    // estable. Una sola FFT para toda la curva: sin costuras entre graves y
    // agudos. Solo se calcula mientras alguien ve la curva (ahorra CPU).
    int curveFftSize = 16384;
    int curveEvery = 1;                                  // cada cuantos bloques de barras
    int curveFrameCounter = 0;
    bool curveActive = false;
    std::unique_ptr<juce::dsp::FFT> curveFft;
    std::unique_ptr<juce::dsp::WindowingFunction<float>> curveWindow;
    std::array<std::vector<float>, 2> curveRing;         // historia (Mid, Side)
    std::vector<float> curveData;                        // buffer de trabajo
    std::vector<float> avgPowerMid, avgPowerSide;
    int curveWrite = 0;

    float listenGain = 0.0f, listenStep = 0.001f;

    // Escucha de zona: pasa altos + pasa bajos de 4o orden (dos biquads cada uno)
    struct Biquad
    {
        float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
        float z1[2] {}, z2[2] {};
        float process (float x, int ch) noexcept
        {
            const float y = b0 * x + z1[ch];
            z1[ch] = b1 * x - a1 * y + z2[ch];
            z2[ch] = b2 * x - a2 * y;
            return y;
        }
        void reset() noexcept { z1[0] = z1[1] = z2[0] = z2[1] = 0.0f; }
    };
    void designZoneFilters (float lo, float hi);
    std::atomic<float> zoneLo { 20.0f }, zoneHi { 20000.0f };
    std::atomic<bool>  zoneOn { false }, zoneSounding { false };

    // Standalone: microfono mono por un solo canal (ver processBlock)
    void fixMonoInput (juce::AudioBuffer<float>& buffer);
    int monoInput = 0;      // 0 = estereo normal, 1 = L a los dos, 2 = R a los dos
    int monoPending = 0;    // muestras seguidas pidiendo el cambio
    float zoneGain = 0.0f, zoneCurLo = -1.0f, zoneCurHi = -1.0f;
    std::array<Biquad, 4> zoneFilters;   // HP, HP, LP, LP
    bool  listenSide = false;           // modo que esta sonando (cambia sin clic)
    std::array<int, numCurvePoints>    curveLoBin {}, curveHiBin {};   // ventana de cada punto
    std::array<double, numCurvePoints> curvePos {};                    // posicion exacta (en divisiones)

    std::array<float, numBars + 1>          bandEdgesHz {};   // limites de cada banda en Hz
    std::array<std::atomic<float>, numBars> barLevels;        // nivel suavizado en dB por barra (Mid)
    std::array<std::atomic<float>, numBars> sideLevels;       // lo mismo para el canal Side

    // Fase por banda: potencias Mid/Side promediadas (~1 s) y estado con
    // histeresis (tarda 0.5 s en prender y 1 s en apagar, sin parpadeo)
    std::array<float, numBars> phaseMidPow {}, phaseSidePow {}, phaseOnTime {}, phaseOffTime {};
    std::array<std::atomic<bool>, numBars> phaseRisk {};
    std::array<std::atomic<float>, numCurvePoints> curveMid, curveSide;
    std::array<std::atomic<float>, maxPeaks> peakHz, peakDb;   // ordenados por frecuencia
    std::atomic<int> numPeaks { 0 };
    std::vector<std::pair<float, float>> peakScratch;           // (dB, Hz) de trabajo

    PhaseAnalyzer phaseAnalyzer;
    LevelMeter    levelMeter;
    StereoAnalyzer stereoAnalyzer;
    TruePeakMeter  truePeak;

    double currentSampleRate = 44100.0;

    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BarSpectrumAnalyzerAudioProcessor)
};
