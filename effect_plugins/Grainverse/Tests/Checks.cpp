
#include "../Source/Processor.h"
#include <iostream>
#include <set>

namespace
{
using namespace juce;
void check(bool ok, String message)
{
    if (!ok) throw std::runtime_error(message.toStdString());
}
void manifest(gv::Processor& p, File file)
{
    auto data = JSON::parse(file);
    auto* list = data["parameters"].getArray();
    check(list && list->size()==gv::Count && p.getParameters().size()==gv::Count,"Parameter count");
    std::set<String> ids, names;
    for (int i=0;i<gv::Count;++i)
    {
        auto* param = p.params[i];
        auto& row = list->getReference(i);
        auto name = param->getName(128);
        check(param->paramID==row["id"].toString() && name==row["name"].toString()
              && ids.insert(param->paramID).second && names.insert(name).second, "Identity " + name);
        auto type = row["type"].toString();
        check(std::abs(p.value(i)-(float) row["default"])<.001f, "Default " + name);
        auto& r = param->getNormalisableRange();
        if (type=="float")
        {
            check(dynamic_cast<AudioParameterFloat*>(param) && r.start==(float)row["min"]
                  && r.end==(float)row["max"] && r.interval==(float)row["step"]
                  && r.skew==(float)row["skew"] && row["unit"].toString()==param->getLabel(),"Range "+name);
        }
        else if (type=="choice")
        {
            auto* choice = dynamic_cast<AudioParameterChoice*>(param);
            auto& choices = *row["choices"].getArray();
            check(choice && choice->choices.size()==choices.size(),"Choices "+name);
            for (int j=0;j<choices.size();++j)
                check(choice->choices[j]==choices[j].toString() &&
                      param->convertFrom0to1(j/(choices.size()-1.f))==j,"Choice "+name);
        }
        else check(dynamic_cast<AudioParameterBool*>(param)!=nullptr,"Bool "+name);
        for (float n : {0.f,.25f,.5f,.75f,1.f})
        {
            float physical = param->convertFrom0to1(n);
            float roundTrip = param->convertFrom0to1(param->convertTo0to1(physical));
            check(std::abs(physical-roundTrip)<.002f,"Round trip "+name);
        }
    }
}
void screenshot(gv::Processor& p, File file)
{
    auto start = Time::getMillisecondCounterHiRes();
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    for (int axis : {gv::X,gv::Y})
    {
        Label* label = nullptr;
        for (auto* component : editor->getChildren())
            for (auto* child : component->getChildren())
                if (child->getName()==p.params[axis]->name)
                    label = dynamic_cast<Label*>(child);
        check(label && label->getName()==p.params[axis]->name
              && label->getText()==String(100*p.value(axis),1)+" %","Restored XY readout");
        auto saved = p.value(axis);
        label->setText("36.4",sendNotificationSync);
        check(std::abs(p.value(axis)-.364f)<.0001f,"Numeric XY entry");
        label->setText(String(saved*100,1),sendNotificationSync);
    }
    std::cout << "Editor init ms " << Time::getMillisecondCounterHiRes()-start << std::endl;
    auto image = editor->createComponentSnapshot(editor->getLocalBounds());
    FileOutputStream stream(file);
    stream.setPosition(0);
    stream.truncate();
    check(PNGImageFormat().writeImageToStream(image,stream),"Screenshot");
}
struct Clock final : AudioPlayHead
{
    PositionInfo info;
    Optional<PositionInfo> getPosition() const override { return info; }
};

void transport(gv::Processor& p)
{
    Clock clock;
    clock.info.setBpm(120.);
    clock.info.setPpqPosition(1.);
    clock.info.setIsPlaying(true);
    p.setPlayHead(&clock);
    p.loadPreset(0);
    p.assign(gv::Sync,2);
    p.assign(gv::Motion,1);
    p.assign(gv::Bypass,1);
    p.prepareToPlay(48000,256);
    MidiBuffer midi;
    AudioBuffer<float> b(2,256);
    b.clear();
    b.setSample(0,100,.25f);
    p.processBlock(b,midi);
    check(p.active==1 && b.getSample(0,100)==.25f,"Sync trigger and dry bypass");
    check(std::abs(p.phaseView.load()-(.25f+256.f/96000))<1.e-5f,"Transport phase");
    clock.info.setPpqPosition(1.+256./24000.);
    p.assign(gv::Backwards,1);
    p.processBlock(b,midi);
    check(p.active==1 && std::abs(p.phaseView.load()-(.75f-512.f/96000))<1.e-5f,"Reverse phase");
    p.assign(gv::Bypass,0);
    p.setPlayHead(nullptr);
}
float render(gv::Processor& p, int sr, int block, int seconds, bool feed, FileOutputStream* out=nullptr)
{
    AudioBuffer<float> b(2,block);
    MidiBuffer midi;
    double energy = 0;
    const float notes[] {146.832f,220,293.665f,369.994f,440,369.994f,277.183f,220,
                         123.471f,185,246.942f,293.665f,369.994f,293.665f,220,185};
    for (int n=0;n<sr*seconds;n+=block)
    {
        b.setSize(2,jmin(block,sr*seconds-n),false,false,true);
        for (int j=0;j<b.getNumSamples();++j)
        {
            float t = (float) ((n+j)%(sr/4))/sr;
            float a = gv::tau*notes[4*(n+j)/sr%16]*t;
            float input = feed ? .3f*(1-std::exp(-t*600))*std::exp(-t*12)
                            * (std::sin(a)+.34f*std::sin(2*a)+.15f*std::sin(3*a)) : 0;
            for (int c=0;c<2;++c) b.setSample(c,j,input);
        }
        p.processBlock(b,midi);
        for (int j=0;j<b.getNumSamples();++j)
            for (int c=0;c<2;++c)
            {
                float s=b.getSample(c,j);
                check(std::isfinite(s) && std::abs(s)<1.001f,"Invalid output");
                if (n+j >= sr*seconds/2) energy+=s*s;
                if (out) out->writeShort((short) roundToInt(s*32767));
            }
    }
    return (float) std::sqrt(energy/(sr*seconds));
}
}

