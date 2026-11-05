#pragma once
#include "MatchState.h"
namespace FatigueGame {
// Acceptance-only opponent: an actual installed foreign arm is severed in combat.
inline bool ConfigureFieldRecoveryFixture(MatchState& M){const auto Q=M.Navigation().Inflated(140).Nearest({-5000,-6500});auto& S=const_cast<FatigueMatch::World&>(M.Positions());S.SetPosition(1,Q.X-600,Q.Y);S.SetGoal(1,Q.X-600,Q.Y,false);S.SetPosition(4,Q.X+3000,Q.Y-800);S.SetGoal(4,Q.X+3000,Q.Y-800,false);
 const auto V=M.Navigation().Inflated(140).Nearest({Q.X+1200,Q.Y});const auto Enemy=M.Spawn(1,1,FatigueMatch::Kind::Combot,FatigueMatch::Layer::Surface,SymbolId("CRobot"),V.X,V.Y,14);if(!Enemy)return false;
 auto& D=const_cast<DevelopmentBattle&>(M.Battle());const int I=D.World.ActiveCount++;D.ExtraIds[I]=Enemy;D.Spawns[I]=V;D.World.Present[I]=true;D.World.Layers[I]=0;D.World.CommandTargets[I]=-1;D.World.Fighters[1].Held=true;auto& F=D.World.Fighters[I];F=CombatSample::Fighter{};F.Id=I+1;F.X=V.X;F.Y=V.Y;F.NativeParts=true;F.Held=true;
 auto& A=const_cast<CombotAssembly&>(M.AssemblyState());const auto Crew=A.NextCrew++;A.Crews.emplace(Crew,CombotAssembly::Crew{Crew,Enemy,1});const_cast<PlayerEconomy&>(M.Economy(1)).AllocateManpower(8,CombotAssembly::CrewPeople);auto& U=A.Units[Enemy];U.Crew=Crew;
 for(int K=0;K<4;++K){U.Parts[K]={SymbolId(K==0?"CHomingMissilesArm":K==1?"CBasicHandArm":K==2?"CBasicLegs":"CBasicTorso"),1};const auto* P=EntityTypeCatalog::Parameters(U.Parts[K].Type,1);F.Health[K]=F.MaximumHealth[K]=int(std::lround(P->MaximumHealth));F.MechanicalShield[K]=P->MechanicalShield;F.EnergyShield[K]=P->EnergyShield;if(K<2)F.Weapons[K]=PartWeapons::Get(U.Parts[K].Type,1);}F.Health[0]=F.ArmHealth=1;F.HullHealth=F.Health[3];F.Mode=1;F.RangedWeapon=CombatSample::Weapon::Missile;
 const_cast<CombotVisuals&>(M.VisualState()).Units[Enemy]={2,2,2,2};return true;
}
}
