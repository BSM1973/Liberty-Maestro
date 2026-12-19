#include "DawTransport.h"
#include "ScoreExport.h"
#include <iostream>
#include <stdexcept>
#include <map>
#include <tuple>
#include <cmath>
using namespace maestro;
namespace {
void require(bool v,const char* m){if(!v)throw std::runtime_error(m);}
using Event=std::tuple<size_t,int,int,int>;
}
int main(){try{
    Piece p;p.notes={{0,1920,60,90}};ArticulatedArrangement a{};EditableTracks edits{};
    for(size_t r=0;r<roles.size();++r){
        int pitch=60+int(r);
        a[r].notes={{{0,480,pitch,90},Articulation::Sustain},{{720,480,pitch,80},Articulation::Sustain}};
        a[r].expression={{0,64},{720,100}};
    }
    auto schedule=makeDawSchedule(p,a,edits);
    ExportOptions options;auto clip=makeExportClip(p,a,edits,{{0,500000}},options);
    std::map<Event,int> expected;
    for(size_t r=0;r<roles.size();++r)for(auto e:clip.tracks[r])if(e.status==0x90||e.status==0x80)++expected[{r,e.status,e.a,e.b}];
    require(expected.size()==roles.size()*3,"reference note events");
    int scenarios=0;
    for(double sr:{44100.,48000.,88200.,96000.,192000.})for(int block:{32,64,128,256,512,1024,2048})for(double bpm:{60.,120.,180.}){
        DawTransport engine;DawBatch batch;DawSettings cfg{DawRoute::Midi,2.,true};
        std::map<Event,int> observed;const double step=bpm/(60.*sr);
        const int64_t end=int64_t(std::ceil((2.+double(schedule.end)/p.ppq+.25)/step));
        for(int64_t start=0;start<end;start+=block){
            HostBlock h{true,true,false,start*step,bpm,sr,0.,0.,block};
            engine.render(schedule,cfg,h,1,batch);require(!batch.overflow,"unexpected overflow");
            for(size_t r=0;r<roles.size();++r){int prev=-1;for(size_t i=0;i<batch.count[r];++i){auto e=batch.events[r][i];
                require(e.offset>=prev&&e.offset<block,"invalid sample offset");prev=e.offset;
                if(e.status==0x90||e.status==0x80)++observed[{r,e.status,e.a,e.b}];
            }}
        }
        require(observed==expected,"DAW/export note parity");
        engine.flush(batch);for(auto n:batch.count)require(n==0,"note remained held after arrangement");
        ++scenarios;
    }
    std::cout<<"Host timing matrix: "<<scenarios<<" sample-rate / block-size / tempo configurations passed; DAW/export note parity.\n";
    return 0;
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
