#include "PluginProcessor.h"
#include "PluginEditor.h"
namespace {
const juce::Colour bgTop(0xfff6faff), bgBottom(0xffdbeaf8), blue(0xff4a9ed1), cyan(0xff4fc3ff);
const juce::Colour textDark(0xff2f6ca3), textMuted(0xff7892aa), panelTop(0xfff2f8fd), panelBottom(0xffe4eff9);
}
AirLookAndFeel::AirLookAndFeel()
{
    setColour(juce::Slider::textBoxTextColourId, textDark);
    setColour(juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour(juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
}
void AirLookAndFeel::drawRotarySlider(juce::Graphics& g, int x, int y, int w, int h, float pos, float, float, juce::Slider& slider)
{
    auto b=juce::Rectangle<float>((float)x,(float)y,(float)w,(float)h).reduced(9.0f);
    const float r=juce::jmin(b.getWidth(),b.getHeight())*0.5f, start=-juce::MathConstants<float>::halfPi;
    auto c=b.getCentre(); const float end=start+juce::MathConstants<float>::twoPi*juce::jlimit(0.0f,1.0f,pos);
    g.setColour(juce::Colour(0x1d477aa8)); g.fillEllipse(c.x-r+4,c.y-r+8,r*2,r*2);
    g.setColour(juce::Colour(0x44a8c8e8)); g.drawEllipse(c.x-r,c.y-r,r*2,r*2,13.0f);
    if(slider.isEnabled() && pos>0.001f) {
        juce::Path arc; arc.addCentredArc(c.x,c.y,r,r,0.0f,start,end,true);
        g.setColour(cyan.withAlpha(0.22f)); g.strokePath(arc,juce::PathStrokeType(21.0f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
        g.setColour(cyan); g.strokePath(arc,juce::PathStrokeType(12.0f,juce::PathStrokeType::curved,juce::PathStrokeType::rounded));
    }
    auto face=b.reduced(18.0f);
    juce::ColourGradient grad(juce::Colours::white,face.getX()+face.getWidth()*0.28f,face.getY()+face.getHeight()*0.18f,juce::Colour(0xff8fb7dc),face.getRight(),face.getBottom(),true);
    g.setGradientFill(grad); g.fillEllipse(face); g.setColour(juce::Colour(0x88ffffff)); g.drawEllipse(face.reduced(2.0f),2.0f);
    auto inner=face.reduced(face.getWidth()*0.16f); g.setColour(juce::Colour(0x1b477aa8)); g.fillEllipse(inner);
    const float a=start+pos*juce::MathConstants<float>::twoPi, ir=r*0.67f;
    juce::Point<float> tip(c.x+std::cos(a)*ir,c.y+std::sin(a)*ir);
    g.setColour(cyan); g.drawLine(c.x,c.y,tip.x,tip.y,5.0f); g.fillEllipse(tip.x-5,tip.y-5,10,10);
    g.setColour(juce::Colour(0x55ffffff)); g.fillEllipse(face.getX()+face.getWidth()*0.18f,face.getY()+face.getHeight()*0.12f,face.getWidth()*0.38f,face.getHeight()*0.16f);
}
void AirLookAndFeel::drawToggleButton(juce::Graphics& g, juce::ToggleButton& b, bool, bool)
{
    auto r=b.getLocalBounds().toFloat().reduced(2); bool on=b.getToggleState();
    g.setColour(on?juce::Colour(0xff5aa8dd):juce::Colour(0xffcbd9e7)); g.fillRoundedRectangle(r,r.getHeight()*0.5f);
    float d=r.getHeight()-6, x=on?r.getRight()-d-3:r.getX()+3;
    juce::ColourGradient grad(juce::Colours::white,x,r.getY(),juce::Colour(0xffc9d9ea),x,r.getBottom(),false);
    g.setGradientFill(grad); g.fillEllipse(x,r.getY()+3,d,d);
    if(on){g.setColour(cyan.withAlpha(0.55f));g.drawEllipse(x-2,r.getY()+1,d+4,d+4,1.5f);}
}
EC_AIRAudioProcessorEditor::EC_AIRAudioProcessorEditor(EC_AIRAudioProcessor& p):AudioProcessorEditor(&p),audioProcessor(p)
{
    setLookAndFeel(&airLNF); setSize(920,690);
    auto label=[this](juce::Label& l,const juce::String& t,float sz,juce::Colour col,bool bold,juce::Justification j){
        l.setText(t,juce::dontSendNotification);l.setFont(juce::FontOptions(sz,bold?juce::Font::bold:juce::Font::plain));l.setColour(juce::Label::textColourId,col);l.setJustificationType(j);addAndMakeVisible(l);};
    label(brandLabel,"EC  AUDIO",22,blue,false,juce::Justification::centredLeft);
    label(titleLabel,"EC AIR EXCITER",39,blue,true,juce::Justification::centred);
    label(subtitleLabel,"HARMONIC EXCITER  —  ADD AIR & CLARITY",14,textMuted,true,juce::Justification::centred);
    label(presetLabel,"PRESET",10,textMuted,true,juce::Justification::centredRight);\n    label(powerLabel,"POWER",10,textMuted,true,juce::Justification::centredLeft);
    presetBox.addItem("Warm & Airy",1);presetBox.addItem("Bright Vocal",2);presetBox.addItem("Open Master",3);presetBox.addItem("Silky Top",4);presetBox.addItem("Airy Acoustic",5);
    presetBox.setSelectedId(1,juce::dontSendNotification);
    presetBox.setColour(juce::ComboBox::backgroundColourId,juce::Colour(0xfff0f6fc));presetBox.setColour(juce::ComboBox::textColourId,juce::Colour(0xff3d6a8f));
    presetBox.setColour(juce::ComboBox::outlineColourId,juce::Colour(0xffb8cddd));presetBox.setColour(juce::ComboBox::arrowColourId,blue);
    presetBox.onChange=[this]{applyPreset(presetBox.getSelectedId());};addAndMakeVisible(presetBox);
    setupKnob(midAirSlider,midAirLabel,midAirValue,"Mid Air");setupKnob(highAirSlider,highAirLabel,highAirValue,"High Air");
    setupKnob(mixSlider,mixLabel,mixValue,"MIX");setupKnob(outputSlider,outputLabel,outputValue,"OUTPUT");
    midAirAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts,"midAir",midAirSlider);
    highAirAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts,"highAir",highAirSlider);
    mixAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts,"mix",mixSlider);
    outputAttachment=std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment>(audioProcessor.apvts,"output",outputSlider);
    powerButton.setClickingTogglesState(true);powerButton.setToggleState(true,juce::dontSendNotification);addAndMakeVisible(powerButton);
    powerAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts,"power",powerButton);
    bypassButton.setButtonText("BYPASS");bypassButton.setClickingTogglesState(true);
    bypassButton.setColour(juce::TextButton::buttonColourId,juce::Colour(0xffeef3f8));bypassButton.setColour(juce::TextButton::buttonOnColourId,juce::Colour(0xffffd9d9));
    bypassButton.setColour(juce::TextButton::textColourOffId,textMuted);bypassButton.setColour(juce::TextButton::textColourOnId,juce::Colour(0xffa33a3a));
    bypassButton.setColour(juce::TextButton::outlineColourId,juce::Colour(0xffd0dbe6));addAndMakeVisible(bypassButton);
    bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts,"bypass",bypassButton);
    label(footerLabel,"VERSION 1.0  •  STEREO  •  SAFE SIGNAL PATH",10,textMuted,false,juce::Justification::centred);
    startTimerHz(30);
}
EC_AIRAudioProcessorEditor::~EC_AIRAudioProcessorEditor(){stopTimer();midAirSlider.setLookAndFeel(nullptr);highAirSlider.setLookAndFeel(nullptr);mixSlider.setLookAndFeel(nullptr);outputSlider.setLookAndFeel(nullptr);setLookAndFeel(nullptr);}
void EC_AIRAudioProcessorEditor::setupKnob(juce::Slider& s,juce::Label& l,juce::Label& v,const juce::String& name)
{
    s.setSliderStyle(juce::Slider::RotaryVerticalDrag);s.setTextBoxStyle(juce::Slider::NoTextBox,false,0,0);
    s.setRotaryParameters(-juce::MathConstants<float>::halfPi,(juce::MathConstants<float>::pi * 1.5f),true);s.setLookAndFeel(&airLNF);addAndMakeVisible(s);
    l.setText(name,juce::dontSendNotification);l.setFont(juce::FontOptions((name=="Mid Air"||name=="High Air")?22.0f:11.0f,juce::Font::bold));l.setColour(juce::Label::textColourId,textDark);l.setJustificationType(juce::Justification::centred);addAndMakeVisible(l);
    v.setText("0%",juce::dontSendNotification);v.setFont(juce::FontOptions((name=="Mid Air"||name=="High Air")?22.0f:15.0f,juce::Font::bold));v.setColour(juce::Label::textColourId,blue);v.setJustificationType(juce::Justification::centred);addAndMakeVisible(v);
}
void EC_AIRAudioProcessorEditor::applyPreset(int id)
{
    float m=4.8f,h=8.16f,mix=65.0f,out=6.0f;
    switch(id){case 2:m=7.2f;h=10.8f;mix=60;out=3;break;case 3:m=3.6f;h=6;mix=50;out=6;break;case 4:m=2.4f;h=7.2f;mix=60;out=4;break;case 5:m=4.8f;h=6;mix=65;out=0;break;default:break;}
    auto set=[this](const char* id,float v){if(auto* p=audioProcessor.apvts.getParameter(id))p->setValueNotifyingHost(p->convertTo0to1(v));};
    set("midAir",m);set("highAir",h);set("mix",mix);set("output",out);
}
void EC_AIRAudioProcessorEditor::timerCallback()
{
    auto pct=[](float v,float lo,float hi){return juce::jlimit(0,100,(int)std::round((v-lo)*100.0f/(hi-lo)));};
    midAirValue.setText(juce::String(pct((float)midAirSlider.getValue(),0,12))+"%",juce::dontSendNotification);
    highAirValue.setText(juce::String(pct((float)highAirSlider.getValue(),0,12))+"%",juce::dontSendNotification);
    mixValue.setText(juce::String((int)std::round(mixSlider.getValue()))+"%",juce::dontSendNotification);
    outputValue.setText(juce::String(pct((float)outputSlider.getValue(),-12,12))+"%",juce::dontSendNotification);
    inputLevel=audioProcessor.getInputLevel();outputLevel=audioProcessor.getOutputLevel();phase+=0.045f;repaint();
}
void EC_AIRAudioProcessorEditor::drawWaveform(juce::Graphics& g,juce::Rectangle<float> a)
{
    g.setColour(juce::Colour(0x22a9c9e5));g.drawLine(a.getX(),a.getBottom(),a.getRight(),a.getBottom(),1);
    auto trace=[&](float level,float offset,juce::Colour col){juce::Path p;float cy=a.getCentreY(),amp=juce::jlimit(2.0f,a.getHeight()*0.4f,level*a.getHeight()+2.0f);p.startNewSubPath(a.getX(),cy);
        for(int x=1;x<=(int)a.getWidth();++x){float t=x*0.055f+phase+offset,env=0.35f+0.65f*std::abs(std::sin(x*0.006f+offset));p.lineTo(a.getX()+x,cy+std::sin(t)*amp*env+std::sin(t*2.7f)*amp*0.18f);}
        g.setColour(col.withAlpha(0.18f));g.strokePath(p,juce::PathStrokeType(5));g.setColour(col);g.strokePath(p,juce::PathStrokeType(1.8f));};
    trace(inputLevel,0,juce::Colour(0xff5aa8dd));trace(outputLevel,1.1f,juce::Colour(0xff43b9e8));
}
void EC_AIRAudioProcessorEditor::paint(juce::Graphics& g)
{
    juce::ColourGradient bg(bgTop,0,0,bgBottom,0,(float)getHeight(),false);g.setGradientFill(bg);g.fillAll();
    g.setColour(juce::Colour(0x99ffffff));g.fillEllipse(-150,-180,650,300);g.setColour(juce::Colour(0x1a70b5e8));g.fillEllipse(560,480,500,300);
    auto panel=juce::Rectangle<float>(28,495,(float)getWidth()-56,105);juce::ColourGradient pg(panelTop,panel.getX(),panel.getY(),panelBottom,panel.getX(),panel.getBottom(),false);
    g.setGradientFill(pg);g.fillRoundedRectangle(panel,16);g.setColour(juce::Colour(0xffc8dcea));g.drawRoundedRectangle(panel,16,1);
    drawWaveform(g,juce::Rectangle<float>(34,610,(float)getWidth()-68,54));
}
void EC_AIRAudioProcessorEditor::resized()
{
    brandLabel.setBounds(42,22,250,38);presetLabel.setBounds(600,25,65,28);presetBox.setBounds(670,22,205,34);
    titleLabel.setBounds(90,76,getWidth()-180,52);subtitleLabel.setBounds(90,130,getWidth()-180,25);
    midAirSlider.setBounds(135,174,270,270);highAirSlider.setBounds(515,174,270,270);
    midAirLabel.setBounds(115,438,310,32);highAirLabel.setBounds(495,438,310,32);midAirValue.setBounds(115,468,310,30);highAirValue.setBounds(495,468,310,30);
    powerLabel.setBounds(48,535,48,26);powerButton.setBounds(96,533,58,30);bypassButton.setBounds(170,531,105,34);
    mixSlider.setBounds(585,510,82,82);outputSlider.setBounds(750,510,82,82);
    mixLabel.setBounds(565,585,122,15);outputLabel.setBounds(730,585,122,15);mixValue.setBounds(565,600,122,20);outputValue.setBounds(730,600,122,20);
    footerLabel.setBounds(30,665,getWidth()-60,18);
}
