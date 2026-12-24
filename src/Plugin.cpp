#include <juce_audio_utils/juce_audio_utils.h>
using namespace juce;

static const Colour bg{0xff14213a}, card{0xff1f3052}, ink{0xfff0f4ff}, dim{0xff8da0c4}, accent{0xffb79cff};

static String noteName(int pc, bool flats) {
    static const char* s[] = {"C","C#","D","D#","E","F","F#","G","G#","A","A#","B"};
    static const char* f[] = {"C","Db","D","Eb","E","F","Gb","G","Ab","A","Bb","B"};
    return flats ? f[pc] : s[pc];
}
static StringArray keyNames() {
    StringArray a{"Auto"};
    for (auto n : {"C","Db","D","Eb","E","F","F#","G","Ab","A","Bb","B"}) a.add(String(n) + " mayor");
    for (auto n : {"C","C#","D","Eb","E","F","F#","G","G#","A","Bb","B"}) a.add(String(n) + " menor");
    return a;
}
static int M(std::initializer_list<int> v) { int m = 0; for (int i : v) m |= 1 << i; return m; }

static String chordName(const std::vector<int>& h, bool flats) {
    if (h.empty()) return "Toca un acorde";
    static const std::pair<const char*, int> types[] = {
        {"",M({0,4,7})},{"m",M({0,3,7})},{"dim",M({0,3,6})},{"aug",M({0,4,8})},{"sus2",M({0,2,7})},{"sus4",M({0,5,7})},
        {"7",M({0,4,7,10})},{"maj7",M({0,4,7,11})},{"m7",M({0,3,7,10})},{"m7b5",M({0,3,6,10})},{"dim7",M({0,3,6,9})},
        {"m(maj7)",M({0,3,7,11})},{"6",M({0,4,7,9})},{"m6",M({0,3,7,9})},{"add9",M({0,2,4,7})},{"m(add9)",M({0,2,3,7})},
        {"9",M({0,2,4,7,10})},{"maj9",M({0,2,4,7,11})},{"m9",M({0,2,3,7,10})},{"7sus4",M({0,5,7,10})},{"5",M({0,7})},
        {"7",M({0,4,10})},{"maj7",M({0,4,11})},{"m7",M({0,3,10})}};
    int set = 0; for (int n : h) set |= 1 << (n % 12);
    const int bass = h[0] % 12;
    if (set == (1 << bass)) return noteName(bass, flats);
    for (int i = 0; i < 12; ++i) {
        const int r = (bass + i) % 12;
        if (!((set >> r) & 1)) continue;
        const int rel = ((set >> r) | (set << (12 - r))) & 0xfff;
        for (auto& t : types)
            if (rel == t.second)
                return noteName(r, flats) + t.first + (r != bass ? "/" + noteName(bass, flats) : String());
    }
    return "?";
}

// Krumhansl-Schmuckler: 0-11 mayor, 12-23 menor
static int detectKey(const float* h) {
    static const float P[2][12] = {{6.35f,2.23f,3.48f,2.33f,4.38f,4.09f,2.52f,5.19f,2.39f,3.66f,2.29f,2.88f},
                                   {6.33f,2.68f,3.52f,5.38f,2.60f,3.53f,2.54f,4.75f,3.98f,2.69f,3.34f,3.17f}};
    float mh = 0; for (int i = 0; i < 12; ++i) mh += h[i] / 12.0f;
    int best = 0; float bestScore = -1.0e9f;
    for (int k = 0; k < 24; ++k) {
        const float* p = P[k / 12];
        float mp = 0, num = 0, den = 0;
        for (int i = 0; i < 12; ++i) mp += p[i] / 12.0f;
        for (int i = 0; i < 12; ++i) { float d = p[(i - k % 12 + 12) % 12] - mp; num += (h[i] - mh) * d; den += d * d; }
        const float score = num / std::sqrt(den);
        if (score > bestScore) { bestScore = score; best = k; }
    }
    return best;
}

