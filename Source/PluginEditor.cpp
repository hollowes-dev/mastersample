#include "PluginEditor.h"
#include <BinaryData.h>

namespace ms
{
using juce::String;
using juce::Graphics;
static String u8 (const char* s) { return String::fromUTF8 (s); }

//== Visual ====================================================================
Look::Look()
{
    using namespace juce;
    regular = Typeface::createSystemTypefaceFor (BinaryData::InterRegular_ttf, BinaryData::InterRegular_ttfSize);
    semi    = Typeface::createSystemTypefaceFor (BinaryData::InterSemi_ttf, BinaryData::InterSemi_ttfSize);
    display = Typeface::createSystemTypefaceFor (BinaryData::ChakraBold_ttf, BinaryData::ChakraBold_ttfSize);
    setDefaultSansSerifTypeface (regular);

    setColour (ComboBox::backgroundColourId, col::raised);
    setColour (ComboBox::textColourId, col::text);
    setColour (ComboBox::arrowColourId, col::dim);
    setColour (PopupMenu::backgroundColourId, col::raised);
    setColour (PopupMenu::textColourId, col::text);
    setColour (PopupMenu::highlightedBackgroundColourId, col::green);
    setColour (PopupMenu::highlightedTextColourId, col::bg);
    setColour (TextEditor::backgroundColourId, col::panel);
    setColour (TextEditor::textColourId, col::text);
    setColour (TextEditor::outlineColourId, col::line);
    setColour (TextEditor::focusedOutlineColourId, col::green);
    setColour (TextEditor::highlightColourId, col::green.withAlpha (0.35f));
    setColour (TextEditor::highlightedTextColourId, col::text);
    setColour (CaretComponent::caretColourId, col::green);
    setColour (Label::textColourId, col::text);
    setColour (ListBox::backgroundColourId, Colours::transparentBlack);
}

void Look::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, juce::ComboBox& c)
{
    juce::Rectangle<float> r (0, 0, (float) w, (float) h);
    g.setColour (c.isMouseOver (true) ? col::raised.brighter (0.06f) : col::raised);
    g.fillRoundedRectangle (r, 7);
    if (c.hasKeyboardFocus (true)) { g.setColour (col::green); g.drawRoundedRectangle (r.reduced (0.75f), 7, 1.5f); }
    juce::Path p;
    const float x = (float) w - 17, y = (float) h / 2;
    p.startNewSubPath (x - 4, y - 2); p.lineTo (x, y + 2.5f); p.lineTo (x + 4, y - 2);
    g.setColour (col::dim);
    g.strokePath (p, juce::PathStrokeType (1.8f));
}
void Look::positionComboBoxText (juce::ComboBox& c, juce::Label& l)
{
    l.setBounds (8, 0, c.getWidth() - 32, c.getHeight());
    l.setFont (strong (15));
}
void Look::drawLinearSlider (Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider::SliderStyle, juce::Slider& s)
{
    const float cy = (float) y + (float) h / 2;
    g.setColour (col::line);
    g.fillRoundedRectangle ((float) x, cy - 2, (float) w, 4, 2);
    g.setColour (col::dim);
    g.fillRoundedRectangle ((float) x, cy - 2, pos - (float) x, 4, 2);
    g.setColour (s.isMouseOverOrDragging() || s.hasKeyboardFocus (true) ? col::green : col::text);
    g.fillEllipse (pos - 7, cy - 7, 14, 14);
}
juce::Rectangle<int> Look::getTooltipBounds (const String& t, juce::Point<int> p, juce::Rectangle<int> area)
{
    const int w = (int) juce::GlyphArrangement::getStringWidth (body (14), t) + 22, h = 28;
    return juce::Rectangle<int> (p.x + 10, p.y + 18, w, h).constrainedWithin (area);
}
void Look::drawTooltip (Graphics& g, const String& t, int w, int h)
{
    g.fillAll (col::raised);
    g.setColour (col::line); g.drawRect (0, 0, w, h);
    g.setColour (col::text); g.setFont (body (14));
    g.drawText (t, 0, 0, w, h, juce::Justification::centred);
}
void Look::drawScrollbar (Graphics& g, juce::ScrollBar&, int x, int y, int w, int h, bool vertical, int start, int size, bool over, bool)
{
    g.setColour (over ? col::dim : col::line);
    if (vertical) g.fillRoundedRectangle ((float) x + (float) w - 6, (float) (y + start), 5, (float) size, 2.5f);
    else g.fillRoundedRectangle ((float) (x + start), (float) y + (float) h - 6, (float) size, 5, 2.5f);
}

