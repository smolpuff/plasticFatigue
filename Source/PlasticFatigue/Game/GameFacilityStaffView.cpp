#include "GameMatchView.h"
#include "../MatchSubsystem.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"

namespace
{
struct CrewJoint
{
    const TCHAR* Name;
    int Parent;
    FVector Pivot;
};

// Bind pose in centimetres, matching the individual Blender export origins.
const CrewJoint Joints[] = {
    {TEXT("Pelvis"), -1, {0,0,96}}, {TEXT("Body"), 0, {0,0,115}}, {TEXT("Head"), 1, {0,0,157}},
    {TEXT("UpperArm_L"), 1, {0,-24,143}}, {TEXT("Forearm_L"), 3, {0,-24,116}}, {TEXT("Hand_L"), 4, {1.5,-24,93}},
    {TEXT("UpperArm_R"), 1, {0,24,143}}, {TEXT("Forearm_R"), 6, {0,24,116}}, {TEXT("Hand_R"), 7, {1.5,24,93}},
    {TEXT("Thigh_L"), 0, {0,-11.04,94}}, {TEXT("Shin_L"), 9, {1.5,-11.04,51}}, {TEXT("Foot_L"), 10, {2.5,-11.04,10.5}},
    {TEXT("Thigh_R"), 0, {0,11.04,94}}, {TEXT("Shin_R"), 12, {1.5,11.04,51}}, {TEXT("Foot_R"), 13, {2.5,11.04,10.5}}
};
constexpr int JointCount = UE_ARRAY_COUNT(Joints);
struct CrewPoses
{
    TArray<FTransform> Instances[JointCount];

    void Add(const FVector& Feet, float Yaw, float Phase, float Stride)
    {
        const float Wave = FMath::Sin(Phase);
        FRotator Rot[JointCount]{};
        for (auto& R : Rot) R = FRotator::ZeroRotator;
        Rot[0].Yaw = 4 * Wave * Stride;
        Rot[1] = FRotator(-4*Stride, -8*Wave*Stride, 1.5f*Wave*Stride);
        Rot[2] = FRotator(2*Stride, 4*Wave*Stride, -Rot[1].Roll);
        for (int Side=0; Side<2; ++Side)
        {
            const float Swing = Side ? -Wave : Wave;
            const int Arm = 3 + Side*3, Leg = 9 + Side*3;
            Rot[Arm].Pitch = -26 * Swing * Stride;
            Rot[Arm+1].Pitch = 9 + (16-12*Swing)*Stride;
            Rot[Leg].Pitch = 33 * Swing * Stride;
            const float Knee = (8 + 39*FMath::Max(0.f, -Swing))*Stride;
            Rot[Leg+1].Pitch = -Knee;
            Rot[Leg+2].Pitch = -Rot[Leg].Pitch + Knee + 7*Swing*Stride;
        }
        const FTransform Root(FRotator(0,Yaw,0),Feet + FVector(0,0,(-3 + 2*FMath::Cos(2*Phase))*Stride));
        FTransform World[JointCount];
        for (int I=0; I<JointCount; ++I)
        {
            const int Parent = Joints[I].Parent;
            const FVector Offset = Joints[I].Pivot - (Parent<0 ? FVector::ZeroVector : Joints[Parent].Pivot);
            World[I] = FTransform(Rot[I],Offset) * (Parent<0 ? Root : World[Parent]);
            Instances[I].Add(World[I]);
        }
    }
};
}

