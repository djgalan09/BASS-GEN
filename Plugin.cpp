#include <juce_audio_utils/juce_audio_utils.h>

static const juce::StringArray keys { "C","C#","Db","D","D#","Eb","E","F","F#","Gb","G","G#","Ab","A","A#","Bb","B" };
static const juce::StringArray scaleNames { "Mayor","Menor natural",juce::String::fromUTF8("Menor armónica"),juce::String::fromUTF8("Dórico"),"Frigio","Lidio","Mixolidio" };
static const juce::StringArray rhythms { "House","Tech house","Afro house","Afrobeat",juce::String::fromUTF8("Reggaetón") };
static const int scales[7][7] = { {0,2,4,5,7,9,11},{0,2,3,5,7,8,10},{0,2,3,5,7,8,11},{0,2,3,5,7,9,10},{0,1,3,5,7,8,10},{0,2,4,6,7,9,11},{0,2,4,5,7,9,10} };
static const int letterPitch[7] = { 0,2,4,5,7,9,11 };

static int interval(int s, int d, int steps) { return (scales[s][(d + steps) % 7] - scales[s][d] + 12) % 12; }

static int rootPitch(int key, int s, int d)
{
    auto k = keys[key];
    int p = letterPitch[juce::String("CDEFGAB").indexOfChar(k[0])] + (k.endsWith("#") ? 1 : 0) - (k.length() > 1 && k[1] == 'b' ? 1 : 0);
    return (p + scales[s][d] + 12) % 12;
}

static juce::String chordName(int key, int s, int d, bool seventh)
{
    int letter = (juce::String("CDEFGAB").indexOfChar(keys[key][0]) + d) % 7;
    int diff = (rootPitch(key, s, d) - letterPitch[letter] + 18) % 12 - 6;
    int third = interval(s, d, 2), fifth = interval(s, d, 4), sev = interval(s, d, 6);
    juce::String q;
    if (third == 4 && fifth == 8)      q = seventh ? (sev == 11 ? "maj7#5" : "7#5") : "aug";
    else if (third == 3 && fifth == 6) q = seventh ? (sev == 9 ? "dim7" : "m7b5") : "dim";
    else if (third == 3)               q = seventh ? (sev == 11 ? "m(maj7)" : "m7") : "m";
    else                               q = seventh ? (sev == 11 ? "maj7" : "7") : "";
    return juce::String::charToString("CDEFGAB"[letter]) + juce::String::repeatedString(diff > 0 ? "#" : "b", std::abs(diff)) + q;
}

class BassGen : public juce::AudioProcessor
{
public:
    juce::ValueTree state { "bassgen" };
    juce::MidiMessageSequence sequence; // tiempos en negras
    double length = 16.0;

    BassGen() : AudioProcessor(BusesProperties().withOutput("Out", juce::AudioChannelSet::stereo(), true))
    {
        state.setProperty("key", 0, nullptr).setProperty("scale", 0, nullptr).setProperty("rhythm", 0, nullptr)
             .setProperty("chords", false, nullptr).setProperty("live", true, nullptr)
             .setProperty("selected", 0, nullptr);
        newIdeas();
    }

    int get(const char* id) const { return (int) state[id]; }
    juce::StringArray ideas() const { return juce::StringArray::fromTokens(state["ideas"].toString(), " ", ""); }

    // Cada idea es "progresión:semilla"; la semilla reproduce siempre la misma melodía
    void newIdeas()
    {
        const bool major = get("scale") == 0 || get("scale") >= 5;
        const auto progressions = juce::StringArray::fromTokens(major ? "0453 5304 0534 1405 3425 0354" : "0526 0340 0656 5600 0362 0534", " ", "");
        juce::String text;
        for (int i = 0; i < 10; ++i)
            text << progressions[juce::Random::getSystemRandom().nextInt(progressions.size())] << ":" << juce::Random::getSystemRandom().nextInt(1000000) << " ";
        state.setProperty("ideas", text.trim(), nullptr);
        rebuild();
    }

    juce::String describe(const juce::String& idea) const
    {
        juce::StringArray names;
        for (int i = 0; i < 4; ++i)
            names.add(chordName(get("key"), get("scale"), idea[i] - '0', false));
        return "Bajo " + idea.fromFirstOccurrenceOf(":", false, false) + "   (" + names.joinIntoString(" - ") + ")";
    }

