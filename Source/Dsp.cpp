#include "Dsp.h"
#include "../libs/signalsmith-stretch.h"

namespace ms
{
using Buffer = juce::AudioBuffer<float>;

int exactLoopSamples (Meter m, int bars, double sr)
{
    return (int) std::llround (bars * m.quartersPerBar() * m.secondsPerQuarter() * sr);
}

//==============================================================================
namespace
{
constexpr int fftOrder = 10, fftSize = 1 << fftOrder;

struct Envelope
{
    std::vector<float> flux, low;   // ataques no espectro todo e só nos graves
    double hopSeconds = 0;
    double timeOf (double frame) const { return frame * hopSeconds; }
};

std::vector<float> toMono (const Audio& a)
{
    std::vector<float> m ((size_t) a.buffer.getNumSamples(), 0.0f);
    const int ch = a.buffer.getNumChannels();
    for (int c = 0; c < ch; ++c)
    {
        auto* p = a.buffer.getReadPointer (c);
        for (size_t i = 0; i < m.size(); ++i) m[i] += p[i] / (float) ch;
    }
    return m;
}

Envelope makeEnvelope (const Audio& a)
{
    auto mono = toMono (a);
    const int hop = juce::jmax (32, (int) std::lround (a.sampleRate * 0.004));
    Envelope e;
    e.hopSeconds = hop / a.sampleRate;

    juce::dsp::FFT fft (fftOrder);
    juce::dsp::WindowingFunction<float> win ((size_t) fftSize, juce::dsp::WindowingFunction<float>::hann, false);
    std::vector<float> data ((size_t) fftSize * 2), prev ((size_t) fftSize / 2, 0.0f);
    const int lowBin = juce::jmax (2, (int) (180.0 * fftSize / a.sampleRate) + 1);

    // O quadro n é centrado em n*hop, então o tempo dele é o do ataque
    for (int centre = 0; centre < (int) mono.size(); centre += hop)
    {
        std::fill (data.begin(), data.end(), 0.0f);
        for (int i = 0; i < fftSize; ++i)
        {
            const int s = centre - fftSize / 2 + i;
            if (s >= 0 && s < (int) mono.size()) data[(size_t) i] = mono[(size_t) s];
        }
        win.multiplyWithWindowingTable (data.data(), (size_t) fftSize);
        fft.performFrequencyOnlyForwardTransform (data.data(), true);

        float f = 0, l = 0;
        for (int b = 1; b < fftSize / 2; ++b)
        {
            const float v = std::log1p (data[(size_t) b] * 4.0f);
            const float d = juce::jmax (0.0f, v - prev[(size_t) b]);
            f += d;
            if (b < lowBin) l += d;
            prev[(size_t) b] = v;
        }
        e.flux.push_back (f);
        e.low.push_back (l);
    }
    return e;
}

/** Tira o chão da curva para sobrarem só os ataques. */
std::vector<float> peaksOnly (const std::vector<float>& x, int radius)
{
    std::vector<float> out (x.size());
    std::vector<double> sum (x.size() + 1, 0.0);
    for (size_t i = 0; i < x.size(); ++i) sum[i + 1] = sum[i] + x[i];
    for (int i = 0; i < (int) x.size(); ++i)
    {
        const int a = juce::jmax (0, i - radius), b = juce::jmin ((int) x.size(), i + radius + 1);
        out[(size_t) i] = juce::jmax (0.0f, x[(size_t) i] - (float) ((sum[(size_t) b] - sum[(size_t) a]) / (b - a)));
    }
    return out;
}

double pulseStrength (const std::vector<float>& env, double hop, double hz)
{
    // Força do pulso naquela frequência, com janela de Hann para não haver vazamento
    const double w = juce::MathConstants<double>::twoPi * hz * hop;
    const double n = (double) env.size();
    double re = 0, im = 0, total = 1e-9;
    for (size_t i = 0; i < env.size(); ++i)
    {
        const double h = 0.5 - 0.5 * std::cos (juce::MathConstants<double>::twoPi * (double) i / n);
        const double v = env[i] * h;
        re += v * std::cos (w * (double) i);
        im += v * std::sin (w * (double) i);
        total += v;
    }
    return std::sqrt (re * re + im * im) / total;
}

float peakOf (const Buffer& b) { return b.getMagnitude (0, b.getNumSamples()); }

/** Primeiro ponto em que o som passa de uma fração do pico, recuado ao início do ataque. */
int findAttack (const std::vector<float>& x, int from, int to, double sr, float fraction)
{
    from = juce::jlimit (0, (int) x.size(), from);
    to = juce::jlimit (from, (int) x.size(), to);
    float peak = 0;
    for (int i = from; i < to; ++i) peak = juce::jmax (peak, std::abs (x[(size_t) i]));
    if (peak < 1.0e-5f) return from;
    int hit = from;
    while (hit < to && std::abs (x[(size_t) hit]) < peak * fraction) ++hit;
    // recua enquanto ainda houver sinal, no máximo 4 ms
    const int limit = juce::jmax (from, hit - (int) (0.004 * sr));
    while (hit > limit && std::abs (x[(size_t) hit]) > peak * 0.02f) --hit;
    return hit;
}

/** Copia um trecho que pode começar antes do zero ou passar do fim; o que falta vira silêncio. */
Buffer slice (const Buffer& b, int start, int length)
{
    Buffer out (b.getNumChannels(), juce::jmax (1, length));
    out.clear();
    const int from = juce::jmax (0, start), to = juce::jmin (b.getNumSamples(), start + length);
    if (to > from)
        for (int c = 0; c < b.getNumChannels(); ++c)
            out.copyFrom (c, from - start, b, c, from, to - from);
    return out;
}

void normalise (Buffer& b)
{
    const float p = peakOf (b);
    if (p > 1.0e-5f) b.applyGain (0.891f / p);   // -1 dBFS
}
} // namespace

//==============================================================================
Audio resampled (const Audio& in, double newRate)
{
    if (std::abs (in.sampleRate - newRate) < 0.5) return in;
    const double ratio = in.sampleRate / newRate;
    const int outLen = (int) std::ceil (in.buffer.getNumSamples() / ratio);

    Buffer padded (in.buffer.getNumChannels(), in.buffer.getNumSamples() + 1024);
    padded.clear();
    for (int c = 0; c < padded.getNumChannels(); ++c)
        padded.copyFrom (c, 0, in.buffer, c, 0, in.buffer.getNumSamples());

    Audio out;
    out.sampleRate = newRate;
    out.buffer.setSize (padded.getNumChannels(), outLen);
    // O interpolador atrasa a saída; descarta esse trecho para o ataque ficar no lugar
    const int latency = (int) std::lround (juce::WindowedSincInterpolator::getBaseLatency() / ratio);
    std::vector<float> tmp ((size_t) (outLen + latency));
    for (int c = 0; c < padded.getNumChannels(); ++c)
    {
        juce::WindowedSincInterpolator interp;
        interp.process (ratio, padded.getReadPointer (c), tmp.data(), (int) tmp.size(), padded.getNumSamples(), 0);
        out.buffer.copyFrom (c, 0, tmp.data() + latency, outLen);
    }
    return out;
}

Audio stretched (const Audio& in, double lengthRatio)
{
    if (std::abs (lengthRatio - 1.0) < 1.0e-6) return in;
    const int ch = in.buffer.getNumChannels(), n = in.buffer.getNumSamples();
    const int outN = (int) std::llround (n * lengthRatio);

    signalsmith::stretch::SignalsmithStretch<float> st (1234);
    // Bloco menor que o padrão: preserva melhor o ataque de bateria
    st.configure (ch, (int) (in.sampleRate * 0.08), (int) (in.sampleRate * 0.02));

    const int inLat = st.inputLatency(), outLat = st.outputLatency();
    // Silêncio antes e depois para o processador entrar e sair sem perder nada
    Buffer padded (ch, n + inLat);
    padded.clear();
    for (int c = 0; c < ch; ++c) padded.copyFrom (c, 0, in.buffer, c, 0, n);

    std::vector<const float*> ip ((size_t) ch);
    std::vector<float*> op ((size_t) ch);
    for (int c = 0; c < ch; ++c) ip[(size_t) c] = padded.getReadPointer (c);
    st.seek (ip, inLat, 1.0 / lengthRatio);

    Buffer raw (ch, outN + outLat);
    raw.clear();
    for (int c = 0; c < ch; ++c) { ip[(size_t) c] = padded.getReadPointer (c, inLat); op[(size_t) c] = raw.getWritePointer (c); }
    st.process (ip, n, op, outN);
    for (int c = 0; c < ch; ++c) op[(size_t) c] = raw.getWritePointer (c, outN);
    st.flush (op, outLat);

    Audio out;
    out.sampleRate = in.sampleRate;
    out.buffer = slice (raw, outLat, outN);
    return out;
}

//==============================================================================
Analysis analyse (const Audio& a, Kind kind, Meter m)
{
    Analysis r;
    r.sourceBpm = m.bpm;
    if (a.buffer.getNumSamples() < 64) return r;

    const auto mono = toMono (a);
    if (kind != Kind::loop)
    {
        r.startSeconds = kind == Kind::oneShot
                       ? findAttack (mono, 0, (int) mono.size(), a.sampleRate, 0.06f) / a.sampleRate : 0.0;
        return r;
    }

    const auto e = makeEnvelope (a);
    const auto env = peaksOnly (e.flux, (int) std::lround (0.12 / e.hopSeconds));
    const auto low = peaksOnly (e.low, (int) std::lround (0.12 / e.hopSeconds));

    // 1. Andamento real: a IA costuma errar um pouco o bpm pedido
    const double pulseHz = m.pulseBpm() / 60.0;
    const std::vector<double> subs = m.compound() ? std::vector<double> { 1, 3, 6 } : std::vector<double> { 1, 2, 4 };
    const std::vector<double> weights { 1.0, 1.0, 0.7 };

    auto score = [&] (double ratio)
    {
        double s = 0;
        for (size_t i = 0; i < subs.size(); ++i)
            s += weights[i] * pulseStrength (env, e.hopSeconds, pulseHz * subs[i] * ratio);
        return s / 2.7;
    };
    auto prior = [] (double ratio) { const double l = std::log (ratio) / 0.16; return std::exp (-0.5 * l * l); };

    double best = 1.0, bestScore = 0;
    for (double ratio = 0.72; ratio <= 1.40; ratio += 0.002)
    {
        const double s = score (ratio) * prior (ratio);
        if (s > bestScore) { bestScore = s; best = ratio; }
    }
    for (double step : { 0.0005, 0.0001 })
    {
        const double centre = best;
        for (int i = -6; i <= 6; ++i)
        {
            const double ratio = centre + i * step, s = score (ratio) * prior (ratio);
            if (s > bestScore) { bestScore = s; best = ratio; }
        }
    }

    r.confidence = juce::jlimit (0.0, 1.0, score (best));
    if (r.confidence < 0.16)      // pad, ambiência: não há pulso para corrigir
    {
        r.startSeconds = findAttack (mono, 0, (int) mono.size(), a.sampleRate, 0.10f) / a.sampleRate;
        return r;
    }

    // Afina o andamento com uma reta pelos ataques que caem em cada tempo
    {
        const float loud = *std::max_element (env.begin(), env.end());
        auto fitLine = [&] (double period, double origin, double reach, double& newPeriod)
        {
            double sw = 0, sk = 0, st = 0, skk = 0, skt = 0; int used = 0;
            for (int k = 0; origin + k * period < a.seconds(); ++k)
            {
                const int c = (int) std::lround ((origin + k * period) / e.hopSeconds), w = (int) std::lround (reach / e.hopSeconds);
                int top = -1;
                for (int i = juce::jmax (1, c - w); i <= juce::jmin ((int) env.size() - 2, c + w); ++i)
                    if (top < 0 || env[(size_t) i] > env[(size_t) top]) top = i;
                if (top < 1 || env[(size_t) top] < loud * 0.25f) continue;
                const double l = env[(size_t) top - 1], m0 = env[(size_t) top], h = env[(size_t) top + 1];
                const double d = l - 2 * m0 + h, frac = std::abs (d) > 1e-9 ? juce::jlimit (-0.5, 0.5, 0.5 * (l - h) / d) : 0.0;
                const double t = (top + frac) * e.hopSeconds, g = m0;
                sw += g; sk += g * k; st += g * t; skk += g * k * k; skt += g * k * t; ++used;
            }
            const double det = sw * skk - sk * sk;
            if (used < 5 || det <= 0) return false;
            newPeriod = (sw * skt - sk * st) / det;
            return true;
        };
        // Fase inicial: a que junta mais ataques
        const double period = 1.0 / (pulseHz * best);
        double origin = 0, most = -1;
        for (double ph = 0; ph < period; ph += e.hopSeconds)
        {
            double s = 0;
            for (double t = ph; t < a.seconds(); t += period)
            {
                const int i = (int) std::lround (t / e.hopSeconds);
                for (int k = -2; k <= 2; ++k) if (i + k >= 0 && i + k < (int) env.size()) s += env[(size_t) (i + k)];
            }
            if (s > most) { most = s; origin = ph; }
        }
        double refined = period;
        if (fitLine (period, origin, 0.03, refined) && std::abs (refined / period - 1.0) < 0.006)
            best *= period / refined;
    }
    r.sourceBpm = m.bpm * best;

    // 2. Cabeça do compasso: a linha da grade em que os ataques caem, junto do primeiro som
    const double pulse = 1.0 / (pulseHz * best);
    double bestPhase = 0, bestPhaseScore = -1;
    for (double phase = 0; phase < pulse; phase += e.hopSeconds * 0.5)
    {
        double s = 0;
        for (double t = phase; t < a.seconds(); t += pulse)
        {
            const int i = (int) std::lround (t / e.hopSeconds);
            for (int k = -2; k <= 2; ++k)
                if (i + k >= 0 && i + k < (int) env.size())
                    s += (env[(size_t) (i + k)] + 1.5 * low[(size_t) (i + k)]) * (3 - std::abs (k));
        }
        if (s > bestPhaseScore) { bestPhaseScore = s; bestPhase = phase; }
    }

    const float top = *std::max_element (env.begin(), env.end());
    double firstHit = 0;
    for (size_t i = 0; i < env.size(); ++i)
        if (env[i] > top * 0.30f) { firstHit = e.timeOf ((double) i); break; }

    double start = bestPhase + pulse * std::floor ((firstHit + 0.25 * pulse - bestPhase) / pulse);

    // 3. Ajuste fino, amostra por amostra, no ataque que estiver em cima dessa linha
    if (std::abs (firstHit - start) < 0.03)
    {
        const int from = (int) ((start - 0.03) * a.sampleRate), to = (int) ((start + 0.03) * a.sampleRate);
        start = findAttack (mono, from, to, a.sampleRate, 0.25f) / a.sampleRate;
    }
    r.startSeconds = juce::jmax (start, -pulse);
    return r;
}

//==============================================================================
Audio fitToSession (const Audio& source, const Analysis& an, Kind kind, Meter target, int bars, double outRate)
{
    auto src = resampled (source, outRate);
    Audio out;
    out.sampleRate = outRate;
    const int start = (int) std::llround (an.startSeconds * outRate);

    if (kind == Kind::oneShot)
    {
        int end = src.buffer.getNumSamples();
        const float floorLevel = peakOf (src.buffer) * 0.001f;   // -60 dB
        while (end > start + 256 && src.buffer.getMagnitude (end - 128, 128) < floorLevel) end -= 128;
        out.buffer = slice (src.buffer, start, end - start);
        const int fade = juce::jmin (out.buffer.getNumSamples() / 4, (int) (0.02 * outRate));
        out.buffer.applyGainRamp (out.buffer.getNumSamples() - fade, fade, 1.0f, 0.0f);
        normalise (out.buffer);
        return out;
    }

    const int length = exactLoopSamples (target, bars, outRate);
    const double ratio = an.sourceBpm / target.bpm;                 // >1 estica, <1 encurta
    const int pad = (int) (0.10 * outRate);                          // sobra antes e depois para a emenda
    const int have = src.buffer.getNumSamples() - start;

    // Se o áudio veio curto, repete compassos inteiros em vez de deixar silêncio no fim
    Buffer body = src.buffer;
    int bodyStart = start;
    const int need = (int) std::llround (length / ratio);
    const double barSrc = need / (double) bars;
    const int whole = (int) std::floor ((have + 0.02 * outRate) / barSrc);
    if (kind == Kind::loop && have < need - (int) (0.02 * outRate) && whole >= 1)
    {
        const int unit = (int) std::llround (whole * barSrc);
        Buffer tiled (src.buffer.getNumChannels(), need + pad * 2);
        const int xf = (int) (0.005 * outRate);
        tiled.clear();
        for (int at = pad; at < tiled.getNumSamples(); at += unit)
        {
            auto part = slice (src.buffer, start - xf, unit + xf);
            part.applyGainRamp (0, xf, 0.0f, 1.0f);
            part.applyGainRamp (part.getNumSamples() - xf, xf, 1.0f, 0.0f);
            const int n = juce::jmin (part.getNumSamples(), tiled.getNumSamples() - (at - xf));
            for (int c = 0; c < tiled.getNumChannels(); ++c) tiled.addFrom (c, at - xf, part, c, 0, n);
        }
        body = std::move (tiled);
        bodyStart = pad;
    }

    Audio cut;
    cut.sampleRate = outRate;
    cut.buffer = slice (body, bodyStart - pad, need + pad * 2);
    auto fitted = stretched (cut, ratio);
    const int lead = (int) std::llround (pad * ratio);
    out.buffer = slice (fitted.buffer, lead, length);

    const int ch = out.buffer.getNumChannels();
    if (kind == Kind::loop)
    {
        if (an.confidence < 0.16)
        {
            // Som contínuo: a cauda depois do fim entra por cima do começo
            const int xf = juce::jmin (length / 4, (int) std::llround (pad * ratio * 0.95));
            for (int c = 0; c < ch; ++c)
            {
                auto* d = out.buffer.getWritePointer (c);
                for (int i = 0; i < xf; ++i)
                {
                    const float t = (float) i / (float) xf;
                    const int tail = lead + length + i;
                    const float x = tail < fitted.buffer.getNumSamples() ? fitted.buffer.getSample (c, tail) : 0.0f;
                    d[i] = d[i] * std::sqrt (t) + x * std::sqrt (1.0f - t);
                }
            }
        }
        else
        {
            // Rítmico: os últimos milissegundos viram o que vinha antes do ataque, sem tocar no ataque
            const int xf = juce::jmin (length / 8, (int) (0.006 * outRate), lead);
            for (int c = 0; c < ch; ++c)
            {
                auto* d = out.buffer.getWritePointer (c);
                for (int i = 0; i < xf; ++i)
                {
                    const float t = (float) (i + 1) / (float) xf;
                    d[length - xf + i] = d[length - xf + i] * (1.0f - t) + fitted.buffer.getSample (c, lead - xf + i) * t;
                }
            }
        }
    }
    else
    {
        const int fade = juce::jmin (length / 8, (int) (0.03 * outRate));
        out.buffer.applyGainRamp (length - fade, fade, 1.0f, 0.0f);
    }
    normalise (out.buffer);
    return out;
}

//==============================================================================
Audio makeTestLoop (Meter m, int bars, double sr)
{
    Audio a;
    a.sampleRate = sr;
    const int len = exactLoopSamples (m, bars, sr);
    a.buffer.setSize (2, len);
    a.buffer.clear();
    juce::Random rnd (7);

    auto add = [&] (double quarters, double secs, auto fn)
    {
        const int at = (int) std::llround (quarters * m.secondsPerQuarter() * sr);
        const int n = juce::jmin ((int) (secs * sr), len - at);
        for (int i = 0; i < n; ++i)
        {
            const float v = (float) fn (i / sr);
            a.buffer.addSample (0, at + i, v);
            a.buffer.addSample (1, at + i, v);
        }
    };
    const double tau = juce::MathConstants<double>::twoPi;
    const double pulse = m.quartersPerPulse(), bar = m.quartersPerBar();
    const int pulses = (int) std::lround (bar / pulse);
    for (int b = 0; b < bars; ++b)
        for (int p = 0; p < pulses; ++p)
        {
            const double q = b * bar + p * pulse;
            if (p % 2 == 0)
                add (q, 0.25, [&] (double t) { return 0.8 * std::exp (-t * 16) * std::sin (tau * (52 * t + 6.0 * (1 - std::exp (-t * 35)) / 2)); });
            else
                add (q, 0.18, [&] (double t) { return std::exp (-t * 26) * (0.45 * (rnd.nextFloat() * 2 - 1) + 0.25 * std::sin (tau * 190 * t)); });
            const int subs = m.compound() ? 3 : 2;
            for (int s = 0; s < subs; ++s)
                add (q + pulse * s / subs, 0.05, [&] (double t) { return 0.18 * std::exp (-t * 90) * (rnd.nextFloat() * 2 - 1); });
        }
    normalise (a.buffer);
    return a;
}

double foldedBpm (double source, double session)
{
    double b = session;
    while (b / source > 1.4143) b *= 0.5;
    while (b / source < 0.7071) b *= 2.0;
    return b;
}

std::vector<float> wavePeaks (const Buffer& b, int points)
{
    std::vector<float> p ((size_t) points);
    const int n = b.getNumSamples();
    for (int i = 0; i < points; ++i)
    {
        const int a = (int) ((juce::int64) n * i / points), e = (int) ((juce::int64) n * (i + 1) / points);
        p[(size_t) i] = b.getMagnitude (a, juce::jmax (1, juce::jmin (n - a, e - a)));
    }
    return p;
}

//==============================================================================
static bool readAll (std::unique_ptr<juce::AudioFormatReader> r, Audio& out)
{
    if (r == nullptr || r->lengthInSamples < 1 || r->lengthInSamples > (juce::int64) (r->sampleRate * 600)) return false;
    out.sampleRate = r->sampleRate;
    out.buffer.setSize (2, (int) r->lengthInSamples);
    out.buffer.clear();
    r->read (&out.buffer, 0, (int) r->lengthInSamples, 0, true, true);
    return true;
}

bool loadAudio (const juce::File& f, Audio& out)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    return readAll (std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (f)), out);
}

