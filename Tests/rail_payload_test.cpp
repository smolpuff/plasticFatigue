#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
using FatigueMatch::Kind;
using FatigueMatch::Layer;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint8_t P,uint32_t Id,Order O,int X=0,int Y=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(P),P,Id,O,X,Y,T});}
MatchState Scenario(){GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));const_cast<PlayerEconomy&>(M.Economy(0)).IncreaseMetajoules(5000);return M;}
uint32_t Ready(MatchState& M,uint8_t K){
 const auto Id=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRailGun"),0,0,0);const auto Type=RailSystems::Turret(K);CHECK(Id&&M.CanInstallRail(Id,Type));
 CHECK(Send(M,1,Id,Order::InstallRailTurret,0,0,Type)==Result::Ownership);
 CHECK(Send(M,0,Id,Order::InstallRailTurret,0,0,SymbolId("CEMPTurret"))==Result::InvalidOrder); // Native faction-slot availability unresolved.
 CHECK(Send(M,0,Id,Order::InstallRailTurret,0,0,Type)==Result::Accepted);for(int T=0;T<90;++T)M.Step();
 CHECK(M.RailState().Mounts.at(Id).Kind==K&&M.RailState().Mounts.at(Id).Paid>0&&M.RailState().Mounts.at(Id).Progress<1);
 // Test-only completed-mount fixture: full native-duration qualification belongs
 // to an authorized runtime/build pass, not this direct blast/airspace suite.
 auto& Mount=const_cast<RailSystems&>(M.RailState()).Mounts.at(Id);Mount.Progress=1;Mount.Paid=EntityTypeCatalog::Parameters(Type,0)->BaseCost;return Id;
}
int main(){
 {
  // Explicit version24 rail-substate fixture: mount kind and air-denial/shell
  // fields did not exist. Keep old saves readable as recon-only mounts.
  StateWriter W;W.Put(1,4);W.Put(1,4);W.Put(88,4);W.Float(400);W.Float(1);W.Put(0,4);W.Put(1,4);W.Put(99,4);W.Put(3,1);W.Put(0,1);W.Float(0);W.Float(0);W.Put(0,4);W.Put(0,4);
  StateReader R{W.Bytes};RailSystems Legacy;CHECK(Legacy.Read(R,false)&&R.Offset==W.Bytes.size()&&Legacy.Mounts.at(88).Kind==0&&Legacy.Defenses.at(99).AirDenials==0&&Legacy.Shells.empty());
  StateWriter Bad;Bad.Put(1,4);for(int I=0;I<3;++I)Bad.Put(0,4);Bad.Put(513,4);StateReader B{Bad.Bytes};RailSystems Invalid;CHECK(!Invalid.Read(B,true));
 }
 {
  auto M=Scenario();const auto Rail=Ready(M,1);CHECK(!M.CanFireRecon(Rail,6000,0));CHECK(!M.CanFireRail(Rail,6000,0,1));CHECK(!M.CanFireRail(Rail,500,0,2));
  const auto Target=M.Spawn(1,0,Kind::GroundVehicle,Layer::Orbit,SymbolId("CHoverTruck"),6000,0,0);CHECK(Target);const auto HP=M.Find(Target)->Native.HealthState().Health;
  CHECK(Send(M,0,Rail,Order::RailShot,6000,0,2)==Result::Accepted);M.Step();CHECK(M.RailState().Shells.size()==1&&M.RailState().Shells[0].To==2);
  CHECK(Send(M,0,Rail,Order::RailShot,6000,0,2)==Result::InvalidOrder);
  MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());for(int T=0;T<100;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(M.RailState().Shells.empty()&&M.Find(Target)->Native.HealthState().Health<HP);
 }
 {
  auto M=Scenario();const auto Rail=Ready(M,2);CHECK(!M.CanFireRail(Rail,6000,0,0)&&!M.CanFireRail(Rail,6000,0,2));
  const auto A=M.Spawn(1,0,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),6000,0,0);
  const auto B=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),6000,0,0);
  const auto C=M.Spawn(1,0,Kind::GroundVehicle,Layer::Orbit,SymbolId("CHoverTruck"),6000,0,0);CHECK(A&&B&&C);
  const float AH=M.Find(A)->Native.HealthState().Health,BH=M.Find(B)->Native.HealthState().Health,CH=M.Find(C)->Native.HealthState().Health;
  CHECK(Send(M,0,Rail,Order::RailShot,6000,0,1)==Result::Accepted);for(int T=0;T<100;++T)M.Step();
  CHECK(M.Find(A)->Native.HealthState().Health<AH&&M.Find(B)->Native.HealthState().Health<BH&&M.Find(C)->Native.HealthState().Health==CH);
  MatchState R;CHECK(R.Load(M.Save())); // Dead conventional units release their reserved crews.
 }
 {
  auto M=Scenario();const auto Rail=Ready(M,1);const auto D=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CPointDefenseSystem"),6000,0,0);M.Step();
  const auto Target=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),6000,500,0);const float HP=M.Find(Target)->Native.HealthState().Health;
  CHECK(Send(M,0,Rail,Order::RailShot,6000,0,0)==Result::Accepted);for(int T=0;T<80;++T)M.Step();
  CHECK(M.RailState().Defenses.at(D).Interceptions==1&&M.RailState().Defenses.at(D).Discs==2&&M.Find(Target)->Native.HealthState().Health==HP);
 }
 {
  auto M=Scenario();const auto D=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CPointDefenseSystem"),0,0,0);
  const auto Air=M.Spawn(0,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),-5000,0,40);CHECK(Air&&D);M.Step();
  CHECK(Send(M,0,Air,Order::Move,5000,0)==Result::Accepted);for(int T=0;T<130;++T)M.Step();CHECK(M.Positions().Find(Air)->X<-2600&&M.Find(Air)->UserMove&&M.RailState().Defenses.at(D).AirDenials>0);
  CHECK(M.RailState().Defenses.at(D).Discs==3&&!M.Find(Air)->Target);MatchState R;CHECK(R.Load(M.Save()));for(int T=0;T<50;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(Send(M,1,D,Order::Man,0)==Result::Accepted);for(int T=0;T<210;++T)M.Step();CHECK(M.Positions().Find(Air)->X==5000); // Original explicit destination resumes.
 }
 {
  auto M=Scenario();const auto D=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CPointDefenseSystem"),0,0,0);
  const auto Friendly=M.Spawn(1,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),-5000,500,40);
  const auto Occupant=M.Spawn(0,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),0,500,40);CHECK(D&&Friendly&&Occupant);M.Step();
  CHECK(Send(M,1,Friendly,Order::Move,5000,500)==Result::Accepted);CHECK(Send(M,0,Occupant,Order::Move,5000,500)==Result::Accepted);
  for(int T=0;T<260;++T)M.Step();CHECK(M.Positions().Find(Friendly)->X==5000&&M.Positions().Find(Occupant)->X==5000);
 }
 {
  auto M=Scenario();const auto D=M.Spawn(1,0,Kind::GroundVehicle,Layer::Orbit,SymbolId("CPointDefenseSystem"),-5000,0,0);
  const auto Air=M.Spawn(0,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),-5000,0,40);M.Step();CHECK(D&&Air);
  CHECK(Send(M,0,Air,Order::Travel,2)==Result::Accepted);for(int T=0;T<100;++T)M.Step();CHECK(M.Positions().Find(Air)->Battlefield==Layer::Surface);
  CHECK(Send(M,1,D,Order::Man,0)==Result::Accepted);for(int T=0;T<10;++T)M.Step();CHECK(M.Positions().Find(Air)->Battlefield==Layer::Orbit);
 }
 std::puts("PASS common rail mount commands/layers, surface-to-orbit payload, tectonic two-layer blast, shell interception, aircraft boundary/transfer denial, explicit destination preservation and snapshots");
}
