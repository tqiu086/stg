// Loads spec/data/*.csv once per game instance; every gameplay system reads numbers from here.
#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/StgCamera.h"
#include "StgSpecSubsystem.generated.h"

class UStgSpecData;
class UStgWorldConfig;

UCLASS()
class STG_API UStgSpecSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static UStgSpecSubsystem* Get(const UObject* WorldContext);

	const UStgSpecData& Spec() const { return *SpecData; }
	const UStgWorldConfig& Config() const;
	float UnitsPerMeter() const;
	const TArray<FString>& GetLoadProblems() const { return Problems; }

	/** Battle camera from world_config.csv; -StgCamProjection=0|1 -StgCamPitch=<deg> -StgCamFov=<deg> override it (comparisons). */
	const FStgCameraRig& CameraRig() const { return Rig; }
	/** Spawn and cull bounds derived from the camera view (section 2). */
	const FStgPlayArea& PlayArea() const { return Area; }
	float SpawnForwardM(float RadiusM) const;

private:
	UPROPERTY()
	TObjectPtr<UStgSpecData> SpecData;

	TArray<FString> Problems;
	FStgCameraRig Rig;
	FStgPlayArea Area;
};
