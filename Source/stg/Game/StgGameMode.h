// Runs one battle: steps every system in a fixed order each frame, owns the wave director and the
// boss-defeat loop, applies hit/kill/drop rules, and handles game over and retry.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "Math/RandomStream.h"
#include "StgGameMode.generated.h"

class AStgBackgroundScroller;
class AStgBulletManager;
class AStgEnemy;
class AStgPickupManager;
class AStgPlayerPawn;
class UStgAudio;
class UStgScenarioRunner;

UCLASS()
class STG_API AStgGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AStgGameMode();

	virtual void StartPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	// ---- Systems
	AStgPlayerPawn* GetPlayer() const;
	AStgBulletManager* GetBullets() const { return Bullets; }
	AStgPickupManager* GetPickups() const { return Pickups; }
	AStgBackgroundScroller* GetBackground() const { return Background; }
	UStgAudio* GetAudio() const { return Audio; }
	const TArray<AStgEnemy*>& GetEnemies() const { return EnemyView; }

	// ---- Rules
	void OnPlayerBulletHitEnemy(AStgEnemy* Enemy, const FVector2D& HitPosM, float Damage);
	/** Player laser tick: damages every enemy the beam touches (it pierces). */
	void DamageEnemiesInBeam(const FVector2D& A, const FVector2D& B, float HalfWidthM, float Damage);
	/** Bomb at the window center: clears enemy bullets and damages enemies in range (not giant lasers). */
	void DetonateBomb(float Damage);
	void HandlePlayerDeath();
	void Retry();
	/** Pause or resume the whole world (gameplay, enemies, bullets, background). No effect after game over. */
	void SetGamePaused(bool bPaused);
	UFUNCTION(BlueprintPure, Category = "Stg") bool IsGamePaused() const;

	UFUNCTION(BlueprintPure, Category = "Stg") bool IsGameOver() const { return bGameOver; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetWaveNumber() const { return Wave; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetBossDefeats() const { return BossDefeats; }
	int32 GetOwnBossDefeats(FName BossId) const { return OwnBossDefeats.FindRef(BossId); }
	FName GetNextBossId() const { return NextBossId; }
	float GetBombRingLeft() const { return BombRingLeft; }

	// ---- Debug / scenarios
	bool bAutopilot = false;   // a scenario drives the pawn input
	bool bWavesEnabled = true;
	void DebugKillAllEnemies();
	void DebugStartWave(int32 WaveNumber);
	void DebugSetNextBoss(FName BossId) { NextBossId = BossId; }
	/** Spawn one normal enemy flying to SeatM (does not start a wave). */
	AStgEnemy* DebugSpawnEnemy(FName Type, const FVector2D& SeatM);

private:
	void StartWave(int32 WaveNumber);
	void SpawnBoss(FName BossId);
	void OnEnemyKilled(AStgEnemy* Enemy);
	void DropTrophy(const FVector2D& PosM);
	void RollTrophy(const AStgEnemy* Enemy, const FVector2D& PosM);
	void StepWaves(float Dt);
	void RemoveDeadEnemies();
	void DrawDebugBorders() const;

	UPROPERTY() TObjectPtr<AStgBulletManager> Bullets;
	UPROPERTY() TObjectPtr<AStgPickupManager> Pickups;
	UPROPERTY() TObjectPtr<AStgBackgroundScroller> Background;
	UPROPERTY() TArray<TObjectPtr<AStgEnemy>> Enemies;
	UPROPERTY() TObjectPtr<UStgScenarioRunner> Scenario;
	UPROPERTY() TObjectPtr<UStgAudio> Audio;
	TArray<AStgEnemy*> EnemyView;

	int32 Wave = 0;
	bool bWaveActive = false;
	float WaveDelayLeft = 0.f;
	int32 BossDefeats = 0;
	TMap<FName, int32> OwnBossDefeats;
	FName NextBossId;
	bool bGameOver = false;
	float BombRingLeft = 0.f;
	FVector2D BombCenter = FVector2D::ZeroVector;
	FRandomStream Rng;
};