struct EPSound : SynthesiserSound {
    bool appliesToNote(int) override { return true; }
    bool appliesToChannel(int) override { return true; }
};
struct EPVoice : SynthesiserVoice {
    ADSR env; double ph = 0, mph = 0, inc = 0; float idx = 0, amp = 0, idxDecay = 1, ampDecay = 1;
    bool canPlaySound(SynthesiserSound*) override { return true; }
    void startNote(int n, float vel, SynthesiserSound*, int) override {
        const double sr = getSampleRate();
        inc = MidiMessage::getMidiNoteInHertz(n) / sr; ph = mph = 0;
        amp = vel * 0.22f; idx = 0.4f + vel * 1.6f;
        idxDecay = (float) std::exp(-1.0 / (0.35 * sr)); ampDecay = (float) std::exp(-1.0 / (2.5 * sr));
        env.setSampleRate(sr); env.setParameters({0.004f, 0.1f, 1.0f, 0.25f}); env.reset(); env.noteOn();
    }
    void stopNote(float, bool tail) override { if (tail) env.noteOff(); else { env.reset(); clearCurrentNote(); } }
    void pitchWheelMoved(int) override {}
    void controllerMoved(int, int) override {}
    void renderNextBlock(AudioBuffer<float>& out, int start, int num) override {
        if (!isVoiceActive()) return;
        const double tau = MathConstants<double>::twoPi;
        for (int i = start; i < start + num; ++i) {
            const float s = amp * env.getNextSample() * (float) std::sin(tau * ph + idx * std::sin(tau * mph));
            for (int c = 0; c < out.getNumChannels(); ++c) out.addSample(c, i, s);
            ph += inc; mph += inc; ph -= std::floor(ph); mph -= std::floor(mph);
            amp *= ampDecay; idx = 0.2f + (idx - 0.2f) * idxDecay;
            if (!env.isActive()) { clearCurrentNote(); break; }
        }
    }
};

struct Constela : AudioProcessor {
    MidiKeyboardState keys;
    Synthesiser synth;
    AudioProcessorValueTreeState state;
    Constela() : AudioProcessor(BusesProperties().withOutput("Out", AudioChannelSet::stereo(), true)),
        state(*this, nullptr, "S", {
            std::make_unique<AudioParameterChoice>(ParameterID{"key", 1}, "Tonalidad", keyNames(), 0),
            std::make_unique<AudioParameterBool>(ParameterID{"hl", 1}, "Resaltar escala", true),
            std::make_unique<AudioParameterBool>(ParameterID{"ep", 1}, "Sonido EP", true),
            std::make_unique<AudioParameterFloat>(ParameterID{"vol", 1}, "Volumen", NormalisableRange<float>(-48.0f, 6.0f, 0.1f), -6.0f)}) {
        for (int i = 0; i < 16; ++i) synth.addVoice(new EPVoice());
        synth.addSound(new EPSound());
    }
    void prepareToPlay(double sr, int) override { synth.setCurrentPlaybackSampleRate(sr); keys.reset(); }
    void releaseResources() override {}
    bool isBusesLayoutSupported(const BusesLayout& l) const override {
        return l.getMainOutputChannelSet() == AudioChannelSet::stereo() || l.getMainOutputChannelSet() == AudioChannelSet::mono();
    }
    void processBlock(AudioBuffer<float>& audio, MidiBuffer& midi) override {
        ScopedNoDenormals noDenormals;
        audio.clear();
        keys.processNextMidiBuffer(midi, 0, audio.getNumSamples(), true);
        if (state.getRawParameterValue("ep")->load() < 0.5f) { synth.allNotesOff(0, false); return; }
        synth.renderNextBlock(audio, midi, 0, audio.getNumSamples());
        audio.applyGain(Decibels::decibelsToGain(state.getRawParameterValue("vol")->load()));
    }
    AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.3; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String&) override {}
    void getStateInformation(MemoryBlock& d) override { if (auto x = state.copyState().createXml()) copyXmlToBinary(*x, d); }
    void setStateInformation(const void* d, int n) override { if (auto x = getXmlFromBinary(d, n)) state.replaceState(ValueTree::fromXml(*x)); }
};

