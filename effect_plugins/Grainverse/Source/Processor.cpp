
#include "Processor.h"
#include "GrainverseData.h"

namespace gv
{
using namespace juce;
static AudioProcessorValueTreeState::ParameterLayout makeLayout()
{
    auto data = JSON::parse(String::fromUTF8(GrainverseData::parameters_json, GrainverseData::parameters_jsonSize));
    AudioProcessorValueTreeState::ParameterLayout layout;
    for (auto& item : *data["parameters"].getArray())
    {
        ParameterID id(item["id"].toString(), 1);
        auto name = item["name"].toString();
        auto def = item["default"];
        if (item["type"].toString() == "bool")
            layout.add(std::make_unique<AudioParameterBool>(id, name, (bool) def));
        else if (item["type"].toString() == "choice")
        {
            StringArray choices;
            for (auto& c : *item["choices"].getArray()) choices.add(c.toString());
            layout.add(std::make_unique<AudioParameterChoice>(id, name, choices, (int) def));
        }
        else
        {
            NormalisableRange<float> range(item["min"], item["max"], item["step"], item["skew"]);
            auto attrs = AudioParameterFloatAttributes().withLabel(item["unit"].toString());
            layout.add(std::make_unique<AudioParameterFloat>(id, name, range, (float) def, attrs));
        }
    }
    return layout;
}

Processor::Processor()
    : AudioProcessor(BusesProperties().withInput("Input", AudioChannelSet::stereo(), true)
                                     .withOutput("Output", AudioChannelSet::stereo(), true)),
      state(*this, nullptr, "Grainverse", makeLayout())
{
    jassert(getParameters().size() == Count);
    for (int i = 0; i < Count; ++i)
    {
        params[i] = static_cast<RangedAudioParameter*>(getParameters()[i]);
        raw[i] = state.getRawParameterValue(params[i]->paramID);
    }
    Curve curve;
    for (int i = 0; i < (int) curve.size(); ++i)
        curve[i] = trajectory(i / 128.f, 3);
    setCurve(curve);
}

void Processor::assign(int i, float v)
{
    auto* p = params[i];
    p->beginChangeGesture();
    p->setValueNotifyingHost(p->convertTo0to1(v));
    p->endChangeGesture();
}

StringArray Processor::presets()
{
    return { "Tidal Bloom", "Abyssal Choir", "Glass Current", "Neon Undertow",
             "Event Horizon", "Slow Pulsar", "Polar Fragments", "Lunar Echo" };
}

void Processor::resetAxes()
{
    assign(X,preset.load()==6 ? .79f : .5f);
    assign(Y,preset.load()==6 ? .67f : .5f);
}

void Processor::loadPreset(int i)
{
    if (!isPositiveAndBelow(i, presets().size())) return;
    std::array<float, Count> v;
    for (int j = 0; j < Count; ++j) v[j] = params[j]->convertFrom0to1(params[j]->getDefaultValue());
    switch (i)
    {
        case 1: v[Size]=380; v[Spray]=35; v[Jitter]=13; v[Scale]=5; v[Motion]=2; v[Cycle]=3;
                v[Feedback]=42; v[Mix]=68; v[Depth]=30; break;
        case 2: v[Pitch]=12; v[Size]=92; v[Sync]=5; v[Reverse]=45; v[Feedback]=36; v[Mix]=38; break;
        case 3: v[Sync]=4; v[Size]=110; v[Position]=240; v[Spray]=1; v[Motion]=3;
                v[Depth]=22; v[Cycle]=1; v[Feedback]=52; break;
        case 4: v[Pitch]=-12; v[Size]=450; v[HighCut]=2800; v[Reverse]=85; v[Spray]=36;
                v[Motion]=4; v[Cycle]=3; v[Depth]=35; v[Mix]=72; break;
        case 5: v[Sync]=3; v[Position]=375; v[Size]=228; v[Shape]=24; v[Spray]=0;
                v[Reverse]=0; v[Jitter]=0; v[Feedback]=50; break;
        case 6: v[X]=.79f; v[Y]=.67f; v[Jitter]=10; v[Scale]=4; v[Motion]=1;
                v[Depth]=27; v[Cycle]=1; v[Reverse]=60; break;
        case 7: v[Position]=500; v[Spray]=0; v[Size]=250; v[Density]=8; v[Jitter]=0;
                v[Reverse]=0; v[Width]=0; v[Feedback]=46; v[Mix]=35; break;
    }
    for (int j = 0; j < Bypass; ++j) assign(j, v[j]);
    preset.store(i);
}

void Processor::setCurve(const Curve& points)
{
    for (int i = 0; i < (int) path.size(); ++i)
        path[i].store((uint32_t) roundToInt(limit(points[i].x) * 65535)
                    | ((uint32_t) roundToInt(limit(points[i].y) * 65535) << 16));
}

Point Processor::curvePoint(int i) const
{
    auto packed = path[i & 127].load();
    return { (packed & 65535) / 65535.f, (packed >> 16) / 65535.f };
}

Point Processor::trajectory(float t, int mode) const
{
    const float a = t * tau;
    switch (mode)
    {
        case 1: return { .5f + .5f * std::cos(a), .5f + .5f * std::sin(a) };
        case 2: return { .5f + .5f * std::cos(a), .5f + .2f * std::sin(a) };
        case 3: return { .5f + .48f * std::sin(a), .5f + .36f * std::sin(2*a) };
        case 4: return { .5f + .31f * std::sin(2*a) + .18f * std::cos(5*a),
                         .5f + .33f * std::cos(3*a) + .13f * std::sin(7*a) };
        case 5:
        {
            auto n = t * 128;
            int i = (int) n;
            return curvePoint(i) * (1 - (n-i)) + curvePoint(i+1) * (n-i);
        }
        default: return { .5f, .5f };
    }
}

Point Processor::modulate(Point centre, float t, int mode, float depth) const
{
    auto pos = centre + (trajectory(t, mode) - Point(.5f, .5f)) * (depth * .01f);
    return { limit(pos.x), limit(pos.y) };
}

float Processor::effective(int i, Point xy) const
{
    auto& range = params[Size+i]->getNormalisableRange();
    auto u = range.convertTo0to1(value(Size+i)) + .01f * ((2*xy.x-1) * value(XMap+i) + (2*xy.y-1) * value(YMap+i));
    return range.convertFrom0to1(limit(u));
}

bool Processor::isBusesLayoutSupported(const BusesLayout& layout) const
{
    auto in = layout.getMainInputChannelSet(), out = layout.getMainOutputChannelSet();
    return (in == AudioChannelSet::mono() || in == AudioChannelSet::stereo())
           && (out == in || out == AudioChannelSet::stereo());
}

void Processor::prepareToPlay(double sr, int)
{
    rate = (float) sr;
    ring.setSize(2, roundToInt(8 * sr));
    reset();
}

void Processor::reset()
{
    ring.clear();
    head = recorded = voices = tick = 0;
    wait = phase = 0;
    seed = 12345;
    active.store(0);
    phaseView.store(0);
    for (auto& v : low) v = 0;
    for (auto& v : high) v = 0;
    updateControls();
    blend.setTargetValue(value(Bypass) ? 0.f : value(Mix) * .01f);
    for (auto* s : { &blend, &hp, &lp, &feedback }) s->reset(rate, .015);
}

float Processor::random()
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return (seed >> 8) / 16777216.f;
}

