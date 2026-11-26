#pragma once
#include <algorithm>
namespace FatigueGame {
struct HUDRect {float X=0,Y=0,W=0,H=0;bool Contains(float PX,float PY)const{return PX>=X&&PY>=Y&&PX<X+W&&PY<Y+H;}};
// MF's vertical map/portrait/options arrangement, scaled as one instrument panel.
// Shared drawing and hit geometry prevents invisible/overlapping command regions.
struct GameHUDLayout {
 float Width,Height,S,SideX,SideW;
 static constexpr int CommandsPerPage=24;
 GameHUDLayout(float W,float H):Width(std::max(640.f,W)),Height(std::max(480.f,H)),S(std::clamp(std::min(Width/1440.f,Height/900.f),.65f,1.35f)),SideX(Width-300*S),SideW(300*S){}
 HUDRect Sidebar()const{return {SideX,0,SideW,Height};}
 HUDRect Resources()const{return {0,0,SideX,40*S};}
 HUDRect Info()const{return {0,Height-32*S,SideX,32*S};}
 HUDRect Map()const{return {SideX+44*S,56*S,244*S,244*S};}
 HUDRect Layer(int I)const{return {SideX+10*S,(56+I*46)*S,28*S,40*S};}
 HUDRect Portrait()const{return {SideX+12*S,312*S,276*S,148*S};}
 HUDRect Order(int I)const{return {SideX+(12+I*71)*S,472*S,63*S,34*S};}
 int Slots()const{return 3*std::clamp(int((Height-610*S)/(30*S)),1,8);}
 HUDRect Command(int Index,int Count,int Page=0)const{const int Local=Index-Page*Slots();const int Rows=std::max(1,(std::min(Slots(),Count-Page*Slots())+2)/3);const float Cell=std::min(44*S,(Height-610*S)/Rows);if(Local<0||Local>=Slots())return {-1000,-1000,0,0};return {SideX+(12+(Local%3)*94)*S,540*S+(Local/3)*Cell,88*S,std::max(20*S,Cell-5*S)};}
 HUDRect Page(int I)const{return {SideX+(12+I*142)*S,Height-58*S,134*S,24*S};}
 HUDRect Global(int I)const{return {SideX+(12+I*55)*S,24*S,51*S,20*S};}
 bool BlocksWorld(float X,float Y)const{return Sidebar().Contains(X,Y)||Resources().Contains(X,Y)||Info().Contains(X,Y);}
};
}
