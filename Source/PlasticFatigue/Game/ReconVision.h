#pragma once
#include "../MatchWorld.h"
#include <vector>
#include <cstdlib>
namespace FatigueGame {
// DOCUMENTED_MANUAL PDF16/24: circular surface coverage, fog returns on loss.
// INFERRED: radii, active-staff requirement and center-point detection.
// Manual PDF15/37/39 also establishes underground shroud and recon-component roles.
// Those use ExplorationState/MatchState; exact source algorithms remain unverified.
struct ReconVision {
 struct Source {int X=0,Y=0,Radius=0;};
 static constexpr int MobileRadius=2400,StructureRadius=2000,PoleRadius=4000;
 static bool Covers(const std::vector<Source>& Sources,int X,int Y){for(const auto& S:Sources){const int64_t DX=int64_t(X)-S.X,DY=int64_t(Y)-S.Y;if(std::abs(DX)>S.Radius||std::abs(DY)>S.Radius)continue;if(DX*DX+DY*DY<=int64_t(S.Radius)*S.Radius)return true;}return false;}
};
}
