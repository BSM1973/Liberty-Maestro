#pragma once
#include "PluginProcessor.h"
class MidiEditorPanel final : public juce::Component {
public:
    explicit MidiEditorPanel(MaestroProcessor&);
    void update(const MaestroProcessor::Snapshot&);
    std::function<void()> changed;
    void resized() override;
    void paint(juce::Graphics&) override;
    void mouseDown(const juce::MouseEvent&) override;
    void mouseDrag(const juce::MouseEvent&) override;
    void mouseUp(const juce::MouseEvent&) override;
    bool keyPressed(const juce::KeyPress&) override;
private:
    juce::String tr(const char*,const char*)const;
    void translate();void updateWindow();void updateControls();
    bool perform(const std::function<bool(maestro::MidiEditorDocument&)>&,bool clear=true);
    size_t roleIndex()const;size_t laneIndex()const;int gridTicks()const;
    int tickAt(int x)const;int pitchAt(int y)const;int snapped(int tick)const;
    juce::Rectangle<float> noteBox(const maestro::Note&)const;
    int hit(juce::Point<int>)const;
    const std::vector<maestro::ControllerPoint>& ccPoints()const;
    MaestroProcessor& processor;
    maestro::EditableTracks tracks;
    std::array<std::vector<maestro::ControllerPoint>,maestro::roles.size()> autoCC,autoMod;
    std::vector<int> bars;
    maestro::NoteIndices selected;
    int ppq=480,end=0,windowStart=0,windowEnd=1,dragTick=0,dragPitch=0;
    bool french=true,canUndo=false,canRedo=false,dragging=false,resizingNote=false,ccDrag=false,ccErase=false,updatingWindow=false;
    juce::Point<int> dragOrigin,dragPoint;
    juce::ComboBox role,tool,grid,manualArt,controller,zoom;
    juce::Slider velocity,position;
    juce::TextButton undo,redo,applyVel,quantize,humanize,resetCC;
    juce::ToggleButton lock;
    juce::Label message;
    juce::Rectangle<int> roll,ccLane,keys;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(MidiEditorPanel)
};
