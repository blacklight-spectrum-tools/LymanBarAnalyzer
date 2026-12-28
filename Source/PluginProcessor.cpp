#include "PluginProcessor.h"
#include "PluginEditor.h"

BarSpectrumAnalyzerAudioProcessor::BarSpectrumAnalyzerAudioProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "PARAMS", createLayout())
{
    for (auto& b : barLevels)
        b.store (-100.0f);
    for (auto& b : sideLevels)
        b.store (-100.0f);
    for (auto* arr : { &curveMid, &curveSide })
        for (auto& c : *arr)
            c.store (-100.0f);

    linkId = link->add (this);   // Blacklight Link: anotarse en la lista del DAW

    // Bordes de banda espaciados logaritmicamente entre 20 Hz y 20 kHz,
    // igual que un analizador de espectro musical (no lineal).
    const double minF = 20.0, maxF = 20000.0;
    for (int i = 0; i <= numBars; ++i)
    {
        double t = (double) i / (double) numBars;
        bandEdgesHz[(size_t) i] = (float) (minF * std::pow (maxF / minF, t));
    }

    // Bandas graves (borde superior <= lowSplitHz): banco de filtros
    numLowBands = 0;
    while (numLowBands < numBars && bandEdgesHz[(size_t) numLowBands + 1] <= lowSplitHz + 0.5f)
        ++numLowBands;

    setupAnalysis (44100.0);
}

void BarSpectrumAnalyzerAudioProcessor::setupAnalysis (double sampleRate)
{
    currentSampleRate = sampleRate > 0.0 ? sampleRate : 44100.0;

    int order = 11;
    if (currentSampleRate > 130000.0)     order = 13;
    else if (currentSampleRate > 66000.0) order = 12;

    if (fft == nullptr || (1 << order) != fft->getSize())
    {
        fftSize = 1 << order;
        fft     = std::make_unique<juce::dsp::FFT> (order);
        window  = std::make_unique<juce::dsp::WindowingFunction<float>> ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann);
    }

    for (auto* ch : { &midChannel, &sideChannel })
    {
        ch->fifo.assign ((size_t) fftSize, 0.0f);
        ch->data.assign ((size_t) fftSize * 2, 0.0f);
    }
    fifoIndex  = 0;
    blockReady = false;

    lowBank.prepare (currentSampleRate, bandEdgesHz.data(), numLowBands);

    phaseMidPow.fill (0.0f); phaseSidePow.fill (0.0f);
    phaseOnTime.fill (0.0f); phaseOffTime.fill (0.0f);
    for (auto& r : phaseRisk) r.store (false);

    // Curva: FFT 8 veces mas grande que la de las barras. Se calcula cada ~86 ms
    // (cada ~170 ms arriba de 66 kHz): con el promedio no se nota y ahorra CPU.
    const int curveOrder = order + 3;
    if (curveFft == nullptr || (1 << curveOrder) != curveFft->getSize())
    {
        curveFftSize = 1 << curveOrder;
        curveFft     = std::make_unique<juce::dsp::FFT> (curveOrder);
        curveWindow  = std::make_unique<juce::dsp::WindowingFunction<float>> ((size_t) curveFftSize, juce::dsp::WindowingFunction<float>::hann);
    }
    curveEvery = currentSampleRate > 66000.0 ? 4 : 2;

    // Ventana de cada punto de la curva (~1/24 de octava), en divisiones
    const double curveBin = currentSampleRate / (double) curveFftSize;
    peakScratch.reserve ((size_t) curveFftSize / 4);
    numPeaks.store (0);
    const int    lastCurveBin = curveFftSize / 2 - 1;
    for (int p = 0; p < numCurvePoints; ++p)
    {
        const double f = getCurveFrequency (p);
        curveLoBin[(size_t) p] = juce::jlimit (2, lastCurveBin - 1, (int) std::ceil  (f * std::pow (2.0, -1.0 / 48.0) / curveBin));
        curveHiBin[(size_t) p] = juce::jlimit (2, lastCurveBin - 1, (int) std::floor (f * std::pow (2.0,  1.0 / 48.0) / curveBin));
        curvePos[(size_t) p]   = juce::jlimit (2.0, (double) lastCurveBin - 1.0, f / curveBin);
    }
    for (auto& r : curveRing)
        r.assign ((size_t) curveFftSize, 0.0f);
    curveData.assign ((size_t) curveFftSize * 2, 0.0f);
    avgPowerMid.assign  ((size_t) curveFftSize / 2 + 1, 0.0f);
    avgPowerSide.assign ((size_t) curveFftSize / 2 + 1, 0.0f);
    curveWrite = curveFrameCounter = 0;
    curveActive = false;
}

BarSpectrumAnalyzerAudioProcessor::~BarSpectrumAnalyzerAudioProcessor()
{
    link->remove (this);   // primero: que nadie nos lea mientras nos destruimos
}