void drawGlyph (Graphics& g, Glyph k, juce::Rectangle<float> r, juce::Colour c)
{
    juce::Path p;
    const auto m = r.getCentre();
    const float u = juce::jmin (r.getWidth(), r.getHeight()) / 16.0f;     // desenhado numa grade de 16
    auto X = [&] (float v) { return m.x + (v - 8) * u; };
    auto Y = [&] (float v) { return m.y + (v - 8) * u; };
    const juce::PathStrokeType pen (1.6f * u, juce::PathStrokeType::curved, juce::PathStrokeType::rounded);
    g.setColour (c);
    switch (k)
    {
        case Glyph::play:
            p.addTriangle (X (4), Y (2.2f), X (13.8f), Y (8), X (4), Y (13.8f));
            g.fillPath (p); return;
        case Glyph::stop:
            g.fillRoundedRectangle (X (3.4f), Y (3.4f), 9.2f * u, 9.2f * u, 1.4f * u); return;
        case Glyph::star: case Glyph::starFull:
            p.addStar ({ X (8), Y (8.6f) }, 5, 3.0f * u, 6.6f * u);
            if (k == Glyph::starFull) g.fillPath (p); else g.strokePath (p, juce::PathStrokeType (1.4f * u, juce::PathStrokeType::curved));
            return;
        case Glyph::again:
            p.addCentredArc (X (8), Y (8), 5.4f * u, 5.4f * u, 0, 0.9f, 5.9f, true);
            p.startNewSubPath (X (12.6f), Y (1.6f)); p.lineTo (X (12.4f), Y (5)); p.lineTo (X (9), Y (4.8f));
            break;
        case Glyph::trash:
            p.startNewSubPath (X (2.6f), Y (4.2f)); p.lineTo (X (13.4f), Y (4.2f));
            p.startNewSubPath (X (6), Y (4)); p.lineTo (X (6.3f), Y (2.2f)); p.lineTo (X (9.7f), Y (2.2f)); p.lineTo (X (10), Y (4));
            p.startNewSubPath (X (4), Y (4.4f)); p.lineTo (X (4.7f), Y (13.8f)); p.lineTo (X (11.3f), Y (13.8f)); p.lineTo (X (12), Y (4.4f));
            break;
        case Glyph::gear:
            // Três controles deslizantes, como numa mesa
            for (int i = 0; i < 3; ++i)
            {
                const float y = 3.4f + 4.6f * (float) i, knob = i == 1 ? 10.6f : 5.4f;
                p.startNewSubPath (X (1.8f), Y (y)); p.lineTo (X (knob - 1.9f), Y (y));
                p.startNewSubPath (X (knob + 1.9f), Y (y)); p.lineTo (X (14.2f), Y (y));
                p.addEllipse (X (knob - 1.7f), Y (y - 1.7f), 3.4f * u, 3.4f * u);
            }
            break;
        case Glyph::close:
            p.startNewSubPath (X (4), Y (4)); p.lineTo (X (12), Y (12)); p.startNewSubPath (X (12), Y (4)); p.lineTo (X (4), Y (12)); break;
        case Glyph::folder: case Glyph::none: return;
    }
    g.strokePath (p, pen);
}

//== Peças =====================================================================
Btn::Btn (const String& label, Style s, Glyph gl) : juce::Button (label), style (s), glyph (gl)
{
    setButtonText (label);
    if (s == icon) setTooltip (label);
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    setWantsKeyboardFocus (true);
    setMouseClickGrabsKeyboardFocus (false);
}
int Btn::idealWidth() const
{
    auto* l = dynamic_cast<Look*> (&getLookAndFeel());
    return l == nullptr ? 100 : (int) juce::GlyphArrangement::getStringWidth (l->strong (15), getButtonText()) + 30;
}
void Btn::paintButton (Graphics& g, bool over, bool down)
{
    auto& l = static_cast<Look&> (getLookAndFeel());
    auto r = getLocalBounds().toFloat();
    if (style == icon)
    {
        if (over || down) { g.setColour (col::text.withAlpha (down ? 0.14f : 0.08f)); g.fillRoundedRectangle (r, 7); }
        drawGlyph (g, glyph, r.withSizeKeepingCentre (17, 17), over ? tint.brighter (0.4f) : tint);
    }
    else
    {
        const auto base = style == primary ? col::green : col::raised;
        g.setColour (! isEnabled() ? col::raised : down ? base.darker (0.15f) : over ? base.brighter (style == primary ? 0.15f : 0.07f) : base);
        g.fillRoundedRectangle (r, 8);
        g.setColour (! isEnabled() ? col::dim : style == primary ? col::bg : col::text);
        g.setFont (l.strong (15));
        g.drawText (getButtonText(), getLocalBounds(), juce::Justification::centred);
    }
    if (hasKeyboardFocus (false)) { g.setColour (style == primary ? col::text : col::green); g.drawRoundedRectangle (r.reduced (1), 7, 1.6f); }
}

struct Hit : public juce::Button
{
    explicit Hit (const String& n) : juce::Button (n) {}
    void paintButton (Graphics& g, bool, bool) override
    {
        if (hasKeyboardFocus (false)) { g.setColour (col::green); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 6, 1.5f); }
    }
};

Segments::Segments (const String& name, juce::StringArray n) : names (std::move (n))
{
    setTitle (name);
    for (int i = 0; i < names.size(); ++i)
    {
        auto* b = hits.add (new Hit (names[i]));
        b->setMouseCursor (juce::MouseCursor::PointingHandCursor);
        b->setMouseClickGrabsKeyboardFocus (false);
        b->setWantsKeyboardFocus (true);
        b->onClick = [this, i] { set (i, true); };
        addAndMakeVisible (b);
    }
}
void Segments::set (int v, bool notify)
{
    const bool changed = v != value;
    value = v;
    repaint();
    if (notify && changed && onChange) onChange (v);
}
void Segments::resized()
{
    for (int i = 0; i < hits.size(); ++i)
        hits[i]->setBounds (getWidth() * i / hits.size(), 0, getWidth() / hits.size(), getHeight());
}
void Segments::paint (Graphics& g)
{
    auto& l = static_cast<Look&> (getLookAndFeel());
    g.setColour (col::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 8);
    for (int i = 0; i < names.size(); ++i)
    {
        auto r = hits[i]->getBounds().toFloat();
        if (i == value) { g.setColour (col::raised.brighter (0.1f)); g.fillRoundedRectangle (r.reduced (3), 6); }
        g.setColour (i == value ? col::text : col::dim);
        g.setFont (l.strong (15));
        g.drawText (names[i], r, juce::Justification::centred);
    }
}

