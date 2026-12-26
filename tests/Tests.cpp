#include "PluginEditor.h"
#include <iostream>
using namespace ms;
using juce::String;
static int failures = 0;
#define CHECK(c, msg) do { const bool ok_ = (c); std::cout << (ok_ ? "  ok    " : "  FALHA ") << msg << std::endl; failures += ! ok_; } while (0)

static void pump (int ms) { juce::MessageManager::getInstance()->runDispatchLoopUntil (ms); }

// Ataques de bumbo: energia grave cruzando o limiar
static std::vector<double> hits (const Audio& a, float thr = 0.25f)
{
    std::vector<double> h;
    auto* d = a.buffer.getReadPointer (0);
    int quiet = 100000;
    const int hold = (int) (a.sampleRate * 0.02);
    for (int i = 0; i < a.buffer.getNumSamples(); ++i)
    {
        if (std::abs (d[i]) > thr) { if (quiet > hold) h.push_back (i / a.sampleRate); quiet = 0; }
        else ++quiet;
    }
    return h;
}

/** O que a IA costuma devolver: andamento um pouco errado, silêncio antes, compassos a mais. */
static Audio wrongLoop (Meter real, int bars, double silence, double sr)
{
    auto l = makeTestLoop (real, bars, sr);
    Audio a; a.sampleRate = sr;
    const int off = (int) (silence * sr);
    a.buffer.setSize (2, l.buffer.getNumSamples() + off);
    a.buffer.clear();
    for (int c = 0; c < 2; ++c) a.buffer.copyFrom (c, off, l.buffer, c, 0, l.buffer.getNumSamples());
    return a;
}

struct Head : juce::AudioPlayHead
{
    double bpm = 120, ppq = 0; bool on = false; int num = 4, den = 4;
    juce::Optional<PositionInfo> getPosition() const override
    {
        PositionInfo p; p.setBpm (bpm); p.setPpqPosition (ppq); p.setIsPlaying (on);
        p.setTimeSignature (juce::AudioPlayHead::TimeSignature { num, den });
        return p;
    }
};

static Audio run (Processor& p, Head& h, double secs, int block, double sr)
{
    Audio out; out.sampleRate = sr;
    const int total = (int) (secs * sr);
    out.buffer.setSize (2, total); out.buffer.clear();
    juce::MidiBuffer midi;
    for (int at = 0; at < total; at += block)
    {
        const int n = juce::jmin (block, total - at);
        juce::AudioBuffer<float> b (2, n);
        p.processBlock (b, midi);
        for (int c = 0; c < 2; ++c) out.buffer.copyFrom (c, at, b, c, 0, n);
        if (h.on) h.ppq += n / sr * h.bpm / 60.0;
    }
    return out;
}

