#pragma once
// Sample implementation of autonomous RTS combat. Native timing, statistics,
// hit volumes, amputations and AI remain UNKNOWN, not original parity.
#include <array>
#include <vector>
#include <cstdint>
#include <cmath>
#include <algorithm>
#include <functional>
#include <utility>
namespace CombatSample {
constexpr int TickRate=30;
constexpr int MaxFighters=128; // Development match capacity, not a recovered original limit.
enum class Phase { Ranged,Approach,Melee,Complete };
enum class EventType { Shot,ProjectileHit,MeleeHit,ArmSevered,AttackStarted,Destroyed };
enum class Part { RightArm,LeftArm,Legs,Torso };
enum class Weapon { Energy,Missile,Ballistic };
// Derived from the fitted arm recipe, including on snapshot restore.
enum class ArmRole : uint8_t { Standard, Katana, Axe, KineticShield, EnergyShield, ArmorFist, LaserSword, HammerHand, BladeFist, RotaryBlade, ElectroGrip, PowerFist, CarpetBomb, EnergyBlaster, HomingMissiles };
struct ArmWeapon {bool Enabled=false;Weapon Kind=Weapon::Energy;float Mechanical=0,Energy=0,MeleeMechanical=0,MeleeEnergy=0;int Cooldown=0,Speed=0,Range=0;bool Guided=true;ArmRole Role=ArmRole::Standard;};
struct Point { int X=0,Y=0,Z=0; };
struct Fighter {
 int Id=0,X=0,Facing=1,ArmHealth=150;bool ArmAttached=true;
 int Y=0,YawDegrees=0,HullHealth=350;bool LeftArmAttached=true,LegsAttached=true;
 std::array<int,4> Health={150,150,220,350},MaximumHealth={150,150,220,350};
 std::array<ArmWeapon,2> Weapons{};int ActiveArm=0,LastFiredArm=0;
 bool NativeParts=false;std::array<float,4> MechanicalShield{},EnergyShield{};float MeleeMechanical=0,MeleeEnergy=0;
 int VX=0,VY=0,ShotCooldown=0,AttackAge=-1,AttackStyle=0,LastShot=-100,LastHit=-100,Shots=0,Attacks=0;
 int Mode=0; // 0 all, 1 ranged, 2 melee
 bool MoveOrder=false;int GoalX=0,GoalY=0;
 Weapon RangedWeapon=Weapon::Energy;bool Held=false;int LastDamage=0;Part LastDamagedPart=Part::Torso;
 float HealthFraction()const {if(HullHealth<=0)return 0;int Current=0,Maximum=0;for(int P=0;P<4;++P){Current+=Health[P];Maximum+=MaximumHealth[P];}return Maximum>0?std::clamp(float(Current)/Maximum,0.f,1.f):0.f;}
};
struct Projectile {
 int Id=0,Shooter=0,Target=0,Age=0,Duration=1;Point Start,End,Position;bool Active=true;
 Part TargetPart=Part::Torso;Point Previous;bool Missile=false;int Layer=0;float Mechanical=-1,Energy=0;int Speed=0;bool Ballistic=false,Guided=true,Carpet=false;
};
struct Event { EventType Type;int Source,Target,Damage;Point Position;Part Component=Part::Torso;int Layer=0;int WeaponKind=-1; };
class World {
public:
 int Tick=0,NextProjectileId=1;int ActiveCount=2;std::array<Fighter,MaxFighters> Fighters;
 std::array<bool,MaxFighters> Present={true,true,true,true};
 std::array<bool,MaxFighters> Flying{}; // Derived from authoritative fitted-part flight state.
 std::array<int,MaxFighters> Elevations{}; // Derived presentation/combat altitude, not independent saved inputs.
 std::array<bool,MaxFighters> Stationary{}; // Derived defensive return-fire policy; recomputed by MatchState.
 std::array<int,MaxFighters> Layers={0,0,0,0};
 std::array<int,MaxFighters> CommandTargets={-2,-2,-2,-2}; // -2 legacy proof AI; -1 no attack order; otherwise chosen fighter index
 std::array<float,MaxFighters> AttackBonuses{},DefenseBonuses{}; // Derived from authoritative owner technology each step.
 std::vector<Projectile> Projectiles,CarpetImpacts;std::vector<Event> Events;bool Manual=false;int MoveX=0,MoveY=0;
 std::vector<Part> PendingSevers;
 World(){Reset();}
 void Reset(){Tick=0;NextProjectileId=1;AttackBonuses.fill(0);DefenseBonuses.fill(0);Fighters={Fighter{},Fighter{},Fighter{},Fighter{}};
  Fighters[0].Id=1;Fighters[0].X=-1350;Fighters[0].Y=-220;
  Fighters[1].Id=2;Fighters[1].X=1350;Fighters[1].Y=220;Fighters[1].YawDegrees=180;Fighters[1].RangedWeapon=Weapon::Missile;
  Stationary.fill(false);Flying.fill(false);Elevations.fill(0);Present.fill(true);Layers.fill(0);CommandTargets.fill(-1);for(int I=0;I<4;++I)CommandTargets[I]=-2;Manual=false;MoveX=MoveY=0;PendingSevers.clear();Projectiles.clear();Events.clear();}
 Phase CurrentPhase()const {if(!Fighters[0].HullHealth||!Fighters[1].HullHealth)return Phase::Complete;
  if(Fighters[0].AttackAge>=0||Fighters[1].AttackAge>=0)return Phase::Melee;
  return DistanceSquared({Fighters[0].X,Fighters[0].Y,0},{Fighters[1].X,Fighters[1].Y,0})>1000*1000?Phase::Ranged:Phase::Approach;}
 static std::int64_t DistanceSquared(Point A,Point B){std::int64_t X=A.X-B.X,Y=A.Y-B.Y,Z=A.Z-B.Z;return X*X+Y*Y+Z*Z;}
 Point LocalPoint(int I,Point L)const {auto& F=Fighters[I];double A=F.YawDegrees*3.141592653589793/180.;
  return {F.X+int(std::lround(L.X*std::cos(A)-L.Y*std::sin(A))),F.Y+int(std::lround(L.X*std::sin(A)+L.Y*std::cos(A))),L.Z+Elevations[I]};}
 Point ArmTarget(int I)const{return LocalPoint(I,{60,174,450});}
 Point TargetPoint(int I,Part P)const{return P==Part::RightArm?ArmTarget(I):LocalPoint(I,P==Part::LeftArm?Point{60,-174,450}:P==Part::Legs?Point{0,0,170}:Point{30,0,470});}
 void MoveCommand(int X,int Y){MoveX=std::clamp(X,-1000,1000);MoveY=std::clamp(Y,-1000,1000);if(X||Y)Manual=true;}
 void MoveOrder(int X,int Y){auto& F=Fighters[0];Manual=false;MoveX=MoveY=0;F.MoveOrder=true;F.GoalX=X;F.GoalY=Y;}
 void AttackOrder(){Manual=false;MoveX=MoveY=0;Fighters[0].MoveOrder=false;}
 void SeverCommand(Part P){PendingSevers.push_back(P);}
 bool Attached(int I,int Arm)const{return Arm==0?Fighters[I].ArmAttached:Fighters[I].LeftArmAttached;}
 int Gun(int I)const{const auto& F=Fighters[I];if(!F.NativeParts)return F.ArmAttached?0:-1;return Attached(I,F.ActiveArm)&&F.Weapons[F.ActiveArm].Enabled?F.ActiveArm:-1;}
 std::pair<float,float> MeleeChannels(int I)const{const auto& F=Fighters[I];const auto& A=F.Weapons[F.ActiveArm];return {A.MeleeMechanical*(1+AttackBonuses[I]),A.MeleeEnergy*(1+AttackBonuses[I])};}
 bool MeleeReady(int I)const{
  const auto& F=Fighters[I];const auto R=F.Weapons[F.ActiveArm].Role;
  return !F.ShotCooldown||(R!=ArmRole::ArmorFist&&R!=ArmRole::HammerHand&&R!=ArmRole::PowerFist);
 }
 void MeleeRecovery(int I){
  auto& F=Fighters[I];const auto R=F.Weapons[F.ActiveArm].Role;
  if(R==ArmRole::ArmorFist||R==ArmRole::PowerFist||R==ArmRole::HammerHand)
   F.ShotCooldown=60; // INFERRED heavy swing recovery, ticks at 30 Hz.
 }
 // Manual PDF36/40: a short energy burst and a series of seeking missiles.
 // INFERRED: three launches per reload. Missing the follow-up's firing
 // window (Stop, lost arm/target, aim or sight) ends that burst.
 bool GunReady(int I)const{
  const auto& F=Fighters[I];if(!F.ShotCooldown)return true;
  if(!F.NativeParts||F.LastFiredArm!=F.ActiveArm)return false;
  const auto& W=F.Weapons[F.ActiveArm];
  const int Gap=W.Role==ArmRole::EnergyBlaster?3:W.Role==ArmRole::HomingMissiles?9:0;
  return Gap&&Tick-F.LastShot==Gap&&(F.ShotCooldown==W.Cooldown-Gap||F.ShotCooldown==W.Cooldown-2*Gap);
 }
 int Reach(int I)const{const int G=Gun(I);return Fighters[I].NativeParts&&G>=0?Fighters[I].Weapons[G].Range-150:1350;}
 Point Muzzle(int I)const{return LocalPoint(I,{204,Gun(I)==1?-174:174,421});}
 bool SelectArm(int I,int Arm){auto& F=Fighters[I];if(!F.NativeParts||Arm<0||Arm>1||!Attached(I,Arm))return false;F.ActiveArm=Arm;F.Mode=F.Weapons[Arm].Enabled?1:2;if(F.Weapons[Arm].Enabled)F.RangedWeapon=F.Weapons[Arm].Kind;F.AttackAge=-1;return true;}
 Projectile MakeProjectile(int I,int Target,Point Aim,Part Component=Part::Torso){auto& F=Fighters[I];const int G=Gun(I);const auto W=F.NativeParts&&G>=0?F.Weapons[G]:ArmWeapon{};const bool Missile=F.NativeParts?W.Kind==Weapon::Missile:F.RangedWeapon==Weapon::Missile;F.LastFiredArm=G<0?0:G;F.LastShot=Tick;++F.Shots;F.ShotCooldown=F.NativeParts?W.Cooldown:Missile?65:(F.Shots%3?5:50);Projectile P;P.Id=NextProjectileId++;P.Shooter=I;P.Target=std::max(0,Target);P.Start=P.Position=P.Previous=Muzzle(I);P.End=Aim;P.Speed=F.NativeParts?W.Speed:0;const int Speed=P.Speed?P.Speed:Missile?95:150;P.Duration=std::max(1,int(std::sqrt(double(DistanceSquared(P.Start,Aim)))/Speed));if((!Missile||!W.Guided)&&Target>=0){P.End.X+=Fighters[Target].VX*P.Duration;P.End.Y+=Fighters[Target].VY*P.Duration;}P.TargetPart=Component;P.Missile=Missile;P.Layer=Layers[I];if(F.NativeParts){P.Mechanical=W.Mechanical;P.Energy=W.Energy;P.Ballistic=W.Kind==Weapon::Ballistic;P.Carpet=W.Role==ArmRole::CarpetBomb;P.Guided=W.Guided;}if(P.Mechanical<0){P.Mechanical=Missile?18.f:0.f;P.Energy=Missile?0.f:9.f;P.Speed=Speed;}P.Mechanical*=1+AttackBonuses[I];P.Energy*=1+AttackBonuses[I];return P;}
 // INFERRED carpet pattern, travel arc and blast radius. The manual
 // documents wide-area ground ordnance; parameter binding is provisional.
 static constexpr int CarpetSpread=360,CarpetRadius=480;
 template<class Emit>void FireVolley(int I,int Target,Point Aim,Part Component,size_t Existing,Emit Add){
  const bool Carpet=Fighters[I].Weapons[Fighters[I].ActiveArm].Role==ArmRole::CarpetBomb;
  const int Count=Carpet?3:1;
  if(Existing+Count>512||NextProjectileId>10000000-Count)return;
  const int Remaining=Fighters[I].ShotCooldown;
  auto P=MakeProjectile(I,Target,Aim,Component);
  if(Remaining&&Fighters[I].NativeParts)Fighters[I].ShotCooldown=Remaining;
  if(!Carpet){Add(P);return;}
  const double DX=Aim.X-P.Start.X,DY=Aim.Y-P.Start.Y,Length=std::max(1.,std::hypot(DX,DY));
  for(int Lane=0;Lane<3;++Lane){
   auto Bomb=P;if(Lane)Bomb.Id=NextProjectileId++;
   const int Offset=(Lane-1)*CarpetSpread;
   Bomb.End={Aim.X-int(std::lround(Offset*DY/Length)),Aim.Y+int(std::lround(Offset*DX/Length)),0};
   Bomb.Duration=std::max(1,int(std::sqrt(double(DistanceSquared(Bomb.Start,Bomb.End)))/Bomb.Speed));
   Add(Bomb);
  }
 }
 template<class Sight>static bool AdvanceBomb(Projectile& P,Sight Clear){
  P.Previous=P.Position;++P.Age;
  const double T=std::min(1.,double(P.Age)/P.Duration);
  P.Position={P.Start.X+int((P.End.X-P.Start.X)*T),P.Start.Y+int((P.End.Y-P.Start.Y)*T),
              int(P.Start.Z*(1-T)+4*650*T*(1-T))};
  if(P.Age<P.Duration&&Clear(P.Previous,P.Position,P.Layer))return false;
  P.Active=false;return true;
 }
 static int Nominal(const Projectile& P){return P.Mechanical>=0?int(std::lround(P.Mechanical+P.Energy)):P.Missile?18:9;}
 static int VisualKind(const Projectile& P){return P.Carpet?3:P.Ballistic?2:P.Missile?1:0;}
 void SetWeapon(int I,Weapon W){Fighters[I].RangedWeapon=W;}
 void HoldRed(bool Hold){Fighters[1].Held=Hold;if(Hold){Fighters[1].VX=Fighters[1].VY=0;Fighters[1].AttackAge=-1;}}
 float Swing(int I)const{return Fighters[I].AttackAge<0?0.f:float(Fighters[I].AttackAge+1)/43.f;}
 void Step(const std::function<bool(Point,Point)>& Clear={},int Bounds=4300,const std::function<bool(Point,Point,int)>& LayerClear={}){auto Sight=[&](Point A,Point B,int L){return LayerClear?LayerClear(A,B,L):!Clear||Clear(A,B);};Events.clear();CarpetImpacts.clear();if(Tick>=7200000)return;Bounds=std::clamp(Bounds,100,100000);++Tick;for(auto P:PendingSevers)Sever(0,P,0);PendingSevers.clear();
  for(int I=0;I<ActiveCount;++I){auto& F=Fighters[I];auto& T=Fighters[Enemy(I)];
   if(F.NativeParts&&!Attached(I,F.ActiveArm)&&Attached(I,1-F.ActiveArm))SelectArm(I,1-F.ActiveArm);
   if(F.NativeParts&&F.ShotCooldown>0)--F.ShotCooldown;
   if(F.Held){F.VX=F.VY=0;F.AttackAge=-1;continue;}
   const bool CanAttack=Present[I]&&Present[Enemy(I)]&&CommandTargets[I]!=-1&&Layers[I]==Layers[Enemy(I)];if(!CanAttack||Flying[I]||Flying[Enemy(I)])F.AttackAge=-1;
   if(!F.NativeParts&&F.ShotCooldown>0)--F.ShotCooldown;
   if(F.AttackAge>=0){++F.AttackAge;if(F.AttackAge==(F.AttackStyle==0?24:18))Melee(I,[&](Point A,Point B){return Sight(A,B,Layers[I]);});if(F.AttackAge>42)F.AttackAge=-1;}
   if(!F.HullHealth||!F.LegsAttached){F.VX=F.VY=0;continue;}
   double DX=T.X-F.X,DY=T.Y-F.Y,D=std::max(1.,std::hypot(DX,DY));
   const double AimX=CanAttack?DX:F.MoveOrder?F.GoalX-F.X:0,AimY=CanAttack?DY:F.MoveOrder?F.GoalY-F.Y:0;
   const int DesiredYaw=std::hypot(AimX,AimY)<1?F.YawDegrees:int(std::lround(std::atan2(AimY,AimX)*180/3.141592653589793));
   int Turn=((DesiredYaw-F.YawDegrees+180)%360+360)%360-180;F.YawDegrees=((F.YawDegrees+std::clamp(Turn,-8,8)+180)%360+360)%360-180;
   double MX=0,MY=0;
   if(T.HullHealth&&CanAttack){
    const bool Close=!Flying[I]&&!Flying[Enemy(I)]&&F.Mode!=1&&(F.Mode==2||!F.ArmAttached||I==1||D<920);
    const double Reach=Close?475.:double(this->Reach(I));
    if(D>Reach+35){MX=DX/D;MY=DY/D;}
    else if(D<435){MX=-DX/D;MY=-DY/D;}
    // Short lateral reposition between attacks; stop and brace for the strike.
    else if(F.AttackAge<0&&Close){const double Side=((F.Attacks+I)%2?1.:-1.);MX=-DY/D*Side*.28;MY=DX/D*Side*.28;}
    if(Gun(I)>=0&&F.Mode!=2&&D<(F.NativeParts?F.Weapons[Gun(I)].Range:3300)&&GunReady(I)&&std::abs(Turn)<10&&F.AttackAge<0&&Sight(Muzzle(I),TargetPoint(Enemy(I),PickTarget(Enemy(I))),Layers[I]))Shoot(I);
    if(MeleeReady(I)&&!Flying[I]&&!Flying[Enemy(I)]&&!F.MoveOrder&&!(I==0&&Manual&&(MoveX||MoveY))&&(F.NativeParts?Attached(I,F.ActiveArm):F.LeftArmAttached)&&F.Mode!=1&&D<520&&F.AttackAge<0&&Tick-F.LastShot>9&&std::abs(Turn)<12){
     F.AttackAge=0;MeleeRecovery(I);F.AttackStyle=(F.Attacks++%3);Events.push_back({EventType::AttackStarted,I+1,Enemy(I)+1,0,TargetPoint(Enemy(I),Part::RightArm),Part::Torso,Layers[I]});}
   }
   if(F.MoveOrder){DX=F.GoalX-F.X;DY=F.GoalY-F.Y;D=std::max(1.,std::hypot(DX,DY));MX=DX/D;MY=DY/D;if(D<35){MX=MY=0;}}
   if(I==0&&Manual){MX=MoveX/1000.;MY=MoveY/1000.;if(MoveX||MoveY)F.AttackAge=-1;}
   if(F.MoveOrder)F.AttackAge=-1;
   if(F.AttackAge>=0){MX=MY=0;if(F.AttackAge>=12&&F.AttackAge<18){MX=std::cos(F.YawDegrees*3.141592653589793/180.)*.45;MY=std::sin(F.YawDegrees*3.141592653589793/180.)*.45;}}
   if(Stationary[I]){MX=MY=0;F.VX=F.VY=0;}
   const int TX=int(MX*14),TY=int(MY*14);F.VX+=std::clamp(TX-F.VX,-3,3);F.VY+=std::clamp(TY-F.VY,-3,3);
   F.X=std::clamp(F.X+F.VX,-Bounds,Bounds);F.Y=std::clamp(F.Y+F.VY,-Bounds,Bounds);
  }
  // Resolve solid-body overlap; attacks never rely on passing through the other mech.
  auto& A=Fighters[0];auto& B=Fighters[1];double GapX=B.X-A.X,GapY=B.Y-A.Y,Gap=std::hypot(GapX,GapY);
  if(!Flying[0]&&!Flying[1]&&Present[0]&&Present[1]&&Layers[0]==Layers[1]&&Gap>0&&Gap<430&&A.LegsAttached&&B.LegsAttached){const double Share=A.Held||B.Held?1.:.5;int X=int(GapX/Gap*(430-Gap)*Share),Y=int(GapY/Gap*(430-Gap)*Share);if(!A.Held){A.X-=X;A.Y-=Y;}if(!B.Held){B.X+=X;B.Y+=Y;}}
  for(auto& P:Projectiles){if(!P.Active)continue;if(P.Carpet){if(AdvanceBomb(P,Sight)){CarpetImpacts.push_back(P);Events.push_back({EventType::ProjectileHit,P.Shooter+1,0,Nominal(P),P.Position,Part::Torso,P.Layer,VisualKind(P)});}continue;}if(!Present[P.Target]||P.Layer!=Layers[P.Target]){P.Active=false;continue;}P.Previous=P.Position;++P.Age;
   // Guided missiles home; unguided missiles and energy bolts retain launch aim.
   if(P.Missile&&P.Guided){P.End=TargetPoint(P.Target,P.TargetPart);double DX=P.End.X-P.Position.X,DY=P.End.Y-P.Position.Y,DZ=P.End.Z-P.Position.Z;
    double D=std::max(1.,std::sqrt(DX*DX+DY*DY+DZ*DZ));P.Position={P.Position.X+int(DX/D*(P.Speed?P.Speed:95)),P.Position.Y+int(DY/D*(P.Speed?P.Speed:95)),P.Position.Z+int(DZ/D*(P.Speed?P.Speed:95))};}
   else {auto L=[&](int A,int B){return A+int(std::int64_t(B-A)*P.Age/P.Duration);};P.Position={L(P.Start.X,P.End.X),L(P.Start.Y,P.End.Y),L(P.Start.Z,P.End.Z)};}
   if(!Sight(P.Previous,P.Position,P.Layer)){P.Active=false;Events.push_back({EventType::ProjectileHit,P.Shooter+1,0,Nominal(P),P.Position,P.TargetPart,P.Layer,VisualKind(P)});continue;}
   if(Fighters[P.Target].Health[int(P.TargetPart)]>0&&DistanceSquared(P.Position,TargetPoint(P.Target,P.TargetPart))<130*130){P.Active=false;Events.push_back({EventType::ProjectileHit,P.Shooter+1,P.Target+1,Nominal(P),P.Position,P.TargetPart,P.Layer,VisualKind(P)});Damage(P.Shooter,P.Target,Nominal(P),P.TargetPart,P.Mechanical,P.Energy);}
   if(P.Age>120||((!P.Missile||!P.Guided)&&P.Age>P.Duration+4))P.Active=false;
  }
  Projectiles.erase(std::remove_if(Projectiles.begin(),Projectiles.end(),[](auto& P){return !P.Active;}),Projectiles.end());
 }
 std::uint64_t Hash()const{std::uint64_t H=1469598103934665603ull;auto M=[&](std::uint64_t V){H^=V;H*=1099511628211ull;};M(Tick);M(NextProjectileId);M(Manual);M(MoveX);M(MoveY);
  for(auto& F:Fighters){M(F.Id);M(F.ArmHealth);M(F.X);M(F.Y);M(F.YawDegrees);M(F.HullHealth);M(F.ArmAttached);M(F.LeftArmAttached);M(F.LegsAttached);M(F.VX);M(F.VY);M(F.ShotCooldown);M(F.AttackAge);M(F.AttackStyle);M(F.LastShot);M(F.LastHit);M(F.Shots);M(F.Attacks);M(F.Mode);M(F.MoveOrder);M(F.GoalX);M(F.GoalY);M(int(F.RangedWeapon));M(F.Held);M(F.LastDamage);M(int(F.LastDamagedPart));for(int HP:F.Health)M(HP);for(const auto& W:F.Weapons)M(W.Guided);}
  for(auto& P:Projectiles){M(P.Layer);M(P.Id);M(P.Age);M(P.Duration);M(P.Shooter);M(P.Missile);M(P.Guided);M(P.Active);M(P.Start.X);M(P.Start.Y);M(P.Start.Z);M(P.End.X);M(P.End.Y);M(P.End.Z);M(P.Previous.X);M(P.Previous.Y);M(P.Previous.Z);M(P.Position.X);M(P.Position.Y);M(P.Position.Z);M(P.Target);M(int(P.TargetPart));}for(auto P:PendingSevers)M(int(P));return H;}
public:
 // Authoritative external projectile/ability channels; no fighter source index.
 void ExternalHit(int Target,Part Component,float Mechanical,float Energy){if(Target<0||Target>=ActiveCount||uint8_t(Component)>3||!std::isfinite(Mechanical)||!std::isfinite(Energy)||Mechanical<0||Energy<0)return;Damage(-1,Target,0,Component,Mechanical,Energy);}
 int Enemy(int I)const {if(CommandTargets[I]>=0&&CommandTargets[I]<ActiveCount)return CommandTargets[I];if(ActiveCount==2)return 1-I;if(I!=1)return 1;int Best=0;int64_t D=INT64_MAX;for(int J=0;J<ActiveCount;++J)if(J!=1&&Fighters[J].HullHealth>0){const auto N=DistanceSquared({Fighters[I].X,Fighters[I].Y,0},{Fighters[J].X,Fighters[J].Y,0});if(N<D){D=N;Best=J;}}return Best;}
private:
 Part PickTarget(int I)const{auto& F=Fighters[I];if(F.ArmAttached)return Part::RightArm;if(F.LeftArmAttached)return Part::LeftArm;if(F.LegsAttached)return Part::Legs;return Part::Torso;}
 void Shoot(int I){
  const int Target=Enemy(I);const auto Part=PickTarget(Target);
  FireVolley(I,Target,TargetPoint(Target,Part),Part,Projectiles.size(),[&](Projectile P){
   Projectiles.push_back(P);Events.push_back({EventType::Shot,I+1,Target+1,Nominal(P),P.Start,Part,Layers[I],VisualKind(P)});
  });
 }
 void Melee(int I,const std::function<bool(Point,Point)>& Clear){auto& F=Fighters[I];auto& T=Fighters[Enemy(I)];if((F.NativeParts?!Attached(I,F.ActiveArm):!F.LeftArmAttached)||!F.LegsAttached||!F.HullHealth||!T.HullHealth)return;
  if(DistanceSquared({F.X,F.Y,0},{T.X,T.Y,0})>540*540)return;Part P=F.AttackStyle==0&&T.ArmAttached?Part::RightArm:F.AttackStyle==2&&T.LegsAttached?Part::Legs:Part::Torso;
  const auto Role=F.Weapons[F.ActiveArm].Role;
  const bool Cutting=F.NativeParts&&(Role==ArmRole::Katana||Role==ArmRole::LaserSword||
      Role==ArmRole::RotaryBlade||Role==ArmRole::BladeFist||(Role==ArmRole::ElectroGrip&&F.Attacks%3==0));
  // Blunt heavy strikes aim for the hull; their recovered mixed channels
  // supply the damage difference. Exposed independently in either arm slot.
  if(Role==ArmRole::ArmorFist||Role==ArmRole::HammerHand||Role==ArmRole::PowerFist)P=Part::Torso;
  // DOCUMENTED_MANUAL PDF36: the Katana favors amputations. INFERRED:
  // focus attached arms before legs, cut a damaged limb at half condition.
  if(Cutting)P=PickTarget(Enemy(I));
  if(Clear&&!Clear({F.X,F.Y,420},TargetPoint(Enemy(I),P)))return;
  Events.push_back({EventType::MeleeHit,I+1,Enemy(I)+1,F.NativeParts?int(std::lround(MeleeChannels(I).first+MeleeChannels(I).second)):38,TargetPoint(Enemy(I),P),P,Layers[I]});Damage(I,Enemy(I),38,P);
  const int CutRatio=Role==ArmRole::BladeFist||Role==ArmRole::ElectroGrip?3:2;
  if(Cutting&&P!=Part::Torso&&T.Health[int(P)]>0&&CutRatio*T.Health[int(P)]<=T.MaximumHealth[int(P)])
   Sever(Enemy(I),P,I+1);
 }
 // The shield arm's own part already has its native armor. For other hit
 // locations apply the strongest intact matching shield to residual damage.
 // Cross-part coverage and non-stacking are INFERRED; channel values come
 // from ShieldArm/EnergyShieldArm_UnitParams (manual PDF36/40).
 float DamageMultiplier(int Target,Part Hit,bool Energy)const{
  const auto& F=Fighters[Target];
  const auto& Armor=Energy?F.EnergyShield:F.MechanicalShield;
  const float Bonus=1+DefenseBonuses[Target];
  const float Base=1-std::min(.9f,Armor[int(Hit)]*Bonus);
  const auto Role=Energy?ArmRole::EnergyShield:ArmRole::KineticShield;
  auto Guards=[&](int Arm){const auto R=F.Weapons[Arm].Role;return R==Role||R==ArmRole::HammerHand;};
  if(!Guards(0)&&!Guards(1))return Base;
  if(int(Hit)<2&&Guards(int(Hit)))return Base;
  float Protection=0;
  for(int Arm=0;Arm<2;++Arm)
   if(Attached(Target,Arm)&&Guards(Arm))
    Protection=std::max(Protection,Armor[Arm]);
  return Base*(1-std::min(.9f,Protection*Bonus));
 }
 // S=-1 is an external structure impact with explicit native damage channels.
 void Damage(int S,int T,int Amount,Part P,float Mechanical=-1,float Energy=0){if(S<0&&Mechanical<0)return;auto& F=Fighters[T];const auto& A=Fighters[S>=0?S:T];if(Mechanical<0){
   if(A.NativeParts){
    const auto Channels=MeleeChannels(S);
    Mechanical=Channels.first;Energy=Channels.second;
   }else{
    Amount=int(std::lround(Amount*(1+AttackBonuses[S])));
    // The legacy proof's 9-damage shot was energy; other scalar hits kinetic.
    Energy=Amount==9?float(Amount):0.f;
    Mechanical=float(Amount)-Energy;
   }
  }
  Amount=int(std::lround(Mechanical*DamageMultiplier(T,P,false)+Energy*DamageMultiplier(T,P,true)));
  F.LastHit=Tick;F.LastDamage=Amount;F.LastDamagedPart=P;int& HP=F.Health[int(P)];HP=std::max(0,HP-Amount);F.ArmHealth=F.Health[0];
  if(P==Part::Torso){F.HullHealth=HP;if(HP==0){Sever(T,Part::Legs,S+1);Events.push_back({EventType::Destroyed,S+1,T+1,0,TargetPoint(T,P),P,Layers[T]});}}else if(HP==0)Sever(T,P,S+1);}
 void Sever(int I,Part P,int Source){auto& F=Fighters[I];bool* A=P==Part::RightArm?&F.ArmAttached:P==Part::LeftArm?&F.LeftArmAttached:&F.LegsAttached;
  if(P==Part::Torso||!*A)return;*A=false;F.Health[int(P)]=0;if(P==Part::RightArm)F.ArmHealth=0;
  Events.push_back({EventType::ArmSevered,Source,I+1,0,TargetPoint(I,P),P,Layers[I]});}
};
}
