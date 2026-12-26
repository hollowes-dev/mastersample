#include "PluginProcessor.h"
#include "PluginEditor.h"
#if ! JUCE_WINDOWS
 #include <sys/stat.h>
#endif

namespace ms
{
using juce::String;

static juce::File defaultSettingsFile()
{
    auto base = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    base = base.getChildFile ("Application Support");
   #endif
    return base.getChildFile ("Master Sample").getChildFile ("ajustes.json");
}

Processor::Processor (const juce::File& f)
    : AudioProcessor (BusesProperties().withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      params (*this, nullptr, "ms", { std::make_unique<juce::AudioParameterFloat> (juce::ParameterID { "volume", 1 }, "Volume",
                                          juce::NormalisableRange<float> (-48.0f, 6.0f, 0.1f, 2.2f), 0.0f,
                                          juce::AudioParameterFloatAttributes().withLabel ("dB")) }),
      settingsPath (f == juce::File() ? defaultSettingsFile() : f)
{
    volume = params.getRawParameterValue ("volume");
    clockTimes.reserve (256);

    const auto v = juce::JSON::parse (settingsPath);
    settings.service = (Service) juce::jlimit (0, 1, (int) v.getProperty ("service", 0));
    settings.falKey = v.getProperty ("falKey", "").toString();
    settings.elevenKey = v.getProperty ("elevenKey", "").toString();
    const auto path = v.getProperty ("folder", "").toString();
    settings.folder = juce::File::isAbsolutePath (path) ? juce::File (path)
                    : juce::File::getSpecialLocation (juce::File::userMusicDirectory).getChildFile ("Master Sample");
    library = std::make_unique<Library> (settings.folder);
    juce::WeakReference<Processor> prime (this);        // cria a referência aqui, na thread principal
    startTimer (100);
}

Processor::~Processor()
{
    stopTimer();
    cancel->cancel();
    pool.removeAllJobs (true, 10000);
}

void Processor::saveSettings()
{
    auto* o = new juce::DynamicObject();
    juce::var v (o);
    o->setProperty ("service", (int) settings.service);
    o->setProperty ("falKey", settings.falKey);
    o->setProperty ("elevenKey", settings.elevenKey);
    o->setProperty ("folder", settings.folder.getFullPathName());
    settingsPath.getParentDirectory().createDirectory();
    if (! settingsPath.existsAsFile()) settingsPath.create();
   #if ! JUCE_WINDOWS
    ::chmod (settingsPath.getFullPathName().toRawUTF8(), 0600);   // as chaves só abrem no seu usuário
   #endif
    {
        juce::FileOutputStream out (settingsPath);
        if (out.openedOk()) { out.setPosition (0); out.truncate(); out << juce::JSON::toString (v); }
    }
    if (library->root() != settings.folder)
    {
        library = std::make_unique<Library> (settings.folder);
        refreshLibrary();
    }
    sendChangeMessage();
}

template <typename Fn> void Processor::later (Fn fn)
{
    juce::MessageManager::callAsync ([weak = juce::WeakReference<Processor> (this), fn]
    {
        if (auto* p = weak.get()) fn (*p);
    });
}

//==============================================================================
Meter Processor::meter() const
{
    Meter m;
    m.bpm = juce::jlimit (20.0, 400.0, bpm.load());
    m.num = juce::jmax (1, num.load());
    m.den = juce::jmax (1, den.load());
    return m;
}

void Processor::setManual (Meter m)
{
    manualBpm = juce::jlimit (20.0, 400.0, m.bpm);
    manualNum = m.num;
    manualDen = m.den;
    if (source() == Source::manual) { bpm = manualBpm.load(); num = m.num; den = m.den; }
    if (source() == Source::midiClock) { num = m.num; den = m.den; }
}

String Processor::hostName() const
{
    if (wrapperType == wrapperType_Standalone || wrapperType == wrapperType_Undefined) return {};
    juce::PluginHostType h;
    if (h.isLogic()) return "Logic Pro";
    if (h.isReaper()) return "Reaper";
    if (h.isProTools()) return "Pro Tools";
    const String d (h.getHostDescription());
    return d == "Unknown" ? "DAW" : d;
}

//==============================================================================
Item::Ptr Processor::find (const String& id) const
{
    for (auto& i : all) if (i->id == id) return i;
    return {};
}

int Processor::pending() const
{
    int n = 0;
    for (auto& i : all) n += i->state == Item::State::generating;
    return n;
}

void Processor::refreshLibrary()
{
    auto fresh = library->loadAll();
    // Mantém o que ainda está sendo gerado ou falhou, que só existe na memória
    std::vector<Item::Ptr> merged;
    for (auto& i : all) if (i->state != Item::State::ready) merged.push_back (i);
    for (auto& i : fresh) merged.push_back (i);
    all = std::move (merged);
    sendChangeMessage();
}

static Item::Ptr newItem (const Request& r, const String& service)
{
    static std::atomic<int> order { 0 };
    Item::Ptr i = new Item();
    i->id = juce::Uuid().toString();
    i->text = r.text;
    i->request = r;
    i->category = categoryOf (toEnglish (r.text));
    i->service = service;
    i->created = juce::Time::currentTimeMillis() + (order++ % 50);
    return i;
}

String Processor::generate (Request r, int variations)
{
    r.text = r.text.trim();
    if (r.text.isEmpty()) return String::fromUTF8 ("Escreva o som que você quer, por exemplo: levada de samba com pandeiro.");
    if (settings.keyFor (settings.service).isEmpty())
        return String::fromUTF8 ("Falta a chave da IA. Cole em Ajustes para começar a gerar.");

    Provider p = provider;
    p.service = settings.service;
    p.apiKey = settings.keyFor (settings.service);
    const double maxLoop = p.maxSeconds();
    if (r.kind != Kind::oneShot && loopSeconds (r) > maxLoop)
        return String::fromUTF8 ("Trecho longo demais para este serviço: o máximo é ") + String ((int) maxLoop) + String::fromUTF8 (" segundos. Diminua os compassos.");

    for (int n = 0; n < variations; ++n)
    {
        auto item = newItem (r, p.service == Service::elevenLabs ? "ElevenLabs" : "Stable Audio");
        item->state = Item::State::generating;
        all.insert (all.begin() + n, item);

        auto work = std::make_shared<Item> (*item);     // a thread mexe numa cópia
        pool.addJob ([this, work, p, r, c = cancel, lib = *library]() mutable
        {
            auto reply = p.generate (r, *c);
            if (c->isStopped()) return;
            String error = reply.error;
            Audio audio;
            if (reply.ok)
            {
                if (! loadAudio (reply.data, audio) || audio.seconds() < 0.05)
                    error = String::fromUTF8 ("O áudio que a IA devolveu não pôde ser lido. Tente de novo.");
                else if (audio.buffer.getMagnitude (0, audio.buffer.getNumSamples()) < 0.001f)
                    error = String::fromUTF8 ("A IA devolveu silêncio. Tente descrever o som com outras palavras.");
                else
                {
                    work->analysis = analyse (audio, r.kind, r.meter);
                    work->peaks = wavePeaks (fitToSession (audio, work->analysis, r.kind, r.meter, r.bars, 44100).buffer, 300);
                    if (! lib.add (*work, reply.data))
                        error = String::fromUTF8 ("Não consegui gravar na pasta de samples. Confira o espaço em disco e a pasta em Ajustes.");
                }
            }
            later ([work, error] (Processor& self) { self.store (new Item (*work), error); });
        });
    }
    sendChangeMessage();
    return {};
}

void Processor::store (Item::Ptr done, String error)
{
    for (auto& i : all)
        if (i->id == done->id)
        {
            done->state = error.isEmpty() ? Item::State::ready : Item::State::failed;
            done->error = error;
            i = done;
            break;
        }
    // Se nada estiver tocando, o primeiro que chega já fica escolhido
    if (error.isEmpty() && ! preview) select (done->id);
    sendChangeMessage();
}

void Processor::makeSyncTest()
{
    Request r;
    r.text = String::fromUTF8 ("Teste de sincronia bateria");
    r.meter = meter();
    r.bars = 2;
    auto item = newItem (r, String::fromUTF8 ("Feito no app, sem IA"));
    const auto audio = makeTestLoop (r.meter, r.bars, 44100);
    item->analysis.sourceBpm = r.meter.bpm;
    item->analysis.confidence = 1;
    item->peaks = wavePeaks (audio.buffer, 300);
    if (library->addAudio (*item, audio))
    {
        all.insert (all.begin(), item);
        togglePlay (item->id);
    }
    sendChangeMessage();
}

//==============================================================================
Playable::Ptr Processor::render (const Library& lib, const Item& i, double sessionBpm, double rate)
{
    Audio original;
    if (! lib.loadOriginal (i, original)) return {};
    Meter m = i.request.meter;
    m.bpm = i.request.kind == Kind::loop ? foldedBpm (i.analysis.sourceBpm, sessionBpm) : sessionBpm;

    Playable::Ptr p = new Playable();
    p->itemId = i.id;
    p->kind = i.request.kind;
    p->bpm = sessionBpm;
    p->quarters = i.request.bars * m.quartersPerBar() * sessionBpm / m.bpm;
    p->audio = fitToSession (original, i.analysis, i.request.kind, m, i.request.bars, rate);

    const auto file = lib.fileFor (i, sessionBpm);
    if (! file.existsAsFile())
    {
        Meter tag = m;
        writeWav (file, p->audio, i.request.kind, tag, i.request.bars);
        lib.removeStaleFiles (i, file);
    }
    return p;
}

void Processor::renderSelected()
{
    auto item = find (selectedId);
    if (item == nullptr || item->state != Item::State::ready) return;
    const double b = meter().bpm, sr = getSampleRate() > 0 ? getSampleRate() : 44100.0;
    renderedBpm = b;
    renderedRate = sr;
    auto copy = std::make_shared<Item> (*item);
    pool.addJob ([this, copy, b, sr, lib = *library]
    {
        auto p = render (lib, *copy, b, sr);
        later ([p, id = copy->id, b, sr] (Processor& self)
        {
            if (self.selectedId != id || self.renderedBpm != b || self.renderedRate != sr) return;   // já mudou de novo
            if (p != nullptr) self.install (p);
            self.sendChangeMessage();
        });
    });
}

void Processor::install (Playable::Ptr p)
{
    const juce::SpinLock::ScopedLockType l (playLock);
    if (current != nullptr) retired.push_back (current);
    current = p;
}

void Processor::select (const String& id)
{
    if (id == selectedId && renderedBpm > 0) return;
    preview = false;
    selectedId = id;
    install ({});
    renderSelected();
    sendChangeMessage();
}

void Processor::togglePlay (const String& id)
{
    auto item = find (id);
    if (item == nullptr || item->state != Item::State::ready) return;
    const bool loop = item->request.kind == Kind::loop;
    if (isArmed (id) && loop) { stopAll(); return; }

    select (id);
    freeRun = ! playing;
    preview = loop;
    if (! loop) trigger = true;
    sendChangeMessage();
}

void Processor::stopAll()
{
    preview = false;
    freeRun = false;
    trigger = false;
    sendChangeMessage();
}

juce::File Processor::fileForDrag (const String& id)
{
    auto item = find (id);
    if (item == nullptr || item->state != Item::State::ready) return {};
    const double b = meter().bpm;
    auto f = library->fileFor (*item, b);
    if (! f.existsAsFile()) render (*library, *item, b, getSampleRate() > 0 ? getSampleRate() : 44100.0);
    return f.existsAsFile() ? f : juce::File();
}

void Processor::markDragged (const String& id, const juce::File& f)
{
    if (auto i = find (id))
        if (i->usedFiles.addIfNotAlreadyThere (f.getFileName())) library->save (*i);
}

void Processor::setFavourite (const String& id, bool on)
{
    if (auto i = find (id)) { i->favourite = on; library->save (*i); sendChangeMessage(); }
}

void Processor::remove (const String& id)
{
    auto i = find (id);
    if (i == nullptr || i->state == Item::State::generating) return;
    if (id == selectedId) { stopAll(); selectedId = {}; install ({}); }
    if (i->state == Item::State::ready) library->remove (*i);
    all.erase (std::remove (all.begin(), all.end(), i), all.end());
    sendChangeMessage();
}

void Processor::timerCallback()
{
    // Libera áudio antigo fora da thread de áudio
    std::vector<Playable::Ptr> old;
    {
        const juce::SpinLock::ScopedLockType l (playLock);
        old.swap (retired);
    }

    // O andamento mudou? Espera firmar e refaz o sample escolhido
    const double b = meter().bpm;
    if (std::abs (b - seenBpm) > 0.005) { seenBpm = b; stableTicks = 0; }
    else if (stableTicks < 100) ++stableTicks;
    if (selectedId.isNotEmpty() && stableTicks == 3
        && (std::abs (b - renderedBpm) > 0.005 || (getSampleRate() > 0 && renderedRate != getSampleRate())))
        renderSelected();
}

//==============================================================================
void Processor::prepareToPlay (double sr, int)
{
    gain.reset (sr, 0.02);
    gain.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (volume->load(), -48.0f));
    for (auto& v : voices) v.on = false;
    held.fill (false);
    heldCount = 0;
    last[0] = last[1] = declick[0] = declick[1] = 0;
    stableTicks = 0;      // confere de novo a taxa de amostragem
}

void Processor::readSession (const juce::MidiBuffer& midi, int n)
{
    const double sr = getSampleRate();
    if (auto* ph = getPlayHead())
        if (auto pos = ph->getPosition())
            if (auto b = pos->getBpm(); b.hasValue() && *b > 0)
            {
                bpm = *b;
                if (auto s = pos->getTimeSignature()) { num = s->numerator; den = s->denominator; }
                playing = pos->getIsPlaying();
                if (auto q = pos->getPpqPosition()) ppqNow = *q;
                sourceType = (int) Source::host;
                return;
            }

    // Sem DAW: segue o MIDI Clock se ele estiver chegando (Pro Tools, por exemplo)
    bool ticked = false;
    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        const double at = sampleClock + meta.samplePosition;
        if (m.isMidiStart()) { clockCount = 0; clockPpq = 0; clockRunning = true; }
        else if (m.isMidiContinue()) clockRunning = true;
        else if (m.isMidiStop()) clockRunning = false;
        else if (m.isSongPositionPointer()) { clockCount = m.getSongPositionPointerMidiBeat() * 6; clockPpq = clockCount / 24.0; }
        else if (m.isMidiClock())
        {
            ticked = true;
            if (clockTimes.size() >= 145) clockTimes.erase (clockTimes.begin());
            clockTimes.push_back (at);
            if (clockTimes.size() >= 25)
            {
                const double beats = (double) (clockTimes.size() - 1) / 24.0;
                double b = 60.0 * sr * beats / (clockTimes.back() - clockTimes.front());
                b = std::abs (b - std::round (b)) < 0.12 ? std::round (b) : std::round (b * 10.0) / 10.0;
                // Mudança de andamento: recomeça a média em vez de arrastar a antiga
                const double recent = 60.0 * sr / (clockTimes.back() - clockTimes[clockTimes.size() - 25]);
                if (std::abs (recent - b) > b * 0.03) clockTimes.erase (clockTimes.begin(), clockTimes.end() - 25);
                else clockBpm = b;
            }
            if (clockRunning)
            {
                const double diff = clockCount / 24.0 - (clockPpq + meta.samplePosition / sr * clockBpm / 60.0);
                clockPpq += std::abs (diff) > 0.12 ? diff : diff * 0.1;
                ++clockCount;
            }
        }
    }
    sampleClock += n;
    silentSamples = ticked ? 0 : silentSamples + n;
    if (silentSamples > (juce::int64) sr) { clockTimes.clear(); clockBpm = 0; clockRunning = false; }