//== Linha de um sample ========================================================
Row::Row (Editor& e) : ed (e)
{
    for (auto* b : { &play, &star, &again, &bin }) addAndMakeVisible (b);
    play.tint = col::text;
    play.onClick  = [this] { if (item != nullptr) ed.proc.togglePlay (item->id); };
    star.onClick  = [this] { if (item != nullptr) ed.proc.setFavourite (item->id, ! item->favourite); };
    again.onClick = [this] { if (item != nullptr) ed.generateLike (*item); };
    bin.onClick   = [this] { if (item != nullptr) { const auto id = item->id; auto& p = ed.proc; juce::MessageManager::callAsync ([&p, id, safe = juce::Component::SafePointer<Editor> (&ed)] { if (safe != nullptr) p.remove (id); }); } };
}
void Row::set (Item::Ptr i)
{
    item = i;
    const bool ready = i->state == Item::State::ready;
    play.setVisible (ready);
    star.setVisible (ready);
    again.setVisible (i->state != Item::State::generating);
    bin.setVisible (i->state != Item::State::generating);
    const bool on = ed.proc.isArmed (i->id);
    play.glyph = on ? Glyph::stop : Glyph::play;
    play.tint = on ? col::green : col::text;
    play.setTooltip (on ? "Parar" : "Tocar");
    star.glyph = i->favourite ? Glyph::starFull : Glyph::star;
    star.tint = i->favourite ? col::amber : col::dim;
    again.setTooltip (i->state == Item::State::failed ? "Tentar de novo" : "Gerar outro parecido");
    setMouseCursor (ready ? juce::MouseCursor::DraggingHandCursor : juce::MouseCursor::NormalCursor);
    setTooltip (ready ? "Arraste para a pista" : String());
    repaint();
}
juce::Rectangle<int> Row::wave() const
{
    auto r = getLocalBounds().withTrimmedBottom (6);
    const int left = 52 + juce::jlimit (190, 330, getWidth() * 30 / 100);
    return r.withLeft (left).withTrimmedRight (124).reduced (0, 9);
}
void Row::resized()
{
    const int h = getHeight() - 6;
    play.setBounds (8, (h - 38) / 2, 38, 38);
    auto r = getLocalBounds().withHeight (h).removeFromRight (114).withTrimmedRight (6).withSizeKeepingCentre (108, 34);
    star.setBounds (r.removeFromLeft (36));
    again.setBounds (r.removeFromLeft (36));
    bin.setBounds (r);
}
void Row::paint (Graphics& g)
{
    if (item == nullptr) return;
    auto& l = ed.look;
    auto r = getLocalBounds().withTrimmedBottom (6).toFloat();
    const bool chosen = ed.proc.selected() == item->id;
    g.setColour (chosen ? col::raised : isMouseOver (true) ? col::panel.brighter (0.05f) : col::panel);
    g.fillRoundedRectangle (r, 9);

    const auto w = wave();
    auto textArea = juce::Rectangle<int> (54, 0, w.getX() - 54 - 16, (int) r.getHeight());
    g.setColour (col::text);
    g.setFont (l.strong (15.5f));
    g.drawText (item->text, textArea.withTrimmedBottom (textArea.getHeight() / 2).translated (0, 5), juce::Justification::centredLeft, true);

    juce::StringArray meta;
    const auto& q = item->request;
    if (q.kind == Kind::oneShot) meta.add ("One-shot");
    else meta.add (String (q.bars) + (q.bars == 1 ? " compasso" : " compassos"));
    if (q.kind == Kind::effect) meta.add ("Efeito");
    if (q.key > 0) meta.add (shortKey (q.key, q.minor));
    meta.add (item->category == "Guitarra e violao" ? u8 ("Guitarra e violão") : item->category == "Percussao" ? u8 ("Percussão") : item->category);
    g.setColour (col::dim);
    g.setFont (l.body (13.5f));
    g.drawText (meta.joinIntoString (u8 (" · ")), textArea.withTrimmedTop (textArea.getHeight() / 2).translated (0, -5), juce::Justification::centredLeft, true);

    if (item->state == Item::State::failed)
    {
        g.setColour (col::red);
        g.setFont (l.body (14));
        g.drawFittedText (item->error, w, juce::Justification::centredLeft, 2, 1.0f);
        return;
    }

    const auto wf = w.toFloat();
    if (item->state == Item::State::generating)
    {
        const double t = juce::Time::getMillisecondCounterHiRes() / 1000.0;
        const int n = (int) wf.getWidth() / 5;
        for (int i = 0; i < n; ++i)
        {
            const float a = 0.5f + 0.5f * (float) std::sin (t * 4.0 - i * 0.22);
            const float h = 4 + a * wf.getHeight() * 0.55f;
            g.setColour (col::green.withAlpha (0.18f + 0.45f * a));
            g.fillRoundedRectangle (wf.getX() + (float) i * 5, wf.getCentreY() - h / 2, 2.5f, h, 1.2f);
        }
        return;
    }

    // Grade de compassos e tempos por trás da onda
    if (q.kind != Kind::oneShot)
    {
        const int pulses = juce::jmax (1, (int) std::lround (q.meter.quartersPerBar() / q.meter.quartersPerPulse()));
        const int total = q.bars * pulses;
        for (int i = 0; i <= total; ++i)
        {
            const bool bar = i % pulses == 0;
            if (! bar && wf.getWidth() / (float) total < 7) continue;
            g.setColour (bar ? col::dim.withAlpha (0.55f) : col::line);
            const float x = wf.getX() + wf.getWidth() * (float) i / (float) total;
            g.drawVerticalLine (juce::jmin ((int) x, w.getRight() - 1), wf.getY(), wf.getBottom());
        }
    }
    const auto& pk = item->peaks;
    const float pos = chosen ? ed.proc.playPosition() : 0.0f;
    const bool moving = chosen && pos > 0;
    if (! pk.empty())
    {
        const int n = juce::jmax (1, (int) (wf.getWidth() / 3));
        for (int i = 0; i < n; ++i)
        {
            const size_t a = (size_t) i * pk.size() / (size_t) n, e = juce::jmax (a + 1, (size_t) (i + 1) * pk.size() / (size_t) n);
            float v = 0;
            for (size_t k = a; k < e && k < pk.size(); ++k) v = juce::jmax (v, pk[k]);
            const float h = juce::jmax (1.5f, v * wf.getHeight());
            g.setColour (moving && (float) i / (float) n < pos ? col::green : col::text.withAlpha (chosen ? 0.75f : 0.5f));
            g.fillRect (wf.getX() + (float) i * 3, wf.getCentreY() - h / 2, 2.0f, h);
        }
    }
    if (moving) { g.setColour (col::text); g.fillRect (wf.getX() + wf.getWidth() * pos, wf.getY() - 3, 2.0f, wf.getHeight() + 6); }
}
void Row::mouseDown (const juce::MouseEvent&)
{
    dragging = false;
    if (item != nullptr && item->state == Item::State::ready && ! ed.proc.isArmed (ed.proc.selected())) ed.proc.select (item->id);
}
void Row::mouseDrag (const juce::MouseEvent& e)
{
    if (dragging || item == nullptr || item->state != Item::State::ready || e.getDistanceFromDragStart() < 6) return;
    dragging = true;
    const auto f = ed.proc.fileForDrag (item->id);
    if (f == juce::File()) { ed.say (u8 ("Não consegui criar o arquivo deste sample. Confira a pasta em Ajustes."), true); return; }
    // Marca como usado: a DAW pode apontar para este arquivo, então ele nunca é apagado
    ed.proc.markDragged (item->id, f);
    juce::DragAndDropContainer::performExternalDragDropOfFiles ({ f.getFullPathName() }, false, this);
}

