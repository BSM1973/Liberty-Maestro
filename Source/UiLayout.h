#pragma once
#include <array>
#include <cstddef>
namespace maestro::ui {
struct Rect {int x=0,y=0,w=0,h=0;int right()const{return x+w;}int bottom()const{return y+h;}bool contains(Rect b)const{return b.x>=x&&b.y>=y&&b.right()<=right()&&b.bottom()<=bottom();}bool overlaps(Rect b)const{return w>0&&h>0&&b.w>0&&b.h>0&&x<b.right()&&right()>b.x&&y<b.bottom()&&bottom()>b.y;}};
Rect inset(Rect,int n);
Rect top(Rect&,int h);Rect bottom(Rect&,int h);Rect left(Rect&,int w);Rect right(Rect&,int w);
struct MainLayout {
    Rect header,brand,source,language,fullScreen,importMidi,demo,exportMidi;
    Rect navigation,workspace,inspector,content,title,body,footer,play,stop,transport,status;
    std::array<Rect,9> tabs{};
    std::array<Rect,10> inspectorControls{};
};
MainLayout mainLayout(int width,int height,bool inspector,bool standalone);
struct PianoLayout {std::array<Rect,18> controls{};Rect ruler,keys,roll,ccLabel,cc,message;};
PianoLayout pianoLayout(int width,int height);
struct RackLayout {Rect header,search,actions,mix,status,table;std::array<Rect,7> rows{},mute{},solo{};};
RackLayout rackLayout(int width,int height);
}
