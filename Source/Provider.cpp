#include "Provider.h"

namespace ms
{
using juce::String;

String explainError (int status, const String& body, Service service)
{
    const String who = service == Service::elevenLabs ? "ElevenLabs" : "fal.ai";
    const auto low = body.toLowerCase();
    if (status == 0)
        return "Sem resposta de " + who + String::fromUTF8 (". Confira a internet e tente de novo.");
    if (low.contains ("balance") || low.contains ("quota") || low.contains ("exhausted") || status == 402)
        return String::fromUTF8 ("Acabaram os créditos da sua conta ") + who + ".";
    if (status == 401 || status == 403)
        return who + String::fromUTF8 (" recusou a chave. Confira em Ajustes se ela foi colada inteira.");
    if (status == 429)
        return who + String::fromUTF8 (" está recebendo pedidos demais. Espere um minuto e tente de novo.");
    if (status == 422 || status == 400)
        return who + String::fromUTF8 (" não aceitou este pedido. Tente descrever o som com outras palavras.");
    return who + " respondeu com erro " + String (status) + ". Tente de novo daqui a pouco.";
}

static bool fetch (const juce::URL& url, bool post, const String& headers, int timeoutMs, int& status,
                   juce::MemoryBlock& out, Cancel& cancel)
{
    status = 0;
    juce::WebInputStream in (url, post);
    in.withExtraHeaders (headers).withConnectionTimeout (timeoutMs).withNumRedirectsToFollow (post ? 0 : 5);
    if (! cancel.attach (&in)) { cancel.attach (nullptr); return false; }

    bool ok = in.connect (nullptr);
    status = in.getStatusCode();
    juce::HeapBlock<char> chunk (65536);
    while (ok && ! cancel.isStopped())
    {
        const int n = in.read (chunk, 65536);
        if (n <= 0) break;
        out.append (chunk, (size_t) n);
        ok = out.getSize() <= 200u * 1024u * 1024u;
    }
    cancel.attach (nullptr);
    return ok && ! cancel.isStopped();
}

Reply Provider::generate (const Request& r, Cancel& stop) const
{
    Reply reply;
    int status = 0;
    juce::MemoryBlock body;
    auto* o = new juce::DynamicObject();
    juce::var json (o);
    const double secs = secondsToAsk (r, maxSeconds());
    const auto type = String ("Content-Type: application/json\r\n");

    if (service == Service::elevenLabs)
    {
        o->setProperty ("text", buildPrompt (r));
        o->setProperty ("duration_seconds", juce::jlimit (0.5, 30.0, secs));
        o->setProperty ("prompt_influence", 0.6);
        o->setProperty ("model_id", "eleven_text_to_sound_v2");
        auto url = juce::URL (elevenBase + "/v1/sound-generation").withPOSTData (juce::JSON::toString (json, true));
        const bool got = fetch (url, true, type + "xi-api-key: " + apiKey, 180000, status, body, stop);
        if (! got || status != 200) { reply.error = explainError (status, body.toString(), service); return reply; }
        reply.data = std::move (body);
        reply.ok = true;
        return reply;
    }

    reply.seed = juce::Random::getSystemRandom().nextInt (2000000000);
    o->setProperty ("prompt", buildPrompt (r));
    o->setProperty ("negative_prompt", negativePrompt (r));
    o->setProperty ("duration", juce::jmax (1.0, secs));
    o->setProperty ("seed", reply.seed);
    o->setProperty ("output_format", "wav");
    auto url = juce::URL (falBase + "/fal-ai/stable-audio-3/medium/text-to-audio").withPOSTData (juce::JSON::toString (json, true));
    const bool got = fetch (url, true, type + "Authorization: Key " + apiKey, 180000, status, body, stop);
    if (! got || status != 200) { reply.error = explainError (status, body.toString(), service); return reply; }

    const auto answer = juce::JSON::parse (body.toString());
    const auto link = answer["audio"]["url"].toString();
    // Só baixa por conexão segura (ou do servidor de teste)
    if (! (link.startsWith ("https://") || (falBase.startsWith ("http://127.0.0.1") && link.startsWith (falBase))))
    {
        reply.error = String::fromUTF8 ("A IA respondeu sem o áudio. Tente de novo.");
        return reply;
    }
    if (! fetch (juce::URL (link), false, {}, 120000, status, reply.data, stop) || status != 200)
    {
        reply.error = String::fromUTF8 ("O áudio ficou pronto, mas o download falhou. Confira a internet e tente de novo.");
        return reply;
    }
    reply.ok = true;
    return reply;
}
}
