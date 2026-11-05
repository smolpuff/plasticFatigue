#pragma once
#include <cstddef>
#include <cstdint>
#include <string_view>

namespace FatigueGame
{
// Slot order is recovered; the native CORPORATION names for each slot are not
// yet proven. Do not assign faction identities or legal availability by guess.
struct UnitDefinition
{
    uint32_t ParameterKey;
    uint8_t FactionSlot;
    const char* ParameterSymbol;
    float BaseCost;
    float InitialHealth;
    float MaximumHealth;
    float MechanicalShield;
    float EnergyShield;
    float MechanicalOffense;
    float EnergyOffense;
    float BaseManpower;
    float BaseBuildTime;
    uint32_t PointerCapabilities;
};
constexpr std::string_view OriginalBuildSha256="26d428f1ee8da3c2c499d85f2c3f002fa19e4cd63f4ae9cdc82c08d9b8547cde";
// Native VA 0x004345A0: reflected CRC32, initial FFFFFFFF, no final xor.
uint32_t SymbolId(std::string_view Symbol);
class UnitCatalog
{
public:
    static const UnitDefinition* Find(uint32_t ParameterKey,uint8_t FactionSlot);
    static const UnitDefinition* Find(std::string_view Symbol,uint8_t FactionSlot);
    static const UnitDefinition* Begin();
    static const UnitDefinition* End();
    static size_t Count();
    static bool Validate();
};
struct EntityTypeDefinition
{
    uint32_t TypeKey;
    const char* NativeClass;
    uint32_t ParameterKey; // Zero for native registrations without such a binding.
};
class EntityTypeCatalog
{
public:
    static const EntityTypeDefinition* Begin();
    static const EntityTypeDefinition* End();
    static size_t Count();
    static const EntityTypeDefinition* Find(uint32_t TypeKey);
    static const UnitDefinition* Parameters(uint32_t TypeKey,uint8_t FactionSlot);
    static bool Validate();
};
// These are the recovered scalar subroutines, not the complete combat system.
// Enhancers/difficulty are explicit inputs until their acquisition is recovered.
// MSVC double intermediates are not a claim of bit-exact x87 edge-case parity.
double EffectiveOffense(float Base,float Enhancer);
double EffectiveShield(float Base,float Enhancer);
float PurchaseCost(const UnitDefinition& Definition,float DifficultyCostFactor);
float ManpowerRequirement(const UnitDefinition& Definition,float Enhancer,float Requested=-1.0f);
double BuildDuration(const UnitDefinition& Definition,float ConstructionEnhancer);
struct DamageChannels { double Mechanical,Energy; };
struct UnitVitals
{
    float Health=0,MaximumHealth=0;
    static UnitVitals FromDefinition(const UnitDefinition& Definition);
    double ApplyDamage(DamageChannels Attack,double MechanicalDefense,double EnergyDefense,float HitFactor);
    void Heal(float Amount);
    // Native CBasicUnit::HitMe compares remaining HP against 1.0, not zero.
    bool DeathThresholdReached() const { return Health<1.0f; }
};
}
