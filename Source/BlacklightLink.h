#pragma once
// ============================================================================
// Blacklight Link — buzon compartido entre los plugins de Blacklight Spectrum Tools
// (Lyman, Planck y los que vengan). Version 1 (dic 2026).
//
// El Link de Lyman 1.6 (LymanLink.h) solo ve instancias del MISMO plugin: Planck
// es otro .vst3 y no puede verlo. Este buzon es un archivo pequeno mapeado en
// memoria en la carpeta temporal del usuario; todos los plugins de la marca lo
// abren y cada instancia escribe en su propia ranura. Funciona entre plugins
// distintos, entre ventanas de la app independiente y entre procesos (DAWs que
// abren plugins por separado).
//
//  - Sin bloqueos: cada ranura se escribe con un contador (seqlock) y se lee
//    copiando y comprobando que nadie la cambio a la mitad.
//  - Cada dueno da un "latido" cada ~0.5 s; una ranura sin latido por 5 s se
//    considera abandonada (p. ej. el DAW se cerro de golpe) y se reutiliza.
//  - Nada sale de la computadora: no hay red.
//
// Mismo archivo en todos los repos (copiar tal cual). Si cambia el formato,
// subir kVersion y el nombre del archivo, para que versiones viejas no lean
// datos que no entienden.
// ============================================================================
#include <JuceHeader.h>
#include <atomic>
#include <cstring>
#include <cstdint>

namespace blacklight::link
{
static constexpr std::uint32_t kMagic    = 0x4B4C4231u;   // "1BLK"
static constexpr std::uint32_t kVersion  = 1;
static constexpr int           kSlots    = 32;
static constexpr int           kPoints   = 128;           // curva: puntos log de 20 Hz a 20 kHz
static constexpr juce::int64   kStaleMs  = 5000;

static constexpr std::uint32_t productId (char a, char b, char c, char d)
{
    return ((std::uint32_t) (unsigned char) a << 24) | ((std::uint32_t) (unsigned char) b << 16)
         | ((std::uint32_t) (unsigned char) c << 8)  |  (std::uint32_t) (unsigned char) d;
}
static constexpr std::uint32_t kLyman  = productId ('L', 'y', 'm', 'n');
static constexpr std::uint32_t kPlanck = productId ('P', 'l', 'n', 'k');

enum Flags : std::uint32_t
{
    hasCurve = 1u << 0,   // curveDb es valida
    bypassed = 1u << 1,   // el plugin esta apagado (su cambio no suena)
};

/** Frecuencia del punto k de la curva (log de 20 Hz a 20 kHz). */
inline float pointHz (int k) { return 20.0f * std::pow (1000.0f, (float) k / (float) (kPoints - 1)); }

/** Lo que se publica de cada instancia (copia plana, sin atomicos). */
struct Snapshot
{
    std::uint32_t product = 0, instance = 0, flags = 0, reserved = 0;
    juce::int64 lastEditMs = 0;            // ultima vez que el usuario movio algo
    char track[64] {};                     // nombre de la pista que manda el DAW (UTF-8)
    float curveDb[kPoints] {};             // cambio que hace el plugin, en dB, por frecuencia

    juce::String trackName() const { return juce::String::fromUTF8 (track, (int) strnlen (track, sizeof (track))); }
};

struct Slot
{
    std::atomic<std::uint32_t> state;      // 0 libre, 1 ocupada
    std::atomic<std::uint32_t> seq;        // par = estable, impar = escribiendo
    std::atomic<juce::int64>   heartbeatMs;
    std::uint32_t pad = 0;
    Snapshot data;
};

struct Header
{
    std::uint32_t magic, version, slots, slotSize;
};

static_assert (std::atomic<std::uint32_t>::is_always_lock_free, "atomic u32 debe ser libre de candados");
static_assert (std::atomic<juce::int64>::is_always_lock_free,   "atomic i64 debe ser libre de candados");

static constexpr size_t kHeaderBytes = 64;
static constexpr size_t kFileBytes   = kHeaderBytes + sizeof (Slot) * (size_t) kSlots;

inline juce::int64 nowMs() { return juce::Time::currentTimeMillis(); }

/** El archivo mapeado. Uno por proceso (SharedResourcePointer) y por plugin. */
class Bus
{
public:
    Bus()  { tryOpen(); }