juce::AudioProcessorValueTreeState::ParameterLayout BarSpectrumAnalyzerAudioProcessor::createLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "referenceDb", 1 }, "Reference (dB)",
        juce::NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f));

    // Inclinacion de la vista (dB por octava, pivote en 1 kHz). Solo cambia
    // como se dibujan las barras, nunca el audio.
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "tilt", 1 }, "Tilt",
        juce::StringArray { "0 dB/oct", "3 dB/oct", "4.5 dB/oct" }, 0));

    // Vista: suma (Mid) o Mid/Side superpuestos
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "view", 1 }, "View",
        juce::StringArray { "Sum", "M/S" }, 0));

    // Estilo de la grafica: barras (por defecto) o curva
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "style", 1 }, "Style",
        juce::StringArray { "Bars", "Curve" }, 0));

    // Promedio de la curva (como el "avg time" de la mayoria de los analizadores). Las barras no se
    // promedian: siguen mostrando los golpes tal cual para decidir.
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "curveSpeed", 1 }, "Curve speed",
        juce::StringArray { "Fast", "Normal", "Slow" }, 1));

    // Rango vertical de la grafica (0 dB arriba)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "range", 1 }, "Range",
        juce::StringArray { "60 dB", "72 dB", "84 dB" }, 0));

    // Peak hold: normal (quieto 1 s y luego cae) o infinito (el maximo de
    // toda la cancion, hasta reiniciar con doble clic o desde el engrane)
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "peakHold", 1 }, "Peak hold",
        juce::StringArray { "Normal", "Infinite" }, 0));

    // Boton de escucha: la UNICA funcion que toca el audio, y solo para
    // escuchar. "Listen" se puede ligar a un pad MIDI (en FL: Link to
    // controller). Nunca se guarda encendido y se apaga solo al exportar.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "listen", 1 }, "Listen", false));
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "listenMode", 1 }, "Listen mode",
        juce::StringArray { "Mono", "Side" }, 0));
    // Techo de la grafica (1.6). 0 dBFS por defecto: se ve el espacio real
    // hasta el clip. Bajarlo (como suelen venir otros analizadores, de -18 hacia abajo)
    // agranda las barras de pistas bajas; la grafica avisa que no es 0 dBFS.
    params.push_back (std::make_unique<juce::AudioParameterChoice> (
        juce::ParameterID { "top", 1 }, "Graph top",
        juce::StringArray { "0 dBFS", "-6 dB", "-12 dB", "-18 dB" }, 0));

    // Pendiente manual (1.7, para expertos): "Custom" en TILT. Valor libre en
    // dB/octava y frecuencia pivote. Solo cambia el dibujo, nunca el audio.
    params.push_back (std::make_unique<juce::AudioParameterBool> (
        juce::ParameterID { "tiltCustom", 1 }, "Tilt custom", false));
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "tiltSlope", 1 }, "Tilt custom slope",
        juce::NormalisableRange<float> (-3.0f, 9.0f, 0.1f), 4.5f,
        juce::AudioParameterFloatAttributes().withLabel ("dB/oct")));
    {
        juce::NormalisableRange<float> pivot (100.0f, 10000.0f, 1.0f);
        pivot.setSkewForCentre (1000.0f);
        params.push_back (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { "tiltPivot", 1 }, "Tilt pivot", pivot, 1000.0f,
            juce::AudioParameterFloatAttributes().withLabel ("Hz")));
    }
    return { params.begin(), params.end() };
}

void BarSpectrumAnalyzerAudioProcessor::prepareToPlay (double sampleRate, int)
{
    // Algunos programas (editores de video) reconfiguran mientras otro hilo aun procesa:
    // el analisis no puede leer los buffers mientras cambian de tamano.
    const juce::SpinLock::ScopedLockType sl (prepareLock);
    setupAnalysis (sampleRate);
    phaseAnalyzer.prepare (sampleRate);
    stereoAnalyzer.prepare (sampleRate);
    levelMeter.prepare (sampleRate);
    truePeak.prepare (sampleRate);

    // Fundido de ~15 ms al prender/apagar la escucha (sin clics)
    listenGain = 0.0f;
    zoneGain = 0.0f; zoneCurLo = zoneCurHi = -1.0f;
    for (auto& f : zoneFilters) f.reset();
    listenStep = (float) (1.0 / (0.015 * sampleRate));
}

void BarSpectrumAnalyzerAudioProcessor::pushSamplesForFFT (float mid, float side)
{
    if (fifoIndex == fftSize)
    {
        if (! blockReady)
        {
            for (auto* ch : { &midChannel, &sideChannel })
            {
                std::fill (ch->data.begin(), ch->data.end(), 0.0f);
                std::copy (ch->fifo.begin(), ch->fifo.end(), ch->data.begin());
            }
            blockReady = true;
        }
        fifoIndex = 0;
    }
    midChannel.fifo[(size_t) fifoIndex]  = mid;
    sideChannel.fifo[(size_t) fifoIndex] = side;
    ++fifoIndex;

    curveRing[0][(size_t) curveWrite] = mid;
    curveRing[1][(size_t) curveWrite] = side;
    if (++curveWrite == curveFftSize)
        curveWrite = 0;
}

float BarSpectrumAnalyzerAudioProcessor::averagingCoefficient (int hopSamples) const
{
    // Constante de tiempo del promedio: Fast 0.25 s, Normal 1 s, Slow 3 s
    static constexpr double tau[] = { 0.25, 1.0, 3.0 };
    const int speed = juce::jlimit (0, 2, (int) std::round (apvts.getRawParameterValue ("curveSpeed")->load()));
    return (float) (1.0 - std::exp (-(double) hopSamples / (tau[speed] * currentSampleRate)));
}

