#pragma once
#include "Widgets.h"

/** Full-screen text entry with an on-screen keyboard, for the touchscreen (no physical keyboard needed;
    a connected one works too). Call open(), then onDone fires with the text, or onCancel. */
class NameEntry : public juce::Component
{
public:
    std::function<void (const juce::String&)> onDone;
    std::function<void()> onCancel;

    NameEntry()
    {
        editor.setFont (Theme::font (24.0f));
        editor.setColour (juce::TextEditor::backgroundColourId, Theme::panel2);
        editor.setColour (juce::TextEditor::textColourId, Theme::fg);
        editor.setColour (juce::TextEditor::outlineColourId, Theme::amber);
        editor.setColour (juce::TextEditor::focusedOutlineColourId, Theme::amber);
        editor.setColour (juce::CaretComponent::caretColourId, Theme::amber);
        editor.setJustification (juce::Justification::centredLeft);
        editor.setReadOnly (true);                      // typing goes through the key buttons
        editor.setCaretVisible (false);
        editor.setInterceptsMouseClicks (false, false);
        addAndMakeVisible (editor);

        const char* rows[4] = { "1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM-+/" };
        for (int r = 0; r < 4; ++r)
        {
            if (r == 3) shiftKey = addKey ("Shift", [this] { shift = ! shift; refreshShift(); }, 3);
            for (auto ch : juce::String (rows[r]))
                addKey (juce::String::charToString (ch), [this, ch] { type (juce::String::charToString (ch)); }, r);
        }

        addKey ("<-", [this] { editor.setText (editor.getText().dropLastCharacters (1), false); }, 2);
        addKey ("Cancel", [this] { close(); if (onCancel) onCancel(); }, 4);
        addKey ("Space", [this] { type (" "); }, 4);
        okKey = addKey ("OK", [this] { auto t = editor.getText().trim(); if (t.isEmpty()) return; close(); if (onDone) onDone (t); }, 4);
        okKey->onColour = Theme::green;
        setVisible (false);
    }

    void open (const juce::String& title, const juce::String& current)
    {
        heading = title;
        editor.setText (current, false);
        shift = current.isEmpty();
        refreshShift();
        setVisible (true);
        toFront (false);
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        g.fillAll (Theme::bg);
        drawSectionLabel (g, getLocalBounds().reduced (10, 6).removeFromTop (16), heading);
    }

    void resized() override
    {
        auto r = getLocalBounds().reduced (8);
        r.removeFromTop (20);
        editor.setBounds (r.removeFromTop (48));
        r.removeFromTop (8);

        const int gap = 5;
        const int rowH = (r.getHeight() - gap * 4) / 5;
        for (int row = 0; row < 5; ++row)
        {
            auto rowArea = r.removeFromTop (rowH);
            r.removeFromTop (gap);
            juce::Array<TouchButton*> keys;
            for (int i = 0; i < keyButtons.size(); ++i)
                if (keyRow[i] == row) keys.add (keyButtons[i]);

            // weights: wide keys for Shift / Space / Cancel / OK / backspace
            auto weight = [] (TouchButton* b)
            {
                auto t = b->getButtonText();
                return t == "Space" ? 4.0f : (t.length() > 1 ? 1.6f : 1.0f);
            };
            float total = 0;
            for (auto* k : keys) total += weight (k);
            const float unit = (rowArea.getWidth() - gap * (keys.size() - 1)) / total;
            float x = (float) rowArea.getX();
            for (auto* k : keys)
            {
                const int w = juce::roundToInt (unit * weight (k));
                k->setBounds ((int) x, rowArea.getY(), w, rowArea.getHeight());
                x += (float) w + gap;
            }
        }
    }

private:
    TouchButton* addKey (const juce::String& text, std::function<void()> action, int row)
    {
        auto* b = keyButtons.add (new TouchButton (text));
        b->upperCase = false;
        b->onClick = std::move (action);
        keyRow.add (row);
        addAndMakeVisible (b);
        return b;
    }

    void type (const juce::String& s)
    {
        auto t = s;
        if (t.containsOnly ("ABCDEFGHIJKLMNOPQRSTUVWXYZ")) t = shift ? t : t.toLowerCase();
        editor.setText (editor.getText() + t, false);
        shift = false;                                 // one-shot shift
        refreshShift();
    }

    void refreshShift()
    {
        if (shiftKey) shiftKey->setToggleState (shift, juce::dontSendNotification);
        // label the letter keys so they show what they will type
        for (auto* k : keyButtons)
        {
            auto t = k->getButtonText();
            if (t.length() == 1 && juce::CharacterFunctions::isLetter (t[0]))
                k->setButtonText (shift ? t.toUpperCase() : t.toLowerCase());
        }
        repaint();
    }

    void close() { setVisible (false); }

    juce::TextEditor editor;
    juce::OwnedArray<TouchButton> keyButtons;
    juce::Array<int> keyRow;
    TouchButton *shiftKey = nullptr, *okKey = nullptr;
    juce::String heading;
    bool shift = true;
};
