#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "LayerWorld.h"
#include <functional>
#include "LayerTerrainView.generated.h"
class UInstancedStaticMeshComponent;
// Cutaway terrain presentation derived only from authoritative map cells.
// Row-run batching bounds update/draw costs; this actor owns no game rules.
UCLASS()
class ALayerTerrainView : public AActor {
 GENERATED_BODY()
public:
 ALayerTerrainView();virtual void BeginPlay()override;
 void Present(const FatigueGame::LayerWorld& Map,int Layer,uint64 DiscoveryRevision,const std::function<bool(int,int)>& Known);
 int32 VisibleInstances()const;
 void Invalidate(){Revision=UINT64_MAX;}
private:
 UPROPERTY() TObjectPtr<USceneComponent> Root;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Rock;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Bedrock;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> Asteroids;
 uint64 Discovery=UINT64_MAX,Revision=UINT64_MAX;int ActiveLayer=-1;
};
