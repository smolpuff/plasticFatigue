#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogWallTurretTest,Log,All);
void AGameMatchPawn::FinishWallTurrets(bool Passed){
 FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("wall-turrets.json"));FParse::Value(FCommandLine::Get(),TEXT("WallTurretReport="),Path);
 const bool Saved=FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"fixture\":\"test-only completed walls, actual upgrade and attack controls\"}"),Passed?TEXT("true"):TEXT("false"),TurretStage),*Path);
 UE_LOG(LogWallTurretTest,Display,TEXT("WallTurrets %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),TurretStage);TurretStage=99;FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
void AGameMatchPawn::TestWallTurrets(){
 bTestPointer=true;if(TurretStage==99)return;if(Elapsed>100){const auto& State=Match()->GameState();for(int I=0;I<TurretWalls.Num();++I){const auto Id=TurretWalls[I];const auto* P=State.Positions().Find(Id);const auto* Q=I<TurretTargets.Num()?State.Positions().Find(TurretTargets[I]):nullptr;UE_LOG(LogWallTurretTest,Error,TEXT("TurretDiagnostic id=%u target=%u shots=%u operable=%d los=%d hp=%f"),Id,State.Find(Id)->Target,State.WallTurretState().Mounts.at(Id).Shots,State.Operable(Id),Q?State.CombatLineOfSight({P->X,P->Y},{Q->X,Q->Y},P->Battlefield,Id,Q->Id):false,Q?State.Find(Q->Id)->Native.HealthState().Health:0);}FinishWallTurrets(false);return;}
 auto& S=const_cast<MatchState&>(Match()->GameState());auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 auto Check=[&](bool V,const TCHAR* Name){bTurretPassed&=V;UE_LOG(LogWallTurretTest,Display,TEXT("WallTurretCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
 if(TurretStage==0&&Elapsed>2){
  auto& FixtureEconomy=const_cast<PlayerEconomy&>(S.Economy(0));FixtureEconomy.ChangeCapacity(200,10000);FixtureEconomy.Thaw(200);FixtureEconomy.IncreaseMetajoules(10000); // Isolated acceptance fixture budget.
  const char* Types[]={"CMobileWallGunTurret","CMobileWallLaserTurret","CMobileWallMissileLauncher"};
  for(int I=0;I<3;++I){const auto Site=S.Navigation().Inflated(430).Nearest({-3500+I*1400,-5000});const auto Id=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CMobileWall"),Site.X,Site.Y,0);Check(Id&&S.CanInstallWallTurret(Id,SymbolId(Types[I])),TEXT("completed_column_upgrade_fixture"));TurretWalls.Add(Id);}
  if(!bTurretPassed){FinishWallTurrets(false);return;}Focus=FVector(-2100,-4500,300);Yaw=270;Pitch=65;TargetDistance=11000;Match()->SetGameplaySmokeSpeed(10);TurretAfter=Elapsed+.4f;TurretStage=1;
 }
 else if(TurretStage==1&&Elapsed>TurretAfter){
  const char* Types[]={"CMobileWallGunTurret","CMobileWallLaserTurret","CMobileWallMissileLauncher"};
  for(int K=0;K<3;++K){Selected={TurretWalls[K]};const auto Buttons=BaseButtons();bool Found=false;for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==30&&Buttons[I].Type==SymbolId(Types[K])){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}Check(Found&&!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::InstallWallTurret&&S.CommandHistory().back().Target==SymbolId(Types[K]),TEXT("actual_upgrade_button_submits_selected_type"));}
  if(!bTurretPassed){FinishWallTurrets(false);return;}TurretStage=2;
 }
 else if(TurretStage==2){
  for(auto Id:TurretWalls){auto M=S.WallTurretState().Mounts.find(Id);if(M==S.WallTurretState().Mounts.end()||M->second.Progress<1)return;}
  Check(WallTurretActors.Num()==6,TEXT("three_mounted_heads_and_barrels_rendered"));Capture(TEXT("turrets_installed"));
  for(int I=0;I<3;++I){const auto* Source=S.Positions().Find(TurretWalls[I]);NavPoint Goal{};bool Clear=false;for(int Angle=0;Angle<360;Angle+=15){NavPoint Candidate{Source->X+int(1700*FMath::Sin(FMath::DegreesToRadians(float(Angle)))),Source->Y+int(1700*FMath::Cos(FMath::DegreesToRadians(float(Angle))))};if(S.Navigation().Inflated(200).Free(Candidate.X,Candidate.Y)&&S.CombatLineOfSight({Source->X,Source->Y},Candidate,Source->Battlefield,TurretWalls[I])){Goal=Candidate;Clear=true;break;}}Check(Clear,TEXT("target_fixture_has_clear_firing_lane"));if(!Clear){FinishWallTurrets(false);return;}const auto Id=S.Spawn(1,0,I==2?FatigueMatch::Kind::Aircraft:FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId(I==2?"CHoverJet":"CHoverTruck"),Goal.X,Goal.Y,0);Check(Id!=0,TEXT("ground_and_air_target_fixture"));if(!Id){FinishWallTurrets(false);return;}TurretTargets.Add(Id);TurretInitialHP.Add(S.Find(Id)->Native.HealthState().Health);Check(S.WallTurretState().Mounts.at(TurretWalls[I]).Shots==0,TEXT("no_unsolicited_turret_attacks"));}
  Match()->SetGameplaySmokeSpeed(1);TurretAfter=Elapsed+.4f;TurretStage=3;
 }
 else if(TurretStage==3&&Elapsed>TurretAfter){
  Check(!S.WallTurretTarget(TurretWalls[0],TurretTargets[2])&&!S.WallTurretTarget(TurretWalls[2],TurretTargets[0]),TEXT("authoritative_ground_air_restrictions"));
  for(int I=0;I<3;++I){Selected={TurretWalls[I]};Check(ProjectEntity(TurretTargets[I],TestPointer)&&!OpaqueUI(TestPointer),TEXT("target_on_playfield"));Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::Target&&S.CommandHistory().back().Entity==TurretWalls[I]&&S.CommandHistory().back().Target==TurretTargets[I],TEXT("actual_enemy_rmb_orders_turret"));}
  TurretStage=4;
 }
 else if(TurretStage==4){
  for(int I=0;I<3;++I)if(S.Find(TurretTargets[I])->Native.HealthState().Health>=TurretInitialHP[I])return;
  Check(true,TEXT("all_three_turrets_cause_actual_target_damage"));Capture(TEXT("turrets_attacking"));Selected.Empty();for(auto Id:TurretWalls)Selected.Add(Id);Click(EKeys::T);TurretAfter=Elapsed+.2f;TurretStage=5;
 }
 else if(TurretStage==5&&Elapsed>TurretAfter){
  for(auto Id:TurretWalls){Check(!S.Find(Id)->Target&&!S.Positions().Find(Id)->Moving,TEXT("actual_stop_key_clears_turret_target"));TurretShotCounts.Add(S.WallTurretState().Mounts.at(Id).Shots);}
  const auto Hash=S.Hash();const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("turret-smoke.pfm"));Check(Match()->SaveMatch(Path)&&Match()->LoadMatch(Path)&&Match()->GameState().Hash()==Hash,TEXT("actual_turret_disk_roundtrip"));TurretAfter=Elapsed+.8f;TurretStage=6;
 }
 else if(TurretStage==6&&Elapsed>TurretAfter){for(int I=0;I<3;++I)Check(S.WallTurretState().Mounts.at(TurretWalls[I]).Shots==TurretShotCounts[I],TEXT("stop_prevents_new_shots"));FinishWallTurrets(bTurretPassed);}
}
