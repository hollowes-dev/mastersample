#include "Prompt.h"
#include <map>

namespace ms
{
using juce::String;

static const char* const namesPt[] = { "", "Dó", "Dó#", "Ré", "Mib", "Mi", "Fá", "Fá#", "Sol", "Láb", "Lá", "Sib", "Si" };
static const char* const namesEn[] = { "", "C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B" };

String keyName (int k, bool minor)
{
    return k <= 0 || k > 12 ? String() : String::fromUTF8 (namesPt[k]) + (minor ? " menor" : " maior");
}
String shortKey (int k, bool minor)
{
    return k <= 0 || k > 12 ? String() : String (namesEn[k]) + (minor ? "m" : "");
}

String stripAccents (String s)
{
    return s.toLowerCase().replaceCharacters (String::fromUTF8 ("áàâãäéèêëíìîïóòôõöúùûüçñ"), "aaaaaeeeeiiiiooooouuuucn");
}

static const std::map<String, const char*>& words()
{
    static const std::map<String, const char*> w {
        // ritmos
        {"samba","samba"},{"samba enredo","samba-enredo batucada"},{"baiao","baião"},{"forro","forró"},{"xote","xote forró"},{"xaxado","xaxado"},
        {"piseiro","piseiro brazilian forró"},{"arrocha","arrocha brazilian romantic"},{"axe","axé bahia"},{"frevo","frevo brazilian carnival"},
        {"maracatu","maracatu afro-brazilian percussion"},{"pagode","pagode samba"},{"pagodao","pagodão baiano"},{"funk carioca","baile funk"},
        {"funk","baile funk"},{"funk americano","american funk"},{"brega funk","brega funk brazilian"},{"brega","brega"},{"sertanejo","sertanejo brazilian country"},
        {"vaneira","vaneira gaúcha"},{"ijexa","ijexá afro-brazilian"},{"mpb","MPB brazilian pop"},{"bossa","bossa nova"},{"marchinha","brazilian carnival march"},
        {"louvor","worship"},{"adoracao","worship"},{"gospel","gospel"},{"valsa","waltz"},{"balada","ballad"},{"natalino","christmas"},{"natalina","christmas"},{"natal","christmas"},
        // bateria e percussão
        {"bateria","drums"},{"baterias","drums"},{"batida","drum beat"},{"batera","drums"},{"levada","groove"},{"levada de bateria","drum groove"},{"virada","drum fill"},{"virada de bateria","drum fill"},
        {"bumbo","kick drum"},{"caixa","snare drum"},{"chimbal","hi-hat"},{"chimbau","hi-hat"},{"contratempo","hi-hat"},{"prato","cymbal"},{"pratos","cymbals"},{"prato de ataque","crash cymbal"},
        {"conducao","ride cymbal"},{"surdo","surdo drum"},{"tamborim","tamborim"},{"pandeiro","pandeiro"},{"cuica","cuíca"},{"zabumba","zabumba drum"},{"triangulo","triangle"},
        {"agogo","agogô bells"},{"atabaque","atabaque conga drums"},{"timbal","timbal hand drum"},{"repique","repinique drum"},{"ganza","shaker"},{"chocalho","shaker"},{"percussao","percussion"},
        {"palma","hand clap"},{"palmas","hand claps"},{"estalo","finger snap"},{"estalos","finger snaps"},{"tom","tom"},{"tons","toms"},{"vassourinha","brushed drums"},{"vassourinhas","brushed drums"},
        {"bateria eletronica","drum machine"},{"meia lua","tambourine"},{"pandeirola","tambourine"},{"moringa","udu drum"},{"berimbau","berimbau"},
        // cordas
        {"baixo","bass guitar"},{"contrabaixo","upright bass"},{"baixolao","acoustic bass guitar"},{"baixo sintetizado","synth bass"},{"synth bass","synth bass"},
        {"guitarra","electric guitar"},{"guitarras","electric guitars"},{"violao","acoustic guitar"},{"violoes","acoustic guitars"},{"violao de nylon","nylon-string guitar"},{"violao de aco","steel-string acoustic guitar"},
        {"cavaquinho","cavaquinho"},{"cavaco","cavaquinho"},{"viola caipira","brazilian ten-string viola"},{"bandolim","mandolin"},{"violino","violin"},{"violinos","violins"},{"viola","viola"},{"violoncelo","cello"},
        {"cordas","string ensemble"},{"harpa","harp"},{"dedilhado","fingerpicked arpeggio"},{"dedilhada","fingerpicked"},{"palhetada","strummed"},{"batida de violao","acoustic guitar strumming"},{"riff","riff"},{"solo","solo"},
        {"slide","slide guitar"},{"abafada","palm-muted"},{"abafado","muted"},{"limpa","clean"},{"limpo","clean"},{"distorcida","distorted"},{"distorcido","distorted"},{"com delay","with delay"},
        // teclas, sopros, vozes
        {"teclado","keyboard"},{"piano","piano"},{"piano de cauda","grand piano"},{"piano eletrico","electric piano"},{"orgao","organ"},{"orgao hammond","hammond organ"},{"sanfona","accordion"},{"acordeon","accordion"},
        {"sintetizador","synthesizer"},{"sintetizadores","synthesizers"},{"pad","synth pad"},{"arpejo","arpeggio"},{"acordes","chords"},{"acorde","chord"},{"melodia","melody"},{"cravo","harpsichord"},{"caixinha de musica","music box"},{"sinos","bells"},{"sino","bell"},
        {"metais","brass section"},{"naipe de metais","brass section"},{"trompete","trumpet"},{"trombone","trombone"},{"saxofone","saxophone"},{"sax","saxophone"},{"flauta","flute"},{"gaita","harmonica"},{"clarinete","clarinet"},{"sopros","woodwinds"},
        {"voz","vocal"},{"vozes","vocals"},{"vocal","vocal"},{"vocais","vocals"},{"coro","choir"},{"coral","choir"},{"voz feminina","female vocal"},{"voz masculina","male vocal"},{"grito","shout"},{"sussurro","whisper"},
        // efeitos
        {"efeito","sound effect"},{"efeitos","sound effects"},{"subida","riser"},{"crescente","riser"},{"descida","downlifter"},{"impacto","impact hit"},{"transicao","transition"},{"varredura","sweep"},{"ruido","noise"},{"ruido branco","white noise"},
        {"explosao","explosion"},{"trovao","thunder"},{"chuva","rain"},{"vento","wind"},{"mar","ocean waves"},{"passaros","birds"},{"ambiencia","ambience"},{"ambiente","ambient"},{"vinil","vinyl"},{"chiado de vinil","vinyl crackle"},{"reverso","reversed"},{"invertido","reversed"},{"risada","laughter"},{"aplausos","applause"},{"plateia","crowd"},{"torcida","stadium crowd"},
        // adjetivos
        {"seco","dry"},{"seca","dry"},{"molhado","wet reverb"},{"pesado","heavy"},{"pesada","heavy"},{"leve","light"},{"suave","soft"},{"macio","smooth"},{"macia","smooth"},{"quente","warm"},{"frio","cold"},{"brilhante","bright"},{"escuro","dark"},{"escura","dark"},{"sombrio","dark"},{"sombria","dark"},
        {"grave","low"},{"graves","deep low end"},{"agudo","high-pitched"},{"aguda","high-pitched"},{"rapido","fast"},{"rapida","fast"},{"lento","slow"},{"lenta","slow"},{"antigo","vintage"},{"antiga","vintage"},{"retro","retro"},{"moderno","modern"},{"moderna","modern"},{"anos 80","80s"},{"anos 90","90s"},{"anos 70","70s"},{"anos 60","60s"},
        {"triste","sad"},{"alegre","happy"},{"animado","upbeat"},{"animada","upbeat"},{"emocionante","emotional"},{"epico","epic"},{"epica","epic"},{"romantico","romantic"},{"romantica","romantic"},{"calmo","calm"},{"calma","calm"},{"agressivo","aggressive"},{"agressiva","aggressive"},{"dancante","danceable"},{"simples","simple"},{"minimalista","minimal"},{"cheio","full"},{"cheia","full"},{"grande","big"},{"pequeno","small"},{"curto","short"},{"curta","short"},{"longo","long"},{"longa","long"},
        {"acustico","acoustic"},{"acustica","acoustic"},{"eletronico","electronic"},{"eletronica","electronic"},{"eletrico","electric"},{"eletrica","electric"},{"sujo","dirty"},{"suja","dirty"},{"organico","organic"},{"organica","organic"},{"sincopado","syncopated"},{"sincopada","syncopated"},{"suingado","swung"},{"suingada","swung"},{"suingue","swing"},{"swingado","swung"},{"swingada","swung"},{"tribal","tribal"},{"brasileiro","brazilian"},{"brasileira","brazilian"},{"nordestino","northeastern brazilian"},{"nordestina","northeastern brazilian"},{"africano","african"},{"africana","african"},{"latino","latin"},{"latina","latin"},{"espacial","spacious"},{"atmosferico","atmospheric"},{"atmosferica","atmospheric"},
        // ligação
        {"de","" },{"do",""},{"da",""},{"dos",""},{"das",""},{"um",""},{"uma",""},{"o",""},{"a",""},{"os",""},{"as",""},{"em","in"},{"no","in"},{"na","in"},{"com","with"},{"sem","without"},{"e","and"},{"para","for"},{"pra","for"},{"estilo","style"},{"tipo","like"},{"som","sound"},{"muito","very"},{"bem","very"},{"mais","more"},{"igreja","church"},{"estudio","studio"},{"palco","live stage"},{"show","live concert"},{"musica","music"},{"toque","playing"},{"groove","groove"},{"quero",""},{"preciso",""},{"loop","loop"},{"que",""},{"meio","slightly"}
    };
    return w;
}

String toEnglish (const String& text)
{
    juce::StringArray tokens;
    tokens.addTokens (text.replaceCharacters (";\n\t", ",  ").replace (",", " , "), " ", "\"");
    tokens.removeEmptyStrings();

    juce::StringArray out;
    for (int i = 0; i < tokens.size();)
    {
        if (tokens[i] == ",") { if (out.size() && out[out.size() - 1] != ",") out.add (","); ++i; continue; }

        bool found = false;
        for (int n = juce::jmin (4, tokens.size() - i); n >= 1 && ! found; --n)
        {
            auto it = words().find (stripAccents (tokens.joinIntoString (" ", i, n)));
            if (it != words().end())
            {
                if (it->second[0] != 0) out.add (String::fromUTF8 (it->second));
                i += n;
                found = true;
            }
        }
        if (! found) out.add (tokens[i++]);
    }
    return out.joinIntoString (" ").replace (" ,", ",").trim();
}

String categoryOf (const String& english)
{
    const auto e = " " + stripAccents (english) + " ";
    auto has = [&] (std::initializer_list<const char*> list)
    {
        for (auto* w : list) if (e.contains (w)) return true;
        return false;
    };
    if (has ({ "riser", "downlifter", "impact", "transition", "sweep", "noise", "effect", "ambience", "crowd", "applause", "rain", "thunder", "explosion", "crackle" })) return "Efeitos";
    if (has ({ "synth bass", " bass ", "bass guitar", "upright bass", "808", " sub " })) return "Baixo";
    if (has ({ "guitar", "cavaquinho", "mandolin", "ten-string", "banjo", "ukulele" })) return "Guitarra e violao";
    if (has ({ "percussion", "shaker", "pandeiro", "tamborim", "conga", "bongo", "clap", "snap", "surdo", "zabumba", "triangle", "tambourine", "agogo", "timbal", "berimbau", "cuica", "repinique", "udu", "maracatu", "batucada" })) return "Percussao";
    if (has ({ "drum", "kick", "snare", "hi-hat", "cymbal", "beat", " toms", "breakbeat" })) return "Bateria";
    if (has ({ "vocal", "choir", "voice", "whisper", "shout" })) return "Vozes";
    if (has ({ "piano", "keyboard", "organ", "accordion", "rhodes", "wurlitzer", "harpsichord", "music box" })) return "Teclas";
    if (has ({ "synth", " pad ", "pluck", "arpeggio", " lead " })) return "Synth";
    if (has ({ "string", "violin", "cello", "brass", "trumpet", "sax", "flute", "trombone", "clarinet", "woodwind", "harp" })) return "Orquestra";
    return "Outros";
}

double loopSeconds (const Request& r)
{
    return r.bars * r.meter.quartersPerBar() * r.meter.secondsPerQuarter();
}

double secondsToAsk (const Request& r, double maxSeconds)
{
    if (r.kind == Kind::oneShot) return juce::jmin (4.0, maxSeconds);
    const double base = loopSeconds (r);
    if (r.kind == Kind::effect) return juce::jlimit (1.0, maxSeconds, base);
    return juce::jlimit (2.0, maxSeconds, std::ceil (base * 1.06 + juce::jmax (1.0, 2 * r.meter.secondsPerQuarter())));
}

String buildPrompt (const Request& r)
{
    juce::StringArray p;
    p.add (toEnglish (r.text));
    const auto key = r.key > 0 ? "key of " + String (namesEn[r.key]) + (r.minor ? " minor" : " major") : String();

    if (r.kind == Kind::oneShot)
    {
        p.add ("single one-shot sample, one hit only, starts immediately, isolated, clean studio recording");
        if (key.isNotEmpty()) p.add ("tuned to " + String (namesEn[r.key]));
    }
    else
    {
        const auto bpm = r.meter.pulseBpm();
        const auto bpmText = std::abs (bpm - std::round (bpm)) < 0.05 ? String ((int) std::round (bpm)) : String (bpm, 1);
        p.add (bpmText + " BPM");
        p.add (String (r.meter.num) + "/" + String (r.meter.den) + (r.meter.compound() ? " time, compound triplet feel" : " time signature"));
        if (key.isNotEmpty()) p.add (key);
        if (r.kind == Kind::loop)
            p.add (String (r.bars) + "-bar loop, steady tempo locked to the grid, starts on the downbeat, isolated, professional studio sample pack quality");
        else
            p.add ("transition effect lasting " + String (loopSeconds (r), 1) + " seconds, isolated, professional studio quality");
    }
    return p.joinIntoString (", ");
}

String negativePrompt (const Request& r)
{
    const auto e = toEnglish (r.text).toLowerCase();
    String n = "low quality, distortion artifacts, clipping, background hiss";
    if (r.kind == Kind::loop) n << ", tempo changes, fade in, fade out, silence, count-in";
    if (! (e.contains ("vocal") || e.contains ("choir") || e.contains ("voice"))) n << ", vocals, speech";
    return n;
}
}