//== Painel da sessão ==========================================================
SessionPanel::SessionPanel (Editor& e) : ed (e)
{
    bpm.setJustificationType (juce::Justification::centredRight);
    bpm.setTitle ("Andamento em bpm");
    bpm.setColour (juce::Label::textWhenEditingColourId, col::text);
    bpm.setColour (juce::Label::outlineWhenEditingColourId, col::green);
    bpm.setColour (juce::TextEditor::highlightColourId, col::green.withAlpha (0.35f));
    bpm.onTextChange = [this]
    {
        auto m = ed.proc.meter();
        const double v = bpm.getText().replace (",", ".").getDoubleValue();
        if (v >= 20 && v <= 400) { m.bpm = v; ed.proc.setManual (m); }
        shown.bpm = 0;
    };
    addAndMakeVisible (bpm);
    shown.bpm = 0;
}
void SessionPanel::resized()
{
    auto r = getLocalBounds();
    bpm.setFont (ed.look.number (42));
    bpm.setBounds (r.removeFromLeft (142));
    r.removeFromLeft (44);
    meterArea = r.removeFromLeft (64);
    r.removeFromLeft (12);
    infoArea = r;
}
void SessionPanel::tick()
{
    const auto m = ed.proc.meter();
    const auto src = ed.proc.source();
    int b = -1;
    if (ed.proc.hostPlaying())
    {
        double q = std::fmod (ed.proc.ppq(), m.quartersPerBar());
        if (q < 0) q += m.quartersPerBar();
        b = (int) (q / m.quartersPerPulse() + 1.0e-6);
    }
    const auto host = ed.proc.hostName();
    const String now = src == Processor::Source::host ? "Seguindo o " + host
                     : src == Processor::Source::midiClock ? "Seguindo o MIDI Clock"
                     : u8 ("Andamento manual");
    if (std::abs (m.bpm - shown.bpm) > 0.004 && ! bpm.isBeingEdited())
        bpm.setText (String (m.bpm, 2).replace (".", ","), juce::dontSendNotification);
    if (b != beat || now != info || m.num != shown.num || m.den != shown.den || std::abs (m.bpm - shown.bpm) > 0.004 || src != shownSource)
    {
        const bool lengthChanged = m.num != shown.num || m.den != shown.den || std::abs (m.bpm - shown.bpm) > 0.004;
        beat = b; info = now; shown = m; shownSource = src;
        const bool manual = src == Processor::Source::manual;
        bpm.setEditable (manual, manual, false);
        bpm.setMouseCursor (manual ? juce::MouseCursor::IBeamCursor : juce::MouseCursor::NormalCursor);
        repaint();
        if (lengthChanged) ed.resized();
    }
}
void SessionPanel::paint (Graphics& g)
{
    auto& l = ed.look;
    g.setColour (col::dim);
    g.setFont (l.strong (15));
    g.drawText ("bpm", bpm.getRight() + 2, 14, 40, getHeight() - 14, juce::Justification::centredLeft);
    g.setColour (col::text);
    g.setFont (l.number (26));
    g.drawText (String (shown.num) + "/" + String (shown.den), meterArea.translated (0, 5), juce::Justification::centred);

    const bool synced = shownSource != Processor::Source::manual;
    g.setColour (synced ? col::green : col::dim);
    g.setFont (l.strong (14));
    g.drawText (info, infoArea.withTrimmedBottom (infoArea.getHeight() / 2).translated (0, 4), juce::Justification::centredLeft);

    // Uma luz por tempo do compasso
    const int pulses = juce::jlimit (1, 12, (int) std::lround (shown.quartersPerBar() / shown.quartersPerPulse()));
    for (int i = 0; i < pulses; ++i)
    {
        juce::Rectangle<float> dot ((float) infoArea.getX() + (float) i * 17, (float) getHeight() / 2 + 9, 13, 5);
        g.setColour (i == beat ? (i == 0 ? col::green : col::text) : col::line);
        g.fillRoundedRectangle (dot, 2.5f);
    }
}
void SessionPanel::mouseUp (const juce::MouseEvent& e) { if (meterArea.contains (e.getPosition())) showMeterMenu(); }
void SessionPanel::showMeterMenu()
{
    if (shownSource == Processor::Source::host) return;
    juce::PopupMenu m;
    const int list[][2] { { 4, 4 }, { 3, 4 }, { 2, 4 }, { 6, 8 }, { 12, 8 }, { 5, 4 }, { 7, 8 }, { 4, 8 } };
    for (int i = 0; i < 8; ++i) m.addItem (i + 1, String (list[i][0]) + "/" + String (list[i][1]), true, list[i][0] == shown.num && list[i][1] == shown.den);
    m.setLookAndFeel (&ed.look);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this).withTargetScreenArea (localAreaToGlobal (meterArea)),
        [this, safe = juce::Component::SafePointer<SessionPanel> (this)] (int c)
        {
            static const int opts[][2] { { 4, 4 }, { 3, 4 }, { 2, 4 }, { 6, 8 }, { 12, 8 }, { 5, 4 }, { 7, 8 }, { 4, 8 } };
            if (safe == nullptr || c < 1) return;
            auto mt = ed.proc.meter();
            mt.num = opts[c - 1][0]; mt.den = opts[c - 1][1];
            ed.proc.setManual (mt);
        });
}