void BarSpectrumAnalyzerAudioProcessor::computeBars (SpectrumChannel& ch, int lowChannel,
                                                     std::array<std::atomic<float>, numBars>& levels)
{
    auto& data = ch.data;
    window->multiplyWithWindowingTable (data.data(), (size_t) fftSize);
    fft->performFrequencyOnlyForwardTransform (data.data());

    const double binWidth = currentSampleRate / (double) fftSize;
    const int    lastBin  = fftSize / 2 - 1;

    // Calibracion: la ventana Hann de JUCE esta normalizada (ganancia 1), asi
    // que un seno de amplitud A da una magnitud A * N / 2. Multiplicando por
    // 2 / N, un seno de 0 dBFS lee 0 dB en su barra.
    const float scale = 2.0f / (float) fftSize;

    // Ataque instantaneo, liberacion mas lenta -> se comporta como un medidor
    // real. (Con ataque suavizado, un kick corto se leia 6-14 dB por debajo
    // de su nivel: la barra caia entre golpes y no alcanzaba a subir.)
    const float attack  = 1.0f;
    const float release = 0.15f;

    for (int barIdx = 0; barIdx < numBars; ++barIdx)
    {
        float db;

        if (barIdx < numLowBands)
        {
            // Graves: banco de filtros (separa bien bandas de pocos Hz)
            db = juce::Decibels::gainToDecibels ((float) lowBank.getAmplitude (barIdx, lowChannel), -100.0f);
        }
        else
        {
            const double loF = bandEdgesHz[(size_t) barIdx];
            const double hiF = bandEdgesHz[(size_t) barIdx + 1];

            // Solo los cajones cuyo centro cae dentro de la banda; si ninguno
            // cae, el mas cercano al centro de la banda.
            int loBin = juce::jlimit (1, lastBin, (int) std::ceil  (loF / binWidth));
            int hiBin = juce::jlimit (1, lastBin, (int) std::floor (hiF / binWidth));
            if (hiBin < loBin)
                loBin = hiBin = juce::jlimit (1, lastBin, (int) std::lround (std::sqrt (loF * hiF) / binWidth));

            int   best = loBin;
            float peak = data[(size_t) loBin];
            for (int bin = loBin + 1; bin <= hiBin; ++bin)
                if (data[(size_t) bin] > peak) { peak = data[(size_t) bin]; best = bin; }

            db = juce::Decibels::gainToDecibels (peak * scale, -100.0f);

            // Interpolacion parabolica (en dB) cuando el maximo es un pico real:
            // corrige la perdida de hasta 1.4 dB cuando el tono cae entre dos
            // cajones. Si el pico verdadero esta fuera de la banda, no se usa.
            if (best > 1 && best < lastBin && db > -100.0f)
            {
                const float a = juce::Decibels::gainToDecibels (data[(size_t) best - 1] * scale, -140.0f);
                const float c = juce::Decibels::gainToDecibels (data[(size_t) best + 1] * scale, -140.0f);
                const float den = a - 2.0f * db + c;
                if (a <= db && c <= db && den < 0.0f)
                {
                    const float pOff = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den);
                    db -= 0.25f * (a - c) * pOff;
                }
            }
        }

        if (lowChannel == 0)
            rawBarDb[(size_t) barIdx] = db;      // sin suavizar (aviso de choque)
        float prev   = levels[(size_t) barIdx].load();
        float coeff  = (db > prev) ? attack : release;
        float smooth = prev + coeff * (db - prev);
        levels[(size_t) barIdx].store (smooth);
    }

}

void BarSpectrumAnalyzerAudioProcessor::updatePhaseRisk()
{
    // En una banda, Mid^2 - Side^2 = L*R: con las dos potencias sale la
    // correlacion de esa zona. Riesgo = correlacion < -0.3 (el mismo rojo de
    // la pestana Phase), sostenido y con energia que de verdad se perderia.
    //  - Promedio por banda de al menos 1 s y de 40 / ancho de banda: las
    //    bandas graves son angostas y necesitan mas tiempo para que el ruido
    //    estereo normal (reverbs, pads) no parezca desfase.
    //  - Prende si el promedio Y la lectura reciente estan en rojo 0.5 s;
    //    apaga si la lectura reciente sale del rojo 1 s (no espera al promedio).
    const float dt = (float) fftSize / (float) currentSampleRate;
    auto pw = [] (float db) { return db <= -99.0f ? 0.0f : std::pow (10.0f, db / 10.0f); };

    float loudest = 0.0f;
    for (int i = 0; i < numBars; ++i)
    {
        const float bw    = juce::jmax (1.0f, bandEdgesHz[(size_t) i + 1] - bandEdgesHz[(size_t) i]);
        const float tau   = juce::jmax (1.0f, 40.0f / bw);
        const float alpha = 1.0f - std::exp (-dt / tau);
        phaseMidPow[(size_t) i]  += alpha * (pw (barLevels[(size_t) i].load())  - phaseMidPow[(size_t) i]);
        phaseSidePow[(size_t) i] += alpha * (pw (sideLevels[(size_t) i].load()) - phaseSidePow[(size_t) i]);
        loudest = juce::jmax (loudest, phaseMidPow[(size_t) i] + phaseSidePow[(size_t) i]);
    }

    for (int i = 0; i < numBars; ++i)
    {
        const float m = phaseMidPow[(size_t) i], s = phaseSidePow[(size_t) i], total = m + s;
        // Con energia: arriba de -50 dB y a menos de 40 dB de la banda mas fuerte
        const bool  energetic = total > 1.0e-5f && total > loudest * 1.0e-4f;
        const float corrAvg = total > 0.0f ? (m - s) / total : 1.0f;

        const float mNow = pw (barLevels[(size_t) i].load()), sNow = pw (sideLevels[(size_t) i].load());
        const float corrNow = mNow + sNow > 0.0f ? (mNow - sNow) / (mNow + sNow) : 1.0f;

        const bool on = phaseRisk[(size_t) i].load();
        if (! on)
        {
            const bool red = energetic && corrAvg < PhaseAnalyzer::dangerBelow && corrNow < PhaseAnalyzer::dangerBelow;
            phaseOnTime[(size_t) i] = red ? phaseOnTime[(size_t) i] + dt : 0.0f;
            if (phaseOnTime[(size_t) i] >= 0.5f) { phaseRisk[(size_t) i].store (true); phaseOffTime[(size_t) i] = 0.0f; }
        }
        else
        {
            const bool clear = ! energetic || corrNow > PhaseAnalyzer::dangerBelow + 0.1f;
            phaseOffTime[(size_t) i] = clear ? phaseOffTime[(size_t) i] + dt : 0.0f;
            if (phaseOffTime[(size_t) i] >= 1.0f)
            {
                phaseRisk[(size_t) i].store (false);
                phaseOnTime[(size_t) i] = 0.0f;
                // Que el promedio viejo no lo vuelva a prender
                phaseMidPow[(size_t) i]  = mNow;
                phaseSidePow[(size_t) i] = sNow;
            }
        }
    }
}

