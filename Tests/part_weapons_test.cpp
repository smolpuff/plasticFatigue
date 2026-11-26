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
struct Armed {MatchSession S;uint32_t Unit=0;};
Armed Make(const char* Right,const char* Left="CBasicHandArm",bool Building=false){auto M=Fixture(10000);auto& E=const_cast<PlayerEconomy&>(M.Economy(0));auto V=E.Snapshot();V[0]=V[1]=500;V[2]=10000;V[3]=20000;CHECK(E.Restore(V));E.AllocateManpower(8,CombotAssembly::CrewPeople);const auto B=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),1200,-3500,0);auto& A=const_cast<CombotAssembly&>(M.AssemblyState());A.Crews.emplace(1,CombotAssembly::Crew{1,0,0});A.NextCrew=2;auto& Bay=A.Bays[B];Bay.Crew=1;Bay.Running=true;Bay.Progress=.99f;auto& P=const_cast<Workshop&>(M.PartsState());for(int K=0;K<4;++K){const auto Type=SymbolId(K==0?Right:K==1?Left:K==2?"CBasicLegs":"CBasicTorso");auto Id=P.Add({Type,0},0,0,1200,-3500);P.Parts.at(Id).Bay=B;Bay.Selected[K]=Id;}auto& W=const_cast<FatigueMatch::World&>(M.Positions());W.SetPosition(4,3200,-3500);W.SetGoal(4,3200,-3500,false);auto& D=const_cast<DevelopmentBattle&>(M.Battle());D.World.Fighters[1].Held=true;if(Building)CHECK(M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),3000,-3500,0));Armed R;R.S.Begin(M);Until(R.S,[&]{return R.S.State().Battle().World.ActiveCount==5;});R.Unit=R.S.State().Battle().Entity(4);return R;}
int Total(const CombatSample::Fighter& F){int N=0;for(auto H:F.Health)N+=H;return N;}
int TorsoImpact(const MatchState& State,uint32_t Unit,float Kinetic,float Energy)
{
 auto Battle=State.Battle().World;
 const int Fighter=State.Battle().Index(Unit);
 const int Before=Battle.Fighters[Fighter].HullHealth;
 Battle.ExternalHit(Fighter,CombatSample::Part::Torso,Kinetic,Energy);
 return Before-Battle.Fighters[Fighter].HullHealth;
}

void ShieldCoverage(bool Kinetic)
{
 const auto Expected=Kinetic?CombatSample::ArmRole::KineticShield:CombatSample::ArmRole::EnergyShield;
 auto R=Make("CBasicHandArm",Kinetic?"CShieldArm":"CEnergyShieldArm");
 auto& S=R.S;
 const auto& F=S.State().Battle().World.Fighters[4];
 CHECK(F.Weapons[1].Role==Expected);
 const float K=Kinetic?100.f:0.f,E=100.f-K;
 const int Guarded=TorsoImpact(S.State(),R.Unit,K,E),Other=TorsoImpact(S.State(),R.Unit,E,K);
 MatchState Saved;CHECK(Saved.Load(S.State().Save()));
 CHECK(Saved.Battle().World.Fighters[4].Weapons[1].Role==Expected&&TorsoImpact(Saved,R.Unit,K,E)==Guarded);
 CHECK(Send(S,R.Unit,Order::EjectArm,1)==Result::Accepted);S.Step();
 CHECK(TorsoImpact(S.State(),R.Unit,K,E)>Guarded&&TorsoImpact(S.State(),R.Unit,E,K)==Other);
 const auto Loose=S.State().PartsState().Parts.begin()->first;
 CHECK(Send(S,R.Unit,Order::FieldFit,1,0,Loose)==Result::Accepted);
 Until(S,[&]{return F.LeftArmAttached;});
 CHECK(TorsoImpact(S.State(),R.Unit,K,E)==Guarded&&F.Weapons[1].Role==Expected);
}

