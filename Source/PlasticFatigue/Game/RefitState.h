#pragma once
#include "StateCodec.h"
#include <map>
namespace FatigueGame {
// Explicit unit -> assembly-bay return orders; no autonomous fitting/dispatch.
struct RefitState {
 static constexpr int Reach=900,FieldReach=450;
 struct FieldJob{uint32_t Part=0;uint8_t Slot=0;};
 std::map<uint32_t,FieldJob> Field;
 std::map<uint32_t,uint32_t> Bays,Revisions;
 void Write(StateWriter& W)const{W.Put(Bays.size(),4);for(const auto& P:Bays){W.Put(P.first,4);W.Put(P.second,4);}W.Put(Revisions.size(),4);for(const auto& P:Revisions){W.Put(P.first,4);W.Put(P.second,4);}W.Put(Field.size(),4);for(const auto& P:Field){W.Put(P.first,4);W.Put(P.second.Part,4);W.Put(P.second.Slot,1);}}
 bool Read(StateReader& R,bool FieldFields=true){const auto N=R.Get(4);if(N>128)return false;uint32_t Previous=0;for(uint64_t I=0;I<N;++I){const auto U=uint32_t(R.Get(4)),B=uint32_t(R.Get(4));if(U<=Previous||!B)return false;Previous=U;Bays.emplace(U,B);}const auto Count=R.Get(4);if(Count>128)return false;Previous=0;for(uint64_t I=0;I<Count;++I){const auto U=uint32_t(R.Get(4)),V=uint32_t(R.Get(4));if(U<=Previous||!V)return false;Previous=U;Revisions.emplace(U,V);}if(FieldFields){const auto CountField=R.Get(4);if(CountField>128)return false;Previous=0;for(uint64_t I=0;I<CountField;++I){const auto U=uint32_t(R.Get(4)),Part=uint32_t(R.Get(4));const auto Slot=uint8_t(R.Get(1));if(U<=Previous||!Part||Slot>1)return false;Previous=U;Field.emplace(U,FieldJob{Part,Slot});}}return R.Valid;}
};
}
