#include "Game/StgBulletManager.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Core/StgVisuals.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Game/StgEnemy.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerPawn.h"

namespace
{
	const FName BulletRowName[] = { TEXT("player_bullet"), TEXT("enemy_round"), TEXT("enemy_long") };
}

AStgBulletManager::AStgBulletManager()
{
	PrimaryActorTick.bCanEverTick = false; // stepped by AStgGameMode
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AStgBulletManager::BeginPlay()
{
	Super::BeginPlay();
	const UStgSpecSubsystem* SpecSys = UStgSpecSubsystem::Get(this);
	const UStgSpecData& Spec = SpecSys->Spec();
	UnitsPerMeter = SpecSys->UnitsPerMeter();
	const UStgSettings& S = UStgSettings::Get();
	UStaticMesh* Sphere = StgVisuals::LoadMesh(S.SphereMesh);

	for (int32 K = 0; K < (int32)EStgBulletKind::Count; ++K)
	{
		const FStgBulletRow* Row = Spec.GetBullet(BulletRowName[K]);
		FKindInfo& I = Info[K];
		if (Row)
		{
			I.Speed = Row->Speed_mps;
			I.LengthM = Row->Length_m;
			I.WidthM = Row->Width_m;
			I.Radius = Row->Width_m * 0.5f;
			I.HalfSegment = FMath::Max(0.f, Row->Length_m * 0.5f - I.Radius);
		}
		// Round 3D shapes at the collision size, so bullets keep their volume under a tilted camera.
		const TSoftObjectPtr<UStaticMesh>* Art = S.BulletMeshes.Find(BulletRowName[K]);
		UStaticMesh* ArtMesh = Art ? StgVisuals::LoadMesh(*Art) : nullptr;
		I.bArtMesh = ArtMesh != nullptr;
		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
		ISM->SetupAttachment(RootComponent);
		ISM->SetStaticMesh(ArtMesh ? ArtMesh : Sphere);
		StgVisuals::MakeRenderOnly(ISM);
		const FLinearColor* Color = Row ? S.NamedColors.Find(Row->Color) : nullptr;
		ISM->SetMaterial(0, StgVisuals::MakeColorMaterial(this, Color ? *Color : FLinearColor::White));
		ISM->RegisterComponent();
		Meshes.Add(ISM);
	}
}

void AStgBulletManager::Fire(EStgBulletKind Kind, const FVector2D& PosM, float AngleDeg, float Damage)
{
	FStgBullet B;
	B.Pos = PosM;
	B.Dir = Stg::DirFromDeg(AngleDeg);
	B.Speed = Info[(int32)Kind].Speed;
	B.Damage = Damage;
	Bullets[(int32)Kind].Add(B);
}

int32 AStgBulletManager::NumTotal() const
{
	int32 N = 0;
	for (const TArray<FStgBullet>& L : Bullets) N += L.Num();
	return N;
}

void AStgBulletManager::SweptSegment(const FKindInfo& I, const FStgBullet& B, float Dt, FVector2D& OutA, FVector2D& OutB) const
{
	const FVector2D Prev = B.Pos - B.Dir * (B.Speed * Dt);
	OutA = Prev - B.Dir * I.HalfSegment;
	OutB = B.Pos + B.Dir * I.HalfSegment;
}

void AStgBulletManager::Cull(TArray<FStgBullet>& List, const FStgPlayArea& Area)
{
	// The box covers the whole camera view at every follow position (section 2): no bullet
	// disappears on screen.
	for (int32 I = List.Num() - 1; I >= 0; --I)
	{
		const FVector2D& P = List[I].Pos;
		if (P.X > Area.CullTopM || P.X < Area.CullBottomM || FMath::Abs(P.Y) > Area.CullLateralM)
		{
			List.RemoveAtSwap(I, EAllowShrinking::No);
		}
	}
}

void AStgBulletManager::Step(float Dt, AStgGameMode& Game)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	for (TArray<FStgBullet>& L : Bullets)
	{
		for (FStgBullet& B : L)
		{
			B.Pos += B.Dir * (B.Speed * Dt);
		}
	}

	// Player bullets vs enemy hulls (circles of size/2). First enemy hit consumes the bullet.
	// A26: enemies still flying to their seat cannot be hit; bullets pass through them.
	{
		const FKindInfo& I = Info[(int32)EStgBulletKind::Player];
		TArray<FStgBullet>& L = Bullets[(int32)EStgBulletKind::Player];
		const TArray<AStgEnemy*>& Enemies = Game.GetEnemies();
		for (int32 Bi = L.Num() - 1; Bi >= 0; --Bi)
		{
			FVector2D A, B;
			SweptSegment(I, L[Bi], Dt, A, B);
			for (AStgEnemy* E : Enemies)
			{
				if (!E || !E->CanBeHit()) continue;
				if (Stg::PointSegmentDistance(E->GetPos(), A, B) <= I.Radius + E->GetRadius())
				{
					// Hit point: closest point of the bullet path on the hull edge, for the orb drop.
					const FVector2D ToBullet = (L[Bi].Pos - E->GetPos()).GetSafeNormal();
					Game.OnPlayerBulletHitEnemy(E, E->GetPos() + ToBullet * E->GetRadius(), L[Bi].Damage);
					L.RemoveAtSwap(Bi, EAllowShrinking::No);
					break;
				}
			}
		}
	}

	// Enemy bullets vs the player core. Hull takes no damage. A22: bullets pass through while invulnerable.
	if (AStgPlayerPawn* P = Game.GetPlayer(); P && P->IsAlive() && !P->IsInvulnerable())
	{
		const FVector2D Core = P->GetCorePos();
		const float CoreR = C.PlayerCoreRadiusM;
		for (EStgBulletKind Kind : { EStgBulletKind::EnemyRound, EStgBulletKind::EnemyLong })
		{
			const FKindInfo& I = Info[(int32)Kind];
			TArray<FStgBullet>& L = Bullets[(int32)Kind];
			for (int32 Bi = L.Num() - 1; Bi >= 0; --Bi)
			{
				FVector2D A, B;
				SweptSegment(I, L[Bi], Dt, A, B);
				if (Stg::PointSegmentDistance(Core, A, B) <= I.Radius + CoreR)
				{
					const float Damage = L[Bi].Damage;
					L.RemoveAtSwap(Bi, EAllowShrinking::No);
					P->OnCoreHitByBullet(Damage);
					if (P->IsInvulnerable()) break; // the rest pass through (A22)
				}
			}
			if (P->IsInvulnerable()) break;
		}
	}

	for (TArray<FStgBullet>& L : Bullets)
	{
		Cull(L, UStgSpecSubsystem::Get(this)->PlayArea());
	}
}

