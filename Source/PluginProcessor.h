#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_audio_utils/juce_audio_utils.h>
#include "Library.h"
#include "Provider.h"

namespace ms
{
/** Versão de um sample já ajustada ao andamento da sessão, pronta para tocar. */
struct Playable : public juce::ReferenceCountedObject
{
    using Ptr = juce::ReferenceCountedObjectPtr<Playable>;
    juce::String itemId;
    Audio audio;
    Kind kind = Kind::loop;
    double bpm = 120, quarters = 16;     // tamanho em semínimas da sessão
};

struct Settings
{
    Service service = Service::stableAudio;
    juce::String falKey, elevenKey;
    juce::File folder;
    juce::String keyFor (Service s) const { return s == Service::elevenLabs ? elevenKey : falKey; }
};

class Processor : public juce::AudioProcessor, public juce::ChangeBroadcaster, private juce::Timer
{
public:
    explicit Processor (const juce::File& settingsFile = {});
    ~Processor() override;

    //== O que a sessão informa ================================================
    enum class Source { manual, host, midiClock };
    Meter meter() const;
    Source source() const           { return (Source) sourceType.load(); }
    bool hostPlaying() const        { return playing; }
    double ppq() const              { return ppqNow; }
    void setManual (Meter);          // só vale quando nenhuma DAW informa o andamento
    juce::String hostName() const;

    //== Samples ===============================================================
    const std::vector<Item::Ptr>& items() const { return all; }
    void refreshLibrary();
    /** Devolve um texto de erro, ou vazio se os pedidos saíram. */
    juce::String generate (Request, int variations);
    void makeSyncTest();
    void togglePlay (const juce::String& id);
    void stopAll();
    bool isArmed (const juce::String& id) const { return id == selectedId && preview; }
    juce::String selected() const   { return selectedId; }
    void select (const juce::String& id);
    float playPosition() const      { return position; }
    juce::File fileForDrag (const juce::String& id);   // cria na hora se for preciso
    void markDragged (const juce::String& id, const juce::File&);
    void setFavourite (const juce::String& id, bool);
    void remove (const juce::String& id);
    Item::Ptr find (const juce::String& id) const;
    int pending() const;

    Settings settings;
    void saveSettings();
    Provider provider;               // endereços dos serviços (os testes trocam)
    juce::AudioProcessorValueTreeState params;

    //== AudioProcessor ========================================================
    void prepareToPlay (double, int) override;
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;
    bool isBusesLayoutSupported (const BusesLayout& l) const override
    {
        return l.getMainOutputChannelSet() == juce::AudioChannelSet::stereo()
            || l.getMainOutputChannelSet() == juce::AudioChannelSet::mono();
    }
    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Master Sample"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return "Master Sample"; }
    void changeProgramName (int, const juce::String&) override {}
    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

private:
    void timerCallback() override;
    void readSession (const juce::MidiBuffer&, int numSamples);
    void renderSelected();
    static Playable::Ptr render (const Library&, const Item&, double sessionBpm, double rate);
    void install (Playable::Ptr);
    void store (Item::Ptr, juce::String error);
    template <typename Fn> void later (Fn fn);

    juce::File settingsPath;
    std::unique_ptr<Library> library;
    std::vector<Item::Ptr> all;
    juce::String selectedId;
    double renderedBpm = 0, renderedRate = 0, seenBpm = 0;
    int stableTicks = 0;
    std::shared_ptr<Cancel> cancel = std::make_shared<Cancel>();

    // Sessão
    std::atomic<double> bpm { 120.0 }, ppqNow { 0.0 }, manualBpm { 120.0 };
    std::atomic<int> num { 4 }, den { 4 }, manualNum { 4 }, manualDen { 4 }, sourceType { 0 };
    std::atomic<bool> playing { false };
    double clockPpq = 0, clockSamples = 0, clockBpm = 0;
    juce::int64 clockCount = 0, silentSamples = 0;
    std::vector<double> clockTimes;
    double sampleClock = 0;
    bool clockRunning = false;

    // Áudio
    juce::SpinLock playLock;
    Playable::Ptr current;
    std::vector<Playable::Ptr> retired;   // soltos fora da thread de áudio
    std::atomic<bool> preview { false }, freeRun { false }, trigger { false };
    std::atomic<float> position { 0.0f };
    double loopPos = 0;
    bool wasSounding = false;
    std::array<bool, 128> held {};
    int heldCount = 0;
    float last[2] { 0, 0 }, declick[2] { 0, 0 };
    struct Voice { bool on = false; double pos = 0, rate = 1; float gain = 1; };
    std::array<Voice, 16> voices;
    std::atomic<float>* volume = nullptr;
    juce::SmoothedValue<float> gain;

    juce::ThreadPool pool { 3 };
    JUCE_DECLARE_WEAK_REFERENCEABLE (Processor)
};
}