void CuttingAndHeavyBlows()
{
 using namespace CombatSample;
 for(bool Katana:{true,false}){
  auto R=Make(Katana?"CKatanaSwordArm":"CAxeArm");
  auto& S=R.S;
  CHECK(Send(S,R.Unit,Order::SelectArm,0)==Result::Accepted);S.Step();
  CHECK(Send(S,R.Unit,Order::Target,0,0,4)==Result::Accepted);
  const auto& B=S.State().Battle();
  const auto& Attacker=B.World.Fighters[4];const auto& Victim=B.World.Fighters[1];
  Until(S,[&]{return Victim.LastHit>=0;});
  CHECK(Attacker.Shots==0&&Victim.LastDamage==(Katana?25:32));
  CHECK(Victim.LastDamagedPart==Part::RightArm&&Victim.ArmAttached);
  auto Copy=S.State();MatchState Restored;CHECK(Restored.Load(Copy.Save()));
  for(int T=0;T<150;++T){Copy.Step();Restored.Step();}
  CHECK(Copy.Hash()==Restored.Hash());
  if(Katana){
   const auto Hull=Victim.HullHealth;
   Until(S,[&]{return !Victim.ArmAttached;});
   CHECK(Victim.HullHealth==Hull&&Attacker.Attacks<=4);
   bool Salvage=false;
   for(const auto& P:S.State().PartsState().Parts)
    if(P.second.SourceUnit==4&&P.second.SourcePart==0)Salvage=true;
   CHECK(Salvage);
  }
 }
}

void CarpetVolley(bool ShootingCombot)
{
 auto R=Make("CCarpetBombArm");auto& M=const_cast<MatchState&>(R.S.State());
 auto& Space=const_cast<FatigueMatch::World&>(M.Positions());
 const auto* Origin=Space.Find(R.Unit);const int X=Origin->X+1800,Y=Origin->Y;
 Space.SetPosition(4,X,Y);Space.SetGoal(4,X,Y,false);
 const auto Victim=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),X,Y+400,0);
 const auto Friend=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CCryoFarm"),X,Y-400,0);
 const auto Old=M.Find(Victim)->Native.HealthState().Health,Friendly=M.Find(Friend)->Native.HealthState().Health;
 CHECK(Send(R.S,R.Unit,Order::Target,0,0,ShootingCombot?4:Victim)==Result::Accepted);
 Until(R.S,[&]{return ShootingCombot?M.Battle().World.Projectiles.size()==3:M.Battle().StructureShots.size()==3;},600);
 const auto& P=ShootingCombot?M.Battle().World.Projectiles[0]:M.Battle().StructureShots[0].Visual;
 CHECK(P.Carpet&&P.Ballistic&&!P.Guided&&P.End.Z==0);
 CHECK(Send(R.S,R.Unit,Order::Stop)==Result::Accepted);
 MatchState Copy;CHECK(Copy.Load(M.Save()));
 for(int T=0;T<70;++T){R.S.Step();Copy.Step();}
 CHECK(Copy.Hash()==M.Hash()&&M.Find(Victim)->Native.HealthState().Health<Old&&M.Find(Friend)->Native.HealthState().Health==Friendly);
}

void AllMeleeRoles()
{
 using namespace CombatSample;
 for(const char* Name:{"CArmorFistArm","CLaserSwordArm","CHammerHandArm","CBladeFistArm","CRotaryBladeArm","CElectroGripArm","CPowerFistArm"}){
    auto R=Make("CBasicHandArm",Name);
    const auto& M=R.S.State();const auto& F=M.Battle().World.Fighters[4];
    const auto Role=PartWeapons::Role(SymbolId(Name));CHECK(Role!=ArmRole::Standard&&F.Weapons[1].Role==Role);
    CHECK(Send(R.S,R.Unit,Order::SelectArm,1)==Result::Accepted);R.S.Step();
    CHECK(Send(R.S,R.Unit,Order::Target,0,0,4)==Result::Accepted);
    const auto& T=M.Battle().World.Fighters[1];Until(R.S,[&]{return T.LastHit>=0;});
    auto W=PartWeapons::Get(SymbolId(Name),0);CHECK(T.LastDamage==int(W.MeleeMechanical+W.MeleeEnergy));
    if(Role==ArmRole::ArmorFist||Role==ArmRole::HammerHand||Role==ArmRole::PowerFist){
        CHECK(T.LastDamagedPart==Part::Torso&&F.ShotCooldown>0);
    }
    MatchState Restored;CHECK(Restored.Load(M.Save())&&Restored.Battle().World.Fighters[4].Weapons[1].Role==Role);
 }
}

