#include "DawTransport.h"
#include "ProfessionalOrchestration.h"
#include "MidiAnalysis.h"
#include "PresetEngine.h"
#include "ScoreExport.h"
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <cmath>
#include <random>
#include <memory>
using namespace maestro;
namespace {
void require(bool v,const char* why){if(!v)throw std::runtime_error(why);}
struct Ledger{
    std::array<std::array<bool,128>,roles.size()> active{};
    std::array<bool,roles.size()> sustain{};
    uint64_t ons=0,offs=0,events=0;
    void consume(const DawBatch& batch,int samples){
        require(!batch.overflow,"unexpected event overflow");
        for(size_t r=0;r<roles.size();++r){int prev=-1;
            for(size_t i=0;i<batch.count[r];++i){auto e=batch.events[r][i];
                require(e.offset>=0&&e.offset<samples&&e.offset>=prev&&e.a<128&&e.b<128,"invalid scheduled event");
                prev=e.offset;++events;
                if(e.status==0x90&&e.b){require(!active[r][e.a],"duplicate note-on");active[r][e.a]=true;++ons;}
                else if(e.status==0x80||(e.status==0x90&&!e.b)){require(active[r][e.a],"orphan note-off");active[r][e.a]=false;++offs;}
                else if(e.status==0xb0&&e.a==64)sustain[r]=e.b>=64;
            }
        }
    }
    void silent()const{
        for(auto& row:active)for(bool n:row)require(!n,"hanging note");
        for(bool s:sustain)require(!s,"sustain left active");require(ons==offs,"unbalanced note events");
    }
};
}
int main(){try{
    auto t0=std::chrono::steady_clock::now();
    Piece p;p.notes={{0,3840,60,90}};ArticulatedArrangement arranged{};EditableTracks edits{};
    for(size_t role=0;role<roles.size();++role){
        int pitch=60+int(role);
        for(int tick=0;tick<3840;tick+=480){
            arranged[role].notes.push_back({{tick,360,pitch,90},Articulation::Sustain});
            arranged[role].switches.push_back({tick,12,24+int(role)});
        }
        arranged[role].expression={{0,64},{960,100},{2400,88}};
        edits[role].cc[3]={{480,127},{1440,0},{2400,127},{3360,0}};edits[role].ccEdited[3]=true;
    }
    const auto schedule=makeDawSchedule(p,arranged,edits);
    DawTransport engine;auto batch=std::make_unique<DawBatch>();Ledger ledger;
    std::mt19937 rng(1973);double logicalSeconds=0,ppq=0;uint64_t blocks=0,revision=1,transitions=0;
    const int buffers[]={32,64,128,256,512,1024,2048};
    for(double sampleRate:{44100.,48000.,96000.}){
        double seconds=0,bpm=120.;
        DawSettings config{DawRoute::Midi,0.,true};
        while(seconds<600.){
            auto count=buffers[rng()%7];
            // Frequent deterministic seeks, loop starts, route switches, tempo changes and schedule revisions.
            if(blocks%211==0){ppq=double(rng()%7680)/960.;bpm=60.+double(rng()%121);++revision;++transitions;
                config.route=DawRoute(1+rng()%3);config.chase=(rng()%2)!=0;}
            bool playing=blocks%313!=0,valid=blocks%419!=0;
            if(blocks%557==0){engine.flush(*batch);ledger.consume(*batch,1);ledger.silent();++transitions;}
            HostBlock h{valid,playing,true,ppq,bpm,sampleRate,0.,8.,count};
            engine.render(schedule,config,h,revision,*batch);ledger.consume(*batch,count);
            if(!playing||!valid){ledger.silent();++transitions;}
            double step=bpm/(60.*sampleRate);ppq+=step*count;
            if(ppq>=8.)ppq=std::fmod(ppq,8.);
            ++blocks;seconds+=count/sampleRate;
        }
        engine.flush(*batch);ledger.consume(*batch,1);ledger.silent();logicalSeconds+=seconds;engine.reset();
    }
    require(logicalSeconds>=1800.&&ledger.ons>1000&&transitions>1000,"insufficient endurance coverage");
    // All factory presets: codec, arrangement, locked edited track, performance and deterministic export.
    auto source=demo();auto analysis=analyzeMidi(source);int presets=0;
    for(const auto& item:factoryPresets()){
        auto encoded=encodePreset(item.config);PresetConfig decoded;require(!encoded.empty()&&decodePreset(encoded.data(),encoded.size(),decoded)&&encodePreset(decoded)==encoded,"preset round-trip");
        auto generated=decoded.professional?generateProfessional(source,analysis,decoded.settings):generate(source,decoded.settings);
        MidiEditorDocument document;document.reset(generated,endTick(source));
        size_t role=0;while(role<roles.size()&&document.tracks()[role].notes.empty())++role;require(role<roles.size(),"empty arrangement");
        require(document.velocity(role,{0},79),"manual velocity");require(document.lock(role,true),"track lock");
        auto state=document.encode();MidiEditorDocument restored;restored.reset(generated,endTick(source));
        require(restored.restore(state.data(),state.size())&&restored.encode()==state,"locked document round-trip");
        auto render=[&](const MidiEditorDocument& doc){
            auto overrides=doc.overrides();auto a=articulate(source,analysis,doc.arrangement(),decoded.settings,decoded.articulation,&overrides);
            applyPerformance(source,analysis,decoded.performance,decoded.articulation.expression,doc.tracks(),a);
            ExportOptions opts;auto clip=makeExportClip(source,a,doc.tracks(),{{0,500000}},opts);return writeMidi(clip,opts);
        };
        auto bytes=render(document);require(!bytes.empty()&&bytes==render(restored),"deterministic MIDI export");
        ++presets;
    }
    auto elapsed=std::chrono::duration<double>(std::chrono::steady_clock::now()-t0).count();
    std::cout<<"Endurance: "<<logicalSeconds<<" simulated seconds, "<<blocks<<" blocks, "<<transitions<<" transitions, "<<ledger.events<<" MIDI events, "<<ledger.ons<<" matched note pairs, "<<presets<<" factory preset round-trips. Wall time "<<elapsed<<" s.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
