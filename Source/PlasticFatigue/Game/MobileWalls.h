#pragma once
#include "GridNavigation.h"
#include <vector>
namespace FatigueGame {
// DOCUMENTED_MANUAL PDF24: stationary columns connect, move without turning,
// and lose protection while moving. Dimensions/speed/alignment are INFERRED.
struct MobileWalls {
 static constexpr int Speed=6,Radius=430,LinkReach=1700,Alignment=75,HalfThickness=65;
 struct Column {uint32_t Id;uint8_t Owner,Layer;NavPoint Position;};
 struct Section {uint32_t A,B;uint8_t Layer;NavPoint From,To;};
 static double DistanceSquared(NavPoint P,NavPoint A,NavPoint B){
  const double X=B.X-A.X,Y=B.Y-A.Y,N=X*X+Y*Y;
  const double T=N?std::clamp(((P.X-A.X)*X+(P.Y-A.Y)*Y)/N,0.,1.):0.;
  const double DX=P.X-A.X-T*X,DY=P.Y-A.Y-T*Y;return DX*DX+DY*DY;
 }
 static std::vector<Section> Sections(const std::vector<Column>& Columns){
  std::vector<Section> Out;
  for(const auto& A:Columns){
   const Column* Best[4]={};int Distances[4]={INT32_MAX,INT32_MAX,INT32_MAX,INT32_MAX};
   for(const auto& B:Columns){if(A.Id==B.Id||A.Owner!=B.Owner||A.Layer!=B.Layer)continue;
    const int DX=B.Position.X-A.Position.X,DY=B.Position.Y-A.Position.Y;
    const bool AlongX=std::abs(DY)<=Alignment&&std::abs(DX)>Radius*2&&std::abs(DX)<=LinkReach;
    const bool AlongY=std::abs(DX)<=Alignment&&std::abs(DY)>Radius*2&&std::abs(DY)<=LinkReach;
    if(!AlongX&&!AlongY)continue;const int Direction=AlongX?(DX>0?0:1):(DY>0?2:3),Distance=AlongX?std::abs(DX):std::abs(DY);
    if(Distance<Distances[Direction]){Distances[Direction]=Distance;Best[Direction]=&B;}
   }
   for(auto* B:Best)if(B&&A.Id<B->Id)Out.push_back({A.Id,B->Id,A.Layer,A.Position,B->Position});
  }
  return Out;
 }
};
}
