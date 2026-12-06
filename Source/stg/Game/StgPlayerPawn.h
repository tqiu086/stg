// The player ship. Position lives in spec meters; only the core (radius PlayerCoreRadius at the
// mesh origin) takes damage. Owns the top-down orthographic camera, the machine gun, the laser,
// the bomb, and the run stats (HP, level, XP, trophy level, score) that the HUD reads.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "Core/StgTypes.h"
#include "StgPlayerPawn.generated.h"

class AStgGameMode;
class UCameraComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

/** What the controller (or a scenario autopilot) asks the ship to do this frame. */
struct FStgPawnInput
{
	FVector2D Move = FVector2D::ZeroVector;  // X forward, Y right, each -1..1
	bool bHasTarget = false;                  // mouse movement: fly toward TargetM instead of Move
	FVector2D TargetM = FVector2D::ZeroVector;
	bool bFire = false;
	bool bCharge = false;
	bool bBomb = false;   // edge: true only on the frame the key went down
};

UENUM(BlueprintType)
enum class EStgPlayerLaser : uint8 { Idle, Charging, Firing };

UCLASS()
class STG_API AStgPlayerPawn : public APawn
{
	GENERATED_BODY()

public:
	AStgPlayerPawn();

	void SetInput(const FStgPawnInput& In) { Input = In; }
	void Step(float DeltaSeconds, AStgGameMode& Game);
	void SyncRender();

	// ---- Rules hooks
	void OnCoreHitByBullet(float Damage);
	void OnCoreHitByLaser(float Damage);
	void CollectPickup(EStgPickupKind Kind);
	void ChangeTrophyLevel(int32 Delta);
	void AddScore(int32 Points) { Score += Points; }
	void AddXp(int32 Gain);
	/** Debug: jump to a level (HP set to that level's max). */
	void DebugSetLevel(int32 NewLevel);
	void SetGodMode(bool bOn) { bGodMode = bOn; }
	bool IsGodMode() const { return bGodMode; }
	/** Debug/scenario: place the ship (clamped to the move limits). */
	void DebugSetPosition(const FVector2D& PosM);
	void DebugSetHp(float NewHp) { Hp = FMath::Min(NewHp, MaxHp); }
	void DebugResetBomb() { BombLeft = 0.f; }
	void DebugSetTrophyLevel(int32 NewLevel) { ChangeTrophyLevel(NewLevel - TrophyLevel); }

	// ---- State for rules and HUD
	bool IsAlive() const { return Hp > 0.f; }
	bool IsInvulnerable() const { return InvulnLeft > 0.f || bGodMode; }
	FVector2D GetCorePos() const { return Pos; }
	/** Hull circle radius at the current form (PlayerHullRadius x ShipScale); the core does not scale. */
	float GetHullRadiusM() const { return HullRadiusM; }
	float GetCameraLateralM() const { return CameraLateral; }

	UFUNCTION(BlueprintPure, Category = "Stg") float GetHp() const { return Hp; }
	UFUNCTION(BlueprintPure, Category = "Stg") float GetMaxHp() const { return MaxHp; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetPlayerLevel() const { return Level; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetMaxLevel() const;
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetXp() const { return Xp; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetXpToNext() const;
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetTrophyLevel() const { return TrophyLevel; }
	UFUNCTION(BlueprintPure, Category = "Stg") int32 GetScore() const { return Score; }
	/** 0..1 while charging (fills), 0..1 while firing (drains), 0 when idle. */
	UFUNCTION(BlueprintPure, Category = "Stg") float GetLaserBar01() const;
	UFUNCTION(BlueprintPure, Category = "Stg") float GetBombCooldown01() const;
	UFUNCTION(BlueprintPure, Category = "Stg") bool IsBombReady() const { return BombLeft <= 0.f; }
	EStgPlayerLaser GetLaserState() const { return LaserState; }

protected:
	virtual void BeginPlay() override;

private:
	void ApplyLevelVisuals();
	void Move(float Dt, AStgGameMode& Game);
	void UpdateCamera();
	void StepGun(float Dt, AStgGameMode& Game);
	void StepLaser(float Dt, AStgGameMode& Game);
	void StepBomb(float Dt, AStgGameMode& Game);
	void GetLaserBeam(FVector2D& OutA, FVector2D& OutB, float& OutHalfWidth) const;
	void TakeCoreDamage(float Damage);

	UPROPERTY(VisibleAnywhere) TObjectPtr<USceneComponent> Root;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> HullMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> CoreMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UStaticMeshComponent> LaserMesh;
	UPROPERTY(VisibleAnywhere) TObjectPtr<UCameraComponent> Camera;

	FStgPawnInput Input;
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D KnockbackVel = FVector2D::ZeroVector;
	float KnockbackLeft = 0.f;
	float CameraLateral = 0.f;

	int32 Level = 1;
	int32 Xp = 0;
	float Hp = 0.f;
	float MaxHp = 0.f;
	int32 TrophyLevel = 1;
	int32 Score = 0;
	float InvulnLeft = 0.f;
	bool bGodMode = false;
	int32 AppliedForm = 0;
	float MuzzleForwardM = 0.f;
	float HullRadiusM = 0.f;

	float GunCooldown = 0.f;

	EStgPlayerLaser LaserState = EStgPlayerLaser::Idle;
	float LaserCharge = 0.f;     // seconds charged
	float LaserFireLeft = 0.f;   // seconds of firing left
	float LaserLengthM = 0.f;    // current beam length (extends at LaserExtendSpeed)
	float LaserTickAccum = 0.f;

	float BombLeft = 0.f;
	float BlinkClock = 0.f;
	float UnitsPerMeter = 0.f;
};