void BarSpectrumAnalyzerAudioProcessor::computeCurveSpectrum (bool restart)
{
    // restart: la curva estaba apagada -> se arranca con el cuadro actual
    // en vez de mezclar con un promedio viejo.
    const float alpha = restart ? 1.0f : averagingCoefficient (fftSize * curveEvery);

    for (int c = 0; c < 2; ++c)
    {
        // La historia del anillo en orden (la muestra mas vieja primero), sin
        // su promedio (el DC no debe colarse en los graves de la curva)
        const auto& ring = curveRing[(size_t) c];
        const int older = curveFftSize - curveWrite;
        std::copy (ring.begin() + curveWrite, ring.end(), curveData.begin());
        std::copy (ring.begin(), ring.begin() + curveWrite, curveData.begin() + older);
        double mean = 0.0;
        for (int i = 0; i < curveFftSize; ++i)
            mean += curveData[(size_t) i];
        mean /= (double) curveFftSize;
        for (int i = 0; i < curveFftSize; ++i)
            curveData[(size_t) i] -= (float) mean;
        std::fill (curveData.begin() + curveFftSize, curveData.end(), 0.0f);

        curveWindow->multiplyWithWindowingTable (curveData.data(), (size_t) curveFftSize);
        curveFft->performFrequencyOnlyForwardTransform (curveData.data());

        auto& avgPower = c == 0 ? avgPowerMid : avgPowerSide;
        for (int bin = 0; bin <= curveFftSize / 2; ++bin)
        {
            float& avg = avgPower[(size_t) bin];
            const float pw = curveData[(size_t) bin] * curveData[(size_t) bin];
            avg += alpha * (pw - avg);
            if (avg < 1.0e-20f) avg = 0.0f;
        }

        computeCurve (avgPower, c == 0 ? curveMid : curveSide);
        if (c == 0)
            updatePeaks (avgPower);
    }
}

void BarSpectrumAnalyzerAudioProcessor::updatePeaks (const std::vector<float>& avgPower)
{
    // Picos del espectro promediado (Mid): maximo local dentro de ~1/24 de
    // octava y que sobresalga al menos 3 dB de lo que lo rodea (~1/6 oct).
    // La frecuencia se afina con la parabola en dB de las tres divisiones
    // (con ventana Hann el error es de centesimas de division: unos cents
    // en el sub). El nivel usa la misma calibracion que la curva.
    const double binHz  = currentSampleRate / (double) curveFftSize;
    const int    last   = curveFftSize / 2 - 2;
    const int    kLo    = juce::jmax (2, (int) std::ceil (18.0 / binHz));
    const int    kHi    = juce::jmin (last, (int) (20000.0 / binHz));
    const float  scale2 = (2.0f / (float) curveFftSize) * (2.0f / (float) curveFftSize);
    auto dbOf = [&] (int k) { return 10.0f * std::log10 (juce::jmax (1.0e-10f, avgPower[(size_t) k] * scale2)); };

    peakScratch.clear();
    for (int k = kLo; k <= kHi; ++k)
    {
        const float pk = avgPower[(size_t) k];
        if (pk <= avgPower[(size_t) k - 1] || pk < avgPower[(size_t) k + 1])
            continue;

        const int w = juce::jmax (1, (int) std::lround (k * 0.029));        // ~1/24 oct
        bool isMax = true;
        for (int j = juce::jmax (1, k - w); j <= juce::jmin (last + 1, k + w) && isMax; ++j)
            if (avgPower[(size_t) j] > pk) isMax = false;
        if (! isMax)
            continue;

        const float b = dbOf (k);
        if (b < -90.0f)
            continue;

        const int r = juce::jmax (3, (int) std::lround (k * 0.12));        // ~1/6 oct
        float lowest = b;
        for (int j = juce::jmax (1, k - r); j <= juce::jmin (last + 1, k + r); ++j)
            lowest = juce::jmin (lowest, dbOf (j));
        if (b - lowest < 3.0f)
            continue;

        const float a = dbOf (k - 1), c = dbOf (k + 1), den = a - 2.0f * b + c;
        float off = 0.0f, level = b;
        if (den < 0.0f)
        {
            off   = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den);
            level = b - 0.25f * (a - c) * off;
        }
        peakScratch.emplace_back (level, (float) (((double) k + off) * binHz));
    }

    // Los mas fuertes, luego ordenados por frecuencia
    if ((int) peakScratch.size() > maxPeaks)
    {
        std::nth_element (peakScratch.begin(), peakScratch.begin() + maxPeaks, peakScratch.end(),
                          [] (const auto& x, const auto& y) { return x.first > y.first; });
        peakScratch.resize ((size_t) maxPeaks);
    }
    std::sort (peakScratch.begin(), peakScratch.end(), [] (const auto& x, const auto& y) { return x.second < y.second; });

    const int n = (int) peakScratch.size();
    for (int i = 0; i < n; ++i)
    {
        peakHz[(size_t) i].store (peakScratch[(size_t) i].second);
        peakDb[(size_t) i].store (peakScratch[(size_t) i].first);
    }
    numPeaks.store (n);
}

