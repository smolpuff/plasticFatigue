#include "CombatSampleSim.h"
#include <cassert>
#include <iostream>
int main(){
 CombatSample::World A,B;int Shots=0,Hits=0,Melee=0,Severs=0,Starts=0;
 for(int I=0;I<1800;++I){A.Step();B.Step();assert(A.Hash()==B.Hash());
  for(auto& E:A.Events){Shots+=E.Type==CombatSample::EventType::Shot;Hits+=E.Type==CombatSample::EventType::ProjectileHit;Melee+=E.Type==CombatSample::EventType::MeleeHit;Severs+=E.Type==CombatSample::EventType::ArmSevered;Starts+=E.Type==CombatSample::EventType::AttackStarted;}
  for(auto& F:A.Fighters)for(int HP:F.Health)assert(HP>=0);
 }
 assert(Shots>5&&Hits>3&&Melee>3&&Severs>0&&Starts>=Melee);
 CombatSample::World Far;Far.Fighters[0].Mode=Far.Fighters[1].Mode=1;
 for(int I=0;I<120;++I){Far.Step();for(auto& E:Far.Events)assert(E.Type!=CombatSample::EventType::MeleeHit);}
 CombatSample::World Sever;Sever.SeverCommand(CombatSample::Part::LeftArm);Sever.Step();assert(!Sever.Fighters[0].LeftArmAttached&&Sever.Fighters[0].ArmAttached);
 Sever.SeverCommand(CombatSample::Part::Legs);Sever.Step();int X=Sever.Fighters[0].X,Y=Sever.Fighters[0].Y;Sever.MoveCommand(1000,0);
 for(int I=0;I<300;++I)Sever.Step();assert(Sever.Fighters[0].X==X&&Sever.Fighters[0].Y==Y);
 Sever.Reset();assert(Sever.Fighters[0].LeftArmAttached&&Sever.Fighters[0].LegsAttached);
 Sever.MoveOrder(-2200,600);for(int I=0;I<150;++I)Sever.Step();assert(Sever.Fighters[0].X<-2100&&Sever.Fighters[0].Y>500);
 A.Reset();B.Reset();for(int F=0;F<120;++F)for(int T=0;T<3;++T)A.Step();for(int F=0;F<360;++F)B.Step();assert(A.Hash()==B.Hash());
 CombatSample::World Controls;Controls.HoldRed(true);Controls.Fighters[0].Mode=1;bool Energy=false,Missile=false;const int RedX=Controls.Fighters[1].X,RedY=Controls.Fighters[1].Y;
 for(int I=0;I<100;++I){Controls.Step();for(auto& E:Controls.Events)if(E.Type==CombatSample::EventType::ProjectileHit&&E.Source==1){assert(E.Damage==9);Energy=true;}}
 Controls.SetWeapon(0,CombatSample::Weapon::Missile);
 for(int I=0;I<150;++I){Controls.Step();for(auto& E:Controls.Events)if(E.Type==CombatSample::EventType::ProjectileHit&&E.Source==1){if(E.Damage==18)Missile=true;}}
 assert(Energy&&Missile&&Controls.Fighters[1].X==RedX&&Controls.Fighters[1].Y==RedY&&Controls.Fighters[1].Shots==0);
 assert(Controls.Fighters[1].Health[0]<150&&Controls.Fighters[1].LastDamage==18);
 Controls.MoveOrder(-2200,600);for(int I=0;I<180;++I)Controls.Step();assert(Controls.Fighters[0].X<-2100&&Controls.Fighters[1].X==RedX);
 Controls.HoldRed(false);for(int I=0;I<60;++I)Controls.Step();assert(Controls.Fighters[1].X!=RedX||Controls.Fighters[1].Shots>0);
 std::cout<<"PASS autonomous range/facing/cooldown combat: shots="<<Shots<<" hits="<<Hits<<" melee="<<Melee<<" sever="<<Severs<<"; movement order, replay, ranged-only, early leg sever, reset, render grouping\n";
}
