#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SEditableTextBox.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
using namespace FatigueGame;
DEFINE_LOG_CATEGORY_STATIC(LogLANAcceptance,Log,All);
void AGameMatchPawn::TestLANConnection()
{
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("LANTestHost"));
    const bool HostLeaves=FParse::Param(FCommandLine::Get(),TEXT("LANHostLeaves"));
    auto Check=[&](bool V,const TCHAR* Name){bLANPassed &= V;UE_LOG(LogLANAcceptance,Display,TEXT("LANCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
    auto Finish=[&]()
    {
        FString Path;FParse::Value(FCommandLine::Get(),TEXT("LANReport="),Path);
        const auto Text=FString::Printf(TEXT("{\"passed\":%s,\"host\":%s,\"host_leaves\":%s,\"stage\":%d}"),bLANPassed?TEXT("true"):TEXT("false"),Host?TEXT("true"):TEXT("false"),HostLeaves?TEXT("true"):TEXT("false"),LANStage);
        const bool Saved=FFileHelper::SaveStringToFile(Text,*Path);bLANSmoke=false;FPlatformMisc::RequestExitWithStatus(false,bLANPassed&&Saved?0:1);
    };
    if(LANStage==1&&Match()->NetworkReady())
    {
        if(Host){if(Match()->Transport()->AcceptedCommands()<1)return;}
        else
        {
            const auto& S=Match()->GameState();
            Check(Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(1),1,3,Order::Move,-3500,-6500,0})==FatigueMatch::Result::Accepted,TEXT("connection_fixture_remote_movement"));
        }
        LANStage=90;LANAfter=Elapsed;
    }
    else if(LANStage==90)
    {
        const auto& S=Match()->GameState();
        if(Host==HostLeaves)
        {
            if(Elapsed-LANAfter<1||!S.Positions().Find(3)->Moving)return;
            const uint64 Before=LANFinalHash;LeaveLAN();
            Check(!Match()->IsNetworkMatch()&&Match()->GameState().Hash()==Before,TEXT("leave_restores_exact_prior_local_session"));
            LANStage=91;Finish();
        }
        else if(Host)
        {
            if(Match()->Transport()->Clients()!=0||S.Positions().Find(3)->Moving)return;
            bool Idle=true;for(const auto& E:S.Objects())if(E.second.Native.Owner()==1)Idle &= !E.second.Target&&!S.Positions().Find(E.first)->Moving;
            Check(Idle&&Match()->NetworkReady(),TEXT("departed_players_units_stop_host_continues"));LANStage=91;Finish();
        }
        else if(Match()->Transport()->Failed())
        {
            Check(!Match()->NetworkReady()&&Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(1),1,3,Order::Move,0,0,0})==FatigueMatch::Result::InvalidOrder,TEXT("host_loss_disables_remote_commands"));
            LANFinalTick=S.Tick();LANAfter=Elapsed;LANStage=92;
        }
    }
    else if(LANStage==92&&Elapsed-LANAfter>.5f)
    {Check(Match()->GameState().Tick()==LANFinalTick,TEXT("host_loss_freezes_latest_authoritative_state"));Finish();}
}
void AGameMatchPawn::FinishLANTest(bool Passed)
{
    const auto* Net=Match()->Transport();
    const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"player\":%u,\"tick\":%llu,\"hash\":\"%llu\",\"stage\":%d,\"menu_host_join\":%s,\"both_players_build_and_produce\":%s,\"three_layer_movement\":%s,\"foreign_arm_recovery_and_combat\":%s,\"ownership_enforced\":%s,\"accepted\":%llu,\"rejected\":%llu}"),Passed?TEXT("true"):TEXT("false"),Match()->LocalPlayer(),(unsigned long long)LANFinalTick,(unsigned long long)LANFinalHash,LANStage,LANStage>=2?TEXT("true"):TEXT("false"),Passed?TEXT("true"):TEXT("false"),Passed?TEXT("true"):TEXT("false"),(Passed&&!FParse::Param(FCommandLine::Get(),TEXT("MirrorStartSmoke")))?TEXT("true"):TEXT("false"),Passed?TEXT("true"):TEXT("false"),(unsigned long long)(Net?Net->AcceptedCommands():0),(unsigned long long)(Net?Net->RejectedCommands():0));
    FString Path;FParse::Value(FCommandLine::Get(),TEXT("LANReport="),Path);
    Passed &= !Path.IsEmpty()&&FFileHelper::SaveStringToFile(Report,*Path);
    UE_LOG(LogLANAcceptance,Display,TEXT("LANGameplayTest %s stage=%d"),Passed?TEXT("PASS"):TEXT("FAIL"),LANStage);
    bLANSmoke=false;FPlatformMisc::RequestExitWithStatus(false,Passed?0:1);
}
void AGameMatchPawn::TestLAN()
{
    auto Check=[&](bool V,const TCHAR* Name){bLANPassed &= V;UE_LOG(LogLANAcceptance,Display,TEXT("LANCheck %s %s"),Name,V?TEXT("PASS"):TEXT("FAIL"));};
    if(Elapsed>150){FinishLANTest(false);return;}
    const bool Host=FParse::Param(FCommandLine::Get(),TEXT("LANTestHost"));
    auto* PC=Cast<APlayerController>(GetController());
    auto Click=[&](FKey Key){TestKey(Key);TestKey(Key,IE_Released);};
    if(LANStage==0&&Elapsed>3)
    {
        FString Endpoint=TEXT("127.0.0.1:28743");FParse::Value(FCommandLine::Get(),TEXT("LANEndpoint="),Endpoint);
        ToggleLAN();Check(LANMenuOpen()&&LANHostButton.IsValid()&&LANJoinButton.IsValid(),TEXT("in_game_host_join_panel"));
        LANEndpoint->SetText(FText::FromString(Endpoint));
        // Exercise the same actual Slate buttons a player clicks.
        LANFinalHash=Match()->GameState().Hash();
        if(Host&&FParse::Param(FCommandLine::Get(),TEXT("MirrorStartSmoke"))){CycleSetupFaction(1);CycleSetupFaction(1);}
        else if(Host&&!FParse::Param(FCommandLine::Get(),TEXT("LANConnectionSmoke"))){CycleSetupFaction(0);CycleSetupFaction(1);}
        auto Button=Host?LANHostButton:LANJoinButton;Button->SimulateClick();
        if(Host)Check(!Match()->NetworkReady()&&Match()->GameState().Tick()==0,TEXT("host_waits_at_start_for_guest"));
        Check(Match()->IsNetworkMatch()&&!LANMenuOpen(),TEXT("menu_button_starts_match"));LANStage=1;
    }
    if(FParse::Param(FCommandLine::Get(),TEXT("LANConnectionSmoke"))){TestLANConnection();return;}
    if(!Match()->IsNetworkMatch())return;
    if(Match()->Transport()->Failed()){FinishLANTest(false);return;}
    if(!Match()->NetworkReady()||(!Host&&!Match()->Transport()->ReceivedSnapshots()))return;
    const auto& S=Match()->GameState();const uint8 Player=Match()->LocalPlayer();
    const uint32 PracticeChassis=Player?4u:2u,OpponentChassis=Player?2u:4u;
    const int ChassisX=Player?-2600:-5900,ChassisY=-6250;
    auto Send=[&](uint32 Id,Order Action,int X=0,int Y=0,uint32 Target=0)
    {return Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Player),Player,Id,Action,X,Y,Target})==FatigueMatch::Result::Accepted;};
    if(LANStage==1)
    {
        if(Host&&Match()->Transport()->Clients()!=1)return;
        Check(S.Battle().Enabled&&S.BaseState().Enabled&&S.TerrainState().Enabled&&S.PlayerControlled()==3,TEXT("current_gameplay_and_both_manual_players"));
        uint32 Underground=0,Orbit=0;
        for(const auto& E:S.Objects())if(E.second.Native.Owner()==Player)
        {
            const auto* P=S.Positions().Find(E.first);const auto Type=E.second.Native.NativeType();
            if(Type==SymbolId("CRobot")&&!LANUnit)LANUnit=E.first;
            if(Type==SymbolId("CHoverTruck")&&P->Battlefield==FatigueMatch::Layer::Surface)LANTruck=E.first;
            if(Type==SymbolId("CVehicleFactory"))LANFactory=E.first;
            if(Type==SymbolId("CHoverTruck")&&P->Battlefield==FatigueMatch::Layer::Underground)Underground=E.first;
            if(Type==SymbolId("CHoverJet")&&P->Battlefield==FatigueMatch::Layer::Orbit)Orbit=E.first;
        }
        LANOther=Player?1:3;Check(LANUnit&&LANTruck&&LANFactory&&Underground&&Orbit,TEXT("both_players_have_bases_builders_and_three_layers"));
        if(!LANUnit||!LANTruck||!LANFactory||!Underground||!Orbit){FinishLANTest(false);return;}
        const auto R=Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(Player),Player,LANOther,Order::Move,0,0,0});
        Check(Host?R==FatigueMatch::Result::Ownership:R==FatigueMatch::Result::Accepted,TEXT("foreign_order_host_validation_or_remote_request"));
        Check(!Send(LANUnit,Order::Restart)&&!Send(LANUnit,Order::Sever),TEXT("debug_reset_and_damage_disabled"));
        const auto* U=S.Positions().Find(LANTruck);Focus=FVector(U->X,U->Y,400);Yaw=270;Pitch=65;TargetDistance=11000;
        Selected={LANTruck};LANAfter=Elapsed+.5f;LANStage=2;
    }
    else if(LANStage==2&&Elapsed>LANAfter)
    {
        bTestPointer=true;bool Found=false;const auto* Truck=S.Positions().Find(LANTruck);
        const auto Buttons=BaseButtons();
        for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==0&&Buttons[I].Type==SymbolId("CSolarPanel")){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}
        Check(Found&&bPlacing,TEXT("actual_solar_build_button"));Found=false;
        for(int Y=-7;Y<=7&&!Found;++Y)for(int X=-7;X<=7&&!Found;++X)
        {
            const int GX=Truck->X+X*250,GY=Truck->Y+Y*250;
            FVector2D P;if(std::hypot(double(GX-Truck->X),double(GY-Truck->Y))<1000||!S.CanPlace(LANTruck,SymbolId("CSolarPanel"),GX,GY)||!PC->ProjectWorldLocationToScreen(FVector(GX,GY,0),P)||OpaqueUI(P)||P.X<40||P.X>1800||P.Y<330||P.Y>800)continue;
            TestPointer=P;Click(EKeys::LeftMouseButton);Found=true;
        }
        Check(Found&&!bPlacing,TEXT("actual_player_construction_placement"));
        Check(Send(LANFactory,Order::Queue,1,0,SymbolId("CHoverTruck")),TEXT("player_queues_vehicle"));
        for(const auto& E:S.Objects())if(E.second.Native.Owner()==Player)
        {
            const auto* P=S.Positions().Find(E.first);
            if(E.second.Native.NativeType()==SymbolId("CHoverTruck")&&P->Battlefield==FatigueMatch::Layer::Underground)Check(Send(E.first,Order::Move,Player?2400:-2400,0),TEXT("offscreen_underground_order"));
            if(E.second.Native.NativeType()==SymbolId("CHoverJet"))Check(Send(E.first,Order::Move,Player?6000:-5000,Player?-5000:6000),TEXT("offscreen_orbit_order"));
        }
        Check(Send(PracticeChassis,Order::Move,ChassisX,ChassisY),TEXT("position_opposing_test_chassis"));
        Check(Send(LANUnit,Order::Move,Player?-3500:-5000,-6500),TEXT("explicit_rendezvous_order"));
        LANStage=3;
    }
    else if(LANStage==3)
    {
        const auto* P=S.Positions().Find(LANUnit);const auto* Other=S.Positions().Find(LANOther);
        if(P->Moving||Other->Moving||std::hypot(double(P->X-(Player?-3500:-5000)),double(P->Y+6500))>150||std::hypot(double(Other->X-(Player?-5000:-3500)),double(Other->Y+6500))>150)return;
        const auto* Chassis=S.Positions().Find(PracticeChassis);
        if(Chassis->Moving||std::hypot(double(Chassis->X-ChassisX),double(Chassis->Y-ChassisY))>150)return;
        Check(Send(PracticeChassis,Order::EjectCrew),TEXT("crew_evacuates_live_opposing_target"));
        Selected={LANUnit};Focus=FVector(-4250,-6500,400);TargetDistance=9000;Yaw=270;Pitch=65;
        const auto Buttons=BaseButtons();bool Found=false;
        for(int I=0;I<Buttons.Num();++I)if(Buttons[I].Action==28&&Buttons[I].Type==0){TestPointer=BaseButtonRect(I).GetCenter();Click(EKeys::LeftMouseButton);Found=true;break;}
        Check(Found,TEXT("actual_eject_arm_button"));LANStage=4;LANAfter=Elapsed+.5f;
    }
    else if(LANStage==4&&Elapsed>LANAfter)
    {
        if(!(S.Find(LANUnit)->Detached&1)||!(S.Find(LANOther)->Detached&1))return;
        for(const auto& E:S.PartsState().Parts)if(E.second.SourceUnit==LANOther&&E.second.SourcePart==0)LANPart=E.first;
        if(!LANPart)return;
        const bool Mirror=FParse::Param(FCommandLine::Get(),TEXT("MirrorStartSmoke"));
        Check(S.Find(LANOther)->Native.FactionSlot()==(Mirror?0:(Player?1:2))&&S.Find(LANUnit)->Native.FactionSlot()==(Mirror?0:(Player?2:1)),TEXT("host_faction_choices_on_both_peers"));
        const auto* C=S.PartsState().Find(LANPart);Check(C->Part.Slot==S.Find(LANOther)->Native.FactionSlot(),TEXT("enemy_native_variant_on_ground"));
        PC->ProjectWorldLocationToScreen(FVector(C->X,C->Y,120),TestPointer);Click(EKeys::RightMouseButton);Capture(Player?TEXT("lan_client_recovery"):TEXT("lan_host_recovery"));LANStage=5;
    }
    else if(LANStage==5)
    {
        const auto U=S.AssemblyState().Units.find(LANUnit);
        if(U==S.AssemblyState().Units.end()||(S.Find(LANUnit)->Detached&1)||U->second.Parts[0].Slot!=S.Find(LANOther)->Native.FactionSlot())return;
        Check(!S.Find(LANUnit)->Target||(S.Find(LANUnit)->ReturningFire&&S.Find(LANUnit)->Target==LANOther),TEXT("recovered_arm_idle_or_defending_actual_attacker"));
        LANShots=S.Battle().World.Fighters[S.Battle().Index(LANUnit)].Shots;
        // The captured Gatling can sever the opposing launcher before its second
        // cycle. Use each opponent's other, explicitly evacuated chassis so both
        // captured weapons can complete two firing cycles against real armor.
        if(!S.PoweredDown(OpponentChassis))return;
        if(!ProjectEntity(OpponentChassis,TestPointer)||Pick(TestPointer,false)!=OpponentChassis){Check(false,TEXT("opposing_chassis_visible_for_explicit_attack"));FinishLANTest(false);return;}
        Click(EKeys::RightMouseButton);LANStage=6;
    }
    else if(LANStage==6)
    {
        const auto& Fighter=S.Battle().World.Fighters[S.Battle().Index(LANUnit)];
        if(Fighter.Shots<LANShots+2)return;
        Check(Send(LANUnit,Order::Stop),TEXT("explicit_stop_after_captured_weapon_fires"));LANStage=7;
    }
    else if(LANStage==7)
    {
        int Solar[2]={},Produced[2]={};bool LayerMoves=true,Combat=true;
        for(const auto& E:S.Objects())
        {
            const auto* P=S.Positions().Find(E.first);const auto Type=E.second.Native.NativeType();
            if(Type==SymbolId("CSolarPanel")&&!E.second.Native.IsUnderConstruction())++Solar[E.second.Native.Owner()];
            if(Type==SymbolId("CHoverTruck")&&P->Battlefield==FatigueMatch::Layer::Surface&&E.first>21)++Produced[E.second.Native.Owner()];
            if(Type==SymbolId("CHoverTruck")&&P->Battlefield==FatigueMatch::Layer::Underground)LayerMoves &= !P->Moving&&P->X==(E.second.Native.Owner()?2400:-2400);
            if(Type==SymbolId("CHoverJet"))LayerMoves &= !P->Moving&&P->X==(E.second.Native.Owner()?6000:-5000);
        }
        for(uint32 Id:{1u,3u})
        {
            const auto& F=S.Battle().World.Fighters[S.Battle().Index(Id)];
            const auto& Target=S.Battle().World.Fighters[S.Battle().Index(Id==1?4u:2u)];
            bool Damaged=false;
            for(int Part=0;Part<4;++Part)Damaged |= Target.Health[Part]<Target.MaximumHealth[Part];
            // Wait for the damage to reach both targets and both Stop orders to execute.
            const auto* Unit=S.Find(Id);
            Combat &= F.Shots>=2&&Damaged&&!Unit->Target;
        }
        if(!Solar[0]||!Solar[1]||!Produced[0]||!Produced[1]||!LayerMoves||!Combat)return;
        if(Host){Check(Match()->Transport()->RejectedCommands()==1,TEXT("remote_foreign_unit_order_rejected_without_disconnect"));Match()->FreezeNetworkTest();}
        Capture(Player?TEXT("lan_client_complete"):TEXT("lan_host_complete"));LANFinalTick=S.Tick();LANFinalHash=S.Hash();LANAfter=Elapsed;LANStage=8;
    }
    else if(LANStage==8)
    {
        if(!Host&&S.Tick()!=LANFinalTick){LANFinalTick=S.Tick();LANFinalHash=S.Hash();LANAfter=Elapsed;return;}
        if(Elapsed-LANAfter<1)return;
        if(Host&&Match()->Transport()->MatchingClients(LANFinalTick,LANFinalHash)!=1)return;
        Check(Host||Match()->Transport()->RejectedCommands()==1,TEXT("matching_authoritative_state_and_owner_rejection"));
        FinishLANTest(bLANPassed);
    }
}