void AGameMatchPawn::RenderFacilityStaff()
{
    const auto& State=Match()->GameState();
    const uint64 Now=State.Tick();
    if (StaffTick==Now && StaffLayer==ActiveLayer) return;
    if (Now<StaffTick) StaffViews.Reset();
    StaffTick=Now;
    StaffLayer=ActiveLayer;
    CrewPoses Poses;
    TSet<uint32> Visible;
    for (const auto& Entry : State.Objects())
    {
        const uint32 Id=Entry.first;
        const auto& Building=Entry.second.Native;
        const auto* Pos=State.Positions().Find(Id);
        if (!Pos || int(Pos->Battlefield)!=ActiveLayer || !State.IsBuilding(Id) ||
            State.IsDead(Id) || Building.IsUnderConstruction() ||
            !State.VisibleTo(Match()->LocalPlayer(),Id) || Building.Parameters()->BaseManpower<=0) continue;
        Visible.Add(Id);
        const auto Facility=State.BaseState().Facilities.find(Id);
        const bool Empty=Facility!=State.BaseState().Facilities.end() && Facility->second.Evacuated;
        const int People=FMath::Clamp(FMath::RoundToInt(Building.ManpowerReserved()),0,5);
        auto* Previous=StaffViews.Find(Id);
        if (!Previous)
        {
            StaffViews.Add(Id,FStaffView{Empty,People});
            continue;
        }
        if (Previous->Evacuated!=Empty)
        {
            Previous->Walking=Empty?Previous->People:People;
            Previous->Started=Now;
        }
        Previous->Evacuated=Empty;
        Previous->People=People;
        const uint64 Age=Now-Previous->Started;
        if (Age>=90) Previous->Walking=0;
        for (int I=0;I<Previous->Walking;++I)
        {
            const float Progress=(float(Age)-I*5)/68.f;
            if (Progress<0 || Progress>1) continue;
            const float T=Empty?Progress:1-Progress;
            const float Lane=(I-(Previous->Walking-1)*.5f)*(65+45*T);
            const FVector Feet(Pos->X+State.FootprintForPlacement(Id)+250*T,Pos->Y+Lane,0);
            Poses.Add(Feet, Empty?0.f:180.f, Progress*4*PI, .65f);
        }
    }
    for (auto It=StaffViews.CreateIterator();It;++It)
        if (!Visible.Contains(It.Key())) It.RemoveCurrent();

    WalkingStaffCount = Poses.Instances[0].Num();
    for (const auto& Entry : State.AssemblyState().Crews)
    {
        const auto& Crew=Entry.second;
        const auto* Pos=State.Positions().Find(Crew.Field);
        if (!Pos || Crew.Lost || State.IsDead(Crew.Field) || int(Pos->Battlefield)!=ActiveLayer ||
            !State.VisibleTo(Match()->LocalPlayer(),Crew.Field) || State.TerrainState().InTransit(Crew.Field)) continue;
        const auto* Actor = WorldObjects.Find(Crew.Field);
        const float Heading = Actor && *Actor ? (*Actor)->GetActorRotation().Yaw : 0.f;
        const FRotator Facing(0,Heading,0);
        for (int Person=0; Person<3; ++Person)
        {
            const FVector Offset(Person?-55:0, Person==1?-65:Person==2?65:0, 0);
            const FVector Feet = FVector(Pos->X, Pos->Y, 0) + Facing.RotateVector(Offset);
            Poses.Add(Feet, Heading, (Now%18)*2*PI/18 + Person*1.7f, Pos->Moving?1.f:0.f);
        }
    }

    if (CrewModules.IsEmpty())
    {
        if (Poses.Instances[0].IsEmpty()) return;
        for (const auto& Joint : Joints)
        {
            auto* Mesh = NewObject<UInstancedStaticMeshComponent>(this);
            Mesh->SetMobility(EComponentMobility::Movable);
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetCanEverAffectNavigation(false);
            const FString Path = FString::Printf(TEXT("/Game/Crew/%s.%s"),Joint.Name,Joint.Name);
            Mesh->SetStaticMesh(LoadObject<UStaticMesh>(nullptr,*Path));
            Mesh->RegisterComponent();
            CrewModules.Add(Mesh);
        }
    }
    for (int I=0; I<JointCount; ++I)
    {
        auto* Mesh = CrewModules[I].Get();
        const auto& Instances = Poses.Instances[I];
        if (Mesh->GetInstanceCount()!=Instances.Num())
        {
            Mesh->ClearInstances();
            if (!Instances.IsEmpty()) Mesh->AddInstances(Instances,false,true,false);
        }
        else if (!Instances.IsEmpty()) Mesh->BatchUpdateInstancesTransforms(0,Instances,true,true,true);
    }
}
