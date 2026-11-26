#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogUnitCombatTest,Log,All);
void AGameMatchPawn::FinishUnitCombat(bool Passed){
 FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("unit-combat.json"));FParse::Value(FCommandLine::Get(),TEXT("UnitCombatReport="),Path);
 const bool Saved=FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"fixture\":\"completed factories/workforce/budget/target positions; actual production and attack controls\"}"),Passed?TEXT("true"):TEXT("false"),UnitStage),*Path);
 UE_LOG(LogUnitCombatTest,Display,TEXT("UnitCombat %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),UnitStage);UnitStage=99;FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
void AGameMatchPawn::TestUnitCombat(){
 bTestPointer=true;if(UnitStage==99)return;if(Elapsed>100){FinishUnitCombat(false);return;}
 auto& S=const_cast<MatchState&>(Match()->GameState());auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 auto Check=[&](bool V,const TCHAR* Name){bUnitPassed&=V;UE_LOG(LogUnitCombatTest,Display,TEXT("UnitCombatCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
 auto Produce=[&](uint32 Factory,const char* Type){Selected={Factory};const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==4&&Buttons[I].Type==SymbolId(Type)){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);return true;}return false;};
 const char* Types[]={"CHoverJet","CHoverBomber","CMissileCar","CMobileArtillery"};
 if(UnitStage==0&&Elapsed>2){
  auto& E=const_cast<PlayerEconomy&>(S.Economy(0));E.ChangeCapacity(200,10000);E.Thaw(200);E.IncreaseMetajoules(10000); // Isolated fixture only.
  UnitHangar=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CAircraftHanger"),-6000,-6000,0);
  UnitFactory=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CVehicleFactory"),-6000,-3000,0);Check(UnitHangar&&UnitFactory,TEXT("completed_factory_fixture"));if(!bUnitPassed){FinishUnitCombat(false);return;}
  Focus=FVector(-3000,-4000,300);Yaw=270;Pitch=65;TargetDistance=14000;Match()->SetGameplaySmokeSpeed(20);UnitAfter=Elapsed+.4f;UnitStage=1;
 }
 else if(UnitStage==1&&Elapsed>UnitAfter){for(int I=0;I<4;++I)Check(Produce(I<2?UnitHangar:UnitFactory,Types[I]),TEXT("actual_new_production_menu_button"));UnitStage=2;}
 else if(UnitStage==2){
  SmokeUnits.Empty();for(int I=0;I<4;++I){uint32 Found=0;for(const auto& E:S.Objects())if(E.first>UnitFactory&&E.second.Native.Owner()==0&&E.second.Native.NativeType()==SymbolId(Types[I]))Found=E.first;if(!Found)return;SmokeUnits.Add(Found);}
  for(int I=0;I<4;++I)Check(!S.Find(SmokeUnits[I])->Target&&S.UnitCombatState().Shooters.at(SmokeUnits[I]).Shots==0,TEXT("produced_units_wait_for_player_orders"));Capture(TEXT("units_produced"));
  auto& P=const_cast<FatigueMatch::World&>(S.Positions());const int Y[]={-3000,-6000,-4500,-9000};
  for(int I=0;I<4;++I){P.SetPosition(SmokeUnits[I],I==1?-500:I==3?-2600:-1600,Y[I]);P.SetGoal(SmokeUnits[I],I==1?-500:I==3?-2600:-1600,Y[I],false);const auto Id=S.Spawn(1,0,I==0||I==2?FatigueMatch::Kind::Aircraft:FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId(I==0||I==2?"CHoverJet":"CHoverTruck"),0,Y[I],0);Check(Id!=0,TEXT("ground_and_air_target_fixture"));if(!Id){FinishUnitCombat(false);return;}SmokeUnitTargets.Add(Id);SmokeUnitHP.Add(S.Find(Id)->Native.HealthState().Health);}
  S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CImagingPole"),-1000,-9000,0);
  Focus=FVector(-1000,-6000,300);TargetDistance=16000;Match()->SetGameplaySmokeSpeed(1);UnitAfter=Elapsed+.4f;UnitStage=3;
 }
 else if(UnitStage==3&&Elapsed>UnitAfter){for(int I=0;I<4;++I){Selected={SmokeUnits[I]};Check(ProjectEntity(SmokeUnitTargets[I],TestPointer)&&!OpaqueUI(TestPointer),TEXT("enemy_target_on_playfield"));Click(EKeys::RightMouseButton);Check(!S.CommandHistory().empty()&&S.CommandHistory().back().Entity==SmokeUnits[I]&&S.CommandHistory().back().Action==Order::Target,TEXT("actual_explicit_attack_input"));}UnitStage=4;}
 else if(UnitStage==4){for(int I=0;I<4;++I)if(S.Find(SmokeUnitTargets[I])->Native.HealthState().Health>=SmokeUnitHP[I])return;Check(true,TEXT("all_four_produced_types_cause_actual_damage"));Check(S.UnitCombatState().Shooters.at(SmokeUnits[2]).Shots>=2,TEXT("missile_jeep_two_round_salvo"));Capture(TEXT("units_ordered_combat"));
  // Move test opponents away so fresh impacts cannot re-arm permitted defense
  // after Stop. Already fired projectiles retain their normal lifetimes.
  auto& P=const_cast<FatigueMatch::World&>(S.Positions());for(auto Id:SmokeUnitTargets)P.SetPosition(Id,10000,10000);
  Selected.Empty();for(auto Id:SmokeUnits)Selected.Add(Id);Click(EKeys::T);UnitAfter=Elapsed+.4f;UnitStage=5;
 }
 else if(UnitStage==5&&Elapsed>UnitAfter){for(auto Id:SmokeUnits)Check(!S.Find(Id)->Target&&!S.Positions().Find(Id)->Moving,TEXT("actual_group_stop_preserves_player_control"));const auto Hash=S.Hash();const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("unit-combat-smoke.pfm"));Check(Match()->SaveMatch(Path)&&Match()->LoadMatch(Path)&&Match()->GameState().Hash()==Hash,TEXT("actual_conventional_combat_disk_roundtrip"));FinishUnitCombat(bUnitPassed);}
}
