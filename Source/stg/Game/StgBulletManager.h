// All bullets in the game. Bullets are plain structs (not Actors), simulated in spec meters and
// drawn with one instanced static mesh per bullet kind. Collision is circle/capsule math:
// round bullets are circles, long and player bullets are capsules along their velocity, swept
// over the frame so fast bullets cannot tunnel through the 5 m core.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/StgCamera.h"
#include "Core/StgTypes.h"
#include "StgBulletManager.generated.h"

class UInstancedStaticMeshComponent;
class AStgGameMode;

struct FStgBullet
{
	FVector2D Pos = FVector2D::ZeroVector;
	FVector2D Dir = FVector2D(1, 0);
	float Speed = 0.f;
	float Damage = 0.f;
};

UCLASS()
class STG_API AStgBulletManager : public AActor
{
	GENERATED_BODY()

public:
	AStgBulletManager();

	/** Spawn one bullet. Speed and size come from bullets.csv for the kind. */
	void Fire(EStgBulletKind Kind, const FVector2D& PosM, float AngleDeg, float Damage);

	/** Remove enemy bullets whose shape touches the circle (bomb). Returns the count removed. */
	int32 ClearEnemyBulletsInCircle(const FVector2D& Center, float RadiusM);
	/** Remove enemy bullets whose shape touches the beam segment of the given half width (player laser). */
	int32 ClearEnemyBulletsInBeam(const FVector2D& A, const FVector2D& B, float HalfWidthM);
	void ClearAll();

	int32 Num(EStgBulletKind Kind) const { return Bullets[(int32)Kind].Num(); }
	int32 NumTotal() const;
	const TArray<FStgBullet>& Get(EStgBulletKind Kind) const { return Bullets[(int32)Kind]; }

	/** Simulate one step (called by the game mode so ordering is explicit). */
	void Step(float DeltaSeconds, AStgGameMode& Game);
	/** Push transforms to the instanced meshes. */
	void SyncRender();

protected:
	virtual void BeginPlay() override;

private:
	struct FKindInfo
	{
		float Speed = 0.f;
		float Radius = 0.f;      // half width
		float HalfSegment = 0.f; // half length minus radius (0 for round)
		float LengthM = 0.f;
		float WidthM = 0.f;
		bool bArtMesh = false;
	};

	/** Swept capsule of a bullet this frame: segment from tail at the old position to nose at the new one. */
	void SweptSegment(const FKindInfo& Info, const FStgBullet& B, float Dt, FVector2D& OutA, FVector2D& OutB) const;
	void Cull(TArray<FStgBullet>& List, const FStgPlayArea& Area);

	TArray<FStgBullet> Bullets[(int32)EStgBulletKind::Count];
	FKindInfo Info[(int32)EStgBulletKind::Count];

	UPROPERTY()
	TArray<TObjectPtr<UInstancedStaticMeshComponent>> Meshes;

	TArray<FTransform> ScratchTransforms;
	float UnitsPerMeter = 0.f;
};
