#pragma once
#include "StateCodec.h"
#include "PartCatalog.h"
#include <array>
#include <map>
namespace FatigueGame {
// Explicit art profiles, NOT an unverified numeric native-faction mapping.
// 0 preserved original project sample; 1 RimTech; 2 MilAgro; 3 Neuropa.
struct CombotVisuals {
 std::map<uint32_t,std::array<uint8_t,4>> Units;std::map<uint32_t,uint8_t> Cargo;
 std::array<uint8_t,4> For(uint32_t Id)const{auto I=Units.find(Id);return I==Units.end()?std::array<uint8_t,4>{}:I->second;}
 uint8_t Part(uint32_t Id)const{auto I=Cargo.find(Id);return I==Cargo.end()?0:uint8_t(I->second&3);}
 // Stored separately from the source entity link, which refitting can clear.
 static constexpr uint8_t SalvageLook=4, LeftArm=8;
 uint8_t CargoAppearance(uint32_t Id)const{auto I=Cargo.find(Id);return I==Cargo.end()?0:I->second;}
 void RememberSalvage(uint32_t Id,uint8_t Style,bool Left,uint8_t Owner){
  Cargo[Id]=uint8_t(Style|SalvageLook|(Left?LeftArm:0)|(Owner<<4));
 }
 std::map<uint64_t,uint8_t> Blueprints;
 static uint64_t RecipeKey(uint8_t Owner,uint32_t Type,uint8_t Slot){return (uint64_t(Type)<<5)|(uint64_t(Slot)<<3)|Owner;}
 uint8_t Blueprint(uint8_t Owner,uint32_t Type,uint8_t Slot)const{auto I=Blueprints.find(RecipeKey(Owner,Type,Slot));return I==Blueprints.end()?0:I->second;}
 void Learn(uint8_t Owner,uint32_t Type,uint8_t Slot,uint8_t Style){if(Style>0&&Style<=3)Blueprints[RecipeKey(Owner,Type,Slot)]=Style;}
 void WriteBlueprints(StateWriter& W)const{W.Put(Blueprints.size(),4);for(const auto& B:Blueprints){W.Put(B.first,8);W.Put(B.second,1);}}
 bool ReadBlueprints(StateReader& R){const auto N=R.Get(4);if(N>PartCatalog::Count()*3*8)return false;uint64_t Previous=0;for(uint64_t I=0;I<N;++I){const auto Key=R.Get(8);const auto Style=uint8_t(R.Get(1));if(Key<=Previous||Key>>37||!PartCatalog::Valid(uint32_t(Key>>5),uint8_t((Key>>3)&3))||!Style||Style>3)return false;Previous=Key;Blueprints.emplace(Key,Style);}return R.Valid;}
 static const char* Name(uint8_t Style){return Style==1?"RimTech":Style==2?"MilAgro":Style==3?"Neuropa":"Original";}
 void Write(StateWriter& W)const{W.Put(Units.size(),4);for(const auto& U:Units){W.Put(U.first,4);for(auto S:U.second)W.Put(S,1);}W.Put(Cargo.size(),4);for(const auto& C:Cargo){W.Put(C.first,4);W.Put(C.second,1);}}
 bool Read(StateReader& R,bool SalvageAppearance=false){auto N=R.Get(4);if(N>128)return false;uint32_t Previous=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));std::array<uint8_t,4> A{};for(auto& S:A){S=uint8_t(R.Get(1));if(S>3)return false;}if(Id<=Previous)return false;Previous=Id;Units.emplace(Id,A);}N=R.Get(4);if(N>16384)return false;Previous=0;for(uint64_t I=0;I<N;++I){auto Id=uint32_t(R.Get(4));auto S=uint8_t(R.Get(1));if(Id<=Previous||(S>3&&(!SalvageAppearance||(S>>4)>8||!(S&SalvageLook))))return false;Previous=Id;Cargo.emplace(Id,S);}return R.Valid;}
};
}
