#pragma once
#include "../CombatSampleSim.h"
#include "StateCodec.h"
#include "GridNavigation.h"
#include <set>
namespace FatigueGame {
// Explicitly provisional sample combat, reused in the authoritative development
// match. Its balance/AI/part rules are not original-game parity.
struct DevelopmentBattle {
 bool Enabled=false;uint32_t Blue=1,Red=4;uint64_t Revision=0;
 CombatSample::World World;
 std::array<uint32_t,CombatSample::MaxFighters> ExtraIds{};
 std::array<NavPoint,CombatSample::MaxFighters> Spawns{};
 struct Cue {uint64_t Sequence=0;CombatSample::Event Event{};};
 uint64_t NextCue=0;std::vector<Cue> Cues;
 struct StructureShot {uint32_t Target=0;CombatSample::Projectile Visual;};
 std::vector<StructureShot> StructureShots;
 int Index(uint32_t Id)const{if(!Enabled||!Id)return -1;for(int I=0;I<World.ActiveCount;++I)if(Entity(I)==Id)return I;return -1;}
 uint32_t Entity(int I)const{return I==0?Blue:I==1?Red:I<4?uint32_t(I):ExtraIds[I];}
 void Add(CombatSample::Event Event){Cues.push_back({++NextCue,Event});if(Cues.size()>256)Cues.erase(Cues.begin());}
 static void ArmWrite(StateWriter& W,const CombatSample::ArmWeapon& A){W.Put(A.Enabled,1);W.Put(uint8_t(A.Kind),1);W.Float(A.Mechanical);W.Float(A.Energy);W.Float(A.MeleeMechanical);W.Float(A.MeleeEnergy);for(int V:{A.Cooldown,A.Speed,A.Range})W.Put(uint32_t(V),4);W.Put(A.Guided,1);}
 static CombatSample::ArmWeapon ArmRead(StateReader& R,bool Guidance=true){CombatSample::ArmWeapon A;auto On=R.Get(1);A.Enabled=On!=0;A.Kind=CombatSample::Weapon(R.Get(1));A.Mechanical=R.Float();A.Energy=R.Float();A.MeleeMechanical=R.Float();A.MeleeEnergy=R.Float();A.Cooldown=R.Signed();A.Speed=R.Signed();A.Range=R.Signed();const auto G=Guidance?R.Get(1):1;A.Guided=G!=0;if(G>1)R.Valid=false;if(!std::isfinite(A.MeleeMechanical)||!std::isfinite(A.MeleeEnergy)||A.MeleeMechanical<0||A.MeleeEnergy<0||A.MeleeMechanical>10000||A.MeleeEnergy>10000||On>1||uint8_t(A.Kind)>2||!std::isfinite(A.Mechanical)||!std::isfinite(A.Energy)||A.Mechanical<0||A.Mechanical>10000||A.Energy<0||A.Energy>10000||A.Cooldown<0||A.Cooldown>10000||A.Speed<0||A.Speed>10000||A.Range<0||A.Range>100000||(A.Enabled&&(!A.Cooldown||!A.Speed||!A.Range)))R.Valid=false;return A;}
 static void PayloadWrite(StateWriter& W,const CombatSample::Projectile& P){W.Float(P.Mechanical);W.Float(P.Energy);W.Put(uint32_t(P.Speed),4);W.Put(P.Carpet?2:P.Ballistic?1:0,1);W.Put(P.Guided,1);}
 static bool PayloadRead(StateReader& R,CombatSample::Projectile& P,bool Guidance=true,bool Carpet=true){P.Mechanical=R.Float();P.Energy=R.Float();P.Speed=R.Signed();auto B=R.Get(1);P.Ballistic=B!=0;P.Carpet=B==2;const auto G=Guidance?R.Get(1):1;P.Guided=G!=0;return R.Valid&&G<=1&&B<=(Carpet?2u:1u)&&(!P.Carpet||!P.Guided)&&!(P.Ballistic&&P.Missile)&&std::isfinite(P.Mechanical)&&std::isfinite(P.Energy)&&(P.Mechanical==-1||P.Mechanical>=0)&&P.Mechanical<=10000&&P.Energy>=0&&P.Energy<=10000&&P.Speed>=0&&P.Speed<=10000&&(P.Mechanical<0||P.Speed>0);}
 static void Point(StateWriter& W,CombatSample::Point P){W.Put(uint32_t(P.X),4);W.Put(uint32_t(P.Y),4);W.Put(uint32_t(P.Z),4);}
 static CombatSample::Point Point(StateReader& R){return {R.Signed(),R.Signed(),R.Signed()};}
 void Write(StateWriter& W)const {
  W.Put(Enabled,1);W.Put(Blue,4);W.Put(Red,4);W.Put(Revision,8);W.Put(NextCue,8);if(!Enabled)return;W.Put(World.ActiveCount,1);for(int I=4;I<World.ActiveCount;++I)W.Put(ExtraIds[I],4);
  for(int K=0;K<World.ActiveCount;++K){auto P=Spawns[K];W.Put(uint32_t(P.X),4);W.Put(uint32_t(P.Y),4);}W.Put(World.Tick,4);W.Put(World.NextProjectileId,4);W.Put(World.Manual,1);W.Put(uint32_t(World.MoveX),4);W.Put(uint32_t(World.MoveY),4);
  for(int K=0;K<World.ActiveCount;++K){const auto& F=World.Fighters[K];
   for(int V:{F.Id,F.X,F.Facing,F.ArmHealth,F.Y,F.YawDegrees,F.HullHealth,F.VX,F.VY,F.ShotCooldown,F.AttackAge,F.AttackStyle,F.LastShot,F.LastHit,F.Shots,F.Attacks,F.Mode,F.GoalX,F.GoalY,F.LastDamage})W.Put(uint32_t(V),4);
   for(int V:F.Health)W.Put(uint32_t(V),4);for(int V:F.MaximumHealth)W.Put(uint32_t(V),4);W.Put(F.NativeParts,1);for(float V:F.MechanicalShield)W.Float(V);for(float V:F.EnergyShield)W.Float(V);W.Float(F.MeleeMechanical);W.Float(F.MeleeEnergy);W.Put(F.ActiveArm,1);W.Put(F.LastFiredArm,1);for(auto A:F.Weapons)ArmWrite(W,A);
   for(bool V:{F.ArmAttached,F.LeftArmAttached,F.LegsAttached,F.MoveOrder,F.Held})W.Put(V,1);W.Put(uint8_t(F.RangedWeapon),1);W.Put(uint8_t(F.LastDamagedPart),1);
  }
  W.Put(World.Projectiles.size(),4);for(const auto& P:World.Projectiles){for(int V:{P.Id,P.Shooter,P.Target,P.Age,P.Duration})W.Put(uint32_t(V),4);Point(W,P.Start);Point(W,P.End);Point(W,P.Position);Point(W,P.Previous);W.Put(P.Active,1);W.Put(uint8_t(P.TargetPart),1);W.Put(P.Missile,1);W.Put(P.Layer,1);PayloadWrite(W,P);}
  W.Put(Cues.size(),4);for(const auto& C:Cues){W.Put(C.Sequence,8);const auto& E=C.Event;W.Put(uint8_t(E.Type),1);for(int V:{E.Source,E.Target,E.Damage})W.Put(uint32_t(V),4);Point(W,E.Position);W.Put(uint8_t(E.Component),1);W.Put(E.Layer,1);W.Put(uint32_t(E.WeaponKind),4);}
  W.Put(StructureShots.size(),4);for(const auto& S:StructureShots){W.Put(S.Target,4);const auto& P=S.Visual;for(int V:{P.Id,P.Shooter,P.Age,P.Duration})W.Put(uint32_t(V),4);Point(W,P.Start);Point(W,P.End);Point(W,P.Position);Point(W,P.Previous);W.Put(P.Missile,1);W.Put(P.Layer,1);PayloadWrite(W,P);}
 }
 bool Read(StateReader& R,bool Extended=true,bool Layered=true,bool Structures=true,bool Dynamic=true,bool Weaponized=true,bool Guidance=true,bool Carpet=true) {
  auto Bool=[&](){const auto V=R.Get(1);if(V>1)R.Valid=false;return V!=0;};Enabled=Bool();Blue=uint32_t(R.Get(4));Red=uint32_t(R.Get(4));Revision=R.Get(8);NextCue=R.Get(8);if(!Enabled)return R.Valid;
  World.ActiveCount=Extended?int(R.Get(1)):2;if(World.ActiveCount<2||World.ActiveCount>CombatSample::MaxFighters||(!Dynamic&&World.ActiveCount!=2&&World.ActiveCount!=4))return false;if(Dynamic){std::set<uint32_t> Seen{Blue,Red,2,3};for(int I=4;I<World.ActiveCount;++I){ExtraIds[I]=uint32_t(R.Get(4));if(!ExtraIds[I]||!Seen.insert(ExtraIds[I]).second)return false;}}for(int K=0;K<World.ActiveCount;++K){auto& P=Spawns[K];P.X=R.Signed();P.Y=R.Signed();if(std::abs(int64_t(P.X))>100000||std::abs(int64_t(P.Y))>100000)return false;}World.Tick=R.Signed();World.NextProjectileId=R.Signed();World.Manual=Bool();World.MoveX=R.Signed();World.MoveY=R.Signed();if(!Blue||!Red||Blue==Red||World.Tick<0||World.NextProjectileId<1||std::abs(int64_t(World.MoveX))>1000||std::abs(int64_t(World.MoveY))>1000)return false;
  for(int K=0;K<World.ActiveCount;++K){auto& F=World.Fighters[K];
   for(int* V:{&F.Id,&F.X,&F.Facing,&F.ArmHealth,&F.Y,&F.YawDegrees,&F.HullHealth,&F.VX,&F.VY,&F.ShotCooldown,&F.AttackAge,&F.AttackStyle,&F.LastShot,&F.LastHit,&F.Shots,&F.Attacks,&F.Mode,&F.GoalX,&F.GoalY,&F.LastDamage})*V=R.Signed();
   for(auto& HP:F.Health){HP=R.Signed();if(HP<0||HP>10000)return false;}if(Dynamic){for(auto& HP:F.MaximumHealth){HP=R.Signed();if(HP<0||HP>10000)return false;}F.NativeParts=Bool();for(auto* Values:{&F.MechanicalShield,&F.EnergyShield})for(auto& V:*Values){V=R.Float();if(!std::isfinite(V)||V<0||V>1)return false;}F.MeleeMechanical=R.Float();F.MeleeEnergy=R.Float();if(!std::isfinite(F.MeleeMechanical)||!std::isfinite(F.MeleeEnergy)||F.MeleeMechanical<0||F.MeleeEnergy<0||F.MeleeMechanical>10000||F.MeleeEnergy>10000)return false;}
   if(Weaponized){F.ActiveArm=int(R.Get(1));F.LastFiredArm=int(R.Get(1));for(auto& A:F.Weapons)A=ArmRead(R,Guidance);if(F.ActiveArm>1||F.LastFiredArm>1)return false;}
   F.ArmAttached=Bool();F.LeftArmAttached=Bool();F.LegsAttached=Bool();F.MoveOrder=Bool();F.Held=Bool();F.RangedWeapon=CombatSample::Weapon(R.Get(1));F.LastDamagedPart=CombatSample::Part(R.Get(1));
   if(F.Id<1||F.Id>CombatSample::MaxFighters||std::abs(int64_t(F.X))>100000||std::abs(int64_t(F.Y))>100000||std::abs(int64_t(F.GoalX))>100000||std::abs(int64_t(F.GoalY))>100000||std::abs(int64_t(F.VX))>1000||std::abs(int64_t(F.VY))>1000||F.YawDegrees<-180||F.YawDegrees>180||F.Mode<0||F.Mode>2||F.AttackAge<-1||F.AttackAge>43||F.AttackStyle<0||F.AttackStyle>2||F.HullHealth!=F.Health[3]||F.ArmHealth!=F.Health[0]||uint8_t(F.RangedWeapon)>(Weaponized?2:1)||uint8_t(F.LastDamagedPart)>3)return false;
  }
  if(World.Tick>7200000||World.NextProjectileId>10000000||World.Fighters[0].Id!=1||World.Fighters[1].Id!=2||Revision>1000000000||NextCue>1000000000000ULL)return false;
  for(int K=0;K<World.ActiveCount;++K){const auto& F=World.Fighters[K];if(F.ShotCooldown<0||F.ShotCooldown>10000||F.LastShot<-100||F.LastShot>World.Tick||F.LastHit<-100||F.LastHit>World.Tick||F.Shots<0||F.Shots>World.Tick+1||F.Attacks<0||F.Attacks>World.Tick+1||F.LastDamage<0||F.LastDamage>10000)return false;for(int I=0;I<4;++I)if(F.Health[I]>F.MaximumHealth[I])return false;if(F.ArmAttached!=(F.Health[0]>0)||F.LeftArmAttached!=(F.Health[1]>0)||F.LegsAttached!=(F.Health[2]>0))return false;}
  auto SafePoint=[](CombatSample::Point P){return std::abs(int64_t(P.X))<=200000&&std::abs(int64_t(P.Y))<=200000&&std::abs(int64_t(P.Z))<=200000;};
  World.Projectiles.clear();auto N=R.Get(4);if(N>512)return false;int PreviousId=0;for(uint64_t I=0;I<N;++I){CombatSample::Projectile P;for(int* V:{&P.Id,&P.Shooter,&P.Target,&P.Age,&P.Duration})*V=R.Signed();P.Start=Point(R);P.End=Point(R);P.Position=Point(R);P.Previous=Point(R);P.Active=Bool();P.TargetPart=CombatSample::Part(R.Get(1));P.Missile=Bool();P.Layer=Layered?int(R.Get(1)):0;if(Weaponized&&!PayloadRead(R,P,Guidance,Carpet))return false;if(P.Layer<0||P.Layer>2||P.Id<=PreviousId||P.Id>=World.NextProjectileId||P.Shooter<0||P.Shooter>=World.ActiveCount||P.Target<0||P.Target>=World.ActiveCount||P.Age<0||P.Age>121||P.Duration<1||P.Duration>10000||uint8_t(P.TargetPart)>3||!SafePoint(P.Start)||!SafePoint(P.End)||!SafePoint(P.Position)||!SafePoint(P.Previous))return false;PreviousId=P.Id;World.Projectiles.push_back(P);}
  World.PendingSevers.clear();World.Events.clear();Cues.clear();N=R.Get(4);if(N>256)return false;uint64_t Previous=0;
  for(uint64_t I=0;I<N;++I){Cue C;C.Sequence=R.Get(8);auto& E=C.Event;E.Type=CombatSample::EventType(R.Get(1));E.Source=R.Signed();E.Target=R.Signed();E.Damage=R.Signed();E.Position=Point(R);E.Component=CombatSample::Part(R.Get(1));E.Layer=Layered?int(R.Get(1)):0;if(Weaponized){E.WeaponKind=R.Signed();if(E.WeaponKind<-1||E.WeaponKind>(Carpet?3:2))return false;}if(E.Layer<0||E.Layer>2||!C.Sequence||C.Sequence<=Previous||C.Sequence>NextCue||uint8_t(E.Type)>5||E.Source<0||E.Source>World.ActiveCount||E.Target<0||E.Target>World.ActiveCount||E.Damage<0||E.Damage>10000||uint8_t(E.Component)>3||!SafePoint(E.Position))return false;Previous=C.Sequence;Cues.push_back(C);}
  StructureShots.clear();if(Structures){const auto Count=R.Get(4);if(Count>512)return false;int PreviousShot=0;for(uint64_t I=0;I<Count;++I){StructureShot S;S.Target=uint32_t(R.Get(4));auto& P=S.Visual;P.Id=R.Signed();P.Shooter=R.Signed();P.Age=R.Signed();P.Duration=R.Signed();P.Start=Point(R);P.End=Point(R);P.Position=Point(R);P.Previous=Point(R);P.Missile=Bool();P.Layer=int(R.Get(1));if(Weaponized&&!PayloadRead(R,P,Guidance,Carpet))return false;if(!S.Target||P.Id<=PreviousShot||P.Id>=World.NextProjectileId||P.Shooter<0||P.Shooter>=World.ActiveCount||P.Age<0||P.Duration<1||P.Duration>2000||P.Age>P.Duration||P.Layer>2||!SafePoint(P.Start)||!SafePoint(P.End)||!SafePoint(P.Position)||!SafePoint(P.Previous))return false;PreviousShot=P.Id;StructureShots.push_back(S);}}
  return R.Valid;
 }
};
}
