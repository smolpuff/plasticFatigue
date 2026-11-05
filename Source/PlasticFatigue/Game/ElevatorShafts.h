#pragma once
#include "StateCodec.h"
#include "NativeGameData.h"
#include <map>
#include <algorithm>
#include <set>
namespace FatigueGame {
// Manual: Drill Truck construction and paired surface/underground transport.
// INFERRED: one shared cost/health/progress, shared transit capacity, chamber size.
struct ElevatorShafts {
 static constexpr int ChamberRadius=1400;
 std::map<uint32_t,uint32_t> Peers;std::set<uint32_t> Opened;
 static bool Type(uint32_t T){return T==SymbolId("CSurfaceElevator")||T==SymbolId("CUndergroundElevator");}
 bool Contains(uint32_t Id)const{return Peers.contains(Id);}
 uint32_t Root(uint32_t Id)const{auto I=Peers.find(Id);return I==Peers.end()?Id:std::min(Id,I->second);}
 uint32_t Peer(uint32_t Id)const{auto I=Peers.find(Id);return I==Peers.end()?0:I->second;}
 bool Mirror(uint32_t Id)const{return Root(Id)!=Id;}
 void Add(uint32_t A,uint32_t B){Peers[A]=B;Peers[B]=A;}
 void Write(StateWriter& W)const{W.Put(Peers.size()/2,4);for(const auto& P:Peers)if(P.first<P.second){W.Put(P.first,4);W.Put(P.second,4);W.Put(Opened.contains(P.first),1);}}
 bool Read(StateReader& R){auto N=R.Get(4);if(N>510)return false;uint32_t Previous=0;for(uint64_t I=0;I<N;++I){auto A=uint32_t(R.Get(4)),B=uint32_t(R.Get(4));auto Open=R.Get(1);if(A<=Previous||B<=A||Open>1||Peers.contains(A)||Peers.contains(B))return false;Previous=A;Add(A,B);if(Open)Opened.insert(A);}return R.Valid;}
};
}
