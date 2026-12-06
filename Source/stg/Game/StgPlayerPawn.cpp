#include "Game/StgPlayerPawn.h"

#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/StgRules.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Core/StgVisuals.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Game/StgAudio.h"
#include "Game/StgBulletManager.h"
#include "Game/StgEnemy.h"
#include "Game/StgGameMode.h"

AStgPlayerPawn::AStgPlayerPawn()
{
	PrimaryActorTick.bCanEverTick = false; // stepped by AStgGameMode
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;
	HullMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Hull"));
	HullMesh->SetupAttachment(Root);
	CoreMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Core"));
	CoreMesh->SetupAttachment(Root);
	LaserMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Laser"));
	LaserMesh->SetupAttachment(Root);
	LaserMesh->SetUsingAbsoluteLocation(true);
	LaserMesh->SetUsingAbsoluteRotation(true);
	LaserMesh->SetUsingAbsoluteScale(true);
	LaserMesh->SetVisibility(false);
	for (UStaticMeshComponent* C : { HullMesh.Get(), CoreMesh.Get(), LaserMesh.Get() })
	{
		StgVisuals::MakeRenderOnly(C);
	}

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(Root);
	Camera->SetUsingAbsoluteLocation(true);
	Camera->SetUsingAbsoluteRotation(true);
	Camera->SetProjectionMode(ECameraProjectionMode::Orthographic);
	Camera->SetAutoCalculateOrthoPlanes(false);
	// No engine letterbox: the HUD paints opaque side panels, so it can draw in them too.
	Camera->SetConstraintAspectRatio(false);
	// The engine default (MaintainYFOV) would apply OrthoWidth to the vertical extent.
	Camera->bOverrideAspectRatioAxisConstraint = true;
	Camera->SetAspectRatioAxisConstraint(EAspectRatioAxisConstraint::AspectRatio_MaintainXFOV);
	// Yaw 0: +X up the screen, +Y to the right. Pitch and projection come from the camera rig (BeginPlay).
	Camera->SetWorldRotation(FRotator(-90.f, 0.f, 0.f));
}

void AStgPlayerPawn::BeginPlay()
{
	Super::BeginPlay();
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const UStgWorldConfig& C = Sys->Config();
	const UStgSettings& S = UStgSettings::Get();
	UnitsPerMeter = Sys->UnitsPerMeter();

	Level = 1;
	const FStgPlayerLevelRow* Row = Sys->Spec().GetPlayerLevel(Level);
	MaxHp = Hp = Row ? Row->MaxHp : 0.f;
	TrophyLevel = 1;
	BombLeft = C.bBombStartsReady ? 0.f : StgRules::BombCooldown(Sys->Spec(), Level);
	Pos = FVector2D(C.PlayerStartForwardM, 0.f);

	// Camera: the 8:9 battle window, placed by the camera rig (section 2; StgCamera.h). The ortho
	// width or the field of view follows the screen aspect; see SyncRender.
	const FStgCameraRig& Rig = Sys->CameraRig();
	Camera->SetProjectionMode(Rig.bPerspective ? ECameraProjectionMode::Perspective : ECameraProjectionMode::Orthographic);
	Camera->SetWorldRotation(FRotator(Rig.PitchDeg, 0.f, 0.f));
	Camera->SetOrthoWidth(C.WindowWidthM * UnitsPerMeter);
	Camera->SetFieldOfView(Rig.ViewportHFovDeg(C.WindowAspect));
	Camera->SetOrthoNearClipPlane(1.f);
	Camera->SetOrthoFarClipPlane(4.f * C.WindowHeightM * UnitsPerMeter);   // past the deepest background layer
	Camera->SetWorldLocation(Rig.Position(0.f) * UnitsPerMeter);

	CoreMesh->SetStaticMesh(StgVisuals::LoadMesh(S.SphereMesh));
	CoreMesh->SetMaterial(0, StgVisuals::MakeColorMaterial(this, S.CoreColor));
	CoreMesh->SetRelativeLocation(FVector(0, 0, S.CoreHeightM * UnitsPerMeter));
	CoreMesh->SetRelativeScale3D(StgVisuals::BasicShapeScale(FVector(C.PlayerCoreRadiusM * 2.f), UnitsPerMeter));
	LaserMesh->SetStaticMesh(StgVisuals::LoadMesh(S.BeamMesh));
	LaserMesh->SetMaterial(0, StgVisuals::MakeColorMaterial(this, S.PlayerLaserColor));

	ApplyLevelVisuals();
	SyncRender();
}

