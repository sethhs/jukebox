#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "disc_styles.h"
#include "song.h"

inline constexpr const char* repeaterNames[] = { "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32" };
inline constexpr double repeaterBeats[] = { 1.0, 0.5, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
inline constexpr int numRepeaterLengths = 6;

class JukeboxProcessor : public juce::AudioProcessor, private juce::AsyncUpdater
{
public:
    JukeboxProcessor();

    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Jukebox"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 2.0; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;
    std::atomic<float> outputLevel { 0.0f };
    std::atomic<int> notesStarted { 0 };

    int currentDisc() const { return juce::roundToInt(apvts.getRawParameterValue("disc")->load()) - 1; }

    std::atomic<int> songKey { 0 }, songSection { -1 };
    std::atomic<double> hostBpm { 120.0 };
    std::atomic<bool> gateShown { false };
    song::Plan currentSong();
    int voicesInUse() const;
    void generateSong();
    bool writeSongMidi(const juce::File&);
    bool writeSongScript(const juce::File&);
    juce::File lastSong;

    struct EditorImages { float scale = 0.0f; juce::Image redstone[2]; juce::Image jukebox; } editorImages;

    struct VoiceSettings
    {
        const DiscStyle* style = &discStyles[7];
        float attack = 0.027f, release = 0.4f;
        std::array<int, 17> channelInstrument {};
    };

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    void applyDiscEffects(juce::AudioBuffer<float>&, const DiscStyle&);
    void generateFromChord(juce::MidiBuffer&, int numSamples, double bpm, std::optional<double> ppq);
    void applyRedstoneGate(juce::AudioBuffer<float>&, double bpm, std::optional<double> ppq, int repeater, bool on);

    std::array<bool, 128> held {};
    bool chordWasHeld = false;
    double samplesToStep = 0.0;
    int step = 0, lastMelody = -1;
    struct PendingOff { int note, channel, samplesLeft; };
    std::array<PendingOff, 64> pendingOffs {};
    int numPendingOffs = 0;
    juce::MidiBuffer generated;

    std::array<float, 12> pitchWeights {};
    std::array<std::atomic<int>, 8> motif {};
    std::atomic<int> motifLen { 0 };
    std::atomic<bool> heardNotes { false };
    song::Plan composeSong(double bpm, juce::Random&);
    song::Plan pendingPlan;
    std::atomic<bool> planPending { false };

    song::Plan plan;
    juce::SpinLock planLock;
    bool wasPlaying = false;
    int songStep = 0;
    bool writtenSong = false;
    int stepsWithoutWritten = 0;
    void handleAsyncUpdate() override;

    double freeBeat = 0.0;
    float gateGain = 1.0f;
    float gateDepth = 0.0f;
    int gateRepeater = 0;
    int songGate = -1;
    int songGateNotes = 0;
    int planGate = -1;

    VoiceSettings voiceSettings;
    juce::Synthesiser synth;
    juce::Reverb reverb;
    juce::AudioBuffer<float> noteBuffer;

    double sampleRate = 44100.0;
    double lfoTime = 0.0;
    juce::AudioBuffer<float> wobbleLine;
    int wobblePos = 0;
    float lowpassState[2] {};
    float dropGain = 1.0f;
    int dropLeft = 0;
    juce::Random random;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(JukeboxProcessor)
};
