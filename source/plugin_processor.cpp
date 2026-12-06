#include "plugin_processor.h"
#include "plugin_editor.h"

namespace
{
    constexpr double twoPi = juce::MathConstants<double>::twoPi;

    struct AnyNote : juce::SynthesiserSound
    {
        bool appliesToNote(int) override { return true; }
        bool appliesToChannel(int) override { return true; }
    };

    float blep(double t, double dt)
    {
        if (t < dt) { t /= dt; return (float) (t + t - t * t - 1.0); }
        if (t > 1.0 - dt) { t = (t - 1.0) / dt; return (float) (t * t + t + t + 1.0); }
        return 0.0f;
    }

    struct InstrumentVoice : juce::SynthesiserVoice
    {
        explicit InstrumentVoice(const JukeboxProcessor::VoiceSettings& s) : settings(s) { pluck.resize(4096); }

        bool canPlaySound(juce::SynthesiserSound*) override { return true; }

        void startNote(int note, float velocity, juce::SynthesiserSound*, int) override
        {
            int channel = 1;
            for (int c = 1; c <= 16; ++c)
                if (isPlayingChannel(c))
                    channel = c;
            instrument = settings.channelInstrument[(size_t) channel];
            style = settings.style;
            const double sr = getSampleRate();
            freq = juce::MidiMessage::getMidiNoteInHertz(note);
            phase[0] = phase[1] = phase[2] = carrier = modulator = 0.0;
            low = band = 0.0f;
            age = 0.0;
            brightness = 1.0f;
            brightnessFade = std::exp(-1.0f / (style->indexDecay * (float) sr));
            const float v = 0.3f + 0.7f * velocity;
            amp.setSampleRate(sr);
            switch (instrument)
            {
                case pad:      gain = 0.07f * v; amp.setParameters({ 0.9f, 1.0f, 0.85f, 2.0f }); break;
                case subBass:  gain = 0.26f * v; amp.setParameters({ 0.01f, 0.6f, 0.75f, 0.35f }); break;
                case musicBox: gain = 0.16f * v; amp.setParameters({ 0.002f, 1.4f, 0.0f, 0.6f }); break;
                case strings:  gain = 0.055f * v; amp.setParameters({ 0.35f, 0.5f, 0.9f, 0.9f }); break;
                case flute:    gain = 0.16f * v; amp.setParameters({ 0.08f, 0.3f, 0.85f, 0.25f }); break;
                case lead:     gain = 0.08f * v; amp.setParameters({ 0.01f, 0.3f, 0.7f, 0.25f }); break;
                case synthPluck: gain = 0.11f * v; amp.setParameters({ 0.002f, 0.25f, 0.0f, 0.1f }); break;
                case harp:
                {
                    gain = 0.3f * v;
                    amp.setParameters({ 0.001f, 0.0f, 1.0f, 0.5f });
                    pluckLength = juce::jlimit(2, (int) pluck.size(), juce::roundToInt(sr / freq));
                    float last = 0.0f;
                    for (int i = 0; i < pluckLength; ++i)
                        pluck[(size_t) i] = last = 0.5f * last + 0.5f * (noise.nextFloat() * 2.0f - 1.0f);
                    pluckPos = 0;
                    break;
                }
                default:       gain = 0.18f * v; amp.setParameters({ settings.attack, style->decay, style->sustain, settings.release }); break;
            }
            amp.noteOn();
        }

        void stopNote(float, bool allowTailOff) override
        {
            if (allowTailOff)
                amp.noteOff();
            else
            {
                amp.reset();
                clearCurrentNote();
            }
        }

        void pitchWheelMoved(int) override {}
        void controllerMoved(int, int) override {}

        float lowpass(float x, double cutoff, float res)
        {
            const float g = (float) std::tan(juce::MathConstants<double>::pi * juce::jmin(cutoff, getSampleRate() * 0.45) / getSampleRate());
            const float k = 1.0f - res, a1 = 1.0f / (1.0f + g * (g + k)), a2 = g * a1, a3 = g * a2;
            const float v3 = x - low, v1 = a1 * band + a2 * v3, v2 = low + a2 * band + a3 * v3;
            band = 2.0f * v1 - band;
            low = 2.0f * v2 - low;
            return v2;
        }

