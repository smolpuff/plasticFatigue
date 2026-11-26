#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "HAL/FileManager.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

using namespace FatigueGame;

void AGameMatchPawn::TestCrewPresentation()
{
    if (CrewTestStage==99) return;
    auto* PC=Cast<APlayerController>(GetController());
    auto& State=Match()->GameState();
    auto Finish=[&](bool Passed,const TCHAR* Detail)
    {
        FString Report=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("crew-presentation.json"));
        FParse::Value(FCommandLine::Get(),TEXT("CrewReport="),Report);
        const FString Result=FString::Printf(TEXT("{\"passed\":%s,\"stage\":%d,\"detail\":\"%s\",\"fieldEntity\":%u,\"modules\":%d,\"walkingStaff\":%d}"),
            Passed?TEXT("true"):TEXT("false"),CrewTestStage,Detail,CrewTestField,CrewModules.Num(),WalkingStaffCount);
        UE_LOG(LogTemp,Display,TEXT("CrewPresentation %s"),*Result);
        const bool Saved=FFileHelper::SaveStringToFile(Result,*Report);
        CrewTestStage=99;
        FPlatformMisc::RequestExitWithStatus(false,Passed&&Saved?0:1);
    };
    if (Elapsed>65) {Finish(false,TEXT("runtime timeout"));return;}
    if (!PC || Elapsed<2 || Elapsed<CrewTestAfter) return;
    auto Photo=[&](const TCHAR* Name)
    {
        FString Directory=FPaths::Combine(FPaths::ProjectSavedDir(),TEXT("GameCaptures"));
        FParse::Value(FCommandLine::Get(),TEXT("CrewCaptureDir="),Directory);
        IFileManager::Get().MakeDirectory(*Directory,true);
        FScreenshotRequest::RequestScreenshot(FPaths::Combine(Directory,FString(Name)+TEXT(".png")),true,false);
    };
    auto FocusOn=[&](uint32 Id,int Offset)
    {
        const auto* P=State.Positions().Find(Id);
        Focus=FVector(P->X+Offset,P->Y,95);
        Distance=TargetDistance=600;Pitch=18;
        // Stand outside the ejection/exit, looking back toward the larger source model.
        const auto* Source=State.Positions().Find(CrewTestUnit);
        Yaw=Id==CrewTestField ? FMath::RadiansToDegrees(FMath::Atan2(double(Source->Y-P->Y),double(Source->X-P->X))) : 195.f;
    };
    auto Ready=[&](int People)
    {
        if (People<=0 || CrewModules.Num()!=15) return false;
        for (const auto& Module:CrewModules)
        {
            const UStaticMesh* Mesh=Module->GetStaticMesh();
            if (!Mesh || Mesh->GetNumLODs()<2 || Mesh->GetStaticMaterials().IsEmpty() ||
                !Module->IsRegistered() || !Module->IsVisible() || Module->GetInstanceCount()!=People) return false;
        }
        return true;
    };
    switch (CrewTestStage)
    {
    case 0:
        for (const auto& Entry:State.Objects())
        {
            const uint32 Id=Entry.first;
            if (Entry.second.Native.Owner()!=Match()->LocalPlayer() ||
                State.Positions().Find(Id)->Battlefield!=FatigueMatch::Layer::Surface) continue;
            if (!CrewTestUnit && State.Battle().Index(Id)>=0 && State.CanEjectCrew(Id)) CrewTestUnit=Id;
            if (!CrewTestBuilding && State.IsBuilding(Id) && !State.IsDead(Id) &&
                Entry.second.Native.ManpowerReserved()>=1 && State.Operable(Id)) CrewTestBuilding=Id;
        }
        if (!CrewTestUnit) {Finish(false,TEXT("missing grounded Combot"));return;}
        if (!CrewTestBuilding)
        {
            // Isolated fixture for the ordinary staff effect, when the demo has no staffed building yet.
            auto& Fixture=const_cast<MatchState&>(State);
            auto& Economy=const_cast<PlayerEconomy&>(Fixture.Economy(0));
            Economy.ChangeCapacity(32,0);Economy.Thaw(32);
            CrewTestBuilding=Fixture.Spawn(0,0,FatigueMatch::Kind::GroundVehicle,FatigueMatch::Layer::Surface,SymbolId("CCryoFarm"),-6200,-4900,0);
        }
        Selected={CrewTestUnit}; BaseAction(54);
        ++CrewTestStage;
        break;
    case 1:
        for (const auto& Entry:State.AssemblyState().Crews)
            if (Entry.second.Field && !Entry.second.Lost) {CrewTestField=Entry.second.Field;break;}
        if (!CrewTestField) return;
        if (!State.PoweredDown(CrewTestUnit) || !Ready(3)) {Finish(false,TEXT("field deployment or cooked module/LOD check failed"));return;}
        FocusOn(CrewTestField,0);
        Selected.Empty();CrewTestAfter=Elapsed+.4f;++CrewTestStage;
        break;
    case 2:
    {
        const auto* P=State.Positions().Find(CrewTestField);
        // A body-height click exercises the query-only group proxy, below the overhead label.
        if (!PC->ProjectWorldLocationToScreen(FVector(P->X,P->Y,100),TestPointer) || Pick(TestPointer,true)!=CrewTestField)
        {Finish(false,TEXT("field crew body pick failed"));return;}
        bTestPointer=true;TestKey(EKeys::LeftMouseButton);TestKey(EKeys::LeftMouseButton,IE_Released);
        if (!Selected.Contains(CrewTestField)) {Finish(false,TEXT("field crew selection failed"));return;}
        const auto* Source=State.Positions().Find(CrewTestUnit);
        const FVector Away=FVector(P->X-Source->X,P->Y-Source->Y,0).GetSafeNormal();
        const auto Goal=State.Navigation().Inflated(35).Nearest({P->X+FMath::RoundToInt32(Away.X*900),P->Y+FMath::RoundToInt32(Away.Y*900)});
        if (Match()->SubmitGameCommand({State.Tick()+1,State.NextSequence(0),0,CrewTestField,Order::MoveOnly,Goal.X,Goal.Y})!=FatigueMatch::Result::Accepted)
        {Finish(false,TEXT("crew move rejected"));return;}
        ++CrewTestStage;break;
    }
    case 3:
    {
        auto* HUD=Cast<AGameMatchHUD>(PC->GetHUD());
        if (!HUD || HUD->CrewPortraitSubject!=CrewTestField || !State.Positions().Find(CrewTestField)->Moving) return;
        FTransform Pose;CrewModules[10]->GetInstanceTransform(0,Pose,true);CrewTestJoint=Pose.GetRotation();
        CrewTestAfter=Elapsed+.08f;++CrewTestStage;break;
    }
    case 4:
    {
        FTransform Pose;CrewModules[10]->GetInstanceTransform(0,Pose,true);
        if (Pose.GetRotation().AngularDistance(CrewTestJoint)<.03) return;
        FocusOn(CrewTestField,0);
        Photo(TEXT("crew_01_field"));StopOrders();
        CrewTestAfter=Elapsed+.5f;++CrewTestStage;break;
    }
    case 5:
        if (State.Positions().Find(CrewTestField)->Moving) {Finish(false,TEXT("player stop failed"));return;}
        FocusOn(CrewTestBuilding,State.FootprintForPlacement(CrewTestBuilding)+100);
        Selected={CrewTestBuilding};ToggleStaff();
        ++CrewTestStage;break;
    case 6:
        if (WalkingStaffCount<=0) return;
        if (!Ready(3+WalkingStaffCount)) {Finish(false,TEXT("evacuation module batches failed"));return;}
        if (State.Tick()-StaffViews[CrewTestBuilding].Started<14) return;
        Photo(TEXT("crew_02_evacuation"));CrewTestAfter=Elapsed+.8f;++CrewTestStage;break;
    case 7:
        Finish(true,TEXT("ejection, selection, HUD portrait, moving shin, stop, staffed building evacuation and cooked LODs"));
        break;
    }
}