void BarSpectrumAnalyzerAudioProcessor::computeCurve (const std::vector<float>& avgPower,
                                                      std::array<std::atomic<float>, numCurvePoints>& curve)
{
    // Cada punto toma el maximo del espectro promediado en una ventana del
    // ancho de un punto (~1/24 de octava), con interpolacion parabolica para
    // que un tono entre dos divisiones lea su nivel real. Si la ventana es
    // mas angosta que una division (graves), se evalua la parabola que pasa
    // por las tres divisiones mas cercanas.
    // Calibracion: igual que las barras, un seno de X dBFS lee X dB.
    const int    lastBin  = curveFftSize / 2 - 1;
    const float  scale2   = (2.0f / (float) curveFftSize) * (2.0f / (float) curveFftSize);
    auto dbOf = [&] (int k) { return 10.0f * std::log10 (juce::jmax (1.0e-10f, avgPower[(size_t) k] * scale2)); };

    for (int p = 0; p < numCurvePoints; ++p)
    {
        const int b0 = curveLoBin[(size_t) p], b1 = curveHiBin[(size_t) p];
        float db;

        if (b1 >= b0)
        {
            int best = b0;
            for (int bin = b0 + 1; bin <= b1; ++bin)
                if (avgPower[(size_t) bin] > avgPower[(size_t) best]) best = bin;

            db = dbOf (best);
            const float a = dbOf (best - 1), c = dbOf (best + 1), den = a - 2.0f * db + c;
            if (a <= db && c <= db && den < 0.0f)
            {
                const float off = juce::jlimit (-0.5f, 0.5f, 0.5f * (a - c) / den);
                db -= 0.25f * (a - c) * off;
            }
        }
        else
        {
            // Entre dos divisiones: linea recta en dB, y cerca de un maximo
            // la parabola de ese maximo (asi el pico de una nota queda en su
            // frecuencia y nivel reales, sin inventar picos al lado).
            const double pos = curvePos[(size_t) p];
            const int    k0  = juce::jlimit (2, lastBin - 2, (int) std::floor (pos));
            const float  y0 = dbOf (k0), y1 = dbOf (k0 + 1);
            db = y0 + (y1 - y0) * (float) (pos - k0);

            for (int m : { k0, k0 + 1 })
            {
                const float a = dbOf (m - 1), b = dbOf (m), c = dbOf (m + 1), den = a - 2.0f * b + c;
                if (a <= b && c <= b && den < 0.0f)
                {
                    const float d = (float) (pos - m);
                    db = juce::jmax (db, b + 0.5f * d * (c - a) + 0.5f * d * d * den);
                }
            }
        }

        curve[(size_t) p].store (juce::jmax (-100.0f, db));
    }
}

void BarSpectrumAnalyzerAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int numCh      = buffer.getNumChannels();
    const int numSamples = buffer.getNumSamples();

    if (numCh == 0)
        return;

    // Si justo se esta reconfigurando, este bloque pasa intacto y sin medir (nunca espera)
    const juce::SpinLock::ScopedTryLockType ready (prepareLock);
    if (! ready.isLocked())
        return;

    // Standalone (1.7): un microfono mono suele entrar solo por un canal y el
    // otro queda en silencio. Asi Fase lo veria "todo a un lado" y la suma
    // saldria 6 dB baja. Si un canal esta mudo y el otro tiene senal por un
    // rato, se copia el que suena al mudo (aqui no hay salida de audio).
    if (wrapperType == wrapperType_Standalone && numCh >= 2)
        fixMonoInput (buffer);

    // Con una sola entrada (mono) L y R son el mismo canal.
    const float* left  = buffer.getReadPointer (0);
    const float* right = buffer.getReadPointer (numCh > 1 ? 1 : 0);
    const int    chans = numCh > 1 ? 2 : 1;

    // Si otro plugin manda NaN o infinito, un solo sample asi dejaria los
    // medidores trabados para siempre (los promedios se vuelven NaN). Esos
    // samples se analizan como silencio, en una copia: el audio no se toca.
    bool finite = true;
    for (int s = 0; s < numSamples && finite; ++s)
        finite = std::isfinite (left[s]) && std::isfinite (right[s]);

    // Posicion de la cancion al inicio del bloque (solo con play): para el
    // aviso de choque, que compara dos canales en el mismo instante
    juce::int64 songPos = -1;
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (pos->getIsPlaying())
                if (auto ts = pos->getTimeInSamples())
                    songPos = *ts;

    if (finite)
    {
        analyse (left, right, chans, numSamples);
    }
    else
    {
        constexpr int chunk = 256;
        float cl[chunk], cr[chunk];
        for (int start = 0; start < numSamples; start += chunk)
        {
            const int n = juce::jmin (chunk, numSamples - start);
            for (int i = 0; i < n; ++i)
            {
                const float l = left[start + i], r = right[start + i];
                cl[i] = std::isfinite (l) ? l : 0.0f;
                cr[i] = std::isfinite (r) ? r : 0.0f;
            }
            analyse (cl, cr, chans, n);
        }
    }

    if (songPos >= 0)
        pushHistory (songPos + numSamples);

    // El analisis siempre mide la senal tal como entro. El audio sale igual,
    // salvo mientras el boton de escucha esta presionado (Mono o Side), y
    // nunca al exportar: en render offline la senal pasa intacta.
    const bool wantListen = apvts.getRawParameterValue ("listen")->load() > 0.5f && ! isNonRealtime();
    const bool wantSide   = apvts.getRawParameterValue ("listenMode")->load() > 0.5f;
    if (isNonRealtime())
        listenGain = 0.0f;
    if (listenGain <= 0.0f)
        listenSide = wantSide;          // el modo solo cambia con la escucha apagada
    // Si cambian Mono <-> Side mientras se escucha: baja, cambia y vuelve a subir
    const float target = (wantListen && wantSide == listenSide) ? 1.0f : 0.0f;

    if (numCh >= 2 && (listenGain > 0.0f || wantListen))
    {
        const bool side = listenSide;
        float* l = buffer.getWritePointer (0);
        float* r = buffer.getWritePointer (1);
        for (int s = 0; s < numSamples; ++s)
        {
            listenGain = target > listenGain ? juce::jmin (target, listenGain + listenStep)
                                             : juce::jmax (target, listenGain - listenStep);
            // Mono = Mid: (L+R)/2 en las dos bocinas. Side: (L-R)/2 en las dos.
            const float mono = side ? 0.5f * (l[s] - r[s]) : 0.5f * (l[s] + r[s]);
            l[s] += listenGain * (mono - l[s]);
            r[s] += listenGain * (mono - r[s]);
        }
    }

    // Escucha de zona (momentanea, nunca al exportar). Va despues de Mono/Side:
    // se puede oir, por ejemplo, la zona Growl en mono.
    const bool wantZone = zoneOn.load() && ! isNonRealtime();
    if (isNonRealtime())
        zoneGain = 0.0f;
    if (wantZone || zoneGain > 0.0f)
    {
        const float nyq = (float) currentSampleRate * 0.5f;
        const float lo  = juce::jlimit (20.0f, nyq * 0.8f, zoneLo.load());
        const float hi  = juce::jlimit (lo * 1.05f, nyq * 0.95f, zoneHi.load());
        // Al barrer, los cortes se deslizan (en escala de octavas) en vez de
        // brincar, para que no truene
        auto glide = [] (float cur, float goal) { return cur < 0.0f ? goal : std::exp2 (std::log2 (cur) + 0.35f * (std::log2 (goal) - std::log2 (cur))); };
        const float newLo = glide (zoneCurLo, lo), newHi = glide (zoneCurHi, hi);
        if (std::abs (newLo - zoneCurLo) > 0.01f || std::abs (newHi - zoneCurHi) > 0.01f)
            designZoneFilters (newLo, newHi);

        const int zoneChans = juce::jmin (2, numCh);
        const float zoneTarget = wantZone ? 1.0f : 0.0f;
        for (int s = 0; s < numSamples; ++s)
        {
            zoneGain = zoneTarget > zoneGain ? juce::jmin (zoneTarget, zoneGain + listenStep)
                                             : juce::jmax (zoneTarget, zoneGain - listenStep);
            for (int c = 0; c < zoneChans; ++c)
            {
                float* d = buffer.getWritePointer (c);
                float y = d[s];
                for (auto& f : zoneFilters)
                    y = f.process (y, c);
                d[s] += zoneGain * (y - d[s]);
            }
        }
        if (! wantZone && zoneGain <= 0.0f)
        {
            for (auto& f : zoneFilters) f.reset();
            zoneCurLo = zoneCurHi = -1.0f;
        }
    }
    zoneSounding.store (zoneGain > 0.0f);

    // Standalone (1.7): Lyman solo mide. La entrada suele ser un microfono o
    // un cable virtual; sacarla por las bocinas haria retroalimentacion.
    if (wrapperType == wrapperType_Standalone)
        buffer.clear();
}

