// Global tuning values, filled from spec/data/world_config.csv by ApplyTable().
// All fields start at zero: if a value reaches gameplay it came from the CSV.
// Gameplay code reads values from here, never from literals.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StgWorldConfig.generated.h"

class UDataTable;

UCLASS(BlueprintType)
class STG_API UStgWorldConfig : public UDataAsset
{
	GENERATED_BODY()

public:
	/**
	 * Fill every field from a DataTable of FStgWorldConfigRow. Appends a problem for each CSV row
	 * with no field, each field with no CSV row, and each non-integer value bound to an int/bool.
	 * @return true if there were no problems.
	 */
	bool ApplyTable(const UDataTable& Table, TArray<FString>& OutProblems);

	/** Number of CSV keys this class binds (used by tests to prove full coverage). */
	static int32 NumBindings();

	// Scale. All "M" values are spec-meters; convert with Meters().
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scale") float UnitsPerMeter = 0.f;

	// Window and field (meters). +X (forward) is up the screen, +Y (lateral) is right.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float WindowWidthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float WindowHeightM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float WindowAspect = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float FieldWidthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Field") float FieldHeightM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraFollowRatio = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraMaxLateralOffsetM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") int32 CameraProjection = 0;   // 1 perspective, 0 orthographic
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraPitchDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float CameraFovDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Camera") float ViewEdgeMarginM = 0.f;

	// Player
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveLimitLateralM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveLimitForwardM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerMoveSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerBulletSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerFireRateHz = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerLaneSpacingM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerCoreRadiusM = 0.f;   // only the core takes damage
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerHullRadiusM = 0.f;   // blocks, no damage
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerPickupRadiusM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PickupMagnetRadiusM = 0.f;   // A25
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PickupMagnetSpeedMps = 0.f;  // A25
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerInvulnSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerKnockbackSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerKnockbackSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Player") float PlayerStartForwardM = 0.f;

	// Laser and bomb
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser") float LaserChargeMaxSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser") float LaserExtendSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Laser") float LaserTickSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb") float BombRadiusM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Bomb") bool bBombStartsReady = false;

	// Enemy seating
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatLateralHalfM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatForwardMinM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatForwardMaxM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySpawnForwardM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemySeatMinGapM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemyEntrySpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemies") float EnemyLaneSpacingM = 0.f;

	// Cull box for bullets and pickups
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cull") float CullLateralM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Cull") float CullForwardM = 0.f;

	// Pickups
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") float OrbDiameterM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") float TrophyDiameterM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") float OrbFallSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") float TrophyFallSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") int32 BlueOrbXp = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") int32 YellowOrbXp = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Pickups") int32 YellowOrbHp = 0;

	// Rules
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") float TrophyDropChance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") bool bTrophyDropOnHit = false;  // A6: CSV 0 = roll on kill
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 TrophyLevelMax = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 TrophyFormMax = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 BossTrophyDrops = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") float WaveClearDelaySeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rules") int32 WavesPerLoop = 0;

	// Normal-enemy scaling per boss defeat
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scaling") float IntervalReducePerBossDefeatSeconds = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scaling") int32 BulletDamageBase = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scaling") int32 BulletDamagePerBossDefeat = 0;

	// Background (visual only, section 7)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") int32 BgSeed = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgChunkLengthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgChunkWidthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStarSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStationSpeedMps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStarDepthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgConnectorDepthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgPlatformDepthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgDecorDepthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStarTileSizeM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgLaneLateral1M = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgLaneLateral2M = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgLaneLateral3M = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgLaneGapMinM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgLaneGapMaxM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgConnectorTuckMinM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgConnectorTuckMaxM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") int32 BgBridgesPerLanePair = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgJunctionChance = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") int32 BgDecorMin = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") int32 BgDecorMax = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgDecorScale = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgDecorMarginM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgMaskCellM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgDeckRimM = 0.f;   // baked into the masks by tools/build_bg_atlas.py
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgBrightness = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgSaturation = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStarBrightness = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Background") float BgStarSaturation = 0.f;

	UFUNCTION(BlueprintPure, Category = "Scale")
	float Meters(float M) const { return M * UnitsPerMeter; }
};
