#include "CombinedBattleEffects.h"
#include "Components/SceneComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "NiagaraComponent.h"
#include "NiagaraFunctionLibrary.h"
#include "NiagaraSystem.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
DEFINE_LOG_CATEGORY_STATIC(LogCombinedEffects,Log,All);
ACombinedBattleEffects::ACombinedBattleEffects(){Camera=CreateDefaultSubobject<USceneComponent>(TEXT("EffectsRoot"));SetRootComponent(Camera);
    ShotVisuals=CreateDefaultSubobject<UInstancedStaticMeshComponent>(TEXT("BoundedProjectileAndImpactPool"));
    ShotVisuals->SetupAttachment(Camera);
    ShotVisuals->SetAbsolute(true,true,true);
    ShotVisuals->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    ShotVisuals->SetCastShadow(false);
    ShotVisuals->SetReceivesDecals(false);
    auto Pool=[&](const TCHAR* Name,UStaticMesh* Mesh)
    {
        auto* C=CreateDefaultSubobject<UInstancedStaticMeshComponent>(Name);C->SetupAttachment(Camera);C->SetAbsolute(true,true,true);
        C->SetStaticMesh(Mesh);C->SetCollisionEnabled(ECollisionEnabled::NoCollision);C->SetCastShadow(false);C->NumCustomDataFloats=1;return C;
    };
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Plane(TEXT("/Engine/BasicShapes/Plane.Plane"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cube(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static ConstructorHelpers::FObjectFinder<UStaticMesh> Cone(TEXT("/Engine/BasicShapes/Cone.Cone"));
    SparkVisuals=Pool(TEXT("ImpactSparks"),nullptr);
    FireVisuals=Pool(TEXT("ExplosionFire"),Plane.Object);SmokeVisuals=Pool(TEXT("SmokeAndDust"),Plane.Object);EnergyVisuals=Pool(TEXT("EnergyImpacts"),Plane.Object);
    DebrisVisuals=Pool(TEXT("HotDebris"),Cube.Object);MissileVisuals=Pool(TEXT("LiveMissiles"),Cone.Object);
    for(int I=0;I<4;++I)
    {
        auto* Light=CreateDefaultSubobject<UPointLightComponent>(*FString::Printf(TEXT("BlastLight%d"),I));
        Light->SetupAttachment(Camera);Light->SetAbsolute(true,true,true);Light->SetIntensityUnits(ELightUnits::Lumens);Light->SetIntensity(0);Light->SetAttenuationRadius(900);Light->SetCastShadows(false);BlastLights.Add(Light);
    }

}
void ACombinedBattleEffects::BeginPlay(){Super::BeginPlay();
    HeavyExplosion=LoadObject<UNiagaraSystem>(nullptr,TEXT("/Game/VisualProof/Effects/HeavyExplosion.HeavyExplosion"));
    if(HeavyExplosion)for(const auto& V:HeavyExplosion->GetExposedParameters().ReadParameterVariables())UE_LOG(LogCombinedEffects,Display,TEXT("FluidParameter %s"),*V.GetName().ToString());

    ShotVisuals->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Sphere.Sphere")));
    ShotVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Spark.Spark")));
    SparkVisuals->SetStaticMesh(ShotVisuals->GetStaticMesh());SparkVisuals->SetMaterial(0,ShotVisuals->GetMaterial(0));
    if(auto* Bolt=UMaterialInstanceDynamic::Create(ShotVisuals->GetMaterial(0),this)){Bolt->SetVectorParameterValue(TEXT("SparkColor"),FLinearColor(300.f,9000.f,50000.f));ShotVisuals->SetMaterial(0,Bolt);}
    FireVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/BattleFire.BattleFire")));
    if(auto* Energy=UMaterialInstanceDynamic::Create(FireVisuals->GetMaterial(0),this)) {Energy->SetVectorParameterValue(TEXT("BlastColor"),FLinearColor(300.f,7000.f,40000.f));EnergyVisuals->SetMaterial(0,Energy);}
    MissileVisuals->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,TEXT("/Game/VisualProof/Mech/CombatRocket.CombatRocket")));
    SmokeVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/BattleSmoke.BattleSmoke")));
    DebrisVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Gunmetal.Gunmetal")));
    MissileVisuals->SetMaterial(0,LoadObject<UMaterialInterface>(nullptr,TEXT("/Game/VisualProof/Materials/Paint_White.Paint_White")));

}
void ACombinedBattleEffects::Clear(){ClearHeavyEffects();BattleParticles.Empty();Shots=Hits=Melee=Severs=0;for(int I=0;I<4;++I){LightLife[I]=0;BlastLights[I]->SetIntensity(0);}for(auto* Pool:{ShotVisuals.Get(),SparkVisuals.Get(),FireVisuals.Get(),EnergyVisuals.Get(),SmokeVisuals.Get(),DebrisVisuals.Get(),MissileVisuals.Get()})Pool->ClearInstances();}
void ACombinedBattleEffects::EmitBuildingDamage(FVector Position,int Stage){for(int I=0;I<Stage*2&&BattleParticles.Num()<480;++I){const FVector Offset((I%3-1)*80,(I/3-1)*65,0);BattleParticles.Add({Position+Offset,FVector(12,6,70+Stage*15.f),0,2.8f,70.f+Stage*18,1});if(I<Stage)BattleParticles.Add({Position+Offset-FVector(0,0,45),FVector(0,0,45+Stage*8.f),0,.65f,60.f+Stage*15,0});}if(BattleParticles.Num()<500)BattleParticles.Add({Position,FVector(90,-40,65),0,.35f,5.f,2});}
void ACombinedBattleEffects::Present(const FatigueGame::DevelopmentBattle& Battle,FVector View,float Delta,bool Paused,int Layer){
 if(!Battle.Enabled){Clear();return;}const bool Visible=true;if(ActiveLayer!=Layer){Clear();ActiveLayer=Layer;LastCue=Battle.NextCue;}
 if(Revision!=Battle.Revision||LastCue>Battle.NextCue){Clear();LastCue=Battle.Cues.empty()?Battle.NextCue:Battle.Cues.front().Sequence-1;Revision=Battle.Revision;}
 SetActorLocation(View);SetActorHiddenInGame(!Visible);Elapsed+=Paused?0:Delta;Duel=Battle.World;for(const auto& S:Battle.StructureShots)Duel.Projectiles.push_back(S.Visual);
 for(const auto& C:Battle.Cues)if(C.Sequence>LastCue){LastCue=C.Sequence;const auto& E=C.Event;if(E.Layer!=Layer)continue;const FVector P(E.Position.X,E.Position.Y,E.Position.Z);if(!VisiblePoint(P))continue;
  if(E.Type==CombatSample::EventType::Shot)++Shots;else if(E.Type==CombatSample::EventType::ProjectileHit)++Hits;else if(E.Type==CombatSample::EventType::MeleeHit)++Melee;else if(E.Type==CombatSample::EventType::ArmSevered)++Severs;
  if(E.Type==CombatSample::EventType::AttackStarted)continue;
  if(E.Type==CombatSample::EventType::MeleeHit && E.Source>0 && E.Source<=Battle.World.ActiveCount){
    const auto& Source=Battle.World.Fighters[E.Source-1];const auto ImpactRole=Source.Weapons[Source.ActiveArm].Role;
    if(ImpactRole==CombatSample::ArmRole::ElectroGrip||ImpactRole==CombatSample::ArmRole::LaserSword||ImpactRole==CombatSample::ArmRole::RotaryBlade){
        for(int J=0;J<8&&BattleParticles.Num()<512;++J){
            const FVector V=FVector(FMath::Cos(J*PI/4)*290,FMath::Sin(J*PI/4)*290,110+J*17);
            BattleParticles.Add({P,V,0,.15f+J*.012f,19.f,3});
        }
        if(ImpactRole==CombatSample::ArmRole::ElectroGrip && ElectroImpact && E.Target>0 && E.Target<=Battle.World.ActiveCount)
            ElectroImpact(Battle.Entity(E.Target-1),Battle.World.Tick/30.f);
    }
  }
  const int WeaponKind=E.WeaponKind>=0?E.WeaponKind:E.Damage==9?0:1;
  if(E.Type==CombatSample::EventType::Shot){for(int I=0;I<3&&BattleParticles.Num()<512;++I)BattleParticles.Add({P,FVector::ZeroVector,0,.12f,70.f,WeaponKind==0?3:0});}
  else Blast(P,E.Type==CombatSample::EventType::Destroyed?3.f:E.Type==CombatSample::EventType::ArmSevered?1.5f:E.Type==CombatSample::EventType::MeleeHit?.65f:WeaponKind==1?1.2f:WeaponKind==2?.35f:.75f,E.Type==CombatSample::EventType::MeleeHit?2:E.Type==CombatSample::EventType::ProjectileHit?(WeaponKind==0?1:WeaponKind==2?2:0):0);
  if(Visible)if(auto* Sound=LoadObject<USoundBase>(nullptr,E.Type==CombatSample::EventType::Shot?TEXT("/Game/VisualProof/Audio/Weapon.Weapon"):TEXT("/Game/VisualProof/Audio/Impact.Impact")))UGameplayStatics::PlaySoundAtLocation(this,Sound,P,.7f);
 }
 RenderBattleEffects(Paused?0:Delta);
 for(auto& Weak:HeavyEffects)if(auto* C=Weak.Get()){C->SetVisibility(Visible&&VisiblePoint(C->GetComponentLocation()));C->SetPaused(Paused);}
}
void ACombinedBattleEffects::ClearHeavyEffects()
{
    for(auto& Weak:HeavyEffects)if(auto* C=Weak.Get()){C->DeactivateImmediate();C->DestroyComponent();}
    HeavyEffects.Empty();
}
void ACombinedBattleEffects::Blast(FVector P,float Strength,int Kind)
{
    if(Kind==0&&HeavyExplosion)
    {
        if(ImpactCaptureTime<0)ImpactCaptureTime=Elapsed;
        HeavyEffects.RemoveAll([](const auto& C){return !C.IsValid()||!C->IsActive();});
        if(HeavyEffects.Num()>=2){if(auto* C=HeavyEffects[0].Get()){C->DeactivateImmediate();C->DestroyComponent();}HeavyEffects.RemoveAt(0);}
        if(auto* C=UNiagaraFunctionLibrary::SpawnSystemAtLocation(this,HeavyExplosion,P,FRotator::ZeroRotator,FVector(.7f*Strength),true,false,ENCPoolMethod::None,true))
        {
            for(const auto& Variable:HeavyExplosion->GetExposedParameters().ReadParameterVariables())
            {
                const FString Name=Variable.GetName().ToString();
                if(Name.EndsWith(TEXT("ResolutionMaxAxis"))) C->SetVariableInt(Variable.GetName(),96);
                if(Name.EndsWith(TEXT("WorldSpaceSize"))) C->SetVariableVec3(Variable.GetName(),FVector(500,500,700));
                if(Name.EndsWith(TEXT("DrawBounds"))) C->SetVariableBool(Variable.GetName(),false);
            }
            C->Activate(true);HeavyEffects.Add(C);UE_LOG(LogCombinedEffects,Display,TEXT("HeavyFluidExplosion active=%d"),HeavyEffects.Num());
        }
    }
    const int Slot=LightCursor++%4;BlastLights[Slot]->SetWorldLocation(P);LightLife[Slot]=(Kind==2?.06f:.22f)*Strength;
    BlastLights[Slot]->SetLightColor(Kind==1?FLinearColor(.03f,.3f,1.f):FLinearColor(1,.28f,.04f));
    for(int I=0;I<(Kind==2?0:Kind==1?5:HeavyExplosion?0:12)&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*FMath::FRandRange(80.f,230.f)*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P+FMath::VRand()*25,V,-I*.013f,.45f+I*.012f,(100.f+I*8)*Strength,Kind==1?3:0});
    }
    for(int I=0;I<(Kind==2?2:Kind==1?4:HeavyExplosion?0:15)&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*90*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P,V,-.08f-I*.012f,1.7f+I*.04f,(120.f+I*7)*Strength,1});
    }
    for(int I=0;I<22&&BattleParticles.Num()<512;++I)
    {
        FVector V=FMath::VRand()*FMath::FRandRange(350.f,850.f)*Strength;V.Z=FMath::Abs(V.Z)+100;
        BattleParticles.Add({P,V,0,.5f+I*.025f,FMath::FRandRange(4.f,13.f),2});
    }
}
void ACombinedBattleEffects::RenderBattleEffects(float Delta)
{
    // Engine fluid templates assume a much lower exposure than our sunlit camera.
    // Adjust only per-instance renderer MIDs; shared engine materials stay intact.
    for(auto& Weak:HeavyEffects)if(auto* C=Weak.Get())
    {
        TArray<UMaterialInterface*> Materials;C->GetUsedMaterials(Materials);
        for(auto* Material:Materials)if(auto* Dynamic=Cast<UMaterialInstanceDynamic>(Material))
        {
            Dynamic->SetScalarParameterValue(TEXT("FireGain"),4096.f);
            Dynamic->SetScalarParameterValue(TEXT("EmissionGain"),4096.f);
            Dynamic->SetScalarParameterValue(TEXT("FireBrightness"),20480.f);
            Dynamic->SetScalarParameterValue(TEXT("DensityGain"),.45f);
        }
    }
    ShotVisuals->ClearInstances();SparkVisuals->ClearInstances();MissileVisuals->ClearInstances();FireVisuals->ClearInstances();EnergyVisuals->ClearInstances();SmokeVisuals->ClearInstances();DebrisVisuals->ClearInstances();
    for(int I=0;I<4;++I){LightLife[I]=FMath::Max(0.f,LightLife[I]-Delta);BlastLights[I]->SetIntensity(VisiblePoint(BlastLights[I]->GetComponentLocation())?LightLife[I]*1500000:0);}
    ExhaustBudget+=Delta;const bool Exhaust=ExhaustBudget>=1.f/30.f;if(Exhaust)ExhaustBudget=0;
    for(const auto& P:Duel.Projectiles)
    {
        if(!P.Active||P.Layer!=ActiveLayer)continue;
        const FVector Position(P.Position.X,P.Position.Y,P.Position.Z),Previous(P.Previous.X,P.Previous.Y,P.Previous.Z);
        if(!VisiblePoint(Position))continue;const FVector Dir=(Position-Previous).GetSafeNormal();
        if(P.Carpet){
            DebrisVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(.42,.28,.28)),true);
            if(Exhaust&&BattleParticles.Num()<512)BattleParticles.Add({Position,-Dir*40,0,.26f,18.f,1});
        }
        else if(P.Missile)
        {
            MissileVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(1)),true);
            for(int I=0;Exhaust&&I<3&&BattleParticles.Num()<512;++I) BattleParticles.Add({Position-Dir*(55+I*25),-Dir*45+FVector(0,0,15),0,.65f,45.f,1});
            if(Exhaust&&BattleParticles.Num()<512) BattleParticles.Add({Position-Dir*65,-Dir*120,0,.10f,60.f,0});
        }
        else if(P.Ballistic){SparkVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(1.25f,.025f,.025f)),true);}
        else
        {
            ShotVisuals->AddInstance(FTransform(Dir.Rotation(),Position,FVector(1.7f,.085f,.085f)),true);
        }
    }
    for(int I=BattleParticles.Num()-1;I>=0;--I)
    {
        auto& P=BattleParticles[I];P.Age+=Delta;
        if(P.Age>=P.Duration){BattleParticles.RemoveAtSwap(I);continue;}if(P.Age<0)continue;
        P.Position+=P.Velocity*Delta;if(!VisiblePoint(P.Position))continue;
        if(P.Kind==2)
        {
            P.Velocity.Z-=980*Delta;
            if(P.Position.Z<12){P.Position.Z=12;P.Velocity.Z=FMath::Abs(P.Velocity.Z)*.35f;P.Velocity.X*=.8f;P.Velocity.Y*=.8f;}
            DebrisVisuals->AddInstance(FTransform(FRotator(P.Age*600,I*37,P.Age*390),P.Position,FVector(P.Size*.004f,P.Size*.015f,P.Size*.0015f)),true);
            SparkVisuals->AddInstance(FTransform(P.Velocity.Rotation(),P.Position,FVector(.08f,.025f,.025f)),true);
        }
        else
        {
            const float Age=P.Age/P.Duration;
            auto* Pool=P.Kind==0?FireVisuals.Get():P.Kind==3?EnergyVisuals.Get():SmokeVisuals.Get();
            const float Size=P.Size*(P.Kind!=1?(.6f+Age*1.1f):(1+Age*2.2f));
            const FQuat Facing=FQuat::FindBetweenNormals(FVector::UpVector,(GetActorLocation()-P.Position).GetSafeNormal());
            int Instance=Pool->AddInstance(FTransform(Facing,P.Position,FVector(Size/100)),true);
            Pool->SetCustomDataValue(Instance,0,Age,true);
        }
    }
}

