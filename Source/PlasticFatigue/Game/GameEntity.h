#pragma once
#include "NativeGameData.h"
#include "ConstructionProgress.h"

namespace FatigueGame
{
// Runtime game object state initialized from a native class, rather than a demo
// chassis with arbitrary HP/damage. Behaviors/availability are implemented per
// native class later; registry presence alone does not enable a build-menu item.
class GameEntity
{
public:
    // INFERRED development fallback. CRobotCrew is a native registration, but
    // its parameter key 0xc6969165 is unresolved. Never add guessed native data
    // to EntityTypeCatalog. Workforce is reserved by the trained roster only.
    static const UnitDefinition* ResolveParameters(uint32_t Type,uint8_t Slot)
    {
        if(const auto* Native=EntityTypeCatalog::Parameters(Type,Slot))return Native;
        if(Type!=SymbolId("CRobotCrew")||Slot>=3)return nullptr;
        static const UnitDefinition Crew[] = {
            {0,0,"INFERRED_FieldCrew",0,40,40,0,0,0,0,0,0,8},
            {0,1,"INFERRED_FieldCrew",0,40,40,0,0,0,0,0,0,8},
            {0,2,"INFERRED_FieldCrew",0,40,40,0,0,0,0,0,0,8}};
        return &Crew[Slot];
    }
    bool Initialize(uint32_t StableId,uint32_t NativeClassKey,uint8_t Owner,uint8_t FactionSlot)
    {
        const UnitDefinition* Resolved=ResolveParameters(NativeClassKey,FactionSlot);
        if(StableId==0||Owner>=8||!Resolved)return false;
        Id=StableId;TypeKey=NativeClassKey;Player=Owner;Definition=Resolved;
        Vitals=UnitVitals::FromDefinition(*Resolved);Building=false;ResourceState=0;ReservedPeople=0;Construction={};return true;
    }
    bool InitializeConstruction(uint32_t StableId,uint32_t NativeClassKey,uint8_t Owner,uint8_t FactionSlot,float Enhancer=0)
    {
        const UnitDefinition* Resolved=EntityTypeCatalog::Parameters(NativeClassKey,FactionSlot);
        if(!Resolved||!(Resolved->PointerCapabilities&1u))return false;
        ConstructionProgress NewConstruction;
        // Native CStructure constructor VA 0x004AA17E: new construction starts
        // with 0% progress and exactly 1 HP. Preplaced structures use 101%.
        if(!NewConstruction.Initialize(*Resolved,1.0f,Enhancer))return false;
        if(!Initialize(StableId,NativeClassKey,Owner,FactionSlot))return false;
        Construction=NewConstruction;Vitals.Health=1;Building=true;return true;
    }
    uint32_t StableId() const { return Id; }
    uint32_t NativeType() const { return TypeKey; }
    uint8_t Owner() const { return Player; }
    const UnitDefinition* Parameters() const { return Definition; }
    const UnitVitals& HealthState() const { return Vitals; }
    uint8_t FactionSlot() const {return Definition?Definition->FactionSlot:0;}
    struct Saved
    {
        uint32_t Id=0,TypeKey=0,ResourceState=0;
        uint8_t Player=0,Slot=0;
        UnitVitals Vitals;
        ConstructionProgress::Saved Construction;
        bool Building=false;
    };
    Saved Snapshot() const
    {
        auto Progress=Construction.Snapshot();
        if(Progress.Valid)Progress.Progress.Health=Vitals.Health;
        return {Id,TypeKey,ResourceState,Player,FactionSlot(),Vitals,Progress,Building};
    }
    bool Restore(const Saved& State)
    {
        GameEntity Candidate;
        if(!Candidate.Initialize(State.Id,State.TypeKey,State.Player,State.Slot)||State.ResourceState>3)return false;
        if(!std::isfinite(State.Vitals.Health)||std::abs(State.Vitals.Health)>1.e12f||State.Vitals.MaximumHealth!=Candidate.Definition->MaximumHealth)return false;
        if(State.Building&&(!State.Construction.Valid||!(Candidate.Definition->PointerCapabilities&1)))return false;
        if(State.Construction.Valid&&State.Construction.Progress.Health!=State.Vitals.Health)return false;
        if(!Candidate.Construction.Restore(State.Construction,*Candidate.Definition))return false;
        Candidate.Vitals=State.Vitals;Candidate.ResourceState=State.ResourceState;Candidate.ReservedPeople=State.ResourceState?ManpowerRequirement(*Candidate.Definition,0):0;Candidate.Building=State.Building;
        *this=Candidate;return true;
    }
    uint32_t ManpowerState()const{return ResourceState;}
    float ManpowerReserved()const{return ReservedPeople;}
    bool RestoreReservation(float Amount){if(!Definition||!std::isfinite(Amount)||Amount<0||Amount>Definition->BaseManpower||(!ResourceState&&Amount))return false;ReservedPeople=Amount;return true;}
    void ResetManpowerAssignment(){ResourceState=0;ReservedPeople=0;}
    void ChangeOwner(uint8_t Owner){if(Owner<8)Player=Owner;}
    void ReallocateManpower(PlayerEconomy& Economy,float Enhancer){if(!ResourceState||!Definition)return;const float Need=ManpowerRequirement(*Definition,Enhancer);if(Need==ReservedPeople)return;ReleaseManpower(Economy,true);AllocateManpower(Economy,Enhancer);}
    void ReleaseManpower(PlayerEconomy& Economy,bool Returned,float Casualties=-1){if(ResourceState&&Definition){Economy.ReleaseManpower(ResourceState,ReservedPeople,Returned,Casualties);ResourceState=0;ReservedPeople=0;}}
    void ClampAbandonedConstruction(){if(Building)Construction.ClampAbandonedFloor();}
    void CopyShaftState(const GameEntity& From){Vitals=From.Vitals;Construction=From.Construction;Building=From.Building;} // Paired definitions preflight-validated equal cost/duration/vitals.
    void Dismantle(float Amount){Vitals.Health=std::max(0.f,Vitals.Health-std::max(0.f,Amount));}
    bool IsUnderConstruction() const {return Building;}
    float ConstructionPercentage() const {return Construction.IsInitialized()?Construction.State().Percentage:101.0f;}
    PlayerEconomy::Allocation AllocateManpower(PlayerEconomy& Economy,float Enhancer=0)
    {
        if(!Definition||ResourceState!=0)return {};
        const auto Allocation=Economy.AllocateManpower(Definition->PointerCapabilities,ManpowerRequirement(*Definition,Enhancer));
        if(Allocation.Accepted){ResourceState=Allocation.ResourceState;ReservedPeople=ManpowerRequirement(*Definition,Enhancer);}
        return Allocation;
    }
    ConstructionStep AdvanceConstruction(float FrameSeconds,int Builders,PlayerEconomy& Economy,float Enhancer=0)
    {
        if(!Building||Vitals.DeathThresholdReached())return {};
        // HP has one authoritative value even if the building takes damage
        // between construction payments; never restore a stale health copy.
        Construction.SynchronizeHealth(Vitals.Health);Construction.SetEnhancer(*Definition,Enhancer);
        const auto Result=Construction.Advance(FrameSeconds,Builders,Economy);
        Vitals.Health=Construction.State().Health;
        if(Result.Complete)Building=false;
        return Result;
    }
    double ReceiveBasicHit(const UnitDefinition& Weapon,float AttackEnhancer,float DefenseEnhancer,float HitFactor,bool Shielded=true)
    {
        if(!Definition)return 0;
        return Vitals.ApplyDamage({EffectiveOffense(Weapon.MechanicalOffense,AttackEnhancer),EffectiveOffense(Weapon.EnergyOffense,AttackEnhancer)},
                                  Shielded?EffectiveShield(Definition->MechanicalShield,DefenseEnhancer):0,Shielded?EffectiveShield(Definition->EnergyShield,DefenseEnhancer):0,HitFactor);
    }
    void Heal(float Amount){if(Definition)Vitals.Heal(Amount);}
    double ReceiveChannels(DamageChannels Damage,bool Shielded=true,float DefenseEnhancer=0){return Definition?Vitals.ApplyDamage(Damage,Shielded?EffectiveShield(Definition->MechanicalShield,DefenseEnhancer):0,Shielded?EffectiveShield(Definition->EnergyShield,DefenseEnhancer):0,1):0;}
    void Destroy(){Vitals.Health=0;}
private:
    uint32_t Id=0,TypeKey=0;
    uint8_t Player=0;
    const UnitDefinition* Definition=nullptr;
    UnitVitals Vitals;
    ConstructionProgress Construction;
    uint32_t ResourceState=0;float ReservedPeople=0;
    bool Building=false;
};
}