//== Ajustes ===================================================================
SettingsPanel::SettingsPanel (Editor& e) : ed (e), service (u8 ("Serviço de IA"), { "Stable Audio 3", "ElevenLabs" })
{
    for (auto* c : std::initializer_list<juce::Component*> { &service, &key, &getKey, &pick, &open, &test, &done, &close }) addAndMakeVisible (c);
    key.setPasswordCharacter ((juce::juce_wchar) 0x2022);
    key.setTitle ("Chave da IA");
    key.onTextChange = [this] { (service.value == 1 ? eleven : fal) = key.getText().trim(); };
    key.onReturnKey = [this] { commit(); };
    key.onEscapeKey = [this] { ed.showSettings (false); };
    service.onChange = [this] (int) { refreshKeyRow(); };
    getKey.onClick = [this] { juce::URL (service.value == 1 ? "https://elevenlabs.io/app/settings/api-keys" : "https://fal.ai/dashboard/keys").launchInDefaultBrowser(); };
    open.onClick = [this] { folder.createDirectory(); folder.revealToUser(); };
    pick.onClick = [this]
    {
        chooser = std::make_unique<juce::FileChooser> ("Pasta dos samples", folder);
        chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectDirectories, [this] (const juce::FileChooser& c)
        {
            if (c.getResult().isDirectory()) { folder = c.getResult(); repaint(); }
        });
    };
    test.onClick = [this] { commit(); ed.proc.makeSyncTest(); ed.say (u8 ("Loop de teste tocando. Ligue o metrônomo da DAW: os dois têm que bater juntos.")); };
    done.onClick = [this] { commit(); };
    close.onClick = [this] { ed.showSettings (false); };
}
void SettingsPanel::load()
{
    auto& s = ed.proc.settings;
    fal = s.falKey; eleven = s.elevenKey; folder = s.folder;
    service.set ((int) s.service, false);
    refreshKeyRow();
}
void SettingsPanel::refreshKeyRow()
{
    key.setText (service.value == 1 ? eleven : fal, false);
    key.setFont (ed.look.body (16));
    key.setTextToShowWhenEmpty ("Cole a chave aqui", col::dim);
    getKey.setButtonText ("Criar chave");
    resized();
    repaint();
}
void SettingsPanel::commit()
{
    auto& s = ed.proc.settings;
    s.service = (Service) service.value;
    s.falKey = fal; s.elevenKey = eleven; s.folder = folder;
    ed.proc.saveSettings();
    ed.showSettings (false);
}
bool SettingsPanel::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { ed.showSettings (false); return true; }
    return false;
}
void SettingsPanel::resized()
{
    card = getLocalBounds().withSizeKeepingCentre (juce::jmin (620, getWidth() - 40), 420);
    auto r = card.reduced (26, 20);
    auto top = r.removeFromTop (36);
    close.setBounds (top.removeFromRight (34).withSizeKeepingCentre (34, 34));
    r.removeFromTop (10);
    for (auto& row : rows) row = r.removeFromTop (72);
    service.setBounds (rows[0].withTrimmedLeft (rows[0].getWidth() - 270).withSizeKeepingCentre (270, 36));
    auto k = rows[1].withTrimmedLeft (150).withSizeKeepingCentre (rows[1].getWidth() - 150, 36);
    getKey.setBounds (k.removeFromRight (118));
    k.removeFromRight (8);
    key.setBounds (k);
    key.setIndents (10, 8);
    auto f = rows[2].withTrimmedLeft (rows[2].getWidth() - 252).withSizeKeepingCentre (252, 36);
    open.setBounds (f.removeFromLeft (122)); f.removeFromLeft (8); pick.setBounds (f);
    test.setBounds (rows[3].withTrimmedLeft (rows[3].getWidth() - 180).withSizeKeepingCentre (180, 36));
    done.setBounds (r.removeFromBottom (38).removeFromRight (110));
}
void SettingsPanel::paint (Graphics& g)
{
    auto& l = ed.look;
    g.fillAll (juce::Colours::black.withAlpha (0.66f));
    g.setColour (col::panel);
    g.fillRoundedRectangle (card.toFloat(), 14);
    g.setColour (col::text);
    g.setFont (l.strong (20));
    g.drawText ("Ajustes", card.reduced (26, 20).removeFromTop (36), juce::Justification::centredLeft);

    const String titles[] { u8 ("Serviço de IA"), "Chave", "Pasta dos samples", u8 ("Conferir a sincronia") };
    const String notes[] { service.value == 1 ? u8 ("Trechos de até 30 segundos") : u8 ("Trechos de até 2 minutos"),
                           service.value == 1 ? "elevenlabs.io" : "fal.ai", folder.getFullPathName(), u8 ("Loop feito no app, sem gastar créditos") };
    for (int i = 0; i < 4; ++i)
    {
        const int w = i == 1 ? 145 : rows[i].getWidth() - 270;
        auto t = rows[i].withWidth (w).withSizeKeepingCentre (w, 42);
        g.setColour (col::text); g.setFont (l.strong (15.5f));
        g.drawText (titles[i], t.removeFromTop (22), juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (l.body (13.5f));
        g.drawText (notes[i], t, juce::Justification::centredLeft, true);
        if (i > 0) { g.setColour (col::line); g.drawHorizontalLine (rows[i].getY(), (float) rows[i].getX(), (float) rows[i].getRight()); }
    }
}

//== Janela ====================================================================
Editor::Editor (Processor& p)
    : AudioProcessorEditor (p), proc (p), session (*this),
      kind ("Tipo de sample", { "Loop", "One-shot", "Efeito" }), shelf ("Mostrar", { "Todos", "Favoritos" }), settings (*this)
{
    setLookAndFeel (&look);
    juce::LookAndFeel::setDefaultLookAndFeel (nullptr);

    for (auto* c : std::initializer_list<juce::Component*> { &session, &gear, &search, &clear, &go, &kind, &bars, &key, &variations, &length, &shelf, &list, &status, &volume })
        addAndMakeVisible (c);

    search.setTextToShowWhenEmpty (u8 ("Descreva o som: levada de samba com pandeiro e surdo"), col::dim);
    search.setFont (look.body (19));
    search.setIndents (18, 14);
    search.setTitle ("Descreva o som");
    search.setInputRestrictions (300);
    search.onTextChange = [this] { rebuild(); };
    search.onReturnKey = [this] { generate(); };
    clear.onClick = [this] { search.clear(); rebuild(); search.grabKeyboardFocus(); };
    go.onClick = [this] { generate(); };
    gear.onClick = [this] { showSettings (true); };

    kind.onChange = [this] (int) { updateLength(); resized(); };
    bars.setTitle ("Tamanho em compassos");
    for (int n : { 1, 2, 4, 8, 16 }) bars.addItem (String (n) + (n == 1 ? " compasso" : " compassos"), n);
    bars.setSelectedId (4, juce::dontSendNotification);
    bars.onChange = [this] { updateLength(); };
    key.setTitle ("Tom");
    key.addItem ("Tom livre", 1);
    for (int k = 1; k <= 12; ++k) key.addItem (keyName (k, false), 10 + k);
    key.addSeparator();
    for (int k = 1; k <= 12; ++k) key.addItem (keyName (k, true), 30 + k);
    key.setSelectedId (1, juce::dontSendNotification);
    variations.setTitle (u8 ("Quantas versões gerar"));
    for (int n = 1; n <= 4; ++n) variations.addItem (String (n) + (n == 1 ? u8 (" versão") : u8 (" versões")), n);
    variations.setSelectedId (2, juce::dontSendNotification);

    length.setFont (look.body (14));
    length.setColour (juce::Label::textColourId, col::dim);
    length.setMinimumHorizontalScale (1.0f);
    length.setJustificationType (juce::Justification::centredRight);
    status.setFont (look.body (14));
    status.setMinimumHorizontalScale (1.0f);

    shelf.onChange = [this] (int) { rebuild(); };
    list.setModel (this);
    list.setRowHeight (72);
    list.setTitle ("Samples");

    volume.setSliderStyle (juce::Slider::LinearHorizontal);
    volume.setTextBoxStyle (juce::Slider::NoTextBox, true, 0, 0);
    volume.setTitle ("Volume");
    volume.setDoubleClickReturnValue (true, 0.0);
    volume.setPopupDisplayEnabled (true, true, this);
    volumeLink = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.params, "volume", volume);

    for (auto* s : { "Levada de samba com pandeiro e surdo", "Violão dedilhado suave", "Pad quente e atmosférico para louvor",
                     "Zabumba e triângulo de baião", "Baixo sintetizado pesado anos 80", "Subida de ruído branco" })
    {
        auto* b = ideas.add (new Btn (u8 ((const char*) s), Btn::plain));
        b->onClick = [this, b] { search.setText (b->getButtonText()); search.grabKeyboardFocus(); };
        addChildComponent (b);
    }

    addChildComponent (settings);
    proc.addChangeListener (this);
    setResizable (true, true);
    setResizeLimits (820, 520, 1600, 1200);
    setSize (980, 640);
    proc.refreshLibrary();
    rebuild();
    say (proc.settings.keyFor (proc.settings.service).isEmpty() ? u8 ("Para gerar, cole a chave da IA em Ajustes.") : String());
    startTimerHz (30);
}
Editor::~Editor()
{
    proc.removeChangeListener (this);
    list.setModel (nullptr);
    setLookAndFeel (nullptr);
}

