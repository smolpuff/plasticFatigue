#pragma once
#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "NativeGameData.h"
#include "GameDataSubsystem.generated.h"

UCLASS()
class UGameDataSubsystem : public UGameInstanceSubsystem
{
    GENERATED_BODY()
public:
    virtual void Initialize(FSubsystemCollectionBase& Collection) override;
    bool IsCatalogValid() const { return bCatalogValid; }
    const FatigueGame::UnitDefinition* Find(uint32 Key,uint8 Slot) const
    {return bCatalogValid?FatigueGame::UnitCatalog::Find(Key,Slot):nullptr;}
private:
    bool bCatalogValid=false;
};
