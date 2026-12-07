#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_dsp/juce_dsp.h>

// Ajustes del stutter (todo lo que el usuario controla).
struct StutterSettings
{
    int    repeats      = 4;      // 2, 4 u 8
    double noteFraction = 0.25;   // fraccion de negra por repeticion: 1/16 = 0.25
    float  fadeIn       = 0.5f;   // 0..1 : cuanto sube el volumen de la 1a a la ultima repeticion
    int    panMode      = 0;      // 0 = off, 1 = ping-pong, 2 = rampa L->R
    float  panWidth     = 0.7f;   // 0..1
    bool   phone        = false;  // filtro tipo telefono
    bool   chorus       = false;
    bool   backverb     = false;  // reverb invertida
    double bpm          = 120.0;
    double sampleRate   = 44100.0;
};

namespace StutterEngine
{
    inline float repeatGain (int i, int n, float fade)
    {
        const float t = n > 1 ? (float) i / (float) (n - 1) : 1.0f;
        return juce::jmax (0.05f, 1.0f - fade * (1.0f - t));
    }

    inline float repeatPan (int i, int n, int mode, float width)
    {
        if (mode == 1) return ((i % 2) == 0 ? -1.0f : 1.0f) * width;
        if (mode == 2) return n > 1 ? (-1.0f + 2.0f * (float) i / (float) (n - 1)) * width : 0.0f;
        return 0.0f;
    }

    int stepSamples (const StutterSettings& s);

    // [N repeticiones del inicio de la palabra, clavadas en la rejilla] + [palabra completa]. Estereo.
    juce::AudioBuffer<float> render (const juce::AudioBuffer<float>& word, const StutterSettings& s);
}
