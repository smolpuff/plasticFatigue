#pragma once
// Authored visual animation. Reference poses are THIRD_PARTY; curve values and
// cadence are INFERRED, not recovered original animation data. No gameplay writes.
#include <algorithm>
#include <array>
#include <cmath>
namespace CombotMotion {
constexpr float Pi=3.14159265358979323846f;
inline float Smooth(float T){T=std::clamp(T,0.f,1.f);return T*T*(3-2*T);}
inline float Mix(float A,float B,float T){return A+(B-A)*T;}
struct Rotation{float Pitch=0,Yaw=0,Roll=0;};
struct Limb{Rotation Upper,Lower;float Back=0;};
struct Leg{Rotation Hip,Knee,Ankle;float FootX=0,FootLift=0;};
struct Pose{Rotation Torso,Pelvis;float X=0,Y=0,Z=0;std::array<Limb,2> Arms;std::array<Leg,2> Legs;};
struct Input{
 float Time=0,Delta=0,Speed=0,TravelYaw=0,AttackAge=-1,ShotAge=10,HitAge=10;
 float UpperLeg=137,LowerLeg=143;
 float StanceRoll=0;
 int AttackStyle=0,ActiveArm=1,FiredArm=0,TorsoStyle=0;
};
struct State{float Phase=0,Weight=0,LegYaw=0;};
struct Key{float Time,Pitch,Yaw,Roll,Elbow,Twist,Crouch;};
inline Key Sample(const std::array<Key,6>& Keys,float Time){
 for(size_t I=1;I<Keys.size();++I)if(Time<Keys[I].Time){
  const auto& A=Keys[I-1];const auto& B=Keys[I];const float T=Smooth((Time-A.Time)/(B.Time-A.Time));
  return {Time,Mix(A.Pitch,B.Pitch,T),Mix(A.Yaw,B.Yaw,T),Mix(A.Roll,B.Roll,T),Mix(A.Elbow,B.Elbow,T),Mix(A.Twist,B.Twist,T),Mix(A.Crouch,B.Crouch,T)};
 }return Keys.back();
}
inline Pose Evaluate(State& S,const Input& I){
 const float Dt=std::clamp(I.Delta,0.f,.1f),Speed=std::max(0.f,I.Speed);
 const float Target=std::clamp(Speed/300.f,0.f,1.f);
 S.Weight=Mix(S.Weight,Target,1-std::exp(-Dt*(Target>S.Weight?14.f:18.f)));
 // Stance travels 210cm over 62% of a cycle. Phase follows actual distance,
 // rather than an idle sine wave or a fixed playback rate.
 S.Phase=std::fmod(S.Phase+Dt*Speed*.62f/(210.f*std::max(.1f,S.Weight)),1.f);
 float Turn=std::remainder(I.TravelYaw-S.LegYaw,360.f);
 S.LegYaw+=std::clamp(Turn,-Dt*360.f,Dt*360.f);
 const float Step=std::sin(S.Phase*2*Pi),W=S.Weight;
 const float BaseCrouch=I.TorsoStyle==3?24.f:I.TorsoStyle==2?12.f:8.f;
 Pose P;P.Z=-BaseCrouch-W*(8+4*std::cos(S.Phase*4*Pi));P.Y=Step*W*7;
 P.Torso={I.TorsoStyle==3?-7.f:-W*3,-Step*W*6,Step*W*1.8f};
 P.Pelvis={0,S.LegYaw+Step*W*5,-Step*W*2};
 P.Arms[0].Upper={-Step*W*22+4,Step*W*5,4};P.Arms[1].Upper={Step*W*22+4,-Step*W*5,-4};
 P.Arms[0].Lower={-4-W*(8+Step*5),0,0};P.Arms[1].Lower={-4-W*(8-Step*5),0,0};
 float Attack=0;
 if(I.AttackAge>=0){
  // Each strike has anticipation, a fast impact crossing at the existing
  // authoritative hit frame (24 or18), follow-through and recovery.
  const std::array<Key,6> Diagonal={{{0,4,-5,-4,-4,0,0},{.30f,100,-42,-22,40,-18,10},{.58f,114,-65,-18,33,-27,16},{.80f,51,64,34,9,31,8},{.99f,8,92,43,-2,38,5},{1.43f,4,-5,-4,-4,0,0}}};
  const std::array<Key,6> Horizontal={{{0,4,-5,-4,-4,0,0},{.25f,68,-65,-18,26,-20,12},{.46f,72,-78,-14,21,-26,16},{.60f,61,59,24,4,34,10},{.85f,31,98,36,-3,40,7},{1.43f,4,-5,-4,-4,0,0}}};
  const std::array<Key,6> Low={{{0,4,-5,-4,-4,0,0},{.26f,42,-54,-31,28,-17,38},{.47f,52,-73,-26,19,-27,51},{.60f,25,66,41,0,31,43},{.86f,4,99,49,-4,38,24},{1.43f,4,-5,-4,-4,0,0}}};
  const Key K=Sample(I.AttackStyle==0?Diagonal:I.AttackStyle==1?Horizontal:Low,I.AttackAge);
  const int Arm=std::clamp(I.ActiveArm,0,1),Other=1-Arm;const float Side=Arm?1.f:-1.f;
  P.Arms[Arm].Upper={K.Pitch,K.Yaw*Side,K.Roll*Side};P.Arms[Arm].Lower={K.Elbow,0,0};
  Attack=std::sin(std::clamp(I.AttackAge/1.43f,0.f,1.f)*Pi);
  P.Arms[Other].Upper={22*Attack+4,-K.Twist*.7f,-Side*10*Attack};P.Arms[Other].Lower={-20*Attack-4,0,0};
  P.Torso.Yaw=K.Twist*Side;P.Torso.Pitch-=Attack*7;P.Z-=K.Crouch;P.X+=Attack*17;
  P.Pelvis.Yaw-=K.Twist*Side*.23f;P.Y-=Side*Attack*12;
 }
 // Recoil is a short damped impulse on the actual firing arm. No shot => no recoil.
 if(I.ShotAge>=0&&I.ShotAge<.7f){
  const int Arm=std::clamp(I.FiredArm,0,1);const float T=I.ShotAge;
  const float Kick=std::exp(-T*17)*std::sin(T*42);
  const float Aim=1-Smooth(T/.7f);auto& A=P.Arms[Arm];
  A.Upper.Pitch=Mix(A.Upper.Pitch,4+Kick*5,Aim);A.Upper.Yaw=Mix(A.Upper.Yaw,-P.Torso.Yaw,Aim);A.Upper.Roll=Mix(A.Upper.Roll,0,Aim);
  A.Lower.Pitch=Mix(A.Lower.Pitch,-4+Kick*2,Aim);A.Back=Kick*10;P.X-=Kick*3;
 }
 if(I.HitAge>=0&&I.HitAge<.5f){const float Hit=std::exp(-I.HitAge*12)*std::sin(I.HitAge*25);P.X-=Hit*11;P.Torso.Pitch-=Hit*6;}
 const float Crouch=-P.Z;
 for(int L=0;L<2;++L){
  auto& Leg=P.Legs[L];const float Phase=std::fmod(S.Phase+L*.5f,1.f);float X=0,Lift=0,FootPitch=0;
  if(Phase<.62f){const float T=Phase/.62f;X=105-210*T;FootPitch=5*(1-Smooth(T/.13f))-8*Smooth((T-.8f)/.2f);}
  else{
   const float T=(Phase-.62f)/.38f,T2=T*T,T3=T2*T;
   // Hermite endpoints have the same rearward velocity as planted stance;
   // neither toe-off nor touchdown reverses velocity instantaneously.
   const float Tangent=-210*.38f/.62f;
   X=(2*T3-3*T2+1)*-105+(T3-2*T2+T)*Tangent+(-2*T3+3*T2)*105+(T3-T2)*Tangent;
   Lift=std::sin(Pi*T)*std::sin(Pi*T)*62;FootPitch=-8+18*std::sin(Pi*T);
  }
  X=X*W+(L?1.f:-1.f)*Attack*24;
  const float Upper=I.UpperLeg,Lower=I.LowerLeg;
  // UE positive roll sends a downward left limb toward negative world Y.
  const float Roll=(L?-1.f:1.f)*(I.StanceRoll*(1-W)+W*std::sin(Phase*2*Pi)*2);
  const float Z=(Upper+Lower-Crouch-Lift*W)/std::cos(Roll*Pi/180);
  const float D=std::clamp(std::sqrt(X*X+Z*Z),std::abs(Upper-Lower)+1,Upper+Lower-1);
  const float Hip=std::atan2(X,Z)+std::acos(std::clamp((Upper*Upper+D*D-Lower*Lower)/(2*Upper*D),-1.f,1.f));
  const float Knee=Pi-std::acos(std::clamp((Upper*Upper+Lower*Lower-D*D)/(2*Upper*Lower),-1.f,1.f));
  Leg.Hip={Hip*180/Pi,0,Roll};Leg.Knee={-Knee*180/Pi,0,0};Leg.Ankle={(Knee-Hip)*180/Pi+FootPitch*W,0,-Roll};Leg.FootX=X;Leg.FootLift=Lift*W;
 }
 return P;
}
}
