#include "Game/MultiplayerScenario.h"
#include "Game/MatchWire.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint8_t P,uint32_t Id,Order A,uint32_t Target=0){return M.Submit({M.Tick()+1,M.NextSequence(P),P,Id,A,0,0,Target});}
MatchState Scenario(){GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));return M;}
uint32_t Wall(MatchState& M){auto Id=M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CMobileWall"),0,0,0);CHECK(Id);return Id;}
int main(){
 for(const char* Name:{"CMobileWallGunTurret","CMobileWallLaserTurret","CMobileWallMissileLauncher"}){
  auto M=Scenario();const auto Id=Wall(M),Type=SymbolId(Name);const auto* D=EntityTypeCatalog::Parameters(Type,0);
  const auto Ground=M.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CHoverTruck"),1600,0,0);
  const auto Air=M.Spawn(1,0,FatigueMatch::Kind::Aircraft,FatigueMatch::Layer::Surface,SymbolId("CHoverJet"),1600,500,0);CHECK(Ground&&Air);
  CHECK(Send(M,1,Id,Order::InstallWallTurret,Type)==Result::Ownership);
  CHECK(Send(M,0,Id,Order::InstallWallTurret,SymbolId("CEMPTurret"))==Result::InvalidOrder);
  const auto Free=M.Economy(0).AvailableManpower();CHECK(M.CanInstallWallTurret(Id,Type));
  CHECK(Send(M,0,Id,Order::InstallWallTurret,Type)==Result::Accepted);M.Step();
  CHECK(M.WallTurretState().Mounts.at(Id).Progress>0&&M.WallTurretState().Reserved(0)==D->BaseManpower);
  CHECK(M.Economy(0).AvailableManpower()==Free-D->BaseManpower);
  CHECK(Send(M,0,Id,Order::InstallWallTurret,Type)==Result::InvalidOrder);
  CHECK(Send(M,0,Id,Order::Target,Ground)==Result::InvalidOrder);
  MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());
  for(int T=0;T<1800;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(M.WallTurretState().Mounts.at(Id).Progress==1);
  CHECK(std::abs(M.WallTurretState().Mounts.at(Id).Paid-D->BaseCost)<.02f);
  CHECK(M.WallTurretState().Mounts.at(Id).Shots==0&&!M.Find(Id)->Target);
  const auto Target=WallTurrets::Air(Type)?Air:Ground,Wrong=WallTurrets::Air(Type)?Ground:Air;
  CHECK(Send(M,0,Id,Order::Target,Wrong)==Result::InvalidOrder);
  CHECK(Send(M,0,Id,Order::CancelWallTurret)==Result::InvalidOrder);
  CHECK(Send(M,0,Id,Order::Target,Target)==Result::Accepted);M.Step();
  CHECK(M.WallTurretState().Mounts.at(Id).Shots==1&&!M.WallTurretState().Shots.empty());
  CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());const auto HP=M.Find(Target)->Native.HealthState().Health;
  for(int T=0;T<18;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}
  CHECK(M.Find(Target)->Native.HealthState().Health<HP);
  CHECK(Send(M,0,Id,Order::Stop)==Result::Accepted);M.Step();const auto Fired=M.WallTurretState().Mounts.at(Id).Shots;
  for(int T=0;T<120;++T)M.Step();CHECK(M.WallTurretState().Mounts.at(Id).Shots==Fired&&!M.Find(Id)->Target);
  CHECK(Send(M,0,Id,Order::Demolish)==Result::Accepted);M.Step();CHECK(M.IsDead(Id)&&!M.WallTurretState().Mounts.contains(Id));
  CHECK(R.Load(M.Save()));
 }
 {
  auto M=Scenario();const auto Id=Wall(M),Type=SymbolId("CMobileWallGunTurret");
  CHECK(Send(M,0,Id,Order::InstallWallTurret,Type)==Result::Accepted);for(int T=0;T<100;++T)M.Step();
  const auto ReservedBefore=M.Economy(0).BeingUsedManpower();CHECK(ReservedBefore>=M.WallTurretState().Mounts.at(Id).People);CHECK(Send(M,0,Id,Order::CancelWallTurret)==Result::Accepted);M.Step();CHECK(!M.WallTurretState().Mounts.contains(Id)&&M.Economy(0).BeingUsedManpower()==ReservedBefore-EntityTypeCatalog::Parameters(Type,0)->BaseManpower);
  CHECK(Send(M,0,Id,Order::InstallWallTurret,Type)==Result::Accepted);M.Step();CHECK(Send(M,0,Id,Order::Stop)==Result::Accepted);M.Step();CHECK(!M.WallTurretState().Mounts.contains(Id));
  const auto Site=M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CMobileWall"),3000,0,0,true);
  CHECK(Site&&!M.CanInstallWallTurret(Site,Type));
  CHECK(M.Submit({M.Tick()+1,M.NextSequence(0),0,Id,Order::Move,1400,0})==Result::Accepted);M.Step();CHECK(!M.CanInstallWallTurret(Id,Type));
 }
 {
  auto M=Scenario();const auto Id=Wall(M),Type=SymbolId("CMobileWallLaserTurret");
  CHECK(Send(M,0,Id,Order::InstallWallTurret,Type)==Result::Accepted);for(int T=0;T<1500;++T)M.Step();
  auto& P=const_cast<FatigueMatch::World&>(M.Positions());P.SetPosition(3,1600,0);
  CHECK(Send(M,0,Id,Order::Target,3)==Result::Accepted);const auto Before=M.Battle().World.Fighters[M.Battle().Index(3)].HullHealth;
  for(int T=0;T<10;++T)M.Step();
  CHECK(M.Battle().World.Fighters[M.Battle().Index(3)].HullHealth<Before);
  CHECK(M.Find(3)->ReturningFire&&M.Find(3)->Target==Id&&!M.Positions().Find(3)->Moving);
  MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());
  for(int T=0;T<30;++T){M.Step();R.Step();CHECK(R.Hash()==M.Hash());}
 }
 std::puts("PASS wall turret installation, native costs/crew, cancellation/Stop/death, explicit target categories, actual projectile damage and snapshot continuation");
}