int32 AStgPlayerPawn::GetMaxLevel() const
{
	return UStgSpecSubsystem::Get(this)->Spec().GetMaxPlayerLevel();
}

int32 AStgPlayerPawn::GetXpToNext() const
{
	const FStgPlayerLevelRow* Row = UStgSpecSubsystem::Get(this)->Spec().GetPlayerLevel(Level);
	return Row ? Row->XpToNext : 0;
}

void AStgPlayerPawn::ApplyLevelVisuals()
{
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const FStgPlayerLevelRow* Row = Sys->Spec().GetPlayerLevel(Level);
	const int32 Form = Row ? Row->Form : 1;
	if (Form == AppliedForm) return;
	AppliedForm = Form;

	const UStgSettings& S = UStgSettings::Get();
	const UStgWorldConfig& C = Sys->Config();
	// v0.7: the ship grows by ShipScale per form (hull mesh, hull circle, muzzles). The core mesh is a
	// separate component and keeps PlayerCoreRadius. Only plan view (X, Y) scales: a thicker hull
	// would swallow the core, which floats CoreHeightM above the play plane.
	const float Scale = Row ? Row->ShipScale : 1.f;
	HullRadiusM = Row ? StgRules::PlayerHullRadius(*Row, C) : C.PlayerHullRadiusM;
	UStaticMesh* Mesh = S.PlayerFormMeshes.IsValidIndex(Form - 1) ? StgVisuals::LoadMesh(S.PlayerFormMeshes[Form - 1]) : nullptr;
	MuzzleForwardM = HullRadiusM;
	if (Mesh)
	{
		HullMesh->SetStaticMesh(Mesh);
		HullMesh->SetRelativeScale3D(FVector(Scale, Scale, 1.f));
		HullMesh->EmptyOverrideMaterials();
		if (const UStaticMeshSocket* Muzzle = Mesh->FindSocket(TEXT("SOCKET_Muzzle_01")))
		{
			MuzzleForwardM = Muzzle->RelativeLocation.X * Scale / UnitsPerMeter;
		}
	}
	else
	{
		// No art for this form yet: a disk the size of the hull circle.
		HullMesh->SetStaticMesh(StgVisuals::LoadMesh(S.PlaceholderHullMesh));
		HullMesh->SetRelativeScale3D(StgVisuals::BasicShapeScale(FVector(HullRadiusM * 2.f, HullRadiusM * 2.f, S.FlatThicknessM), UnitsPerMeter));
		HullMesh->SetMaterial(0, StgVisuals::MakeColorMaterial(this, FLinearColor(0.85f, 0.85f, 0.9f)));
	}
}

void AStgPlayerPawn::Step(float Dt, AStgGameMode& Game)
{
	if (!IsAlive()) return;
	InvulnLeft = FMath::Max(0.f, InvulnLeft - Dt);
	BlinkClock += Dt;
	Move(Dt, Game);
	StepLaser(Dt, Game);
	StepGun(Dt, Game);
	StepBomb(Dt, Game);
	Input.bBomb = false;
}