int main() try
{
    ScopedJuceInitialiser_GUI init;
    gv::Processor p;
    auto root = File::getCurrentWorkingDirectory();
    manifest(p,root.getChildFile("effect_plugins/Grainverse/parameters.json"));
    transport(p);
    p.loadPreset(0);
    p.reset();
    auto target = root.getChildFile("build/effect_plugins/Grainverse");
    screenshot(p,target.getChildFile("Grainverse.png"));
    gv::Curve curve;
    for (int i=0;i<128;++i) curve[i]={i/128.f,1-i/128.f};
    p.setCurve(curve);
    p.loadPreset(4);
    p.assign(gv::X,.78f);
    MemoryBlock saved;
    p.getStateInformation(saved);
    p.loadPreset(0);
    p.setCurve({});
    p.setStateInformation(saved.getData(),(int)saved.getSize());
    check(p.preset==4 && std::abs(p.value(gv::X)-.78f)<.001f
          && p.curvePoint(32).getDistanceFrom({.25f,.75f})<.001f,"Restore curve, preset and X");
    screenshot(p,target.getChildFile("Motion.png"));
    for (int rate : {44100,48000,96000})
    {
        p.loadPreset(0);
        p.assign(gv::Mix,100);
        p.prepareToPlay(rate,257);
        float a=render(p,rate,257,2,true);
        p.assign(gv::X,.95f);
        p.assign(gv::Y,.8f);
        p.reset();
        float b=render(p,rate,257,2,true);
        check(a>.001f && b>.001f && std::abs(a-b)>.0001f,"XY modulation");
        p.assign(gv::Freeze,1);
        check(render(p,rate,257,2,false)>.0005f,"Freeze sustain");
        for (int i=gv::Size;i<gv::XMap;++i) p.params[i]->setValueNotifyingHost(1);
        p.assign(gv::Freeze,0);
        render(p,rate,257,10,true);
        p.releaseResources();
        std::cout << rate << " Hz wet RMS " << a << " -> " << b << std::endl;
    }
    FileOutputStream demo(target.getChildFile("demo.pcm"));
    demo.setPosition(0);
    demo.truncate();
    for (int preset : {0,0,1,6,4})
    {
        p.loadPreset(preset);
        if (demo.getPosition()==0) p.assign(gv::Mix,0);
        p.prepareToPlay(48000,512);
        render(p,48000,512,4,true,&demo);
    }
    std::cout << "All checks passed\n";
    return 0;
}
catch (const std::exception& e) { std::cerr << e.what() << std::endl; return 1; }