struct Keys : MidiKeyboardComponent {
    int scale = 0;
    Keys(MidiKeyboardState& s) : MidiKeyboardComponent(s, horizontalKeyboard) {
        setAvailableRange(24, 96); setScrollButtonsVisible(false); clearKeyMappings(); setWantsKeyboardFocus(false);
    }
    void drawWhiteNote(int n, Graphics& g, Rectangle<float> r, bool down, bool, Colour, Colour) override {
        g.setColour(down ? accent : ((scale >> (n % 12)) & 1) ? Colour(0xffe2d8ff) : Colours::white);
        g.fillRect(r.reduced(0.5f, 0.0f));
        if (n % 12 == 0) { g.setColour(card); g.setFont(10.0f); g.drawText("C" + String(n / 12 - 2), r, Justification::centredBottom); }
    }
    void drawBlackNote(int n, Graphics& g, Rectangle<float> r, bool down, bool, Colour) override {
        g.setColour(down ? accent : ((scale >> (n % 12)) & 1) ? Colour(0xff66549b) : Colour(0xff0d1528));
        g.fillRect(r);
    }
};

struct Editor : AudioProcessorEditor, private Timer {
    Constela& p; Keys kb;
    ComboBox key; ToggleButton hl{"Escala"}, ep{"EP"}; Slider vol{Slider::LinearHorizontal, Slider::TextBoxRight};
    std::unique_ptr<AudioProcessorValueTreeState::ComboBoxAttachment> keyA;
    std::unique_ptr<AudioProcessorValueTreeState::ButtonAttachment> hlA, epA;
    std::unique_ptr<AudioProcessorValueTreeState::SliderAttachment> volA;
    float hist[12] = {}; int autoKey = -1; std::vector<int> held;

