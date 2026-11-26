#include "Game/DevelopmentScenario.h"
#include "Game/MatchSession.h"
#include <cstdio>
#include <cstdlib>
#include <source_location>
using namespace FatigueGame;
using FatigueMatch::Layer;using FatigueMatch::Kind;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
MatchState Fixture(){GridNavigation G;G.Width=80;G.Cell=300;G.Minimum=-12000;G.Blocked.resize(6400);G.Occluded.resize(6400);auto M=DevelopmentScenario(true);CHECK(M.EnableDevelopmentBattle(G));CHECK(M.EnableLayerWorld());CHECK(M.TerrainState().Valid());return M;}
bool Command(MatchSession& S,uint32_t Id,Order Action,int X=0,int Y=0,uint32_t Target=0){return S.Submit({S.Tick()+1,S.State().NextSequence(0),0,Id,Action,X,Y,Target})==Result::Accepted;}
template<class P> void Until(MatchSession& S,P Predicate,int Limit=2400,std::source_location Call=std::source_location::current()){for(int I=0;I<Limit&&!Predicate();++I)S.Step();if(!Predicate()){std::fprintf(stderr,"predicate line %u, transfers %llu failed %llu\n",Call.line(),(unsigned long long)S.State().TerrainState().Transfers,(unsigned long long)S.State().TerrainState().FailedTransfers);for(const auto& P:S.Positions().Entities())std::fprintf(stderr,"entity %u layer %d xy %d %d moving %d route %zu\n",P.Id,int(P.Battlefield),P.X,P.Y,P.Moving,S.Find(P.Id)->Route.size());for(const auto& Pair:S.State().TerrainState().Work){const auto& J=Pair.second;std::fprintf(stderr,"job %u kind %d cell %d front %d remaining %u stall %u started %d\n",J.Entity,J.Kind,J.Cell,J.Front,J.Remaining,J.Stall,J.Started);}}CHECK(Predicate());}
void RoundTrip(MatchSession& S){const auto Bytes=S.Save();MatchSession T;CHECK(T.Load(Bytes));CHECK(T.Save()==Bytes);CHECK(T.CheckReplay());CHECK(S.CheckReplay());}
int main(){
 {MatchSession S;S.Begin(Fixture());CHECK(S.Objects().size()==12);CHECK(S.State().TerrainState().At(Layer::Underground,2200,2200)==Ground::Rock);CHECK(!Command(S,1,Order::Travel,0,0,1));CHECK(!Command(S,8,Order::Dig,9000,3000));
  CHECK(Command(S,8,Order::Dig,2200,2200));CHECK(Command(S,5,Order::Move,4000,-3000));CHECK(Command(S,6,Order::Travel,0));S.Step();RoundTrip(S);
  Until(S,[&]{return S.State().TerrainState().At(Layer::Underground,2200,2200)==Ground::Open&&S.Positions().Find(6)->Battlefield==Layer::Surface;});
  CHECK(S.State().TerrainState().Excavations>0);CHECK(S.Positions().Find(6)->X==0&&S.Positions().Find(6)->Y==0);CHECK(S.Positions().Find(5)->X>1000);RoundTrip(S);
  CHECK(Command(S,5,Order::Travel,0,0,2));Until(S,[&]{return S.Positions().Find(5)->Battlefield==Layer::Surface;});CHECK(!S.State().TerrainState().InTransit(5));RoundTrip(S);
  CHECK(Command(S,5,Order::Travel,0,0,1));Until(S,[&]{return S.Positions().Find(5)->Battlefield==Layer::Underground;});RoundTrip(S);
 }
 {MatchSession S;S.Begin(Fixture());CHECK(Command(S,1,Order::Travel,0,0,3));Until(S,[&]{return S.State().TerrainState().InTransit(1);});RoundTrip(S);
  CHECK(!Command(S,1,Order::Target,0,0,4));CHECK(Command(S,1,Order::Stop));S.Step();CHECK(S.Positions().Find(1)->Battlefield==Layer::Surface&&!S.State().TerrainState().InTransit(1));
  CHECK(Command(S,1,Order::Travel,0,0,3));Until(S,[&]{return S.Positions().Find(1)->Battlefield==Layer::Orbit;});CHECK(!Command(S,1,Order::Target,0,0,4));
  CHECK(Command(S,12,Order::PassageMode,2));CHECK(Command(S,11,Order::PassageMode,2));S.Step();CHECK(Command(S,1,Order::Travel,0,0,4));Until(S,[&]{return S.Positions().Find(1)->Battlefield==Layer::Surface;});RoundTrip(S);
  const auto Third=S.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("COutpost"),4500,4500,0);CHECK(Third>12);
  CHECK(Command(S,11,Order::PassageMode,2));CHECK(Command(S,Third,Order::PassageMode,2));CHECK(Command(S,Third,Order::Primary));S.Step();CHECK(Command(S,1,Order::Travel,0,0,3));Until(S,[&]{return S.State().TerrainState().Transfers>=3;});CHECK(std::hypot(double(S.Positions().Find(1)->X-4500),double(S.Positions().Find(1)->Y-4500))<1500);RoundTrip(S);
 }
 {MatchSession S;S.Begin(Fixture());CHECK(Command(S,8,Order::Dig,2200,2200));S.Step();CHECK(Command(S,8,Order::Stop));S.Step();CHECK(S.State().TerrainState().Work.empty());
  CHECK(Command(S,6,Order::Travel,0));Until(S,[&]{return S.State().TerrainState().InTransit(6);});CHECK(Command(S,6,Order::Move,1000,1000));S.Step();CHECK(!S.State().TerrainState().InTransit(6)&&S.Positions().Find(6)->Battlefield==Layer::Orbit);RoundTrip(S);
 }
 {MatchSession S;S.Begin(Fixture());const auto Enemy=S.Spawn(1,0,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),4000,-3000,30);CHECK(Enemy>12);
  CHECK(S.Submit({S.Tick()+1,S.State().NextSequence(1),1,Enemy,Order::Travel,0,0,2})==Result::Accepted);Until(S,[&]{return S.State().TerrainState().InTransit(Enemy);});RoundTrip(S);
  for(int Case=0;Case<3;++Case){auto Good=S.State(),Bad=Good;auto& J=const_cast<LayerWorld&>(Bad.TerrainState()).Work.at(Enemy);if(Case==0)J.To=2;if(Case==1)J.Destination=12;if(Case==2)J.Arrival.X+=300;const auto Before=Good.Save();CHECK(!Good.Load(Bad.Save())&&Good.Save()==Before);}
  Until(S,[&]{return S.Positions().Find(Enemy)->Battlefield==Layer::Surface;});RoundTrip(S);
 }
 {MatchSession S;S.Begin(Fixture());const auto Pad=S.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("COutpost"),0,6000,0);CHECK(Pad>12);const auto Link=S.State().TerrainState().Links.back().Id;
  CHECK(Command(S,1,Order::Travel,0,0,Link));Until(S,[&]{return S.State().TerrainState().FailedTransfers==1;});CHECK(S.Positions().Find(1)->Battlefield==Layer::Surface);RoundTrip(S);
  CHECK(Command(S,5,Order::Travel,0,0,2));Until(S,[&]{return S.Positions().Find(5)->Battlefield==Layer::Surface;});CHECK(Command(S,5,Order::Travel,0,0,Link));Until(S,[&]{return S.Positions().Find(5)->Battlefield==Layer::Orbit;});CHECK(S.State().TerrainState().At(Layer::Orbit,S.Positions().Find(5)->X,S.Positions().Find(5)->Y)==Ground::Void);
  CHECK(Command(S,5,Order::Move,1000,7000));for(int I=0;I<180;++I)S.Step();CHECK(std::abs(S.Positions().Find(5)->X-1000)<30&&std::abs(S.Positions().Find(5)->Y-7000)<30);RoundTrip(S);
 }
 // Checksum-valid but semantically invalid terrain/jobs must be rejected transactionally.
 {auto Good=Fixture();const auto Bytes=Good.Save();for(int Case=0;Case<5;++Case){auto Bad=Good;auto& W=const_cast<LayerWorld&>(Bad.TerrainState());if(Case==0)W.Tiles[1][0]=Ground::Asteroid;if(Case==1)W.Grids[2].Blocked[0]^=1;if(Case==2)W.Primary[1]=11;if(Case==3){LayerWork J;J.Entity=999;J.Cell=1;W.Work[999]=J;}if(Case==4)W.Links[0].Destination=12;CHECK(!Good.Load(Bad.Save()));CHECK(Good.Save()==Bytes);}}
 // A projectile cannot damage a unit after that target leaves the battlefield.
 {CombatSample::World W;W.CommandTargets={1,-1,-1,-1};for(int I=0;I<90&&W.Projectiles.empty();++I)W.Step();CHECK(!W.Projectiles.empty());W.Layers[1]=2;const auto Health=W.Fighters[1].Health;for(int I=0;I<120;++I)W.Step();CHECK(W.Fighters[1].Health==Health);}
 std::puts("PASS layer terrain, excavation, offscreen movement, elevator/air/outpost travel, cancellation, primary outpost, save/replay, invalid state and combat isolation; native parity UNVERIFIED");
}
