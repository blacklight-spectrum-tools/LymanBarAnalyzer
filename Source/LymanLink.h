#pragma once
#include <JuceHeader.h>
#include <vector>
#include <array>

class BarSpectrumAnalyzerAudioProcessor;

/** Un cuadro de la historia corta de barras (aviso de choque, 1.7):
    posicion de la cancion en samples y nivel de cada barra en dB. */
struct LymanHistFrame { juce::int64 t = -1; std::array<float, 28> db {}; };

/**
    Blacklight Link (1.6): lista de las instancias de Lyman abiertas en el
    mismo DAW, para que una pueda mostrar el espectro de otra como fantasma.

    Vive mientras exista al menos una instancia (SharedResourcePointer). Solo
    funciona entre plugins del mismo proceso: si el DAW abre un Lyman en un
    proceso aparte (p. ej. "puenteado" en FL), ese no aparece en la lista.

    Todo se lee bajo el mismo candado con el que una instancia se da de baja,
    asi nadie lee una instancia que se esta destruyendo.
*/
struct LymanLink
{
    struct Entry { int id; BarSpectrumAnalyzerAudioProcessor* processor; };

    juce::CriticalSection lock;
    std::vector<Entry> entries;
    int nextId = 1;

    int add (BarSpectrumAnalyzerAudioProcessor* p)
    {
        const juce::ScopedLock sl (lock);
        entries.push_back ({ nextId, p });
        return nextId++;
    }

    void remove (BarSpectrumAnalyzerAudioProcessor* p)
    {
        const juce::ScopedLock sl (lock);
        entries.erase (std::remove_if (entries.begin(), entries.end(),
                                       [p] (const Entry& e) { return e.processor == p; }),
                       entries.end());
    }
};
