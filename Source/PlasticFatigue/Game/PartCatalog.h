#pragma once
#include "NativeGameData.h"
#include <string_view>
namespace FatigueGame {
// Native class/parameter bindings recovered in guest. Suffix-based slot roles
// and development unlocks are INFERRED; this is not a native tech tree.
struct PartDefinition {uint32_t Type;const char* Name;uint8_t Kind;}; // arm, legs, torso
class PartCatalog {public:
 static const PartDefinition* Begin(){static const PartDefinition Items[]={
{70345383u,"Power Pulse Legs",1},
{616167168u,"Armor Torso",2},
{635316365u,"Tracer Fire Torso",2},
{681260839u,"Alien Generic Arm",0},
{746207239u,"Flak Torso",2},
{777151805u,"Jump Jet Legs",1},
{937078596u,"Laser Legs",1},
{943406337u,"Drunk Missile Legs",1},
{1033417294u,"GRPCammo Torso",2},
{1035701127u,"Homing Missiles Arm",0},
{1092563585u,"Recon Torso",2},
{1111840787u,"HTHupgrade Legs",1},
{1232919541u,"Axe Arm",0},
{1261177078u,"Carpet Bomb Arm",0},
{1302429093u,"Long Missile Arm",0},
{1405631137u,"Self Repair Torso",2},
{1564625048u,"Power Shield Legs",1},
{1652238399u,"Jet Pack Torso",2},
{1671470348u,"Power Gun Legs",1},
{1791482146u,"Laser Sword Arm",0},
{1980331543u,"Energy Blaster Arm",0},
{2001478988u,"Basic Hand Arm",0},
{2036703157u,"Hammer Hand Arm",0},
{2057506770u,"Gattling Gun Arm",0},
{2067282418u,"Howitzer Torso",2},
{2109901688u,"Alien Generic Legs",1},
{2138588795u,"Multi Claw Arm",0},
{2142168350u,"Katana Sword Arm",0},
{2264780345u,"Force Field Torso",2},
{2327677883u,"Steady Legs",1},
{2353530413u,"Proto Blast Arm",0},
{2362602719u,"High Speed Legs",1},
{2415012574u,"Drunk Missile Torso",2},
{2483762009u,"Electro Grip Arm",0},
{2490871685u,"Plasma Cannon Arm",0},
{2522857595u,"Blast Pulse Legs",1},
{2524602568u,"EMPTorso",2},
{2561209770u,"Basic Torso",2},
{2732309038u,"Armor Legs",1},
{2792233712u,"Alien Generic Torso",2},
{3033005430u,"Recon Legs",1},
{3115274638u,"Armor Fist Arm",0},
{3150247982u,"Energy Shield Arm",0},
{3283394307u,"High Strength Legs",1},
{3434188750u,"Sonar Legs",1},
{3505021238u,"Shield Arm",0},
{3579447967u,"Basic Legs",1},
{3701877458u,"Blade Fist Arm",0},
{3757585979u,"Rotary Blade Arm",0},
{4006797934u,"Power Fist Arm",0},
{4016335721u,"Sniper Laser Arm",0},
};return Items;}
 static constexpr size_t Count(){return 51;}
 static const PartDefinition* Find(uint32_t Type){for(size_t I=0;I<Count();++I)if(Begin()[I].Type==Type)return Begin()+I;return nullptr;}
 static bool Basic(uint32_t Type){return Type==SymbolId("CBasicHandArm")||Type==SymbolId("CBasicLegs")||Type==SymbolId("CBasicTorso");}
 static bool Starter(uint32_t Type){return Basic(Type)||Type==SymbolId("CReconTorso")||Type==SymbolId("CReconLegs")||Type==SymbolId("CEnergyBlasterArm")||Type==SymbolId("CHomingMissilesArm")||Type==SymbolId("CGattlingGunArm");} // INFERRED development unlocks, not original tech tree
 static bool Valid(uint32_t Type,uint8_t Slot){const auto* P=EntityTypeCatalog::Parameters(Type,Slot);return Find(Type)&&P&&P->MaximumHealth>0&&P->BaseCost>=0&&P->BaseBuildTime>0;}
};
}