        float saw(int i, double dt) { return (float) (2.0 * phase[i] - 1.0) - blep(phase[i], dt); }
        float square(int i, double dt) { return (phase[i] < 0.5 ? 1.0f : -1.0f) + blep(phase[i], dt) - blep(std::fmod(phase[i] + 0.5, 1.0), dt); }
        void advance(int i, double dt) { phase[i] += dt; phase[i] -= std::floor(phase[i]); }

        void renderNextBlock(juce::AudioBuffer<float>& out, int start, int num) override
        {
            if (! isVoiceActive())
                return;
            const double sr = getSampleRate(), dt = freq / sr;
            const double step = twoPi * dt;
            for (int i = start; i < start + num; ++i)
            {
                const float env = amp.getNextSample();
                const double vibrato = 1.0 + (age > 0.3 ? 0.004 * std::sin(twoPi * 5.0 * age) : 0.0);
                float s = 0.0f;
                switch (instrument)
                {
                    case pad:
                        s = lowpass(0.5f * (saw(0, dt * 1.004) + saw(1, dt * 0.996)), 600.0 + freq * 2.0, 0.1f);
                        advance(0, dt * 1.004), advance(1, dt * 0.996);
                        break;
                    case subBass:
                        s = (float) (std::sin(carrier) + 0.15 * std::sin(2.0 * carrier));
                        carrier = std::fmod(carrier + step, twoPi);
                        break;
                    case musicBox:
                    {
                        s = (float) std::sin(carrier + std::sin(modulator) * 1.6 * brightness);
                        carrier = std::fmod(carrier + step, twoPi);
                        modulator = std::fmod(modulator + step * 3.5, twoPi);
                        brightness *= 0.99985f;
                        break;
                    }
                    case harp:
                    {
                        const auto next = (size_t) ((pluckPos + 1) % pluckLength);
                        s = pluck[(size_t) pluckPos];
                        pluck[(size_t) pluckPos] = 0.4985f * (s + pluck[next]);
                        pluckPos = (int) next;
                        break;
                    }
                    case strings:
                        s = lowpass((saw(0, dt * vibrato * 1.003) + saw(1, dt * vibrato * 0.997) + saw(2, dt * vibrato)) / 3.0f, 2400.0, 0.15f);
                        advance(0, dt * vibrato * 1.003), advance(1, dt * vibrato * 0.997), advance(2, dt * vibrato);
                        break;
                    case flute:
                        s = (float) (std::sin(carrier) + 0.08 * std::sin(2.0 * carrier)) + 0.05f * (noise.nextFloat() * 2.0f - 1.0f) * env;
                        carrier = std::fmod(carrier + step * vibrato, twoPi);
                        break;
                    case lead:
                    {
                        const double cutoff = freq * (1.5 + 5.0 * std::exp(-age / 0.3));
                        s = lowpass(0.6f * saw(0, dt) + 0.4f * square(1, dt * 0.5), cutoff, 0.55f);
                        advance(0, dt), advance(1, dt * 0.5);
                        break;
                    }
                    case synthPluck:
                        s = lowpass(square(0, dt), freq * (1.2 + 8.0 * std::exp(-age / 0.08)), 0.4f);
                        advance(0, dt);
                        break;
                    default:
                    {
                        const double mod = std::sin(modulator) * style->index * brightness;
                        s = (float) std::sin(carrier + mod);
                        if (style->detune != 0.0f)
                            s = 0.5f * (s + (float) std::sin(phase[0] * twoPi + mod));
                        carrier = std::fmod(carrier + step, twoPi);
                        phase[0] = std::fmod(phase[0] + dt * std::pow(2.0, style->detune / 1200.0), 1.0);
                        modulator = std::fmod(modulator + step * style->ratio, twoPi);
                        brightness *= brightnessFade;
                        break;
                    }
                }
                for (int ch = 0; ch < out.getNumChannels(); ++ch)
                    out.addSample(ch, i, s * env * gain);
                age += 1.0 / sr;

                if (! amp.isActive() || (instrument == harp && age > 6.0))
                {
                    clearCurrentNote();
                    break;
                }
            }
        }

