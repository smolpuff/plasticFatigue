#pragma once
#include "MatchState.h"
namespace FatigueGame {
// Acceptance only: real commands perform pickup, delivery, refit and research.
inline bool ConfigureRecoveryFixture(MatchState& M){auto& E=const_cast<PlayerEconomy&>(M.Economy(0));E.ChangeCapacity(80,10000);E.Thaw(80);E.IncreaseMetajoules(5000);const auto Q=M.Navigation().Inflated(430).Nearest({-5000,-6500});
 for(const auto& P:{std::pair{SymbolId("CRobotAssemblyBay"),NavPoint{Q.X,Q.Y}},std::pair{SymbolId("CResearchFacility"),NavPoint{Q.X+1800,Q.Y-1800}},std::pair{SymbolId("CRobotPartFactory"),NavPoint{Q.X+3600,Q.Y-1800}}})if(!M.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,P.first,P.second.X,P.second.Y,0))return false;
 auto& S=const_cast<FatigueMatch::World&>(M.Positions());const auto Truck=M.Navigation().Inflated(200).Nearest({Q.X-1600,Q.Y+600}),Unit=M.Navigation().Inflated(140).Nearest({Q.X-1800,Q.Y-700});S.SetPosition(13,Truck.X,Truck.Y);S.SetGoal(13,Truck.X,Truck.Y,false);S.SetPosition(1,Unit.X,Unit.Y);S.SetGoal(1,Unit.X,Unit.Y,false);
 auto& Parts=const_cast<Workshop&>(M.PartsState());const auto Part=Parts.Add({SymbolId("CHomingMissilesArm"),1},1,0,Truck.X+300,Truck.Y+200);if(!Part)return false;const_cast<CombotVisuals&>(M.VisualState()).Cargo[Part]=2;return true;
}
}
