#pragma once

#include <juce_audio_utils/juce_audio_utils.h>
#include "plugin_processor.h"

class JukeboxEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit JukeboxEditor(JukeboxProcessor&);
    ~JukeboxEditor() override;

    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseMove(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    void mouseExit(const juce::MouseEvent&) override;
    void resized() override;

private:
    void timerCallback() override;
    bool leverShown() const;
    int shownKey = -1, shownSection = -2;
    bool midiDragArmed = false;
    juce::String midiStatus;
    juce::uint32 midiStatusUntil = 0;
    juce::File songShown;
    bool haveSong();
    int discInJukebox() const;
    void setDisc(int disc);

    void insertDisc(int disc, juce::Point<float> from);
    int shelfDiscAt(juce::Point<float>) const;

    struct DiscFlight { int disc; float t; bool inserting; juce::Point<float> from; };
    std::vector<DiscFlight> flights;
    int discDrawn = -1;
    int suggestedDisc() const;
    int songSuggestion = -1;
    int suggestionDrawn = -1;
    int dragDisc = -1, hoverDisc = -1;
    bool hoverSuggestion = false;
    juce::Point<float> dragPos;
    bool dragMoved = false;
    int notesSeen = 0;

    JukeboxProcessor& proc;

    struct Note { juce::Point<float> pos, vel; float age; juce::Colour colour; };
    static constexpr float noteLife = 1.8f;
    std::vector<Note> notes;
    float spawnClock = 0.0f;
    juce::Random rng;

    juce::Image topTexture, sideTexture;
    bool redstoneDrawnOn = false;
    juce::Image background;
    static constexpr int leftPad = 11;
    static constexpr int rightShift = 73;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(JukeboxEditor)
};