void AStgPlayerPawn::Move(float Dt, AStgGameMode& Game)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	FVector2D Dir = Input.bHasTarget ? StgRules::MoveTowardInput(Pos, Input.TargetM, C.PlayerMoveSpeedMps * Dt) : Input.Move;
	if (Dir.SizeSquared() > 1.f) Dir.Normalize();
	Pos += Dir * (C.PlayerMoveSpeedMps * Dt);
	if (KnockbackLeft > 0.f)
	{
		Pos += KnockbackVel * Dt;
		KnockbackLeft -= Dt;
	}

	// Hull vs enemy hull: block and knock back (A4); no damage.
	for (const AStgEnemy* E : Game.GetEnemies())
	{
		if (!E || !E->IsAlive()) continue;
		const FVector2D D = Pos - E->GetPos();
		const float MinDist = HullRadiusM + E->GetRadius();
		if (D.SizeSquared() < MinDist * MinDist)
		{
			const FVector2D N = D.IsNearlyZero() ? FVector2D(-1, 0) : D.GetSafeNormal();
			Pos = E->GetPos() + N * MinDist;
			KnockbackVel = N * C.PlayerKnockbackSpeedMps;
			KnockbackLeft = C.PlayerKnockbackSeconds;
		}
	}

	Pos.X = FMath::Clamp(Pos.X, -C.PlayerMoveLimitForwardM, C.PlayerMoveLimitForwardM);
	Pos.Y = FMath::Clamp(Pos.Y, -C.PlayerMoveLimitLateralM, C.PlayerMoveLimitLateralM);
	CameraLateral = FMath::Clamp(Pos.Y * C.CameraFollowRatio, -C.CameraMaxLateralOffsetM, C.CameraMaxLateralOffsetM);
}

void AStgPlayerPawn::DebugSetPosition(const FVector2D& PosM)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	Pos.X = FMath::Clamp(PosM.X, -C.PlayerMoveLimitForwardM, C.PlayerMoveLimitForwardM);
	Pos.Y = FMath::Clamp(PosM.Y, -C.PlayerMoveLimitLateralM, C.PlayerMoveLimitLateralM);
	CameraLateral = FMath::Clamp(Pos.Y * C.CameraFollowRatio, -C.CameraMaxLateralOffsetM, C.CameraMaxLateralOffsetM);
}

void AStgPlayerPawn::StepGun(float Dt, AStgGameMode& Game)
{
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const UStgWorldConfig& C = Sys->Config();
	GunCooldown -= Dt;
	if (!Input.bFire || LaserState == EStgPlayerLaser::Firing) // A21
	{
		GunCooldown = FMath::Max(0.f, GunCooldown);   // releasing the trigger never banks shots
		return;
	}
	if (GunCooldown > KINDA_SMALL_NUMBER) return;

	const FStgPlayerLevelRow* Row = Sys->Spec().GetPlayerLevel(Level);
	if (!Row) return;
	// Keep the leftover fraction of a frame so the rate is exactly PlayerFireRateHz at any frame rate
	// (at most one volley per frame).
	GunCooldown = FMath::Max(0.f, GunCooldown + 1.f / C.PlayerFireRateHz);
	for (const FStgLane& Lane : StgRules::PlayerLanes(*Row, C.PlayerLaneSpacingM))
	{
		Game.GetBullets()->Fire(EStgBulletKind::Player, Pos + FVector2D(MuzzleForwardM, Lane.LateralM), Lane.AngleDeg, Row->BulletDamage);
	}
	UStgAudio::Play(this, EStgSfx::Shoot);   // one sound per volley, not per bullet
}

void AStgPlayerPawn::GetLaserBeam(FVector2D& OutA, FVector2D& OutB, float& OutHalfWidth) const
{
	const FStgPlayerLevelRow* Row = UStgSpecSubsystem::Get(this)->Spec().GetPlayerLevel(Level);
	OutA = Pos + FVector2D(MuzzleForwardM, 0.f);
	OutB = OutA + FVector2D(LaserLengthM, 0.f);
	OutHalfWidth = Row ? Row->LaserWidthM * 0.5f : 0.f;
}