static void snap (juce::Component& c, const String& name)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.5f);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile (name);
    f.deleteFile();
    juce::FileOutputStream s (f);
    juce::PNGImageFormat().writeImageToStream (img, s);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    auto tmp = juce::File::getSpecialLocation (juce::File::tempDirectory).getChildFile ("ms-testes");
    tmp.deleteRecursively(); tmp.createDirectory();

    if (argc > 1 && String (argv[1]) == "--wav")   // áudio que o servidor de mentira devolve
    {
        writeWav (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]), wrongLoop ({ 94.6, 4, 4 }, 5, 0.18, 44100), Kind::oneShot, {}, 1);
        return 0;
    }

    std::cout << "Sincronia do áudio da IA\n";
    struct Case { double want, real; int num, den, bars; double silence, sr; };
    for (auto c : { Case { 120, 120, 4, 4, 4, 0, 44100 }, Case { 120, 118.7, 4, 4, 4, 0.21, 44100 }, Case { 97.5, 100, 4, 4, 8, 0.05, 48000 },
                    Case { 140, 133, 4, 4, 2, 0.4, 44100 }, Case { 72, 74.2, 3, 4, 4, 0.1, 48000 }, Case { 180, 184, 6, 8, 4, 0.13, 44100 },
                    Case { 174, 170, 4, 4, 8, 0.02, 96000 }, Case { 60, 61.1, 4, 4, 2, 0.3, 44100 } })
    {
        Meter want { c.want, c.num, c.den }, real { c.real, c.num, c.den };
        const auto src = wrongLoop (real, c.bars + 1, c.silence, 44100);
        const auto an = analyse (src, Kind::loop, want);
        const auto fit = fitToSession (src, an, Kind::loop, want, c.bars, c.sr);
        // Desvio de cada batida em relação à grade
        const double pulse = want.quartersPerPulse() * want.secondsPerQuarter();
        double worst = 0, sum = 0; int n = 0;
        for (double h : hits (fit))
        {
            const double g = std::round (h / pulse) * pulse;
            if (std::abs (h - g) < pulse * 0.2) { worst = juce::jmax (worst, std::abs (h - g)); sum += h - g; ++n; }
        }
        const String id = String (c.want, 1) + " bpm " + String (c.num) + "/" + String (c.den) + " (IA tocou a " + String (c.real, 1) + ")";
        CHECK (std::abs (an.sourceBpm / c.real - 1) < 0.002, id << ": achou " << String (an.sourceBpm, 2) << ", confianca " << String (an.confidence, 2));
        CHECK (fit.buffer.getNumSamples() == exactLoopSamples (want, c.bars, c.sr), id << ": tamanho exato");
        CHECK (n >= c.bars * 2 && worst < 0.012, id << ": " << n << " batidas, pior desvio " << String (worst * 1000, 1) << " ms, medio " << String (sum / juce::jmax (1, n) * 1000, 1) << " ms");
    }
    {
        // Pad contínuo: não pode ser esticado e a emenda não pode estalar
        Audio pad; pad.sampleRate = 44100; pad.buffer.setSize (2, 44100 * 10);
        for (int i = 0; i < pad.buffer.getNumSamples(); ++i)
            for (int c = 0; c < 2; ++c)
                pad.buffer.setSample (c, i, 0.2f * (float) (std::sin (i * 0.0313) + std::sin (i * 0.0471 + c) + std::sin (i * 0.0627)));
        Meter m { 110, 4, 4 };
        const auto an = analyse (pad, Kind::loop, m);
        const auto f = fitToSession (pad, an, Kind::loop, m, 4, 44100);
        CHECK (an.sourceBpm == 110.0, "pad sem pulso nao e esticado (confianca " << String (an.confidence, 2) << ")");
        auto* d = f.buffer.getReadPointer (0); const int n = f.buffer.getNumSamples();
        float step = 0; for (int i = 1; i < n; ++i) step = juce::jmax (step, std::abs (d[i] - d[i - 1]));
        CHECK (std::abs (d[0] - d[n - 1]) <= step * 1.5f, "emenda do pad sem estalo");
        const auto shortPad = fitToSession (pad, an, Kind::loop, m, 8, 44100);
        CHECK (shortPad.buffer.getMagnitude (shortPad.buffer.getNumSamples() - 4410, 4000) > 0.1f, "audio curto e completado, sem silencio no fim");
    }
    CHECK (foldedBpm (90, 180) == 90 && foldedBpm (120, 128) == 128 && foldedBpm (140, 70) == 140, "andamento dobrado nao estica demais");

    std::cout << "Texto\n";
    Request r; r.text = String::fromUTF8 ("Levada de samba com pandeiro e surdo, bem suingada"); r.meter = { 96, 2, 4 }; r.bars = 4; r.key = 10; r.minor = true;
    std::cout << "  " << buildPrompt (r) << "\n  " << negativePrompt (r) << std::endl;
    CHECK (buildPrompt (r).contains ("96 BPM") && buildPrompt (r).contains ("key of A minor") && buildPrompt (r).contains ("pandeiro"), "pedido com bpm, compasso e tom");
    for (auto* t : { "violão dedilhado suave", "zabumba e triângulo de baião", "subida de ruído branco", "baixo sintetizado pesado anos 80", "pad quente e atmosférico para louvor", "bateria eletrônica" })
        std::cout << "  " << t << " -> " << toEnglish (String::fromUTF8 (t)) << " [" << categoryOf (toEnglish (String::fromUTF8 (t))) << "]" << std::endl;

    std::cout << "Plugin dentro de uma DAW simulada\n";
    auto cfg = tmp.getChildFile ("ajustes.json");
    String savedId;
    juce::MemoryBlock state;
    {
        Processor p (cfg);
        p.settings.folder = tmp.getChildFile ("Samples");
        p.saveSettings();
        CHECK (p.generate (r, 1).isNotEmpty(), "sem chave, avisa em vez de tentar");
        Head h; h.bpm = 100; p.setPlayHead (&h);
        p.setPlayConfigDetails (0, 2, 44100, 512); p.prepareToPlay (44100, 512);
        run (p, h, 0.05, 512, 44100);
        CHECK (p.meter().bpm == 100 && p.source() == Processor::Source::host, "le o andamento da DAW");

        p.provider.falBase = p.provider.elevenBase = "http://127.0.0.1:8977";
        p.settings.falKey = "chave-teste";
        Request q = r; q.meter = p.meter(); q.bars = 4;
        CHECK (p.generate (q, 2).isEmpty() && p.pending() == 2, "pedido de 2 versoes saiu");
        for (int i = 0; i < 100 && p.pending(); ++i) pump (100);
        CHECK (p.items().size() == 2 && p.items()[0]->state == Item::State::ready, "2 samples prontos " << p.items()[0]->error);
        CHECK (std::abs (p.items()[0]->analysis.sourceBpm - 94.6) < 0.25, "IA tocou a 94,6; medido " << String (p.items()[0]->analysis.sourceBpm, 2));
        pump (600);
        const auto id = p.items()[0]->id;

        auto gridError = [&] (const Audio& a, double ppq0, double bpm, double from)
        {
            double worst = 0; int n = 0; const double spq = 60 / bpm;
            for (double t : hits (a))
            {
                if (t < from) continue;
                const double q0 = ppq0 + t / spq, e = std::abs (q0 - std::round (q0)) * spq;
                if (e < spq * 0.2) { worst = juce::jmax (worst, e); ++n; }
            }
            return n < 3 ? 999.0 : worst * 1000;
        };
        h.on = true; h.ppq = 13.37;           // DAW tocando no meio de um compasso
        run (p, h, 0.02, 512, 44100);
        p.togglePlay (id); pump (300);
        double start = h.ppq;
        auto a = run (p, h, 12, 480, 44100);
        CHECK (gridError (a, start, 100, 0.1) < 12, "loop entra na grade: pior desvio " << String (gridError (a, start, 100, 0.1), 1) << " ms");
        h.ppq = 41.9; start = h.ppq;
        a = run (p, h, 5, 333, 44100);
        CHECK (gridError (a, start, 100, 0.05) < 12, "pulo na linha do tempo: " << String (gridError (a, start, 100, 0.05), 1) << " ms");

        h.bpm = 112; start = h.ppq;            // antes de refazer, já acompanha por velocidade
        a = run (p, h, 4, 512, 44100);
        CHECK (gridError (a, start, 112, 0.05) < 14, "mudanca de andamento na hora: " << String (gridError (a, start, 112, 0.05), 1) << " ms");
        for (int i = 0; i < 12; ++i) { pump (100); run (p, h, 0.05, 512, 44100); }
        start = h.ppq;
        a = run (p, h, 8, 512, 44100);
        CHECK (gridError (a, start, 112, 0.05) < 12, "refeito no novo andamento: " << String (gridError (a, start, 112, 0.05), 1) << " ms");
        float jump = 0; auto* d = a.buffer.getReadPointer (0); for (int i = 1; i < a.buffer.getNumSamples(); ++i) jump = juce::jmax (jump, std::abs (d[i] - d[i - 1]));
        h.on = false; a = run (p, h, 1, 512, 44100);
        CHECK (a.buffer.getMagnitude (4410, 30000) < 1.0e-4f, "DAW parou, o loop parou");
        h.on = true; a = run (p, h, 1, 512, 44100);
        CHECK (a.buffer.getMagnitude (0, 44000) > 0.1f, "DAW voltou, o loop voltou sozinho");
        p.stopAll(); h.on = false;

        const auto f = p.fileForDrag (id);
        Audio dragged; loadAudio (f, dragged);
        CHECK (f.getFileName().contains ("112bpm") && dragged.buffer.getNumSamples() == exactLoopSamples ({ 112, q.meter.num, q.meter.den }, 4, 44100),
               "arquivo para arrastar: " << f.getFileName() << " com " << dragged.buffer.getNumSamples() << " amostras");
        p.markDragged (id, f);
        h.bpm = 90; run (p, h, 0.05, 512, 44100); p.select (id);
        for (int i = 0; i < 10; ++i) pump (100);
        const auto f2 = p.fileForDrag (id);
        CHECK (f2 != f && f.existsAsFile(), "arquivo ja usado na DAW nao e apagado");

        // One-shot por MIDI, uma oitava acima dura metade
        p.settings.falKey = "ruim"; p.generate (q, 1);
        for (int i = 0; i < 50 && p.pending(); ++i) pump (100);
        CHECK (p.items()[0]->error.contains ("chave"), "chave errada: " << p.items()[0]->error);
        p.remove (p.items()[0]->id);
        p.settings.falKey = "pobre"; p.generate (q, 1);
        for (int i = 0; i < 50 && p.pending(); ++i) pump (100);
        CHECK (p.items()[0]->error.contains (String::fromUTF8 ("créditos")), "sem saldo: " << p.items()[0]->error);
        p.remove (p.items()[0]->id);
        p.provider.falBase = "http://127.0.0.1:9"; p.generate (q, 1);
        for (int i = 0; i < 50 && p.pending(); ++i) pump (100);
        CHECK (p.items()[0]->error.contains ("internet"), "sem rede: " << p.items()[0]->error);
        p.remove (p.items()[0]->id);

        p.settings.service = Service::elevenLabs; p.settings.elevenKey = "chave-11";
        q.kind = Kind::oneShot; q.text = "caixa seca com reverb";
        p.generate (q, 1);
        for (int i = 0; i < 50 && p.pending(); ++i) pump (100);
        CHECK (p.items()[0]->state == Item::State::ready, "ElevenLabs em MP3 lido " << p.items()[0]->error);
        const auto shot = p.items()[0]->id; p.select (shot); pump (500);
        auto noteLen = [&] (int note)
        {
            juce::MidiBuffer m; m.addEvent (juce::MidiMessage::noteOn (1, note, 1.0f), 100);
            int len = 0;
            for (int i = 0; i < 6000; ++i) { juce::AudioBuffer<float> b (2, 256); p.processBlock (b, m); m.clear(); if (b.getMagnitude (0, 256) > 1.0e-5f) len = i; }
            return len;
        };
        const int c3 = noteLen (60), c4 = noteLen (72);
        CHECK (c3 > 100 && std::abs (c3 / (double) c4 - 2) < 0.05, "notas MIDI afinam o one-shot (" << c3 << " e " << c4 << " blocos)");
        p.select (id); savedId = id; p.getStateInformation (state);
        p.setFavourite (id, true);
        CHECK (p.generate ({ "x", Kind::loop, { 60, 4, 4 }, 16 }, 1).contains ("30"), "ElevenLabs: avisa o limite de 30 s");
        p.settings.service = Service::stableAudio; p.settings.falKey = "chave-teste"; p.saveSettings();
        p.setPlayHead (nullptr);
    }
    {
        Processor p (cfg);
        p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
        p.setStateInformation (state.getData(), (int) state.getSize()); pump (800);
        CHECK (p.selected() == savedId && p.find (savedId) != nullptr && p.find (savedId)->favourite, "projeto reaberto com o mesmo sample");
        Head h; h.bpm = 128; h.on = true; p.setPlayHead (&h);
        p.togglePlay (savedId);
        for (int i = 0; i < 10; ++i) { run (p, h, 0.02, 512, 48000); pump (100); }
        CHECK (run (p, h, 1, 512, 48000).buffer.getMagnitude (0, 48000) > 0.1f, "toca a 48 kHz e 128 bpm");
        p.setPlayHead (nullptr);
    }

    std::cout << "MIDI Clock (Pro Tools)\n";
    {
        Processor p (cfg);
        p.setPlayConfigDetails (0, 2, 48000, 512); p.prepareToPlay (48000, 512);
        const double per = 48000 * 60.0 / 93.0 / 24;
        double next = 0; juce::Random rnd (3);
        juce::int64 at = 0;
        for (int b = 0; b < 600; ++b, at += 512)
        {
            juce::MidiBuffer m;
            if (b == 0) m.addEvent (juce::MidiMessage::midiStart(), 0);
            while (next < at + 512) { m.addEvent (juce::MidiMessage::midiClock(), juce::jlimit (0, 511, (int) (next - at) + rnd.nextInt (30))); next += per; }
            juce::AudioBuffer<float> a (2, 512); p.processBlock (a, m);
        }
        CHECK (p.source() == Processor::Source::midiClock && std::abs (p.meter().bpm - 93) < 0.11, "andamento pelo clock: " << String (p.meter().bpm, 2));
        const double truth = (at - 512) / 48000.0 * 93 / 60;
        CHECK (std::abs (p.ppq() - truth) * 60 / 93 < 0.004, "posicao pelo clock: erro " << String ((p.ppq() - truth) * 60000 / 93, 2) << " ms");
    }

    std::cout << "Telas\n";
    {
        Processor p (cfg);
        p.setPlayConfigDetails (0, 2, 44100, 512); p.prepareToPlay (44100, 512);
        const auto keep = p.settings.folder;
        p.settings.folder = tmp.getChildFile ("Vazia"); p.saveSettings();
        std::unique_ptr<Editor> e (new Editor (p));
        pump (300); snap (*e, "tela-vazia.png");
        e->showSettings (true); pump (200); snap (*e, "tela-ajustes.png");
        e->showSettings (false);
        p.settings.folder = keep; p.saveSettings();
        Head h; h.bpm = 96; h.num = 4; h.on = true; h.ppq = 5.3; p.setPlayHead (&h);
        p.provider.falBase = "http://127.0.0.1:8977";
        Request q; q.meter = { 96, 4, 4 }; q.bars = 4;
        for (auto* t : { "Levada de samba com pandeiro e surdo", "Violão dedilhado suave", "Baixo sintetizado pesado anos 80" }) { q.text = String::fromUTF8 (t); q.key = q.text.startsWith ("L") ? 0 : 10; q.minor = true; p.generate (q, 1); pump (900); }
        for (int i = 0; i < 40 && p.pending(); ++i) pump (100);
        p.settings.falKey = "pobre"; q.text = String::fromUTF8 ("Pad quente e atmosférico para louvor"); p.generate (q, 1); pump (900);
        p.settings.falKey = "x";
        String target; for (auto& i : p.items()) if (i->text.startsWith ("Levada") && i->request.meter.bpm == 96) target = i->id;
        p.togglePlay (target); pump (400);
        run (p, h, 3.1, 512, 44100); pump (200);
        q.text = String::fromUTF8 ("Zabumba e triângulo de baião"); p.provider.falBase = "http://10.255.255.1"; p.generate (q, 1); pump (250);
        snap (*e, "tela-cheia.png");
        e->setSize (820, 520); pump (200); snap (*e, "tela-pequena.png");
        e->search.setText ("violao"); pump (200); e->setSize (1300, 700); pump (200); snap (*e, "tela-busca.png");
        e.reset();
        p.setPlayHead (nullptr);
        const auto t0 = juce::Time::getMillisecondCounter();
        p.stopAll();
        juce::ignoreUnused (t0);
    }
    std::cout << (failures ? "FALHAS: " : "TUDO CERTO ") << failures << std::endl;
    tmp.deleteRecursively();
    return failures ? 1 : 0;
}
