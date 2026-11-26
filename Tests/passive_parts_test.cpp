#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;using FatigueMatch::Result;using FatigueMatch::Kind;using FatigueMatch::Layer;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint32_t Id,Order O,int X=0,uint32_t T=0){return M.Submit({M.Tick()+1,M.NextSequence(0),0,Id,O,X,0,T});}
void Compare(MatchState& M,int N){MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());for(int T=0;T<N;++T){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}}
int main(){
 GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));
 const auto Unit=M.AddDevelopmentCombot(1,0,0),Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),0,700,0);CHECK(Unit&&Bay);
 CHECK(Send(M,Unit,Order::Dock,0,Bay)==Result::Accepted);for(int T=0;T<60&&!M.DockedAt(Unit);++T)M.Step();CHECK(M.DockedAt(Unit)==Bay);
 auto Fit=[&](const char* Name,int Slot){auto& P=const_cast<Workshop&>(M.PartsState());const auto Part=P.Add({SymbolId(Name),0},0,0,0,700);CHECK(Part);P.Parts.at(Part).Bay=Bay;CHECK(M.CanRefit(Unit,Slot,Part));CHECK(Send(M,Unit,Order::Refit,Slot,Part)==Result::Accepted);M.Step();};
 Fit("CSelfRepairTorso",3);const int I=M.Battle().Index(Unit);auto& F=const_cast<CombatSample::World&>(M.Battle().World).Fighters[I];F.Health[3]-=20;F.HullHealth=F.Health[3];F.Health[0]-=10;F.ArmHealth=F.Health[0];const auto HP=F.HullHealth;
 Compare(M,90);CHECK(F.HullHealth==HP+3&&F.Health[0]<F.MaximumHealth[0]);
 M.SetPaused(true);const auto Tick=M.Tick();const int Health=F.HullHealth;for(int T=0;T<60;++T)M.Step();CHECK(M.Tick()==Tick&&F.HullHealth==Health);M.SetPaused(false);
 CHECK(Send(M,Unit,Order::Sever,0)==Result::Accepted);M.Step();Compare(M,120);CHECK(!F.ArmAttached&&F.Health[0]==0); // No invented regeneration of a lost arm.
 Fit("CHighSpeedLegs",2);CHECK(M.Positions().Find(Unit)->Speed==28&&F.MechanicalShield[2]==EntityTypeCatalog::Parameters(SymbolId("CHighSpeedLegs"),0)->MechanicalShield);
 CHECK(M.Submit({M.Tick()+1,M.NextSequence(0),0,Unit,Order::Move,840,0})==Result::Accepted);for(int T=0;T<10;++T)M.Step();CHECK(M.Positions().Find(Unit)->X>200);CHECK(Send(M,Unit,Order::Stop)==Result::Accepted);M.Step();
 CHECK(Send(M,Unit,Order::Dock,0,Bay)==Result::Accepted);for(int T=0;T<90&&!M.DockedAt(Unit);++T)M.Step();CHECK(M.DockedAt(Unit)==Bay);
 CHECK(!M.VisibleAt(0,Layer::Underground,3500,0));Fit("CSonarLegs",2);CHECK(M.VisionRadius(Unit,Layer::Underground)==4200&&M.Positions().Find(Unit)->Speed==14&&M.VisibleAt(0,Layer::Underground,3500,0));Compare(M,35);
 CHECK(Send(M,Unit,Order::Sever,2)==Result::Accepted);M.Step();CHECK(M.VisionRadius(Unit,Layer::Underground)==0&&M.Positions().Find(Unit)->Speed==0&&M.VisibleAt(0,Layer::Underground,3500,0));Compare(M,20);
 Fit("CPowerPulseLegs",2);CHECK(M.CanPowerPulse(Unit));const int X=M.Positions().Find(Unit)->X;
 const auto Friend=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),X+600,0,0);
 const auto Enemy=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),X+800,0,0);
 const auto Air=M.Spawn(1,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),X+800,200,0);
 const auto Below=M.Spawn(1,0,Kind::GroundVehicle,Layer::Underground,SymbolId("CHoverTruck"),X+800,0,0);CHECK(Friend&&Enemy&&Air&&Below);
 const auto FriendHP=M.Find(Friend)->Native.HealthState().Health,EnemyHP=M.Find(Enemy)->Native.HealthState().Health,AirHP=M.Find(Air)->Native.HealthState().Health,BelowHP=M.Find(Below)->Native.HealthState().Health;
 CHECK(M.Submit({M.Tick()+1,M.NextSequence(1),1,Unit,Order::PowerPulse})==Result::Ownership);
 CHECK(M.Submit({M.Tick()+1,M.NextSequence(0),0,Unit,Order::Move,1400,0})==Result::Accepted);CHECK(Send(M,Unit,Order::PowerPulse)==Result::Accepted);M.Step();
 CHECK(M.Find(Unit)->UserMove&&!M.Find(Unit)->Target&&!M.CanPowerPulse(Unit));CHECK(M.Find(Friend)->Native.HealthState().Health==FriendHP&&M.Find(Below)->Native.HealthState().Health==BelowHP&&M.Find(Enemy)->Native.HealthState().Health<EnemyHP&&M.Find(Air)->Native.HealthState().Health<AirHP);
 CHECK(Send(M,Unit,Order::PowerPulse)==Result::InvalidOrder);
 auto& Positions=const_cast<FatigueMatch::World&>(M.Positions());Positions.SetPosition(Enemy,10000,10000);Positions.SetPosition(Air,10000,10000);Compare(M,30);
 M.SetPaused(true);const auto Frozen=M.Tick();for(int T=0;T<700;++T)M.Step();CHECK(M.Tick()==Frozen&&!M.CanPowerPulse(Unit));M.SetPaused(false);
 Compare(M,600);CHECK(M.CanPowerPulse(Unit));
 CHECK(Send(M,Unit,Order::Dock,0,Bay)==Result::Accepted);for(int T=0;T<150&&!M.DockedAt(Unit);++T)M.Step();CHECK(M.DockedAt(Unit)==Bay);Fit("CGRPCammoTorso",3);
 const auto Observer=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),M.Positions().Find(Unit)->X+1000,M.Positions().Find(Unit)->Y,0);CHECK(Observer);M.Step();
 CHECK(M.CamoFieldActive(Unit)&&M.Camouflaged(Unit)&&M.VisibleTo(0,Unit)&&!M.VisibleTo(1,Unit));CHECK(M.VisibleAt(1,Layer::Surface,M.Positions().Find(Unit)->X,M.Positions().Find(Unit)->Y));
 CHECK(M.Camouflaged(Bay)&&!M.VisibleTo(1,Bay));CHECK(M.Submit({M.Tick()+1,M.NextSequence(1),1,Observer,Order::Target,0,0,Unit})==Result::InvalidOrder);Compare(M,10);
 CHECK(Send(M,Unit,Order::Target,0,Observer)==Result::Accepted);M.Step();CHECK(!M.CamoFieldActive(Unit)&&M.VisibleTo(1,Unit));
 CHECK(M.Submit({M.Tick()+1,M.NextSequence(1),1,Observer,Order::Target,0,0,Unit})==Result::Accepted);M.Step();CHECK(Send(M,Unit,Order::Stop)==Result::Accepted);M.Step();CHECK(M.CamoFieldActive(Unit)&&!M.VisibleTo(1,Unit)&&!M.Find(Observer)->Target);Compare(M,10);
 CHECK(Send(M,Unit,Order::PowerPulse)==Result::Accepted);M.Step();CHECK(!M.CamoFieldActive(Unit)&&M.VisibleTo(1,Unit));Compare(M,35);CHECK(M.CamoFieldActive(Unit)&&!M.VisibleTo(1,Unit));
 CHECK(PartWeapons::SpecialImplemented(SymbolId("CSelfRepairTorso"))&&PartWeapons::SpecialImplemented(SymbolId("CHighSpeedLegs"))&&PartWeapons::SpecialImplemented(SymbolId("CSonarLegs")));
 std::puts("PASS actual refits, repair/speed/sonar, explicit enemy-only pulse/cooldown/task preservation, group cloak visibility/target loss/attack reveal and snapshots; native rules unverified");
}