static float snap(float n, int scale)
{
    if (scale == 0) return n;
    constexpr int masks[] = {0, 0xfff, 0xab5, 0x5ad, 0x295, 1};
    const int m = roundToInt(n);
    for (int d = 0; d <= 6; ++d)
        for (int sign : {n >= m ? 1 : -1, n >= m ? -1 : 1})
        {
            int note = m + d*sign;
            if (masks[scale] & (1 << ((note + 60) % 12))) return (float) note;
        }
    return n;
}

void Processor::updateControls()
{
    auto pos = modulate({value(X),value(Y)}, (float) phase, (int) value(Motion), value(Depth));
    for (int i = 0; i < controls; ++i) settings[i] = effective(i, pos);
    auto coefficient = [this](float hz) { return 1 - std::exp(-tau * jmin(.45f, hz/rate)); };
    hp.setTargetValue(coefficient(settings[LowCut-Size]));
    lp.setTargetValue(coefficient(settings[HighCut-Size]));
    feedback.setTargetValue(settings[Feedback-Size] * .01f);
}

void Processor::trigger(bool frozen)
{
    if (voices == (int) grains.size()) return;
    auto s = [this](Param i) { return settings[i-Size]; };
    auto& g = grains[voices++];
    g.age = 0;
    g.length = jmax(4, roundToInt(.001f * s(Size) * rate));
    auto st = snap(s(Pitch) + s(Jitter)*(2*random()-1), (int) value(Scale));
    g.step = std::exp2(jlimit(-24.f, 24.f, st)/12.f);
    if (random()*100 < s(Reverse)) g.step = -g.step;
    // Leave headroom for forward transposition so a grain never overtakes the writer.
    const double ahead = jmax(0., g.step - (frozen ? 0. : 1.)) * g.length;
    auto delay = (s(Position)*.001 + s(Spray)*.015*random()) * rate;
    g.read = head - 3 - ahead - delay;
    if (g.read < 0) g.read += ring.getNumSamples();
    g.pan = (2*random()-1) * s(Width)*.01f;
    g.left = std::sqrt(1-g.pan);
    g.right = std::sqrt(1+g.pan);
    g.shape = s(Shape)*.01f;
    g.level = 0;
}

