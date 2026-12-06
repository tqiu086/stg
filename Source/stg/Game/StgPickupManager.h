// Orbs and trophies: plain structs drawn with instanced meshes. They fall straight down
// (OrbFallSpeed / TrophyFallSpeed) and are collected within PlayerPickupRadius of the hull center.
// A trophy that leaves the bottom of the window costs one trophy level; missed orbs vanish (A7).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/StgTypes.h"
#include "StgPickupManager.generated.h"

class UInstancedStaticMeshComponent;
class AStgGameMode;

struct FStgPickup
{
	FVector2D Pos = FVector2D::ZeroVector;
	EStgPickupKind Kind = EStgPickupKind::BlueOrb;
	int32 TrophyForm = 1;
};

UCLASS()
class STG_API AStgPickupManager : public AActor
{
	GENERATED_BODY()

public:
	AStgPickupManager();

	void Spawn(EStgPickupKind Kind, const FVector2D& PosM, int32 TrophyForm = 1);
	int32 Num() const { return Pickups.Num(); }
	void ClearAll() { Pickups.Reset(); }
	int32 NumOfKind(EStgPickupKind Kind) const;

	void Step(float DeltaSeconds, AStgGameMode& Game);
	void SyncRender();

protected:
	virtual void BeginPlay() override;

private:
	/** Render slot: 0 blue orb, 1 yellow orb, 2.. trophy forms. */
	int32 SlotOf(const FStgPickup& P) const;

	TArray<FStgPickup> Pickups;

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	TArray<TArray<FTransform>> ScratchTransforms;
	TArray<bool> SlotIsArt;   // trophy slots that use an art mesh (unit scale, no diamond rotation)
	float UnitsPerMeter = 0.f;
};
