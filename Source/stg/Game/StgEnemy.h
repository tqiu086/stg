// A normal enemy (small, medium, large, giant) or a boss. Few of these exist at once, so they are
// Actors; their bullets are not. Every number comes from its enemies.csv / bosses.csv row, scaled
// by the boss-defeat counters through StgRules.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/StgRules.h"
#include "Data/StgDataRows.h"
#include "Math/RandomStream.h"
#include "StgEnemy.generated.h"

class AStgGameMode;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EStgLaserPhase : uint8
{
	None,
	Charging,  // telegraph beam; can turn
	Firing,    // damaging beam; cannot turn
	Cooldown
};

UCLASS()
class STG_API AStgEnemy : public AActor
{
	GENERATED_BODY()

public:
	AStgEnemy();

	void InitNormal(FName Type, const FStgEnemyRow& Row, const FVector2D& SpawnM, const FVector2D& SeatM, int32 SharedDefeats, int32 Seed);
	void InitBoss(FName BossId, const FStgBossRow& Row, const FVector2D& SpawnM, const FVector2D& SeatM, int32 SharedDefeats, int32 OwnDefeats, int32 Seed);

	void Step(float DeltaSeconds, AStgGameMode& Game);
	void SyncRender(float UnitsPerMeter);

	/** Apply damage; returns true if this hit killed the enemy. */
	bool ApplyDamage(float Damage);

	bool IsAlive() const { return !bDead; }
	bool IsBoss() const { return bBoss; }
	/** Boss long bullets fired so far (for scenario checks). */
	int32 GetLongBulletsFired() const { return LongBulletsFired; }
	/** Machine-gun boss (v1.2): current pattern, and long bullets fired by each pattern so far. */
	EStgGridPhase GetGridPhase() const { return GridPhase; }
	int32 GetLongFiredBossGrid() const { return LongFiredBossGrid; }
	int32 GetLongFiredScreenGrid() const { return LongFiredScreenGrid; }
	bool IsSeated() const { return bSeated; }
	/** A26: the player's bullets, laser and bomb only affect an enemy once it has reached its seat (and starts firing). */
	bool CanBeHit() const { return IsAlive() && bSeated; }
	FName GetTypeId() const { return TypeId; }
	FVector2D GetPos() const { return Pos; }
	float GetRadius() const { return Radius; }
	float GetFacingDeg() const { return FacingDeg; }
	float GetHp() const { return Hp; }
	float GetMaxHp() const { return MaxHp; }
	int32 GetScore() const { return bBoss ? BossRow.Score : EnemyRow.Score; }
	bool CanDropTrophy() const { return !bBoss && EnemyRow.DropsTrophy; }
	EStgLaserPhase GetLaserPhase() const { return LaserPhase; }
	/** Laser beam segment (valid while charging or firing). */
	void GetBeam(FVector2D& OutA, FVector2D& OutB, float& OutHalfWidth) const;

private:
	void CommonInit(FName Id, const FVector2D& SpawnM, const FVector2D& SeatM, float SizeM, float TurnRate, int32 Seed);
	void TurnToward(const FVector2D& Target, float Dt);
	/** Point on the hull edge at a lateral offset (m) from the center line, in world meters. */
	FVector2D EdgeMuzzle(float LateralM) const;
	void FireNormal(float Dt, AStgGameMode& Game);
	void FireBoss(float Dt, AStgGameMode& Game);
	void StepLaser(float Dt, AStgGameMode& Game);

	bool bBoss = false;
	FName TypeId;
	FStgEnemyRow EnemyRow;
	FStgBossRow BossRow;
	int32 SharedDefeats = 0;
	int32 OwnDefeats = 0;

	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Seat = FVector2D::ZeroVector;
	float FacingDeg = 180.f;
	float TurnRateDps = 0.f;
	float Radius = 0.f;
	float Hp = 0.f;
	float MaxHp = 0.f;
	bool bSeated = false;
	bool bDead = false;

	// Weapon timers count down to the next shot.
	float RoundTimer = 0.f;
	float LongTimer = 0.f;
	float FanTimer = 0.f;
	float AimedTimer = 0.f;
	double GridClock = 0.0;    // machine-gun boss (v1.2): seconds since it settled; drives the phase and both grids
	EStgGridPhase GridPhase = EStgGridPhase::None;
	int32 LongBulletsFired = 0;
	int32 LongFiredBossGrid = 0;
	int32 LongFiredScreenGrid = 0;
	float RandomRoundTimer = 0.f;

	EStgLaserPhase LaserPhase = EStgLaserPhase::None;
	float LaserPhaseLeft = 0.f;
	float LaserTickAccum = 0.f;
	bool bLaserTouchingPlayer = false;
	float BeamLengthM = 0.f;

	FRandomStream Rng;

	UPROPERTY() TObjectPtr<UStaticMeshComponent> HullMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> NoseMesh;
	UPROPERTY() TObjectPtr<UStaticMeshComponent> BeamMesh;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> TelegraphMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> LaserMaterial;
	bool bHullIsArt = false;
};