        const JukeboxProcessor::VoiceSettings& settings;
        const DiscStyle* style = &discStyles[0];
        int instrument = piano;
        juce::ADSR amp;
        juce::Random noise;
        std::vector<float> pluck;
        int pluckLength = 2, pluckPos = 0;
        double freq = 440.0, phase[3] {}, carrier = 0.0, modulator = 0.0, age = 0.0;
        float gain = 0.0f, brightness = 1.0f, brightnessFade = 1.0f, low = 0.0f, band = 0.0f;
    };
}

JukeboxProcessor::JukeboxProcessor()
    : AudioProcessor(BusesProperties()
                         .withInput("Input", juce::AudioChannelSet::stereo(), true)
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)),
      apvts(*this, nullptr, "PARAMS", createLayout())
{
    for (int i = 0; i < 32; ++i)
        synth.addVoice(new InstrumentVoice(voiceSettings));
    synth.addSound(new AnyNote());
}

juce::AudioProcessorValueTreeState::ParameterLayout JukeboxProcessor::createLayout()
{
    using Float = juce::AudioParameterFloat;
    juce::StringArray discNames { "None" };
    for (const auto& d : discStyles)
        discNames.add(d.name);
    return { std::make_unique<Float>(juce::ParameterID { "volume", 1 }, "Volume", 0.0f, 1.0f, 0.5f),
             std::make_unique<Float>(juce::ParameterID { "space", 1 }, "Space", 0.0f, 1.0f, 0.5f),
             std::make_unique<Float>(juce::ParameterID { "tone", 1 }, "Tone", 0.0f, 1.0f, 0.6f),
             std::make_unique<Float>(juce::ParameterID { "attack", 1 }, "Attack", juce::NormalisableRange<float>(0.0f, 500.0f), 27.0f),
             std::make_unique<Float>(juce::ParameterID { "release", 1 }, "Release", juce::NormalisableRange<float>(0.0f, 2000.0f), 400.0f),
             std::make_unique<juce::AudioParameterChoice>(juce::ParameterID { "disc", 1 }, "Disc",
                 discNames, 0) };
}

void JukeboxProcessor::prepareToPlay(double sr, int maxBlock)
{
    sampleRate = sr;
    noteBuffer.setSize(2, maxBlock);
    synth.setCurrentPlaybackSampleRate(sr);
    reverb.setSampleRate(sr);
    reverb.reset();
    wobbleLine.setSize(2, (int) (sr * 0.05));
    wobbleLine.clear();
    wobblePos = 0;
    lowpassState[0] = lowpassState[1] = 0.0f;
    held.fill(false);
    chordWasHeld = false;
    numPendingOffs = 0;
    samplesToStep = 0.0;
    gateGain = 1.0f;
}

void JukeboxProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;

    const int disc = currentDisc();
    const auto volume = apvts.getRawParameterValue("volume")->load();

    double bpm = 120.0;
    std::optional<double> ppq;
    if (auto* head = getPlayHead())
        if (const auto pos = head->getPosition())
        {
            if (const auto b = pos->getBpm(); b && *b > 20.0 && std::isfinite(*b))
                bpm = juce::jmin(*b, 999.0);
            if (const auto p = pos->getPpqPosition(); p && pos->getIsPlaying())
                ppq = *p;
        }

    buffer.applyGain(volume * 2.0f);
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        for (auto& s : juce::Span(buffer.getWritePointer(ch), (size_t) buffer.getNumSamples()))
            if (! std::isfinite(s))
                s = 0.0f;

    for (const auto meta : midi)
    {
        const auto m = meta.getMessage();
        if (m.getChannel() >= song::firstSongChannel || (m.isNoteOnOrOff() && song::isControlNote(m.getNoteNumber())))
        {
            if (m.isNoteOn())
                writtenSong = true, stepsWithoutWritten = 0;
            continue;
        }
        if (m.isNoteOn())
        {
            held[(size_t) m.getNoteNumber()] = true;
            if (writtenSong)
                continue;
            for (auto& w : pitchWeights)
                w *= 0.97f;
            pitchWeights[(size_t) (m.getNoteNumber() % 12)] += 1.0f;
            songKey.store(song::detectKey(pitchWeights));
            for (size_t i = 0; i + 1 < motif.size(); ++i)
                motif[i].store(motif[i + 1].load());
            motif.back().store(m.getNoteNumber());
            motifLen.store(juce::jmin(motifLen.load() + 1, (int) motif.size()));
            heardNotes.store(true);
        }
        else if (m.isNoteOff())
            held[(size_t) m.getNoteNumber()] = false;
        else if (m.isAllNotesOff() || m.isAllSoundOff())
            held.fill(false);
    }

    if (disc >= 0 || (ppq && (plan.numParts > 0 || planPending.load())))
        generateFromChord(midi, buffer.getNumSamples(), bpm, ppq);
    else if (std::exchange(chordWasHeld, false) || numPendingOffs > 0)
    {
        for (int i = 0; i < numPendingOffs; ++i)
            midi.addEvent(juce::MidiMessage::noteOff(pendingOffs[(size_t) i].channel, pendingOffs[(size_t) i].note), 0);
        numPendingOffs = 0;
    }

    const int sound = disc >= 0 ? disc : plan.disc;
    const auto& style = sound >= 0 ? discStyles[sound] : plainPiano;
    voiceSettings.style = &style;
    auto& instruments = voiceSettings.channelInstrument;
    instruments.fill(piano);
    instruments[song::bellsChannel] = style.ensemble.bells;
    instruments[song::padChannel] = style.ensemble.pad;
    instruments[song::melodyChannel] = style.ensemble.melody;
    instruments[song::bassChannel] = style.ensemble.bass;
    instruments[song::arpChannel] = style.ensemble.arp;

    {
        juce::MidiBuffer sounding;
        for (const auto meta : midi)
        {
            const auto m = meta.getMessage();
            const bool control = m.isNoteOnOrOff() && song::isControlNote(m.getNoteNumber());
            if (m.getChannel() != song::redstoneChannel && ! control)
                sounding.addEvent(m, meta.samplePosition);
            else if (! m.isNoteOnOrOff() || m.getNoteNumber() >= numRepeaterLengths)
            {
                if (m.isAllNotesOff())
                    songGateNotes = 0;
            }
            else if (m.isNoteOn())
            {
                songGate = m.getNoteNumber();
                ++songGateNotes;
            }
            else
                songGateNotes = juce::jmax(0, songGateNotes - 1);
        }
        midi.swapWith(sounding);
    }
    if (! ppq)
        songGateNotes = 0, planGate = -1;
    if (songGateNotes == 0)
        songGate = -1;
    hostBpm.store(bpm);
    voiceSettings.attack = apvts.getRawParameterValue("attack")->load() / 1000.0f;
    voiceSettings.release = juce::jmax(0.01f, apvts.getRawParameterValue("release")->load() / 1000.0f);

    for (const auto meta : midi)
        if (meta.getMessage().isNoteOn())
            ++notesStarted;
    if (! ppq)
        songSection.store(-1);

    auto& notes = noteBuffer;
    notes.setSize(buffer.getNumChannels(), buffer.getNumSamples(), false, false, true);
    notes.clear();
    synth.renderNextBlock(notes, midi, 0, buffer.getNumSamples());
    for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
        buffer.addFrom(ch, 0, notes, ch, 0, buffer.getNumSamples(), volume * 2.0f);

    applyDiscEffects(buffer, style);
    const int gate = planGate >= 0 ? planGate : songGate;
    gateShown.store(gate >= 0);
    if (gate >= 0)
        gateRepeater = gate;
    if (gate >= 0 || gateDepth > 0.001f)
        applyRedstoneGate(buffer, bpm, ppq, gateRepeater, gate >= 0);
    else
        gateGain = 1.0f, gateDepth = 0.0f;
    outputLevel.store(buffer.getMagnitude(0, buffer.getNumSamples()));
}

