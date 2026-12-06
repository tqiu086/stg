#include "Game/StgEnemy.h"

#include "Components/StaticMeshComponent.h"
#include "Core/StgRules.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Core/StgVisuals.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Game/StgAudio.h"
#include "Game/StgBulletManager.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerPawn.h"
#include "Materials/MaterialInstanceDynamic.h"

AStgEnemy::AStgEnemy()
{
	PrimaryActorTick.bCanEverTick = false; // stepped by AStgGameMode
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	HullMesh->SetupAttachment(RootComponent);
	NoseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Nose"));
	NoseMesh->SetupAttachment(HullMesh);
	BeamMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Beam"));
	BeamMesh->SetupAttachment(RootComponent);
	BeamMesh->SetUsingAbsoluteRotation(true);
	BeamMesh->SetUsingAbsoluteScale(true);
	for (UStaticMeshComponent* C : { HullMesh.Get(), NoseMesh.Get(), BeamMesh.Get() })
	{
		StgVisuals::MakeRenderOnly(C);
	}
	BeamMesh->SetVisibility(false);
}

void AStgEnemy::CommonInit(FName Id, const FVector2D& SpawnM, const FVector2D& SeatM, float SizeM, float TurnRate, int32 Seed)
{
	TypeId = Id;
	Pos = SpawnM;
	Seat = SeatM;
	Radius = SizeM * 0.5f;  // A16: hull is a circle of size/2
	TurnRateDps = TurnRate;
	FacingDeg = 180.f;      // A19: start facing down the screen (toward the player side)
	Rng.Initialize(Seed);

	const UStgSettings& S = UStgSettings::Get();
	const float Upm = UStgSpecSubsystem::Get(this)->UnitsPerMeter();
	const TSoftObjectPtr<UStaticMesh>* Art = S.EnemyMeshes.Find(Id);
	UStaticMesh* ArtMesh = Art ? StgVisuals::LoadMesh(*Art) : nullptr;
	bHullIsArt = ArtMesh != nullptr;
	const FLinearColor* Color = S.EnemyColors.Find(Id);
	if (bHullIsArt)
	{
		HullMesh->SetStaticMesh(ArtMesh);
		NoseMesh->SetVisibility(false);
	}
	else
	{
		HullMesh->SetStaticMesh(StgVisuals::LoadMesh(S.PlaceholderHullMesh));
		HullMesh->SetMaterial(0, StgVisuals::MakeColorMaterial(this, Color ? *Color : FLinearColor::Gray));
		HullMesh->SetRelativeScale3D(StgVisuals::BasicShapeScale(FVector(SizeM, SizeM, S.FlatThicknessM), Upm));
		// Nose marker so facing is readable on the placeholder disk (relative to the unit disk).
		NoseMesh->SetStaticMesh(StgVisuals::LoadMesh(S.CubeMesh));
		NoseMesh->SetMaterial(0, StgVisuals::MakeColorMaterial(this, FLinearColor::White));
		NoseMesh->SetRelativeLocation(FVector(40.f, 0.f, 60.f));
		NoseMesh->SetRelativeScale3D(FVector(0.2f, 0.2f, 0.2f));
	}
	TelegraphMaterial = StgVisuals::MakeColorMaterial(this, S.TelegraphColor, true);
	LaserMaterial = StgVisuals::MakeColorMaterial(this, S.EnemyLaserColor);
	BeamMesh->SetStaticMesh(StgVisuals::LoadMesh(S.BeamMesh));

	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	BeamLengthM = C.FieldWidthM + C.FieldHeightM; // reaches past the field from any seat
	SyncRender(Upm);
}

void AStgEnemy::InitNormal(FName Type, const FStgEnemyRow& Row, const FVector2D& SpawnM, const FVector2D& SeatM, int32 InSharedDefeats, int32 Seed)
{
	bBoss = false;
	EnemyRow = Row;
	SharedDefeats = InSharedDefeats;
	MaxHp = Hp = StgRules::EnemyHp(Row, SharedDefeats);
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	RoundTimer = StgRules::EnemyRoundInterval(Row, C, SharedDefeats);
	LongTimer = StgRules::EnemyLongInterval(Row, C, SharedDefeats);
	CommonInit(Type, SpawnM, SeatM, Row.Size_m, Row.TurnRate_dps, Seed);
}

