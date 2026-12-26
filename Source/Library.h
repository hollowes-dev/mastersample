#pragma once
#include "Prompt.h"

namespace ms
{
/** Um sample gerado. O original fica guardado para poder ser refeito em qualquer andamento. */
struct Item : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Item>;
    juce::String id, text, category, service;
    Request request;             // andamento, compasso, tom e tamanho pedidos
    Analysis analysis;
    juce::int64 created = 0;
    bool favourite = false;
    juce::StringArray usedFiles;  // já arrastados para uma DAW: nunca apagar

    // Só em memória
    enum class State { ready, generating, failed };
    State state = State::ready;
    juce::String error;
    std::vector<float> peaks;     // forma de onda da versão atual
};

class Library
{
public:
    explicit Library (juce::File root);
    juce::File root() const { return folder; }

    std::vector<Item::Ptr> loadAll() const;
    bool add (Item&, const juce::MemoryBlock& original);
    bool addAudio (Item&, const Audio& original);
    bool save (const Item&) const;
    void remove (const Item&) const;                 // manda para a Lixeira
    bool loadOriginal (const Item&, Audio&) const;

    /** Arquivo WAV da versão neste andamento; cria se ainda não existir. */
    juce::File fileFor (const Item&, double bpm) const;
    void removeStaleFiles (const Item&, const juce::File& keep) const;

private:
    juce::File data (const Item& i, const char* ext) const { return folder.getChildFile (".dados").getChildFile (i.id + ext); }
    juce::String stem (const Item&) const;
    juce::File folder;
};
}