    /** Abre el buzon si aun no esta abierto (reintenta en silencio). */
    bool tryOpen()
    {
        if (map != nullptr) return true;
        const auto f = file();
        if (! f.existsAsFile()) f.create();
        if (f.getSize() < (juce::int64) kFileBytes)
        {
            juce::FileOutputStream os (f);
            if (os.openedOk())
            {
                os.setPosition (f.getSize());
                juce::HeapBlock<char> zeros ((size_t) kFileBytes, true);
                const auto missing = (size_t) ((juce::int64) kFileBytes - f.getSize());
                if (missing > 0 && missing <= kFileBytes) os.write (zeros.get(), missing);
                os.flush();
            }
        }
        if (f.getSize() < (juce::int64) kFileBytes) return false;

        auto m = std::make_unique<juce::MemoryMappedFile> (f, juce::Range<juce::int64> (0, (juce::int64) kFileBytes),
                                                           juce::MemoryMappedFile::readWrite, false);
        if (m->getData() == nullptr || m->getSize() < kFileBytes) return false;

        auto* h = static_cast<Header*> (m->getData());
        if (h->magic != kMagic)          // archivo nuevo (todo en cero): se marca con el formato
        {
            h->version = kVersion; h->slots = (std::uint32_t) kSlots; h->slotSize = (std::uint32_t) sizeof (Slot);
            h->magic = kMagic;
        }
        if (h->version != kVersion || h->slots != (std::uint32_t) kSlots || h->slotSize != (std::uint32_t) sizeof (Slot))
            return false;                // otro formato: no se toca
        map = std::move (m);
        return true;
    }

    bool isOpen() const { return map != nullptr; }

    Slot* slot (int i) const
    {
        if (map == nullptr || i < 0 || i >= kSlots) return nullptr;
        return reinterpret_cast<Slot*> (static_cast<char*> (map->getData()) + kHeaderBytes) + i;
    }

    static juce::File file()
    {
        return juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("BlacklightLink-v1.bin");
    }

    /** Lectura consistente de una ranura (false si esta libre, vieja o cambiando). */
    bool read (int i, Snapshot& out, juce::int64 now) const
    {
        auto* s = slot (i);
        if (s == nullptr || s->state.load (std::memory_order_acquire) != 1) return false;
        if (now - s->heartbeatMs.load (std::memory_order_acquire) > kStaleMs) return false;
        for (int tries = 0; tries < 4; ++tries)
        {
            const auto a = s->seq.load (std::memory_order_acquire);
            if (a & 1u) continue;
            std::memcpy (&out, &s->data, sizeof (Snapshot));
            std::atomic_thread_fence (std::memory_order_acquire);
            if (s->seq.load (std::memory_order_relaxed) == a) return true;
        }
        return false;
    }

private:
    std::unique_ptr<juce::MemoryMappedFile> map;
};

/** La ranura de UNA instancia de plugin: publica sus datos y da el latido. */
class Publisher : private juce::Timer
{
public:
    explicit Publisher (std::uint32_t product) : productCode (product)
    {
        instanceId = (std::uint32_t) juce::Random::getSystemRandom().nextInt() | 1u;
        tick();
        startTimer (500);
    }
    ~Publisher() override { stopTimer(); release(); }

    void setTrackName (const juce::String& name)
    {
        const juce::ScopedLock sl (lock);
        pending.track[0] = 0;
        name.copyToUTF8 (pending.track, sizeof (pending.track));
        pending.track[sizeof (pending.track) - 1] = 0;
        push();
    }

