#pragma once
#include "Prompt.h"

namespace ms
{
enum class Service { stableAudio = 0, elevenLabs = 1 };

struct Reply
{
    bool ok = false;
    juce::MemoryBlock data;
    juce::String error;       // texto pronto para mostrar
    juce::int64 seed = 0;
};

/** Permite interromper a conexão de fora (por exemplo, quando o plugin é removido da pista). */
class Cancel
{
public:
    void cancel()
    {
        const juce::ScopedLock l (lock);
        stopped = true;
        if (active != nullptr) active->cancel();
    }
    bool isStopped() const { return stopped; }
    bool attach (juce::WebInputStream* s)
    {
        const juce::ScopedLock l (lock);
        active = s;
        return ! stopped;
    }
private:
    juce::CriticalSection lock;
    std::atomic<bool> stopped { false };
    juce::WebInputStream* active = nullptr;
};

struct Provider
{
    Service service = Service::stableAudio;
    juce::String apiKey;
    juce::String falBase = "https://fal.run", elevenBase = "https://api.elevenlabs.io";   // trocados só nos testes

    double maxSeconds() const { return service == Service::elevenLabs ? 30.0 : 120.0; }
    /** Bloqueia até a resposta chegar; chamar fora da thread de áudio e da de interface. */
    Reply generate (const Request&, Cancel&) const;
};
juce::String explainError (int status, const juce::String& body, Service);
}
