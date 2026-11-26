#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "../ProofViewer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace FatigueGame;

void AGameMatchPawn::TestFactionArms()
{
    if(FactionArmStage==99 || Elapsed<2 || Elapsed<FactionArmAfter)return;
    int Faction=0;FParse::Value(FCommandLine::Get(),TEXT("FactionArmSmoke="),Faction);
    auto& S=const_cast<MatchState&>(Match()->GameState());
    auto Finish=[&](bool Pass,const TCHAR* Reason){
        FString File=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("faction-arms.json"));
        FParse::Value(FCommandLine::Get(),TEXT("FactionArmReport="),File);
        const FString Report=FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"faction\":%d,\"arms\":%d,\"detail\":\"%s\"}"),
            Pass?TEXT("true"):TEXT("false"),FactionArmStage,Faction,ArmTrials.Num(),Reason);
        UE_LOG(LogTemp,Display,TEXT("FactionArms %s"),*Report);
        const bool Saved=FFileHelper::SaveStringToFile(Report,*File);
        FactionArmStage=99;FPlatformMisc::RequestExitWithStatus(false,Pass&&Saved?0:1);
    };
    if(Elapsed>130 || Faction<0 || Faction>2){Finish(false,TEXT("invalid faction or test timeout"));return;}
    if(S.Tick()<FactionArmTick)return;
    auto Command=[&](uint32 Id,Order Action,int X=0,int Y=0,uint32 Target=0){
        return Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,Id,Action,X,Y,Target})==FatigueMatch::Result::Accepted;
    };
    auto Photo=[&](const FString& Name){
        FString Dir=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GameCaptures"));
        FParse::Value(FCommandLine::Get(),TEXT("ArmCaptureDir="),Dir);
        IFileManager::Get().MakeDirectory(*Dir,true);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Dir,Name+TEXT(".png")),true,false);
    };
    if(FactionArmStage==0){
        ToggleLAN();
        for(int I=0;I<Faction;++I)CycleSetupFaction(0);
        StartLocalFromMenu();
        if(LANMenuOpen() || S.Find(1)->Native.FactionSlot()!=Faction || S.Find(13)->Native.FactionSlot()!=Faction){
            Finish(false,TEXT("new local seat or builder faction mismatch"));return;
        }
        const char* const Lists[][8]={
            {"CBasicHandArm","CArmorFistArm","CEnergyBlasterArm","CEnergyShieldArm","CKatanaSwordArm","CLaserSwordArm","CLongMissileArm"},
            {"CBasicHandArm","CAxeArm","CCarpetBombArm","CGattlingGunArm","CHammerHandArm","CBladeFistArm"},
            {"CBasicHandArm","CHomingMissilesArm","CPlasmaCannonArm","CSniperLaserArm","CRotaryBladeArm","CElectroGripArm","CPowerFistArm","CShieldArm"}
        };
        Match()->SetGameplaySmokeSpeed(18);
        for(int Seat=0;Seat<2;++Seat){auto& E=const_cast<PlayerEconomy&>(S.Economy(Seat));E.ChangeCapacity(1000,100000);E.Thaw(900);E.IncreaseMetajoules(90000);}
        for(const auto* Name:Lists[Faction]){
            if(!Name)break;
            const int I=ArmTrials.Num(),X=-9000+(I%4)*2900,Y=-8500+(I/4)*4500;
            auto& Trial=ArmTrials.AddDefaulted_GetRef();Trial.Type=SymbolId(Name);
            auto Spawn=[&](const char* Type,int DX,int DY){return S.Spawn(0,Faction,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId(Type),X+DX,Y+DY,0);};
            Trial.Factory=Spawn("CRobotPartFactory",0,0);Trial.Bay=Spawn("CRobotAssemblyBay",0,1500);
            if(!Trial.Factory||!Trial.Bay||!Command(7,Order::TrainCrew,1)){
                Finish(false,TEXT("facility fixture or crew training failed"));return;
            }
            Selected={Trial.Factory};MenuPage=0;
            TSet<uint32> Offered;bool Submitted=false;
            for(int Page=0;Page<3;++Page){
                MenuPage=Page;const auto Buttons=BaseButtons();
                for(const auto& B:Buttons)if(B.Action==8 && B.Slot==Faction && PartCatalog::Find(B.Type)->Kind==0){
                    Offered.Add(B.Type);
                    if(B.Type==Trial.Type && !Submitted){
                        BaseAction(B.Action,B.Type,B.Slot);Submitted=!S.CommandHistory().empty() && S.CommandHistory().back().Action==Order::PartQueue && S.CommandHistory().back().Target==B.Type;
                    }
                }
            }
            int Expected=0;for(const auto* N:Lists[Faction])if(N){++Expected;if(!Offered.Contains(SymbolId(N))){Finish(false,TEXT("missing faction arm in factory menu"));return;}}
            if(Offered.Num()!=Expected||!Submitted){Finish(false,TEXT("foreign arm in menu or manufacture rejected"));return;}
            auto& Store=const_cast<Workshop&>(S.PartsState());
            for(int Slot=2;Slot<4;++Slot){
                const auto Cargo=Store.Add({SymbolId(Slot==2?"CBasicLegs":"CBasicTorso"),uint8(Faction)},0,0,X,Y);
                if(!Cargo){Finish(false,TEXT("fixture chassis unavailable"));return;}
                Store.Parts.at(Cargo).Bay=Trial.Bay;
                const_cast<CombotVisuals&>(S.VisualState()).Cargo[Cargo]=uint8(Faction+1);
                if(!Command(Trial.Bay,Order::FitPart,Slot,0,Cargo)){Finish(false,TEXT("chassis fit rejected"));return;}
            }
        }
        ++FactionArmStage;
    }else if(FactionArmStage==1){
        TArray<uint32> Available;
        for(const auto& Crew:S.AssemblyState().Crews)if(S.CanAssignCrew(Crew.first,0,ArmTrials[0].Bay))Available.Add(Crew.first);
        if(Available.Num()<ArmTrials.Num())return;
        for(auto& T:ArmTrials){
            for(const auto& C:S.PartsState().Parts)if(C.second.Owner==0 && C.second.Part.Type==T.Type && C.second.Part.Slot==Faction && !C.second.Bay){T.Part=C.first;break;}
            if(!T.Part)return;
        }
        for(int I=0;I<ArmTrials.Num();++I){
            auto& T=ArmTrials[I];T.Crew=Available[I];
            // Isolate logistics: place the actual factory output in the bay's storage.
            auto& Store=const_cast<Workshop&>(S.PartsState());Store.Parts.at(T.Part).Bay=T.Bay;
            if(!Command(T.Bay,Order::AssignCrew,0,0,T.Crew)||!Command(T.Bay,Order::FitPart,I%2,0,T.Part)){Finish(false,TEXT("manufactured arm/crew assignment failed"));return;}
        }
        FactionArmTick=S.Tick()+1;++FactionArmStage;
    }else if(FactionArmStage==2){
        for(auto& T:ArmTrials)if(!Command(T.Bay,Order::Assemble,1)){Finish(false,TEXT("assembly rejected"));return;}
        ++FactionArmStage;
    }else if(FactionArmStage==3){
        for(int I=0;I<ArmTrials.Num();++I){
            auto& T=ArmTrials[I];T.Unit=S.AssemblyState().Crews.at(T.Crew).Unit;
            if(!T.Unit||!Models.Contains(T.Unit))return;
            const auto* Mount=Models[T.Unit]->InstalledEquipment(I%2);
            const auto& Recipe=S.AssemblyState().Units.at(T.Unit).Parts[I%2];
            if(Recipe.Type!=T.Type || Recipe.Slot!=Faction || !Mount || !Mount->IsVisible() ||
                !Mount->GetStaticMesh() || Mount->GetStaticMesh()->GetPathName()!=AProofMech::EquipmentPath(T.Type,Faction)){
                Finish(false,TEXT("installed roster or mounted mesh mismatch"));return;
            }
        }
        Match()->SetGameplaySmokeSpeed(1);++FactionArmStage;
    }else if(FactionArmStage==4){
        const auto& T=ArmTrials[FactionArmIndex];
        const auto* P=S.Positions().Find(T.Unit);Selected={T.Unit};Focus=FVector(P->X,P->Y,385);
        Distance=TargetDistance=1950;
        // Look from the installed arm side. Several bay exits face other
        // buildings, so check the entire corridor to the orbit camera.
        auto* Subject=Models[T.Unit].Get();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FactionArmCapture),true);
        Query.AddIgnoredActor(Subject);Query.AddIgnoredActor(this);
        const float Preferred=Subject->GetActorRotation().Yaw+(FactionArmIndex%2?145.f:215.f);
        bool Clear=false;
        for(float Elevation:{24.f,38.f,58.f}){
            for(float Offset:{0.f,35.f,-35.f,70.f,-70.f,105.f,-105.f,145.f,-145.f,180.f}){
                const auto Aim=FRotator(-Elevation,Preferred+Offset,0);
                const FVector Eye=Focus-Aim.Vector()*Distance;
                bool Blocked=false;
                for(const auto& B:WorldObjects){
                    if(!B.Value || B.Value->IsHidden() || !S.IsBuilding(B.Key))continue;
                    const auto Bounds=B.Value->GetComponentsBoundingBox().ExpandBy(95);
                    if(Bounds.IsInside(Eye) || FMath::LineBoxIntersection(Bounds,Focus,Eye,Eye-Focus)){Blocked=true;break;}
                }
                if(Blocked || GetWorld()->LineTraceTestByChannel(Focus,Eye,ECC_Visibility,Query))continue;
                Yaw=Aim.Yaw;Pitch=Elevation;Clear=true;break;
            }
            if(Clear)break;
        }
        if(!Clear){Finish(false,TEXT("no clear camera angle for equipped arm"));return;}
        FactionArmAfter=Elapsed+.35f;++FactionArmStage;
    }else if(FactionArmStage==5){
        const auto& T=ArmTrials[FactionArmIndex];
        Photo(FString::Printf(TEXT("faction_%d_%02d"),Faction,FactionArmIndex));
        FactionArmAfter=Elapsed+.25f;
        FactionArmStage=++FactionArmIndex<ArmTrials.Num()?4:6;
    }else if(FactionArmStage==6){
        for(int I=0;I<ArmTrials.Num();++I){
            auto& T=ArmTrials[I];const auto* P=S.Positions().Find(T.Unit);const int X=P->X-475,Y=P->Y;
            T.Enemy=S.AddDevelopmentCombot(1,X,Y,1);
            if(!T.Enemy||!Command(T.Unit,Order::SelectArm,I%2)||!Command(T.Unit,Order::Target,0,0,T.Enemy)){
                Finish(false,TEXT("selected arm attack rejected"));return;
            }
        }
        ++FactionArmStage;
    }else if(FactionArmStage==7){
        for(int I=0;I<ArmTrials.Num();++I){
            const auto& T=ArmTrials[I];const auto& World=S.Battle().World;
            const auto& F=World.Fighters[S.Battle().Index(T.Unit)];const auto& Enemy=World.Fighters[S.Battle().Index(T.Enemy)];
            if(F.ActiveArm!=I%2 || !(F.Shots||F.Attacks) || Enemy.Health==Enemy.MaximumHealth)return;
        }
        Finish(true,TEXT("faction selection; exact factory menu; ordered manufacture and assembly; named visible meshes; selected-arm combat with component damage"));
    }
}