void AStgEnemy::InitBoss(FName BossId, const FStgBossRow& Row, const FVector2D& SpawnM, const FVector2D& SeatM, int32 InSharedDefeats, int32 InOwnDefeats, int32 Seed)
{
	bBoss = true;
	BossRow = Row;
	SharedDefeats = InSharedDefeats;
	OwnDefeats = InOwnDefeats;
	MaxHp = Hp = StgRules::BossHp(Row, SharedDefeats);
	FanTimer = Row.FanInterval_s;
	AimedTimer = StgRules::BossAimedInterval(Row, OwnDefeats);
	GridClock = 0.0;
	GridPhase = EStgGridPhase::None;
	LongBulletsFired = LongFiredBossGrid = LongFiredScreenGrid = 0;
	RandomRoundTimer = StgRules::BossRandomRoundInterval(Row, OwnDefeats);
	CommonInit(BossId, SpawnM, SeatM, Row.Size_m, Row.TurnRate_dps, Seed);
}

bool AStgEnemy::ApplyDamage(float Damage)
{
	if (bDead) return false;
	Hp -= Damage;
	if (Hp <= 0.f)
	{
		Hp = 0.f;
		bDead = true;
		return true;
	}
	return false;
}

void AStgEnemy::TurnToward(const FVector2D& Target, float Dt)
{
	const float Desired = Stg::DegFromDir(Target - Pos);
	FacingDeg = FMath::FixedTurn(FacingDeg, Desired, TurnRateDps * Dt);
}

FVector2D AStgEnemy::EdgeMuzzle(float LateralM) const
{
	const FVector2D F = Stg::DirFromDeg(FacingDeg);
	const float L = FMath::Clamp(LateralM, -Radius, Radius);
	return Pos + Stg::RightOf(F) * L + F * FMath::Sqrt(FMath::Max(0.f, Radius * Radius - L * L));
}

void AStgEnemy::Step(float Dt, AStgGameMode& Game)
{
	if (bDead) return;
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	if (!bSeated)
	{
		const FVector2D To = Seat - Pos;
		const float StepM = C.EnemyEntrySpeedMps * Dt;
		if (To.Size() <= StepM)
		{
			Pos = Seat;
			bSeated = true;
			if (!bBoss && EnemyRow.LaserCharge_s > 0.f)
			{
				LaserPhase = EStgLaserPhase::Charging;
				LaserPhaseLeft = EnemyRow.LaserCharge_s;
			}
		}
		else
		{
			Pos += To.GetSafeNormal() * StepM;
		}
		return; // A18: fire only once seated
	}

	AStgPlayerPawn* Player = Game.GetPlayer();
	if (Player && LaserPhase != EStgLaserPhase::Firing)
	{
		TurnToward(Player->GetCorePos(), Dt);
	}
	if (bBoss)
	{
		FireBoss(Dt, Game);
	}
	else
	{
		FireNormal(Dt, Game);
		StepLaser(Dt, Game);
	}
}

void AStgEnemy::FireNormal(float Dt, AStgGameMode& Game)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgBulletManager& Bullets = *Game.GetBullets();
	const float Damage = StgRules::EnemyBulletDamage(C, SharedDefeats);

	if (EnemyRow.RoundLanes > 0)
	{
		RoundTimer -= Dt;
		if (RoundTimer <= 0.f)
		{
			RoundTimer += StgRules::EnemyRoundInterval(EnemyRow, C, SharedDefeats);
			for (int32 I = 0; I < EnemyRow.RoundLanes; ++I)
			{
				const float Lat = (I - (EnemyRow.RoundLanes - 1) * 0.5f) * C.EnemyLaneSpacingM;
				Bullets.Fire(EStgBulletKind::EnemyRound, EdgeMuzzle(Lat), FacingDeg, Damage);
			}
		}
	}
	if (EnemyRow.LongLanes > 0)
	{
		LongTimer -= Dt;
		if (LongTimer <= 0.f)
		{
			LongTimer += StgRules::EnemyLongInterval(EnemyRow, C, SharedDefeats);
			for (int32 I = 0; I < EnemyRow.LongLanes; ++I)
			{
				// One lane: center line. Several: spread across the hull edges (A19).
				const float Lat = EnemyRow.LongLanes == 1 ? 0.f : -Radius + I * (2.f * Radius / (EnemyRow.LongLanes - 1));
				Bullets.Fire(EStgBulletKind::EnemyLong, EdgeMuzzle(Lat), FacingDeg, Damage);
			}
		}
	}
}

