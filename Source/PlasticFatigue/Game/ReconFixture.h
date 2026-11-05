#pragma once
#include "MatchState.h"
namespace FatigueGame {
// Acceptance inventory only. Normal play must manufacture/select/train explicitly.
inline bool SeedReconInventory(MatchState& M){auto& E=const_cast<PlayerEconomy&>(M.Economy(0));E.ChangeCapacity(20,5000);E.Thaw(20);E.IncreaseMetajoules(2000);
 const auto Q=M.Navigation().Inflated(430).Nearest({-9000,8000});const auto Bay=M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CRobotAssemblyBay"),Q.X,Q.Y,0);if(!Bay)return false;
 auto& A=const_cast<CombotAssembly&>(M.AssemblyState());auto& P=const_cast<Workshop&>(M.PartsState());const auto Crew=A.NextCrew++;if(!E.AllocateManpower(8,CombotAssembly::CrewPeople).Accepted)return false;A.Crews.emplace(Crew,CombotAssembly::Crew{Crew,0,0});
 for(int K=0;K<4;++K){const auto Id=P.Add({SymbolId(K<2?"CBasicHandArm":K==2?"CReconLegs":"CReconTorso"),0},0,0,Q.X,Q.Y);if(!Id)return false;P.Parts.at(Id).Bay=Bay;}
 auto& Terrain=const_cast<LayerWorld&>(M.TerrainState());Terrain.OpenArea(1,Q,2000);
 return M.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Underground,SymbolId("CHoverTruck"),Q.X,Q.Y+800,0)!=0;
}
}
