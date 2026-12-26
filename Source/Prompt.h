#pragma once
#include "Dsp.h"

namespace ms
{
struct Request
{
    juce::String text;               // o que o usuário escreveu
    Kind kind = Kind::loop;
    Meter meter;
    int bars = 4;
    int key = 0;                     // 0 = livre, 1..12 = Dó..Si
    bool minor = false;
};

juce::String keyName (int key, bool minor);        // "Lá menor"
juce::String shortKey (int key, bool minor);       // "Am"
juce::String stripAccents (juce::String);
juce::String toEnglish (const juce::String&);      // os modelos entendem melhor em inglês
juce::String categoryOf (const juce::String& english);
juce::String buildPrompt (const Request&);
juce::String negativePrompt (const Request&);
/** Duração a pedir à IA: o trecho e uma sobra para achar a cabeça do compasso. */
double secondsToAsk (const Request&, double maxSeconds);
double loopSeconds (const Request&);
}