void AStgPlayerPawn::StepLaser(float Dt, AStgGameMode& Game)
{
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const UStgWorldConfig& C = Sys->Config();
	auto StartFiring = [&]()
	{
		LaserState = EStgPlayerLaser::Firing;
		LaserFireLeft = LaserCharge;   // fires for as long as it was charged
		LaserLengthM = 0.f;
		LaserTickAccum = 0.f;
	};

	switch (LaserState)
	{
	case EStgPlayerLaser::Idle:
		if (Input.bCharge)
		{
			LaserState = EStgPlayerLaser::Charging;
			LaserCharge = 0.f;
		}
		break;
	case EStgPlayerLaser::Charging:
		if (Input.bCharge)
		{
			LaserCharge = FMath::Min(LaserCharge + Dt, C.LaserChargeMaxSeconds);
			if (LaserCharge >= C.LaserChargeMaxSeconds) StartFiring(); // auto-fire at full charge
		}
		else if (LaserCharge > 0.f)
		{
			StartFiring();
		}
		else
		{
			LaserState = EStgPlayerLaser::Idle;
		}
		break;
	case EStgPlayerLaser::Firing:
	{
		// Cannot charge while firing: input is ignored until the beam ends.
		LaserFireLeft -= Dt;
		FVector2D A, B;
		float HalfW;
		GetLaserBeam(A, B, HalfW);
		LaserLengthM = FMath::Min(LaserLengthM + C.LaserExtendSpeedMps * Dt, FMath::Max(0.f, UStgSpecSubsystem::Get(this)->PlayArea().CullTopM - A.X));
		GetLaserBeam(A, B, HalfW);
		Game.GetBullets()->ClearEnemyBulletsInBeam(A, B, HalfW); // destroys bullets, not enemy lasers
		LaserTickAccum += Dt;
		const FStgPlayerLevelRow* Row = Sys->Spec().GetPlayerLevel(Level);
		while (Row && LaserTickAccum >= C.LaserTickSeconds)
		{
			LaserTickAccum -= C.LaserTickSeconds;
			Game.DamageEnemiesInBeam(A, B, HalfW, Row->LaserTickDamage); // pierces
		}
		if (LaserFireLeft <= 0.f)
		{
			LaserState = EStgPlayerLaser::Idle;
			LaserCharge = 0.f;
			LaserLengthM = 0.f;
		}
		break;
	}
	}
}

void AStgPlayerPawn::StepBomb(float Dt, AStgGameMode& Game)
{
	const UStgSpecData& Spec = UStgSpecSubsystem::Get(this)->Spec();
	BombLeft = FMath::Max(0.f, BombLeft - Dt);
	if (Input.bBomb && BombLeft <= 0.f)
	{
		const FStgPlayerLevelRow* Row = Spec.GetPlayerLevel(Level);
		Game.DetonateBomb(Row ? Row->BombDamage : 0);
		BombLeft = StgRules::BombCooldown(Spec, Level);
	}
}

float AStgPlayerPawn::GetLaserBar01() const
{
	const float Max = UStgSpecSubsystem::Get(this)->Config().LaserChargeMaxSeconds;
	if (Max <= 0.f) return 0.f;
	switch (LaserState)
	{
	case EStgPlayerLaser::Charging: return LaserCharge / Max;
	case EStgPlayerLaser::Firing: return FMath::Max(0.f, LaserFireLeft) / Max;
	default: return 0.f;
	}
}

float AStgPlayerPawn::GetBombCooldown01() const
{
	const float Cooldown = StgRules::BombCooldown(UStgSpecSubsystem::Get(this)->Spec(), Level);
	return Cooldown > 0.f ? FMath::Clamp(1.f - BombLeft / Cooldown, 0.f, 1.f) : 1.f;
}

void AStgPlayerPawn::TakeCoreDamage(float Damage)
{
	if (!IsAlive() || bGodMode) return;
	Hp = FMath::Max(0.f, Hp - Damage);
	if (!IsAlive())
	{
		if (AStgGameMode* GM = GetWorld()->GetAuthGameMode<AStgGameMode>())
		{
			GM->HandlePlayerDeath();
		}
	}
}

void AStgPlayerPawn::OnCoreHitByBullet(float Damage)
{
	if (IsInvulnerable()) return;
	UStgAudio::Play(this, EStgSfx::PlayerHit);
	TakeCoreDamage(Damage);
	ChangeTrophyLevel(-1);
	InvulnLeft = UStgSpecSubsystem::Get(this)->Config().PlayerInvulnSeconds;
}

void AStgPlayerPawn::OnCoreHitByLaser(float Damage)
{
	TakeCoreDamage(Damage); // laser ticks ignore the bullet invulnerability (spec 3)
}

