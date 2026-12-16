#include <juce_audio_processors/juce_audio_processors.h>

// Reports latency to FL without delaying the audio, so FL's delay
// compensation makes this track play earlier by that amount.
class VocalShift : public juce::AudioProcessor, private juce::Timer
{
public:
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

    void prepareToPlay (double, int) override { update(); }
    void releaseResources() override {}
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override {}

    juce::AudioProcessorEditor* createEditor() override { return new juce::GenericAudioProcessorEditor (*this); }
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
    void timerCallback() override { update(); }
    void update()
    {
        if (getSampleRate() > 0)
            setLatencySamples (juce::roundToInt (ms->get() * 0.001 * getSampleRate()));
    }
    juce::AudioParameterFloat* ms;
};

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new VocalShift(); }
