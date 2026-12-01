#pragma once
#include <array>

// Un pico de la curva: frecuencia exacta (interpolada) y nivel calibrado en dB.
struct SpectrumPeak { float hz = 0.0f, db = -100.0f; };
static constexpr int maxSpectrumPeaks = 64;
using SpectrumPeaks = std::array<SpectrumPeak, maxSpectrumPeaks>;
