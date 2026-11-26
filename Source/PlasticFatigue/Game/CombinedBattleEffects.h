#pragma once
#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "DevelopmentBattle.h"
#include <functional>
#include "CombinedBattleEffects.generated.h"
class USceneComponent;class UInstancedStaticMeshComponent;class UPointLightComponent;class UNiagaraComponent;class UNiagaraSystem;
// Reuses the existing sample's real runtime effects without a second simulation.
UCLASS()
class ACombinedBattleEffects : public AActor {
 GENERATED_BODY()
public:
 ACombinedBattleEffects();virtual void BeginPlay()override;
 std::function<bool(FVector)> VisiblePoint=[](FVector){return true;};
 std::function<void(uint32,float)> ElectroImpact;
 void Present(const FatigueGame::DevelopmentBattle& Battle,FVector View,float Delta,bool Paused,int Layer);
 void Clear();int Shots=0,Hits=0,Melee=0,Severs=0;
 void Synchronize(const FatigueGame::DevelopmentBattle& B){Clear();Revision=B.Revision;LastCue=B.NextCue;}
 void EmitBuildingDamage(FVector Position,int Stage);
private:
 UPROPERTY() TObjectPtr<USceneComponent> Camera;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> ShotVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> SparkVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> FireVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> EnergyVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> SmokeVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> DebrisVisuals;
 UPROPERTY() TObjectPtr<UInstancedStaticMeshComponent> MissileVisuals;
 UPROPERTY() TArray<TObjectPtr<UPointLightComponent>> BlastLights;
 UPROPERTY() TObjectPtr<UNiagaraSystem> HeavyExplosion;
 TArray<TWeakObjectPtr<UNiagaraComponent>> HeavyEffects;
 struct Particle{FVector Position,Velocity;float Age,Duration,Size;int Kind;};TArray<Particle> BattleParticles;
 CombatSample::World Duel;float LightLife[4]={0,0,0,0};int LightCursor=0;float Elapsed=0,ImpactCaptureTime=-1,ExhaustBudget=0;
 uint64 LastCue=0,Revision=UINT64_MAX;int ActiveLayer=-1;
 void ClearHeavyEffects();void Blast(FVector Position,float Strength,int Kind=0);void RenderBattleEffects(float Delta);
};
