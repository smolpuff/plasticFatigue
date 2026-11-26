#include "Game/DevelopmentScenario.h"
#include "Game/MatchSession.h"
#include "Game/MatchWire.h"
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
uint32_t Bay(MatchState& M,bool Arms=true){auto V=M.Economy(0).Snapshot();V[0]=V[1]=500;V[2]=10000;V[3]=20000;CHECK(const_cast<PlayerEconomy&>(M.Economy(0)).Restore(V));const auto B=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),1200,-3500,0);auto& P=const_cast<Workshop&>(M.PartsState());for(int K=Arms?0:2;K<4;++K){auto Id=P.Add({SymbolId(K<2?"CBasicHandArm":K==2?"CBasicLegs":"CBasicTorso"),0},0,0,1200,-3500);P.Parts.at(Id).Bay=B;}return B;}
void Fit(MatchSession& S,uint32_t B){std::vector<uint32_t> Arms;for(const auto& P:S.State().PartsState().Parts)if(P.second.Bay==B){auto Kind=PartCatalog::Find(P.second.Part.Type)->Kind;if(!Kind)Arms.push_back(P.first);else CHECK(Send(S,B,Order::FitPart,Kind==1?2:3,0,P.first)==Result::Accepted);}for(size_t K=0;K<Arms.size();++K)CHECK(Send(S,B,Order::FitPart,int(K),0,Arms[K])==Result::Accepted);S.Step();}
uint32_t Train(MatchSession& S){CHECK(Send(S,7,Order::TrainCrew,1)==Result::Accepted);Until(S,[&]{return !S.State().AssemblyState().Crews.empty();});return S.State().AssemblyState().Crews.begin()->first;}
void RoundTrip(const MatchSession& S){
 MatchSession Restored;
 CHECK(Restored.Load(S.Save()));
 CHECK(Restored.Hash()==S.Hash());
 CHECK(S.CheckReplay());
}

void ReadState31(const MatchState& State){
 // State31 ends in field, destination, casualty and remaining HP per crew.
 // Assemble those legacy records explicitly without any state32 fields.
 StateWriter Current,Legacy;
 const auto& Roster=State.AssemblyState();
 Roster.WriteField(Current);
 Legacy.Put(Roster.Crews.size(),4);
 for(const auto& Entry:Roster.Crews){
  const auto& C=Entry.second;
  Legacy.Put(C.Id,4);Legacy.Put(C.Field,4);Legacy.Put(C.Destination,4);
  Legacy.Put(C.Lost,1);Legacy.Float(C.Health);
 }
 auto Old=State.Save();
 Old.resize(Old.size()-8-Current.Bytes.size());
 Old[3]=0x56;
 Old.insert(Old.end(),Legacy.Bytes.begin(),Legacy.Bytes.end());
 StateWriter Footer;Footer.Put(StateHash(Old),8);
 Old.insert(Old.end(),Footer.Bytes.begin(),Footer.Bytes.end());
 MatchState Restored;CHECK(Restored.Load(Old));
 for(const auto& Entry:Roster.Crews){
  const auto& C=Restored.AssemblyState().Crews.at(Entry.first);
  CHECK(C.Field==Entry.second.Field&&C.Destination==Entry.second.Destination&&C.Health==Entry.second.Health);
  CHECK(!C.Retreat&&!C.StoredBay);
 }
}

void FrameContinuation(const MatchState& State){
 auto WireBytes=Wire::Frame(Wire::Type::Snapshot,State.Save());
 Wire::Type Kind;std::vector<uint8_t> Payload;
 CHECK(Wire::Take(WireBytes,Kind,Payload)==Wire::Parse::Ready&&Kind==Wire::Type::Snapshot&&WireBytes.empty());
 MatchState Peer,Host=State;CHECK(Peer.Load(Payload));
 for(int Tick=0;Tick<60;++Tick){Peer.Step();Host.Step();}
 CHECK(Peer.Hash()==Host.Hash());
}

