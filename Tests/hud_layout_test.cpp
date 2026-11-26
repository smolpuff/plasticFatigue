#include "Game/GameHUDLayout.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
bool Overlap(HUDRect A,HUDRect B){return A.X<B.X+B.W&&B.X<A.X+A.W&&A.Y<B.Y+B.H&&B.Y<A.Y+A.H;}
int main(){for(auto Size:{std::pair{640,480},std::pair{1280,720},std::pair{1920,1080},std::pair{2560,1440},std::pair{3840,2160}}){GameHUDLayout L(float(Size.first),float(Size.second));CHECK(L.Map().X>L.SideX&&L.Map().X+L.Map().W<L.Width);CHECK(!Overlap(L.Map(),L.Portrait()));for(int I=0;I<4;++I)for(int J=I+1;J<4;++J)CHECK(!Overlap(L.Order(I),L.Order(J)));for(int Count:{1,8,17,24,51,153}){int Seen=0;for(int Page=0;Page<=(Count-1)/L.Slots();++Page)for(int I=Page*L.Slots();I<std::min(Count,(Page+1)*L.Slots());++I){const auto R=L.Command(I,Count,Page);CHECK(R.W>0&&R.H>0&&R.X>=L.SideX&&R.X+R.W<L.Width&&R.Y+R.H<L.Page(0).Y);CHECK(L.BlocksWorld(R.X+R.W*.5f,R.Y+R.H*.5f));for(int J=I+1;J<std::min(Count,(Page+1)*L.Slots());++J)CHECK(!Overlap(R,L.Command(J,Count,Page)));++Seen;}CHECK(Seen==Count);}CHECK(!L.BlocksWorld(L.SideX*.5f,L.Height*.5f));CHECK(L.BlocksWorld(L.Width-1,L.Height*.5f));}std::puts("PASS HUD hit/draw layout across five resolutions, nonoverlapping commands, pagination completeness and world input shielding");}