void BurstRounds(const char* Name,int Gap){
 auto R=Make(Name);auto& S=R.S;
 CHECK(Send(S,R.Unit,Order::Target,0,0,4)==Result::Accepted);
 const auto& F=S.State().Battle().World.Fighters[4];
 Until(S,[&]{return F.Shots==1;});
 const auto FirstShot=S.Tick();Step(S,Gap);CHECK(F.Shots==2);
 MatchState Peer;CHECK(Peer.Load(S.State().Save()));
 Step(S,Gap);for(int T=0;T<Gap;++T)Peer.Step();
 CHECK(F.Shots==3&&S.Tick()==FirstShot+2*Gap&&Peer.Hash()==S.Hash());
 CHECK(Send(S,R.Unit,Order::Stop)==Result::Accepted);Step(S,Gap+3);CHECK(F.Shots==3);
}
int main(){
 BurstRounds("CEnergyBlasterArm",3);BurstRounds("CHomingMissilesArm",9);
 CarpetVolley(true);CarpetVolley(false);AllMeleeRoles();
 CuttingAndHeavyBlows();
 ShieldCoverage(true);ShieldCoverage(false);
 // Actual decoded projectile channels, not the arm's generic melee statistics.
 CHECK(PartWeapons::Get(SymbolId("CEnergyBlasterArm"),0).Energy==30);CHECK(PartWeapons::Get(SymbolId("CHomingMissilesArm"),0).Energy==33);CHECK(PartWeapons::Get(SymbolId("CGattlingGunArm"),0).Mechanical==31);
 {auto R=Make("CEnergyBlasterArm","CHomingMissilesArm");auto& S=R.S;Step(S,90);CHECK(S.State().Battle().World.Fighters[4].Shots==0);CHECK(Send(S,R.Unit,Order::Target,0,0,4)==Result::Accepted);Until(S,[&]{return S.State().Battle().World.Fighters[4].Shots==1;});const auto Shot=S.State().Battle().World.Projectiles.back();CHECK(Shot.Mechanical==5&&Shot.Energy==30&&!Shot.Missile&&!Shot.Ballistic&&Shot.Speed==150);const int Before=Total(S.State().Battle().World.Fighters[1]);CHECK(Send(S,R.Unit,Order::SelectArm,1)==Result::Accepted);CHECK(Send(S,R.Unit,Order::Sever,0)==Result::Accepted);Until(S,[&]{return Total(S.State().Battle().World.Fighters[1])<Before;});CHECK(Before-Total(S.State().Battle().World.Fighters[1])==35);CHECK(Send(S,R.Unit,Order::Weapon,0)==Result::InvalidOrder);CHECK(Send(S,R.Unit,Order::SelectArm,0)==Result::InvalidOrder);Until(S,[&]{for(const auto& P:S.State().Battle().World.Projectiles)if(P.Shooter==4&&P.Missile)return true;return false;});const auto& P=S.State().Battle().World.Projectiles.back();CHECK(P.Missile&&P.Mechanical==7&&P.Energy==33&&P.Start.Y<S.Positions().Find(R.Unit)->Y);CHECK(S.State().Battle().World.Fighters[4].LastFiredArm==1);}
 {auto R=Make("CGattlingGunArm");auto& S=R.S;CHECK(Send(S,R.Unit,Order::Weapon,2)==Result::Accepted);CHECK(Send(S,R.Unit,Order::Target,0,0,4)==Result::Accepted);const int Before=Total(S.State().Battle().World.Fighters[1]);Until(S,[&]{return S.State().Battle().World.Fighters[4].Shots>0;});const auto Shot=S.State().Battle().World.Projectiles.back();CHECK(Shot.Ballistic&&!Shot.Missile&&Shot.Mechanical==31&&Shot.Energy==5&&Shot.Speed==220);{StateWriter W;S.State().Battle().Write(W);StateReader Reader{W.Bytes};DevelopmentBattle Copy;CHECK(Copy.Read(Reader)&&Copy.World.Projectiles.back().Ballistic&&Copy.World.Projectiles.back().Mechanical==31);}CHECK(Send(S,R.Unit,Order::Stop)==Result::Accepted);Until(S,[&]{return Total(S.State().Battle().World.Fighters[1])<Before;});CHECK(Before-Total(S.State().Battle().World.Fighters[1])==36&&S.State().Battle().World.Fighters[4].Shots==1);Step(S,10);CHECK(S.State().Battle().World.Fighters[4].ShotCooldown==0&&S.State().Battle().World.Fighters[4].Shots==1);}
 // All supported ranged arms hit actual buildings with the same launch-time channels.
 for(const char* Name:{"CEnergyBlasterArm","CHomingMissilesArm","CGattlingGunArm"}){auto R=Make(Name,"CBasicHandArm",true);auto& S=R.S;uint32_t Target=0;for(const auto& O:S.Objects())if(O.second.Native.Owner()==1&&O.second.Native.NativeType()==SymbolId("CCryoFarm"))Target=O.first;CHECK(Target);const float Before=S.Find(Target)->Native.HealthState().Health;CHECK(Send(S,R.Unit,Order::Target,0,0,Target)==Result::Accepted);Until(S,[&]{return S.Find(Target)->Native.HealthState().Health<Before;});const auto W=PartWeapons::Get(SymbolId(Name),0);CHECK(std::abs(Before-S.Find(Target)->Native.HealthState().Health-W.Mechanical-W.Energy)<.1f);}
 // Additional manual-documented ranged arms retain native payload channels.
 for(const char* Name:{"CLongMissileArm","CPlasmaCannonArm","CSniperLaserArm"}){auto R=Make(Name);auto& S=R.S;auto& State=const_cast<MatchState&>(S.State());auto& Position=const_cast<FatigueMatch::World&>(State.Positions());Position.SetPosition(4,6000,-3500);Position.SetGoal(4,6000,-3500,false);CHECK(State.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CImagingPole"),4500,-2000,0));S.Step();const auto W=PartWeapons::Get(SymbolId(Name),0);CHECK(W.Enabled&&PartWeapons::SpecialImplemented(SymbolId(Name)));CHECK(Send(S,R.Unit,Order::Target,0,0,4)==Result::Accepted);Until(S,[&]{return S.State().Battle().World.Fighters[4].Shots>0;});const auto P=S.State().Battle().World.Projectiles.back();CHECK(P.Guided==W.Guided&&P.Mechanical==W.Mechanical&&P.Energy==W.Energy);StateWriter Bytes;S.State().Battle().Write(Bytes);StateReader Reader{Bytes.Bytes};DevelopmentBattle Copy;CHECK(Copy.Read(Reader)&&Copy.World.Projectiles.back().Guided==P.Guided);const auto HP=Total(S.State().Battle().World.Fighters[1]);CHECK(Send(S,R.Unit,Order::Stop)==Result::Accepted);Until(S,[&]{return Total(S.State().Battle().World.Fighters[1])<HP;});}
 {auto MakeWorld=[](const char* Arm){CombatSample::World W;W.ActiveCount=2;W.Fighters[0].X=0;W.Fighters[0].Y=0;W.Fighters[0].NativeParts=true;W.Fighters[0].Weapons[0]=PartWeapons::Get(SymbolId(Arm),0);W.Fighters[1].X=3000;W.Fighters[1].Y=0;W.CommandTargets.fill(-1);W.Fighters[0].Held=W.Fighters[1].Held=true;W.Projectiles.push_back(W.MakeProjectile(0,1,W.TargetPoint(1,CombatSample::Part::Torso),CombatSample::Part::Torso));return W;};auto Unguided=MakeWorld("CLongMissileArm"),Guided=MakeWorld("CHomingMissilesArm");const int UHP=Unguided.Fighters[1].HullHealth,GHP=Guided.Fighters[1].HullHealth;for(int T=0;T<100;++T){if(T==5){Unguided.Fighters[1].Y=1200;Guided.Fighters[1].Y=1200;}Unguided.Step();Guided.Step();}CHECK(Unguided.Fighters[1].HullHealth==UHP&&Guided.Fighters[1].HullHealth<GHP);}
 // Selected-arm melee channels are independent of the other arm and ranged payload.
 {auto R=Make("CGattlingGunArm");auto& S=R.S;auto& State=const_cast<MatchState&>(S.State());const auto* At=S.Positions().Find(R.Unit);const auto Air=State.Spawn(1,0,Kind::Aircraft,Layer::Surface,SymbolId("CHoverJet"),At->X+1600,At->Y,0);CHECK(Air);S.Step();CHECK(Send(S,1,Order::Target,0,0,Air)==Result::InvalidOrder);CHECK(Send(S,R.Unit,Order::Target,0,0,Air)==Result::Accepted);Until(S,[&]{return S.State().Battle().World.Fighters[4].Shots>0;});const float HP=S.Find(Air)->Native.HealthState().Health;MatchState Copy;CHECK(Copy.Load(S.State().Save()));CHECK(Send(S,R.Unit,Order::SelectArm,1)==Result::Accepted);S.Step();CHECK(!S.Find(R.Unit)->Target);Until(S,[&]{return S.Find(Air)->Native.HealthState().Health<HP;});CHECK(Send(S,R.Unit,Order::Target,0,0,Air)==Result::InvalidOrder);}
 {CombatSample::World W;W.ActiveCount=2;W.Fighters[0].X=0;W.Fighters[0].Y=0;W.Fighters[0].NativeParts=true;W.Fighters[0].Mode=2;W.Fighters[0].Weapons[0].MeleeMechanical=7;W.Fighters[0].Weapons[1].MeleeEnergy=23;W.Fighters[1].X=480;W.Fighters[1].Y=0;W.Fighters[1].Held=true;W.CommandTargets[0]=1;const int Before=Total(W.Fighters[1]);for(int I=0;I<100&&Total(W.Fighters[1])==Before;++I)W.Step();CHECK(Before-Total(W.Fighters[1])==7);CHECK(W.SelectArm(0,1));const int Then=Total(W.Fighters[1]);for(int I=0;I<100&&Total(W.Fighters[1])==Then;++I)W.Step();CHECK(Then-Total(W.Fighters[1])==23);}
 // Development availability unlocks manufacture only, never tasks or enemy acquisition.
 {auto M=Fixture();CHECK(M.PartsState().Knows(0,0,{SymbolId("CEnergyBlasterArm"),0}));CHECK(M.PartsState().Knows(0,0,{SymbolId("CLongMissileArm"),0})&&!M.PartsState().Knows(0,0,{SymbolId("CGattlingGunArm"),0}));}
 std::puts("PASS Katana sever and salvage, Axe heavy strike, shield channel protection/loss/refit and snapshot continuation; energy/homing/Gatling/long/plasma/sniper fit/select/fire and unguided miss, native projectile channels, left muzzle, arm-loss/switch snapshot, ballistic tracer payload, Stop and real building hits; rates/ranges/bindings remain INFERRED");}