void JukeboxProcessor::generateFromChord(juce::MidiBuffer& midi, int numSamples, double bpm, std::optional<double> ppq)
{
    std::array<int, 16> chord {};
    int chordSize = 0;
    for (int n = 0; n < 128 && chordSize < (int) chord.size(); ++n)
        if (held[(size_t) n])
            chord[(size_t) chordSize++] = n;

    generated.clear();
    for (int i = 0; i < numPendingOffs;)
    {
        auto& off = pendingOffs[(size_t) i];
        if (off.samplesLeft < numSamples)
        {
            generated.addEvent(juce::MidiMessage::noteOff(off.channel, off.note), juce::jmax(0, off.samplesLeft));
            off = pendingOffs[(size_t) --numPendingOffs];
        }
        else
            ++i;
    }

    auto newSong = [&]
    {
        auto next = composeSong(bpm, random);
        if (const juce::SpinLock::ScopedTryLockType lock(planLock); lock.isLocked())
            plan = next;
        songStep = 0;
        lastMelody = -1;
        triggerAsyncUpdate();
    };
    if (planPending.load())
        if (const juce::SpinLock::ScopedTryLockType lock(planLock); lock.isLocked())
        {
            plan = pendingPlan;
            planPending.store(false);
            songStep = 0;
            lastMelody = -1;
        }
    if (ppq && ! std::exchange(wasPlaying, true))
    {
        songStep = 0;
        lastMelody = -1;
        if (plan.numParts == 0 && ! writtenSong)
            newSong();
    }
    else if (! ppq)
        wasPlaying = false;

    const double stepBeats = ppq ? plan.stepBeats : 0.5;
    const double stepLen = sampleRate * 60.0 / bpm * stepBeats;
    if (ppq)
    {
        const double eighths = *ppq / stepBeats;
        int next = (int) std::ceil(eighths - 1.0e-6);
        if (next == step - 1 && eighths - (double) next > -0.01)
            next = step;
        step = next;
        samplesToStep = ((double) step - eighths) * stepLen;
    }
    else if (chordSize > 0 && ! chordWasHeld)
    {
        samplesToStep = 0.0;
        step = 0;
    }
    chordWasHeld = chordSize > 0;

    while (samplesToStep < numSamples)
    {
        const int at = juce::jmax(0, (int) samplesToStep);
        if (ppq && writtenSong)
        {
            planGate = -1;
            if (++stepsWithoutWritten <= 32)
            {
                songSection.store(-1);
                ++step;
                samplesToStep += stepLen;
                continue;
            }
            writtenSong = false;
            newSong();
        }
        const int kind = song::playStep(plan, ppq ? songStep : step, ppq.has_value(), chord.data(), chordSize, lastMelody,
            [&](int channel, int note, float velocity, double steps)
            {
                if (note < 0 || note > 127 || numPendingOffs >= (int) pendingOffs.size())
                    return;
                generated.addEvent(juce::MidiMessage::noteOn(channel, note, velocity), at);
                pendingOffs[(size_t) numPendingOffs++] = { note, channel, at + (int) (stepLen * steps) };
            });
        if (ppq)
        {
            songSection.store(kind);
            planGate = song::redstoneAt(plan, songStep);
            ++songStep;
        }
        ++step;
        samplesToStep += stepLen;
    }
    samplesToStep -= numSamples;
    for (int i = 0; i < numPendingOffs; ++i)
        pendingOffs[(size_t) i].samplesLeft -= numSamples;

    midi.addEvents(generated, 0, numSamples, 0);
}

