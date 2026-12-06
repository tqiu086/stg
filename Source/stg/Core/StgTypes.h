// Shared gameplay types. Gameplay runs in spec meters on the play plane:
// FVector2D.X = forward (up the screen, Unreal +X), FVector2D.Y = lateral (right, Unreal +Y).
// Angles are degrees, 0 = +X, +90 = +Y (same as Unreal yaw).
#pragma once

#include "CoreMinimal.h"
#include "StgTypes.generated.h"

UENUM(BlueprintType)
enum class EStgBulletKind : uint8
{
	Player,
	EnemyRound,
	EnemyLong,
	Count UMETA(Hidden)
};

UENUM(BlueprintType)
enum class EStgPickupKind : uint8
{
	BlueOrb,
	YellowOrb,
	Trophy
};

/** Sound effects (sounds are listed in art/manifest.yaml `audio:`, set up in UStgSettings). */
UENUM(BlueprintType)
enum class EStgSfx : uint8
{
	Shoot,          // one machine-gun volley
	PlayerHit,      // bullet damage on the core, or a giant laser starting to touch it
	EnemyExplode,   // an enemy or boss dies
	Orb,            // blue and yellow orbs share it
	Trophy,
	Bomb,
	Count UMETA(Hidden)
};

/** Background music track. */
UENUM(BlueprintType)
enum class EStgMusic : uint8
{
	None,
	Space,   // normal waves
	Boss     // boss wave
};

/** One machine-gun lane relative to the ship: lateral offset (m) and angle (deg, 0 = straight ahead). */
struct FStgLane
{
	float LateralM = 0.f;
	float AngleDeg = 0.f;
};

namespace Stg
{
	inline FVector ToWorld(const FVector2D& M, float UnitsPerMeter, float ZMeters = 0.f)
	{
		return FVector(M.X * UnitsPerMeter, M.Y * UnitsPerMeter, ZMeters * UnitsPerMeter);
	}

	inline FVector2D DirFromDeg(float Deg)
	{
		const float R = FMath::DegreesToRadians(Deg);
		return FVector2D(FMath::Cos(R), FMath::Sin(R));
	}

	inline float DegFromDir(const FVector2D& D)
	{
		return FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	}

	/** Unit vector to the right of a facing direction (forward rotated +90 deg). */
	inline FVector2D RightOf(const FVector2D& Forward)
	{
		return FVector2D(-Forward.Y, Forward.X);
	}

	/** Distance from point P to segment AB. */
	inline float PointSegmentDistance(const FVector2D& P, const FVector2D& A, const FVector2D& B)
	{
		const FVector2D AB = B - A;
		const float Len2 = AB.SizeSquared();
		const float T = Len2 > UE_SMALL_NUMBER ? FMath::Clamp(FVector2D::DotProduct(P - A, AB) / Len2, 0.f, 1.f) : 0.f;
		return FVector2D::Distance(P, A + AB * T);
	}
}
