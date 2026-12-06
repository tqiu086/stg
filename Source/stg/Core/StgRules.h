// Pure rule functions. Every number comes from the spec tables passed in; these functions only
// combine them. Covered by automation tests (Tests/StgRulesTests.cpp).
#pragma once

#include "CoreMinimal.h"
#include "Core/StgTypes.h"

class UStgSpecData;
class UStgWorldConfig;
struct FStgEnemyRow;
struct FStgBossRow;
struct FStgPlayerLevelRow;
struct FRandomStream;

struct FStgXpResult
{
	int32 Level = 1;
	int32 Xp = 0;
	int32 LevelsGained = 0;
	int32 MaxHpGain = 0;   // A5: level-up raises max HP and heals the same amount
};

/** Which long-bullet pattern the machine-gun boss fires (v1.2). */
enum class EStgGridPhase : uint8 { None, Boss, Screen };

/** One cannon of the machine-gun boss screen grid (see StgRules::ScreenGridCannons). */
struct FStgGridCannon
{
	FVector2D PosM = FVector2D::ZeroVector;
	float AngleDeg = 0.f;
	float PhaseS = 0.f;
	int32 Family = 0;      // 0: lines moving toward -Y (screen left), 1: toward +Y
	int32 LineIndex = 0;   // lattice index of the line (lateral k x spacing, + half for family 0)
};

/** Rate-limit and chain state of one sound effect (see StgRules::SfxGateStep). */
struct FStgSfxGate
{
	double LastPlay = -1.0e9;
	double LastRequest = -1.0e9;
	int32 Chain = 0;
};

namespace StgRules
{
	// ---- Audio
	/**
	 * A sound effect is requested at time Now. Returns false (drop it) if the last play was less than
	 * MinGapS ago. A request within ChainResetS of the previous request continues the chain: each play
	 * then sounds one semitone higher (OutSemitones), up to MaxSemitones; a longer pause restarts at 0.
	 * ChainResetS <= 0 turns the chain off.
	 */
	STG_API bool SfxGateStep(FStgSfxGate& Gate, double Now, float MinGapS, float ChainResetS, int32 MaxSemitones, int32& OutSemitones);
	/** Pitch multiplier for a number of semitones (12 = one octave = x2). */
	STG_API float SemitonesToPitch(float Semitones);

	// ---- Pickups
	/**
	 * One step of an orb or trophy (A7, A25): it falls at FallSpeedMps, but within MagnetRadiusM of
	 * the ship (bHasShip) it flies straight to ShipM at MagnetSpeedMps instead, never past it.
	 */
	STG_API FVector2D StepPickup(const FVector2D& PosM, bool bHasShip, const FVector2D& ShipM, float FallSpeedMps,
		float MagnetRadiusM, float MagnetSpeedMps, float Dt);

	// ---- Player movement
	/**
	 * Mouse steering: the move input (length <= 1, scaled by the move speed like the keys) that takes
	 * Pos toward Target by at most MaxStepM this frame and lands on Target exactly when it is closer.
	 */
	STG_API FVector2D MoveTowardInput(const FVector2D& Pos, const FVector2D& Target, float MaxStepM);

	// ---- Player progression
	/** Add XP, applying as many level-ups as it pays for. XP stops counting toward levels at the max level. */
	STG_API FStgXpResult AddXp(const UStgSpecData& Spec, int32 Level, int32 Xp, int32 Gain);

	/** Orb XP/HP multiplier = trophy level (spec section 4). */
	STG_API int32 TrophyMultiplier(int32 TrophyLevel);

	/** Clamp a trophy level to 1..TrophyLevelMax. */
	STG_API int32 ClampTrophyLevel(const UStgWorldConfig& C, int32 TrophyLevel);

	/** Trophy art form for a trophy level (level 6 uses form 5). */
	STG_API int32 TrophyFormForLevel(const UStgWorldConfig& C, int32 TrophyLevel);

	/** Bomb cooldown in seconds at a player level. */
	STG_API float BombCooldown(const UStgSpecData& Spec, int32 Level);

	/** Player hull circle radius (blocks enemy hulls, no damage) at a level: PlayerHullRadius x ShipScale. The core radius does not scale. */
	STG_API float PlayerHullRadius(const FStgPlayerLevelRow& Row, const UStgWorldConfig& C);