int32 AStgBulletManager::ClearEnemyBulletsInCircle(const FVector2D& Center, float RadiusM)
{
	int32 Removed = 0;
	for (EStgBulletKind Kind : { EStgBulletKind::EnemyRound, EStgBulletKind::EnemyLong })
	{
		const FKindInfo& I = Info[(int32)Kind];
		TArray<FStgBullet>& L = Bullets[(int32)Kind];
		Removed += L.RemoveAllSwap([&](const FStgBullet& B)
		{
			return Stg::PointSegmentDistance(Center, B.Pos - B.Dir * I.HalfSegment, B.Pos + B.Dir * I.HalfSegment) <= RadiusM + I.Radius;
		}, EAllowShrinking::No);
	}
	return Removed;
}

int32 AStgBulletManager::ClearEnemyBulletsInBeam(const FVector2D& A, const FVector2D& B, float HalfWidthM)
{
	int32 Removed = 0;
	for (EStgBulletKind Kind : { EStgBulletKind::EnemyRound, EStgBulletKind::EnemyLong })
	{
		const FKindInfo& I = Info[(int32)Kind];
		TArray<FStgBullet>& L = Bullets[(int32)Kind];
		Removed += L.RemoveAllSwap([&](const FStgBullet& Bu)
		{
			// Approximation: test the bullet's two capsule ends and center against the beam axis.
			const FVector2D Ends[] = { Bu.Pos - Bu.Dir * I.HalfSegment, Bu.Pos, Bu.Pos + Bu.Dir * I.HalfSegment };
			for (const FVector2D& E : Ends)
			{
				if (Stg::PointSegmentDistance(E, A, B) <= HalfWidthM + I.Radius) return true;
			}
			return false;
		}, EAllowShrinking::No);
	}
	return Removed;
}

void AStgBulletManager::ClearAll()
{
	for (TArray<FStgBullet>& L : Bullets) L.Reset();
}

void AStgBulletManager::SyncRender()
{
	const float Z = UStgSettings::Get().BulletHeightM;
	for (int32 K = 0; K < (int32)EStgBulletKind::Count; ++K)
	{
		const FKindInfo& I = Info[K];
		// Art meshes are built at size; the fallback sphere is stretched to length x width x width.
		const FVector Scale = I.bArtMesh ? FVector::OneVector : StgVisuals::BasicShapeScale(FVector(I.LengthM, I.WidthM, I.WidthM), UnitsPerMeter);
		ScratchTransforms.Reset();
		for (const FStgBullet& B : Bullets[K])
		{
			ScratchTransforms.Add(FTransform(FRotator(0, Stg::DegFromDir(B.Dir), 0), Stg::ToWorld(B.Pos, UnitsPerMeter, Z), Scale));
		}
		UInstancedStaticMeshComponent* ISM = Meshes[K];
		if (ISM->GetInstanceCount() != ScratchTransforms.Num())
		{
			ISM->ClearInstances();
			ISM->AddInstances(ScratchTransforms, false, true);
		}
		else if (ScratchTransforms.Num() > 0)
		{
			ISM->BatchUpdateInstancesTransforms(0, ScratchTransforms, true, true, true);
		}
	}
}