Request Editor::currentRequest() const
{
    Request r;
    r.text = search.getText().trim();
    r.kind = (Kind) kind.value;
    r.meter = proc.meter();
    r.bars = bars.getSelectedId();
    const int k = key.getSelectedId();
    if (k > 1) { r.minor = k > 30; r.key = k - (r.minor ? 30 : 10); }
    return r;
}
void Editor::generate()
{
    const auto error = proc.generate (currentRequest(), variations.getSelectedId());
    if (error.isNotEmpty())
    {
        say (error, true);
        if (proc.settings.keyFor (proc.settings.service).isEmpty() && search.getText().trim().isNotEmpty()) showSettings (true);
        else search.grabKeyboardFocus();
        return;
    }
    list.scrollToEnsureRowIsOnscreen (0);
}
void Editor::generateLike (const Item& i)
{
    auto r = i.request;
    r.meter = proc.meter();
    const auto error = proc.generate (r, 1);
    if (error.isNotEmpty()) say (error, true);
    if (i.state == Item::State::failed && error.isEmpty()) proc.remove (juce::String (i.id));
    list.scrollToEnsureRowIsOnscreen (0);
}
void Editor::showSettings (bool on)
{
    if (on) settings.load();
    settings.setVisible (on);
    if (on) { settings.toFront (false); settings.key.grabKeyboardFocus(); }
    else
    {
        if (proc.settings.keyFor (proc.settings.service).isNotEmpty() && lastPending == 0) say ({});
        search.grabKeyboardFocus();
    }
}
bool Editor::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress ('f', juce::ModifierKeys::commandModifier, 0)) { search.grabKeyboardFocus(); search.selectAll(); return true; }
    return false;
}
void Editor::say (const String& t, bool isError)
{
    status.setColour (juce::Label::textColourId, isError ? col::red : col::dim);
    status.setText (t, juce::dontSendNotification);
}
void Editor::updateLength()
{
    const auto r = currentRequest();
    length.setText (r.kind == Kind::oneShot ? u8 ("Um toque só")
                    : String (loopSeconds (r), 1).replace (".", ",") + " segundos",
                    juce::dontSendNotification);
}
void Editor::rebuild()
{
    juce::StringArray terms;
    terms.addTokens (stripAccents (search.getText()), " ,", "");
    for (int i = terms.size(); --i >= 0;) if (terms[i].length() < 3) terms.remove (i);

    visible.clear();
    for (auto& i : proc.items())
    {
        bool ok = shelf.value == 0 || i->favourite;
        if (i->state == Item::State::ready)
        {
            const auto hay = stripAccents (i->text + " " + i->category + " " + shortKey (i->request.key, i->request.minor));
            for (auto& t : terms) ok = ok && hay.contains (t);
        }
        if (ok) visible.push_back (i);
    }
    list.updateContent();
    for (size_t i = 0; i < visible.size(); ++i)
        if (auto* r = dynamic_cast<Row*> (list.getComponentForRowNumber ((int) i))) r->set (visible[i]);

    const int now = proc.pending();
    if (now > 0) say (now == 1 ? u8 ("Gerando 1 sample") : u8 ("Gerando ") + String (now) + " samples");
    else if (lastPending > 0)
    {
        int failed = 0;
        for (auto& i : proc.items()) failed += i->state == Item::State::failed;
        say (failed > 0 ? u8 ("Nem todos foram gerados. O motivo está na linha de cada um.") : u8 ("Pronto. Toque para ouvir e arraste para a pista."), failed > 0);
    }
    lastPending = now;
    clear.setVisible (search.getText().isNotEmpty());
    const bool empty = proc.items().empty() && search.isEmpty();
    for (auto* b : ideas) b->setVisible (empty);
    shelf.setVisible (! proc.items().empty());
    updateLength();
    repaint();
}
juce::Component* Editor::refreshComponentForRow (int n, bool, juce::Component* old)
{
    if (n < 0 || n >= (int) visible.size()) { delete old; return nullptr; }
    auto* r = dynamic_cast<Row*> (old);
    if (r == nullptr) { delete old; r = new Row (*this); }
    r->set (visible[(size_t) n]);
    return r;
}
void Editor::timerCallback()
{
    session.tick();
    updateLength();
    for (int i = 0; i < (int) visible.size(); ++i)
        if (visible[(size_t) i]->state == Item::State::generating || visible[(size_t) i]->id == proc.selected())
            if (auto* r = list.getComponentForRowNumber (i)) r->repaint();
}

