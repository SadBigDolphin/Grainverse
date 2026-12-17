#pragma once
#include <juce_audio_processors/juce_audio_processors.h>

namespace gv
{
enum Param { X, Y, Mix, Freeze, Motion, Cycle, Depth, Backwards, Sync, Scale,
             Size, Density, Position, Spray, Pitch, Jitter, Reverse, Width, Shape,
             Feedback, LowCut, HighCut, XMap, YMap = XMap + 12, Bypass = YMap + 12, Count };
constexpr int controls = XMap - Size;
using Point = juce::Point<float>;
using Curve = std::array<Point, 128>;
constexpr float tau = juce::MathConstants<float>::twoPi;
inline float limit(float n) { return juce::jlimit(0.f, 1.f, n); }

struct Grain
{
    double read = 0, step = 0;
    int age = 0, length = 0;
    float left = 0, right = 0, shape = 0, level = 0, pan = 0;
};

class Processor final : public juce::AudioProcessor
{
public:
    Processor();
    juce::AudioProcessorValueTreeState state;
    std::array<juce::RangedAudioParameter*, Count> params {};
    float value(int i) const { return raw[i]->load(); }
    void assign(int, float);
    static juce::StringArray presets();
    void loadPreset(int);
    void resetAxes();
    std::atomic<int> preset {0};
    std::atomic<float> phaseView {0};
    std::atomic<int> active {0};
    std::array<std::atomic<uint32_t>, 256> particles {};
    void setCurve(const Curve&);
    Point curvePoint(int) const;
    Point trajectory(float phase, int mode) const;
    Point modulate(Point centre, float phase, int mode, float depth) const;
    float effective(int index, Point xy) const;
    void prepareToPlay(double, int) override;
    void reset() override;
    void releaseResources() override {}
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    bool isBusesLayoutSupported(const BusesLayout&) const override;
    const juce::String getName() const override { return JucePlugin_Name; }
    bool hasEditor() const override { return true; }
    juce::AudioProcessorEditor* createEditor() override;
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    juce::AudioProcessorParameter* getBypassParameter() const override { return params[Bypass]; }
    double getTailLengthSeconds() const override { return value(Freeze) > .5f ? 3600.0 : 60.0; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return {}; }
    void changeProgramName(int, const juce::String&) override {}
    void getStateInformation(juce::MemoryBlock&) override;
    void setStateInformation(const void*, int) override;
private:
    std::array<std::atomic<float>*, Count> raw {};
    std::array<std::atomic<uint32_t>, 128> path {};
    juce::AudioBuffer<float> ring;
    std::array<Grain, 256> grains {};
    std::array<float, controls> settings {};
    juce::SmoothedValue<float> blend, feedback, hp, lp;
    float low[2] {}, high[2] {}, rate = 44100;
    int head = 0, recorded = 0, voices = 0, tick = 0;
    double wait = 0, phase = 0;
    uint32_t seed = 12345;
    float random();
    void trigger(bool frozen);
    void updateControls();
};
}
