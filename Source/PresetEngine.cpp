#include "PresetEngine.h"
#include <algorithm>
namespace maestro {
namespace {
bool percent(int x){return x>=0&&x<=100;}
PresetConfig make(Style style,int intensity,int density,int variation,PerformanceProfile profile,int dynamics,int timing,int phrasing){
    PresetConfig p;p.scope=PresetOrchestration|PresetArticulation|PresetExpression;p.settings={style,intensity,density,variation};p.performance.profile=profile;
    for(size_t r=0;r<roles.size();++r)p.performance.role[r]={std::clamp(dynamics+(r==1?7:r==3?-8:0),0,100),std::clamp(timing+(r==2?7:r==5?-8:0),0,100),std::clamp(phrasing+(r==0?6:r==4?-12:0),0,100)};
    return p;
}
PresetConfig expression(bool art,bool cc,bool humanize,bool modulation){
    PresetConfig p;p.scope=PresetArticulation|PresetExpression;p.articulation.enabled=art;p.articulation.expression=cc;p.performance.enabled=humanize;p.performance.modulation=modulation;return p;
}
}
const std::vector<FactoryPreset>& factoryPresets(){
    static const std::vector<FactoryPreset> p{
        {"factory.cinematic.01","Ouverture symphonique","Symphonic overture",PresetCategory::Cinematic,make(Style::Cinematic,70,72,30,PerformanceProfile::Cinematic,72,24,75)},
        {"factory.cinematic.02","Émotion fragile","Fragile emotion",PresetCategory::Cinematic,make(Style::Cinematic,30,35,20,PerformanceProfile::Intimate,42,38,78)},
        {"factory.cinematic.03","Suspense nocturne","Night suspense",PresetCategory::Cinematic,make(Style::Cinematic,58,48,75,PerformanceProfile::Cinematic,54,30,50)},
        {"factory.cinematic.04","Horizon majestueux","Majestic horizon",PresetCategory::Cinematic,make(Style::Cinematic,84,86,18,PerformanceProfile::Epic,86,16,84)},
        {"factory.chamber.01","Chambre baroque","Baroque chamber",PresetCategory::Chamber,make(Style::Chamber,47,45,38,PerformanceProfile::Intimate,50,18,55)},
        {"factory.chamber.02","Intimité classique","Classical intimacy",PresetCategory::Chamber,make(Style::Chamber,24,24,25,PerformanceProfile::Intimate,40,28,69)},
        {"factory.chamber.03","Danse de chambre","Chamber dance",PresetCategory::Chamber,make(Style::Chamber,62,60,78,PerformanceProfile::Intimate,65,21,41)},
        {"factory.epic.01","Héroïsme","Heroism",PresetCategory::Epic,make(Style::Epic,92,91,36,PerformanceProfile::Epic,91,10,78)},
        {"factory.epic.02","Montée dramatique","Dramatic build",PresetCategory::Epic,make(Style::Epic,78,69,65,PerformanceProfile::Epic,80,22,92)},
        {"factory.epic.03","Impact percussif","Percussive impact",PresetCategory::Epic,make(Style::Epic,98,74,89,PerformanceProfile::Epic,91,8,36)},
        {"factory.hybrid.01","Impulsions synthétiques","Synthetic pulses",PresetCategory::Hybrid,make(Style::Hybrid,70,54,95,PerformanceProfile::Cinematic,60,5,45)},
        {"factory.hybrid.02","Textures évolutives","Evolving textures",PresetCategory::Hybrid,make(Style::Hybrid,45,85,40,PerformanceProfile::Cinematic,57,38,90)},
        {"factory.hybrid.03","Fusion orchestrale","Orchestral fusion",PresetCategory::Hybrid,make(Style::Hybrid,85,77,62,PerformanceProfile::Epic,82,17,68)},
        {"factory.articulation.01","MIDI neutre","Neutral MIDI",PresetCategory::Articulation,expression(false,false,false,false)},
        {"factory.articulation.02","Articulations sans CC","Articulations without CC",PresetCategory::Articulation,expression(true,false,false,false)},
        {"factory.articulation.03","Expression CC11","CC11 expression",PresetCategory::Articulation,expression(true,true,true,false)},
        {"factory.articulation.04","Expression CC1 + CC11","CC1 + CC11 expression",PresetCategory::Articulation,expression(true,true,true,true)}
    };return p;
}
const char* categoryName(PresetCategory c,bool fr) noexcept{
    static constexpr const char* names[][2]={{"Cinématique","Cinematic"},{"Chambre","Chamber"},{"Épique","Epic"},{"Hybride","Hybrid"},{"Articulations","Articulations"},{"Racks","Racks"},{"Utilisateur","User"}};
    size_t i=size_t(c);return i<size_t(PresetCategory::Count)?names[i][fr?0:1]:"—";
}
bool validPreset(const PresetConfig& p) noexcept{
    if(!p.scope||(p.scope&~uint8_t(presetMusical|PresetRack))||int(p.settings.style)<0||int(p.settings.style)>3||!percent(p.settings.intensity)||!percent(p.settings.density)||!percent(p.settings.variation))return false;
    auto& perf=p.performance;if(int(perf.profile)<0||int(perf.profile)>2||perf.seed<1||perf.seed>1000000)return false;
    for(auto r:perf.role)if(!percent(r.dynamics)||!percent(r.timing)||!percent(r.phrasing))return false;
    ArticulationSettings tmp;
    for(size_t r=0;r<roles.size();++r)for(size_t a=0;a<articulationCount;++a){int pitch=p.articulation.keys[r][a];if(pitch==-1)continue;if(!setKeyswitch(tmp,r,Articulation(a),pitch))return false;}
    return true;
}
std::vector<uint8_t> encodePreset(const PresetConfig& p){
    if(!validPreset(p))return {};
    std::vector<uint8_t> b{'M','P','R',1,p.scope,uint8_t(p.settings.style),uint8_t(p.settings.intensity),uint8_t(p.settings.density),uint8_t(p.settings.variation),uint8_t(p.professional),uint8_t(p.articulation.enabled),uint8_t(p.articulation.expression),uint8_t(p.performance.enabled),uint8_t(p.performance.modulation),uint8_t(p.performance.profile)};
    for(int i=0;i<4;++i)b.push_back(uint8_t(p.performance.seed>>(8*i)));
    for(auto row:p.articulation.keys)for(int k:row)b.push_back(uint8_t(k+1));
    for(auto r:p.performance.role){b.push_back(uint8_t(r.dynamics));b.push_back(uint8_t(r.timing));b.push_back(uint8_t(r.phrasing));}
    return b;
}
bool decodePreset(const void* ptr,size_t size,PresetConfig& output) noexcept{
    constexpr size_t length=19+roles.size()*articulationCount+roles.size()*3;
    if(!ptr||size!=length)return false;
    auto b=static_cast<const uint8_t*>(ptr);if(b[0]!='M'||b[1]!='P'||b[2]!='R'||b[3]!=1)return false;
    for(int i=9;i<=13;++i)if(b[i]>1)return false;
    PresetConfig p;p.scope=b[4];p.settings={Style(b[5]),b[6],b[7],b[8]};p.professional=b[9]!=0;p.articulation.enabled=b[10]!=0;p.articulation.expression=b[11]!=0;p.performance.enabled=b[12]!=0;p.performance.modulation=b[13]!=0;p.performance.profile=PerformanceProfile(b[14]);
    p.performance.seed=0;for(int i=0;i<4;++i)p.performance.seed|=uint32_t(b[15+i])<<(8*i);
    size_t k=19;for(auto& row:p.articulation.keys)for(auto& pitch:row)pitch=int(b[k++])-1;
    for(auto& row:p.performance.role){row={b[k],b[k+1],b[k+2]};k+=3;}
    if(!validPreset(p))return false;
    output=p;return true;
}
void mergePreset(PresetConfig& d,const PresetConfig& p) noexcept{
    if(!validPreset(p))return;
    if(p.scope&PresetOrchestration){d.settings=p.settings;d.professional=p.professional;}
    if(p.scope&PresetArticulation){d.articulation.enabled=p.articulation.enabled;d.articulation.expression=p.articulation.expression;}
    if(p.scope&PresetKeys)d.articulation.keys=p.articulation.keys;
    if(p.scope&PresetExpression)d.performance=p.performance;
}
}
