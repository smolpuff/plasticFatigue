#pragma once
#include "NativeGameData.h"
#include "StateCodec.h"
#include <map>
#include <vector>
#include <cmath>
namespace FatigueGame {
// DOCUMENTED_MANUAL PDF25: install one of three turrets on a completed column;
// gun/laser target ground, missiles target aircraft. Native costs/times/people
// and WT projectile channels are VERIFIED_RESOURCE. Mount lifecycle, ranges,
// cooldowns, travel speed and stationary-only firing are INFERRED.
struct WallTurrets {
 struct Mount {uint32_t Type=0;uint8_t Owner=0,Slot=0;float Paid=0,Progress=0,People=0;int Cooldown=0;uint32_t Shots=0;};
 struct Shot {uint32_t Source=0,Target=0,Type=0;uint8_t Slot=0,Layer=0;int Age=0,Duration=1,X=0,Y=0,EndX=0,EndY=0;};
 std::map<uint32_t,Mount> Mounts;
 std::vector<Shot> Shots;
 static bool Type(uint32_t T){return T==SymbolId("CMobileWallGunTurret")||T==SymbolId("CMobileWallLaserTurret")||T==SymbolId("CMobileWallMissileLauncher");}
 static bool Air(uint32_t T){return T==SymbolId("CMobileWallMissileLauncher");}
 static bool Laser(uint32_t T){return T==SymbolId("CMobileWallLaserTurret");}
 static const char* Payload(uint32_t T){return Air(T)?"WTMissile_UnitParams":Laser(T)?"WTLaser_UnitParams":"WTBullet_UnitParams";}
 static int Range(uint32_t T){return Air(T)?4500:Laser(T)?3000:3600;}
 static int Reload(uint32_t T){return Air(T)?90:Laser(T)?30:24;}
 static int Speed(uint32_t T){return Air(T)?100:Laser(T)?600:240;}
 float Reserved(uint8_t Owner)const{float N=0;for(const auto& M:Mounts)if(M.second.Owner==Owner)N+=M.second.People;return N;}
 void Write(StateWriter& W)const{
  W.Put(Mounts.size(),4);for(const auto& P:Mounts){const auto& M=P.second;W.Put(P.first,4);W.Put(M.Type,4);W.Put(M.Owner,1);W.Put(M.Slot,1);W.Float(M.Paid);W.Float(M.Progress);W.Float(M.People);W.Put(uint32_t(M.Cooldown),4);W.Put(M.Shots,4);}
  W.Put(Shots.size(),4);for(const auto& S:Shots){W.Put(S.Source,4);W.Put(S.Target,4);W.Put(S.Type,4);W.Put(S.Slot,1);W.Put(S.Layer,1);for(int V:{S.Age,S.Duration,S.X,S.Y,S.EndX,S.EndY})W.Put(uint32_t(V),4);}
 }
 bool Read(StateReader& R){
  auto N=R.Get(4);if(N>16384)return false;uint32_t Previous=0;
  for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));Mount M;M.Type=uint32_t(R.Get(4));M.Owner=uint8_t(R.Get(1));M.Slot=uint8_t(R.Get(1));M.Paid=R.Float();M.Progress=R.Float();M.People=R.Float();M.Cooldown=R.Signed();M.Shots=uint32_t(R.Get(4));const auto* D=EntityTypeCatalog::Parameters(M.Type,M.Slot);
   if(Id<=Previous||!Type(M.Type)||M.Owner>=8||M.Slot>2||!D||!std::isfinite(M.Paid)||M.Paid<0||M.Paid>D->BaseCost||!std::isfinite(M.Progress)||M.Progress<0||M.Progress>1||!std::isfinite(M.People)||M.People!=D->BaseManpower||M.Cooldown<0||M.Cooldown>Reload(M.Type)||M.Shots>10000000)return false;
   Previous=Id;Mounts.emplace(Id,M);
  }
  N=R.Get(4);if(N>512)return false;
  for(uint64_t I=0;I<N;++I){Shot S;S.Source=uint32_t(R.Get(4));S.Target=uint32_t(R.Get(4));S.Type=uint32_t(R.Get(4));S.Slot=uint8_t(R.Get(1));S.Layer=uint8_t(R.Get(1));S.Age=R.Signed();S.Duration=R.Signed();S.X=R.Signed();S.Y=R.Signed();S.EndX=R.Signed();S.EndY=R.Signed();if(!S.Source||!S.Target||!Type(S.Type)||S.Slot>2||S.Layer>2||S.Age<0||S.Age>=S.Duration||S.Duration<1||S.Duration>2000)return false;for(int V:{S.X,S.Y,S.EndX,S.EndY})if(std::abs(int64_t(V))>100000)return false;Shots.push_back(S);}
  return R.Valid;
 }
};
}
