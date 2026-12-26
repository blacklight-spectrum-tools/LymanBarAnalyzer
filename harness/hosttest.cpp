// Prueba como DAW (Windows): carga el VST3 de Lyman desde su archivo, abre la ventana, la
// cierra, quita el plugin y descarga la DLL, anotando cada paso. Asi se prueba lo que la
// prueba de cierre normal no ve: lo que pasa cuando el DAW suelta la DLL.
#include <JuceHeader.h>
#include <atomic>
#include <thread>
#include <cstdio>

static std::atomic<int> stepNo { 0 };
static char stepName[256] = "inicio";
static void step (const char* name)
{
    std::snprintf (stepName, sizeof (stepName), "%s", name);
    ++stepNo;
    std::printf ("[%6u ms] paso %d: %s\n", juce::Time::getMillisecondCounter(), stepNo.load(), name);
    std::fflush (stdout);
}
static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct Win : public juce::DocumentWindow
{
    Win() : juce::DocumentWindow ("host test", juce::Colours::black, juce::DocumentWindow::closeButton) {}
    void closeButtonPressed() override {}
};

int main (int argc, char** argv)
{
    if (argc < 2) { std::printf ("uso: LymanHostTest <ruta al .vst3>\n"); return 2; }
    std::thread ([]
    {
        int last = -1; auto since = juce::Time::getMillisecondCounter();
        for (;;)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (250));
            if (stepNo.load() != last) { last = stepNo.load(); since = juce::Time::getMillisecondCounter(); continue; }
            if (juce::Time::getMillisecondCounter() - since > 30000)
            {
                std::printf ("\n*** COLGADO: lleva mas de 30 s en el paso %d: %s ***\n", last, stepName);
                std::fflush (stdout);
                std::_Exit (3);
            }
        }
    }).detach();

    {
        juce::ScopedJuceInitialiser_GUI gui;
        step ("buscar el plugin en el archivo");
        juce::VST3PluginFormat fmt;
        juce::OwnedArray<juce::PluginDescription> types;
        fmt.findAllTypesForFile (types, juce::String (argv[1]));
        if (types.isEmpty()) { std::printf ("no se encontro el plugin\n"); return 2; }

        for (int round = 1; round <= 2; ++round)
        {
            std::printf ("\n=== Vuelta %d ===\n", round); std::fflush (stdout);
            step ("crear instancia");
            juce::String err;
            auto inst = fmt.createInstanceFromDescription (*types[0], 48000.0, 512, err);
            if (inst == nullptr) { std::printf ("error: %s\n", err.toRawUTF8()); return 2; }
            inst->prepareToPlay (48000.0, 512);

            std::atomic<bool> run { true };
            std::thread audio ([&]
            {
                juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; double ph = 0;
                while (run)
                {
                    for (int i = 0; i < 512; ++i) { float x = 0.3f * (float) std::sin (ph); ph += 0.0072; b.setSample (0, i, x); b.setSample (1, i, x); }
                    inst->processBlock (b, m);
                    std::this_thread::sleep_for (std::chrono::milliseconds (10));
                }
            });

            step ("abrir la ventana del plugin");
            auto win = std::make_unique<Win>();
            auto* ed = inst->createEditorIfNeeded();
            win->setContentNonOwned (ed, true);
            win->setVisible (true);
            win->addToDesktop();
            pump (2500);

            step ("cerrar la ventana (X)");
            win->clearContentComponent();
            inst->editorBeingDeleted (ed);
            delete ed;
            win.reset();
            pump (800);

            step ("quitar el plugin del rack");
            run = false; audio.join();
            inst->releaseResources();
            inst.reset();
            pump (800);
        }
        step ("cerrar el host (suelta la DLL)");
    }
    step ("listo, sin colgarse");
    std::printf ("\nTODO BIEN\n"); std::fflush (stdout);
    return 0;
}
