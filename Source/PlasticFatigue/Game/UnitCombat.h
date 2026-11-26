#pragma once
#include "NativeGameData.h"
#include "StateCodec.h"
#include <map>
#include <vector>
#include <cmath>
namespace FatigueGame {
// Manual PDF29-31 documents utility trucks, two-missile jeeps, fixed-arc
// artillery, aircraft target categories and no fuel/resupply. Numeric combat,
// projectile bindings and movement below are INFERRED, not original parity.
struct UnitCombat {
 enum : uint8_t {Laser,Bomb,Missile,Shell,Bullet};
 struct Spec {int Minimum=0,Range=0,Reload=0,Speed=0,Salvo=1,Radius=0;uint8_t Kind=Bullet;bool AirTargets=false;const char* Payload=nullptr;};
 static bool Supported(uint32_t T){return T==SymbolId("CHoverJet")||T==SymbolId("CHoverBomber")||T==SymbolId("CMissileCar")||T==SymbolId("CMobileArtillery")||T==SymbolId("CHoverTruck");}
 static bool Aircraft(uint32_t T){return T==SymbolId("CHoverJet")||T==SymbolId("CHoverBomber");}
 static int MovementSpeed(uint32_t T){return T==SymbolId("CHoverJet")?40:T==SymbolId("CHoverBomber")?25:T==SymbolId("CMissileCar")?38:T==SymbolId("CMobileArtillery")?12:30;}
 static Spec Get(uint32_t T){
  if(T==SymbolId("CHoverJet"))return {0,3000,30,400,1,0,Laser,true,"HJLaser_UnitParams"};
  // HoverBomberBomb's native parameter binding is registered but its record
  // has not been recovered. Use the chassis offense only as a qualified fallback.
  if(T==SymbolId("CHoverBomber"))return {0,600,120,100,1,500,Bomb,false,nullptr};
  if(T==SymbolId("CMissileCar"))return {0,3600,60,110,2,0,Missile,true,"Rocket_UnitParams"};
  if(T==SymbolId("CMobileArtillery"))return {1800,6000,90,160,1,300,Shell,false,"MArtillery_UnitParams"};
  if(T==SymbolId("CHoverTruck"))return {0,1400,45,220,1,0,Bullet,false,"HTBullet_UnitParams"};
  return {};
 }
 struct Shooter {int Cooldown=0,Yaw=0;uint32_t Shots=0;bool Defending=false;};
 struct Shot {uint32_t Source=0,Target=0;uint8_t Owner=0,Layer=0,Kind=0;int X=0,Y=0,Z=0,EndX=0,EndY=0,EndZ=0,Age=0,Duration=1,Radius=0;float Mechanical=0,Energy=0;};
 std::map<uint32_t,Shooter> Shooters;std::vector<Shot> Shots;
 void Write(StateWriter& W)const{
  W.Put(Shooters.size(),4);for(const auto& P:Shooters){W.Put(P.first,4);W.Put(uint32_t(P.second.Cooldown),4);W.Put(uint32_t(P.second.Yaw),4);W.Put(P.second.Shots,4);W.Put(P.second.Defending,1);}
  W.Put(Shots.size(),4);for(const auto& S:Shots){W.Put(S.Source,4);W.Put(S.Target,4);W.Put(S.Owner,1);W.Put(S.Layer,1);W.Put(S.Kind,1);for(int V:{S.X,S.Y,S.Z,S.EndX,S.EndY,S.EndZ,S.Age,S.Duration,S.Radius})W.Put(uint32_t(V),4);W.Float(S.Mechanical);W.Float(S.Energy);}
 }
 bool Read(StateReader& R){
  auto N=R.Get(4);if(N>100000)return false;uint32_t Previous=0;
  for(uint64_t I=0;I<N;++I){const auto Id=uint32_t(R.Get(4));Shooter S;S.Cooldown=R.Signed();S.Yaw=R.Signed();S.Shots=uint32_t(R.Get(4));const auto B=R.Get(1);S.Defending=B!=0;if(Id<=Previous||S.Cooldown<0||S.Cooldown>120||S.Yaw<-180||S.Yaw>180||S.Shots>30000000||B>1)return false;Previous=Id;Shooters.emplace(Id,S);}
  N=R.Get(4);if(N>512)return false;
  for(uint64_t I=0;I<N;++I){Shot S;S.Source=uint32_t(R.Get(4));S.Target=uint32_t(R.Get(4));S.Owner=uint8_t(R.Get(1));S.Layer=uint8_t(R.Get(1));S.Kind=uint8_t(R.Get(1));S.X=R.Signed();S.Y=R.Signed();S.Z=R.Signed();S.EndX=R.Signed();S.EndY=R.Signed();S.EndZ=R.Signed();S.Age=R.Signed();S.Duration=R.Signed();S.Radius=R.Signed();S.Mechanical=R.Float();S.Energy=R.Float();if(!S.Source||!S.Target||S.Owner>=8||S.Layer>2||S.Kind>Bullet||S.Age<0||S.Duration<1||S.Duration>2000||S.Age>=S.Duration||S.Radius<0||S.Radius>500||S.Z<0||S.Z>5000||S.EndZ<0||S.EndZ>5000||!std::isfinite(S.Mechanical)||S.Mechanical<0||S.Mechanical>10000||!std::isfinite(S.Energy)||S.Energy<0||S.Energy>10000)return false;for(int V:{S.X,S.Y,S.EndX,S.EndY})if(std::abs(int64_t(V))>100000)return false;Shots.push_back(S);}
  return R.Valid;
 }
};
}