int JukeboxProcessor::voicesInUse() const
{
    int n = 0;
    for (int i = 0; i < synth.getNumVoices(); ++i)
        n += synth.getVoice(i)->isVoiceActive();
    return n;
}

song::Plan JukeboxProcessor::currentSong()
{
    const juce::SpinLock::ScopedLockType lock(planLock);
    return planPending.load() ? pendingPlan : plan;
}

song::Plan JukeboxProcessor::composeSong(double bpm, juce::Random& rng)
{
    const int heard = songKey.load(), pick = rng.nextInt(4);
    const int relative = heard < 12 ? 12 + (heard + 9) % 12 : (heard % 12 + 3) % 12;
    const int key = ! heardNotes.load() || pick == 3 ? rng.nextInt(24) : pick == 2 ? relative : heard;
    songKey.store(key);
    int notes[8] {};
    const int n = rng.nextBool() ? juce::jlimit(0, 8, motifLen.load()) : 0;
    for (int i = 0; i < n; ++i)
        notes[i] = motif[(size_t) (8 - n + i)].load();
    const int disc = currentDisc() >= 0 ? currentDisc() : rng.nextInt(numDiscStyles);
    auto song = song::compose((unsigned) rng.nextInt(), bpm, key, discStyles[disc].feel, notes, n);
    song.disc = disc;
    return song;
}

void JukeboxProcessor::generateSong()
{
    auto next = composeSong(hostBpm.load(), juce::Random::getSystemRandom());
    {
        const juce::SpinLock::ScopedLockType lock(planLock);
        pendingPlan = next;
        planPending.store(true);
    }
    handleAsyncUpdate();
}

void JukeboxProcessor::handleAsyncUpdate()
{
    const auto file = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory)
                          .getChildFile("Jukebox").getChildFile("Jukebox song " + juce::Time::getCurrentTime().formatted("%Y-%m-%d %H-%M-%S") + ".mid").getNonexistentSibling();
    if (writeSongMidi(file))
        lastSong = file;
    const auto flSettings = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("Image-Line/FL Studio/Settings");
    if (flSettings.isDirectory())
        writeSongScript(flSettings.getChildFile("Piano roll scripts/Jukebox song.pyscript"));
}

template <typename Fn>
static void forEachSongNote(const song::Plan& song, Fn&& fn)
{
    int lastMelody = -1;
    for (int st = 0; st < song.totalBars * 8; ++st)
    {
        if (st % 16 == 0)
            fn(st, song::redstoneChannel, song::songMarkerNote, 0.1f, 1.0);
        song::playStep(song, st, true, nullptr, 0, lastMelody,
                       [&](int channel, int note, float velocity, double steps) { fn(st, channel, note, velocity, steps); });
    }
}

bool JukeboxProcessor::writeSongScript(const juce::File& file)
{
    const auto song = currentSong();
    if (song.numParts == 0)
        return false;
    const int seconds = juce::roundToInt(song.seconds());
    const juce::String about = juce::String(song::noteNames[song.key % 12]) + (song.key < 12 ? " major" : " minor") + ", "
                             + juce::String(seconds / 60) + ":" + juce::String(seconds % 60).paddedLeft('0', 2)
                             + " at " + juce::String(juce::roundToInt(song.bpm)) + " BPM";
    juce::String py;
    py << "# Written by the Jukebox plugin: its last song (" << about << "). Run it from the piano roll's script menu.\n"
       << "import flpianoroll as flp\n\n"
       << "# step, length (in steps of " << song.stepBeats << " beats), pitch, colour (10-15 = MIDI channel 11-16), velocity\n"
       << "NOTES = [\n";
    forEachSongNote(song, [&](int st, int channel, int note, float velocity, double steps)
    {
        py << "(" << st << "," << juce::String(steps, 2) << "," << note << "," << (channel - 1) << "," << juce::String(velocity, 2) << "),\n";
    });
    py << "]\n\n"
       << "def createDialog():\n"
       << "    return flp.ScriptDialog('Jukebox song', 'Replaces this piano roll\\'s notes with the Jukebox\\'s last song (" << about << "). "
       << "Set the project to " << juce::roundToInt(song.bpm) << " BPM to hear it as it was made.')\n\n"
       << "def apply(form):\n"
       << "    for i in range(flp.score.noteCount - 1, -1, -1):  # the song before it goes, so they don't stack\n"
       << "        flp.score.deleteNote(i)\n"
       << "    half = flp.score.PPQ * " << song.stepBeats << "\n"
       << "    for step, length, pitch, colour, velocity in NOTES:\n"
       << "        n = flp.Note()\n"
       << "        n.number = pitch\n"
       << "        n.time = int(step * half)\n"
       << "        n.length = max(1, int(length * half))\n"
       << "        n.color = colour\n"
       << "        n.velocity = velocity\n"
       << "        flp.score.addNote(n)\n";
    file.getParentDirectory().createDirectory();
    return file.replaceWithText(py);
}

