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
    const float value = slider.isEnabled() ? juce::jlimit(0.0f, 1.0f, pos) : 0.0f;
    auto bounds = juce::Rectangle<float>((float)x, (float)y, (float)w, (float)h);
    auto centre = bounds.getCentre();
    const float radius = juce::jmin(bounds.getWidth(), bounds.getHeight()) * 0.5f - 9.0f;
    // Air controls use a complete 360-degree value arc. The pointer and arc share
    // the same starting angle; at 100% the animated trace closes into a circle.
    const float startAngle = -juce::MathConstants<float>::pi * 0.75f;
    const float endAngle = startAngle + juce::MathConstants<float>::twoPi * value;
    const bool compactControl = slider.getName() == "MIX" || slider.getName() == "OUTPUT";

    if (!compactControl)
    {
        g.setColour(juce::Colour(0x334a86ad));
        g.drawEllipse(centre.x - radius, centre.y - radius,
                      radius * 2.0f, radius * 2.0f, 1.15f);

        if (value > 0.0001f)
        {
            juce::Path animatedArc;
            constexpr int segments = 180;
            for (int i = 0; i <= segments; ++i)
            {
                const float progress = static_cast<float>(i) / static_cast<float>(segments);
                if (progress > value)
                    break;

                const float angle = startAngle + juce::MathConstants<float>::twoPi * progress;
                // A very small traveling ripple gives the indicator motion without
                // using the audio input level. Integer cycles keep the 100% join seamless.
                const float ripple = 1.15f * std::sin(progress * juce::MathConstants<float>::twoPi * 8.0f
                                                       - animationPhase * 1.8f);
                const float r = radius + ripple;
                const juce::Point<float> point(centre.x + std::cos(angle) * r,
                                               centre.y + std::sin(angle) * r);
                if (i == 0)
                    animatedArc.startNewSubPath(point);
                else
                    animatedArc.lineTo(point);
            }

            g.setColour(cyan.withAlpha(0.16f));
            g.strokePath(animatedArc, juce::PathStrokeType(5.0f, juce::PathStrokeType::curved,
                                                           juce::PathStrokeType::rounded));
            g.setColour(cyan.withAlpha(0.78f));
            g.strokePath(animatedArc, juce::PathStrokeType(2.0f, juce::PathStrokeType::curved,
                                                           juce::PathStrokeType::rounded));
        }
    }

    // Larger face for compact Mix/Output controls; Air controls remain inset within the ring.
    auto face = compactControl ? bounds.reduced(5.0f) : bounds.reduced(23.0f);
    juce::ColourGradient faceGradient(juce::Colour(0xffffffff),
        face.getX() + face.getWidth() * 0.28f, face.getY() + face.getHeight() * 0.18f,
        juce::Colour(0xff7aa9d3), face.getRight(), face.getBottom(), true);
    g.setGradientFill(faceGradient);
    g.fillEllipse(face);
    g.setColour(juce::Colour(0x88ffffff));
    g.drawEllipse(face.reduced(2.0f), 2.0f);
    g.setColour(juce::Colour(0x28607fa0));
    g.drawEllipse(face.reduced(5.0f), 1.0f);

    // Subtle centre shading and a clear pointer.
    auto inner = face.reduced(face.getWidth() * 0.16f);
    g.setColour(juce::Colour(0x1b477aa8));
    g.fillEllipse(inner);
    const float pointerAngle = startAngle + value * juce::MathConstants<float>::twoPi;
    const float pointerRadius = compactControl ? face.getWidth() * 0.34f : radius * 0.70f;
    juce::Point<float> pointer(centre.x + std::cos(pointerAngle) * pointerRadius,
                               centre.y + std::sin(pointerAngle) * pointerRadius);
    g.setColour(cyan);
    g.drawLine(centre.x, centre.y, pointer.x, pointer.y, compactControl ? 2.0f : 2.4f);
    const float pointerDot = compactControl ? 3.0f : 4.0f;
    g.fillEllipse(pointer.x - pointerDot, pointer.y - pointerDot, pointerDot * 2.0f, pointerDot * 2.0f);
    g.setColour(juce::Colour(0x55ffffff));
    g.fillEllipse(face.getX() + face.getWidth() * 0.18f,
                  face.getY() + face.getHeight() * 0.12f,
                  face.getWidth() * 0.38f, face.getHeight() * 0.16f);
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
    label(brandLabel,"EC  AUDIO",34,blue,false,juce::Justification::centredLeft);
    label(titleLabel,"EC AIR EXCITER",52,blue,true,juce::Justification::centred);
    label(subtitleLabel,"HARMONIC EXCITER — ADD AIR & CLARITY",21,textMuted,true,juce::Justification::centred);
    label(presetLabel,"Preset:",17,textMuted,false,juce::Justification::centredRight);
    label(powerLabel,"POWER",10,textMuted,true,juce::Justification::centredLeft);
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
    addAndMakeVisible(bypassButton);
    bypassAttachment=std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment>(audioProcessor.apvts,"bypass",bypassButton);
    label(footerLabel,"VERSION 1.0  •  48kHz  •  STEREO                         SAFE  •  OVERSAMPLE 2x",13,textMuted,false,juce::Justification::centred);
    startTimerHz(30);
}
EC_AIRAudioProcessorEditor::~EC_AIRAudioProcessorEditor(){stopTimer();midAirSlider.setLookAndFeel(nullptr);highAirSlider.setLookAndFeel(nullptr);mixSlider.setLookAndFeel(nullptr);outputSlider.setLookAndFeel(nullptr);setLookAndFeel(nullptr);}
void EC_AIRAudioProcessorEditor::setupKnob(juce::Slider& s,juce::Label& l,juce::Label& v,const juce::String& name)
{
    s.setName(name);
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
    inputLevel=audioProcessor.getInputLevel();outputLevel=audioProcessor.getOutputLevel();
    const auto* power = audioProcessor.apvts.getRawParameterValue("power");
    const auto* bypass = audioProcessor.apvts.getRawParameterValue("bypass");
    audioActive = (power == nullptr || power->load() > 0.5f)
               && (bypass == nullptr || bypass->load() < 0.5f);
    phase+=0.045f;airLNF.setAnimationPhase(phase);repaint();
}
void EC_AIRAudioProcessorEditor::drawWaveform(juce::Graphics& g,juce::Rectangle<float> a)
{
    g.setColour(juce::Colour(0x22a9c9e5));g.drawLine(a.getX(),a.getBottom(),a.getRight(),a.getBottom(),1);
    auto trace=[&](float level,float offset,juce::Colour col){juce::Path p;float cy=a.getCentreY(),amp=juce::jlimit(2.0f,a.getHeight()*0.4f,level*a.getHeight()+2.0f);p.startNewSubPath(a.getX(),cy);
        for(int x=1;x<=(int)a.getWidth();++x){float t=x*0.055f+phase+offset,env=0.35f+0.65f*std::abs(std::sin(x*0.006f+offset));p.lineTo(a.getX()+x,cy+std::sin(t)*amp*env+std::sin(t*2.7f)*amp*0.18f);}
        const auto traceColour = audioActive ? col : juce::Colour(0xff929da7);
        g.setColour(traceColour.withAlpha(audioActive ? 0.18f : 0.10f));g.strokePath(p,juce::PathStrokeType(5));
        g.setColour(traceColour);g.strokePath(p,juce::PathStrokeType(1.8f));};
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
    brandLabel.setBounds(42,22,250,38);presetLabel.setBounds(590,22,70,38);presetBox.setBounds(662,22,220,38);
    titleLabel.setBounds(40,82,getWidth()-80,60);subtitleLabel.setBounds(40,145,getWidth()-80,32);
    midAirSlider.setBounds(116,185,268,268);highAirSlider.setBounds(536,185,268,268);
    midAirLabel.setBounds(96,442,308,40);highAirLabel.setBounds(516,442,308,40);midAirValue.setBounds(96,482,308,36);highAirValue.setBounds(516,482,308,36);
    powerLabel.setBounds(48,530,54,28);powerButton.setBounds(104,530,54,28);bypassButton.setBounds(170,527,105,34);
    mixSlider.setBounds(590,514,54,54);outputSlider.setBounds(760,514,54,54);
    mixLabel.setBounds(560,561,114,20);outputLabel.setBounds(730,561,114,20);mixValue.setBounds(560,581,114,24);outputValue.setBounds(730,581,114,24);
    footerLabel.setBounds(30,660,getWidth()-60,22);
}
