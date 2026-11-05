#pragma once
#include "MatchState.h"
namespace FatigueGame {
inline bool SeedDevelopmentHedoth(MatchState& M,bool Acceptance=false){
 const char* Names[]={"CAttackEnhancer","CDefenseEnhancer","CConstructionEnhancer"};
 const auto& G=M.Navigation().Inflated(430);
 for(int K=0;K<3;++K){const NavPoint Desired=Acceptance?NavPoint{-1800+K*1800,-4500}:NavPoint{6000,-7000+K*2200};bool Done=false;
 for(int Ring=0;Ring<12&&!Done;++Ring)for(int D=0;D<8&&!Done;++D){const int DX[]={1,1,0,-1,-1,-1,0,1},DY[]={0,1,1,1,0,-1,-1,-1};auto Q=G.Nearest({Desired.X+DX[D]*Ring*600,Desired.Y+DY[D]*Ring*600});if(!G.Free(Q.X,Q.Y)||Q.X-430<G.Minimum||Q.Y-430<G.Minimum||Q.X+430>=G.Minimum+G.Width*G.Cell||Q.Y+430>=G.Minimum+G.Width*G.Cell)continue;bool Clear=true;for(const auto& E:M.Positions().Entities())if(E.Battlefield==FatigueMatch::Layer::Surface&&!M.IsDead(E.Id)&&std::hypot(double(Q.X-E.X),double(Q.Y-E.Y))<430+M.FootprintForPlacement(E.Id)){Clear=false;break;}if(Clear){Done=M.SpawnHedoth(SymbolId(Names[K]),FatigueMatch::Layer::Surface,Q.X,Q.Y)!=0;}}
 if(!Done)return false;}
 if(Acceptance){auto& E=const_cast<PlayerEconomy&>(M.Economy(0));E.ChangeCapacity(100,10000);E.Thaw(100);E.IncreaseMetajoules(7000);auto Q=M.Navigation().Inflated(200).Nearest({-3000,-4500});if(!M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CDrillTruck"),Q.X,Q.Y,30))return false;const_cast<DevelopmentBattle&>(M.Battle()).World.Fighters[1].Held=true;}
 return true;
}
}
