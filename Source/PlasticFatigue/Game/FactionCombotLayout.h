#pragma once
#include "MatchState.h"
namespace FatigueGame {
// Additional prebuilt controllable development samples, not automated production
// or a claim of recovered faction-slot/stat mappings. Original units preserved.
inline bool SeedFactionCombots(MatchState& M){auto& E=const_cast<PlayerEconomy&>(M.Economy(0));E.ChangeCapacity(9,0);E.Thaw(9);for(uint8_t Style=1;Style<=3;++Style){const auto G=M.Navigation().Inflated(180);const auto* Enemy=M.Positions().Find(4);const NavPoint Desired{Enemy->X-1800,Enemy->Y+(int(Style)-2)*1600};bool Added=false;for(int Ring=0;Ring<12&&!Added;++Ring)for(int D=0;D<8&&!Added;++D){const int DX[]={1,1,0,-1,-1,-1,0,1},DY[]={0,1,1,1,0,-1,-1,-1};const auto Q=G.Nearest({Desired.X+DX[D]*Ring*600,Desired.Y+DY[D]*Ring*600});if(!G.Free(Q.X,Q.Y)||std::hypot(double(Q.X-Enemy->X),double(Q.Y-Enemy->Y))>2700||!G.Visible(Q,{Enemy->X,Enemy->Y})||!G.Visible(Q,{Q.X+1400,Q.Y+400}))continue;bool Clear=true;for(const auto& O:M.Positions().Entities())if(O.Battlefield==FatigueMatch::Layer::Surface&&!M.IsDead(O.Id)&&std::hypot(double(O.X-Q.X),double(O.Y-Q.Y))<750){Clear=false;break;}if(Clear)Added=M.AddDevelopmentCombot(Style,Q.X,Q.Y)!=0;}if(!Added)return false;}
 // Push the existing enemy force back without relocating friendly samples.
 auto& Space=const_cast<FatigueMatch::World&>(M.Positions());
 auto& Battle=const_cast<DevelopmentBattle&>(M.Battle());
 for(const auto& O:M.Objects())if(O.second.Native.Owner()==1){
  const auto* P=Space.Find(O.first);if(!P||P->Battlefield!=FatigueMatch::Layer::Surface)continue;
  const auto Q=M.Navigation().Inflated(M.IsBuilding(O.first)?430:180).Nearest({P->X+4500,P->Y});
  Space.SetPosition(O.first,Q.X,Q.Y);Space.SetGoal(O.first,Q.X,Q.Y,false);
  const int I=Battle.Index(O.first);if(I>=0)Battle.Spawns[I]=Q;
 }
 // Three more copies of the original red sample model, with missile arms.
 // No move or attack orders are issued.
 for(int Enemy=0;Enemy<3;++Enemy){
  const NavPoint Desired{Enemy==0?6700:8200,Enemy==2?1500:-1500};
  const auto G=M.Navigation().Inflated(180);bool Added=false;
  for(int Ring=0;Ring<12&&!Added;++Ring)for(int D=0;D<8&&!Added;++D){
   const int DX[]={1,1,0,-1,-1,-1,0,1},DY[]={0,1,1,1,0,-1,-1,-1};
   const auto Q=G.Nearest({Desired.X+DX[D]*Ring*600,Desired.Y+DY[D]*Ring*600});
   if(!G.Free(Q.X,Q.Y))continue;bool Clear=true;
   for(const auto& O:Space.Entities())if(O.Battlefield==FatigueMatch::Layer::Surface&&!M.IsDead(O.Id)&&std::hypot(double(O.X-Q.X),double(O.Y-Q.Y))<750){Clear=false;break;}
   if(Clear)Added=M.AddDevelopmentCombot(0,Q.X,Q.Y,1)!=0;
  }
  if(!Added)return false;
 }
 return true;
}
}