void PhysicalCrew(){
 auto M=Fixture();const auto B=Bay(M);
 MatchSession S;S.Begin(M);
 const auto Crew=Train(S);
 const auto& C=S.State().AssemblyState().Crews.at(Crew);
 const auto Reserved=S.Economy(0).Snapshot()[4];
 CHECK(Send(S,B,Order::AssignCrew,0,0,Crew)==Result::Accepted);S.Step();
 CHECK(Send(S,B,Order::AssignCrew)==Result::Accepted);S.Step();
 CHECK(!C.Field&&!S.State().AssemblyState().Bays.at(B).Crew);
 CHECK(Send(S,B,Order::AssignCrew,0,0,Crew)==Result::Accepted);S.Step();
 CHECK(Send(S,B,Order::EjectCrew)==Result::Accepted);S.Step();
 CHECK(C.Field&&!C.Destination&&S.Economy(0).Snapshot()[4]==Reserved);
 CHECK(Send(S,B,Order::AssignCrew,0,0,Crew)==Result::InvalidOrder);
 const auto Entity=C.Field;
 CHECK(Send(S,Entity,Order::MoveOnly,-2500,-4200)==Result::Accepted);Step(S,15);
 CHECK(S.Positions().Find(Entity)->Moving);RoundTrip(S);ReadState31(S.State());
 CHECK(Send(S,Entity,Order::Travel,0,0,1)==Result::Accepted);
 Until(S,[&]{return S.State().TerrainState().InTransit(Entity);});
 RoundTrip(S);FrameContinuation(S.State());
 Until(S,[&]{return S.Positions().Find(Entity)->Battlefield==Layer::Underground;});
 CHECK(Send(S,Entity,Order::EnterCrew,0,0,B)==Result::InvalidOrder);
 CHECK(Send(S,Entity,Order::Travel,0,0,2)==Result::Accepted);
 Until(S,[&]{return S.Positions().Find(Entity)->Battlefield==Layer::Surface;});
 CHECK(Send(S,Entity,Order::EnterCrew,0,0,B)==Result::Accepted);S.Step();
 if(C.Field){
  CHECK(Send(S,Entity,Order::Stop)==Result::Accepted);S.Step();
  CHECK(!C.Destination&&!S.Positions().Find(Entity)->Moving);
  CHECK(Send(S,Entity,Order::EnterCrew,0,0,B)==Result::Accepted);
 }
 Until(S,[&]{return !C.Field;});
 CHECK(C.StoredBay==B&&S.State().AssemblyState().Bays.at(B).Crew==Crew);
 CHECK(Send(S,1,Order::EjectCrew)==Result::Accepted);S.Step();
 CHECK(S.State().PoweredDown(1)&&Send(S,1,Order::Move,0,0)==Result::InvalidOrder);
 CHECK(Send(S,B,Order::EjectCrew)==Result::Accepted);S.Step();
 CHECK(S.ApplyHit(C.Field,SymbolId("EnergyBlast_UnitParams"),0,.1f));S.Step();
 const auto Health=C.Health;CHECK(Health>0&&Health<40);
 CHECK(Send(S,C.Field,Order::EnterCrew,0,0,1)==Result::Accepted);
 Until(S,[&]{return C.Unit==1;});CHECK(!S.State().PoweredDown(1)&&!S.Find(1)->Target);
 CHECK(Send(S,1,Order::EjectCrew)==Result::Accepted);S.Step();
 CHECK(C.Field&&C.Health==Health);CHECK(S.ApplyHit(C.Field,SymbolId("EnergyBlast_UnitParams"),0,100));
 S.Step();CHECK(C.Lost&&!C.Health&&S.Economy(0).Snapshot()[4]==Reserved-CombotAssembly::CrewPeople);
 RoundTrip(S);
}

