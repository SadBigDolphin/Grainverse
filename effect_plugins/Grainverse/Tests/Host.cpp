#include <juce_audio_processors/juce_audio_processors.h>
#include <iostream>
using namespace juce;

// The Python smoke test drives the actual VST3 parameters through this local pipe.
static int bridge(AudioPluginInstance& plugin)
{
    auto& parameters = plugin.getParameters();
    std::cout << plugin.getName() << std::endl << parameters.size() << std::endl;
    for (auto* p : parameters) std::cout << p->getName(128) << std::endl;
    char op;
    int index;
    while (std::cin >> op >> index)
    {
        if (!isPositiveAndBelow(index, parameters.size())) return 2;
        auto* p = parameters[index];
        if (op == 'w')
        {
            float value;
            if (!(std::cin >> value) || !std::isfinite(value) || value < 0 || value > 1) return 3;
            p->setValueNotifyingHost(value);
        }
        else if (op != 'r') return 4;
        std::cout << p->getValue() << std::endl;
    }
    return 0;
}

int main(int argc, char** argv) try
{
    ScopedJuceInitialiser_GUI init;
    if (argc != 3) return 2;
    auto file = [](const char* s) { return File::getCurrentWorkingDirectory().getChildFile(s); };
    VST3PluginFormat format;
    OwnedArray<PluginDescription> list;
    format.findAllTypesForFile(list, file(argv[1]).getFullPathName());
    if (list.size() != 1 || list[0]->isInstrument || list[0]->name != "Grainverse")
        throw std::runtime_error("VST3 scan failed");
    String error;
    auto instance = format.createInstanceFromDescription(*list[0], 48000, 257, error);
    if (!instance) throw std::runtime_error(error.toStdString());
    if (String(argv[2]) == "--bridge") return bridge(*instance);
    auto manifest = JSON::parse(file(argv[2]));
    auto* entries = manifest["parameters"].getArray();
    auto& params = instance->getParameters();
    if (!entries || entries->size() != params.size())
    {
        for (auto* p : params) std::cerr << p->getName(128) << ", ";
        throw std::runtime_error("Parameter count " + std::to_string(params.size()));
    }
    for (int i = 0; i < params.size(); ++i)
    {
        auto* p = params[i];
        if (!p->isAutomatable() || p->getName(128) != entries->getReference(i)["name"].toString())
            throw std::runtime_error("Host parameter " + std::to_string(i) + ": " + p->getName(128).toStdString());
        const float target = p->getDefaultValue() > 0.5f ? 0.f : 1.f;
        p->setValueNotifyingHost(target);
        MemoryBlock block;
        instance->getStateInformation(block);
        p->setValueNotifyingHost(1 - target);
        instance->setStateInformation(block.getData(), (int) block.getSize());
        if (std::abs(p->getValue() - target) > 0.001f) throw std::runtime_error("State restore");
        p->setValueNotifyingHost(p->getDefaultValue());
    }
    std::cout << params.size() << " VST3 parameters verified\n";
    for (int in : {1, 2})
        for (int out = in; out <= 2; ++out)
        {
            instance->setPlayConfigDetails(in, out, 48000, 257);
            if (instance->getTotalNumInputChannels() != in || instance->getTotalNumOutputChannels() != out)
                throw std::runtime_error("Bus layout");
            instance->prepareToPlay(48000, 257);
            AudioBuffer<float> b(out, 257);
            MidiBuffer midi;
            params[2]->setValueNotifyingHost(1);
            float peak = 0;
            for (int k = 0; k < 360; ++k)
            {
                b.clear();
                for (int i = 0; i < 257; ++i)
                    b.setSample(0, i, 0.12f * std::sin(0.032f * (k * 257 + i)));
                params[0]->setValueNotifyingHost(k / 359.f);
                instance->processBlock(b, midi);
                for (int c = 0; c < out; ++c)
                    for (int i = 0; i < 257; ++i)
                    {
                        float s = b.getSample(c, i);
                        if (!std::isfinite(s)) throw std::runtime_error("Invalid samples");
                        if (k > 120) peak = jmax(peak, std::abs(s));
                    }
            }
            if (peak < 0.01f || peak > 1.f) throw std::runtime_error("Unexpected wet level");
            std::cout << in << " -> " << out << " peak " << peak << std::endl;
            instance->releaseResources();
        }
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