    /** Curva de cambio en dB (cualquier cantidad de puntos log de 20 Hz a 20 kHz). */
    void setCurve (const float* db, int numPoints, bool isBypassed, bool userEdit)
    {
        const juce::ScopedLock sl (lock);
        for (int k = 0; k < kPoints; ++k)
        {
            const float pos = (float) k * (float) (numPoints - 1) / (float) (kPoints - 1);
            const int   i0  = juce::jlimit (0, numPoints - 1, (int) pos);
            const int   i1  = juce::jmin (numPoints - 1, i0 + 1);
            const float t   = pos - (float) i0;
            pending.curveDb[k] = db[i0] * (1.0f - t) + db[i1] * t;
        }
        pending.flags = hasCurve | (isBypassed ? bypassed : 0u);
        if (userEdit) pending.lastEditMs = nowMs();
        push();
    }

    std::uint32_t instance() const { return instanceId; }

    /** Encender o apagar la publicacion (ajuste del usuario). Apagado: suelta su ranura
        y no vuelve a escribir en el buzon hasta que se encienda otra vez. */
    void setEnabled (bool on)
    {
        if (on == enabled.load()) return;
        enabled = on;
        if (on) tick(); else release();
    }
    bool isEnabled() const { return enabled.load(); }

    /** Latido (lo llama el timer cada 0.5 s; publico para pruebas sin loop de mensajes). */
    void tick()
    {
        const juce::ScopedLock sl (lock);
        if (! enabled.load()) return;
        if (! bus->isOpen() && ! bus->tryOpen()) return;
        if (index < 0) { claim(); push(); return; }
        if (auto* s = bus->slot (index))
        {
            // Si otra instancia nos gano la ranura (p. ej. nos creyo muertos), buscamos otra
            if (s->data.instance != instanceId && (s->seq.load() & 1u) == 0) { index = -1; claim(); push(); return; }
            s->heartbeatMs.store (nowMs(), std::memory_order_release);
        }
    }

private:
    void timerCallback() override { tick(); }

    void claim()
    {
        const auto now = nowMs();
        for (int i = 0; i < kSlots && index < 0; ++i)
        {
            auto* s = bus->slot (i);
            if (s == nullptr) return;
            std::uint32_t freeState = 0;
            bool got = s->state.compare_exchange_strong (freeState, 1u);
            if (! got)
            {
                auto hb = s->heartbeatMs.load();
                got = (now - hb > kStaleMs) && s->heartbeatMs.compare_exchange_strong (hb, now);
            }
            if (got)
            {
                // Si el dueno anterior murio a media escritura (DAW cerrado a la fuerza), el contador
                // quedo impar y nadie podria leer esta ranura: se deja par otra vez
                auto q = s->seq.load();
                if (q & 1u) s->seq.store (q + 1);
                s->heartbeatMs.store (now); index = i;
            }
        }
    }

    void push()   // con lock tomado
    {
        if (! bus->isOpen() || index < 0) return;
        auto* s = bus->slot (index);
        if (s == nullptr) return;
        pending.product = productCode; pending.instance = instanceId;
        const auto q = s->seq.load (std::memory_order_relaxed) & ~1u;     // siempre desde un valor par
        s->seq.store (q + 1, std::memory_order_relaxed);          // impar: escribiendo
        std::atomic_thread_fence (std::memory_order_release);
        std::memcpy (&s->data, &pending, sizeof (Snapshot));
        s->seq.store (q + 2, std::memory_order_release);          // par: listo
        s->heartbeatMs.store (nowMs(), std::memory_order_release);
    }

    void release()
    {
        const juce::ScopedLock sl (lock);
        if (auto* s = bus->slot (index))
            if (s->data.instance == instanceId)
                s->state.store (0, std::memory_order_release);
        index = -1;
    }

    juce::SharedResourcePointer<Bus> bus;
    juce::CriticalSection lock;
    Snapshot pending;
    std::uint32_t productCode, instanceId;
    int index = -1;
    std::atomic<bool> enabled { true };
};
} // namespace blacklight::link
