#pragma once
#include "StateCodec.h"
#include "NativeGameData.h"
#include "BuildingCatalog.h"
#include "../MatchWorld.h"
#include <map>
#include <vector>
#include <array>
#include <cmath>
namespace FatigueGame {
// DOCUMENTED_MANUAL: 40 workers/farm, 15/core, 2050 MJ/core, raze .5/1,
// lava depletion/regeneration, direct deposit, solar inactive underground, queue 10/type.
// INFERRED development tuning below; not verified original rates/capacities/algorithms.
struct BaseSystems {
 struct Deposit{uint32_t Id=0;FatigueMatch::Layer Layer=FatigueMatch::Layer::Surface;int X=0,Y=0;float Stock=0,Capacity=0;};
 struct Facility{bool Applied=false,Evacuated=false;float Frozen=0,ThawDebt=0;};
 struct Job{uint8_t Kind=0;uint32_t Target=0;}; // 0 harvest, 1 raze, 2 field repair, 3 return-to-hangar repair
 struct Factory{std::vector<uint32_t> Queue;float Paid=0,Progress=0;bool Rally=false;int X=0,Y=0;};
 bool Enabled=false,Prebuild=false;std::vector<Deposit> Deposits;std::map<uint32_t,Facility> Facilities;std::map<uint32_t,Job> Jobs;std::map<uint32_t,Factory> Factories;std::map<uint32_t,float> RepairDebt;
 static constexpr float BankStorage=1000,SurfaceHarvest=20,UndergroundHarvest=40,SurfaceRegen=1,UndergroundRegen=2,SurfaceSolar=1,OrbitSolar=2,ThawSeconds=2;
 static float Storage(uint32_t T){return T==SymbolId("CEnergyBank")?BankStorage:T==SymbolId("CMatterConverter")?2050.f:0;}
 static float Workers(uint32_t T){return T==SymbolId("CCryoFarm")?40.f:T==SymbolId("CMatterConverter")?15.f:0;}
 static bool Buildable(uint32_t T){return T==SymbolId("CRailGun")||T==SymbolId("CPointDefenseSystem")||T==SymbolId("CMobileWall")||T==SymbolId("CImagingPole")||T==SymbolId("CAIFacility")||T==SymbolId("CCryoFarm")||T==SymbolId("CMatterConverter")||T==SymbolId("CEnergyBank")||T==SymbolId("CSolarPanel")||T==SymbolId("CVehicleFactory")||T==SymbolId("CDataRelay")||T==SymbolId("COutpost")||T==SymbolId("CAircraftHanger")||T==SymbolId("CRobotPartFactory")||T==SymbolId("CRobotAssemblyBay")||T==SymbolId("CResearchFacility");}
 static std::vector<uint32_t> Production(uint32_t T){if(T==SymbolId("CVehicleFactory"))return {SymbolId("CHoverTruck"),SymbolId("CDrillTruck"),SymbolId("CMissileCar"),SymbolId("CMobileArtillery")};if(T==SymbolId("CAircraftHanger"))return {SymbolId("CHoverJet"),SymbolId("CHoverBomber")};return {};}
 static bool SupportsRally(uint32_t Type){
  return Type==SymbolId("CVehicleFactory")||Type==SymbolId("CAircraftHanger")||Type==SymbolId("CRobotAssemblyBay");
 }
 static bool Produces(uint32_t Factory,uint32_t Unit){const auto Items=Production(Factory);return std::find(Items.begin(),Items.end(),Unit)!=Items.end();}
 static bool AirOutput(uint32_t Type){return Type==SymbolId("CHoverJet")||Type==SymbolId("CHoverBomber");}
 const Deposit* FindDeposit(uint32_t Id)const{for(const auto& D:Deposits)if(D.Id==Id)return &D;return nullptr;}
 const Deposit* At(FatigueMatch::Layer L,int X,int Y)const{for(const auto& D:Deposits)if(D.Layer==L&&std::hypot(double(X-D.X),double(Y-D.Y))<450)return &D;return nullptr;}
 static bool Finite(float V,float Max=1.e9f){return std::isfinite(V)&&V>=0&&V<=Max;}
 void Write(StateWriter& W)const{W.Put(Enabled,1);if(!Enabled)return;W.Put(Prebuild,1);W.Put(Deposits.size(),4);for(const auto& D:Deposits){W.Put(D.Id,4);W.Put(uint8_t(D.Layer),1);W.Put(uint32_t(D.X),4);W.Put(uint32_t(D.Y),4);W.Float(D.Stock);W.Float(D.Capacity);}W.Put(Facilities.size(),4);for(const auto& P:Facilities){W.Put(P.first,4);W.Put(P.second.Applied,1);W.Put(P.second.Evacuated,1);W.Float(P.second.Frozen);W.Float(P.second.ThawDebt);}W.Put(Jobs.size(),4);for(const auto& P:Jobs){W.Put(P.first,4);W.Put(P.second.Kind,1);W.Put(P.second.Target,4);}W.Put(Factories.size(),4);for(const auto& P:Factories){W.Put(P.first,4);const auto& F=P.second;W.Float(F.Paid);W.Float(F.Progress);W.Put(F.Rally,1);W.Put(uint32_t(F.X),4);W.Put(uint32_t(F.Y),4);W.Put(F.Queue.size(),4);for(auto T:F.Queue)W.Put(T,4);}W.Put(RepairDebt.size(),4);for(const auto& P:RepairDebt){W.Put(P.first,4);W.Float(P.second);}}
 bool Read(StateReader& R,bool Extended=true){const auto On=R.Get(1);if(On>1)return false;Enabled=On!=0;if(!Enabled)return R.Valid;const auto Pre=R.Get(1);if(Pre>1)return false;Prebuild=Pre!=0;auto N=R.Get(4);if(N>4096)return false;uint32_t Prev=0;for(uint64_t I=0;I<N;++I){Deposit D;D.Id=uint32_t(R.Get(4));D.Layer=FatigueMatch::Layer(R.Get(1));D.X=R.Signed();D.Y=R.Signed();D.Stock=R.Float();D.Capacity=R.Float();if(D.Id<=Prev||uint8_t(D.Layer)>2||!Finite(D.Stock)||!Finite(D.Capacity)||D.Stock>D.Capacity||std::abs(int64_t(D.X))>100000||std::abs(int64_t(D.Y))>100000)return false;Prev=D.Id;Deposits.push_back(D);}N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){const uint32_t Id=uint32_t(R.Get(4));const auto Applied=R.Get(1),Evacuated=R.Get(1);Facility F;F.Applied=Applied!=0;F.Evacuated=Evacuated!=0;F.Frozen=R.Float();F.ThawDebt=R.Float();if(Id<=Prev||Applied>1||Evacuated>1||!Finite(F.Frozen,40)||!Finite(F.ThawDebt,2.1f))return false;Prev=Id;Facilities.emplace(Id,F);}N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){const uint32_t Id=uint32_t(R.Get(4));Job J;J.Kind=uint8_t(R.Get(1));J.Target=uint32_t(R.Get(4));if(Id<=Prev||J.Kind>3||!J.Target)return false;Prev=Id;Jobs.emplace(Id,J);}N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){const uint32_t Id=uint32_t(R.Get(4));Factory F;F.Paid=R.Float();F.Progress=R.Float();const auto Rally=R.Get(1);F.Rally=Rally!=0;F.X=R.Signed();F.Y=R.Signed();const auto Count=R.Get(4);if(Id<=Prev||Rally>1||Count>512||!Finite(F.Paid)||!Finite(F.Progress,1)||std::abs(int64_t(F.X))>100000||std::abs(int64_t(F.Y))>100000)return false;for(uint64_t K=0;K<Count;++K){const uint32_t T=uint32_t(R.Get(4));if(!EntityTypeCatalog::Find(T)||std::count(F.Queue.begin(),F.Queue.end(),T)>=10)return false;F.Queue.push_back(T);}if(F.Queue.empty()&&(F.Paid!=0||F.Progress!=0))return false;Prev=Id;Factories.emplace(Id,F);}if(Extended){N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));const float Debt=R.Float();if(Id<=Prev||!Finite(Debt,1000)||Jobs.find(Id)==Jobs.end()||Jobs.at(Id).Kind<2)return false;Prev=Id;RepairDebt.emplace(Id,Debt);}}return R.Valid;}
};
}