bool JukeboxProcessor::writeSongMidi(const juce::File& file)
{
    const auto song = currentSong();
    if (song.numParts == 0)
        return false;

    const int ticksPerStep = juce::roundToInt(960 * song.stepBeats);
    juce::MidiMessageSequence tracks[6];
    static constexpr const char* names[6] = { "Bells", "Redstone", "Chords", "Melody", "Bass", "Arpeggio" };
    for (int t = 0; t < 6; ++t)
        tracks[t].addEvent(juce::MidiMessage::textMetaEvent(3, names[t]), 0.0);
    tracks[0].addEvent(juce::MidiMessage::tempoMetaEvent(juce::roundToInt(60000000.0 / song.bpm)), 0.0);
    forEachSongNote(song, [&](int st, int channel, int note, float velocity, double steps)
    {
        auto& t = tracks[channel - song::firstSongChannel];
        t.addEvent(juce::MidiMessage::noteOn(channel, note, velocity), st * ticksPerStep);
        t.addEvent(juce::MidiMessage::noteOff(channel, note), (st + steps) * ticksPerStep - 1);
    });
    juce::MidiFile out;
    out.setTicksPerQuarterNote(960);
    for (auto& t : tracks)
    {
        t.sort();
        t.updateMatchedPairs();
        out.addTrack(t);
    }
    file.getParentDirectory().createDirectory();
    file.deleteFile();
    juce::FileOutputStream stream(file);
    return stream.openedOk() && out.writeTo(stream);
}

void JukeboxProcessor::applyRedstoneGate(juce::AudioBuffer<float>& buffer, double bpm, std::optional<double> ppq, int repeater, bool on)
{
    const float ease = 1.0f - std::exp(-1.0f / (0.4f * (float) sampleRate));
    const double beats = repeaterBeats[repeater];
    const double beatsPerSample = bpm / 60.0 / sampleRate;
    const double start = ppq ? *ppq : freeBeat;
    const float attack = 1.0f - std::exp(-1.0f / (0.004f * (float) sampleRate));
    const float fall = 1.0f - std::exp(-1.0f / (0.015f * (float) sampleRate));

    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const double phase = std::fmod(start + i * beatsPerSample, beats) / beats;
        const double shape = 0.5 * (1.0 + std::cos(juce::MathConstants<double>::twoPi * phase));
        const float target = 0.35f + 0.65f * (float) shape;
        gateGain += (target - gateGain) * (target > gateGain ? attack : fall);
        gateDepth += ((on ? 1.0f : 0.0f) - gateDepth) * ease;
        const float gain = 1.0f - gateDepth * (1.0f - gateGain);
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.setSample(ch, i, buffer.getSample(ch, i) * gain);
    }
    freeBeat = std::fmod(start + buffer.getNumSamples() * beatsPerSample, 64.0);
}