void BarSpectrumAnalyzerAudioProcessor::fixMonoInput (juce::AudioBuffer<float>& buffer)
{
    const int n = buffer.getNumSamples();
    const float pl = buffer.getMagnitude (0, 0, n);
    const float pr = buffer.getMagnitude (1, 0, n);

    // "Mudo": debajo de -80 dBFS (ruido de una entrada sin conectar) y 40 dB
    // por debajo del otro canal, que debe pasar de -60 dBFS
    const float quiet = 1.0e-4f, loud = 1.0e-3f;
    const int want = (pr < quiet && pl > loud && pl > 100.0f * pr) ? 1
                   : (pl < quiet && pr > loud && pr > 100.0f * pl) ? 2 : 0;

    // Con histeresis de ~0.3 s para no brincar en cada bloque. Cuando los dos
    // canales quedan en silencio (una pausa) se conserva el modo anterior.
    const bool bothQuiet = pl < loud && pr < loud;
    if (want == monoInput || (bothQuiet && want == 0))
        monoPending = 0;
    else if ((monoPending += n) > (int) (0.3 * getSampleRate()))
    {
        monoInput = want;
        monoPending = 0;
    }

    if (monoInput == 1)      buffer.copyFrom (1, 0, buffer, 0, 0, n);
    else if (monoInput == 2) buffer.copyFrom (0, 0, buffer, 1, 0, n);
}

void BarSpectrumAnalyzerAudioProcessor::designZoneFilters (float lo, float hi)
{
    zoneCurLo = lo;
    zoneCurHi = hi;
    const double fs = currentSampleRate;
    auto design = [fs] (Biquad& f, double hz, bool highPass, bool bypass)
    {
        if (bypass) { f.b0 = 1; f.b1 = f.b2 = f.a1 = f.a2 = 0; return; }
        const double w0 = juce::MathConstants<double>::twoPi * hz / fs;
        const double cs = std::cos (w0), alpha = std::sin (w0) / (2.0 * 0.7071067811865476);
        const double a0 = 1.0 + alpha;
        const double b0 = highPass ? (1.0 + cs) * 0.5 : (1.0 - cs) * 0.5;
        const double b1 = highPass ? -(1.0 + cs) : (1.0 - cs);
        f.b0 = (float) (b0 / a0);  f.b1 = (float) (b1 / a0);  f.b2 = (float) (b0 / a0);
        f.a1 = (float) (-2.0 * cs / a0);  f.a2 = (float) ((1.0 - alpha) / a0);
    };
    const bool noHp = lo <= 20.5f, noLp = hi >= 19900.0f || hi >= (float) fs * 0.45f;
    design (zoneFilters[0], lo, true,  noHp);
    design (zoneFilters[1], lo, true,  noHp);
    design (zoneFilters[2], hi, false, noLp);
    design (zoneFilters[3], hi, false, noLp);
}

void BarSpectrumAnalyzerAudioProcessor::analyse (const float* left, const float* right, int numChannels, int numSamples)
{
    for (int s = 0; s < numSamples; ++s)
    {
        const float mid  = 0.5f * (left[s] + right[s]);
        const float side = 0.5f * (left[s] - right[s]);
        pushSamplesForFFT (mid, side);
        lowBank.process (mid, side);
    }

    if (blockReady)
    {
        computeBars (midChannel, 0, barLevels);
        computeBars (sideChannel, 1, sideLevels);
        updatePhaseRisk();
        blockReady = false;

        // La curva solo se calcula si hay una ventana abierta en estilo Curve
        const bool wantCurve = (editorsOpen.load() > 0
                                && apvts.getRawParameterValue ("style")->load() > 0.5f)
                            || juce::Time::currentTimeMillis() - ghostCurveWantedMs.load() < 1500;
        if (wantCurve && ++curveFrameCounter >= curveEvery)
        {
            curveFrameCounter = 0;
            computeCurveSpectrum (! curveActive);
            curveActive = true;
        }
        else if (! wantCurve)
        {
            curveActive = false;
        }
    }

    phaseAnalyzer.process (left, right, numSamples);
    stereoAnalyzer.process (left, right, numSamples);

    const float* chans[2] = { left, right };
    levelMeter.process (chans, numChannels, numSamples);
    truePeak.process (chans, numChannels, numSamples);
}

juce::AudioProcessorEditor* BarSpectrumAnalyzerAudioProcessor::createEditor()
{
    return new BarSpectrumAnalyzerAudioProcessorEditor (*this);
}

void BarSpectrumAnalyzerAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();

    // La escucha nunca se guarda encendida: al abrir el proyecto suena normal
    for (auto child : state)
        if (child.getProperty ("id").toString() == "listen")
            child.setProperty ("value", 0.0f, nullptr);

    std::unique_ptr<juce::XmlElement> xml (state.createXml());
    copyXmlToBinary (*xml, destData);
}

void BarSpectrumAnalyzerAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml (getXmlFromBinary (data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName (apvts.state.getType()))
        apvts.replaceState (juce::ValueTree::fromXml (*xml));

    if (auto* listen = apvts.getParameter ("listen"))
        listen->setValueNotifyingHost (0.0f);
}

// Requerido por JUCE para instanciar el plugin
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BarSpectrumAnalyzerAudioProcessor();
}

//==============================================================================
// En que pista esta Lyman

void BarSpectrumAnalyzerAudioProcessor::updateTrackProperties (const TrackProperties& properties)
{
    const juce::ScopedLock sl (trackLock);
    trackName = properties.name.value_or (juce::String()).trim();
}

