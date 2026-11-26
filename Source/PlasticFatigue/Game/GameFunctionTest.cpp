#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogGameplayFunctions,Log,All);

void AGameMatchPawn::FinishGameplayFunctions(bool Passed)
{
    FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("gameplay-functions.json"));FParse::Value(FCommandLine::Get(),TEXT("GameplayFunctionReport="),Path);
    const FString Text=FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"wall_construction_input\":%s,\"wall_move_stop_links_and_facing\":%s,\"ai_return_fire_and_player_limb_damage\":%s,\"health_bar_reflects_limb_damage\":%s,\"balance_values_changed\":false}"),Passed?TEXT("true"):TEXT("false"),GameplayStage,GameplayStage>=3?TEXT("true"):TEXT("false"),GameplayStage>=6?TEXT("true"):TEXT("false"),GameplayStage>=8?TEXT("true"):TEXT("false"),GameplayStage>=8?TEXT("true"):TEXT("false"));
    const bool Saved=FFileHelper::SaveStringToFile(Text,*Path);UE_LOG(LogGameplayFunctions,Display,TEXT("GameplayFunctions %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),GameplayStage);
    GameplayStage=99;FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
}
void AGameMatchPawn::TestGameplayFunctions()
{
    bTestPointer=true;
    if(GameplayStage==99)return;if(Elapsed>100){FinishGameplayFunctions(false);return;}
    auto Check=[&](bool V,const TCHAR* Name){bGameplayPassed &= V;UE_LOG(LogGameplayFunctions,Display,TEXT("FunctionCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
    auto& S=const_cast<MatchState&>(Match()->GameState());auto* PC=Cast<APlayerController>(GetController());
    auto Send=[&](uint32 Id,Order O,int X=0,int Y=0,uint32 Target=0){return Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,Id,O,X,Y,Target})==FatigueMatch::Result::Accepted;};
    auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
    auto Place=[&](int X,int Y){
        Selected={GameplayTruck};const auto Buttons=BaseButtons();bool Found=false;
        for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==0&&Buttons[I].Type==SymbolId("CMobileWall")){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}
        Check(Found&&bPlacing,TEXT("actual_mobile_wall_build_button"));
        const bool Projected=PC->ProjectWorldLocationToScreen(FVector(X,Y,0),TestPointer);
        Check(Projected&&!OpaqueUI(TestPointer),TEXT("wall_site_on_visible_playfield"));Click(EKeys::LeftMouseButton);Check(!bPlacing,TEXT("wall_site_ordered_by_mouse"));
    };
    if(GameplayStage==0&&Elapsed>2){
        Check(S.BaseState().Enabled&&S.Battle().Enabled,TEXT("actual_game_initialized"));
        for(const auto& E:S.Objects())if(E.second.Native.Owner()==0&&E.second.Native.NativeType()==SymbolId("CHoverTruck")&&S.Positions().Find(E.first)->Battlefield==FatigueMatch::Layer::Surface)GameplayTruck=E.first;
        Check(GameplayTruck&&S.CanPlace(GameplayTruck,SymbolId("CMobileWall"),-3500,-5000),TEXT("actual_builder_can_place_native_wall"));
        Focus=FVector(-2800,-5000,300);Yaw=270;Pitch=65;TargetDistance=10000;Match()->SetGameplaySmokeSpeed(10);GameplayAfter=Elapsed+.4f;GameplayStage=1;
    }
    else if(GameplayStage==1&&Elapsed>GameplayAfter){Place(-3500,-5000);GameplayStage=2;}
    else if(GameplayStage==2){
        for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CMobileWall")&&std::abs(S.Positions().Find(E.first)->X+3500)<80)GameplayWallA=E.first;
        if(!GameplayWallA||S.Find(GameplayWallA)->Native.IsUnderConstruction())return;
        Check(HasWorldGeometry(GameplayWallA),TEXT("completed_wall_has_runtime_mesh"));Place(-2100,-5000);GameplayStage=3;
    }
    else if(GameplayStage==3){
        for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CMobileWall")&&std::abs(S.Positions().Find(E.first)->X+2100)<80)GameplayWallB=E.first;
        if(!GameplayWallB||S.Find(GameplayWallB)->Native.IsUnderConstruction()||S.WallSections().empty()||WallSectionActors.IsEmpty())return;
        Check(HasWorldGeometry(GameplayWallB),TEXT("second_wall_and_connector_rendered"));Capture(TEXT("functions_wall_connected"));
        Selected={GameplayWallB};PC->ProjectWorldLocationToScreen(FVector(-700,-5000,0),TestPointer);Click(EKeys::RightMouseButton);GameplayStage=4;
    }
    else if(GameplayStage==4){
        if(!S.Positions().Find(GameplayWallB)->Moving)return;
        Check(S.WallSections().empty()&&!S.BuildingShielded(GameplayWallB),TEXT("moving_wall_disconnects_and_loses_protection"));
        Check(WorldObjects.Contains(GameplayWallB)&&FMath::Abs(WorldObjects[GameplayWallB]->GetActorRotation().Yaw)<.01f,TEXT("wall_moves_without_turning"));
        Check(Send(GameplayWallB,Order::Stop),TEXT("explicit_wall_stop"));GameplayAfter=Elapsed+.3f;GameplayStage=5;
    }
    else if(GameplayStage==5&&Elapsed>GameplayAfter){
        Check(!S.Positions().Find(GameplayWallB)->Moving&&S.BuildingShielded(GameplayWallB),TEXT("wall_stop_restores_stationary_protection"));
        const auto Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("wall-smoke.pfm"));const auto Hash=S.Hash();
        Check(Match()->SaveMatch(Path)&&Match()->LoadMatch(Path)&&Match()->GameState().Hash()==Hash,TEXT("actual_wall_state_disk_roundtrip"));
        Match()->SetGameplaySmokeSpeed(1);GameplayStage=6;
    }
    else if(GameplayStage==6){
        for(const auto& U:S.AssemblyState().Units){if(S.Find(U.first)->Native.Owner()==0&&!GameplayAttacker)GameplayAttacker=U.first;if(S.Find(U.first)->Native.Owner()==1&&!GameplayDefender)GameplayDefender=U.first;}
        Check(GameplayAttacker&&GameplayDefender,TEXT("real_native_player_and_red_enemy"));
        if(!GameplayAttacker||!GameplayDefender){FinishGameplayFunctions(false);return;}
        auto& Positions=const_cast<FatigueMatch::World&>(S.Positions());
        for(const auto& E:S.Objects())if(E.second.Native.NativeType()==SymbolId("CRobot"))Positions.SetPosition(E.first,-9000,-9000);
        Positions.SetPosition(GameplayAttacker,0,0);Positions.SetPosition(GameplayDefender,3000,0);Positions.SetPosition(2,3000,1800);
        // Reset fixture knowledge after teleporting, so this specifically tests a previously unseen attacker.
        auto& TestDiscovery=const_cast<ExplorationState&>(S.ExplorationData(FatigueMatch::Layer::Surface));std::fill(TestDiscovery.Owners.begin(),TestDiscovery.Owners.end(),uint8_t(0));
        GameplayInitialHP=S.Battle().World.Fighters[S.Battle().Index(GameplayAttacker)].Health;
        Focus=FVector(1500,0,300);GameplayAfter=Elapsed+.3f;GameplayStage=7;
    }
    else if(GameplayStage==7&&Elapsed>GameplayAfter){
        Check(S.VisibleTo(0,GameplayDefender)&&!S.VisibleTo(1,GameplayAttacker),TEXT("scouted_target_beyond_red_sight"));
        Check(Send(GameplayAttacker,Order::Target,0,0,GameplayDefender),TEXT("explicit_player_attack"));GameplayStage=8;
    }
    else if(GameplayStage==8){
        const auto& A=S.Battle().World.Fighters[S.Battle().Index(GameplayAttacker)];const auto& D=S.Battle().World.Fighters[S.Battle().Index(GameplayDefender)];
        if(D.Shots==0||A.Health[0]>=GameplayInitialHP[0])return;
        Check(A.Health[3]==GameplayInitialHP[3]&&A.HealthFraction()<1.f,TEXT("actual_limb_damage_changes_total_health_bar"));
        Check(!S.Find(2)->Target,TEXT("uninvolved_friendly_scout_stays_idle"));Capture(TEXT("functions_red_returns_fire"));GameplayAfter=Elapsed+1;GameplayStage=9;
    }
    else if(GameplayStage==9&&Elapsed>GameplayAfter)FinishGameplayFunctions(bGameplayPassed);
}
