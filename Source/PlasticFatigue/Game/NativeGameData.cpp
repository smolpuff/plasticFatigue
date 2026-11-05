#include "NativeGameData.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iterator>

namespace FatigueGame
{
#include "Generated/NativeUnits.inl"
#include "Generated/NativeTypes.inl"
uint32_t SymbolId(std::string_view Symbol)
{
    uint32_t Value=0xffffffffu;
    for(unsigned char Byte:Symbol)
    {
        if(Byte==0)break;
        Value^=Byte;
        for(int Bit=0;Bit<8;++Bit)Value=(Value>>1)^((Value&1)?0xedb88320u:0);
    }
    return Value;
}
const UnitDefinition* UnitCatalog::Begin(){return std::begin(Definitions);}
const UnitDefinition* UnitCatalog::End(){return std::end(Definitions);}
size_t UnitCatalog::Count(){return std::size(Definitions);}
const UnitDefinition* UnitCatalog::Find(uint32_t Key,uint8_t Slot)
{
    if(Slot>=3)return nullptr;
    const UnitDefinition* It=std::lower_bound(Begin(),End(),Key,[](const UnitDefinition& Def,uint32_t Id){return Def.ParameterKey<Id;});
    if(It==End()||It->ParameterKey!=Key)return nullptr;
    It+=Slot;
    return It<End()&&It->ParameterKey==Key&&It->FactionSlot==Slot?It:nullptr;
}
const UnitDefinition* UnitCatalog::Find(std::string_view Symbol,uint8_t Slot)
{
    const UnitDefinition* Value=Find(SymbolId(Symbol),Slot);
    return Value&&Symbol==Value->ParameterSymbol?Value:nullptr;
}
bool UnitCatalog::Validate()
{
    if(Count()==0||Count()%3!=0)return false;
    for(const UnitDefinition* Def=Begin();Def!=End();++Def)
    {
        const auto Index=Def-Begin();
        if(Def->FactionSlot!=Index%3||SymbolId(Def->ParameterSymbol)!=Def->ParameterKey)return false;
        if(Index%3==0&&Index>0&&(Def-1)->ParameterKey>=Def->ParameterKey)return false;
        if(Index%3!=0&&((Def-1)->ParameterKey!=Def->ParameterKey||std::strcmp((Def-1)->ParameterSymbol,Def->ParameterSymbol)!=0))return false;
        for(float Field:{Def->BaseCost,Def->InitialHealth,Def->MaximumHealth,Def->MechanicalShield,Def->EnergyShield,Def->MechanicalOffense,Def->EnergyOffense,Def->BaseManpower,Def->BaseBuildTime})
            if(!std::isfinite(Field))return false;
    }
    return true;
}
const EntityTypeDefinition* EntityTypeCatalog::Begin(){return std::begin(EntityTypes);}
const EntityTypeDefinition* EntityTypeCatalog::End(){return std::end(EntityTypes);}
size_t EntityTypeCatalog::Count(){return std::size(EntityTypes);}
const EntityTypeDefinition* EntityTypeCatalog::Find(uint32_t Key)
{
    const auto* It=std::lower_bound(Begin(),End(),Key,[](const EntityTypeDefinition& Def,uint32_t Id){return Def.TypeKey<Id;});
    return It!=End()&&It->TypeKey==Key?It:nullptr;
}
const UnitDefinition* EntityTypeCatalog::Parameters(uint32_t Key,uint8_t Slot)
{
    const auto* Type=Find(Key);
    return Type&&Type->ParameterKey?UnitCatalog::Find(Type->ParameterKey,Slot):nullptr;
}
bool EntityTypeCatalog::Validate()
{
    if(Count()==0)return false;
    for(const auto* It=Begin();It!=End();++It)
    {
        if(SymbolId(It->NativeClass)!=It->TypeKey)return false;
        if(It!=Begin()&&(It-1)->TypeKey>=It->TypeKey)return false;
    }
    return true;
}
double EffectiveOffense(float Base,float Enhancer)
{return double(Base)*Enhancer+Base;}
double EffectiveShield(float Base,float Enhancer)
{
    // VA 0x004A71C0/0x004A71F0 clamp only the upper side at float32 0.9.
    return std::min(double(Base)*Enhancer+Base,double(0.9f));
}
float PurchaseCost(const UnitDefinition& Definition,float DifficultyCostFactor)
{return float(double(Definition.BaseCost)*DifficultyCostFactor);}
float ManpowerRequirement(const UnitDefinition& Definition,float Enhancer,float Requested)
{
    // VA 0x004A7240; helper 0x004C5230 sets x87 rounding to truncate.
    const float Base=Requested==-1.0f?Definition.BaseManpower:Requested;
    return float(double(Base)-std::trunc(double(Base)*Enhancer));
}
double BuildDuration(const UnitDefinition& Definition,float ConstructionEnhancer)
{return double(Definition.BaseBuildTime)-double(Definition.BaseBuildTime)*ConstructionEnhancer;} // VA 0x004A7220
UnitVitals UnitVitals::FromDefinition(const UnitDefinition& Definition)
{return {Definition.InitialHealth,Definition.MaximumHealth};}
double UnitVitals::ApplyDamage(DamageChannels Attack,double MechanicalDefense,double EnergyDefense,float HitFactor)
{
    // CBasicUnit::HitMe VA 0x004A97FD..0x004A9832; separate energy and
    // mechanical defenses, add channels, multiply hit factor, subtract HP.
    // Crew/enhancer lookup, difficulty, special attacks and events are callers'
    // responsibilities; those full paths have not yet been reconstructed.
    const double Damage=((1.0-MechanicalDefense)*Attack.Mechanical+(1.0-EnergyDefense)*Attack.Energy)*HitFactor;
    Health=float(double(Health)-Damage);
    return Damage;
}
void UnitVitals::Heal(float Amount)
{
    // CBasicUnit::HealMe VA 0x004A9890: update HP, then cap to maximum.
    Health=std::min(float(double(Health)+Amount),MaximumHealth);
}
}
