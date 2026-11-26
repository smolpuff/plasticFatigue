#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
using FatigueMatch::Kind;
using FatigueMatch::Layer;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint8_t Player,uint32_t Id,Order O,int X=0,int Y=0,uint32_t Target=0){return M.Submit({M.Tick()+1,M.NextSequence(Player),Player,Id,O,X,Y,Target});}
MatchState Scenario(){GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));const_cast<PlayerEconomy&>(M.Economy(0)).IncreaseMetajoules(5000);return M;}
uint32_t Spawn(MatchState& M,uint8_t Owner,const char* Name,int X,int Y){const auto T=SymbolId(Name);return M.Spawn(Owner,0,UnitCombat::Aircraft(T)?Kind::Aircraft:Kind::GroundVehicle,Layer::Surface,T,X,Y,UnitCombat::MovementSpeed(T));}
void Compare(MatchState& M,int Ticks){MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());for(int T=0;T<Ticks;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}}
int main(){
 CHECK(BaseSystems::Produces(SymbolId("CAircraftHanger"),SymbolId("CHoverBomber"))&&BaseSystems::Produces(SymbolId("CVehicleFactory"),SymbolId("CMissileCar"))&&BaseSystems::Produces(SymbolId("CVehicleFactory"),SymbolId("CMobileArtillery")));
 {
  auto M=Scenario();const auto H=Spawn(M,0,"CAircraftHanger",0,-3000);CHECK(H);CHECK(Send(M,0,H,Order::Queue,1,0,SymbolId("CHoverBomber"))==Result::Accepted);for(int T=0;T<60;++T)M.Step();CHECK(M.BaseState().Factories.at(H).Progress>0);
  CHECK(Send(M,0,H,Order::Queue,-1,0,SymbolId("CHoverBomber"))==Result::Accepted);M.Step();CHECK(M.BaseState().Factories.at(H).Queue.empty());
  CHECK(Send(M,0,H,Order::Queue,1,0,SymbolId("CHoverBomber"))==Result::Accepted);for(int T=0;T<4700;++T)M.Step();uint32_t Produced=0;for(const auto& E:M.Objects())if(E.second.Native.NativeType()==SymbolId("CHoverBomber"))Produced=E.first;
  CHECK(Produced&&M.Positions().Find(Produced)->Type==Kind::Aircraft&&M.Positions().Find(Produced)->Speed<UnitCombat::MovementSpeed(SymbolId("CHoverJet"))&&!M.Find(Produced)->Target&&M.BaseState().Jobs.empty());Compare(M,10);
 }
 for(const char* Name:{"CHoverJet","CHoverBomber","CMissileCar","CMobileArtillery","CHoverTruck"}){
  auto M=Scenario();const auto A=Spawn(M,0,Name,0,0),B=Spawn(M,1,"CHoverTruck",1000,0);CHECK(A&&B);for(int T=0;T<30;++T)M.Step();CHECK(!M.Find(A)->Target&&M.UnitCombatState().Shooters.at(A).Shots==0);
  CHECK(Send(M,1,A,Order::Target,0,0,B)==Result::Ownership);CHECK(Send(M,0,A,Order::Target,0,0,B)==Result::Accepted);const auto HP=M.Find(B)->Native.HealthState().Health;
  Compare(M,20); // Includes pending commands and projectiles.
  for(int T=0;T<500&&M.Find(B)->Native.HealthState().Health>=HP;++T)M.Step();CHECK(M.Find(B)->Native.HealthState().Health<HP);
  CHECK(M.UnitCombatState().Shooters.at(A).Shots>0);CHECK(Send(M,0,A,Order::Stop)==Result::Accepted);M.Step();const auto Fired=M.UnitCombatState().Shooters.at(A).Shots;
  // Remove the enemy's response so later fresh impacts cannot re-arm defense.
  if(!M.IsDead(B))CHECK(Send(M,1,B,Order::Move,6000,0)==Result::Accepted);for(int T=0;T<200;++T)M.Step();CHECK(M.UnitCombatState().Shooters.at(A).Shots==Fired||M.UnitCombatState().Shooters.at(A).Defending);
  Compare(M,10);
 }
 {
  auto M=Scenario();const auto Jet=Spawn(M,0,"CHoverJet",0,0),Bomber=Spawn(M,0,"CHoverBomber",0,1000),Enemy=Spawn(M,1,"CHoverJet",1600,0);M.Step();
  CHECK(Send(M,0,Bomber,Order::Target,0,0,Enemy)==Result::InvalidOrder);CHECK(Send(M,0,Jet,Order::Target,0,0,Enemy)==Result::Accepted);const auto HP=M.Find(Enemy)->Native.HealthState().Health;Compare(M,20);CHECK(M.Find(Enemy)->Native.HealthState().Health<HP);
  const auto Jeep=Spawn(M,0,"CMissileCar",0,-1000);M.Step();CHECK(Send(M,0,Jeep,Order::Target,0,0,Enemy)==Result::Accepted);M.Step();CHECK(M.UnitCombatState().Shooters.at(Jeep).Shots==2);
  CHECK(Send(M,0,Jeep,Order::Move,-1200,-1000)==Result::Accepted);M.Step();CHECK(!M.Find(Jeep)->Target&&M.Find(Jeep)->UserMove&&!M.UnitCombatState().Shooters.at(Jeep).Defending);Compare(M,30);
 }
 {
  auto M=Scenario();const auto Truck=Spawn(M,0,"CHoverTruck",0,0),Enemy=Spawn(M,1,"CMissileCar",1000,0);M.Step();CHECK(Send(M,1,Enemy,Order::Target,0,0,Truck)==Result::Accepted);
  for(int T=0;T<30&&!M.UnitCombatState().Shooters.at(Truck).Defending;++T)M.Step();CHECK(M.Find(Truck)->Target==Enemy&&M.UnitCombatState().Shooters.at(Truck).Defending&&!M.Positions().Find(Truck)->Moving);Compare(M,20);
 }
 {
  auto M=Scenario();const auto Truck=Spawn(M,0,"CHoverTruck",0,0),Enemy=Spawn(M,1,"CMissileCar",1000,0);M.Step();
  CHECK(Send(M,0,Truck,Order::Build,0,-1400,SymbolId("CImagingPole"))==Result::Accepted);CHECK(Send(M,1,Enemy,Order::Target,0,0,Truck)==Result::Accepted);
  for(int T=0;T<30;++T)M.Step();CHECK(!M.UnitCombatState().Shooters.at(Truck).Defending&&M.Find(Truck)->Target&&M.Find(M.Find(Truck)->Target)->Native.Owner()==0);Compare(M,10);
 }
 {
  auto M=Scenario();const auto A=Spawn(M,0,"CMobileArtillery",0,0),B=Spawn(M,1,"CHoverTruck",500,0);M.Step();CHECK(Send(M,0,A,Order::Target,0,0,B)==Result::Accepted);M.Step();CHECK(M.UnitCombatState().Shooters.at(A).Shots==0&&M.Positions().Find(A)->Moving);Compare(M,20);
 }
 {
  auto M=Scenario();auto& P=const_cast<FatigueMatch::World&>(M.Positions());P.SetPosition(1,0,0);const auto Enemy=Spawn(M,1,"CMissileCar",1200,0);M.Step();CHECK(Send(M,0,1,Order::Target,0,0,Enemy)==Result::Accepted);const float HP=M.Find(Enemy)->Native.HealthState().Health;
  for(int T=0;T<150&&M.Find(Enemy)->Native.HealthState().Health>=HP;++T)M.Step();CHECK(M.Find(Enemy)->Native.HealthState().Health<HP);Compare(M,10);
 }
 std::puts("PASS conventional unit commands, aircraft categories, projectile damage/salvos, minimum range, impact-only defense, job priority, Combot ground-vehicle combat and snapshot continuation; parity unverified");
}