    if (clockBpm > 0)
    {
        sourceType = (int) Source::midiClock;
        bpm = clockBpm;
        playing = clockRunning;
        ppqNow = clockPpq;
        if (clockRunning) clockPpq += n / sr * clockBpm / 60.0;
    }
    else
    {
        sourceType = (int) Source::manual;
        bpm = manualBpm.load();
        playing = false;
    }
    num = manualNum.load();
    den = manualDen.load();
}

static inline float readAt (const float* d, int n, double pos, bool wrap)
{
    const int i = (int) pos;
    const float t = (float) (pos - i);
    if (i < 0 || i >= n) return 0.0f;
    if (t < 1.0e-6f) return d[i];
    auto at = [&] (int k) { if (wrap) return d[(k % n + n) % n]; return k >= 0 && k < n ? d[k] : 0.0f; };
    const float a = at (i - 1), b = d[i], c = at (i + 1), e = at (i + 2);
    return b + 0.5f * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));   // Hermite
}

void Processor::processBlock (juce::AudioBuffer<float>& out, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = out.getNumSamples(), channels = out.getNumChannels();
    out.clear();
    const bool wasPlaying = playing;
    readSession (midi, n);
    if (n == 0 || channels == 0) return;
    if (playing && ! wasPlaying) freeRun = false;       // a partir daqui quem manda é a DAW

    const juce::SpinLock::ScopedTryLockType l (playLock);
    if (! l.isLocked()) return;                         // troca de sample em curso: um bloco de silêncio
    const Playable* p = current.get();
    const double sr = getSampleRate();

    auto startVoice = [&] (double rate, float g)
    {
        auto* v = &voices[0];
        for (auto& x : voices) { if (! x.on) { v = &x; break; } if (x.pos > v->pos) v = &x; }
        *v = { true, 0.0, rate, g };
    };

    if (p == nullptr)
        for (auto& v : voices) v.on = false;
    else if (trigger.exchange (false))
        startVoice (p->audio.sampleRate / sr, 1.0f);

    bool sounding = false;
    auto it = midi.cbegin();
    for (int s = 0; s < n; )
    {
        // Notas: seguram o loop, ou disparam o one-shot no tom da tecla (Dó central = original)
        while (it != midi.cend() && (*it).samplePosition <= s)
        {
            const auto m = (*it).getMessage();
            if (m.isNoteOn())
            {
                auto& h = held[(size_t) m.getNoteNumber()];
                if (! h) { h = true; ++heldCount; }
                if (p != nullptr && p->kind != Kind::loop)
                    startVoice (std::pow (2.0, (m.getNoteNumber() - 60) / 12.0) * p->audio.sampleRate / sr, m.getFloatVelocity());
            }
            else if (m.isNoteOff())
            {
                auto& h = held[(size_t) m.getNoteNumber()];
                if (h) { h = false; --heldCount; }
            }
            else if (m.isAllNotesOff() || m.isAllSoundOff()) { held.fill (false); heldCount = 0; }
            ++it;
        }
        const int end = it != midi.cend() ? juce::jlimit (s + 1, n, (*it).samplePosition) : n;

        float first[2] { 0, 0 };
        bool jump = false;
        sounding = p != nullptr && p->kind == Kind::loop
                && ((preview && (playing || freeRun)) || heldCount > 0);

        if (p != nullptr)
        {
            const auto& b = p->audio.buffer;
            const int len = b.getNumSamples();
            const float* d[2] { b.getReadPointer (0), b.getReadPointer (juce::jmin (1, b.getNumChannels() - 1)) };

            if (sounding)
            {
                // Passo por amostra: 1 quando a versão já está no andamento da sessão
                double inc = len / p->quarters * bpm / 60.0 / sr;
                if (std::abs (inc - 1.0) < 2.0e-4) inc = 1.0;
                if (playing)
                {
                    const double q = ppqNow + s / sr * bpm / 60.0;
                    double want = std::fmod (q / p->quarters, 1.0);
                    if (want < 0) want += 1.0;
                    want *= len;
                    double diff = std::abs (want - loopPos);
                    diff = juce::jmin (diff, len - diff);
                    if (! wasSounding || diff > 3.0)       // só reposiciona se saiu do lugar
                    {
                        loopPos = std::fmod (std::round (want), (double) len);
                        jump = true;
                    }
                }
                else if (! wasSounding) { loopPos = 0; jump = true; }
                if (loopPos >= len) { loopPos = 0; jump = true; }

                for (int i = s; i < end; ++i)
                {
                    for (int c = 0; c < channels; ++c)
                    {
                        const float x = readAt (d[c & 1], len, loopPos, true);
                        if (i == s && c < 2) first[c] = x;
                        out.addSample (c, i, x);
                    }
                    loopPos += inc;
                    if (loopPos >= len) loopPos -= len;
                }
                position = (float) (loopPos / len);
            }

            for (auto& v : voices)
            {
                if (! v.on) continue;
                for (int i = s; i < end && v.on; ++i)
                {
                    for (int c = 0; c < channels; ++c)
                        out.addSample (c, i, readAt (d[c & 1], len, v.pos, false) * v.gain);
                    v.pos += v.rate;
                    v.on = v.pos < len;
                }
                position = v.on ? (float) (v.pos / len) : 0.0f;
            }
        }

        // Entrada, saída ou salto do loop sem estalo
        if (jump || (wasSounding && ! sounding))
            for (int c = 0; c < 2; ++c) declick[c] = last[c] - first[c];
        const float decay = std::exp (-1.0f / (float) (0.0015 * sr));
        for (int c = 0; c < juce::jmin (2, channels); ++c)
            if (std::abs (declick[c]) > 1.0e-6f)
            {
                auto* w = out.getWritePointer (c);
                for (int i = s; i < end; ++i) { w[i] += declick[c]; declick[c] *= decay; }
            }
        for (int c = 0; c < juce::jmin (2, channels); ++c) last[c] = out.getSample (c, end - 1);
        wasSounding = sounding;
        s = end;
    }

    gain.setTargetValue (juce::Decibels::decibelsToGain (volume->load(), -48.0f));
    gain.applyGain (out, n);
    midi.clear();
}

//==============================================================================
void Processor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = params.copyState();
    state.setProperty ("sample", selectedId, nullptr);
    state.setProperty ("bpm", manualBpm.load(), nullptr);
    state.setProperty ("num", manualNum.load(), nullptr);
    state.setProperty ("den", manualDen.load(), nullptr);
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void Processor::setStateInformation (const void* data, int size)
{
    auto xml = getXmlFromBinary (data, size);
    if (xml == nullptr || ! xml->hasTagName ("ms")) return;
    auto state = juce::ValueTree::fromXml (*xml);
    params.replaceState (state);
    manualBpm = juce::jlimit (20.0, 400.0, (double) state.getProperty ("bpm", 120.0));
    manualNum = juce::jlimit (1, 32, (int) state.getProperty ("num", 4));
    manualDen = juce::jlimit (1, 32, (int) state.getProperty ("den", 4));
    const auto id = state.getProperty ("sample").toString();
    later ([id] (Processor& self)
    {
        self.refreshLibrary();
        if (id.isNotEmpty() && self.find (id) != nullptr) { self.renderedBpm = 0; self.select (id); }
    });
}

juce::AudioProcessorEditor* Processor::createEditor() { return new Editor (*this); }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ms::Processor(); }
