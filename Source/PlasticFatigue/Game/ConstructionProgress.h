#pragma once
#include "NativeGameData.h"
#include "PlayerEconomy.h"
#include <cmath>
#include <cstdint>

namespace FatigueGame
{
// Recovered CStructure::BuildStructure scalar payment/progress branch. Builder
// discovery, placement, native coroutine scheduling, networking and callbacks
// are separate work. No arbitrary production durations or balances are used.
struct ConstructionState
{
    float Paid=0,Percentage=0,Health=0,TimeDebt=0;
    float CostPerPercent=0,PercentPerEnergy=0;
};
struct ConstructionStep
{
    float Spent=0;
    bool Progressed=false,InsufficientEnergy=false,Complete=false;
};
class ConstructionProgress
{
public:
    bool Initialize(const UnitDefinition& Definition,float InitialHealth,float ConstructionEnhancer=0)
    {
        const double Duration=BuildDuration(Definition,ConstructionEnhancer);
        if(!(Definition.BaseCost>0)||!std::isfinite(Duration)||Duration<=0||!std::isfinite(InitialHealth))return false;
        Cost=Definition.BaseCost;MaximumHealth=Definition.MaximumHealth;
        Rate=float(100.0/Duration);
        Data={};Data.Health=InitialHealth;
        // Native constants at 0x004D80B8 (float32 .01) and 0x004D2DBC (100).
        Data.CostPerPercent=float(double(Cost)*double(0.01f));
        Data.PercentPerEnergy=float(1.0/double(Data.CostPerPercent));
        Valid=true;return true;
    }
    void SetEnhancer(const UnitDefinition& D,float Bonus){const double Seconds=BuildDuration(D,Bonus);if(Valid&&Seconds>0&&std::isfinite(Seconds))Rate=float(100./Seconds);}
    const ConstructionState& State() const {return Data;}
    bool IsInitialized() const {return Valid;}
    struct Saved {ConstructionState Progress;float Cost=0,MaximumHealth=0,Rate=0;bool Valid=false;};
    Saved Snapshot() const {return {Data,Cost,MaximumHealth,Rate,Valid};}
    bool Restore(const Saved& State,const UnitDefinition& Definition)
    {
        for(float Value:{State.Progress.Paid,State.Progress.Percentage,State.Progress.Health,State.Progress.TimeDebt,State.Progress.CostPerPercent,State.Progress.PercentPerEnergy,State.Cost,State.MaximumHealth,State.Rate})
            if(!std::isfinite(Value)||std::abs(Value)>1.e12f)return false;
        if(State.Valid&&(State.Cost!=Definition.BaseCost||State.MaximumHealth!=Definition.MaximumHealth||State.Cost<=0||State.Rate<=0||State.Progress.TimeDebt<0||State.Progress.PercentPerEnergy<=0))return false;
        Data=State.Progress;Cost=State.Cost;MaximumHealth=State.MaximumHealth;Rate=State.Rate;Valid=State.Valid;return true;
    }
    void ClampAbandonedFloor(){if(Valid&&Data.Percentage<0){Data.Percentage=0;Data.Paid=std::max(0.f,Data.Paid);}} // INFERRED outer lifecycle boundary, not scalar-routine parity.
    void SynchronizeHealth(float Health){if(std::isfinite(Health))Data.Health=Health;}
    ConstructionStep Advance(float FrameSeconds,int Builders,PlayerEconomy& Economy)
    {
        ConstructionStep Result;
        if(!Valid||!std::isfinite(FrameSeconds)||FrameSeconds<0||Builders<0)return Result;
        if(Data.Percentage>=100){Result.Complete=true;return Result;}
        // Native 0x004AB0B0 accumulates CGameTimer::LastFrameTime and waits for
        // at least 1.0 game second before evaluating a payment batch.
        Data.TimeDebt=float(double(Data.TimeDebt)+FrameSeconds);
        if(Data.TimeDebt<1.0f)return Result;
        const float DeltaPercent=float(double(Rate)*Data.TimeDebt);
        const double RawPayment=std::trunc(double(DeltaPercent)*Data.CostPerPercent);
        // Native helper converts to signed 32 bits. Pathological inputs outside
        // that range are unsupported rather than invoking C++ conversion UB.
        if(RawPayment>INT32_MAX||RawPayment<0)return Result;
        float Payment=float(RawPayment);
        const float HealthPerPercent=float(double(MaximumHealth)*double(0.01f));
        if(Builders==0)
        {
            // Native 0x004AB0FA: unattended construction loses one invested MJ,
            // backs progress down and retains .8 seconds of time debt.
            Data.Percentage=float(double(Data.Percentage)-Data.PercentPerEnergy);
            Data.Paid=float(double(Data.Paid)-1.0);
            Data.TimeDebt=0.8f;return Result;
        }
        for(int Builder=0;Builder<Builders;++Builder)
        {
            if(double(Payment)+Data.Paid>Cost)
            {
                Payment=float(double(Cost)-Data.Paid);
                if(Payment<1)
                {
                    // Native 0x004AB187 settles the final fractional remainder
                    // without an additional charge and applies normal progress.
                    Data.Paid=Cost;Data.TimeDebt=0;
                    ApplyProgress(DeltaPercent,HealthPerPercent);Result.Progressed=true;
                }
            }
            if(Payment<1)continue;
            if(Economy.SpendMetajoules(Payment))
            {
                Data.Paid=float(double(Data.Paid)+Payment);Result.Spent+=Payment;
                ApplyProgress(DeltaPercent,HealthPerPercent);RecalculateCostPerPercent();
                Data.TimeDebt=0;Result.Progressed=true;
            }
            else if(Economy.SpendMetajoules(1))
            {
                // Native 0x004AB241 attempts exactly one MJ after a failed batch.
                Data.Paid=float(double(Data.Paid)+1.0);Result.Spent+=1;
                ApplyProgress(Data.PercentPerEnergy,HealthPerPercent);RecalculateCostPerPercent();
                Data.TimeDebt=0;Result.Progressed=true;Result.InsufficientEnergy=true;
            }
            else Result.InsufficientEnergy=true;
        }
        Result.Complete=Data.Percentage>=100.0f;
        return Result;
    }
private:
    ConstructionState Data;
    float Cost=0,MaximumHealth=0,Rate=0;
    bool Valid=false;
    void ApplyProgress(float Percent,float HealthPerPercent)
    {
        Data.Percentage=float(double(Data.Percentage)+Percent);
        Data.Health=std::min(float(double(Data.Health)+double(Percent)*HealthPerPercent),MaximumHealth);
    }
    void RecalculateCostPerPercent()
    {
        const double Remaining=100.0-double(Data.Percentage);
        if(Remaining>0)Data.CostPerPercent=float((double(Cost)-Data.Paid)/Remaining);
        // PercentPerEnergy is deliberately not recomputed: native esp+20 keeps
        // its initial reciprocal even when esp+1C is adjusted at 0x004AB230.
    }
};
}