void JukeboxProcessor::applyDiscEffects(juce::AudioBuffer<float>& buffer, const DiscStyle& style)
{
    const int n = buffer.getNumSamples(), chans = juce::jmin(2, buffer.getNumChannels());
    const float tone = apvts.getRawParameterValue("tone")->load();
    const float space = apvts.getRawParameterValue("space")->load();
    const float cutoff = juce::jlimit(200.0f, 18000.0f, style.cutoff * std::pow(2.0f, (tone - 0.6f) * 4.0f));
    const float lowpass = 1.0f - std::exp(-(float) twoPi * cutoff / (float) sampleRate);
    const int lineLen = wobbleLine.getNumSamples();
    if (chans == 0 || lineLen == 0)
        return;
    const float steps = style.bits > 0 ? (float) (1 << (style.bits - 1)) : 0.0f;

    for (int i = 0; i < n; ++i)
    {
        const double t = lfoTime + i / sampleRate;

        if (dropLeft > 0)
            --dropLeft;
        else if (style.dropouts > 0.0f && random.nextFloat() < style.dropouts / (float) sampleRate)
            dropLeft = (int) (sampleRate * (0.04 + 0.11 * random.nextDouble()));
        dropGain += ((dropLeft > 0 ? 0.6f : 1.0f) - dropGain) * 0.002f;

        const float trem = 1.0f - style.tremDepth * (0.5f + 0.5f * (float) std::sin(twoPi * style.tremRate * t));
        const float delayMs = 6.0f + style.wow * (float) std::sin(twoPi * 0.55 * t) + style.flutter * (float) std::sin(twoPi * 7.0 * t);
        const float delay = delayMs * 0.001f * (float) sampleRate;

        for (int ch = 0; ch < chans; ++ch)
        {
            float s = buffer.getSample(ch, i);
            if (style.wow > 0.0f || style.flutter > 0.0f)
            {
                wobbleLine.setSample(ch, wobblePos, s);
                float readPos = (float) wobblePos - delay;
                if (readPos < 0.0f)
                    readPos += (float) lineLen;
                const int a = (int) readPos, b = (a + 1) % lineLen;
                const float frac = readPos - (float) a;
                s = wobbleLine.getSample(ch, a) * (1.0f - frac) + wobbleLine.getSample(ch, b) * frac;
            }
            if (steps > 0.0f)
                s = std::round(s * steps) / steps;
            lowpassState[ch] += (s - lowpassState[ch]) * lowpass;
            buffer.setSample(ch, i, lowpassState[ch] * trem * dropGain);
        }
        wobblePos = (wobblePos + 1) % lineLen;
    }
    lfoTime = std::fmod(lfoTime + n / sampleRate, 1000.0);

    juce::Reverb::Parameters rp;
    rp.roomSize = 0.75f;
    rp.damping = 0.5f;
    rp.wetLevel = juce::jlimit(0.0f, 1.0f, style.space * space * 2.0f) * 0.5f;
    rp.dryLevel = 1.0f - rp.wetLevel * 0.5f;
    rp.width = 1.0f;
    reverb.setParameters(rp);
    if (chans == 2)
        reverb.processStereo(buffer.getWritePointer(0), buffer.getWritePointer(1), n);
    else
        reverb.processMono(buffer.getWritePointer(0), n);
}

juce::AudioProcessorEditor* JukeboxProcessor::createEditor()
{
    return new JukeboxEditor(*this);
}

void JukeboxProcessor::getStateInformation(juce::MemoryBlock& destData)
{
    const auto state = apvts.copyState();
    std::unique_ptr<juce::XmlElement> xml(state.createXml());
    copyXmlToBinary(*xml, destData);
}

void JukeboxProcessor::setStateInformation(const void* data, int sizeInBytes)
{
    std::unique_ptr<juce::XmlElement> xml(getXmlFromBinary(data, sizeInBytes));
    if (xml != nullptr && xml->hasTagName(apvts.state.getType()))
        apvts.replaceState(juce::ValueTree::fromXml(*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new JukeboxProcessor();
}
