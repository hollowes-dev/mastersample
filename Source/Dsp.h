#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <juce_audio_formats/juce_audio_formats.h>
#include <juce_dsp/juce_dsp.h>

namespace ms
{
enum class Kind { loop = 0, oneShot = 1, effect = 2 };

/** Andamento e compasso. O bpm é sempre em semínimas por minuto, como a DAW informa. */
struct Meter
{
    double bpm = 120.0;
    int num = 4, den = 4;

    bool compound() const        { return den == 8 && num % 3 == 0; }
    double quartersPerBar() const { return num * 4.0 / den; }
    double quartersPerPulse() const { return compound() ? 1.5 : 4.0 / den; }   // o tempo que o músico conta
    double secondsPerQuarter() const { return 60.0 / bpm; }
    double pulseBpm() const      { return bpm / quartersPerPulse(); }
};

/** O que a análise descobriu no áudio que a IA devolveu. */
struct Analysis
{
    double sourceBpm = 0;     // andamento real, em semínimas
    double startSeconds = 0;  // onde fica a cabeça do compasso
    double confidence = 0;    // 0 = sem pulso claro (pads, ambiências)
};

struct Audio
{
    juce::AudioBuffer<float> buffer;
    double sampleRate = 44100.0;
    double seconds() const { return buffer.getNumSamples() / sampleRate; }
};

Analysis analyse (const Audio&, Kind, Meter requested);

/** Corta, estica e emenda o áudio para ocupar exatamente `bars` compassos no andamento pedido. */
Audio fitToSession (const Audio& source, const Analysis&, Kind, Meter target, int bars, double outRate);

/** Dobra ou divide o andamento por 2 até ficar perto do original, para o loop não ser esticado demais. */
double foldedBpm (double sourceBpm, double sessionBpm);
std::vector<float> wavePeaks (const juce::AudioBuffer<float>&, int points);

Audio resampled (const Audio&, double newRate);
Audio stretched (const Audio&, double lengthRatio);
/** Loop de bateria sintetizado aqui mesmo, sem IA, para conferir a sincronia. */
Audio makeTestLoop (Meter, int bars, double sampleRate);

bool loadAudio (const juce::File&, Audio&);
bool loadAudio (const juce::MemoryBlock&, Audio&);
bool writeWav (const juce::File&, const Audio&, Kind, Meter, int bars);
int exactLoopSamples (Meter, int bars, double sampleRate);
}
