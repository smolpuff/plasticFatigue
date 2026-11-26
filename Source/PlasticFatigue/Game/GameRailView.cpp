#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "DrawDebugHelpers.h"
using namespace FatigueGame;
void AGameMatchPawn::RenderRailSystems(){
 const auto& S=Match()->GameState();TSet<uint64> Present;
 auto Part=[&](uint32 Id,int Number,FVector Offset,FVector Scale,bool Disc){
  const auto* P=S.Positions().Find(Id);if(!P)return;const uint64 Key=(uint64(Id)<<4)|Number;Present.Add(Key);auto& Weak=RailActors.FindOrAdd(Key);auto* A=Weak.Get();
  if(!A){A=GetWorld()->SpawnActor<AStaticMeshActor>();Weak=A;auto* M=A->GetStaticMeshComponent();M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,Disc?TEXT("/Engine/BasicShapes/Cylinder.Cylinder"):TEXT("/Engine/BasicShapes/Cube.Cube")));M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));M->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
  A->SetActorLocation(FVector(P->X,P->Y,0)+Offset);A->SetActorScale3D(Scale);A->SetActorRotation(FRotator::ZeroRotator);A->SetActorHiddenInGame(int(P->Battlefield)!=ActiveLayer||!S.VisibleTo(Match()->LocalPlayer(),Id));
 };
 for(const auto& M:S.RailState().Mounts){if(S.IsDead(M.first))continue;const float Built=FMath::Max(.05f,M.second.Progress);Part(M.first,0,FVector(0,0,400+100*Built),FVector(4,4,2*Built),false);Part(M.first,1,FVector(220,0,400+220*Built),FVector(7,M.second.Kind?1.8:.8,.8*Built),false);}
 for(const auto& D:S.RailState().Defenses){if(S.IsDead(D.first))continue;Part(D.first,0,FVector(0,0,600),FVector(3,3,4),true);
  for(int N=0;N<D.second.Discs;++N){const double Angle=S.Tick()/90.+N*2*PI/FMath::Max(1,D.second.Discs);Part(D.first,N+1,FVector(FMath::Cos(Angle)*700,FMath::Sin(Angle)*700,800+FMath::Sin(Angle*2)*100),FVector(1.4,1.4,.2),true);}
  if(Selected.Contains(D.first)){const auto* P=S.Positions().Find(D.first);if(int(P->Battlefield)==ActiveLayer)DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,30),RailSystems::DefenseRadius,80,D.second.Discs?FColor::Cyan:FColor::Red,false,0,0,3,FVector(1,0,0),FVector(0,1,0),false);}
 }
 for(auto I=RailActors.CreateIterator();I;++I)if(!Present.Contains(I.Key())){if(I.Value().IsValid())I.Value()->Destroy();I.RemoveCurrent();}
 for(const auto& P:S.RailState().Poles)if(P.Layer==ActiveLayer&&(P.Owner==Match()->LocalPlayer()||S.VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(P.Layer),P.X,P.Y))){const FVector Position(P.X,P.Y,RailSystems::Height(P));DrawDebugLine(GetWorld(),Position-FVector(0,0,180),Position,FColor::Cyan,false,0,0,8);}
 for(const auto& P:S.RailState().Shells)if(RailSystems::ShellLayer(P)==ActiveLayer&&(P.Owner==Match()->LocalPlayer()||S.VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(ActiveLayer),P.X,P.Y))){const FVector Position(P.X,P.Y,RailSystems::ShellHeight(P));DrawDebugSphere(GetWorld(),Position,P.Kind==1?70:45,10,P.Kind==1?FColor::Orange:FColor::Red,false,0,0,4);}
 if(bRailTargeting)for(auto Id:Selected)if(const auto* O=S.Find(Id);O&&O->Native.NativeType()==SymbolId("CRailGun")){const auto* P=S.Positions().Find(Id);if(int(P->Battlefield)==ActiveLayer||bRailPayload)DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,28),RailSystems::MinimumRange,80,FColor::Orange,false,0,0,4,FVector(1,0,0),FVector(0,1,0),false);}
}