void Editor::resized()
{
    auto r = getLocalBounds().reduced (22, 16);
    auto top = r.removeFromTop (56);
    gear.setBounds (top.removeFromRight (38).withSizeKeepingCentre (38, 38));
    top.removeFromRight (10);
    session.setBounds (top.removeFromRight (420));
    r.removeFromTop (14);

    auto s = r.removeFromTop (54);
    go.setBounds (s.removeFromRight (150));
    s.removeFromRight (10);
    search.setBounds (s);
    clear.setBounds (s.removeFromRight (46).withSizeKeepingCentre (32, 32));
    clear.toFront (false);
    r.removeFromTop (12);

    auto o = r.removeFromTop (36);
    kind.setBounds (o.removeFromLeft (264)); o.removeFromLeft (10);
    bars.setVisible (kind.value != 1);
    if (bars.isVisible()) { bars.setBounds (o.removeFromLeft (142)); o.removeFromLeft (10); }
    key.setBounds (o.removeFromLeft (128)); o.removeFromLeft (10);
    variations.setBounds (o.removeFromLeft (118));
    length.setBounds (o);
    r.removeFromTop (16);

    auto foot = r.removeFromBottom (34);
    r.removeFromBottom (8);
    volume.setBounds (foot.removeFromRight (150));
    foot.removeFromRight (70);
    shelf.setBounds (foot.removeFromLeft (200)); foot.removeFromLeft (10);
    status.setBounds (foot);
    list.setBounds (r);

    auto c = r.withTrimmedTop (juce::jmax (0, r.getHeight() / 2 - 60));
    int x = 0, y = c.getY();
    for (auto* b : ideas)
    {
        const int w = b->idealWidth();
        if (x + w > c.getWidth()) { x = 0; y += 46; }
        b->setBounds (c.getX() + x, y, w, 38);
        x += w + 8;
    }
    settings.setBounds (getLocalBounds());
}

