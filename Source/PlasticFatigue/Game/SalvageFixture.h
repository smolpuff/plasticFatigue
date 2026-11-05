#pragma once
#include "MatchState.h"
namespace FatigueGame {
// Packaged acceptance fixture ONLY; normal matches never call this setup.
inline bool ConfigureSalvageFixture(MatchState& M){
 auto& E=const_cast<PlayerEconomy&>(M.Economy(0));E.ChangeCapacity(100,10000);E.Thaw(100);E.IncreaseMetajoules(5000);
 const auto Q=M.Navigation().Inflated(430).Nearest({-3000,-4500});
 const auto Bay=M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CRobotAssemblyBay"),Q.X,Q.Y,0);if(!Bay)return false;
 auto& P=const_cast<Workshop&>(M.PartsState());for(int K=2;K<4;++K){const auto Id=P.Add({SymbolId(K==2?"CBasicLegs":"CBasicTorso"),0},0,0,Q.X,Q.Y);if(!Id)return false;P.Parts.at(Id).Bay=Bay;}
 auto& A=const_cast<CombotAssembly&>(M.AssemblyState());const auto Crew=A.NextCrew++;A.Crews.emplace(Crew,CombotAssembly::Crew{Crew,0,0});E.AllocateManpower(8,CombotAssembly::CrewPeople);
 const auto V=M.Navigation().Inflated(140).Nearest({Q.X+1800,Q.Y+1200});const auto Enemy=M.Spawn(1,1,FatigueMatch::Kind::Combot,FatigueMatch::Layer::Surface,SymbolId("CRobot"),V.X,V.Y,14);if(!Enemy)return false;
 auto& D=const_cast<DevelopmentBattle&>(M.Battle());const int I=D.World.ActiveCount++;D.ExtraIds[I]=Enemy;D.Spawns[I]=V;D.World.Present[I]=true;D.World.Layers[I]=0;auto& F=D.World.Fighters[I];F=CombatSample::Fighter{};F.Id=I+1;F.NativeParts=true;F.Held=true;F.X=V.X;F.Y=V.Y;D.World.CommandTargets[I]=-1;
 const auto EnemyCrew=A.NextCrew++;A.Crews.emplace(EnemyCrew,CombotAssembly::Crew{EnemyCrew,Enemy,1});const_cast<PlayerEconomy&>(M.Economy(1)).AllocateManpower(8,CombotAssembly::CrewPeople);auto& U=A.Units[Enemy];U.Crew=EnemyCrew;
 for(int K=0;K<4;++K){U.Parts[K]={SymbolId(K==0?"CHomingMissilesArm":K==1?"CBasicHandArm":K==2?"CBasicLegs":"CBasicTorso"),1};const auto* Def=EntityTypeCatalog::Parameters(U.Parts[K].Type,1);F.Health[K]=F.MaximumHealth[K]=int(std::lround(Def->MaximumHealth));F.MechanicalShield[K]=Def->MechanicalShield;F.EnergyShield[K]=Def->EnergyShield;if(K<2)F.Weapons[K]=PartWeapons::Get(U.Parts[K].Type,1);}
 F.Health[0]=F.ArmHealth=1;F.HullHealth=F.Health[3]; // One-hit arm isolates actual combat sever path.
 auto& W=const_cast<FatigueMatch::World&>(M.Positions());const auto From=M.Navigation().Inflated(140).Nearest({V.X-1700,V.Y});W.SetPosition(1,From.X,From.Y);W.SetGoal(1,From.X,From.Y,false);D.Spawns[0]=From;
 return true;
}
}
