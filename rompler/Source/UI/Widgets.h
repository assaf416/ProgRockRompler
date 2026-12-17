#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <functional>
#include <vector>

// Look taken from pi-ui.html: dark stage palette with an amber accent.
namespace Theme
{
    inline const juce::Colour bg        { 0xff0c0d10 };
    inline const juce::Colour panel     { 0xff16181d };
    inline const juce::Colour panel2    { 0xff1e2128 };
    inline const juce::Colour line      { 0xff2b2f38 };
    inline const juce::Colour fg        { 0xffe8e6df };
    inline const juce::Colour dim       { 0xff8b909c };
    inline const juce::Colour amber     { 0xfff2a33a };
    inline const juce::Colour amberDark { 0xff6b4513 };
    inline const juce::Colour green     { 0xff5fcf8b };
    inline const juce::Colour red       { 0xffe5594f };
    inline const juce::Colour blue      { 0xff5aa7e0 };
    inline const juce::Colour onAmber   { 0xff1a1100 };

    inline juce::FontOptions font (float h, bool bold = true)
    {
        return juce::FontOptions (h, bold ? juce::Font::bold : juce::Font::plain);
    }
    inline juce::FontOptions mono (float h)
    {
        return juce::FontOptions (juce::Font::getDefaultMonospacedFontName(), h, juce::Font::plain);
    }
}

/** Large touch button. Toggle state is set by the owner (radio groups, current choice). */
class TouchButton : public juce::Button
{
public:
    explicit TouchButton (const juce::String& text) : juce::Button (text) {}

    juce::Colour onColour = Theme::amber;
    bool upperCase = true;

    void paintButton (juce::Graphics& g, bool, bool down) override
    {
        auto r = getLocalBounds().toFloat().reduced (0.5f);
        const bool on = getToggleState();
        g.setColour (on ? onColour : (down ? Theme::line : Theme::panel2));
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? onColour : Theme::line);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        g.setColour (on ? Theme::onAmber : Theme::fg);
        g.setFont (Theme::font (juce::jlimit (12.0f, 24.0f, r.getHeight() * 0.48f)));
        auto t = getButtonText();
        g.drawFittedText (upperCase ? t.toUpperCase() : t, getLocalBounds().reduced (4, 0), juce::Justification::centred, 1);
    }
};

/** Vertical fader with the value shown on top and a label underneath. Drag anywhere on the track. */
class VFader : public juce::Component
{
public:
    std::function<void (float)> onChange;
    juce::Colour colour = Theme::amber;
    juce::String label;
    bool showMidiValue = true;

    void setValue (float v)
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        if (std::abs (v - value) > 1.0e-4f) { value = v; repaint(); }
    }
    float getValue() const { return value; }
    bool isDragging() const { return dragging; }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        auto labelArea = b.removeFromBottom (label.isEmpty() ? 0 : 18);
        auto track = b.toFloat();
        g.setColour (juce::Colour (0xff0e1013));
        g.fillRoundedRectangle (track, 4.0f);
        g.setColour (colour.withAlpha (0.9f));
        const float h = track.getHeight() * value;
        g.fillRoundedRectangle (track.withTop (track.getBottom() - h).reduced (1.0f, 0.0f), 3.0f);
        g.setColour (Theme::line);
        g.drawRoundedRectangle (track, 4.0f, 1.0f);
        if (showMidiValue)
        {
            g.setColour (juce::Colours::white);
            g.setFont (Theme::mono (11.0f));
            g.drawText (juce::String (juce::roundToInt (value * 127.0f)), track.toNearestInt().removeFromTop (16), juce::Justification::centred);
        }
        if (labelArea.getHeight() > 0)
        {
            g.setColour (Theme::dim);
            g.setFont (Theme::mono (10.5f));
            g.drawText (label, labelArea, juce::Justification::centred);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { dragging = true; move (e); }
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp (const juce::MouseEvent&) override { dragging = false; }

private:
    void move (const juce::MouseEvent& e)
    {
        const int labelH = label.isEmpty() ? 0 : 18;
        const float h = (float) (getHeight() - labelH);
        if (h <= 0.0f) return;
        setValue (1.0f - e.position.y / h);
        if (onChange) onChange (value);
    }

    float value = 0.0f;
    bool dragging = false;
};

/** Scrollable list of two-column rows (name on the left, dim detail on the right). */
class ItemList : public juce::Component, private juce::ListBoxModel
{
public:
    struct Item { juce::String text, detail; };
    std::function<void (int)> onSelect;

    ItemList()
    {
        box.setModel (this);
        box.setRowHeight (44);
        box.setColour (juce::ListBox::backgroundColourId, juce::Colours::transparentBlack);
        box.setColour (juce::ListBox::outlineColourId, juce::Colours::transparentBlack);
        box.getViewport()->setScrollOnDragMode (juce::Viewport::ScrollOnDragMode::all);
        box.getVerticalScrollBar().setColour (juce::ScrollBar::thumbColourId, Theme::line);
        addAndMakeVisible (box);
    }

