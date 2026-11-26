#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogRailReconTest,Log,All);
void AGameMatchPawn::FinishRailRecon(bool Passed){
 FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("rail-recon.json"));FParse::Value(FCommandLine::Get(),TEXT("RailReconReport="),Path);
 const bool Saved=FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"fixture\":\"completed platforms/budget; actual recon and replacement controls\"}"),Passed?TEXT("true"):TEXT("false"),RailStage),*Path);
 UE_LOG(LogRailReconTest,Display,TEXT("RailRecon %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),RailStage);RailStage=99;FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
void AGameMatchPawn::TestRailRecon(){
 bTestPointer=true;if(RailStage==99)return;if(Elapsed>100){FinishRailRecon(false);return;}
 auto& S=const_cast<MatchState&>(Match()->GameState());auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 auto Check=[&](bool V,const TCHAR* Name){bRailPassed&=V;UE_LOG(LogRailReconTest,Display,TEXT("RailReconCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
 auto Button=[&](uint8 Action){const auto Buttons=BaseButtons();for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==Action){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);return true;}return false;};
 auto Launch=[&](){Selected={SmokeRail};Check(Button(35)&&bRailTargeting,TEXT("actual_recon_area_button"));Check(PC->ProjectWorldLocationToScreen(FVector(2500,-5000,0),TestPointer)&&!OpaqueUI(TestPointer),TEXT("area_on_playfield"));Click(EKeys::LeftMouseButton);Check(!bRailTargeting&&!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::ReconSalvo,TEXT("actual_area_click_launch_order"));};
 if(RailStage==0&&Elapsed>2){
  auto& FixtureEconomy=const_cast<PlayerEconomy&>(S.Economy(0));FixtureEconomy.ChangeCapacity(200,10000);FixtureEconomy.Thaw(200);FixtureEconomy.IncreaseMetajoules(10000); // Isolated acceptance budget only.
  SmokeRail=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CRailGun"),-3500,-5000,0);
  SmokeDefense=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CPointDefenseSystem"),-3500,-2500,0);
  Check(SmokeRail&&SmokeDefense,TEXT("completed_platform_fixture"));if(!bRailPassed){FinishRailRecon(false);return;}
  Focus=FVector(-500,-4000,300);Yaw=270;Pitch=65;TargetDistance=12000;Match()->SetGameplaySmokeSpeed(10);RailAfter=Elapsed+.4f;RailStage=1;
 }
 else if(RailStage==1&&Elapsed>RailAfter){Selected={SmokeRail};Check(Button(33),TEXT("actual_install_recon_button"));Check(S.RailState().Defenses.at(SmokeDefense).Discs==3,TEXT("pds_initial_three_discs"));RailStage=2;}
 else if(RailStage==2){auto M=S.RailState().Mounts.find(SmokeRail);if(M==S.RailState().Mounts.end()||M->second.Progress<1)return;Check(HasWorldGeometry(SmokeRail)&&HasWorldGeometry(SmokeDefense),TEXT("actual_platform_meshes"));Check(S.RailState().Poles.empty(),TEXT("no_unsolicited_salvo"));Launch();RailStage=3;}
 else if(RailStage==3){if(!S.RailState().Poles.empty()||!S.VisibleAt(0,FatigueMatch::Layer::Surface,2500,-5000))return;unsigned Poles=0;for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CImagingPole")&&!S.IsDead(E.first)){const auto* P=S.Positions().Find(E.first);if(std::hypot(double(P->X-2500),double(P->Y+5000))<1200)++Poles;}if(!Poles)return;Check(true,TEXT("actual_landed_poles_reveal_area"));Capture(TEXT("rail_recon_landed"));SmokeEnemyDefense=S.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CPointDefenseSystem"),2500,-5000,0);Check(SmokeEnemyDefense!=0,TEXT("enemy_interception_fixture"));if(!SmokeEnemyDefense){FinishRailRecon(false);return;}RailStage=4;}
 else if(RailStage==4){if(S.RailState().Mounts.at(SmokeRail).Cooldown||!S.RailState().Defenses.contains(SmokeEnemyDefense))return;Launch();RailStage=5;}
 else if(RailStage==5){const auto& D=S.RailState().Defenses.at(SmokeEnemyDefense);if(D.Interceptions<3)return;Check(D.Discs==0&&D.Queue==0,TEXT("single_use_interception_without_auto_replacement"));auto& FixtureEconomy=const_cast<PlayerEconomy&>(S.Economy(0));FixtureEconomy.ChangeCapacity(200,10000);FixtureEconomy.Thaw(200);FixtureEconomy.IncreaseMetajoules(10000);Selected={SmokeDefense};Check(Button(36)&&Button(36)&&Button(36),TEXT("actual_manual_disc_queue_buttons"));RailStage=6;}
 else if(RailStage==6){const auto& D=S.RailState().Defenses.at(SmokeDefense);if(D.Discs<6||D.Queue)return;Check(S.RailState().Defenses.at(SmokeEnemyDefense).Discs==0,TEXT("spent_enemy_discs_stay_empty"));Check(RailActors.Num()>=10,TEXT("actual_turret_and_protector_geometry"));Capture(TEXT("rail_defense_discs"));const auto Hash=S.Hash();const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("rail-smoke.pfm"));Check(Match()->SaveMatch(Path)&&Match()->LoadMatch(Path)&&Match()->GameState().Hash()==Hash,TEXT("actual_rail_pds_disk_roundtrip"));FinishRailRecon(bRailPassed);}
}
