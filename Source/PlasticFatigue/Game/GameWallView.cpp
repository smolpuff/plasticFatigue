#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "DrawDebugHelpers.h"
using namespace FatigueGame;

void AGameMatchPawn::RenderWallSections()
{
    const auto& State=Match()->GameState();TSet<uint64> Present;
    for(const auto& Section:State.WallSections())
    {
        const uint64 Key=(uint64(Section.A)<<32)|Section.B;Present.Add(Key);
        auto& Weak=WallSectionActors.FindOrAdd(Key);auto* Actor=Weak.Get();
        if(!Actor)
        {
            Actor=GetWorld()->SpawnActor<AStaticMeshActor>();Weak=Actor;
            auto* Mesh=Actor->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));
            Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
        const FVector From(Section.From.X,Section.From.Y,280),To(Section.To.X,Section.To.Y,280);
        Actor->SetActorLocation((From+To)*.5);Actor->SetActorRotation((To-From).Rotation());
        Actor->SetActorScale3D(FVector(FMath::Max(1.,(To-From).Size()-860)/100.,1.3,5.6));
        Actor->SetActorHiddenInGame(Section.Layer!=ActiveLayer||!State.VisibleTo(Match()->LocalPlayer(),Section.A)||!State.VisibleTo(Match()->LocalPlayer(),Section.B));
    }
    for(auto I=WallSectionActors.CreateIterator();I;++I)if(!Present.Contains(I.Key()))
    {if(I.Value().IsValid())I.Value()->Destroy();I.RemoveCurrent();}
    TSet<uint64> TurretPresent;
    for(const auto& M:State.WallTurretState().Mounts){
        const auto* P=State.Positions().Find(M.first);const auto* Wall=State.Find(M.first);if(!P||!Wall)continue;
        float Heading=0;if(const auto* Target=State.Positions().Find(Wall->Target))Heading=FMath::RadiansToDegrees(FMath::Atan2(float(Target->Y-P->Y),float(Target->X-P->X)));
        for(int Part=0;Part<2;++Part){
            const uint64 Key=(uint64(M.first)<<1)|Part;TurretPresent.Add(Key);auto& Weak=WallTurretActors.FindOrAdd(Key);auto* Actor=Weak.Get();
            if(!Actor){Actor=GetWorld()->SpawnActor<AStaticMeshActor>();Weak=Actor;auto* Mesh=Actor->GetStaticMeshComponent();Mesh->SetMobility(EComponentMobility::Movable);Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));Mesh->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
            const FRotator Rotation(0,Heading,0);const float Build=FMath::Max(.05f,M.second.Progress);
            Actor->SetActorRotation(Rotation);
            Actor->SetActorLocation(FVector(P->X,P->Y,700)+Rotation.RotateVector(Part?FVector(160,0,150*Build):FVector(0,0,85*Build)));
            Actor->SetActorScale3D(Part?FVector(WallTurrets::Air(M.second.Type)?2.2:4.,WallTurrets::Air(M.second.Type)?2.6:.7,.7*Build):FVector(3.6,3.6,1.7*Build));
            Actor->SetActorHiddenInGame(int(P->Battlefield)!=ActiveLayer||!State.VisibleTo(Match()->LocalPlayer(),M.first));
        }
    }
    for(auto I=WallTurretActors.CreateIterator();I;++I)if(!TurretPresent.Contains(I.Key())){if(I.Value().IsValid())I.Value()->Destroy();I.RemoveCurrent();}
    for(const auto& Shot:State.WallTurretState().Shots)if(Shot.Layer==ActiveLayer&&State.VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(Shot.Layer),Shot.X,Shot.Y)){
        const bool Air=WallTurrets::Air(Shot.Type);const FVector Position(Shot.X,Shot.Y,Air?State.CombatHeight(Shot.Target):850);
        const FVector Direction=FVector(Shot.EndX-Shot.X,Shot.EndY-Shot.Y,0).GetSafeNormal();
        DrawDebugLine(GetWorld(),Position-Direction*(WallTurrets::Laser(Shot.Type)?400:100),Position,Air?FColor::Orange:WallTurrets::Laser(Shot.Type)?FColor::Cyan:FColor::Yellow,false,0,0,Air?12:5);
    }
}