    void setItems (std::vector<Item> newItems)
    {
        items = std::move (newItems);
        if (selected >= (int) items.size()) selected = -1;
        box.updateContent();
        box.repaint();
    }
    void setSelected (int i) { if (i != selected) { selected = i; box.repaint(); if (i >= 0) box.scrollToEnsureRowIsOnscreen (i); } }
    int getSelected() const { return selected; }
    void resized() override { box.setBounds (getLocalBounds()); }

private:
    int getNumRows() override { return (int) items.size(); }

    void paintListBoxItem (int row, juce::Graphics& g, int w, int h, bool) override
    {
        if (row < 0 || row >= (int) items.size()) return;
        auto r = juce::Rectangle<float> (0.0f, 2.0f, (float) w - 6.0f, (float) h - 4.0f);
        const bool on = row == selected;
        g.setColour (Theme::panel2);
        g.fillRoundedRectangle (r, 5.0f);
        g.setColour (on ? Theme::amber : Theme::line);
        g.drawRoundedRectangle (r, 5.0f, 1.0f);
        if (on) { g.setColour (Theme::amber); g.fillRect (r.withWidth (3.0f)); }
        g.setColour (Theme::fg);
        g.setFont (Theme::font (juce::jlimit (14.0f, 22.0f, (float) h * 0.48f)));
        g.drawText (items[(size_t) row].text, juce::Rectangle<int> (14, 0, w - 140, h), juce::Justification::centredLeft);
        g.setColour (Theme::dim);
        g.setFont (Theme::mono (11.5f));
        g.drawText (items[(size_t) row].detail, juce::Rectangle<int> (w - 190, 0, 176, h), juce::Justification::centredRight);
    }

    void listBoxItemClicked (int row, const juce::MouseEvent&) override
    {
        if (row < 0 || row >= (int) items.size()) return;
        selected = row;
        box.repaint();
        if (onSelect) onSelect (row);
    }

    juce::ListBox box;
    std::vector<Item> items;
    int selected = -1;
};

/** Compact horizontal slider – used for volume and pan in the rack strip. */
class HSlider : public juce::Component
{
public:
    std::function<void (float)> onChange;
    juce::Colour colour = Theme::amber;
    juce::String label;
    bool centred = false;   // pan mode: bar grows from centre outward

    void setValue (float v)
    {
        v = juce::jlimit (0.0f, 1.0f, v);
        if (std::abs (v - value) > 1.0e-4f) { value = v; repaint(); }
    }
    float getValue() const  { return value; }
    bool  isDragging() const { return dragging; }

    void paint (juce::Graphics& g) override
    {
        auto b = getLocalBounds();
        auto labArea = label.isEmpty() ? juce::Rectangle<int>() : b.removeFromTop (14);
        auto track   = b.reduced (0, (b.getHeight() - 10) / 2);   // 10px tall bar

        g.setColour (juce::Colour (0xff0e1013));
        g.fillRoundedRectangle (track.toFloat(), 3.0f);

        if (centred)
        {
            const float cx = track.getX() + track.getWidth() * 0.5f;
            const float dx = (value - 0.5f) * track.getWidth();
            auto filled = juce::Rectangle<float> (dx >= 0 ? cx : cx + dx, (float) track.getY(),
                                                  std::abs (dx), (float) track.getHeight());
            g.setColour (colour.withAlpha (0.9f));
            g.fillRoundedRectangle (filled, 3.0f);
        }
        else
        {
            auto filled = track.toFloat().withWidth (track.getWidth() * value);
            g.setColour (colour.withAlpha (0.9f));
            g.fillRoundedRectangle (filled, 3.0f);
        }
        g.setColour (Theme::line);
        g.drawRoundedRectangle (track.toFloat(), 3.0f, 1.0f);

        if (! label.isEmpty())
        {
            g.setColour (Theme::dim);
            g.setFont (Theme::mono (10.5f));
            g.drawText (label, labArea, juce::Justification::centredLeft);
        }
    }

    void mouseDown (const juce::MouseEvent& e) override { dragging = true; move (e); }
    void mouseDrag (const juce::MouseEvent& e) override { move (e); }
    void mouseUp   (const juce::MouseEvent&)   override { dragging = false; }

private:
    void move (const juce::MouseEvent& e)
    {
        const float w = (float) getWidth();
        if (w <= 0.0f) return;
        setValue (e.position.x / w);
        if (onChange) onChange (value);
    }
    float value   = 0.5f;
    bool  dragging = false;
};

/** Rounded dark panel used behind a group of controls. */
inline void drawPanel (juce::Graphics& g, juce::Rectangle<int> r, juce::Colour fill = Theme::panel)
{
    g.setColour (fill);
    g.fillRoundedRectangle (r.toFloat(), 6.0f);
    g.setColour (Theme::line);
    g.drawRoundedRectangle (r.toFloat().reduced (0.5f), 6.0f, 1.0f);
}

inline void drawSectionLabel (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& text)
{
    g.setColour (Theme::dim);
    g.setFont (Theme::mono (10.5f));
    g.drawText (text.toUpperCase(), r, juce::Justification::centredLeft);
}
