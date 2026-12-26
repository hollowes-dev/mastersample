#pragma once
#include "PluginProcessor.h"

namespace ms
{
namespace col
{
    const juce::Colour bg { 0xff0e0f12 }, panel { 0xff17181d }, raised { 0xff202228 }, line { 0xff2b2d35 },
                       text { 0xfff3f4f6 }, dim { 0xff989ca8 }, green { 0xff35d07f }, red { 0xffff6b5e }, amber { 0xfff2b84b };
}

struct Look : public juce::LookAndFeel_V4
{
    Look();
    juce::Typeface::Ptr regular, semi, display;
    juce::Font body (float h) const   { return juce::Font (juce::FontOptions (regular).withHeight (h)); }
    juce::Font strong (float h) const { return juce::Font (juce::FontOptions (semi).withHeight (h)); }
    juce::Font number (float h) const { return juce::Font (juce::FontOptions (display).withHeight (h)); }

    juce::Font getComboBoxFont (juce::ComboBox&) override { return strong (15.0f); }
    juce::Font getPopupMenuFont() override { return body (15.0f); }
    juce::Font getLabelFont (juce::Label& l) override { return l.getFont(); }
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawLinearSlider (juce::Graphics&, int, int, int, int, float, float, float, juce::Slider::SliderStyle, juce::Slider&) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int, int) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    void drawScrollbar (juce::Graphics&, juce::ScrollBar&, int, int, int, int, bool, int, int, bool, bool) override;
};

enum class Glyph { none, play, stop, star, starFull, again, trash, gear, close, folder };
void drawGlyph (juce::Graphics&, Glyph, juce::Rectangle<float>, juce::Colour);

struct Btn : public juce::Button
{
    enum Style { plain, primary, icon };
    Btn (const juce::String& label, Style, Glyph = Glyph::none);
    void paintButton (juce::Graphics&, bool over, bool down) override;
    int idealWidth() const;
    Style style; Glyph glyph;
    juce::Colour tint { col::dim };
};

/** Escolha única entre poucas opções, todas visíveis. */
struct Segments : public juce::Component, public juce::SettableTooltipClient
{
    Segments (const juce::String& name, juce::StringArray);
    void paint (juce::Graphics&) override;
    void resized() override;
    void set (int, bool notify);
    int value = 0;
    std::function<void (int)> onChange;
private:
    juce::StringArray names;
    juce::OwnedArray<juce::Button> hits;
};

class Editor;

struct Row : public juce::Component, public juce::SettableTooltipClient
{
    explicit Row (Editor&);
    void set (Item::Ptr);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    juce::Rectangle<int> wave() const;
    Editor& ed;
    Item::Ptr item;
    Btn play { "Tocar", Btn::icon, Glyph::play }, star { "Favorito", Btn::icon, Glyph::star },
        again { "Gerar outro parecido", Btn::icon, Glyph::again }, bin { "Mover para a Lixeira", Btn::icon, Glyph::trash };
    bool dragging = false;
};

struct SessionPanel : public juce::Component
{
    explicit SessionPanel (Editor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void tick();
    void mouseUp (const juce::MouseEvent&) override;
    void showMeterMenu();
    Editor& ed;
    juce::Label bpm;
    juce::Rectangle<int> meterArea, infoArea;
    int beat = -1;
    juce::String info;
    Meter shown;
    Processor::Source shownSource = Processor::Source::manual;
};

struct SettingsPanel : public juce::Component
{
    explicit SettingsPanel (Editor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void load();
    void commit();
    bool keyPressed (const juce::KeyPress&) override;
    void refreshKeyRow();
    Editor& ed;
    Segments service;
    juce::TextEditor key;
    Btn getKey { "", Btn::plain }, pick { "Trocar pasta", Btn::plain }, open { "Abrir pasta", Btn::plain },
        test { "Tocar loop de teste", Btn::plain }, done { "Salvar", Btn::primary }, close { "Fechar", Btn::icon, Glyph::close };
    juce::Rectangle<int> card, rows[4];
    juce::String fal, eleven;
    juce::File folder;
    std::unique_ptr<juce::FileChooser> chooser;
};

class Editor : public juce::AudioProcessorEditor, private juce::ListBoxModel, private juce::ChangeListener, private juce::Timer
{
public:
    explicit Editor (Processor&);
    ~Editor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    void say (const juce::String&, bool isError = false);
    void generate();
    void generateLike (const Item&);
    void showSettings (bool);
    Request currentRequest() const;

    Processor& proc;
    Look look;
    juce::TextEditor search;

private:
    friend struct SettingsPanel;
    int getNumRows() override { return (int) visible.size(); }
    void paintListBoxItem (int, juce::Graphics&, int, int, bool) override {}
    juce::Component* refreshComponentForRow (int, bool, juce::Component*) override;
    void changeListenerCallback (juce::ChangeBroadcaster*) override { rebuild(); }
    void timerCallback() override;
    void rebuild();
    void updateLength();

    SessionPanel session;
    Btn gear { "Ajustes", Btn::icon, Glyph::gear }, clear { "Limpar busca", Btn::icon, Glyph::close }, go { "Gerar com IA", Btn::primary };
    Segments kind, shelf;
    juce::ComboBox bars, key, variations;
    juce::Label length, status;
    juce::Slider volume;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> volumeLink;
    juce::ListBox list;
    juce::OwnedArray<Btn> ideas;
    std::vector<Item::Ptr> visible;
    SettingsPanel settings;
    juce::TooltipWindow tips { this, 500 };
    int lastPending = 0;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (Editor)
};
}
