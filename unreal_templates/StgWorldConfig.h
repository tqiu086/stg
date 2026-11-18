// TEMPLATE: not compiled yet. Copy into Source/<Module>/, replace STG_API with your module's API macro,
// and have Claude Code write the loader that fills these from spec/data/world_config.csv (DataTable).
// Defaults below match world_config.csv. Gameplay code must read values from here, never from literals.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StgWorldConfig.generated.h"

UCLASS(BlueprintType)
class STG_API UStgWorldConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	// Scale. All "M" values are spec-meters; convert with Meters().
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scale") float UnitsPerMeter = 100.f;

	// Window and field (meters). +X (forward) is up the screen, +Y (lateral) is right.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float WindowWidthM = 800.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float WindowHeightM = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float FieldWidthM = 1200.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float FieldHeightM = 900.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraFollowRatio = 0.357143f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraMaxLateralOffsetM = 200.f;

	// Player
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveLimitLateralM = 560.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveLimitForwardM = 410.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveSpeedMps = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerBulletSpeedMps = 1500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerFireRateHz = 5.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerCoreRadiusM = 5.f;   // only the core takes damage
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerHullRadiusM = 18.f;  // blocks, no damage
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerPickupRadiusM = 20.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerInvulnSeconds = 1.f;

	// Enemy seating
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatLateralHalfM = 400.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatForwardMinM = 100.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatForwardMaxM = 380.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySpawnForwardM = 500.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatMinGapM = 20.f;

	// Cull box for bullets and pickups
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cull") float CullLateralM = 700.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cull") float CullForwardM = 550.f;

	// Rules
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") float TrophyDropChance = 0.2f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") bool bTrophyDropOnHit = false;  // spec literal = true; default rolls on kill
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 TrophyLevelMax = 6;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 BossTrophyDrops = 6;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") float WaveClearDelaySeconds = 2.f;

	UFUNCTION(BlueprintPure, Category = "Scale")
	float Meters(float M) const { return M * UnitsPerMeter; }
};
