// Row structs for spec/data/*.csv. Property names match CSV column headers exactly so the
// DataTable importer can map them; the first CSV column is the row name and is not a property.
// Defaults are zero on purpose: every balance number comes from the CSV, never from C++.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "StgDataRows.generated.h"

/** world_config.csv. Row name = Name. Read through UStgWorldConfig, not directly. */
USTRUCT(BlueprintType)
struct STG_API FStgWorldConfigRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Value = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Unit;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Note;
};

/** player_levels.csv. Row name = Level ("1".."15"). */
USTRUCT(BlueprintType)
struct STG_API FStgPlayerLevelRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Form = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 XpToNext = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 MaxHp = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 BulletDamage = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 VerticalLanes = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 SideLanesPerSide = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float SideAngleDeg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserTickDamage = 0.f;   // x2.5 in v0.5 gives halves
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserWidthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 BombDamage = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float BombCooldownS = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ShipScale = 0.f;   // v0.7: hull size (mesh, hull circle, muzzles); the core keeps its size
};

/** enemies.csv. Row name = Type (small, medium, large, giant). */
USTRUCT(BlueprintType)
struct STG_API FStgEnemyRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Size_m = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 HpBase = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 HpPerBossDefeat = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float TurnRate_dps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Score = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 RoundLanes = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float RoundInterval_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float RoundIntervalMin_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 LongLanes = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LongInterval_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LongIntervalMin_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserCharge_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserFire_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserCooldown_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserCooldownMin_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserCooldownReducePerDefeat_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float LaserWidth_m = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 LaserTickDamage = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 LaserTickDamagePerDefeat = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") bool DropsTrophy = false;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Note;
};

/** waves.csv. Row name = Wave ("1".."10"). Values are enemy counts per type. */
USTRUCT(BlueprintType)
struct STG_API FStgWaveRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Small = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Medium = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Large = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Giant = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Boss = 0;
};

/** bosses.csv. Row name = Id (boss_shotgun, boss_machinegun). */
USTRUCT(BlueprintType)
struct STG_API FStgBossRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Size_m = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Hp = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 HpPerBossDefeat = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float TurnRate_dps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 Score = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FName Pattern;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 FanLanes = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float FanAngle_deg = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float FanInterval_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float AimedLongInterval_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 AimedLongCount = 0;        // v0.8: long bullets per aimed shot (middle one at the player)
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float AimedLongSpread_deg = 0.f;  // v0.8: angle between neighbouring aimed bullets
	// v1.2 machine-gun boss: alternates the boss grid (BossGridPhase_s) and the screen grid (ScreenGridPhase_s), no pause.
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float BossGridPhase_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 BossGridMuzzles = 0;        // v1.4: muzzles across the boss, each fires BossGridLines rows
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 BossGridLines = 0;          // v1.3: rows per muzzle, aimed at the player
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float BossGridSpacing_m = 0.f;    // lateral distance between muzzles
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float BossGridAngle_deg = 0.f;    // v1.3: angle between neighbouring rows, centered on the player
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float BossGridInterval_s = 0.f;   // every row fires one long bullet every interval
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ScreenGridPhase_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ScreenGridSpacing_m = 0.f;  // v1.1 side cannons: lateral distance between parallel lines
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ScreenGridAngle_deg = 0.f;  // each line family's angle from straight down
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ScreenGridInterval_s = 0.f; // each cannon fires every interval
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float RandomRoundInterval_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float ReducePerOwnDefeat_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float IntervalMin_s = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Note;
};

/** bullets.csv. Row name = Id (player_bullet, enemy_round, enemy_long). */
USTRUCT(BlueprintType)
struct STG_API FStgBulletRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Speed_mps = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Length_m = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float Width_m = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FName Color;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Note;
};

/**
 * art/export/bg_atlas.csv (generated by tools/build_bg_atlas.py; not balance data). Row name = piece
 * id. Sizes are unrotated meters at 20 m per grid cell; UVs are the piece's rectangle in T_BgAtlas.
 * Mask (platforms): MaskRows strings of MaskCols '0'/'1' joined by '/', top row first.
 */
USTRUCT(BlueprintType)
struct STG_API FStgBgPieceRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Category;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Role;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float WidthM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float HeightM = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float U0 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float V0 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float U1 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") float V1 = 0.f;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 MaskCols = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") int32 MaskRows = 0;
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Stg") FString Mask;
};
