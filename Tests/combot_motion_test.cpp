#include "Game/CombotMotion.h"
#include <cassert>
#include <iostream>
using namespace CombotMotion;
int main(){
 // Distance driven stance must cancel root travel; swing must clear the ground.
 State S;S.Weight=1;S.Phase=.2f;Input I;I.Speed=300;I.Delta=1.f/120;
 auto A=Evaluate(S,I);auto B=Evaluate(S,I);
 assert(std::abs((B.Legs[0].FootX-A.Legs[0].FootX)+I.Speed*I.Delta)<.002f);
 S.Weight=80.f/300;S.Phase=.2f;I.Speed=80;A=Evaluate(S,I);B=Evaluate(S,I);
 assert(std::abs((B.Legs[0].FootX-A.Legs[0].FootX)+I.Speed*I.Delta)<.002f);
 I.Speed=300;S.Weight=1;
 S.Phase=.80f;auto Swing=Evaluate(S,I);assert(Swing.Legs[0].FootLift>55);
 // Paused clocks must not drift gait, blending or the resulting pose.
 I.Delta=0;auto Frozen=Evaluate(S,I);const float Phase=S.Phase;
 for(int N=0;N<120;++N){auto P=Evaluate(S,I);assert(S.Phase==Phase&&P.Legs[0].Hip.Pitch==Frozen.Legs[0].Hip.Pitch);}
 // Continuous step transitions and strike curves at multiple render rates.
 for(int Style=0;Style<3;++Style)for(int Rate:{30,60,144}){
  State Motion;Input In;In.TorsoStyle=Style+1;In.AttackStyle=Style;In.ActiveArm=1;In.Speed=300;In.Delta=1.f/Rate;
  Pose Previous;bool First=true;float MinYaw=1000,MaxYaw=-1000;
  for(int N=0;N<Rate*3;++N){In.Time=float(N)/Rate;In.AttackAge=In.Time<1.43f?In.Time:-1;auto P=Evaluate(Motion,In);
   for(const auto& L:P.Legs){assert(std::isfinite(L.Hip.Pitch)&&std::isfinite(L.Knee.Pitch)&&L.FootLift>=0&&L.FootLift<=63);}
   if(!First){assert(std::abs(P.Legs[0].FootX-Previous.Legs[0].FootX)<65);assert(std::abs(P.Arms[1].Upper.Yaw-Previous.Arms[1].Upper.Yaw)<65);}
   MinYaw=std::min(MinYaw,P.Arms[1].Upper.Yaw);MaxYaw=std::max(MaxYaw,P.Arms[1].Upper.Yaw);Previous=P;First=false;
  }assert(MaxYaw-MinYaw>120);
 }
 for(float Upper:{105.f,115.f,130.f}){
  State Rig;Input In;In.UpperLeg=Upper;In.LowerLeg=310-Upper;In.StanceRoll=12;auto P=Evaluate(Rig,In);
  for(const auto& L:P.Legs){const float H=L.Hip.Pitch*Pi/180,K=L.Knee.Pitch*Pi/180;
   const float X=Upper*std::sin(H)+In.LowerLeg*std::sin(H+K);
   const float Z=Upper*std::cos(H)+In.LowerLeg*std::cos(H+K);
   assert(std::abs(X)<.002f&&std::abs(Z*std::cos(L.Hip.Roll*Pi/180)-(310+P.Z))<.002f);
  }
 }
 std::cout<<"PASS planted stance, swing clearance, frozen clock, continuous steps/strikes at30/60/144Hz\n";
}
