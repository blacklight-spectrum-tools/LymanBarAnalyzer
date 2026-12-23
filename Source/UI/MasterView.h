#pragma once
#include <JuceHeader.h>
#include "../Analysis/LevelMeter.h"
#include "../Analysis/TruePeakMeter.h"

class BarSpectrumAnalyzerAudioProcessor;

/**
    Pestana "Master": sonoridad completa (Integrated, Momentary, Short-term,
    LRA y maximos), True Peak con contador de clips, PLR (cuanto espacio
    dinamico queda) y lo que cada plataforma de streaming haria con el nivel.
    Solo mide y explica: no toca el audio.

    Sabe en que pista esta: en el master muestra la tabla de streaming; en un
    canal la cambia por una guia para comparar canales (la pestana se llama
    "Loudness"). El DAW manda el nombre de la pista; si no, se elige a mano.
*/
class MasterView : public juce::Component
{
public:
    explicit MasterView (BarSpectrumAnalyzerAudioProcessor&);
    ~MasterView() override = default;

    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    // 1.8: Revision rapida. Junta en una lista lo que Lyman ya mide, con el
    // mismo LED que cada medidor (no inventa umbrales nuevos). Apagada por
    // defecto: aparece solo si se aprieta "Quick check".
    std::function<void (int)> onGoToTab;      // el editor cambia de pestana
    void setQuickCheckForTest (bool on, int hover) { setQuickCheck (on); hoverRow = hover; }

private:
    void drawLoudness (juce::Graphics&);
    void drawTruePeak (juce::Graphics&);
    void drawPlr (juce::Graphics&);
    void drawStreaming (juce::Graphics&);
    void drawChannel (juce::Graphics&);
    void updateRoleButtons();
    void drawLed (juce::Graphics&, juce::Rectangle<float>, juce::Colour, const juce::String&);

    struct CheckRow
    {
        juce::String label, value, verdict, why;
        juce::Colour colour;        // Palette::ok / warn / danger, o idle si no se juzga
        bool judged = true;         // false: solo describe (LRA, nivel de un canal)
        bool now = false;           // true: valor de este momento, no de toda la cancion
        int tab = -1;               // pestana donde se mide (1 = Phase), -1 = aqui
    };
    std::vector<CheckRow> buildChecks() const;
    void drawQuickCheck (juce::Graphics&);
    void setQuickCheck (bool on);
    int rowAt (juce::Point<float>) const;

    static juce::String formatLufs (float);
    static juce::String formatTime (double seconds);

public:
    // true si Lyman esta en el master (lo decide el procesador)
    bool showsMaster() const { return master; }
    void refreshRole();                       // desde el timer del editor

private:
    BarSpectrumAnalyzerAudioProcessor& processor;
    LevelMeter&    level;
    TruePeakMeter& truePeak;

    juce::TextButton resetButton { "Reset" };
    juce::TextButton checkButton { "Quick check" };
    bool quickCheck = false;
    int hoverRow = -1;
    juce::Rectangle<float> checkTitle, checkBezel, checkGlass, checkRows, checkInfo;
    juce::TextButton roleAuto { "Auto" }, roleMaster { "Master" }, roleChannel { "Channel" };
    juce::Label roleLabel;

    bool master = true;
    juce::String trackName;

    juce::Rectangle<float> loudArea, tpArea, plrArea, streamArea;

    // Skin 1.7 (vista previa aprobada): displays naranjas, LEDs, ranura y la
    // tabla de plataformas dentro de una visera cromada
    void paintDecor (juce::Graphics&);
    float k = 1.0f;
    juce::Rectangle<float> loudTitle, bigDisplay, intLabel, intSub, marksRow, loudSlot, ticksRow, hintRect, roleLabelArea;
    juce::Rectangle<float> statLabels[4], statDisplays[4];
    juce::Rectangle<float> tpTitle, tpDisplay, clipsDisplay, tpLed, plrTitle, plrDisplay, plrLed, streamTitle, streamBezel, streamGlass;
    juce::Image decor;
    float decorScale = 0.0f;
    bool decorDirty = true, decorMaster = true, decorCheck = false;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MasterView)
};