void AStgEnemy::StepLaser(float Dt, AStgGameMode& Game)
{
	if (LaserPhase == EStgLaserPhase::None) return;
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgPlayerPawn* Player = Game.GetPlayer();

	LaserPhaseLeft -= Dt;
	if (LaserPhase == EStgLaserPhase::Firing && Player && Player->IsAlive())
	{
		FVector2D A, B;
		float HalfW;
		GetBeam(A, B, HalfW);
		const bool bTouching = Stg::PointSegmentDistance(Player->GetCorePos(), A, B) <= HalfW + C.PlayerCoreRadiusM;
		if (bTouching && !bLaserTouchingPlayer)
		{
			Player->ChangeTrophyLevel(-1); // A4: once per contact, not per tick
			UStgAudio::Play(this, EStgSfx::PlayerHit);   // likewise once per contact
		}
		bLaserTouchingPlayer = bTouching;
		LaserTickAccum += Dt;
		while (LaserTickAccum >= C.LaserTickSeconds)
		{
			LaserTickAccum -= C.LaserTickSeconds;
			if (bLaserTouchingPlayer)
			{
				Player->OnCoreHitByLaser(StgRules::EnemyLaserTickDamage(EnemyRow, SharedDefeats));
			}
		}
	}

	if (LaserPhaseLeft <= 0.f)
	{
		switch (LaserPhase)
		{
		case EStgLaserPhase::Charging:
			LaserPhase = EStgLaserPhase::Firing;
			LaserPhaseLeft += EnemyRow.LaserFire_s;
			LaserTickAccum = 0.f;
			bLaserTouchingPlayer = false;
			break;
		case EStgLaserPhase::Firing:
			LaserPhase = EStgLaserPhase::Cooldown;
			LaserPhaseLeft += StgRules::EnemyLaserCooldown(EnemyRow, SharedDefeats);
			bLaserTouchingPlayer = false;
			break;
		default:
			LaserPhase = EStgLaserPhase::Charging;
			LaserPhaseLeft += EnemyRow.LaserCharge_s;
			break;
		}
	}
}

void AStgEnemy::GetBeam(FVector2D& OutA, FVector2D& OutB, float& OutHalfWidth) const
{
	const FVector2D F = Stg::DirFromDeg(FacingDeg);
	OutA = Pos + F * Radius;
	OutB = OutA + F * BeamLengthM;
	OutHalfWidth = EnemyRow.LaserWidth_m * 0.5f;
}

