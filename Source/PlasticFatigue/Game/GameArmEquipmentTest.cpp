#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "../ProofViewer.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace FatigueGame;

void AGameMatchPawn::TestArmEquipment()
{
    if(ArmTestStage==99 || Elapsed<2)return;
    auto& S=const_cast<MatchState&>(Match()->GameState());
    const char* Recipes[2][4]={{"CKatanaSwordArm","CShieldArm","CBasicLegs","CBasicTorso"},
        {"CEnergyShieldArm","CAxeArm","CBasicLegs","CBasicTorso"}};
    auto Finish=[&](bool Pass,const TCHAR* Reason){
        FString Path=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("arm-equipment.json"));
        FParse::Value(FCommandLine::Get(),TEXT("ArmEquipmentReport="),Path);
        const FString Result=FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"detail\":\"%s\",\"units\":[%u,%u]}"),
            Pass?TEXT("true"):TEXT("false"),ArmTestStage,Reason,ArmUnit[0],ArmUnit[1]);
        UE_LOG(LogTemp,Display,TEXT("ArmEquipment %s"),*Result);
        const bool Saved=FFileHelper::SaveStringToFile(Result,*Path);ArmTestStage=99;
        FPlatformMisc::RequestExitWithStatus(false,Pass&&Saved?0:1);
    };
    if(Elapsed>80){Finish(false,TEXT("runtime timeout"));return;}
    if(Elapsed<ArmAfter || S.Tick()<ArmAfterTick)return;
    auto OrderAt=[&](uint32 Id,Order Action,int X=0,uint32 Target=0){
        return Match()->SubmitGameCommand({S.Tick()+1,S.NextSequence(0),0,Id,Action,X,0,Target})==FatigueMatch::Result::Accepted;
    };
    auto CameraAt=[&](int I){
        auto* Model=Models.FindRef(ArmUnit[I]).Get();const auto Pos=Model->GetActorLocation();
        Selected={ArmUnit[I]};Focus=Pos+FVector(0,0,385);
        // Look across the blades from above the surrounding bay frontage.
        Yaw=Model->GetActorRotation().Yaw+(I==0?135:225);
        Pitch=55;Distance=TargetDistance=1850;
    };
    auto Photo=[&](const TCHAR* Name){
        FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GameCaptures"));
        FParse::Value(FCommandLine::Get(),TEXT("ArmCaptureDir="),Directory);
        IFileManager::Get().MakeDirectory(*Directory,true);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory,FString(Name)+TEXT(".png")),true,false);
    };
    if(ArmTestStage==0){
        Match()->SetGameplaySmokeSpeed(12);
        for(int Seat=0;Seat<2;++Seat){
            auto& Economy=const_cast<PlayerEconomy&>(S.Economy(Seat));
            Economy.ChangeCapacity(180,10000);Economy.Thaw(150);Economy.IncreaseMetajoules(9000);
        }
        // Only the completed facilities, budget and stored parts are supplied.
        // Match orders perform crew training, draft assignment, assembly and combat.
        auto& Store=const_cast<Workshop&>(S.PartsState());
        for(int I=0;I<2;++I){
            // Both exits face the open southern yard. The northern site overlaps
            // the decorative tower footprint even though simulation permits it.
            const int Y=-5700-I*2400;
            ArmBay[I]=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CRobotAssemblyBay"),-3800,Y,0);
            const auto Farm=S.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CCryoFarm"),-6000,Y,0);
            if(!ArmBay[I] || !Farm || !OrderAt(Farm,Order::TrainCrew,1)){Finish(false,TEXT("facility or training failed"));return;}
            for(int Slot=0;Slot<4;++Slot){
                const uint32 Cargo=Store.Add({SymbolId(Recipes[I][Slot]),0},0,0,-3800,Y);
                if(!Cargo){Finish(false,TEXT("fixture cargo failed"));return;}
                Store.Parts.at(Cargo).Bay=ArmBay[I];
                if(!OrderAt(ArmBay[I],Order::FitPart,Slot,Cargo)){Finish(false,TEXT("fit order rejected"));return;}
            }
        }
        ++ArmTestStage;
    }else if(ArmTestStage==1){
        TArray<uint32> Available;
        for(const auto& C:S.AssemblyState().Crews)if(S.CanAssignCrew(C.first,0,ArmBay[0]))Available.Add(C.first);
        if(Available.Num()<2)return;
        for(int I=0;I<2;++I){
            ArmCrew[I]=Available[I];
            if(!OrderAt(ArmBay[I],Order::AssignCrew,0,ArmCrew[I])){Finish(false,TEXT("crew assignment failed"));return;}
        }
        ArmAfterTick=S.Tick()+1;++ArmTestStage;
    }else if(ArmTestStage==2){
        for(const auto Bay:ArmBay)if(!OrderAt(Bay,Order::Assemble,1)){Finish(false,TEXT("assembly rejected"));return;}
        ++ArmTestStage;
    }else if(ArmTestStage==3){
        for(int I=0;I<2;++I){
            ArmUnit[I]=S.AssemblyState().Crews.at(ArmCrew[I]).Unit;
            if(!ArmUnit[I]||!Models.Contains(ArmUnit[I]))return;
            for(int Slot=0;Slot<2;++Slot){
                const auto Id=SymbolId(Recipes[I][Slot]);const auto* Mount=Models[ArmUnit[I]]->InstalledEquipment(Slot);
                if(S.AssemblyState().Units.at(ArmUnit[I]).Parts[Slot].Type!=Id || !Mount || !Mount->GetStaticMesh() ||
                    !Mount->IsVisible() || Mount->GetStaticMesh()->GetPathName()!=AProofMech::EquipmentPath(Id)){
                    Finish(false,TEXT("installed named part / mesh mismatch"));return;
                }
            }
        }
        Match()->SetGameplaySmokeSpeed(1);CameraAt(0);ArmAfter=Elapsed+.8f;++ArmTestStage;
    }else if(ArmTestStage==4){
        Photo(TEXT("arms_01_katana_kshield"));ArmAfter=Elapsed+.4f;++ArmTestStage;
    }else if(ArmTestStage==5){
        CameraAt(1);ArmAfter=Elapsed+.6f;++ArmTestStage;
    }else if(ArmTestStage==6){
        Photo(TEXT("arms_02_axe_eshield"));
        for(int I=0;I<2;++I){
            const auto* P=S.Positions().Find(ArmUnit[I]);const int X=P->X+480,Y=P->Y;
            ArmTarget[I]=S.AddDevelopmentCombot(1,X,Y,1);
            if(!ArmTarget[I]||!OrderAt(ArmUnit[I],Order::SelectArm,I)||!OrderAt(ArmUnit[I],Order::Target,0,ArmTarget[I])){
                Finish(false,TEXT("explicit arm selection or attack failed"));return;
            }
        }
        ++ArmTestStage;
    }else if(ArmTestStage==7){
        for(int I=0;I<2;++I){
            const auto& F=S.Battle().World.Fighters[S.Battle().Index(ArmUnit[I])];
            const auto& Target=S.Battle().World.Fighters[S.Battle().Index(ArmTarget[I])];
            if(F.ActiveArm!=I || F.Attacks<1 || Target.Health==Target.MaximumHealth)return;
        }
        Photo(TEXT("arms_03_melee"));ArmAfter=Elapsed+.4f;++ArmTestStage;
    }else if(ArmTestStage==8){
        if(!OrderAt(ArmUnit[1],Order::EjectArm,1)){Finish(false,TEXT("salvage ejection failed"));return;}
        ArmAfterTick=S.Tick()+1;++ArmTestStage;
    }else if(ArmTestStage==9){
        for(const auto& Item:S.PartsState().Parts)if(Item.second.SourceUnit==ArmUnit[1] && Item.second.SourcePart==1){
            auto* Actor=CargoActors.FindRef(Item.first).Get();if(!Actor)return;
            TInlineComponentArray<UStaticMeshComponent*> Meshes;Actor->GetComponents(Meshes);
            const FString Path=AProofMech::EquipmentPath(SymbolId("CAxeArm"));
            for(const auto* Mesh:Meshes)if(Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetPathName()==Path &&
                !Models[ArmUnit[1]]->InstalledEquipment(1)->IsVisible()){
                Finish(true,TEXT("two ordered assemblies; four mounted meshes; both selected blades attacked; ejected axe retained its mesh"));return;
            }
            Finish(false,TEXT("salvage appearance mismatch"));return;
        }
    }
}