void AStgPlayerPawn::ChangeTrophyLevel(int32 Delta)
{
	TrophyLevel = StgRules::ClampTrophyLevel(UStgSpecSubsystem::Get(this)->Config(), TrophyLevel + Delta);
}

void AStgPlayerPawn::AddXp(int32 Gain)
{
	const FStgXpResult R = StgRules::AddXp(UStgSpecSubsystem::Get(this)->Spec(), Level, Xp, Gain);
	Xp = R.Xp;
	if (R.LevelsGained > 0)
	{
		Level = R.Level;
		MaxHp += R.MaxHpGain;
		Hp = FMath::Min(MaxHp, Hp + R.MaxHpGain); // A5: heal by the max-HP increase
		ApplyLevelVisuals();
	}
}

void AStgPlayerPawn::CollectPickup(EStgPickupKind Kind)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const int32 Mult = StgRules::TrophyMultiplier(TrophyLevel);
	switch (Kind)
	{
	case EStgPickupKind::BlueOrb:
		UStgAudio::Play(this, EStgSfx::Orb);
		AddXp(C.BlueOrbXp * Mult);
		break;
	case EStgPickupKind::YellowOrb:
		UStgAudio::Play(this, EStgSfx::Orb);   // same chime as blue
		AddXp(C.YellowOrbXp * Mult);
		Hp = FMath::Min(MaxHp, Hp + C.YellowOrbHp * Mult);
		break;
	case EStgPickupKind::Trophy:
		UStgAudio::Play(this, EStgSfx::Trophy);
		ChangeTrophyLevel(+1);
		break;
	}
}

void AStgPlayerPawn::DebugSetLevel(int32 NewLevel)
{
	const UStgSpecData& Spec = UStgSpecSubsystem::Get(this)->Spec();
	Level = FMath::Clamp(NewLevel, 1, Spec.GetMaxPlayerLevel());
	Xp = 0;
	if (const FStgPlayerLevelRow* Row = Spec.GetPlayerLevel(Level))
	{
		MaxHp = Hp = Row->MaxHp;
	}
	ApplyLevelVisuals();
}

void AStgPlayerPawn::SyncRender()
{
	const UStgSettings& S = UStgSettings::Get();
	SetActorLocationAndRotation(Stg::ToWorld(Pos, UnitsPerMeter), FRotator::ZeroRotator);
	// No vertical scroll; the camera only follows sideways.
	const FStgCameraRig& Rig = UStgSpecSubsystem::Get(this)->CameraRig();
	Camera->SetWorldLocation(Rig.Position(CameraLateral) * UnitsPerMeter);
	// Keep the battle window exactly WindowHeight tall: the visible width is whatever the screen
	// aspect gives; the HUD covers everything outside the WindowWidth-wide center.
	if (GEngine && GEngine->GameViewport)
	{
		FVector2D Size;
		GEngine->GameViewport->GetViewportSize(Size);
		if (Size.Y > 0.f)
		{
			const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
			Camera->SetOrthoWidth(FMath::Max(C.WindowWidthM, C.WindowHeightM * Size.X / Size.Y) * UnitsPerMeter);
			Camera->SetFieldOfView(Rig.ViewportHFovDeg(Size.X / Size.Y));
		}
	}

	// Core blinks (visual only; it is always hittable). The hull flickers while invulnerable.
	CoreMesh->SetVisibility(FMath::Frac(BlinkClock * S.CoreBlinkHz) < 0.5f);
	HullMesh->SetVisibility(InvulnLeft <= 0.f || FMath::Frac(BlinkClock * S.CoreBlinkHz * 4.f) < 0.5f);

	const bool bBeam = LaserState == EStgPlayerLaser::Firing && LaserLengthM > 0.f;
	LaserMesh->SetVisibility(bBeam);
	if (bBeam)
	{
		FVector2D A, B;
		float HalfW;
		GetLaserBeam(A, B, HalfW);
		StgVisuals::PlaceBeam(LaserMesh, A, B, HalfW * 2.f, S.BeamHeightM, UnitsPerMeter);
	}
}
