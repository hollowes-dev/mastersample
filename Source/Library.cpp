#include "Library.h"

namespace ms
{
using juce::String;
using juce::var;

Library::Library (juce::File r) : folder (std::move (r)) {}

static String cleanName (const String& s)
{
    String out;
    for (auto c : s) out << (juce::CharacterFunctions::isLetterOrDigit (c) || c == ' ' || c == '-' ? String::charToString (c) : String (" "));
    out = out.trim();
    while (out.contains ("  ")) out = out.replace ("  ", " ");
    if (out.length() > 48) out = out.substring (0, 48).upToLastOccurrenceOf (" ", false, false);
    return out.isEmpty() ? "Sample" : out.substring (0, 1).toUpperCase() + out.substring (1);
}

String Library::stem (const Item& i) const { return cleanName (i.text) + " " + i.id.substring (0, 4); }

juce::File Library::fileFor (const Item& i, double bpm) const
{
    String n = stem (i);
    if (i.request.kind != Kind::oneShot)
        n << " " << String (bpm, 2).trimCharactersAtEnd ("0").trimCharactersAtEnd (".").replace (".", "_") << "bpm " << i.request.bars << "c";
    if (auto k = shortKey (i.request.key, i.request.minor); k.isNotEmpty()) n << " " << k.replace ("#", "s");
    return folder.getChildFile (i.category).getChildFile (n + ".wav");
}

void Library::removeStaleFiles (const Item& i, const juce::File& keep) const
{
    for (auto& f : folder.getChildFile (i.category).findChildFiles (juce::File::findFiles, false, stem (i) + "*.wav"))
        if (f != keep && ! i.usedFiles.contains (f.getFileName()))
            f.deleteFile();
}

bool Library::save (const Item& i) const
{
    auto* o = new juce::DynamicObject();
    var v (o);
    o->setProperty ("id", i.id);
    o->setProperty ("text", i.text);
    o->setProperty ("category", i.category);
    o->setProperty ("service", i.service);
    o->setProperty ("created", i.created);
    o->setProperty ("favourite", i.favourite);
    o->setProperty ("kind", (int) i.request.kind);
    o->setProperty ("bars", i.request.bars);
    o->setProperty ("bpm", i.request.meter.bpm);
    o->setProperty ("num", i.request.meter.num);
    o->setProperty ("den", i.request.meter.den);
    o->setProperty ("key", i.request.key);
    o->setProperty ("minor", i.request.minor);
    o->setProperty ("sourceBpm", i.analysis.sourceBpm);
    o->setProperty ("start", i.analysis.startSeconds);
    o->setProperty ("confidence", i.analysis.confidence);
    juce::Array<var> used;
    for (auto& f : i.usedFiles) used.add (f);
    o->setProperty ("used", used);
    juce::Array<var> wave;
    for (auto x : i.peaks) wave.add (juce::roundToInt (x * 100.0f));
    o->setProperty ("wave", wave);
    auto f = data (i, ".json");
    f.getParentDirectory().createDirectory();
    return f.replaceWithText (juce::JSON::toString (v));
}

std::vector<Item::Ptr> Library::loadAll() const
{
    std::vector<Item::Ptr> all;
    for (auto& f : folder.getChildFile (".dados").findChildFiles (juce::File::findFiles, false, "*.json"))
    {
        const auto v = juce::JSON::parse (f);
        if (! v.isObject() || v["id"].toString() != f.getFileNameWithoutExtension()) continue;
        Item::Ptr i = new Item();
        i->id = v["id"].toString();
        i->text = v["text"].toString();
        i->category = juce::File::createLegalFileName (v["category"].toString());
        if (i->category.isEmpty()) i->category = "Outros";
        i->service = v["service"].toString();
        i->created = (juce::int64) v["created"];
        i->favourite = (bool) v["favourite"];
        auto& r = i->request;
        r.text = i->text;
        r.kind = (Kind) juce::jlimit (0, 2, (int) v["kind"]);
        r.bars = juce::jlimit (1, 32, (int) v["bars"]);
        r.meter.bpm = juce::jlimit (20.0, 400.0, (double) v["bpm"]);
        r.meter.num = juce::jlimit (1, 32, (int) v["num"]);
        r.meter.den = juce::jlimit (1, 32, (int) v["den"]);
        r.key = juce::jlimit (0, 12, (int) v["key"]);
        r.minor = (bool) v["minor"];
        i->analysis.sourceBpm = juce::jlimit (10.0, 600.0, (double) v["sourceBpm"]);
        i->analysis.startSeconds = v["start"];
        i->analysis.confidence = v["confidence"];
        if (auto* a = v["used"].getArray()) for (auto& u : *a) i->usedFiles.add (u.toString());
        if (auto* a = v["wave"].getArray())
            for (auto& x : *a) i->peaks.push_back (juce::jlimit (0.0f, 1.0f, (float) (int) x / 100.0f));
        all.push_back (i);
    }
    std::sort (all.begin(), all.end(), [] (auto& a, auto& b) { return a->created > b->created; });
    return all;
}

bool Library::add (Item& i, const juce::MemoryBlock& original)
{
    auto f = data (i, ".audio");
    f.getParentDirectory().createDirectory();
    return f.replaceWithData (original.getData(), original.getSize()) && save (i);
}

bool Library::addAudio (Item& i, const Audio& a)
{
    auto f = data (i, ".audio");
    f.getParentDirectory().createDirectory();
    return writeWav (f, a, i.request.kind, i.request.meter, i.request.bars) && save (i);
}

bool Library::loadOriginal (const Item& i, Audio& a) const
{
    juce::MemoryBlock m;    // pelo conteúdo, porque pode ser WAV ou MP3
    return data (i, ".audio").loadFileAsData (m) && loadAudio (m, a);
}

void Library::remove (const Item& i) const
{
    for (auto& f : folder.getChildFile (i.category).findChildFiles (juce::File::findFiles, false, stem (i) + "*.wav"))
        if (! i.usedFiles.contains (f.getFileName())) f.moveToTrash();
    data (i, ".audio").moveToTrash();
    data (i, ".json").moveToTrash();
}
}