void SurvivorRetreat(){
 auto M=Fixture();
 const auto Far=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),9000,-5000,0);
 const auto Enemy=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),-1800,200,0);
 CHECK(Far&&Enemy);
 const auto B=Bay(M);
 MatchSession Setup;Setup.Begin(M);
 const auto Occupant=Train(Setup);
 CHECK(Send(Setup,B,Order::AssignCrew,0,0,Occupant)==Result::Accepted);Setup.Step();
 M=Setup.State();
 // Start a damaged Combot within missile range and destroy it with a real
 // enemy command, projectile impact and normal simulation update.
 auto& F=const_cast<DevelopmentBattle&>(M.Battle()).World.Fighters[0];
 F.Health[3]=F.HullHealth=1;
 const auto Victim=M.Positions().Find(1);
 const auto Attacker=M.Spawn(1,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CMissileCar"),Victim->X+850,Victim->Y,20);
 CHECK(Attacker);
 MatchSession S;S.Begin(M);
 CHECK(S.Submit({S.Tick()+1,S.State().NextSequence(1),1,Attacker,Order::Target,0,0,1})==Result::Accepted);
 Until(S,[&]{return S.State().IsDead(1);},1200);
 CHECK(S.State().UnitCombatState().Shooters.at(Attacker).Shots>0);
 const auto& C=S.State().AssemblyState().Crews.rbegin()->second;
 CHECK(C.Field&&C.Destination==B&&C.Retreat);FrameContinuation(S.State());
 RoundTrip(S);
 MatchSession Cancel;CHECK(Cancel.Load(S.Save()));
 CHECK(Send(Cancel,C.Field,Order::Stop)==Result::Accepted);Step(Cancel,30);
 CHECK(!Cancel.State().FieldCrew(C.Field)->Destination&&!Cancel.Positions().Find(C.Field)->Moving);
 CHECK(Send(Cancel,C.Field,Order::MoveOnly,-4200,0)==Result::Accepted);Step(Cancel,15);
 CHECK(!Cancel.State().FieldCrew(C.Field)->Destination&&Cancel.Positions().Find(C.Field)->Moving);
 Until(S,[&]{return !C.Field;});CHECK(C.StoredBay==B&&!C.Retreat);
 CHECK(S.State().AssemblyState().Bays.at(B).Crew==Occupant);
 RoundTrip(S);
 CHECK(S.ApplyHit(B,SymbolId("EnergyBlast_UnitParams"),0,100));S.Step();
 CHECK(S.State().IsDead(B)&&C.Field&&!C.Retreat&&!C.StoredBay);
 CHECK(S.State().AssemblyState().Crews.at(Occupant).Field);RoundTrip(S);
 const auto Crews=S.State().AssemblyState().Crews.size();
 CHECK(S.ApplyHit(First,SymbolId("EnergyBlast_UnitParams"),0,100));S.Step();
 CHECK(S.State().IsDead(First)&&S.State().AssemblyState().Crews.size()==Crews);
 auto NoBay=Fixture();
 auto& F2=const_cast<DevelopmentBattle&>(NoBay.Battle()).World.Fighters[0];F2.Health[3]=F2.HullHealth=0;
 NoBay.Step();const auto& Idle=NoBay.AssemblyState().Crews.begin()->second;
 CHECK(Idle.Field&&!Idle.Destination&&!NoBay.Positions().Find(Idle.Field)->Moving);
}

