
#include "Sky.h"

namespace gv
{
using namespace juce;
namespace
{
const Colour ink(0xfff0f5ff), dim(0xffa0b1cd), cyan(0xff65e7ec), violet(0xffbd9cff),
             navy(0xff090f1d), panel(0xff101929), edge(0xff26334a);
Font face(float size, bool bold = false, float space = 0)
{
    return Font(FontOptions("Segoe UI", size, bold ? Font::bold : Font::plain)).withExtraKerningFactor(space);
}

void text(Graphics& g, String s, Rectangle<int> area, Colour c, float size,
          Justification align = Justification::centred, bool bold = false, float spacing = 0)
{
    g.setFont(face(size, bold, spacing));
    g.setColour(c);
    g.drawText(s, area, align, false);
}

void glow(Graphics& g, Point pt, Colour c, float radius)
{
    g.setGradientFill(ColourGradient(c,pt.x,pt.y,c.withAlpha(0.f),pt.x+radius,pt.y,true));
    g.fillEllipse(pt.x-radius,pt.y-radius,2*radius,2*radius);
}

struct Style : LookAndFeel_V4
{
    Style()
    {
        setColour(ComboBox::textColourId,ink);
        setColour(PopupMenu::backgroundColourId,panel);
        setColour(PopupMenu::textColourId,ink);
        setColour(PopupMenu::highlightedTextColourId,cyan);
        setColour(PopupMenu::highlightedBackgroundColourId,edge);
    }
    Font getComboBoxFont(ComboBox&) override { return face(15,true); }
    void drawComboBox(Graphics& g,int w,int h,bool,int,int,int,int,ComboBox& box) override
    {
        g.setColour(navy);
        g.fillRoundedRectangle(box.getLocalBounds().toFloat(),6);
        g.setColour(box.isMouseOver(true) ? cyan : edge);
        g.drawRoundedRectangle(box.getLocalBounds().toFloat().reduced(.5f),6,1);
        g.setColour(dim);
        g.drawLine(w-18.f,h*.5f-2,w-14.f,h*.5f+2,1.3f);
        g.drawLine(w-14.f,h*.5f+2,w-10.f,h*.5f-2,1.3f);
    }
    void drawButtonBackground(Graphics& g, Button& b, const Colour&, bool over, bool down) override
    {
        auto col = b.findColour(TextButton::buttonOnColourId);
        auto rect = b.getLocalBounds().toFloat().reduced(.5f);
        g.setColour(b.getToggleState() ? col.withAlpha(.18f) : (over || down ? edge : panel));
        g.fillRoundedRectangle(rect,6);
        g.setColour(b.getToggleState() || over ? col : edge);
        g.drawRoundedRectangle(rect,6,1);
    }
    void drawButtonText(Graphics& g, TextButton& b, bool over, bool) override
    {
        text(g,b.getButtonText(),b.getLocalBounds(),
             b.getToggleState() || over ? b.findColour(TextButton::buttonOnColourId) : ink,
             b.getWidth()<40 ? 21.f : 13.f,Justification::centred,true,.045f);
    }
};

struct Dial : Slider
{
    using Link = AudioProcessorValueTreeState::SliderAttachment;
    std::unique_ptr<Link> link;
    String title, unit;
    Colour tint;
    float effectiveValue = 0;
    bool macro = false, horizontal = false, synced = false;
    int index = 0;
    void bind(Processor& p, int id, Colour c, bool flat = false)
    {
        link.reset();
        horizontal = flat;
        index = id;
        tint = c;
        macro = id >= XMap;
        setSliderStyle(flat ? LinearHorizontal : RotaryHorizontalVerticalDrag);
        setTextBoxStyle(NoTextBox,false,0,0);
        setMouseDragSensitivity(180);
        title = p.params[macro ? Size+(id-XMap)%controls : id]->getName(64).toUpperCase();
        if (id == Depth) title = "DEPTH";
        if (id == Mix) title = "DRY / WET";
        unit = p.params[id]->getLabel();
        setName(p.params[id]->getName(64));
        link = std::make_unique<Link>(p.state,p.params[id]->paramID,*this);
    }
    void paint(Graphics& g) override
    {
        float v = (float) getValue(), norm = (float) valueToProportionOfLength(v);
        int w = getWidth(), h = getHeight();
        auto col = isMouseOverOrDragging() ? tint.brighter(.3f) : tint;
        String value = (macro && v>0 ? "+" : "") + String(v,unit=="st" ? 2 : (unit=="Hz" && v>=200) || std::abs(std::round(v)-v)<.0001f ? 0 : 1)
                     + (unit=="%" ? "" : " ") + unit;
        if (horizontal)
        {
            text(g,title,{0,0,w-52,20},dim,12,Justification::centredLeft,true,.08f);
            text(g,value,{w-58,0,58,20},col,14,Justification::centredRight,true);
            float x = 5+(w-10)*norm, y = h-8.f;
            g.setColour(edge); g.fillRoundedRectangle(4,y-2,w-8.f,4,2);
            g.setColour(col); g.fillRoundedRectangle(4,y-2,x-4,4,2);
            g.fillEllipse(x-4.5f,y-4.5f,9,9);
            return;
        }
        float cx = w*.5f, cy = h*.5f+1;
        const float a = -2.36f, b = 2.36f, theta = a+(b-a)*norm;
        auto arc = [&](float r,float start,float end,Colour colour,float thick)
        {
            Path path;
            path.addCentredArc(cx,cy,r,r,0,jmin(start,end),jmax(start,end),true);
            g.setColour(colour);
            g.strokePath(path,PathStrokeType(thick,PathStrokeType::curved,PathStrokeType::rounded));
        };
        text(g,title,{0,0,w,19},dim,13,Justification::centred,true,.075f);
        arc(25,a,b,edge,3);
        arc(25,macro || index==Pitch ? 0.f : a,theta,col,3);
        g.setGradientFill(ColourGradient(Colour(0xff30415b),cx,cy-20,Colour(0xff101728),cx,cy+18,false));
        g.fillEllipse(cx-20,cy-20,40,40);
        g.setColour(edge.brighter(.12f)); g.drawEllipse(cx-20,cy-20,40,40,1);
        g.setColour(col);
        g.drawLine(cx+9*std::sin(theta),cy-9*std::cos(theta),cx+17*std::sin(theta),cy-17*std::cos(theta),2.4f);
        if (!macro && !synced)
        {
            float angle = a + (b-a)*(float) valueToProportionOfLength(effectiveValue);
            g.setColour(ink);
            g.fillEllipse(cx+30*std::sin(angle)-1.8f,cy-30*std::cos(angle)-1.8f,3.6f,3.6f);
        }
        text(g,synced ? "SYNC" : value,{0,h-21,w,21},synced ? violet : col,15,Justification::centred,true);
    }
};

class Field final : public Component
{
    Processor& p;
    SharedResourcePointer<Sky> sky;
    std::array<Label, 2> axes;
    std::vector<Point> drawing;
    Point start, anchor;
    bool gesture = false;
    Point screen(Point pt) const { return {76+848*pt.x, 264-188*pt.y}; }
    Point coord(Point pt) const { return {limit((pt.x-76)/848), limit((264-pt.y)/188)}; }
    Point base() const { return { p.value(X), p.value(Y) }; }
    void end()
    {
        if (gesture)
        {
            gesture = false;
            for (auto i : {X,Y}) p.params[i]->endChangeGesture();
        }
    }
public:
    TextButton draw {"DRAW"};
    explicit Field(Processor& owner) : p(owner)
    {
        setMouseCursor(MouseCursor::CrosshairCursor);
        for (int i : { X, Y })
        {
            auto& label = axes[i];
            addAndMakeVisible(label);
            label.setBounds(i==X ? 57 : 872,17,98,36);
            label.setName(p.params[i]->getName(64));
            label.setFont(face(18,true));
            label.setJustificationType(Justification::centredRight);
            label.setColour(Label::textColourId,ink);
            label.setColour(TextEditor::backgroundColourId,navy);
            label.setColour(TextEditor::textColourId,ink);
            label.setEditable(true);
            label.onEditorShow = [this,i]
            {
                if (auto* editor = axes[i].getCurrentTextEditor())
                {
                    editor->setText(String(100*p.value(i),1),false);
                    editor->setInputRestrictions(6,"0123456789.,");
                    editor->selectAll();
                }
            };
            label.onTextChange = [this,i]
            {
                auto input = axes[i].getText().trim().replaceCharacter(',', '.');
                if (input.containsAnyOf("0123456789") && input.lastIndexOfChar('.')==input.indexOfChar('.'))
                    p.assign(i,limit(input.getFloatValue()*.01f));
                refreshAxes();
            };
        }
        refreshAxes();
        draw.setClickingTogglesState(true);
        draw.onClick = [this] { drawing.clear(); repaint(); };
    }
    ~Field() override { end(); }
    void refreshAxes()
    {
        for (int i : {X,Y})
            if (!axes[i].isBeingEdited())
                axes[i].setText(String(100*p.value(i),1)+" %",dontSendNotification);
    }
    Point current() const
    {
        return p.modulate(base(),p.phaseView.load(),(int) p.value(Motion),p.value(Depth));
    }
    void mouseDown(const MouseEvent& e) override
    {
        if (draw.getToggleState()) { drawing = {coord(e.position)}; return; }
        if (e.getNumberOfClicks() > 1) return;
        anchor = base(); start = e.position;
        gesture = true;
        for (auto i : {X,Y}) p.params[i]->beginChangeGesture();
        mouseDrag(e);
    }
    void mouseDoubleClick(const MouseEvent&) override
    {
        if (!draw.getToggleState()) p.resetAxes();
    }
    void mouseDrag(const MouseEvent& e) override
    {
        if (draw.getToggleState())
        {
            auto pt = coord(e.position);
            if (drawing.empty() || pt.getDistanceFrom(drawing.back())>.004f) drawing.push_back(pt);
        }
        else if (gesture)
        {
            auto pos = coord(e.mods.isShiftDown() ? screen(anchor)+(e.position-start)*.15f : e.position);
            p.params[X]->setValueNotifyingHost(pos.x);
            p.params[Y]->setValueNotifyingHost(pos.y);
        }
        repaint();
    }
    void mouseUp(const MouseEvent&) override
    {
        end();
        if (!draw.getToggleState() || drawing.size()<2) return;
        drawing.push_back(drawing.front());
        std::vector<float> lengths {0};
        for (size_t i=1;i<drawing.size();++i)
            lengths.push_back(lengths.back()+drawing[i].getDistanceFrom(drawing[i-1]));
        Curve curve;
        size_t j = 1;
        for (size_t i=0;i<curve.size();++i)
        {
            float d = lengths.back()*i/curve.size();
            while (j+1<lengths.size() && lengths[j]<d) ++j;
            float f = (d-lengths[j-1])/jmax(.00001f,lengths[j]-lengths[j-1]);
            curve[i] = drawing[j-1]*(1-f)+drawing[j]*f;
        }
        p.setCurve(curve);
        p.assign(X,.5f); p.assign(Y,.5f); p.assign(Depth,100); p.assign(Motion,5);
        p.updateHostDisplay(AudioProcessor::ChangeDetails().withNonParameterStateChanged(true));
        draw.setToggleState(false,dontSendNotification);
        drawing.clear();
    }
    void paint(Graphics& g) override
    {
        g.drawImageAt(sky->sea,0,0);
        Point centre = screen(current());
        const float x = centre.x, y = centre.y;
        float time = (float) (std::fmod(Time::getMillisecondCounterHiRes(),120000.) / 120000.0) * tau;
        g.setColour(ink.withAlpha(.19f));
        for (int j=0;j<=8;++j)
            for (int k=0;k<=4;++k)
            {
                float u = 76.f+106*j, v = 76.f+47*k;
                g.drawLine(u-2,v,u+2,v,.8f); g.drawLine(u,v-2,u,v+2,.8f);
            }
        // Faint, tilted streamlines remain visible on silence.
        for (int j=0;j<13;++j)
        {
            float r = 110.f+j*26;
            Path path;
            path.addCentredArc(x,y,r,r*(.24f+.006f*j),-.16f,0,tau,true);
            g.setColour((j%2 ? cyan : violet).withAlpha(.09f));
            g.strokePath(path,PathStrokeType(.7f));
        }
        g.setOpacity(1.f);
        g.drawImageAt(sky->lens,roundToInt(x)-360,roundToInt(y)-170);
        Random rng(1729);
        for (int j=0;j<550;++j)
        {
            float r = 84 + 354*rng.nextFloat();
            float a = time*(3+j%11)+j*2.4f;
            float u = std::cos(a)*r, v = std::sin(a)*r*(.12f+.32f*rng.nextFloat());
            if (u*u+v*v<3800) continue;
            float radius = .5f+1.55f*rng.nextFloat();
            g.setColour((u<0?cyan:violet).withAlpha(.2f+.65f*rng.nextFloat()));
            g.fillEllipse(x+u,y+v-u*.16f,radius,radius);
        }
        int count = p.active.load();
        for (int i = 0; i<count; ++i)
        {
            auto bits = p.particles[i].load();
            float age = (bits&255)/255.f, pan = ((bits>>8)&255)/127.5f-1;
            float level = ((bits>>16)&255)/255.f;
            if (level < .002f) continue;
            auto tint = (bits>>29)==2 ? violet : (bits>>29)==1 ? cyan : ink;
            float radius = 2+((bits>>24)&15)*.35f;
            float a = age*tau*((bits>>28)&1 ? -1:1) + i*2.4f;
            float u = 235*pan+std::cos(a)*(235-135*age);
            float v = std::sin(a)*(118-37*age)-.16f*u;
            Point pt(x+u,y+v);
            glow(g,pt,tint.withAlpha(level),radius*4);
            g.setColour(tint.withAlpha(std::sqrt(level)));
            g.fillEllipse(pt.x-radius,pt.y-radius,2*radius,2*radius);
        }
        if (p.value(Motion)>0 || !drawing.empty())
        {
            Path line;
            bool first = true;
            auto add = [&](Point pt)
            {
                if (first) line.startNewSubPath(screen(pt));
                else line.lineTo(screen(pt));
                first = false;
            };
            if (!drawing.empty()) for (auto pt : drawing) add(pt);
            else for (int j=0;j<=128;++j)
                add(p.modulate(base(),j/128.f,(int)p.value(Motion),p.value(Depth)));
            g.setColour(ink.withAlpha(.78f)); g.strokePath(line,PathStrokeType(1.4f));
            auto origin = screen(base());
            g.drawEllipse(origin.x-5,origin.y-5,10,10,1.3f);
        }
        g.setColour(ink);
        g.drawLine(x-7,y,x+7,y,1.2f); g.drawLine(x,y-7,x,y+7,1.2f);
        for (int j=0;j<2;++j)
        {
            auto col = j==0 ? cyan : violet;
            int left = j==0 ? 23 : 838;
            g.setColour(navy.withAlpha(.88f)); g.fillRoundedRectangle((float)left,17,139,36,8);
            text(g,j==0 ? "X" : "Y",{left+4,17,34,36},col,17,Justification::centred,true);
        }
        text(g,draw.getToggleState() ? "DRAW A LOOP" : "FRAGMENT  /  X",{25,302,235,24},cyan,13,Justification::centredLeft,true,.12f);
        text(g,"Y  /  DIFFUSE",{760,302,215,24},violet,13,Justification::centredRight,true,.12f);
        text(g,String(count)+"   GRAINS",{400,302,200,24},ink,12,Justification::centred,true,.13f);
    }
};
}

class Editor final : public AudioProcessorEditor, private Timer
{
    using State = AudioProcessorValueTreeState;
    Processor& p;
    Style style;
    Field field;
    std::array<Dial,controls> dials;
    Dial depth, mix;
    ComboBox presets, motion, cycle, scale, sync;
    TextButton prev {String::charToString(0x2039)}, next {String::charToString(0x203a)};
    TextButton freeze {"FREEZE"}, backwards {"REV"}, dice {"RANDOM"};
    TextButton normal {"GRAINS"}, xmap {"X  DEPTH"}, ymap {"Y  DEPTH"};
    std::unique_ptr<State::ButtonAttachment> hold, reverse;
    std::vector<std::unique_ptr<State::ComboBoxAttachment>> combos;
    int page = 0;
    void select(int mode)
    {
        page = mode;
        normal.setToggleState(page==0,dontSendNotification);
        xmap.setToggleState(page==1,dontSendNotification);
        ymap.setToggleState(page==2,dontSendNotification);
        for (int i=0;i<controls;++i)
            dials[i].bind(p,Size+i+controls*page,page==1 ? cyan : page==2 ? violet : i%6<3 ? cyan : violet);
        timerCallback();
    }
    void timerCallback() override
    {
        field.refreshAxes();
        presets.setSelectedItemIndex(p.preset.load(),dontSendNotification);
        auto xy = field.current();
        for (int i=0;i<controls;++i)
        {
            auto& dial = dials[i];
            bool synced = page==0 && i==Density-Size && p.value(Sync)>0;
            float val = p.effective(i,xy);
            if (synced!=dial.synced || val!=dial.effectiveValue)
            {
                dial.synced = synced;
                dial.effectiveValue = val;
                dial.repaint();
            }
        }
        field.repaint();
    }
public:
    explicit Editor(Processor& proc) : AudioProcessorEditor(proc), p(proc), field(proc)
    {
        setLookAndFeel(&style);
        setOpaque(true);
        auto button = [&](TextButton& b,int x,int y,int w,Colour c)
        {
            addAndMakeVisible(b);
            b.setBounds(x,y,w,30);
            b.setColour(TextButton::buttonOnColourId,c);
        };
        auto combo = [&](ComboBox& box,int id,int x,int y,int w)
        {
            addAndMakeVisible(box);
            box.setBounds(x,y,w,30);
            box.setName(p.params[id]->name);
            box.addItemList(p.params[id]->getAllValueStrings(),1);
            combos.push_back(std::make_unique<State::ComboBoxAttachment>(p.state,p.params[id]->paramID,box));
        };
        addAndMakeVisible(field);
        field.setBounds(0,62,1000,340);
        addAndMakeVisible(presets);
        presets.addItemList(p.presets(),1);
        presets.setBounds(392,16,216,30);
        presets.setJustificationType(Justification::centred);
        presets.onChange = [this] { p.loadPreset(presets.getSelectedItemIndex()); };
        button(prev,353,16,32,cyan);
        button(next,615,16,32,cyan);
        prev.onClick = [this] { p.loadPreset((p.preset.load()+p.presets().size()-1)%p.presets().size()); };
        next.onClick = [this] { p.loadPreset((p.preset.load()+1)%p.presets().size()); };
        button(dice,778,16,90,violet);
        dice.onClick = [this]
        {
            auto& r = Random::getSystemRandom();
            for (int i=Size;i<=Shape;++i)
            {
                float u = .12f+.65f*r.nextFloat();
                if (i==Pitch) u = .25f*roundToInt(4*u);
                p.assign(i,p.params[i]->convertFrom0to1(u));
            }
        };
        button(freeze,880,16,96,cyan);
        freeze.setClickingTogglesState(true);
        hold = std::make_unique<State::ButtonAttachment>(p.state,"freeze",freeze);
        combo(motion,Motion,91,414,126);
        button(field.draw,226,414,69,cyan);
        combo(cycle,Cycle,309,414,103);
        button(backwards,422,414,59,violet);
        backwards.setClickingTogglesState(true);
        reverse = std::make_unique<State::ButtonAttachment>(p.state,"backwards",backwards);
        addAndMakeVisible(depth); depth.bind(p,Depth,violet,true); depth.setBounds(515,411,189,36);
        addAndMakeVisible(mix); mix.bind(p,Mix,cyan,true); mix.setBounds(764,411,210,36);
        button(normal,24,468,90,cyan);
        button(xmap,122,468,98,cyan);
        button(ymap,228,468,98,violet);
        normal.onClick = [this] { select(0); };
        xmap.onClick = [this] { select(1); };
        ymap.onClick = [this] { select(2); };
        combo(sync,Sync,665,468,94);
        combo(scale,Scale,840,468,136);
        for (int i=0;i<controls;++i)
        {
            addAndMakeVisible(dials[i]);
            dials[i].setBounds(17+(i%6)*161,510+100*(i/6),161,94);
        }
        select(0);
        setSize(1000,716);
        startTimerHz(30);
    }
    ~Editor() override { stopTimer(); setLookAndFeel(nullptr); }
    void paint(Graphics& g) override
    {
        g.fillAll(navy);
        g.setColour(panel); g.fillRect(0,402,1000,54);
        g.setColour(edge);
        for (int y : {61,402,455}) g.drawHorizontalLine(y,0,1000);
        g.drawVerticalLine(735,414,444);
        for (int i=1;i<6;++i) g.drawVerticalLine(17+i*161,523,691);
        for (int i=0;i<3;++i)
        {
            Path orbit;
            orbit.addEllipse(22.f,23.f,43.f,16.f);
            g.setColour(cyan.interpolatedWith(violet,i*.5f));
            g.strokePath(orbit,PathStrokeType(1.65f),AffineTransform::rotation(.97f*i-.4f,43.5f,31));
        }
        g.setColour(ink); g.fillEllipse(41,28.5f,5,5);
        text(g,"GRAINVERSE",{79,6,252,32},ink,26,Justification::centredLeft,true,.16f);
        text(g,"MELANCHOLY DOLPHIN",{81,34,235,18},dim,11,Justification::centredLeft,true,.19f);
        text(g,"MOTION",{23,414,66,30},dim,13,Justification::centredLeft,true,.09f);
        text(g,"SYNC",{606,468,56,30},dim,13,Justification::centred,true,.09f);
        text(g,"SCALE",{772,468,64,30},dim,13,Justification::centred,true,.09f);
    }
};
AudioProcessorEditor* Processor::createEditor() { return new Editor(*this); }
}
