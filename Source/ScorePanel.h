#pragma once
#include "PluginProcessor.h"
class ScorePanel final:public juce::Component {
public:
    explicit ScorePanel(MaestroProcessor&);
    void update(const MaestroProcessor::Snapshot&);
    void resized() override;
    void paint(juce::Graphics&) override;
private:
    class DragTarget final:public juce::TextButton {
    public:
        std::function<void()> drag;
        void mouseDown(const juce::MouseEvent& e) override{started=false;juce::TextButton::mouseDown(e);}
        void mouseDrag(const juce::MouseEvent& e) override{if(!started&&e.getDistanceFromDragStart()>5){started=true;if(drag)drag();}juce::TextButton::mouseDrag(e);}
    private:bool started=false;
    };
    void translate();void choose(bool xml);void dragFile();void chooseSection();void updateRange();
    juce::String tr(const char*,const char*)const;
    maestro::ExportOptions options()const;
    MaestroProcessor& processor;
    bool french=true;
    juce::String sourceName;
    maestro::Arrangement notes;
    std::vector<int> grid;
    std::vector<maestro::ExportRange> sections;
    std::vector<int> sectionLabels;
    int end=0,ppq=480,shownBar=1;
    juce::ComboBox role,section;
    juce::Slider first,last;
    juce::ToggleButton program;
    juce::TextButton midi,xml,previous,next;
    DragTarget drag;
    juce::Label firstLabel,lastLabel,barLabel,status;
    std::unique_ptr<juce::FileChooser> chooser;
    juce::Rectangle<int> plot;
};
