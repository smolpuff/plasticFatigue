#include "Game/MultiplayerScenario.h"
#include <cstdio>
#include <cstdlib>
using namespace FatigueGame;
using FatigueMatch::Kind;using FatigueMatch::Layer;using FatigueMatch::Result;
#define CHECK(c) do{if(!(c)){std::fprintf(stderr,"FAIL %d: %s\n",__LINE__,#c);std::exit(1);}}while(false)
Result Send(MatchState& M,uint32_t Id,Order O,int X=0,int Y=0,uint32_t Target=0,uint8_t Owner=0){return M.Submit({M.Tick()+1,M.NextSequence(Owner),Owner,Id,O,X,Y,Target});}
void Step(MatchState& M,int N){for(int I=0;I<N;++I)M.Step();}
void Compare(MatchState& M,int N){MatchState R;CHECK(R.Load(M.Save())&&R.Hash()==M.Hash());for(int I=0;I<M.Battle().World.ActiveCount;++I)CHECK(R.Battle().World.Elevations[I]==M.Battle().World.Elevations[I]&&R.Battle().World.Flying[I]==M.Battle().World.Flying[I]);for(int I=0;I<N;++I){M.Step();R.Step();CHECK(M.Hash()==R.Hash());}}
int main(){
 GridNavigation G;G.Width=160;G.Cell=150;G.Blocked.resize(25600);G.Occluded.resize(25600);MatchState M;CHECK(MultiplayerScenario(G,M));
 const auto Unit=M.AddDevelopmentCombot(1,0,0),Bay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CRobotAssemblyBay"),0,700,0);CHECK(Unit&&Bay);
 CHECK(!M.CanDirectFlight(Unit)&&!PartCatalog::Starter(SymbolId("CJetPackTorso"))&&PartWeapons::SpecialImplemented(SymbolId("CJetPackTorso")));
 CHECK(Send(M,Unit,Order::Travel,2)==Result::InvalidOrder);
 CHECK(Send(M,Unit,Order::Dock,0,0,Bay)==Result::Accepted);Step(M,60);CHECK(M.DockedAt(Unit)==Bay);
 auto& Parts=const_cast<Workshop&>(M.PartsState());const auto Jet=Parts.Add({SymbolId("CJetPackTorso"),0},0,0,0,700);CHECK(Jet);Parts.Parts.at(Jet).Bay=Bay;
 CHECK(Send(M,Unit,Order::Refit,3,0,Jet)==Result::Accepted);M.Step();CHECK(M.HasJetPack(Unit)&&M.CanDirectFlight(Unit));
 // Surface takeoff is explicit; the torso alone never changes movement mode.
 CHECK(!M.SurfaceJetFlight(Unit)&&M.CanJetFlight(Unit,true));
 CHECK(Send(M,Unit,Order::JetFlight,2)==Result::InvalidOrder);
 CHECK(Send(M,Unit,Order::JetFlight,1,0,0,1)==Result::Ownership);
 const auto Gunner=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),0,1400,0);CHECK(Gunner);
 CHECK(Send(M,Gunner,Order::Target,0,0,Unit,1)==Result::Accepted);M.Step();CHECK(!M.UnitCombatState().Shots.empty());
 const int BeforeTakeoff=M.Battle().World.Fighters[M.Battle().Index(Unit)].HullHealth;
 CHECK(Send(M,Gunner,Order::Stop,0,0,0,1)==Result::Accepted);
 const auto ServiceTruck=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),-5000,5000,30);
 CHECK(ServiceTruck&&Send(M,ServiceTruck,Order::Repair,0,0,Unit)==Result::Accepted);
 CHECK(Send(M,Unit,Order::JetFlight,1)==Result::Accepted);M.Step();CHECK(M.SurfaceJetFlight(Unit)&&M.Airborne(Unit)&&M.CombatHeight(Unit)==1870);
 CHECK(Send(M,ServiceTruck,Order::Repair,0,0,Unit)==Result::InvalidOrder);
 CHECK(!M.BaseState().Jobs.contains(ServiceTruck));
 CHECK(!M.CanDock(Unit,Bay));Compare(M,10);CHECK(M.Battle().World.Fighters[M.Battle().Index(Unit)].HullHealth==BeforeTakeoff);
 auto& Surface=const_cast<LayerWorld&>(M.TerrainState());for(size_t K=0;K<Surface.Tiles[0].size();++K){const auto Q=Surface.Grids[0].Center(int(K));if(std::hypot(double(Q.X-1100),double(Q.Y))<450)Surface.Tiles[0][K]=Ground::Bedrock;}Surface.Rebuild(0);
 const auto Bank=M.Spawn(0,0,Kind::GroundVehicle,Layer::Surface,SymbolId("CEnergyBank"),2500,0,0);CHECK(Bank);
 CHECK(Send(M,Unit,Order::Move,2500,0)==Result::Accepted);M.Step();Compare(M,60);Step(M,180);CHECK(std::abs(M.Positions().Find(Unit)->X-2500)<60);
 CHECK(Send(M,Unit,Order::Stop)==Result::Accepted);M.Step();CHECK(M.SurfaceJetFlight(Unit)&&!M.Positions().Find(Unit)->Moving&&!M.Find(Unit)->Target);
 CHECK(!M.CanJetFlight(Unit,false)&&Send(M,Unit,Order::JetFlight,0)==Result::InvalidOrder);
 const auto Truck=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CHoverTruck"),2500,1000,0);
 const auto AA=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CMissileCar"),2500,1400,0);CHECK(Truck&&AA);
 CHECK(!M.UnitTargetAllowed(Truck,Unit)&&M.UnitTargetAllowed(AA,Unit));
 const auto GunWall=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CMobileWall"),2500,2000,0);
 const auto AirWall=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CMobileWall"),3900,2000,0);CHECK(GunWall&&AirWall);
 CHECK(Send(M,GunWall,Order::InstallWallTurret,0,0,SymbolId("CMobileWallGunTurret"),1)==Result::Accepted);
 CHECK(Send(M,AirWall,Order::InstallWallTurret,0,0,SymbolId("CMobileWallMissileLauncher"),1)==Result::Accepted);Step(M,1800);
 CHECK(!M.WallTurretTarget(GunWall,Unit)&&M.WallTurretTarget(AirWall,Unit));

 const int HP=M.Battle().World.Fighters[M.Battle().Index(Unit)].HullHealth;
 CHECK(Send(M,AA,Order::Target,0,0,Unit,1)==Result::Accepted);Step(M,45);CHECK(M.Battle().World.Fighters[M.Battle().Index(Unit)].HullHealth<HP);
 CHECK(Send(M,AA,Order::Stop,0,0,0,1)==Result::Accepted);CHECK(Send(M,Unit,Order::Stop)==Result::Accepted);M.Step();
 CHECK(Send(M,Unit,Order::Move,4000,0)==Result::Accepted);Step(M,120);CHECK(M.CanJetFlight(Unit,false));
 CHECK(Send(M,Unit,Order::JetFlight,0)==Result::Accepted);M.Step();CHECK(!M.Airborne(Unit)&&!M.SurfaceJetFlight(Unit));
 CHECK(Send(M,Unit,Order::JetFlight,1)==Result::Accepted);CHECK(Send(M,Unit,Order::Move,0,0)==Result::Accepted);Step(M,400);CHECK(std::abs(M.Positions().Find(Unit)->X)<80);CHECK(Send(M,Unit,Order::JetFlight,0)==Result::Accepted);M.Step();
 const auto Commands=M.CommandHistory().size();Compare(M,45);CHECK(M.Positions().Find(Unit)->Battlefield==Layer::Surface&&M.CommandHistory().size()==Commands);
 CHECK(Send(M,Unit,Order::Travel,2,0,0,1)==Result::Ownership);
 CHECK(Send(M,Unit,Order::Travel,1)==Result::InvalidOrder);
 CHECK(Send(M,Unit,Order::Travel,2)==Result::Accepted);M.Step();CHECK(M.TerrainState().InTransit(Unit));Compare(M,10);
 CHECK(Send(M,Unit,Order::Stop)==Result::Accepted);M.Step();CHECK(!M.TerrainState().InTransit(Unit)&&M.Positions().Find(Unit)->Battlefield==Layer::Surface);
 CHECK(Send(M,Unit,Order::Travel,2)==Result::Accepted);M.Step();Compare(M,60);CHECK(M.Positions().Find(Unit)->Battlefield==Layer::Orbit&&M.OrbitalJetFlight(Unit));
 // Default development orbital space here is void; no outpost is required.
 CHECK(M.TerrainState().At(Layer::Orbit,3000,0)==Ground::Void);
 CHECK(Send(M,Unit,Order::Move,3000,0)==Result::Accepted);M.Step();CHECK(M.Find(Unit)->UserMove);Compare(M,60);Step(M,180);
 CHECK(std::abs(M.Positions().Find(Unit)->X-3000)<60&&std::abs(M.Positions().Find(Unit)->Y)<60&&!M.Find(Unit)->Target);
 // Orbital cruise also respects the existing hostile PDS airspace boundary.
 const auto OrbitDefense=M.Spawn(1,1,Kind::GroundVehicle,Layer::Orbit,SymbolId("CPointDefenseSystem"),6000,0,0);CHECK(OrbitDefense);
 CHECK(Send(M,Unit,Order::Move,6000,0)==Result::Accepted);M.Step();Compare(M,25);CHECK(std::abs(M.Positions().Find(Unit)->X-3000)<60&&M.Find(Unit)->UserMove&&M.Find(Unit)->Destination.X==6000&&M.RailState().Defenses.at(OrbitDefense).AirDenials>0);
 CHECK(Send(M,OrbitDefense,Order::Man,0,0,0,1)==Result::Accepted);Step(M,240);CHECK(std::abs(M.Positions().Find(Unit)->X-6000)<60);
 CHECK(Send(M,Unit,Order::Move,3000,0)==Result::Accepted);Step(M,240);CHECK(std::abs(M.Positions().Find(Unit)->X-3000)<60);
 // A fitting bay does not authorize removing flight capability over a gap.
 const auto OrbitBay=M.Spawn(0,0,Kind::GroundVehicle,Layer::Orbit,SymbolId("CRobotAssemblyBay"),3000,700,0);CHECK(OrbitBay);
 CHECK(Send(M,Unit,Order::Dock,0,0,OrbitBay)==Result::Accepted);Step(M,30);CHECK(M.DockedAt(Unit)==OrbitBay);
 const auto Basic=Parts.Add({SymbolId("CBasicTorso"),0},0,2,3000,700);CHECK(Basic);Parts.Parts.at(Basic).Bay=OrbitBay;
 CHECK(!M.CanRefit(Unit,3,Basic)&&Send(M,Unit,Order::Refit,3,0,Basic)==Result::InvalidOrder);
 // Explicit cross-layer arrival waits on hostile PDS, preserving that journey.
 const auto Defense=M.Spawn(1,1,Kind::GroundVehicle,Layer::Surface,SymbolId("CPointDefenseSystem"),3000,0,0);CHECK(Defense);
 CHECK(Send(M,Unit,Order::Travel,0)==Result::Accepted);Step(M,65);CHECK(M.Positions().Find(Unit)->Battlefield==Layer::Orbit&&M.TerrainState().InTransit(Unit));Compare(M,10);
 CHECK(Send(M,Defense,Order::Man,0,0,0,1)==Result::Accepted);Step(M,5);CHECK(M.Positions().Find(Unit)->Battlefield==Layer::Surface&&!M.TerrainState().InTransit(Unit));
 CHECK(!M.Find(Unit)->Target);Compare(M,15);
 // Forged direct flight from a basic torso is rejected after component decode.
 auto Bad=M;CHECK(!Bad.HasJetPack(1));
 auto& Terrain=const_cast<LayerWorld&>(Bad.TerrainState());LayerWork J;J.Entity=1;J.Kind=2;J.To=2;Terrain.Work[1]=J;
 MatchState Restored;CHECK(!Restored.Load(Bad.Save()));
 auto Forged=M;const_cast<PartAbilities&>(Forged.AbilityState()).SurfaceJets.insert(1);CHECK(!Restored.Load(Forged.Save()));
 // Derived combat height affects muzzles/targets; flying participants cannot melee.
 CombatSample::World W;W.CommandTargets[0]=1;W.CommandTargets[1]=0;W.Flying[0]=true;W.Elevations[0]=1400;
 W.Fighters[0].X=0;W.Fighters[0].Y=0;W.Fighters[1].X=450;W.Fighters[1].Y=0;W.Fighters[0].Mode=W.Fighters[1].Mode=2;
 CHECK(W.Muzzle(0).Z==1821&&W.TargetPoint(0,CombatSample::Part::Torso).Z==1870);
 for(int T=0;T<90;++T)W.Step();CHECK(W.Fighters[0].Attacks==0&&W.Fighters[1].Attacks==0);
 // A complete pre-flight-mode v28 match still loads through the old layout.
 MatchState OldMatch;CHECK(MultiplayerScenario(G,OldMatch));auto OldBytes=OldMatch.Save();OldBytes.resize(OldBytes.size()-12);OldBytes[3]=0x53;StateWriter OldFooter;OldFooter.Put(StateHash(OldBytes),8);OldBytes.insert(OldBytes.end(),OldFooter.Bytes.begin(),OldFooter.Bytes.end());CHECK(Restored.Load(OldBytes)&&Restored.AbilityState().SurfaceJets.empty());
 // v28's ability substate had only pulse records, with no surface-flight tail.
 StateWriter Old;Old.Put(0,4);StateReader Legacy{Old.Bytes};PartAbilities LegacyAbilities;CHECK(LegacyAbilities.Read(Legacy,false)&&Legacy.Offset==Old.Bytes.size()&&LegacyAbilities.SurfaceJets.empty());

 std::puts("PASS explicit surface takeoff/hover/landing, airborne damage categories/heights/no melee, fitted Jet Pack surface/orbit travel, gap movement, unsafe refit rejection, PDS denial, legacy codec and snapshots; original parity pending");
}