    void rebuild()
    {
        // Pares {inicio, duración} en semicorcheas: House, Tech house, Afro house, Afrobeat, Reggaetón
        static const std::vector<int> patterns[5] = { {2,2,6,2,10,2,14,2}, {2,1,3,1,6,1,7,1,10,1,11,1,14,1,15,1},
            {0,3,3,3,7,2,10,3,14,2}, {0,3,6,2,8,3,11,2,14,2}, {0,3,3,3,6,2,8,3,11,3,14,2} };
        const auto idea = ideas()[get("selected")];
        const int s = get("scale"), r = get("rhythm"), key = get("key");
        const int seed = idea.fromFirstOccurrenceOf(":", false, false).getIntValue();
        juce::MidiMessageSequence next;
        auto add = [&next](double start, double len, int note, int velocity)
        {
            next.addEvent(juce::MidiMessage::noteOn(1, note, (juce::uint8) velocity), start);
            next.addEvent(juce::MidiMessage::noteOff(1, note), start + len - 0.02);
        };
        for (int bar = 0; bar < 4; ++bar)
        {
            const int d = idea[bar] - '0', root = 36 + rootPitch(key, s, d);
            juce::Random random(seed + (bar % 2)); // los compases 1 y 3 repiten el groove
            const auto& p = patterns[r];
            for (size_t i = 0; i < p.size(); i += 2)
            {
                // Predomina la raíz; a veces octava, quinta o séptima
                const int choice = i == 0 ? 0 : random.nextInt(10);
                int note = root;
                if (choice == 6 || choice == 7) note = root + 12;
                if (choice == 8) note = root + interval(s, d, 4);
                if (choice == 9) note = root + interval(s, d, 6);
                // Nota de paso hacia el acorde siguiente
                if (i + 2 == p.size() && bar % 2 == 1)
                {
                    const int target = 36 + rootPitch(key, s, idea[(bar + 1) % 4] - '0');
                    int closest = root, distance = 100;
                    for (int k = 0; k < 7; ++k)
                        for (int n : { 24 + rootPitch(key, s, k), 36 + rootPitch(key, s, k), 48 + rootPitch(key, s, k) })
                            if (n != target && std::abs(n - target) < distance) { closest = n; distance = std::abs(n - target); }
                    note = closest;
                }
                add(bar * 4.0 + p[i] * 0.25, p[i + 1] * 0.25, note, p[i] % 4 == 2 ? 108 : 94);
            }
            if (get("chords") != 0)
                for (int k : { 0, 2, 4 }) add(bar * 4.0, 4.0, 60 + rootPitch(key, s, (d + k) % 7), 60);
        }
        next.sort();
        const juce::SpinLock::ScopedLockType lock(mutex);
        sequence.swapWith(next);
        length = 16.0;
        changed = true;
    }

    juce::File writeMidi() const
    {
        juce::MidiMessageSequence ticks;
        for (auto* e : sequence)
        {
            auto m = e->message;
            m.setTimeStamp(m.getTimeStamp() * 960.0);
            ticks.addEvent(m);
        }
        juce::MidiFile file;
        file.setTicksPerQuarterNote(960);
        file.addTrack(ticks);
        auto folder = juce::File::getSpecialLocation(juce::File::userDocumentsDirectory).getChildFile("BassGen DJ Galan");
        folder.createDirectory();
        auto target = folder.getNonexistentChildFile(juce::File::createLegalFileName("BassGen " + keys[get("key")] + " " + describe(ideas()[get("selected")])), ".mid");
        if (auto out = target.createOutputStream())
            file.writeTo(*out);
        return target;
    }

    void prepareToPlay(double rate, int) override { sampleRate = rate; synthNotes.fill(false); phase.fill(0.0); }
    void releaseResources() override {}

    void processBlock(juce::AudioBuffer<float>& audio, juce::MidiBuffer& midi) override
    {
        audio.clear();
        midi.clear();
        const int samples = audio.getNumSamples();
        const juce::SpinLock::ScopedTryLockType lock(mutex);
        if (! lock.isLocked()) return;

        double ppq = 0, bpm = 120;
        bool playing = false;
        if (auto* head = getPlayHead())
            if (auto pos = head->getPosition())
            {
                playing = pos->getIsPlaying();
                ppq = pos->getPpqPosition().orFallback(0.0);
                bpm = pos->getBpm().orFallback(120.0);
            }
        const bool run = playing && (bool) state["live"];
        if (changed || ! run)
        {
            for (int n = 0; n < 128; ++n)
                if (synthNotes[(size_t) n]) { midi.addEvent(juce::MidiMessage::noteOff(1, n), 0); synthNotes[(size_t) n] = false; }
            changed = false;
        }
        if (run)
        {
            const double perSample = bpm / 60.0 / sampleRate, end = ppq + samples * perSample;
            for (auto* e : sequence)
                for (double t = e->message.getTimeStamp() + std::ceil((ppq - e->message.getTimeStamp()) / length) * length; t < end; t += length)
                {
                    midi.addEvent(e->message, juce::jlimit(0, samples - 1, (int) ((t - ppq) / perSample)));
                    synthNotes[(size_t) e->message.getNoteNumber()] = e->message.isNoteOn();
                }
        }
        // Sonido de referencia sencillo (senoidal)
        for (int n = 0; n < 128; ++n)
            if (synthNotes[(size_t) n])
            {
                const double inc = juce::MidiMessage::getMidiNoteInHertz(n) * juce::MathConstants<double>::twoPi / sampleRate;
                for (int i = 0; i < samples; ++i)
                {
                    const float v = 0.14f * (float) std::sin(phase[(size_t) n] += inc);
                    for (int c = 0; c < audio.getNumChannels(); ++c) audio.addSample(c, i, v);
                }
            }
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "BassGen DJ Galan"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    double getTailLengthSeconds() const override { return 0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock& data) override { if (auto xml = state.createXml()) copyXmlToBinary(*xml, data); }
    void setStateInformation(const void* data, int size) override
    {
        if (auto xml = getXmlFromBinary(data, size))
            if (xml->hasTagName("bassgen")) { state.copyPropertiesFrom(juce::ValueTree::fromXml(*xml), nullptr); rebuild(); }
    }

private:
    juce::SpinLock mutex;
    bool changed = false;
    double sampleRate = 44100.0;
    std::array<bool, 128> synthNotes {};
    std::array<double, 128> phase {};
};

class Editor : public juce::AudioProcessorEditor, public juce::DragAndDropContainer, private juce::ListBoxModel
{
public:
    explicit Editor(BassGen& owner) : AudioProcessorEditor(owner), plugin(owner), drag(*this)
    {
        setup(key, keys, "key");
        setup(scale, scaleNames, "scale");
        setup(rhythm, rhythms, "rhythm");
        setup(chords, "Acordes de fondo", "chords");
        setup(live, "Tocar con el DAW", "live");
        addAndMakeVisible(generate);
        generate.onClick = [this] { plugin.newIdeas(); list.updateContent(); list.repaint(); };
        addAndMakeVisible(list);
        list.setModel(this);
        list.setRowHeight(28);
        list.selectRow(plugin.get("selected"));
        addAndMakeVisible(drag);
        setSize(560, 520);
    }