    Editor(Constela& c) : AudioProcessorEditor(c), p(c), kb(c.keys) {
        for (auto* comp : std::initializer_list<Component*>{&kb, &key, &hl, &ep, &vol}) addAndMakeVisible(comp);
        key.addItemList(keyNames(), 1);
        keyA = std::make_unique<AudioProcessorValueTreeState::ComboBoxAttachment>(p.state, "key", key);
        hlA = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state, "hl", hl);
        epA = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment>(p.state, "ep", ep);
        volA = std::make_unique<AudioProcessorValueTreeState::SliderAttachment>(p.state, "vol", vol);
        vol.setTextValueSuffix(" dB");
        setSize(860, 446); startTimerHz(30);
    }
    int currentKey() const { const int s = key.getSelectedItemIndex(); return s > 0 ? s - 1 : autoKey; }
    int scaleMask() const {
        const int k = currentKey(); if (k < 0) return 0;
        const int m = k < 12 ? 0xab5 : 0x5ad, r = k % 12;
        return ((m << r) | (m >> (12 - r))) & 0xfff;
    }
    bool useFlats() const {
        const int k = currentKey(); if (k < 0) return false;
        const int flatMask = k < 12 ? M({5,10,3,8,1}) : M({2,7,0,5,10,3});
        return (flatMask >> (k % 12)) & 1;
    }
    void timerCallback() override {
        held.clear();
        for (int n = 0; n < 128; ++n) if (p.keys.isNoteOnForChannels(0xffff, n)) held.push_back(n);
        if (!held.empty()) {
            for (auto& h : hist) h *= 0.995f;
            for (int n : held) hist[n % 12] += 1.0f;
            autoKey = detectKey(hist);
        }
        kb.scale = hl.getToggleState() ? scaleMask() : 0;
        repaint(); kb.repaint();
    }
    void resized() override {
        key.setBounds(250, 14, 140, 28); hl.setBounds(410, 14, 90, 28); ep.setBounds(510, 14, 60, 28); vol.setBounds(590, 14, 250, 28);
        kb.setBounds(20, 312, 820, 118); kb.setKeyWidth(820.0f / 43.0f);
    }
    void paint(Graphics& g) override {
        const bool flats = useFlats(); const int k = currentKey();
        g.fillAll(bg);
        g.setColour(ink); g.setFont(Font(FontOptions(26.0f, Font::bold))); g.drawText("constela", 20, 12, 200, 30, Justification::centredLeft);
        g.setColour(dim); g.setFont(12.0f); g.drawText("creado por DJ Rubio", 20, 40, 200, 14, Justification::centredLeft);
        g.setColour(card); g.fillRoundedRectangle(20, 56, 420, 196, 14); g.fillRoundedRectangle(452, 56, 388, 196, 14);

        g.setColour(ink); g.setFont(Font(FontOptions(held.empty() ? 30.0f : 60.0f, Font::bold)));
        g.drawFittedText(chordName(held, flats), 32, 80, 396, 80, Justification::centred, 1);
        String notes; for (int n : held) notes << noteName(n % 12, flats) << "  ";
        g.setColour(accent); g.setFont(18.0f); g.drawFittedText(notes, 32, 168, 396, 24, Justification::centred, 1);
        g.setColour(dim); g.setFont(15.0f);
        g.drawText(k < 0 ? String("Tonalidad por detectar") : keyNames()[k + 1] + (key.getSelectedItemIndex() == 0 ? " (auto)" : ""),
                   32, 214, 396, 22, Justification::centred);

        const float mid = 154.0f;
        for (int pos : {18,20,22,24,26,30,32,34,36,38}) g.drawHorizontalLine(roundToInt(mid - (pos - 28) * 4), 494.0f, 822.0f);
        g.drawText("Sol", 460, 130, 32, 16, Justification::centred);
        g.drawText("Fa", 460, 162, 32, 16, Justification::centred);
        static const int sharpL[] = {0,0,1,1,2,3,3,4,4,5,5,6}, flatL[] = {0,1,1,2,2,3,4,4,5,5,6,6};
        int prev = -99; bool shifted = false;
        for (int n : held) {
            if (n < 24 || n > 96) continue;
            const int pos = (n / 12 - 1) * 7 + (flats ? flatL : sharpL)[n % 12];
            shifted = (pos - prev <= 1) && !shifted; prev = pos;
            const float x = shifted ? 663.0f : 650.0f, y = mid - (pos - 28) * 4;
            g.setColour(dim);
            auto ledger = [&](int l) { g.drawHorizontalLine(roundToInt(mid - (l - 28) * 4), x - 10, x + 10); };
            if (pos == 28) ledger(28);
            for (int l = 40; l <= pos; l += 2) ledger(l);
            for (int l = 16; l >= pos; l -= 2) ledger(l);
            g.setColour(accent); g.fillEllipse(x - 6, y - 4, 12, 8);
            if (M({1,3,6,8,10}) & (1 << (n % 12))) g.drawText(flats ? "b" : "#", (int) x - 34, (int) y - 8, 14, 16, Justification::centred);
        }

        int active = 0; for (int n : held) active |= 1 << (n % 12);
        const int scale = hl.getToggleState() ? scaleMask() : 0;
        for (int i = 0; i < 12; ++i) {
            const Rectangle<float> r(20.0f + i * (820.0f / 12.0f), 264.0f, 820.0f / 12.0f - 4.0f, 36.0f);
            const bool on = (active >> i) & 1;
            g.setColour(on ? accent : ((scale >> i) & 1) ? Colour(0xff45386f) : card); g.fillRoundedRectangle(r, 18.0f);
            g.setColour(on ? bg : ink); g.setFont(14.0f); g.drawText(noteName(i, flats), r, Justification::centred);
        }
    }
};

AudioProcessorEditor* Constela::createEditor() { return new Editor(*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new Constela(); }