void AStgEnemy::FireBoss(float Dt, AStgGameMode& Game)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgBulletManager& Bullets = *Game.GetBullets();
	const float Damage = StgRules::EnemyBulletDamage(C, SharedDefeats);
	AStgPlayerPawn* Player = Game.GetPlayer();

	if (BossRow.FanLanes > 0)
	{
		FanTimer -= Dt;
		if (FanTimer <= 0.f)
		{
			FanTimer += BossRow.FanInterval_s;
			const FVector2D Muzzle = EdgeMuzzle(0.f);
			for (int32 I = 0; I < BossRow.FanLanes; ++I)
			{
				const float T = BossRow.FanLanes > 1 ? (float)I / (BossRow.FanLanes - 1) : 0.5f;
				Bullets.Fire(EStgBulletKind::EnemyRound, Muzzle, FacingDeg + (T - 0.5f) * BossRow.FanAngle_deg, Damage);
			}
		}
	}
	if (BossRow.AimedLongInterval_s > 0.f && Player)
	{
		AimedTimer -= Dt;
		if (AimedTimer <= 0.f)
		{
			AimedTimer += StgRules::BossAimedInterval(BossRow, OwnDefeats);
			// v0.8: a spread of AimedLongCount long bullets; the middle one aims at the player's core.
			const FVector2D Muzzle = EdgeMuzzle(0.f);
			const float AimDeg = Stg::DegFromDir(Player->GetCorePos() - Muzzle);
			for (const float OffsetDeg : StgRules::BossAimedSpreadDeg(BossRow))
			{
				Bullets.Fire(EStgBulletKind::EnemyLong, Muzzle, AimDeg + OffsetDeg, Damage);
				++LongBulletsFired;
			}
		}
	}
	// v1.2: the machine-gun boss alternates the boss grid and the screen grid with no pause. One clock
	// (seconds since it settled) drives the phase and both patterns' timing.
	GridClock += Dt;
	GridPhase = StgRules::BossGridPhaseAt(BossRow, GridClock);
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const FStgBulletRow* Long = Sys->Spec().GetBullet(TEXT("enemy_long"));
	const float Speed = Long ? Long->Speed_mps : 0.f;
	if (GridPhase == EStgGridPhase::Boss)
	{
		// Aimed rows (v1.4): BossGridMuzzles muzzles across the boss each fire BossGridLines rows of long
		// bullets, BossGridAngle apart and centered on the player's core. Every muzzle aims at the core, so
		// the lines from different muzzles converge and cross as they close in; re-aimed at every shot.
		FStgGridCannon Tick;   // all rows fire together: one shared timer, phase 0
		StgRules::GridShots(Tick, BossRow.BossGridInterval_s, GridClock, Dt, [&](float AgeS)
		{
			const TArray<float> Offsets = StgRules::BossGridOffsetsM(BossRow);
			const TArray<float> Angles = StgRules::BossGridRowAnglesDeg(BossRow);
			for (const float Offset : Offsets)
			{
				const FVector2D Muzzle = EdgeMuzzle(Offset);
				const float AimDeg = Player ? Stg::DegFromDir(Player->GetCorePos() - Muzzle) : FacingDeg;
				for (const float RowDeg : Angles)
				{
					const float Angle = AimDeg + RowDeg;
					Bullets.Fire(EStgBulletKind::EnemyLong, Muzzle + Stg::DirFromDeg(Angle) * (Speed * AgeS), Angle, Damage);
					++LongBulletsFired;
					++LongFiredBossGrid;
				}
			}
		});
	}
	else if (GridPhase == EStgGridPhase::Screen)
	{
		// Screen grid (option 2, v1.1, A24): side cannons just outside the view, fixed to the field so the
		// lines stay straight while the camera follows. Only lines near the current view fire (bullet
		// budget); each cannon sits where its line enters that box, so new lines never pop in on screen.
		const FStgPlayArea& Area = Sys->PlayArea();
		const float HalfLen = Long ? Long->Length_m * 0.5f : 0.f;
		const float Top = FMath::Min(Sys->SpawnForwardM(HalfLen), Area.CullTopM - HalfLen);
		const float Cam = Player ? Player->GetCameraLateralM() : 0.f;
		const float Half = Area.ViewHalfWidthM + C.ViewEdgeMarginM + 2.f * HalfLen;
		const float Left = FMath::Max(-Area.CullLateralM + 1.f, Cam - Half);
		const float Right = FMath::Min(Area.CullLateralM - 1.f, Cam + Half);
		for (const FStgGridCannon& Cannon : StgRules::ScreenGridCannons(BossRow, Speed, Top, Area.CullBottomM, Left, Right))
		{
			const FVector2D Dir = Stg::DirFromDeg(Cannon.AngleDeg);
			StgRules::GridShots(Cannon, BossRow.ScreenGridInterval_s, GridClock, Dt, [&](float AgeS)
			{
				Bullets.Fire(EStgBulletKind::EnemyLong, Cannon.PosM + Dir * (Speed * AgeS), Cannon.AngleDeg, Damage);
				++LongBulletsFired;
				++LongFiredScreenGrid;
			});
		}
	}
	if (BossRow.RandomRoundInterval_s > 0.f)
	{
		RandomRoundTimer -= Dt;
		if (RandomRoundTimer <= 0.f)
		{
			RandomRoundTimer += StgRules::BossRandomRoundInterval(BossRow, OwnDefeats);
			Bullets.Fire(EStgBulletKind::EnemyRound, EdgeMuzzle(Rng.FRandRange(-Radius, Radius)), FacingDeg, Damage);
		}
	}
}

void AStgEnemy::SyncRender(float Upm)
{
	SetActorLocationAndRotation(Stg::ToWorld(Pos, Upm), FRotator(0, FacingDeg, 0));
	const bool bBeam = LaserPhase == EStgLaserPhase::Charging || LaserPhase == EStgLaserPhase::Firing;
	BeamMesh->SetVisibility(bBeam && !bDead);
	if (bBeam)
	{
		FVector2D A, B;
		float HalfW;
		GetBeam(A, B, HalfW);
		const UStgSettings& S = UStgSettings::Get();
		StgVisuals::PlaceBeam(BeamMesh, A, B, HalfW * 2.f, S.BeamHeightM, Upm);
		BeamMesh->SetMaterial(0, LaserPhase == EStgLaserPhase::Charging ? TelegraphMaterial.Get() : LaserMaterial.Get());
	}
}
