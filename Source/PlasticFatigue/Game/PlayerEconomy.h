#pragma once
#include <algorithm>
#include <cstdint>
#include <array>
#include <cmath>

namespace FatigueGame
{
// Recovered scalar subset of CPlayerManager, not generic RTS economy guesses.
// Allocation/production/collector/scoreboard side effects remain separate work.
class PlayerEconomy
{
public:
    struct Allocation {bool Accepted=false;uint32_t ResourceState=0;bool RedistributionRequired=false;};
    void Initialize(float TotalManpower,float InitialMetajoules,float MaximumManpower,float MaximumMetajoules)
    {
        // Native InitialResource VA 0x0047A0A0; no invented clamping on load.
        TotalWorkers=TotalManpower;Energy=InitialMetajoules;
        WorkerCapacity=MaximumManpower;EnergyCapacity=MaximumMetajoules;
        CounterC8=CounterCC=CounterD0=0;
    }
    float Metajoules() const {return Energy;} // GetMetaJoules 0x0042E820
    float MaximumMetajoules() const {return EnergyCapacity;} // 0x0042E810
    float TotalManpower() const {return TotalWorkers;} // 0x0042E840
    float MaximumManpower() const {return WorkerCapacity;} // 0x0042E830
    double AvailableManpower() const
    {return std::max(0.0,double(TotalWorkers)-(double(CounterCC)+CounterC8));} // 0x0047B0A0
    double BeingUsedManpower() const {return double(CounterD0)+CounterC8;} // 0x0042E850
    bool CanAfford(float Manpower,float Cost) const
    {return AvailableManpower()>=Manpower&&Energy>=Cost;} // NeedResource 0x0047A050 is a query, not a deduction.
    Allocation AllocateManpower(uint32_t PointerCaps,float Requirement)
    {
        // NeedManPower VA 0x0047A270. This routine assigns, rather than checking
        // affordability: building deficits request the original redistribution
        // path, which remains separate and is not fabricated here.
        if(PointerCaps&0x200eu)
        {
            CounterC8=float(double(CounterC8)+Requirement);
            return {true,1,false};
        }
        if(PointerCaps&1u)
        {
            CounterCC=float(double(CounterCC)+Requirement);
            CounterD0=float(double(CounterD0)+Requirement);
            return {true,3,double(TotalWorkers)-(double(CounterC8)+CounterD0)<0};
        }
        return {};
    }
    bool SpendMetajoules(float Cost)
    {
        // NeedMetaJoules 0x0047A350. Preserve equality and native scalar behavior;
        // a production command must obtain its cost from validated game data.
        if(!(Energy>=Cost))return false;
        Energy=float(double(Energy)-Cost);return true;
    }
    void IncreaseMetajoules(float Amount,bool BypassCapacity=false)
    {
        // IncreaseMetaJoules 0x0047A610 scalar balance path. Player statistics
        // updates in the original routine are not implemented by this class.
        if(!(Amount>0))return;
        if(BypassCapacity)Energy=float(double(Energy)+Amount);
        else if(Energy<EnergyCapacity)Energy=float(std::min(double(Energy)+Amount,double(EnergyCapacity)));
    }
    void IncreaseMaximumMetajoules(float Amount)
    {if(Amount>0)EnergyCapacity=float(double(EnergyCapacity)+Amount);} // 0x0047A6D0
    void CheckMaximumMetajoules(bool SuppressClamp=false,bool GlobalOverride=false)
    {if(!SuppressClamp&&!GlobalOverride&&Energy>EnergyCapacity)Energy=EnergyCapacity;} // 0x0047A700
    // Lifecycle integration is provisional until native release/redistribution paths are recovered.
    void ReleaseManpower(uint32_t State,float Requirement,bool Returned=true,float Casualties=-1){if(State==1)CounterC8=std::max(0.f,CounterC8-Requirement);else if(State==3){CounterCC=std::max(0.f,CounterCC-Requirement);CounterD0=std::max(0.f,CounterD0-Requirement);}if(!Returned)TotalWorkers=std::max(0.f,TotalWorkers-(Casualties>=0?Casualties:Requirement));}
    void ChangeCapacity(float Workers,float Storage){WorkerCapacity=std::max(0.f,WorkerCapacity+Workers);EnergyCapacity=std::max(0.f,EnergyCapacity+Storage);TotalWorkers=std::min(TotalWorkers,WorkerCapacity);CheckMaximumMetajoules();}
    float Thaw(float Amount){const float Added=std::max(0.f,std::min(Amount,WorkerCapacity-TotalWorkers));TotalWorkers+=Added;return Added;}
    std::array<float,7> Snapshot() const {return {TotalWorkers,WorkerCapacity,Energy,EnergyCapacity,CounterC8,CounterCC,CounterD0};}
    bool Restore(const std::array<float,7>& Values)
    {
        for(float Value:Values)if(!std::isfinite(Value)||std::abs(Value)>1.e12f)return false;
        TotalWorkers=Values[0];WorkerCapacity=Values[1];Energy=Values[2];EnergyCapacity=Values[3];
        CounterC8=Values[4];CounterCC=Values[5];CounterD0=Values[6];return true;
    }
private:
    float TotalWorkers=0,WorkerCapacity=0,Energy=0,EnergyCapacity=0;
    // Native counters retained by offset until their complete lifecycles are
    // decoded; do not invent allocation/queue semantics from these getters.
    float CounterC8=0,CounterCC=0,CounterD0=0;
};
}