    void paint(juce::Graphics& g) override
    {
        g.fillAll(juce::Colour(0xff16141e));
        g.setColour(juce::Colours::white);
        g.setFont(24.0f);
        g.drawText(juce::String::fromUTF8("BASSGEN · DJ GALÁN"), 20, 10, 520, 34, juce::Justification::centredLeft);
    }

    void resized() override
    {
        key.setBounds(20, 55, 90, 28);
        scale.setBounds(120, 55, 220, 28);
        rhythm.setBounds(350, 55, 190, 28);
        chords.setBounds(20, 95, 190, 26);
        live.setBounds(225, 95, 160, 26);
        generate.setBounds(400, 93, 140, 30);
        list.setBounds(20, 135, 520, 285);
        drag.setBounds(20, 435, 520, 65);
    }

private:
    struct DragZone : juce::Component
    {
        explicit DragZone(Editor& e) : editor(e) { setMouseCursor(juce::MouseCursor::DraggingHandCursor); }
        void paint(juce::Graphics& g) override
        {
            g.fillAll(juce::Colour(0xff6e3cdc));
            g.setColour(juce::Colours::white);
            g.setFont(17.0f);
            g.drawText("ARRASTRA EL MIDI DESDE AQUI", getLocalBounds(), juce::Justification::centred);
        }
        void mouseDown(const juce::MouseEvent&) override { sent = false; }
        void mouseDrag(const juce::MouseEvent&) override
        {
            if (sent) return;
            sent = true;
            editor.performExternalDragDropOfFiles({ editor.plugin.writeMidi().getFullPathName() }, false, this);
        }
        Editor& editor;
        bool sent = false;
    };

    void setup(juce::ComboBox& box, const juce::StringArray& items, const char* id)
    {
        addAndMakeVisible(box);
        box.addItemList(items, 1);
        box.setSelectedItemIndex(plugin.get(id), juce::dontSendNotification);
        box.onChange = [this, &box, id]
        {
            plugin.state.setProperty(id, box.getSelectedItemIndex(), nullptr);
            if (juce::String(id) == "scale") plugin.newIdeas(); else plugin.rebuild();
            list.repaint();
        };
    }

    void setup(juce::ToggleButton& button, const juce::String& text, const char* id)
    {
        addAndMakeVisible(button);
        button.setButtonText(text);
        button.setToggleState(plugin.get(id) != 0, juce::dontSendNotification);
        button.onClick = [this, &button, id]
        {
            plugin.state.setProperty(id, button.getToggleState(), nullptr);
            plugin.rebuild();
            list.repaint();
        };
    }

    int getNumRows() override { return plugin.ideas().size(); }
    void paintListBoxItem(int row, juce::Graphics& g, int w, int h, bool selected) override
    {
        g.fillAll(juce::Colour(selected ? 0xff4a3a80 : 0xff262234));
        g.setColour(juce::Colours::white);
        g.setFont(16.0f);
        g.drawText(plugin.describe(plugin.ideas()[row]), 10, 0, w - 10, h, juce::Justification::centredLeft);
    }
    void selectedRowsChanged(int row) override
    {
        if (row >= 0) { plugin.state.setProperty("selected", row, nullptr); plugin.rebuild(); }
    }

    BassGen& plugin;
    juce::ComboBox key, scale, rhythm;
    juce::ToggleButton chords, live;
    juce::TextButton generate { "Generar ideas" };
    juce::ListBox list;
    DragZone drag;
};

juce::AudioProcessorEditor* BassGen::createEditor() { return new Editor(*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassGen(); }
