#include "UiLayout.h"
#include <algorithm>
namespace maestro::ui {
Rect inset(Rect r,int n){n=std::max(0,n);int dx=std::min(n,r.w/2),dy=std::min(n,r.h/2);return {r.x+dx,r.y+dy,r.w-2*dx,r.h-2*dy};}
Rect top(Rect& r,int h){h=std::clamp(h,0,r.h);Rect b{r.x,r.y,r.w,h};r.y+=h;r.h-=h;return b;}
Rect bottom(Rect& r,int h){h=std::clamp(h,0,r.h);Rect b{r.x,r.bottom()-h,r.w,h};r.h-=h;return b;}
Rect left(Rect& r,int w){w=std::clamp(w,0,r.w);Rect b{r.x,r.y,w,r.h};r.x+=w;r.w-=w;return b;}
Rect right(Rect& r,int w){w=std::clamp(w,0,r.w);Rect b{r.right()-w,r.y,w,r.h};r.w-=w;return b;}
MainLayout mainLayout(int width,int height,bool showInspector,bool standalone){
    MainLayout l;Rect area=inset({0,0,std::max(0,width),std::max(0,height)},10);
    l.header=top(area,54);auto h=inset(l.header,3);
    l.fullScreen=standalone?inset(right(h,84),3):Rect{};l.language=inset(right(h,52),3);
    l.exportMidi=inset(right(h,108),3);l.importMidi=inset(right(h,108),3);l.demo=inset(right(h,66),3);
    l.brand=left(h,std::min(215,h.w));l.source=h;
    top(area,5);l.navigation=top(area,38);auto nav=l.navigation;
    for(std::size_t i=0;i<l.tabs.size();++i)l.tabs[i]=inset(left(nav,nav.w/int(l.tabs.size()-i)),2);
    top(area,6);l.footer=bottom(area,34);bottom(area,6);auto foot=inset(l.footer,2);
    l.play=inset(left(foot,88),2);l.stop=inset(left(foot,70),2);l.transport=inset(left(foot,std::min(185,foot.w/3)),2);l.status=inset(foot,2);
    l.workspace=area;
    if(showInspector){l.inspector=left(area,width>=1200?240:205);left(area,7);auto a=inset(l.inspector,12);top(a,30);
        l.inspectorControls[0]=top(a,22);l.inspectorControls[1]=inset(top(a,33),1);top(a,10);
        l.inspectorControls[2]=inset(top(a,33),1);top(a,8);
        for(int i=0;i<3;++i){l.inspectorControls[std::size_t(3+2*i)]=top(a,23);l.inspectorControls[std::size_t(4+2*i)]=inset(top(a,32),1);top(a,6);}
        top(a,8);l.inspectorControls[9]=inset(top(a,39),1);
    }
    l.content=area;auto c=inset(area,7);l.title=top(c,30);top(c,3);l.body=c;return l;
}
PianoLayout pianoLayout(int width,int height){
    PianoLayout p;auto a=inset({0,0,std::max(0,width),std::max(0,height)},3);
    auto row=top(a,31);constexpr int row1[]{117,96,72,76,76,86};for(std::size_t i=0;i<6;++i)p.controls[i]=inset(left(row,row1[i]),2);
    row=top(a,31);constexpr int row2[]{119,80,119,94,96};for(std::size_t i=0;i<5;++i)p.controls[i+6]=inset(left(row,row2[i]),2);
    row=top(a,31);p.controls[11]=inset(left(row,77),2);p.controls[12]=inset(left(row,91),2);p.controls[13]=inset(left(row,95),2);
    p.controls[14]=inset(left(row,std::max(70,row.w/2)),2);p.controls[15]=inset(left(row,96),2);p.controls[16]=inset(row,2);
    p.message=bottom(a,24);auto cc=bottom(a,78);p.ccLabel=left(cc,52);p.cc=inset(cc,1);bottom(a,4);
    auto ruler=top(a,22);left(ruler,52);p.ruler=ruler;p.keys=left(a,52);p.roll=inset(a,1);p.controls[17]={};return p;
}
RackLayout rackLayout(int width,int height){
    RackLayout p;auto a=inset({0,0,std::max(0,width),std::max(0,height)},3);
    p.header=top(a,32);p.status=top(a,23);p.search=top(a,32);p.actions=top(a,32);p.mix=top(a,32);top(a,5);
    p.table=a;top(a,23);
    for(std::size_t i=0;i<p.rows.size();++i){p.rows[i]=top(a,a.h/int(p.rows.size()-i));auto r=p.rows[i];p.solo[i]=inset(right(r,36),3);p.mute[i]=inset(right(r,36),3);}
    return p;
}
}
