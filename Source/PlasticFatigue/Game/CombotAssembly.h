#pragma once
#include "Workshop.h"
#include "../CombatSampleSim.h"
namespace FatigueGame {
// Manual PDF31-32: ordered Cryo Farm crew creation, selected crew and parts,
// torso+legs minimum; arms optional. Numeric crew/assembly settings INFERRED.
struct CombotAssembly {
 static constexpr float CrewCost=100,CrewSeconds=10,CrewPeople=3,AssemblySeconds=8;
 struct Crew {uint32_t Id=0,Unit=0;uint8_t Owner=0;bool Preexisting=false;};
 struct Training {uint32_t Count=0;float Progress=0,Paid=0;};
 struct Bay {std::array<uint32_t,4> Selected{};uint32_t Crew=0;float Progress=0;bool Running=false;};
 struct Unit {std::array<Workshop::Recipe,4> Parts{};uint32_t Crew=0;};
 uint32_t NextCrew=1;std::map<uint32_t,Crew> Crews;std::map<uint32_t,Training> Farms;std::map<uint32_t,Bay> Bays;std::map<uint32_t,Unit> Units;
 float Reserved(uint8_t Owner)const{size_t N=0;for(const auto& P:Crews)if(P.second.Owner==Owner&&!P.second.Preexisting)++N;return float(N)*CrewPeople;}
 bool CrewFree(uint32_t Id,uint8_t Owner,uint32_t ExceptBay=0)const{auto I=Crews.find(Id);if(I==Crews.end()||I->second.Owner!=Owner||I->second.Unit)return false;for(const auto& P:Bays)if(P.first!=ExceptBay&&P.second.Crew==Id)return false;return true;}
 void Write(StateWriter& W)const{W.Put(NextCrew,4);W.Put(Crews.size(),4);for(const auto& P:Crews){W.Put(P.first,4);W.Put(P.second.Owner,1);W.Put(P.second.Unit,4);W.Put(P.second.Preexisting,1);}W.Put(Farms.size(),4);for(const auto& P:Farms){W.Put(P.first,4);W.Put(P.second.Count,4);W.Float(P.second.Progress);W.Float(P.second.Paid);}W.Put(Bays.size(),4);for(const auto& P:Bays){W.Put(P.first,4);for(auto Id:P.second.Selected)W.Put(Id,4);W.Put(P.second.Crew,4);W.Float(P.second.Progress);W.Put(P.second.Running,1);}W.Put(Units.size(),4);for(const auto& P:Units){W.Put(P.first,4);W.Put(P.second.Crew,4);for(auto R:P.second.Parts){W.Put(R.Type,4);W.Put(R.Slot,1);}}}
 bool Read(StateReader& R,bool CrewFlags=true){NextCrew=uint32_t(R.Get(4));if(!NextCrew||NextCrew>1000000)return false;auto N=R.Get(4);if(N>10000)return false;uint32_t Prev=0;for(uint64_t I=0;I<N;++I){Crew C;C.Id=uint32_t(R.Get(4));C.Owner=uint8_t(R.Get(1));C.Unit=uint32_t(R.Get(4));if(CrewFlags){const auto Existing=R.Get(1);if(Existing>1)return false;C.Preexisting=Existing!=0;}if(C.Id<=Prev||C.Id>=NextCrew||C.Owner>=8)return false;Prev=C.Id;Crews.emplace(C.Id,C);}N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));Training T;T.Count=uint32_t(R.Get(4));T.Progress=R.Float();T.Paid=R.Float();if(Id<=Prev||T.Count>10||!Workshop::Finite(T.Progress,1)||!Workshop::Finite(T.Paid,CrewCost)||std::abs(T.Paid-CrewCost*T.Progress)>.05f||(!T.Count&&(T.Progress||T.Paid)))return false;Prev=Id;Farms.emplace(Id,T);}N=R.Get(4);if(N>16384)return false;Prev=0;std::set<uint32_t> Assigned;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));Bay B;std::set<uint32_t> Selected;for(auto& P:B.Selected){P=uint32_t(R.Get(4));if(P&&!Selected.insert(P).second)return false;}B.Crew=uint32_t(R.Get(4));B.Progress=R.Float();auto Running=R.Get(1);B.Running=Running!=0;if(Id<=Prev||Running>1||!Workshop::Finite(B.Progress,1)||(!B.Running&&B.Progress)||B.Crew&&!Assigned.insert(B.Crew).second)return false;Prev=Id;Bays.emplace(Id,B);}N=R.Get(4);if(N>CombatSample::MaxFighters)return false;Prev=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));Unit U;U.Crew=uint32_t(R.Get(4));for(auto& P:U.Parts){P.Type=uint32_t(R.Get(4));P.Slot=uint8_t(R.Get(1));if(P.Type&&!PartCatalog::Valid(P.Type,P.Slot))return false;if(!P.Type&&P.Slot)return false;}if(Id<=Prev||!U.Crew||!U.Parts[2].Type||!U.Parts[3].Type)return false;Prev=Id;Units.emplace(Id,U);}return R.Valid;}
};
}