juce::String BarSpectrumAnalyzerAudioProcessor::getTrackName() const
{
    const juce::ScopedLock sl (trackLock);
    return trackName;
}

int BarSpectrumAnalyzerAudioProcessor::getTrackRole() const
{
    return juce::jlimit ((int) roleAuto, (int) roleChannel, (int) apvts.state.getProperty ("trackRole", (int) roleAuto));
}

void BarSpectrumAnalyzerAudioProcessor::setTrackRole (int role)
{
    apvts.state.setProperty ("trackRole", juce::jlimit ((int) roleAuto, (int) roleChannel, role), nullptr);
}

bool BarSpectrumAnalyzerAudioProcessor::looksLikeMaster (const juce::String& name)
{
    // Nombres del canal principal en los DAWs mas comunes
    const auto n = name.trim().toLowerCase();
    for (auto* m : { "master", "main", "stereo out", "main out", "master bus", "mix bus", "2-bus", "2 bus" })
        if (n == m)
            return true;
    return n.startsWith ("master ");
}

bool BarSpectrumAnalyzerAudioProcessor::isOnMaster() const
{
    switch (getTrackRole())
    {
        case roleMaster:  return true;
        case roleChannel: return false;
        default: break;
    }

    // Automatico: si el DAW no manda nombre, se asume master (como antes)
    const auto name = getTrackName();
    return name.isEmpty() || looksLikeMaster (name);
}

// --- Blacklight Link ---------------------------------------------------------
juce::String BarSpectrumAnalyzerAudioProcessor::getLinkName() const
{
    const auto t = getTrackName();
    return t.isNotEmpty() ? t : "Lyman " + juce::String (linkId);
}

std::vector<BarSpectrumAnalyzerAudioProcessor::LinkPeer> BarSpectrumAnalyzerAudioProcessor::getLinkPeers() const
{
    std::vector<LinkPeer> out;
    const juce::ScopedLock sl (link->lock);
    for (const auto& e : link->entries)
        if (e.processor != this)
            out.push_back ({ e.id, e.processor->getLinkName() });
    return out;
}

void BarSpectrumAnalyzerAudioProcessor::pushHistory (juce::int64 t)
{
    // Un cuadro cada ~10 ms (bloques chicos no llenan la historia de mas).
    // Si la cancion brinco hacia atras (loop, otra posicion) se graba igual.
    const juce::int64 step = (juce::int64) (getSampleRate() > 0.0 ? getSampleRate() * 0.01 : 480.0);
    if (histLastT >= 0 && t > histLastT && t - histLastT < step)
        return;
    histLastT = t;
    const int w = histWrite.load (std::memory_order_relaxed);
    auto& f = hist[(size_t) (w % histFrames)];
    f.t = t;
    // Nivel rapido: en graves la energia del filtro desde el cuadro anterior;
    // arriba, la ultima FFT sin la caida lenta de las barras
    for (int i = 0; i < numBars; ++i)
        f.db[(size_t) i] = i < numLowBands ? juce::Decibels::gainToDecibels ((float) lowBank.takeRmsAmplitude (i, 0), -100.0f)
                                           : rawBarDb[(size_t) i];
    histWrite.store (w + 1, std::memory_order_release);
}

juce::int64 BarSpectrumAnalyzerAudioProcessor::latestHistoryTime() const noexcept
{
    const int w = histWrite.load (std::memory_order_acquire);
    return w > 0 ? hist[(size_t) ((w - 1) % histFrames)].t : -1;
}

void BarSpectrumAnalyzerAudioProcessor::copyHistory (std::vector<HistFrame>& out, juce::int64 fromT, juce::int64 toT) const
{
    out.clear();
    const int w = histWrite.load (std::memory_order_acquire);
    const int first = juce::jmax (0, w - histFrames + 64);   // los mas viejos se pueden estar sobreescribiendo
    for (int i = first; i < w; ++i)
    {
        const auto& f = hist[(size_t) (i % histFrames)];
        if (f.t >= fromT && f.t <= toT)
            out.push_back (f);
    }
    std::sort (out.begin(), out.end(), [] (const HistFrame& a, const HistFrame& b) { return a.t < b.t; });
}

bool BarSpectrumAnalyzerAudioProcessor::copyGhostHistory (int id, std::vector<HistFrame>& out, juce::int64 fromT, juce::int64 toT) const
{
    const juce::ScopedLock sl (link->lock);
    for (const auto& e : link->entries)
        if (e.id == id && e.processor != this)
        {
            e.processor->copyHistory (out, fromT, toT);
            return true;
        }
    out.clear();
    return false;
}

bool BarSpectrumAnalyzerAudioProcessor::readGhost (int id, float* bars, float* curve, juce::String* name) const
{
    const juce::ScopedLock sl (link->lock);
    for (const auto& e : link->entries)
    {
        if (e.id != id || e.processor == this)
            continue;
        auto* p = e.processor;
        for (int i = 0; i < numBars; ++i)
            bars[i] = p->getBarLevelDb (i);
        if (curve != nullptr)
        {
            p->ghostCurveWantedMs.store (juce::Time::currentTimeMillis());
            for (int i = 0; i < numCurvePoints; ++i)
                curve[i] = p->getCurveDb (i, false);
        }
        if (name != nullptr)
            *name = p->getLinkName();
        return true;
    }
    return false;
}
