#pragma once
#include "PartCatalog.h"
#include "StateCodec.h"
#include "../MatchWorld.h"
#include <map>
#include <set>
#include <vector>
#include <array>
#include <algorithm>
#include <cmath>
namespace FatigueGame {
// DOCUMENTED_MANUAL: explicit part manufacture, Hover Truck salvage delivery
// to assembly bay, selected foreign-part research unlocks reproduction.
// INFERRED: initial recipes, cargo reach/capacity, production/research scheduler.
struct Workshop {
 struct Recipe {uint32_t Type=0;uint8_t Slot=0;bool operator==(const Recipe&)const=default;bool operator<(const Recipe& R)const{return Type!=R.Type?Type<R.Type:Slot<R.Slot;}};
 struct Component {uint32_t Id=0;Recipe Part;uint8_t Owner=0,Layer=0;int X=0,Y=0;float Health=0;uint32_t Carrier=0,Bay=0,SourceUnit=0;uint8_t SourcePart=0;};
 struct Work {std::vector<Recipe> Queue;float Paid=0,Progress=0;};
 struct Job {uint8_t Kind=0;uint32_t Target=0;}; // pickup, deliver
 uint32_t NextId=1;std::map<uint32_t,Component> Parts;std::map<uint32_t,Work> Factories,Research;
 std::map<uint32_t,Job> Jobs;std::array<std::set<Recipe>,8> Known;
 bool Knows(uint8_t Owner,uint8_t NativeSlot,Recipe R)const{return Owner<8&&PartCatalog::Valid(R.Type,R.Slot)&&((PartCatalog::Starter(R.Type,NativeSlot)&&R.Slot==NativeSlot)||Known[Owner].contains(R));}
 const Component* Cargo(uint32_t Truck)const{for(const auto& P:Parts)if(P.second.Carrier==Truck)return &P.second;return nullptr;}
 const Component* Find(uint32_t Id)const{auto I=Parts.find(Id);return I==Parts.end()?nullptr:&I->second;}
 uint32_t Add(Recipe R,uint8_t Owner,uint8_t Layer,int X,int Y){const auto* D=EntityTypeCatalog::Parameters(R.Type,R.Slot);if(!PartCatalog::Valid(R.Type,R.Slot)||Owner>8||Layer>2||NextId>=1000000||Parts.size()>=16384)return 0;const auto Id=NextId++;Parts.emplace(Id,Component{Id,R,Owner,Layer,X,Y,D->MaximumHealth,0,0});return Id;}
 static bool Finite(float V,float Max=1.e9f){return std::isfinite(V)&&V>=0&&V<=Max;}
 static void RecipeWrite(StateWriter& W,Recipe R){W.Put(R.Type,4);W.Put(R.Slot,1);}
 static Recipe RecipeRead(StateReader& R){Recipe P{uint32_t(R.Get(4)),uint8_t(R.Get(1))};if(!PartCatalog::Valid(P.Type,P.Slot))R.Valid=false;return P;}
 static void WorkWrite(StateWriter& W,const std::map<uint32_t,Work>& Items){W.Put(Items.size(),4);for(const auto& P:Items){W.Put(P.first,4);W.Float(P.second.Paid);W.Float(P.second.Progress);W.Put(P.second.Queue.size(),4);for(auto Q:P.second.Queue)RecipeWrite(W,Q);}}
 static bool WorkRead(StateReader& R,std::map<uint32_t,Work>& Items){auto N=R.Get(4);if(N>16384)return false;uint32_t Prev=0;for(uint64_t I=0;I<N;++I){uint32_t Id=uint32_t(R.Get(4));Work W;W.Paid=R.Float();W.Progress=R.Float();const auto Count=R.Get(4);if(Id<=Prev||!Finite(W.Paid)||!Finite(W.Progress,1)||Count>512)return false;for(uint64_t J=0;J<Count;++J){auto P=RecipeRead(R);if(std::count(W.Queue.begin(),W.Queue.end(),P)>=10)return false;W.Queue.push_back(P);}if(W.Queue.empty()&&(W.Paid||W.Progress))return false;Prev=Id;Items.emplace(Id,std::move(W));}return R.Valid;}
 void Write(StateWriter& W)const{W.Put(NextId,4);W.Put(Parts.size(),4);for(const auto& P:Parts){const auto& C=P.second;W.Put(C.Id,4);RecipeWrite(W,C.Part);W.Put(C.Owner,1);W.Put(C.Layer,1);W.Put(uint32_t(C.X),4);W.Put(uint32_t(C.Y),4);W.Float(C.Health);W.Put(C.Carrier,4);W.Put(C.Bay,4);W.Put(C.SourceUnit,4);W.Put(C.SourcePart,1);}WorkWrite(W,Factories);WorkWrite(W,Research);W.Put(Jobs.size(),4);for(const auto& J:Jobs){W.Put(J.first,4);W.Put(J.second.Kind,1);W.Put(J.second.Target,4);}for(const auto& K:Known){W.Put(K.size(),4);for(auto P:K)RecipeWrite(W,P);}}
 bool Read(StateReader& R,bool SalvageFields=true){NextId=uint32_t(R.Get(4));auto N=R.Get(4);if(!NextId||NextId>1000000||N>16384)return false;uint32_t Prev=0;std::set<uint32_t> Carriers;for(uint64_t I=0;I<N;++I){Component C;C.Id=uint32_t(R.Get(4));C.Part=RecipeRead(R);C.Owner=uint8_t(R.Get(1));C.Layer=uint8_t(R.Get(1));C.X=R.Signed();C.Y=R.Signed();C.Health=R.Float();C.Carrier=uint32_t(R.Get(4));C.Bay=uint32_t(R.Get(4));if(SalvageFields){C.SourceUnit=uint32_t(R.Get(4));C.SourcePart=uint8_t(R.Get(1));if(C.SourcePart>2||(!C.SourceUnit&&C.SourcePart))return false;}const auto* D=EntityTypeCatalog::Parameters(C.Part.Type,C.Part.Slot);if(C.Id<=Prev||C.Id>=NextId||C.Owner>8||C.Layer>2||std::abs(int64_t(C.X))>100000||std::abs(int64_t(C.Y))>100000||!D||!Finite(C.Health,D->MaximumHealth)||C.Health<=0||(C.Carrier&&C.Bay)||(C.Carrier&&!Carriers.insert(C.Carrier).second))return false;Prev=C.Id;Parts.emplace(C.Id,C);}if(!WorkRead(R,Factories)||!WorkRead(R,Research))return false;N=R.Get(4);if(N>16384)return false;Prev=0;for(uint64_t I=0;I<N;++I){uint32_t Id=uint32_t(R.Get(4));Job J{uint8_t(R.Get(1)),uint32_t(R.Get(4))};if(Id<=Prev||J.Kind>1||!J.Target)return false;Prev=Id;Jobs.emplace(Id,J);}for(auto& K:Known){N=R.Get(4);if(N>PartCatalog::Count()*3)return false;Recipe Previous;bool First=true;for(uint64_t I=0;I<N;++I){auto P=RecipeRead(R);if(!First&&!(Previous<P))return false;First=false;Previous=P;K.insert(P);}}return R.Valid;}
};
}
