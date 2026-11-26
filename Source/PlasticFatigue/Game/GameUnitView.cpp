#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "DrawDebugHelpers.h"
using namespace FatigueGame;
void AGameMatchPawn::RenderUnitCombat(){
 const auto& S=Match()->GameState();TSet<uint32> Present;
 for(const auto& P:S.Objects()){const uint32 Type=P.second.Native.NativeType();if((Type!=SymbolId("CMissileCar")&&Type!=SymbolId("CMobileArtillery"))||S.IsDead(P.first))continue;Present.Add(P.first);const auto* Position=S.Positions().Find(P.first);auto& Weak=UnitWeaponActors.FindOrAdd(P.first);auto* A=Weak.Get();
  if(!A){A=GetWorld()->SpawnActor<AStaticMeshActor>();Weak=A;auto* M=A->GetStaticMeshComponent();M->SetMobility(EComponentMobility::Movable);M->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube")));M->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));M->SetCollisionEnabled(ECollisionEnabled::NoCollision);}
  float WeaponHeading=0;if(auto R=S.UnitCombatState().Shooters.find(P.first);R!=S.UnitCombatState().Shooters.end())WeaponHeading=R->second.Yaw;
  if(const auto* T=S.Positions().Find(P.second.Target)){const float Desired=FMath::RadiansToDegrees(FMath::Atan2(float(T->Y-Position->Y),float(T->X-Position->X)));WeaponHeading=Type==SymbolId("CMobileArtillery")?WeaponHeading+FMath::Clamp(FMath::FindDeltaAngleDegrees(WeaponHeading,Desired),-45.f,45.f):Desired;}
  A->SetActorLocation(FVector(Position->X,Position->Y,Type==SymbolId("CMobileArtillery")?260:230));A->SetActorRotation(FRotator(0,WeaponHeading,0));A->SetActorScale3D(Type==SymbolId("CMobileArtillery")?FVector(4,.55,.55):FVector(1.8,2.4,.8));A->SetActorHiddenInGame(int(Position->Battlefield)!=ActiveLayer||!S.VisibleTo(Match()->LocalPlayer(),P.first)||S.TerrainState().InTransit(P.first));
 }
 for(auto I=UnitWeaponActors.CreateIterator();I;++I)if(!Present.Contains(I.Key())){if(I.Value().IsValid())I.Value()->Destroy();I.RemoveCurrent();}
 for(const auto& P:S.UnitCombatState().Shots)if(P.Layer==ActiveLayer&&(P.Owner==Match()->LocalPlayer()||S.VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(P.Layer),P.X,P.Y))){const int Arc=P.Kind==UnitCombat::Shell?int(std::sin(double(P.Age)/P.Duration*3.141592653589793)*1500):0;const FVector At(P.X,P.Y,P.Z+Arc),Direction=FVector(P.EndX-P.X,P.EndY-P.Y,P.EndZ-P.Z).GetSafeNormal();if(P.Kind==UnitCombat::Bomb)DrawDebugSphere(GetWorld(),At,45,8,FColor::Orange,false,0,0,4);else DrawDebugLine(GetWorld(),At-Direction*(P.Kind==UnitCombat::Laser?300:120),At,P.Kind==UnitCombat::Laser?FColor::Cyan:P.Kind==UnitCombat::Missile?FColor::Orange:FColor::Yellow,false,0,0,5);}
 for(const auto& P:S.AbilityState().Pulses){if(P.second.Layer!=ActiveLayer||P.second.ReadyAt<=S.Tick()||P.second.ReadyAt-S.Tick()<=PartAbilities::PulseCooldown-30||!S.VisibleAt(Match()->LocalPlayer(),FatigueMatch::Layer(P.second.Layer),P.second.X,P.second.Y))continue;const float Fraction=1.f-float(P.second.ReadyAt-S.Tick()-(PartAbilities::PulseCooldown-30))/30;DrawDebugCircle(GetWorld(),FVector(P.second.X,P.second.Y,60),FMath::Max(30.f,Fraction*PartAbilities::PulseRadius),80,FColor::Cyan,false,0,0,8,FVector(1,0,0),FVector(0,1,0),false);}

 for(auto Id:Selected)if(S.CamoFieldActive(Id)&&S.Find(Id)->Native.Owner()==Match()->LocalPlayer()){const auto* P=S.Positions().Find(Id);if(int(P->Battlefield)==ActiveLayer)DrawDebugCircle(GetWorld(),FVector(P->X,P->Y,35),2400,80,FColor::Purple,false,0,0,3,FVector(1,0,0),FVector(0,1,0),false);}

}
