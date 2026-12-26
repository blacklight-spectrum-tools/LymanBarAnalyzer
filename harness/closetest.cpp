// Prueba de cierre (Windows): crea Lyman con audio corriendo en otro hilo, abre su ventana,
// la cierra y destruye todo, anotando cada paso. Si un paso tarda mas de 20 s, avisa en
// cual se quedo y sale con error. Solo para la rama de depuracion; no va en el plugin.
#include <JuceHeader.h>
#include "../Source/PluginProcessor.h"
#include <atomic>
#include <thread>
#include <cstdio>

static std::atomic<int> stepNo { 0 };
static std::atomic<juce::int64> stepAt { 0 };
static char stepName[256] = "inicio";

static void step (const char* name)
{
    std::snprintf (stepName, sizeof (stepName), "%s", name);
    stepAt.store (juce::Time::currentTimeMillis());
    ++stepNo;
    std::printf ("[%6lld ms] paso %d: %s\n", (long long) (juce::Time::getMillisecondCounter()), stepNo.load(), name);
    std::fflush (stdout);
}

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

struct AudioThread
{
    explicit AudioThread (juce::AudioProcessor& p) : proc (p) { t = std::thread ([this] { run(); }); }
    ~AudioThread() { stop(); }
    void stop() { if (t.joinable()) { running = false; t.join(); } }
    void run()
    {
        juce::AudioBuffer<float> b (2, 512); juce::MidiBuffer m; juce::Random r (7); double ph = 0;
        while (running)
        {
            for (int i = 0; i < 512; ++i)
            {
                const float x = 0.3f * (float) std::sin (ph) + 0.05f * (r.nextFloat() * 2.0f - 1.0f);
                ph += 2.0 * juce::MathConstants<double>::pi * 55.0 / 48000.0;
                b.setSample (0, i, x); b.setSample (1, i, x * 0.9f);
            }
            proc.processBlock (b, m);
            std::this_thread::sleep_for (std::chrono::milliseconds (10));
        }
    }
    juce::AudioProcessor& proc;
    std::atomic<bool> running { true };
    std::thread t;
};

struct Win : public juce::DocumentWindow
{
    Win() : juce::DocumentWindow ("Lyman close test", juce::Colours::black, juce::DocumentWindow::closeButton) {}
    void closeButtonPressed() override {}
};

static void scenario (const char* title, bool twoInstances, bool deleteWindowWithEditor)
{
    std::printf ("\n=== %s ===\n", title); std::fflush (stdout);
    step ("crear procesador(es)");
    auto a = std::make_unique<BarSpectrumAnalyzerAudioProcessor>();
    std::unique_ptr<BarSpectrumAnalyzerAudioProcessor> b;
    a->prepareToPlay (48000.0, 512);
    { juce::AudioProcessor::TrackProperties tp; tp.name = juce::String ("Master"); a->updateTrackProperties (tp); }
    if (twoInstances)
    {
        b = std::make_unique<BarSpectrumAnalyzerAudioProcessor>();
        b->prepareToPlay (48000.0, 512);
        juce::AudioProcessor::TrackProperties tp; tp.name = juce::String ("Bass"); b->updateTrackProperties (tp);
    }
    step ("arrancar audio");
    auto audioA = std::make_unique<AudioThread> (*a);
    std::unique_ptr<AudioThread> audioB;
    if (b) audioB = std::make_unique<AudioThread> (*b);

    step ("crear editor y ventana");
    auto win = std::make_unique<Win>();
    auto* ed = a->createEditorIfNeeded();
    win->setContentNonOwned (ed, true);
    win->setVisible (true);
    win->addToDesktop();
    pump (1500);

    step ("cambiar tamano (chico y normal)");
    ed->setSize (640, 420); pump (300);
    ed->setSize (845, 555); pump (300);

    step ("editor de 1x1 (como si el DAW lo encogiera al cerrar)");
    ed->setBounds (0, 0, 1, 1); win->setSize (1, 1); ed->repaint(); pump (400);
    { juce::Image im (juce::Image::ARGB, 4, 4, true); juce::Graphics g (im); ed->setBounds (0, 0, 2, 2); ed->paintEntireComponent (g, true); }
    step ("editor de 0x0");
    ed->setBounds (0, 0, 0, 0); pump (300);
    ed->setSize (845, 555); pump (300);
    step ("ventana minimizada / tamano casi cero");
    win->setMinimised (true); pump (300);
    win->setMinimised (false); pump (300);

    if (deleteWindowWithEditor)
    {
        step ("borrar ventana con el editor adentro");
        win->clearContentComponent();
        win.reset();
        step ("borrar editor (ya sin ventana)");
        a->editorBeingDeleted (ed);
        delete ed;
    }
    else
    {
        step ("quitar editor de la ventana (como la X del DAW)");
        win->clearContentComponent();
        step ("borrar editor");
        a->editorBeingDeleted (ed);
        delete ed;
        step ("borrar ventana");
        win.reset();
    }
    pump (500);

    step ("parar audio");
    audioA.reset(); audioB.reset();
    step ("borrar procesador(es)");
    b.reset();
    a.reset();
    pump (200);
    step ("listo");
}

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    std::atomic<bool> done { false };
    std::thread watchdog ([&]
    {
        int last = -1; juce::int64 since = juce::Time::currentTimeMillis();
        while (! done)
        {
            std::this_thread::sleep_for (std::chrono::milliseconds (250));
            if (stepNo.load() != last) { last = stepNo.load(); since = juce::Time::currentTimeMillis(); continue; }
            if (juce::Time::currentTimeMillis() - since > 20000)
            {
                std::printf ("\n*** COLGADO: lleva mas de 20 s en el paso %d: %s ***\n", last, stepName);
                std::fflush (stdout);
                std::_Exit (3);
            }
        }
    });

    scenario ("Un Lyman, quitar editor y luego ventana", false, false);
    scenario ("Un Lyman, borrar ventana con el editor", false, true);
    scenario ("Dos Lymans (Ghost), quitar editor", true, false);

    done = true;
    watchdog.join();
    std::printf ("\nTODO BIEN: no se colgo en ningun paso.\n");
    return 0;
}
