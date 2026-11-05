#pragma once
#include "StateCodec.h"
#include "NativeGameData.h"
#include <map>
#include <set>
#include <cmath>
namespace FatigueGame {
// DOCUMENTED_MANUAL: AIL diminishing workforce reduction; Drill capture of
// Hedoth attack/defense/construction. Strengths, stacking/reach/time INFERRED.
struct Technology {
 struct Capture {uint32_t Target=0,Ticks=0;};
 std::map<uint32_t,Capture> Jobs;std::set<uint32_t> Neutral;
 static constexpr int Reach=900,CaptureTicks=90;
 static bool Hedoth(uint32_t T){return T==SymbolId("CAttackEnhancer")||T==SymbolId("CDefenseEnhancer")||T==SymbolId("CConstructionEnhancer");}
 static float Bonus(unsigned Count){return std::min(.75f,1.f-std::pow(.75f,float(Count)));}
 void Write(StateWriter& W)const{W.Put(Neutral.size(),4);for(auto Id:Neutral)W.Put(Id,4);W.Put(Jobs.size(),4);for(const auto& J:Jobs){W.Put(J.first,4);W.Put(J.second.Target,4);W.Put(J.second.Ticks,4);}}
 bool Read(StateReader& R){auto N=R.Get(4);if(N>16384)return false;uint32_t Last=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));if(Id<=Last)return false;Last=Id;Neutral.insert(Id);}N=R.Get(4);if(N>16384)return false;Last=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));Capture C{uint32_t(R.Get(4)),uint32_t(R.Get(4))};if(Id<=Last||!C.Target||C.Ticks>=CaptureTicks)return false;Last=Id;Jobs.emplace(Id,C);}return R.Valid;}
};
}