void Editor::paint (Graphics& g)
{
    g.fillAll (col::bg);
    // Marca: uma onda que vira batida
    const float hs[] { 10, 22, 34, 18, 28, 12 };
    for (int i = 0; i < 6; ++i)
    {
        g.setColour (i == 2 ? col::text : col::green);
        g.fillRoundedRectangle (22.0f + (float) i * 7, 44 - hs[i] / 2, 4, hs[i], 2);
    }
    g.setColour (col::text);
    g.setFont (look.number (25));
    g.drawText ("Master Sample", 74, 16, 240, 56, juce::Justification::centredLeft);

    if (proc.items().empty() && search.isEmpty() && ! ideas.isEmpty())
    {
        g.setFont (look.strong (19));
        g.drawText (u8 ("Que som está faltando na música?"), 22, ideas[0]->getY() - 58, getWidth() - 44, 26, juce::Justification::centredLeft);
        g.setColour (col::dim); g.setFont (look.body (14.5f));
        g.drawText (u8 ("Escreva do seu jeito ou comece por um destes. Ele já nasce no andamento da sessão."), 22, ideas[0]->getY() - 32, getWidth() - 44, 22, juce::Justification::centredLeft);
    }
    else if (visible.empty())
    {
        g.setColour (col::dim); g.setFont (look.body (16));
        g.drawText (search.isEmpty() ? u8 ("Nenhum favorito ainda. Marque a estrela de um sample para ele aparecer aqui.")
                                     : u8 ("Nada parecido na sua biblioteca. Aperte Enter para a IA gerar."),
                    list.getBounds(), juce::Justification::centred);
    }
    g.setColour (col::dim); g.setFont (look.body (14));
    g.drawText ("Volume", volume.getX() - 62, volume.getY(), 56, volume.getHeight(), juce::Justification::centredRight);
}
}
