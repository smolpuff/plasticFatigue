#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogRailPayloadTest,Log,All);
void AGameMatchPawn::FinishRailPayload(bool Passed){
 FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("rail-payload.json"));FParse::Value(FCommandLine::Get(),TEXT("RailPayloadReport="),Path);
 const bool Saved=FFileHelper::SaveStringToFile(FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"fixture\":\"completed platforms/budget/targets; actual common-turret and layer-target controls\"}"),Passed?TEXT("true"):TEXT("false"),PayloadStage),*Path);
 UE_LOG(LogRailPayloadTest,Display,TEXT("RailPayload %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),PayloadStage);PayloadStage=99;FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
void AGameMatchPawn::TestRailPayload(){
 bTestPointer=true;if(PayloadStage==99)return;if(Elapsed>100){FinishRailPayload(false);return;}
 auto& S=const_cast<MatchState&>(Match()->GameState());auto* PC=Cast<APlayerController>(GetController());if(!PC)return;
 auto Check=[&](bool V,const TCHAR* Name){bPayloadPassed&=V;UE_LOG(LogRailPayloadTest,Display,TEXT("RailPayloadCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
 auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
 auto Button=[&](uint8 Action,uint32 Type){const auto B=BaseButtons();for(int I=0;I<B.Num();++I)if(B[I].Action==Action&&B[I].Type==Type){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);return true;}return false;};
 auto Area=[&](){Check(PC->ProjectWorldLocationToScreen(FVector(2500,-5000,0),TestPointer)&&!OpaqueUI(TestPointer),TEXT("area_on_destination_layer"));Click(EKeys::LeftMouseButton);Check(!bRailTargeting&&!S.CommandHistory().empty()&&S.CommandHistory().back().Action==Order::RailShot,TEXT("actual_area_click_dispatches_payload"));};
 if(PayloadStage==0&&Elapsed>2){
  auto& E=const_cast<PlayerEconomy&>(S.Economy(0));E.ChangeCapacity(200,10000);E.Thaw(200);E.IncreaseMetajoules(10000); // Isolated fixture budget.
  for(int I=0;I<2;++I){const auto Id=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CRailGun"),-3500,-5000-I*2500,0);Check(Id!=0,TEXT("platform_fixture"));PayloadRails.Add(Id);}
  for(auto L:{FatigueMatch::Layer::Orbit,FatigueMatch::Layer::Underground,FatigueMatch::Layer::Surface}){const auto Id=S.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,L,SymbolId("CHoverTruck"),2500,-5000,0);Check(Id!=0,TEXT("three_layer_target_fixture"));if(!Id){FinishRailPayload(false);return;}PayloadTargets.Add(Id);PayloadHP.Add(S.Find(Id)->Native.HealthState().Health);}
  if(!bPayloadPassed){FinishRailPayload(false);return;}Focus=FVector(-500,-5000,300);Yaw=270;Pitch=65;TargetDistance=12000;Match()->SetGameplaySmokeSpeed(20);PayloadAfter=Elapsed+.4f;PayloadStage=1;
 }
 else if(PayloadStage==1&&Elapsed>PayloadAfter){for(int I=0;I<2;++I){Selected={PayloadRails[I]};Check(Button(38,RailSystems::Turret(uint8_t(I+1))),TEXT("actual_common_turret_install_button"));}PayloadStage=2;}
 else if(PayloadStage==2){for(auto Id:PayloadRails){auto M=S.RailState().Mounts.find(Id);if(M==S.RailState().Mounts.end()||M->second.Progress<1)return;}Check(S.RailState().Shells.empty(),TEXT("no_unsolicited_payload_fire"));Selected={PayloadRails[0]};Check(Button(39,2)&&ActiveLayer==2&&Selected.Contains(PayloadRails[0]),TEXT("orbit_target_control_preserves_source_selection"));PayloadAfter=Elapsed+.4f;PayloadStage=3;}
 else if(PayloadStage==3&&Elapsed>PayloadAfter){Area();PayloadStage=4;}
 else if(PayloadStage==4){if(S.Find(PayloadTargets[0])->Native.HealthState().Health>=PayloadHP[0])return;Check(S.Find(PayloadTargets[2])->Native.HealthState().Health==PayloadHP[2],TEXT("orbital_payload_does_not_hit_surface"));Selected={PayloadRails[1]};Check(Button(39,1)&&ActiveLayer==1,TEXT("tectonic_control_selects_underground"));PayloadAfter=Elapsed+.4f;PayloadStage=5;}
 else if(PayloadStage==5&&Elapsed>PayloadAfter){Area();PayloadStage=6;}
 else if(PayloadStage==6){if(S.Find(PayloadTargets[1])->Native.HealthState().Health>=PayloadHP[1]||S.Find(PayloadTargets[2])->Native.HealthState().Health>=PayloadHP[2])return;Check(true,TEXT("actual_tectonic_damage_on_surface_and_underground"));Capture(TEXT("rail_payload_blast"));SetLayer(0);PayloadDefense=S.Spawn(1,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CPointDefenseSystem"),0,-3000,0);PayloadAircraft=S.Spawn(0,0,FatigueMatch::Kind::Aircraft,FatigueMatch::Layer::Surface,SymbolId("CHoverJet"),-5000,-3000,40);Check(PayloadDefense&&PayloadAircraft,TEXT("airspace_fixture"));if(!bPayloadPassed){FinishRailPayload(false);return;}Focus=FVector(2500,-3000,300);TargetDistance=18000; // Keep the ordered destination in the playable area beside the right console.
PayloadAfter=Elapsed+.4f;PayloadStage=7;}
 else if(PayloadStage==7&&Elapsed>PayloadAfter){Selected={PayloadAircraft};Check(PC->ProjectWorldLocationToScreen(FVector(5000,-3000,0),TestPointer)&&!OpaqueUI(TestPointer),TEXT("aircraft_goal_on_playfield"));Click(EKeys::RightMouseButton);Check(S.CommandHistory().back().Action==Order::MoveOnly,TEXT("actual_ordered_aircraft_movement"));PayloadStage=8;}
 else if(PayloadStage==8){auto D=S.RailState().Defenses.find(PayloadDefense);if(D==S.RailState().Defenses.end()||!D->second.AirDenials)return;Check(S.Positions().Find(PayloadAircraft)->X<-2600&&S.Find(PayloadAircraft)->UserMove&&!S.Find(PayloadAircraft)->Target,TEXT("pds_blocks_entry_without_selecting_new_task"));Capture(TEXT("rail_air_denial"));const auto H=S.Hash();const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("rail-payload-smoke.pfm"));Check(Match()->SaveMatch(Path)&&Match()->LoadMatch(Path)&&Match()->GameState().Hash()==H,TEXT("actual_payload_air_denial_disk_roundtrip"));FinishRailPayload(bPayloadPassed);}
}
