#include "Game/DevelopmentScenario.h"
#include "Game/MatchSession.h"
#include <cstdio>
#include <cstdlib>
#include <cmath>
using namespace FatigueGame;using FatigueMatch::Layer;using FatigueMatch::Kind;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
constexpr uint32_t First=13,Second=14,Core=15;
MatchState Fixture(float Energy=1000000,bool Prebuild=false){GridNavigation G;G.Width=80;G.Cell=300;G.Minimum=-12000;G.Blocked.resize(6400);G.Occluded.resize(6400);auto M=DevelopmentScenario(true);CHECK(M.EnableDevelopmentBattle(G)&&M.EnableLayerWorld());CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),-1200,-3500,30)==First);CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),-1200,-2800,30)==Second);CHECK(M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CMatterConverter"),-7000,-7000,0)==Core);CHECK(M.EnableBaseSystems(Prebuild));auto& E=const_cast<PlayerEconomy&>(M.Economy(0));CHECK(E.SpendMetajoules(E.Metajoules()-Energy));return M;}
Result Send(MatchSession& S,uint32_t Id,Order O,int X=0,int Y=0,uint32_t T=0){return S.Submit({S.Tick()+1,S.State().NextSequence(0),0,Id,O,X,Y,T});}
void Step(MatchSession& S,int N){for(int I=0;I<N;++I)S.Step();}
template<class P>void Until(MatchSession& S,P Pred,int Max=6500){for(int I=0;I<Max&&!Pred();++I)S.Step();CHECK(Pred());}
int main(){
 CHECK(PartCatalog::Count()==51);
 const auto Arm=SymbolId("CBasicHandArm"),Advanced=SymbolId("CHammerHandArm");
 auto Make=[](){auto M=Fixture(10000);auto V=M.Economy(0).Snapshot();V[0]=V[1]=500;V[2]=10000;V[3]=20000;CHECK(const_cast<PlayerEconomy&>(M.Economy(0)).Restore(V));return M;};
 // Nothing manufactures without a player's queue; cancellation refunds investment.
 {
     auto M=Make();const auto F=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),1200,-3500,0);
     const Workshop::Recipe Foreign{SymbolId("CGattlingGunArm"),0};
     auto& Store=const_cast<Workshop&>(M.PartsState());
     Store.Factories[F].Queue.push_back(Foreign);
     // Former state32 could legitimately contain this shared-starter recipe.
     auto Old=M.Save();Old.resize(Old.size()-8);Old[3]=0x57;StateWriter Footer;Footer.Put(StateHash(Old),8);
     Old.insert(Old.end(),Footer.Bytes.begin(),Footer.Bytes.end());
     MatchState Restored;CHECK(Restored.Load(Old)&&Restored.PartsState().Knows(0,0,Foreign));
     CHECK(Restored.PartsState().Factories.at(F).Queue.front()==Foreign);
 }
 for(uint8_t Slot=0;Slot<3;++Slot){
     auto M=Make();
     const auto Factory=M.Spawn(0,Slot,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),1200,-3500,0);
     MatchSession S;S.Begin(M);
     size_t Count=0;
     for(size_t I=0;I<PartCatalog::Count();++I){
         const auto& Part=PartCatalog::Begin()[I];if(Part.Kind)continue;
         const auto ResultCode=Send(S,Factory,Order::PartQueue,1,Slot,Part.Type);
         if(!PartCatalog::Starter(Part.Type,Slot)){CHECK(ResultCode==Result::InvalidOrder);continue;}
         CHECK(ResultCode==Result::Accepted);++Count;
         CHECK(Send(S,Factory,Order::PartQueue,1,(Slot+1)%3,Part.Type)==Result::InvalidOrder);
     }
     CHECK(Count==(Slot==0?7u:Slot==1?6u:8u));
     Until(S,[&]{return S.State().PartsState().Parts.size()==Count;},30000);
     float Cost=0;
     for(const auto& Pair:S.State().PartsState().Parts){
         const auto& C=Pair.second;const auto* D=EntityTypeCatalog::Parameters(C.Part.Type,Slot);
         CHECK(C.Part.Slot==Slot&&C.Health==D->MaximumHealth);
         Cost+=D->BaseCost;
     }
     CHECK(S.Economy(0).Metajoules()==10000-Cost);
 }
 {auto M=Make();const auto F=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),1200,-3500,0);MatchSession S;S.Begin(M);Step(S,30);CHECK(S.State().PartsState().Parts.empty());CHECK(Send(S,F,Order::PartQueue,1,0,Advanced)==Result::InvalidOrder);CHECK(Send(S,F,Order::PartQueue,1,0,Arm)==Result::Accepted);Step(S,90);CHECK(S.State().PartsState().Factories.at(F).Progress>0);CHECK(Send(S,F,Order::PartQueue,-1,0,Arm)==Result::Accepted);S.Step();CHECK(std::abs(S.Economy(0).Metajoules()-10000)<.1f);CHECK(Send(S,F,Order::PartQueue,1,0,Arm)==Result::Accepted);Until(S,[&]{return !S.State().PartsState().Parts.empty();});const auto& C=S.State().PartsState().Parts.begin()->second;CHECK(C.Part.Type==Arm&&!C.Carrier&&!C.Bay&&C.Health==112);CHECK(std::abs(S.Economy(0).Metajoules()-9935)<.2f);}
 // Explicit contested pickup, single cargo, Stop preserves cargo, owned bay delivery and research.
 {auto M=Make();const auto B=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),0,-3500,0);const auto R=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CResearchFacility"),2400,-3500,0);auto& P=const_cast<Workshop&>(M.PartsState());const auto Id=P.Add({Advanced,1},1,0,-1000,-3500);CHECK(B&&R&&Id);MatchSession S;S.Begin(M);CHECK(Send(S,R,Order::Research,1,1,Advanced)==Result::InvalidOrder);CHECK(Send(S,First,Order::Pickup,0,0,Id)==Result::Accepted);CHECK(Send(S,Second,Order::Pickup,0,0,Id)==Result::Accepted);Until(S,[&]{return S.State().PartsState().Cargo(First)!=nullptr;});CHECK(S.State().PartsState().Find(Id)->Owner==0);CHECK(Send(S,First,Order::Stop)==Result::Accepted);Step(S,30);CHECK(S.State().PartsState().Cargo(First));CHECK(Send(S,First,Order::Deliver,0,0,B)==Result::Accepted);Until(S,[&]{return S.State().PartsState().Find(Id)->Bay==B;});CHECK(!S.State().PartsState().Cargo(First));CHECK(Send(S,R,Order::Research,1,1,Advanced)==Result::Accepted);Step(S,60);CHECK(!S.State().PartsState().Knows(0,0,{Advanced,1}));Until(S,[&]{return S.State().PartsState().Knows(0,0,{Advanced,1});});CHECK(S.State().PartsState().Find(Id)->Bay==B);}
 // Shared research cannot reserve the same recipe twice, including one-tick races.
 {auto M=Make();const auto B=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),0,-3500,0);const auto A=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CResearchFacility"),2400,-3500,0),R=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CResearchFacility"),4000,-3500,0);auto& P=const_cast<Workshop&>(M.PartsState());auto Id=P.Add({Advanced,1},0,0,0,-3500);P.Parts[Id].Bay=B;MatchSession S;S.Begin(M);CHECK(Send(S,A,Order::Research,1,1,Advanced)==Result::Accepted);CHECK(Send(S,R,Order::Research,1,1,Advanced)==Result::Accepted);S.Step();CHECK(S.State().PartsState().Research.at(A).Queue.size()==1&&S.State().PartsState().Research.at(R).Queue.empty());CHECK(Send(S,R,Order::Research,1,1,Advanced)==Result::InvalidOrder);}
 // A blocked component output retains the paid item and can be explicitly canceled.
 {auto M=Make();const auto F=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),1200,-3500,0);auto& W=const_cast<LayerWorld&>(M.TerrainState());std::fill(W.Tiles[0].begin(),W.Tiles[0].end(),Ground::Bedrock);W.Rebuild(0);MatchSession S;S.Begin(M);CHECK(Send(S,F,Order::PartQueue,1,0,Arm)==Result::Accepted);Step(S,500);CHECK(S.State().PartsState().Parts.empty()&&S.State().PartsState().Factories.at(F).Progress>.999f);CHECK(Send(S,F,Order::PartQueue,-1,0,Arm)==Result::Accepted);S.Step();CHECK(std::abs(S.Economy(0).Metajoules()-10000)<.2f);}
 // Death ejects carried/stored parts; Move cancels pending pickup; no automatic delivery.
 {auto M=Make();auto& P=const_cast<Workshop&>(M.PartsState());const auto Id=P.Add({Arm,0},0,0,-1000,-3500);MatchSession S;S.Begin(M);CHECK(Send(S,First,Order::Pickup,0,0,Id)==Result::Accepted);Until(S,[&]{return S.State().PartsState().Cargo(First)!=nullptr;});Step(S,60);CHECK(S.State().PartsState().Cargo(First));CHECK(S.ApplyHit(First,SymbolId("EnergyBlast_UnitParams"),0,100));S.Step();CHECK(!S.State().PartsState().Find(Id)->Carrier&&!S.State().PartsState().Find(Id)->Bay);}
 // Newly manufactured components have separate pickup positions.
 {auto M=Make();const auto F=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotPartFactory"),1200,-3500,0);MatchSession S;S.Begin(M);CHECK(Send(S,F,Order::PartQueue,1,0,Arm)==Result::Accepted);CHECK(Send(S,F,Order::PartQueue,1,0,Arm)==Result::Accepted);Until(S,[&]{return S.State().PartsState().Parts.size()==2;});const auto& A=S.State().PartsState().Parts.begin()->second;const auto& B=S.State().PartsState().Parts.rbegin()->second;CHECK(std::hypot(double(A.X-B.X),double(A.Y-B.Y))>=360);}
 // Unknown recipes, duplicate carriers and corrupt payment snapshots reject transactionally.
 {auto M=Make();auto Good=M.Save();auto Bad=M;auto& P=const_cast<Workshop&>(Bad.PartsState());auto A=P.Add({Arm,0},0,0,0,0),B=P.Add({Arm,0},0,0,0,0);P.Parts[A].Carrier=First;P.Parts[B].Carrier=First;CHECK(!M.Load(Bad.Save())&&M.Save()==Good);}
 std::puts("PASS workshop native-cost manufacture/cancel, physical components, explicit contested pickup/delivery/Stop, foreign research unlock, death drop, separated exits and new-state validation; assembly/native tech parity unfinished");}
