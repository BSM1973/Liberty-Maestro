#pragma once
#include <algorithm>
#include <juce_audio_utils/juce_audio_utils.h>
class MaestroTheme final:public juce::LookAndFeel_V4{
public:
    MaestroTheme(){
        auto base=juce::Colour(0xff171f2b),edge=juce::Colour(0xff364254),accent=juce::Colour(0xffe7ad72),fg=juce::Colour(0xffeef3fa),muted=juce::Colour(0xffaebdcd);
        setColour(juce::TextButton::buttonColourId,base);setColour(juce::TextButton::buttonOnColourId,accent);setColour(juce::TextButton::textColourOffId,fg);setColour(juce::TextButton::textColourOnId,juce::Colour(0xff10151d));
        setColour(juce::ComboBox::backgroundColourId,base);setColour(juce::ComboBox::outlineColourId,edge);setColour(juce::ComboBox::textColourId,fg);setColour(juce::ComboBox::arrowColourId,accent);
        setColour(juce::PopupMenu::backgroundColourId,base);setColour(juce::PopupMenu::highlightedBackgroundColourId,juce::Colour(0xff344050));setColour(juce::PopupMenu::textColourId,fg);setColour(juce::PopupMenu::highlightedTextColourId,accent);
        setColour(juce::Slider::trackColourId,accent);setColour(juce::Slider::thumbColourId,accent);setColour(juce::Slider::backgroundColourId,edge);setColour(juce::Slider::textBoxBackgroundColourId,juce::Colour(0xff10151d));setColour(juce::Slider::textBoxTextColourId,fg);setColour(juce::Slider::textBoxOutlineColourId,edge);
        setColour(juce::TextEditor::backgroundColourId,juce::Colour(0xff10151d));setColour(juce::TextEditor::outlineColourId,edge);setColour(juce::TextEditor::focusedOutlineColourId,accent);setColour(juce::TextEditor::textColourId,fg);setColour(juce::TextEditor::highlightColourId,accent.withAlpha(.35f));
        setColour(juce::Label::textColourId,muted);setColour(juce::ToggleButton::textColourId,fg);setColour(juce::ToggleButton::tickColourId,accent);setColour(juce::ToggleButton::tickDisabledColourId,edge);
    }
    void drawButtonBackground(juce::Graphics& g,juce::Button& b,const juce::Colour& colour,bool hover,bool down)override{
        auto r=b.getLocalBounds().toFloat().reduced(.65f);auto c=colour;if(!b.isEnabled())c=c.withAlpha(.43f);else if(down)c=c.darker(.14f);else if(hover)c=c.brighter(.11f);
        g.setColour(c);g.fillRoundedRectangle(r,5.f);g.setColour((b.hasKeyboardFocus(false)?juce::Colour(0xffe7ad72):juce::Colour(0xff405063)).withAlpha(b.isEnabled()?.82f:.36f));g.drawRoundedRectangle(r,5.f,1.f);
    }
    void drawButtonText(juce::Graphics& g,juce::TextButton& b,bool,bool)override{
        g.setFont(juce::FontOptions(13.f,juce::Font::plain));g.setColour(b.findColour(b.getToggleState()?juce::TextButton::textColourOnId:juce::TextButton::textColourOffId).withMultipliedAlpha(b.isEnabled()?1.f:.42f));
        g.drawFittedText(b.getButtonText(),b.getLocalBounds().reduced(5,1),juce::Justification::centred,1);
    }
    void drawComboBox(juce::Graphics& g,int width,int height,bool down,int,int,int,int,juce::ComboBox& b)override{
        auto r=juce::Rectangle<float>(0,0,float(width),float(height)).reduced(.65f);g.setColour(b.findColour(juce::ComboBox::backgroundColourId).withMultipliedAlpha(b.isEnabled()?1.f:.5f));g.fillRoundedRectangle(r,5.f);
        g.setColour((down||b.hasKeyboardFocus(false)?b.findColour(juce::ComboBox::arrowColourId):b.findColour(juce::ComboBox::outlineColourId)).withMultipliedAlpha(b.isEnabled()?1.f:.5f));g.drawRoundedRectangle(r,5.f,1.f);
        auto x=float(width-14),y=float(height)*.5f;juce::Path arrow;arrow.startNewSubPath(x-4,y-2);arrow.lineTo(x,y+2);arrow.lineTo(x+4,y-2);g.strokePath(arrow,juce::PathStrokeType(1.7f));
    }
    juce::Font getComboBoxFont(juce::ComboBox&)override{return juce::Font(juce::FontOptions(13.f));}
    juce::Font getPopupMenuFont()override{return juce::Font(juce::FontOptions(14.f));}
    void positionComboBoxText(juce::ComboBox& box,juce::Label& label)override{
        label.setBounds(7,1,std::max(0,box.getWidth()-28),std::max(0,box.getHeight()-2));label.setFont(getComboBoxFont(box));
    }
};
