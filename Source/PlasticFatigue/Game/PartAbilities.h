#pragma once
#include "StateCodec.h"
#include <map>
#include <set>
#include <cstdlib>
namespace FatigueGame {
// DOCUMENTED_MANUAL PDF41: enemy-only upward cylinder from Power Pulse Legs.
// Explicit activation, radius/cooldown and vertical extent are INFERRED.
struct PartAbilities {
 static constexpr int PulseRadius=2400,PulseCooldown=600;
 struct Pulse {uint64_t ReadyAt=0;int X=0,Y=0;uint8_t Layer=0;};
 std::map<uint32_t,Pulse> Pulses;
 std::set<uint32_t> SurfaceJets; // Explicit takeoff persists through Move/Stop; landing is a separate order.
 void Write(StateWriter& W)const{W.Put(Pulses.size(),4);for(const auto& P:Pulses){W.Put(P.first,4);W.Put(P.second.ReadyAt,8);W.Put(uint32_t(P.second.X),4);W.Put(uint32_t(P.second.Y),4);W.Put(P.second.Layer,1);}W.Put(SurfaceJets.size(),4);for(auto Id:SurfaceJets)W.Put(Id,4);}
 bool Read(StateReader& R,bool SurfaceFlight=true){const auto N=R.Get(4);if(N>128)return false;uint32_t Previous=0;for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));Pulse P;P.ReadyAt=R.Get(8);P.X=R.Signed();P.Y=R.Signed();P.Layer=uint8_t(R.Get(1));if(Id<=Previous||!P.ReadyAt||P.ReadyAt>10000000000ULL||std::abs(int64_t(P.X))>100000||std::abs(int64_t(P.Y))>100000||P.Layer>2)return false;Previous=Id;Pulses.emplace(Id,P);}if(SurfaceFlight){const auto Count=R.Get(4);if(Count>128)return false;Previous=0;for(uint64_t I=0;I<Count;++I){const auto Id=uint32_t(R.Get(4));if(Id<=Previous)return false;Previous=Id;SurfaceJets.insert(Id);}}return R.Valid;}
};
}