	/** Machine-gun lanes for a level row: vertical lanes then side lanes, parallel lanes LaneSpacing apart. */
	STG_API TArray<FStgLane> PlayerLanes(const FStgPlayerLevelRow& Row, float LaneSpacingM);

	// ---- Boss-defeat scaling (pure functions of the defeat counters)
	STG_API int32 EnemyHp(const FStgEnemyRow& Row, int32 Defeats);
	STG_API float EnemyRoundInterval(const FStgEnemyRow& Row, const UStgWorldConfig& C, int32 Defeats);
	STG_API float EnemyLongInterval(const FStgEnemyRow& Row, const UStgWorldConfig& C, int32 Defeats);
	STG_API int32 EnemyBulletDamage(const UStgWorldConfig& C, int32 Defeats);
	STG_API int32 EnemyLaserTickDamage(const FStgEnemyRow& Row, int32 Defeats);
	STG_API float EnemyLaserCooldown(const FStgEnemyRow& Row, int32 Defeats);
	STG_API int32 BossHp(const FStgBossRow& Row, int32 Defeats);
	/** Shotgun boss: aimed long-bullet interval; scales with THIS boss's own defeat count (A15). */
	STG_API float BossAimedInterval(const FStgBossRow& Row, int32 OwnDefeats);
	/** Machine-gun boss: random round-bullet interval; scales with THIS boss's own defeat count (A15). */
	STG_API float BossRandomRoundInterval(const FStgBossRow& Row, int32 OwnDefeats);
	/** Shotgun boss: angle offsets (deg) of one aimed shot, AimedLongCount bullets AimedLongSpread apart, centered on 0 (the player). */
	STG_API TArray<float> BossAimedSpreadDeg(const FStgBossRow& Row);
	/**
	 * Machine-gun boss screen grid (v1.1, A24): side cannons. Two families of parallel lines, GridAngle either side
	 * of straight down, GridSpacing apart laterally; the second family is shifted half a spacing. Every
	 * line is fixed to the field: it starts at forward TopM on a lattice through lateral 0, and a
	 * cannon there would fire every GridInterval. Only lines that cross the box TopM..BottomM x
	 * LeftM..RightM get a cannon, placed where the line enters the box (top or side edge), with
	 * PhaseS = the travel time from the virtual cannon at TopM, so all cannons stay in step and the
	 * lines cross on a regular grid. AngleDeg is the travel direction (0 = +X, 90 = +Y).
	 */
	/**
	 * Machine-gun boss phase at T seconds after it settled (v1.2): BossGridPhase_s of the boss grid,
	 * then ScreenGridPhase_s of the screen grid, repeating with no pause. A pattern with a zero phase
	 * length (or no lines) is skipped; None if neither is set up.
	 */
	STG_API EStgGridPhase BossGridPhaseAt(const FStgBossRow& Row, double T);
	/** Boss grid muzzles: BossGridMuzzles lateral offsets (m) from the boss center, BossGridSpacing apart, centered. */
	STG_API TArray<float> BossGridOffsetsM(const FStgBossRow& Row);
	/** Boss grid rows (v1.3): angle offsets (deg) from the aim at the player, BossGridAngle apart, centered on 0. */
	STG_API TArray<float> BossGridRowAnglesDeg(const FStgBossRow& Row);
	STG_API TArray<FStgGridCannon> ScreenGridCannons(const FStgBossRow& Row, float BulletSpeedMps, float TopM, float BottomM, float LeftM, float RightM);
	/**
	 * Shots of one cannon or muzzle (any grid) in the frame that ended at Clock (seconds since the grid started):
	 * calls Fire(AgeS) once per shot, AgeS = how long ago it left the cannon (place it that far along).
	 */
	STG_API void GridShots(const FStgGridCannon& Cannon, float IntervalS, double Clock, float Dt, TFunctionRef<void(float AgeS)> Fire);

	// ---- Seating
	/**
	 * Place circles (radii in m) in the seating zone so that hulls are at least GapM apart
	 * (Poisson-disc style dart throwing, largest first). Returns centers in input order.
	 * bOutAllFit is false if some circle had to take its best (overlapping) candidate.
	 */
	STG_API TArray<FVector2D> PlaceSeats(const TArray<float>& RadiiM, float LateralHalfM, float ForwardMinM, float ForwardMaxM,
		float GapM, FRandomStream& Stream, bool& bOutAllFit);
}
