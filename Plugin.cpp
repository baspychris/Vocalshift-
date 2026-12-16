#include <juce_audio_processors/juce_audio_processors.h>
#include <algorithm>
#include <atomic>
#include <cmath>
#include <vector>

static const double clickTimes[] = { 1.0, 2.1, 3.3, 4.2, 5.5 };

class VocalShift : public juce::AudioProcessor, private juce::Timer
{
public:
    enum State { idle, starting, running, finished };
    std::atomic<int> state { idle };
    juce::String status { "Press Measure delay" };
    juce::AudioParameterFloat* ms;

    VocalShift()
        : AudioProcessor (BusesProperties()
              .withInput  ("In",  juce::AudioChannelSet::stereo())
              .withOutput ("Out", juce::AudioChannelSet::stereo()))
    {
        addParameter (ms = new juce::AudioParameterFloat (
            juce::ParameterID { "ms", 1 }, "Shift earlier (ms)", 0.0f, 700.0f, 0.0f));
        startTimerHz (10);
    }
    ~VocalShift() override { stopTimer(); }

    void measure()
    {
        if (state == idle) { status = "Listening... (stuck? press play in FL)"; state = starting; }
    }

    void prepareToPlay (double sr, int) override
    {
        state = idle;
        rate = sr;
        recording.assign ((size_t) (sr * 7.0), 0.0f);
        chirp.resize ((size_t) (sr * 0.01));
        for (size_t i = 0; i < chirp.size(); ++i)
        {
            double t = i / sr;
            chirp[i] = (float) (std::sin (juce::MathConstants<double>::twoPi * (1500.0 * t + 250000.0 * t * t))
                              * std::sin (juce::MathConstants<double>::pi * i / (chirp.size() - 1)));
        }
        update();
    }
    void releaseResources() override {}

    // While measuring, the mic is recorded and replaced by clicks. Otherwise audio passes untouched.
    void processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&) override
    {
        int expected = starting;
        if (state.compare_exchange_strong (expected, running)) pos = 0;
        if (state != running) return;

        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            float in = 0.0f, out = 0.0f;
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                in += buffer.getSample (c, i) / (float) buffer.getNumChannels();

            if (pos < recording.size())
            {
                recording[pos] = in;
                for (double t : clickTimes)
                {
                    auto start = (size_t) (t * rate);
                    if (pos >= start && pos - start < chirp.size()) out = 0.6f * chirp[pos - start];
                }
                ++pos;
            }
            for (int c = 0; c < buffer.getNumChannels(); ++c)
                buffer.setSample (c, i, out);
        }
        if (pos >= recording.size()) state = finished;
    }

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Vocal Shift"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram (int) override {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& data) override
    {
        juce::MemoryOutputStream (data, false).writeFloat (ms->get());
    }
    void setStateInformation (const void* data, int size) override
    {
        juce::MemoryInputStream in (data, (size_t) size, false);
        *ms = in.readFloat();
        update();
    }

private:
    double rate = 44100.0;
    size_t pos = 0;
    std::vector<float> recording, chirp;

    void timerCallback() override
    {
        if (state == finished) { analyse(); state = idle; }
        update();
    }
    void update()
    {
        if (getSampleRate() > 0)
            setLatencySamples (juce::roundToInt (ms->get() * 0.001 * getSampleRate()));
    }
    void analyse()
    {
        double chirpEnergy = 0.0;
        for (float v : chirp) chirpEnergy += v * v;
        std::vector<int> hits;

        for (double t : clickTimes)
        {
            auto at = (size_t) (t * rate);
            double best = 0.0; int bestLag = 0;
            for (int lag = 0; lag < (int) (0.7 * rate); ++lag)
            {
                double dot = 0.0, energy = 1.0e-9;
                for (size_t i = 0; i < chirp.size(); ++i)
                {
                    double v = recording[at + (size_t) lag + i];
                    dot += v * chirp[i];
                    energy += v * v;
                }
                double score = std::abs (dot) / std::sqrt (energy * chirpEnergy);
                if (energy > 1.0e-4 && score > best) { best = score; bestLag = lag; }
            }
            if (best > 0.35) hits.push_back (bestLag);
        }

        std::sort (hits.begin(), hits.end());
        int good = 0, mid = hits.empty() ? 0 : hits[hits.size() / 2];
        for (int h : hits)
            if (std::abs (h - mid) <= (int) (0.002 * rate)) ++good;

        if (good < 3) { status = "Couldn't hear the clicks. Turn up and try again."; return; }
        float result = (float) (1000.0 * mid / rate);
        *ms = result;
        status = "Delay: " + juce::String (result, 1) + " ms";
    }
};

class Editor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit Editor (VocalShift& p)
        : AudioProcessorEditor (p), proc (p), attachment (*p.ms, slider)
    {
        button.onClick = [this] { proc.measure(); };
        slider.setTextValueSuffix (" ms");
        label.setJustificationType (juce::Justification::centred);
        addAndMakeVisible (button);
        addAndMakeVisible (label);
        addAndMakeVisible (slider);
        setSize (420, 160);
        startTimerHz (10);
    }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colour (0xff1f2732)); }
    void resized() override
    {
        auto area = getLocalBounds().reduced (16);
        button.setBounds (area.removeFromTop (40));
        label.setBounds (area.removeFromTop (44));
        slider.setBounds (area);
    }
private:
    void timerCallback() override { label.setText (proc.status, juce::dontSendNotification); }
    VocalShift& proc;
    juce::TextButton button { "Measure delay" };
    juce::Label label;
    juce::Slider slider;
    juce::SliderParameterAttachment attachment;
};

juce::AudioProcessorEditor* VocalShift::createEditor() { return new Editor (*this); }
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalShift(); }