bool loadAudio (const juce::MemoryBlock& data, Audio& out)
{
    juce::AudioFormatManager fm;
    fm.registerBasicFormats();
    return readAll (std::unique_ptr<juce::AudioFormatReader> (fm.createReaderFor (std::make_unique<juce::MemoryInputStream> (data, false))), out);
}

bool writeWav (const juce::File& f, const Audio& a, Kind kind, Meter m, int bars)
{
    using W = juce::WavAudioFormat;
    std::unordered_map<juce::String, juce::String> meta;
    const bool loop = kind == Kind::loop;
    // Marca de loop ACID: a DAW reconhece o andamento sem precisar analisar
    meta[W::acidOneShot] = loop ? "0" : "1";
    meta[W::acidRootSet] = "0";
    meta[W::acidStretch] = loop ? "1" : "0";
    meta[W::acidDiskBased] = "0";
    meta[W::acidizerFlag] = "1";
    meta[W::acidRootNote] = "60";
    meta[W::acidBeats] = juce::String (loop ? (int) std::lround (bars * m.quartersPerBar()) : 0);
    meta[W::acidNumerator] = juce::String (m.num);
    meta[W::acidDenominator] = juce::String (m.den);
    meta[W::acidTempo] = juce::String (m.bpm, 4);

    f.getParentDirectory().createDirectory();
    juce::TemporaryFile tmp (f);
    {
        auto fileStream = std::make_unique<juce::FileOutputStream> (tmp.getFile());
        if (! fileStream->openedOk()) return false;
        std::unique_ptr<juce::OutputStream> stream (std::move (fileStream));
        W wav;
        auto writer = wav.createWriterFor (stream, juce::AudioFormatWriterOptions()
                                                       .withSampleRate (a.sampleRate)
                                                       .withNumChannels (a.buffer.getNumChannels())
                                                       .withBitsPerSample (24)
                                                       .withMetadataValues (meta));
        if (writer == nullptr || ! writer->writeFromAudioSampleBuffer (a.buffer, 0, a.buffer.getNumSamples())) return false;
    }
    return tmp.overwriteTargetFileWithTemporary();
}
}