int main(){
 PhysicalCrew();SurvivorRetreat();
 // Real crew production and selected physical parts are prerequisites, not free unit spawns.
 {auto M=Fixture(10000);auto B=Bay(M);MatchSession S;S.Begin(M);Fit(S,B);CHECK(Send(S,B,Order::Assemble,1)==Result::InvalidOrder);const auto Crew=Train(S);CHECK(S.Economy(0).Snapshot()[4]>=CombotAssembly::CrewPeople);CHECK(Send(S,B,Order::AssignCrew,0,0,Crew)==Result::Accepted);S.Step();CHECK(Send(S,B,Order::Assemble,1)==Result::Accepted);Step(S,30);CHECK(S.State().AssemblyState().Bays.at(B).Progress>0);CHECK(Send(S,B,Order::Assemble,0)==Result::Accepted);S.Step();CHECK(!S.State().AssemblyState().Bays.at(B).Running&&S.State().PartsState().Parts.size()==4);CHECK(Send(S,B,Order::Assemble,1)==Result::Accepted);const auto Count=S.Objects().size();Until(S,[&]{return S.Objects().size()>Count;});const auto Unit=S.Objects().rbegin()->first;const int Index=S.State().Battle().Index(Unit);CHECK(Index==4&&S.State().Battle().World.ActiveCount==5);CHECK(S.State().AssemblyState().Crews.at(Crew).Unit==Unit&&S.State().PartsState().Parts.empty());const auto& F=S.State().Battle().World.Fighters[Index];CHECK(F.MaximumHealth[0]==112&&F.MaximumHealth[2]==114&&F.MaximumHealth[3]==179&&F.NativeParts&&F.Mode==2);CHECK(S.Find(Unit)->Target==0&&F.Shots==0);const auto* P=S.Positions().Find(Unit);const int X=P->X,Y=P->Y;CHECK(Send(S,Unit,Order::Move,X+1800,Y)==Result::Accepted);Step(S,25);CHECK(S.Positions().Find(Unit)->X!=X||S.Positions().Find(Unit)->Y!=Y);CHECK(Send(S,Unit,Order::Stop)==Result::Accepted);S.Step();CHECK(S.Find(Unit)->Target==0);CHECK(Send(S,Unit,Order::Weapon,0)==Result::InvalidOrder);CHECK(Send(S,Unit,Order::Stance,1)==Result::InvalidOrder);{StateWriter W;S.State().Battle().Write(W);StateReader R{W.Bytes};DevelopmentBattle D;CHECK(D.Read(R)&&D.Index(Unit)==4&&D.World.Fighters[4].MaximumHealth[3]==179);StateWriter AW;S.State().AssemblyState().Write(AW);StateReader AR{AW.Bytes};CombotAssembly A;CHECK(A.Read(AR)&&A.Crews.at(Crew).Unit==Unit);}const auto* EnemyPosition=S.Positions().Find(4);CHECK(S.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CImagingPole"),EnemyPosition->X+1500,EnemyPosition->Y,0));CHECK(Send(S,Unit,Order::Target,0,0,4)==Result::Accepted);Until(S,[&]{return S.State().Battle().World.Fighters[Index].Attacks>0;},3000);Until(S,[&]{return S.State().Battle().World.Fighters[1].Health[0]<150||S.State().Battle().World.Fighters[1].Health[3]<350;});CHECK(S.State().Battle().World.Fighters[Index].Shots==0);}
 // Torso/legs minimum and optional arms remain genuinely arm-free; no automatic attack.
 {auto M=Fixture(10000);auto B=Bay(M,false);MatchSession S;S.Begin(M);Fit(S,B);auto Crew=Train(S);CHECK(Send(S,B,Order::AssignCrew,0,0,Crew)==Result::Accepted);S.Step();CHECK(Send(S,B,Order::Assemble,1)==Result::Accepted);Until(S,[&]{return S.State().Battle().World.ActiveCount==5;});const auto& F=S.State().Battle().World.Fighters[4];CHECK(!F.ArmAttached&&!F.LeftArmAttached&&F.Health[0]==0&&F.Health[1]==0&&S.Objects().rbegin()->second.Detached==3);Step(S,60);CHECK(F.Attacks==0&&F.Shots==0);}
 // Training cancellation refunds its own investment and does not create manpower.
 {auto M=Fixture(1000);MatchSession S;S.Begin(M);CHECK(Send(S,7,Order::TrainCrew,1)==Result::Accepted);Step(S,60);CHECK(S.State().AssemblyState().Farms.at(7).Progress>0);CHECK(Send(S,7,Order::TrainCrew,-1)==Result::Accepted);S.Step();CHECK(S.State().AssemblyState().Crews.empty()&&std::abs(S.Economy(0).Metajoules()-1000)<.1f);}
 std::puts("PASS physical crews, damage, retained health, survivor retreat/idle/Stop, occupied nearest bay, destroyed shelter, tracked reservations, state31 migration, state32 replay and wire snapshot continuation; queue/cancel, component/crew selection, assembly cancel/consume, fifth combatant movement/explicit melee and optional uninstalled arms; native crew values/advanced parts unfinished");}
