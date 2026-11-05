#include "LayerTerrainView.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
using namespace FatigueGame;
ALayerTerrainView::ALayerTerrainView(){Root=CreateDefaultSubobject<USceneComponent>(TEXT("TerrainRoot"));SetRootComponent(Root);
 static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
 auto Pool=[&](const TCHAR* Name){auto* C=CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);C->SetupAttachment(Root);C->SetStaticMesh(Cube.Object);C->SetMobility(EComponentMobility::Movable);C->SetCollisionProfileName(TEXT("BlockAll"));C->SetCollisionEnabled(ECollisionEnabled::NoCollision);return C;};
 Rock=Pool(TEXT("DiggableRockRuns"));Bedrock=Pool(TEXT("BedrockRuns"));Asteroids=Pool(TEXT("OrbitalLandRuns"));}
void ALayerTerrainView::BeginPlay(){Super::BeginPlay();auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Layers/EarthFloor.EarthFloor"));Rock->SetMaterial(0,Material);Asteroids->SetMaterial(0,Material);auto* Dark=UMaterialInstanceDynamic::Create(Material,this);Dark->SetVectorParameterValue(TEXT("GroundTint"),FLinearColor(.22f,.29f,.32f));Bedrock->SetMaterial(0,Dark);}
void ALayerTerrainView::Present(const LayerWorld& Map,int Layer,uint64 DiscoveryRevision,const std::function<bool(int,int)>& Known){if(!Map.Enabled){SetActorHiddenInGame(true);for(auto* C:{Rock.Get(),Bedrock.Get(),Asteroids.Get()})C->SetCollisionEnabled(ECollisionEnabled::NoCollision);ActiveLayer=-1;return;}SetActorHiddenInGame(false);
 if(Revision!=Map.Revision||Discovery!=DiscoveryRevision){Discovery=DiscoveryRevision;for(auto* C:{Rock.Get(),Bedrock.Get(),Asteroids.Get()})C->ClearInstances();
  for(int L=1;L<=2;++L){const auto& G=Map.Grids[L];for(int Y=0;Y<G.Width;++Y)for(int X=0;X<G.Width;){const auto T=Map.Tiles[L][Y*G.Width+X];const auto Q=G.Center(Y*G.Width+X);if(L==1&&!Known(Q.X,Q.Y)){++X;continue;}if(T!=Ground::Rock&&T!=Ground::Bedrock&&T!=Ground::Asteroid){++X;continue;}const int Start=X;while(X<G.Width&&Map.Tiles[L][Y*G.Width+X]==T){const auto C=G.Center(Y*G.Width+X);if(L==1&&!Known(C.X,C.Y))break;++X;}const float Height=L==1?400.f:1200.f;const FVector Position(G.Minimum+(Start+X)*.5*G.Cell,G.Minimum+(Y+.5)*G.Cell,L==1?Height*.5:-Height*.5);auto* C=T==Ground::Rock?Rock.Get():T==Ground::Bedrock?Bedrock.Get():Asteroids.Get();C->AddInstance(FTransform(FRotator::ZeroRotator,Position,FVector((X-Start)*G.Cell/100.f,G.Cell/100.f,Height/100.f)),true);}}
  Revision=Map.Revision;
 }
 if(ActiveLayer!=Layer){ActiveLayer=Layer;for(auto* C:{Rock.Get(),Bedrock.Get(),Asteroids.Get()}){const bool Show=C==Asteroids.Get()?Layer==2:Layer==1;C->SetVisibility(Show,true);C->SetCollisionEnabled(Show?ECollisionEnabled::QueryOnly:ECollisionEnabled::NoCollision);}}
}
int32 ALayerTerrainView::VisibleInstances()const{return ActiveLayer==1?Rock->GetInstanceCount()+Bedrock->GetInstanceCount():ActiveLayer==2?Asteroids->GetInstanceCount():0;}