void Processor::processBlock(AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals denormals;
    const int channels = getTotalNumInputChannels(), outputs = getTotalNumOutputChannels();
    auto audio = buffer.getArrayOfWritePointers();
    auto memory = ring.getArrayOfWritePointers();
    const int length = ring.getNumSamples();
    double bpm = 120, beats = 4;
    Optional<double> ppq;
    if (auto* host = getPlayHead())
        if (auto info = host->getPosition())
        {
            bpm = jlimit(20., 999., info->getBpm().orFallback(120.));
            if (auto ts = info->getTimeSignature())
                beats = jmax(.25, 4. * ts->numerator / jmax(1, ts->denominator));
            if (info->getIsPlaying()) ppq = info->getPpqPosition();
        }
    constexpr double bars[] = {1,2,4,8,.25,.5}, notes[] = {0,2,1,.5,.25,.125,1./3,1./6};
    const int sync = (int) value(Sync);
    const double period = beats * bars[(int) value(Cycle)];
    const double direction = value(Backwards) ? -1. : 1.;
    if (ppq && std::isfinite(*ppq))
    {
        phase = direction * *ppq / period;
        phase -= std::floor(phase);
        if (sync)
        {
            const auto fraction = *ppq / notes[sync];
            wait = (std::ceil(fraction - 1.e-8) - fraction) * notes[sync] * 60. * rate / bpm;
        }
    }
    const double inc = direction*bpm/(60.*rate*period);
    blend.setTargetValue(value(Bypass) ? 0.f : value(Mix)*.01f);
    const bool hold = value(Freeze) != 0;
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        // Allow recalled frozen presets to capture material on an empty buffer.
        const bool frozen = hold && recorded >= (int) rate;
        if (tick == 0) updateControls();
        tick = (tick+1) & 31;
        if (wait <= .0001)
        {
            trigger(frozen);
            wait += sync ? notes[sync]*60.*rate/bpm : rate/settings[Density-Size];
        }
        wait -= 1;
        phase += inc;
        if (phase >= 1) phase -= 1;
        if (phase < 0) phase += 1;
        float wet[2] {}, weight = 0;
        for (int k = 0; k < voices;)
        {
            auto& g = grains[k];
            const auto a = (int) g.read, b = a+1 == length ? 0 : a+1;
            float f = (float) (g.read - a);
            float u = (float) g.age / (g.length-1);
            float env = .5f - .5f*std::cos(tau*u);
            env = g.shape < .5f ? env + (1-2*g.shape)*env*(1-env)
                                : env + (2*g.shape-1)*(env*env-env);
            auto sample = [&](int c) { return memory[c][a] + f*(memory[c][b]-memory[c][a]); };
            float l = sample(0)*env*g.left, r = sample(1)*env*g.right;
            wet[0] += l;
            wet[1] += r;
            weight += env;
            g.level = jmax(.998f*g.level, std::abs(l)+std::abs(r));
            g.read += g.step;
            if (g.read >= length) g.read -= length;
            if (g.read < 0) g.read += length;
            if (++g.age >= g.length) g = grains[--voices];
            else ++k;
        }
        float gain = 1.f / jmax(1.f, .5f*weight + .5f*std::sqrt(weight));
        float h = hp.getNextValue(), p = lp.getNextValue(), fb = feedback.getNextValue(), mix = blend.getNextValue();
        float dry[] {audio[0][i], audio[channels-1][i]};
        for (int c = 0; c < 2; ++c)
        {
            if (!std::isfinite(dry[c])) dry[c] = 0;
            low[c] += h*(wet[c]*gain - low[c]);
            high[c] += p*(wet[c]*gain - low[c] - high[c]);
            wet[c] = std::tanh(high[c]);
            if (!frozen)
                memory[c][head] = jlimit(-8.f, 8.f, dry[c] + fb*wet[c]);
        }
        if (!frozen)
        {
            if (++head == length) head = 0;
            if (recorded < length) ++recorded;
        }
        if (outputs == 1) wet[0] = .5f*(wet[0]+wet[1]);
        for (int c = 0; c < outputs; ++c)
            audio[c][i] = dry[c]*(1-mix) + wet[c]*mix;
    }
    phaseView.store((float) phase);
    for (int i = 0; i < voices; ++i)
    {
        auto& g = grains[i];
        auto byte = [](float v) { return (uint32_t) roundToInt(255*limit(v)); };
        particles[i].store(byte((float) g.age/g.length) | (byte(.5f+.5f*g.pan)<<8)
            | (byte(g.level*4)<<16) | ((uint32_t) (limit(g.length/(.5f*rate))*15)<<24)
            | ((uint32_t) (g.step<0)<<28) | ((uint32_t) (g.step*g.step>1.02 ? 2 : g.step*g.step<.98 ? 1 : 0)<<29));
    }
    active.store(voices);
}

void Processor::getStateInformation(MemoryBlock& dest)
{
    auto xml = state.copyState().createXml();
    xml->setAttribute("preset", preset.load());
    StringArray points;
    for (auto& p : path) points.add(String::toHexString((int) p.load()));
    xml->setAttribute("curve", points.joinIntoString(","));
    copyXmlToBinary(*xml, dest);
}

void Processor::setStateInformation(const void* data, int size)
{
    if (auto xml = getXmlFromBinary(data, size); xml && xml->hasTagName("Grainverse"))
    {
        auto points = StringArray::fromTokens(xml->getStringAttribute("curve"), ",", "");
        if (points.size() == (int) path.size())
            for (int i = 0; i < points.size(); ++i) path[i].store((uint32_t) points[i].getHexValue32());
        preset.store(jlimit(0, presets().size()-1, xml->getIntAttribute("preset")));
        xml->removeAttribute("preset");
        xml->removeAttribute("curve");
        state.replaceState(ValueTree::fromXml(*xml));
    }
}
}
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new gv::Processor(); }
