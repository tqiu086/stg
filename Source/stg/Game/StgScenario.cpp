#include "Game/StgScenario.h"

#include "Components/StaticMeshComponent.h"
#include "Core/StgCamera.h"
#include "Core/StgRules.h"
#include "Core/StgSpecSubsystem.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Core/StgSettings.h"
#include "Game/StgBackgroundScroller.h"
#include "Game/StgAudio.h"
#include "Misc/CommandLine.h"
#include "Sound/SoundBase.h"
#include "Game/StgBulletManager.h"
#include "Game/StgEnemy.h"
#include "Game/StgGameMode.h"
#include "Game/StgPickupManager.h"
#include "Game/StgPlayerController.h"
#include "HAL/FileManager.h"
#include "Misc/Paths.h"
#include "RenderTimer.h"
#include "DynamicRHI.h"
#include "UnrealClient.h"

DEFINE_LOG_CATEGORY_STATIC(LogStgScenario, Display, All);
#define SCN(Fmt, ...) UE_LOG(LogStgScenario, Display, TEXT("SCN: " Fmt), ##__VA_ARGS__)

namespace
{
	const UStgWorldConfig& Cfg(const UObject* O) { return UStgSpecSubsystem::Get(O)->Config(); }
	const UStgSpecData& Spec(const UObject* O) { return UStgSpecSubsystem::Get(O)->Spec(); }
	FString V2(const FVector2D& V) { return FString::Printf(TEXT("(%.1f, %.1f)"), V.X, V.Y); }
}

AStgPlayerPawn* UStgScenarioRunner::Pawn() const
{
	return Game.IsValid() ? Game->GetPlayer() : nullptr;
}

void UStgScenarioRunner::Check(const FString& Label, bool bOk, const FString& Detail)
{
	(bOk ? Passed : Failed)++;
	SCN("[%s] %s: %s", bOk ? TEXT("PASS") : TEXT("FAIL"), *Label, *Detail);
}

void UStgScenarioRunner::Shot(const FString& Name)
{
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("StgShots") / (Name + TEXT(".png")));
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FScreenshotRequest::RequestScreenshot(Path, true, false);
	SCN("screenshot %s", *Path);
}

void UStgScenarioRunner::Finish()
{
	SCN("RESULT %s: %d passed, %d failed", *ScenarioName, Passed, Failed);
	FPlatformMisc::RequestExit(false, TEXT("StgScenario"));
}

void UStgScenarioRunner::Start(AStgGameMode* InGame, const FString& Name)
{
	Game = InGame;
	ScenarioName = Name;
	InGame->bAutopilot = true;
	if (Name == TEXT("A")) BuildA();
	else if (Name == TEXT("B")) BuildB();
	else if (Name == TEXT("C")) BuildC();
	else if (Name == TEXT("D")) BuildD();
	else if (Name == TEXT("E")) BuildE();
	else if (Name == TEXT("F")) BuildF();
	else if (Name == TEXT("G")) BuildG();
	else if (Name == TEXT("BG")) BuildBG();
	else if (Name == TEXT("PERF")) BuildPERF();
	else if (Name == TEXT("MOUSE")) BuildMOUSE();
	else if (Name == TEXT("SHOW")) BuildSHOW();
	else if (Name == TEXT("CAM")) BuildCAM();
	else if (Name == TEXT("BAL")) BuildBAL();
	else if (Name == TEXT("SND")) BuildSND();
	else SCN("unknown scenario %s", *Name);
	Then(0.5f, [this]() { Finish(); });
	SCN("scenario %s: %d steps", *Name, Steps.Num());
}

void UStgScenarioRunner::Tick(float Dt)
{
	TotalClock += Dt;
	if (AStgPlayerPawn* P = Pawn())
	{
		P->SetInput(Input);
		Input.bBomb = false;
	}
	if (Monitor) Monitor(Dt);
	if (!Steps.IsValidIndex(Index)) return;

	StepClock += Dt;
	FStep& S = Steps[Index];
	if (StepClock < S.Wait) return;
	if (S.Until && !S.Until() && StepClock < S.Wait + S.Timeout) return;
	if (S.Until && !S.Until())
	{
		Check(TEXT("wait condition"), false, FString::Printf(TEXT("timed out after %.1f s at step %d"), S.Timeout, Index));
	}
	// Move the action out: it may queue more steps, which can reallocate Steps.
	TFunction<void()> Do = MoveTemp(S.Do);
	StepClock = 0.f;
	++Index;
	InsertAt = Index;
	if (Do) Do();
	InsertAt = INDEX_NONE;
}

// ---------------------------------------------------------------- A: pawn, camera, limits
void UStgScenarioRunner::BuildA()
{
	Game->bWavesEnabled = false;
	Then(0.5f, [this]()
	{
		const UStgWorldConfig& C = Cfg(this);
		Check(TEXT("spawn position (A17)"), Pawn()->GetCorePos().Equals(FVector2D(C.PlayerStartForwardM, 0.f), 0.01f), V2(Pawn()->GetCorePos()));
		Shot(TEXT("A1_start"));
		Input.Move = FVector2D(1.f, 1.f);   // up and right
	});
	Then(3.2f, [this]()
	{
		const UStgWorldConfig& C = Cfg(this);
		const FVector2D P = Pawn()->GetCorePos();
		Check(TEXT("lateral limit +"), FMath::IsNearlyEqual(P.Y, C.PlayerMoveLimitLateralM, 0.01f), V2(P));
		Check(TEXT("forward limit +"), FMath::IsNearlyEqual(P.X, C.PlayerMoveLimitForwardM, 0.01f), V2(P));
		const float Expected = FMath::Min(P.Y * C.CameraFollowRatio, C.CameraMaxLateralOffsetM);
		Check(TEXT("camera follow ratio + clamp"), FMath::IsNearlyEqual(Pawn()->GetCameraLateralM(), Expected, 0.01f),
			FString::Printf(TEXT("camera %.2f m, expected %.2f"), Pawn()->GetCameraLateralM(), Expected));
		Shot(TEXT("A2_top_right_limit"));
		Input.Move = FVector2D(-1.f, -1.f);
	});
	Then(4.5f, [this]()
	{
		const UStgWorldConfig& C = Cfg(this);
		const FVector2D P = Pawn()->GetCorePos();
		Check(TEXT("lateral limit -"), FMath::IsNearlyEqual(P.Y, -C.PlayerMoveLimitLateralM, 0.01f), V2(P));
		Check(TEXT("forward limit -"), FMath::IsNearlyEqual(P.X, -C.PlayerMoveLimitForwardM, 0.01f), V2(P));
		Check(TEXT("camera clamp -"), FMath::IsNearlyEqual(Pawn()->GetCameraLateralM(), -C.CameraMaxLateralOffsetM, 0.01f),
			FString::Printf(TEXT("%.2f m"), Pawn()->GetCameraLateralM()));
		Shot(TEXT("A3_bottom_left_limit"));
		Input.Move = FVector2D(0.f, 1.f);
	});
	Then(1.4f, [this]()
	{
		Input.Move = FVector2D::ZeroVector;
		Shot(TEXT("A4_moving_right"));
	});
}

// ---------------------------------------------------------------- B: machine-gun lanes
void UStgScenarioRunner::BuildB()
{
	Game->bWavesEnabled = false;
	Then(0.3f, [this]() { Pawn()->SetGodMode(true); Pawn()->DebugSetPosition(FVector2D(-380.f, 0.f)); });
	for (int32 Level : { 1, 3, 6, 9, 12, 15 })
	{
		Then(0.3f, [this, Level]()
		{
			Input.bFire = false;
			Game->GetBullets()->ClearAll();
			Pawn()->DebugSetLevel(Level);
		});
		Then(0.3f, [this]() { Input.bFire = true; });
		Then(0.05f, [this, Level]()
		{
			const FStgPlayerLevelRow* Row = Spec(this).GetPlayerLevel(Level);
			const TArray<FStgLane> Lanes = StgRules::PlayerLanes(*Row, Cfg(this).PlayerLaneSpacingM);
			const int32 Expected = Row->VerticalLanes + 2 * Row->SideLanesPerSide;
			const int32 Fired = Game->GetBullets()->Num(EStgBulletKind::Player);
			int32 Angled = 0;
			for (const FStgLane& L : Lanes) Angled += FMath::Abs(L.AngleDeg) > 0.f ? 1 : 0;
			Check(FString::Printf(TEXT("L%d lanes"), Level), Fired == Expected && Lanes.Num() == Expected,
				FString::Printf(TEXT("one volley = %d bullets, csv %d vertical + %d per side at %g deg -> %d (angled %d)"),
					Fired, Row->VerticalLanes, Row->SideLanesPerSide, Row->SideAngleDeg, Expected, Angled));
		});
		Then(0.55f, [this, Level]() { Shot(FString::Printf(TEXT("B_lanes_L%02d"), Level)); });
	}
}

// ---------------------------------------------------------------- C: enemies, seating, damage, game over
void UStgScenarioRunner::BuildC()
{
	Game->bWavesEnabled = false;
	auto CheckSeats = [this](const TCHAR* Label)
	{
		const UStgWorldConfig& C = Cfg(this);
		const TArray<AStgEnemy*>& E = Game->GetEnemies();
		float MinGap = TNumericLimits<float>::Max();
		bool bInZone = true;
		for (int32 I = 0; I < E.Num(); ++I)
		{
			const FVector2D P = E[I]->GetPos();
			bInZone &= P.X >= C.EnemySeatForwardMinM - 0.01f && P.X <= C.EnemySeatForwardMaxM + 0.01f && FMath::Abs(P.Y) <= C.EnemySeatLateralHalfM + 0.01f;
			for (int32 J = I + 1; J < E.Num(); ++J)
			{
				MinGap = FMath::Min(MinGap, FVector2D::Distance(P, E[J]->GetPos()) - E[I]->GetRadius() - E[J]->GetRadius());
			}
		}
		bool bSeated = true;
		for (AStgEnemy* X : E) bSeated &= X->IsSeated();
		Check(FString::Printf(TEXT("%s seated"), Label), bSeated && E.Num() > 0, FString::Printf(TEXT("%d enemies"), E.Num()));
		Check(FString::Printf(TEXT("%s seats in zone"), Label), bInZone, TEXT("forward 100..380, lateral +/-400"));
		Check(FString::Printf(TEXT("%s hull gap >= %g m"), Label, C.EnemySeatMinGapM), MinGap >= C.EnemySeatMinGapM - 0.01f,
			FString::Printf(TEXT("min gap %.1f m"), MinGap));
	};

	Then(0.3f, [this]() { Pawn()->SetGodMode(true); Pawn()->DebugSetPosition(FVector2D(-300.f, 0.f)); Game->DebugStartWave(3); });
	// A26: enemies flying to their seat cannot be hit: a player bullet aimed at each one and a laser
	// beam over the whole field leave them untouched and drop no orbs.
	Then(0.5f, [this]()
	{
		int32 Entering = 0;
		for (AStgEnemy* E : Game->GetEnemies())
		{
			if (E->IsSeated()) continue;
			++Entering;
			Game->GetBullets()->Fire(EStgBulletKind::Player, E->GetPos() - FVector2D(E->GetRadius() + 5.f, 0.f), 0.f, 1.0e6f);
		}
		Game->DamageEnemiesInBeam(FVector2D(-450.f, 0.f), FVector2D(3000.f, 0.f), 3000.f, 1.0e6f);
		Check(TEXT("enemies still entering"), Entering > 0 && Entering == Game->GetEnemies().Num(), FString::Printf(TEXT("%d of %d"), Entering, Game->GetEnemies().Num()));
	});
	Then(0.1f, [this]()
	{
		int32 Hurt = 0;
		for (AStgEnemy* E : Game->GetEnemies()) Hurt += E->GetHp() < E->GetMaxHp() ? 1 : 0;
		const int32 Orbs = Game->GetPickups()->NumOfKind(EStgPickupKind::BlueOrb) + Game->GetPickups()->NumOfKind(EStgPickupKind::YellowOrb);
		Check(TEXT("entering enemies cannot be hit (A26)"), Hurt == 0 && Orbs == 0 && Game->GetEnemies().Num() > 0,
			FString::Printf(TEXT("%d of %d damaged, %d orbs"), Hurt, Game->GetEnemies().Num(), Orbs));
	});
	Then(3.9f, [this, CheckSeats]() { CheckSeats(TEXT("wave 3")); Shot(TEXT("C1_wave3")); });
	Then(0.1f, [this]() { Game->DebugStartWave(9); });
	// Enemies spawn above the camera view (section 2), so how long they need to arrive depends on the
	// camera: wait until all are seated and facing the player (fails below if they never are).
	WaitUntil([this]()
	{
		for (AStgEnemy* E : Game->GetEnemies())
		{
			const float Want = Stg::DegFromDir(Pawn()->GetCorePos() - E->GetPos());
			if (!E->IsSeated() || FMath::Abs(FMath::FindDeltaAngleDegrees(E->GetFacingDeg(), Want)) >= 5.f) return false;
		}
		return Game->GetEnemies().Num() > 0;
	}, 10.f, [this, CheckSeats]()
	{
		CheckSeats(TEXT("wave 9"));
		// Turning toward the player: every seated enemy should be facing roughly at the core by now.
		int32 Facing = 0;
		for (AStgEnemy* E : Game->GetEnemies())
		{
			const float Want = Stg::DegFromDir(Pawn()->GetCorePos() - E->GetPos());
			Facing += FMath::Abs(FMath::FindDeltaAngleDegrees(E->GetFacingDeg(), Want)) < 5.f ? 1 : 0;
		}
		Check(TEXT("enemies turned toward the player"), Facing == Game->GetEnemies().Num(), FString::Printf(TEXT("%d/%d within 5 deg"), Facing, Game->GetEnemies().Num()));
		// The hull art must face the same way: its front socket should lie ahead of the center.
		int32 ArtOk = 0, ArtTotal = 0;
		for (AStgEnemy* E : Game->GetEnemies())
		{
			UStaticMeshComponent* Hull = E->FindComponentByClass<UStaticMeshComponent>();
			const TArray<FName> Names = Hull ? Hull->GetAllSocketNames() : TArray<FName>();
			if (Names.Num() == 0) continue;
			FVector Sum = FVector::ZeroVector;
			for (const FName& N : Names) Sum += Hull->GetSocketLocation(N);
			const FVector2D Front = FVector2D(Sum / Names.Num()) / UStgSpecSubsystem::Get(this)->UnitsPerMeter() - E->GetPos();
			const float Dot = FVector2D::DotProduct(Front.GetSafeNormal(), Stg::DirFromDeg(E->GetFacingDeg()));
			++ArtTotal;
			ArtOk += Dot > 0.5f ? 1 : 0;
			SCN("%s facing %.0f, actor yaw %.0f, hull yaw %.0f, sockets-ahead dot %.2f", *E->GetTypeId().ToString(), E->GetFacingDeg(),
				E->GetActorRotation().Yaw, Hull->GetComponentRotation().Yaw, Dot);
		}
		Check(TEXT("hull art faces the facing direction"), ArtOk == ArtTotal, FString::Printf(TEXT("%d/%d"), ArtOk, ArtTotal));
		Shot(TEXT("C2_wave9"));
	});

	// Core-only damage and 1 s invulnerability: medium + large only (no laser), god off.
	Then(0.1f, [this]()
	{
		Game->DebugStartWave(4);
		Pawn()->SetGodMode(false);
		Pawn()->DebugSetLevel(15);
		TSharedRef<TArray<float>> HitTimes = MakeShared<TArray<float>>();
		TSharedRef<float> LastHp = MakeShared<float>(Pawn()->GetHp());
		Monitor = [this, HitTimes, LastHp](float)
		{
			if (!Pawn()) return;
			if (Pawn()->GetHp() < *LastHp - 0.001f) HitTimes->Add(TotalClock);
			*LastHp = Pawn()->GetHp();
		};
		// Enemy bullets are slow (v0.5: /2.5): wait for two hits rather than a fixed time.
		WaitUntil([HitTimes]() { return HitTimes->Num() >= 2; }, 30.f, [this, HitTimes]()
		{
			float MinInterval = TNumericLimits<float>::Max();
			for (int32 I = 1; I < HitTimes->Num(); ++I) MinInterval = FMath::Min(MinInterval, (*HitTimes)[I] - (*HitTimes)[I - 1]);
			const float Invuln = Cfg(this).PlayerInvulnSeconds;
			Check(TEXT("core was hit"), HitTimes->Num() >= 2, FString::Printf(TEXT("%d hits"), HitTimes->Num()));
			Check(TEXT("hits at least invuln apart"), HitTimes->Num() < 2 || MinInterval >= Invuln - 0.02f,
				FString::Printf(TEXT("min interval %.2f s (invuln %.2f s)"), MinInterval, Invuln));
			Monitor = nullptr;
			Pawn()->DebugSetHp(1.f);
		});
		WaitUntil([this]() { return Game->IsGameOver(); }, 20.f, [this]()
		{
			Check(TEXT("HP 0 -> game over"), Game->IsGameOver() && Pawn()->GetHp() <= 0.f, FString::Printf(TEXT("HP %.0f"), Pawn()->GetHp()));
		});
		Then(0.5f, [this]() { Shot(TEXT("C3_gameover")); });
	});
}

// ---------------------------------------------------------------- D: orbs, XP, level, trophies
void UStgScenarioRunner::BuildD()
{
	Game->bWavesEnabled = false;
	Then(0.3f, [this]() { Pawn()->SetGodMode(true); Pawn()->DebugSetPosition(FVector2D(-250.f, 0.f)); Game->DebugStartWave(2); });
	Then(4.5f, [this]() { Input.bFire = true; });
	Then(2.0f, [this]()
	{
		Check(TEXT("bullet hits drop blue orbs"), Game->GetPickups()->NumOfKind(EStgPickupKind::BlueOrb) > 0 || Pawn()->GetXp() > 0,
			FString::Printf(TEXT("%d blue orbs falling, XP %d"), Game->GetPickups()->NumOfKind(EStgPickupKind::BlueOrb), Pawn()->GetXp()));
		Shot(TEXT("D1_blue_orbs"));
		Input.bFire = false;
	});
	// Yellow: core within the pickup magnet range of an enemy hull edge.
	Then(1.0f, [this]()
	{
		AStgEnemy* Target = nullptr;
		for (AStgEnemy* E : Game->GetEnemies()) if (!Target || E->GetPos().X < Target->GetPos().X) Target = E;
		if (!Target) { Check(TEXT("yellow target"), false, TEXT("no enemy")); return; }
		// Hulls block each other, so the closest the core gets to the enemy hull edge is the
		// player's hull radius; yellow needs <= PickupMagnetRadius. Stand just outside the hull contact.
		const UStgWorldConfig& C = Cfg(this);
		const float EdgeDist = FMath::Min(Pawn()->GetHullRadiusM() + 0.5f, C.PickupMagnetRadiusM);
		Game->GetPickups()->ClearAll();
		Pawn()->DebugSetPosition(Target->GetPos() - FVector2D(Target->GetRadius() + EdgeDist, 0.f));
		Pawn()->DebugSetHp(Pawn()->GetMaxHp() * 0.5f);
		Input.bFire = true;
		SCN("yellow test: core %s, enemy %s r=%.0f", *V2(Pawn()->GetCorePos()), *V2(Target->GetPos()), Target->GetRadius());
	});
	Then(0.35f, [this]()
	{
		Shot(TEXT("D2_yellow_orbs"));
	});
	Then(0.4f, [this]()
	{
		Input.bFire = false;
		Check(TEXT("yellow orbs heal"), Pawn()->GetHp() > Pawn()->GetMaxHp() * 0.5f, FString::Printf(TEXT("HP %.0f / %.0f"), Pawn()->GetHp(), Pawn()->GetMaxHp()));
		Pawn()->DebugSetPosition(FVector2D(-250.f, 0.f));
	});
	// Level-up: exactly XpToNext -> +1 level, +max HP, heal the same amount (A5).
	Then(0.3f, [this]()
	{
		Pawn()->DebugSetLevel(1);
		Pawn()->DebugSetHp(60.f);
		const FStgPlayerLevelRow* L1 = Spec(this).GetPlayerLevel(1);
		const FStgPlayerLevelRow* L2 = Spec(this).GetPlayerLevel(2);
		Pawn()->AddXp(L1->XpToNext);
		Check(TEXT("level-up at XpToNext"), Pawn()->GetPlayerLevel() == 2 && Pawn()->GetXp() == 0, FString::Printf(TEXT("level %d xp %d"), Pawn()->GetPlayerLevel(), Pawn()->GetXp()));
		Check(TEXT("max HP and heal (A5)"), Pawn()->GetMaxHp() == L2->MaxHp && FMath::IsNearlyEqual(Pawn()->GetHp(), 60.f + (L2->MaxHp - L1->MaxHp)),
			FString::Printf(TEXT("HP %.0f / %.0f"), Pawn()->GetHp(), Pawn()->GetMaxHp()));
	});
	// Trophy pickup, multiplier, and a missed trophy.
	Then(0.2f, [this]()
	{
		Pawn()->DebugSetTrophyLevel(1);
		Game->GetPickups()->ClearAll();
		Game->GetPickups()->Spawn(EStgPickupKind::Trophy, Pawn()->GetCorePos() + FVector2D(5.f, 0.f), 1);
	});
	Then(0.2f, [this]()
	{
		Check(TEXT("trophy pickup +1"), Pawn()->GetTrophyLevel() == 2, FString::Printf(TEXT("trophy level %d"), Pawn()->GetTrophyLevel()));
		Game->GetPickups()->ClearAll();
		const int32 Xp0 = Pawn()->GetXp();
		Game->GetPickups()->Spawn(EStgPickupKind::BlueOrb, Pawn()->GetCorePos() + FVector2D(5.f, 0.f));
		Then(0.2f, [this, Xp0]()
		{
			const int32 Expected = Cfg(this).BlueOrbXp * StgRules::TrophyMultiplier(Pawn()->GetTrophyLevel());
			Check(TEXT("orb XP x trophy level"), Pawn()->GetXp() - Xp0 == Expected, FString::Printf(TEXT("+%d XP at trophy %d"), Pawn()->GetXp() - Xp0, Pawn()->GetTrophyLevel()));
			// Missed trophy: spawned away from the player near the bottom of the window.
			Game->GetPickups()->Spawn(EStgPickupKind::Trophy, FVector2D(-Cfg(this).WindowHeightM * 0.5f + 10.f, Pawn()->GetCorePos().Y + 200.f), 2);
		});
		Then(0.6f, [this]()
		{
			Check(TEXT("missed trophy -1"), Pawn()->GetTrophyLevel() == 1, FString::Printf(TEXT("trophy level %d"), Pawn()->GetTrophyLevel()));
		});
	});
	// Trophy drops on kill: kill a wave of droppers and count.
	Then(0.2f, [this]()
	{
		Pawn()->DebugSetTrophyLevel(3);
		Game->DebugStartWave(7);
	});
	Then(4.5f, [this]()
	{
		const int32 Before = Game->GetPickups()->NumOfKind(EStgPickupKind::Trophy);
		int32 Droppers = 0;
		for (AStgEnemy* E : Game->GetEnemies()) Droppers += E->CanDropTrophy() ? 1 : 0;
		Game->DebugKillAllEnemies();
		const int32 Dropped = Game->GetPickups()->NumOfKind(EStgPickupKind::Trophy) - Before;
		SCN("trophy roll on kill: %d droppers, %d trophies (chance %.2f, form %d)", Droppers, Dropped, Cfg(this).TrophyDropChance,
			StgRules::TrophyFormForLevel(Cfg(this), Pawn()->GetTrophyLevel()));
		Check(TEXT("trophies only from droppers"), Dropped <= Droppers, FString::Printf(TEXT("%d <= %d"), Dropped, Droppers));
		// One trophy of every form in a row, for the screenshot.
		const int32 Forms = Cfg(this).TrophyFormMax;
		for (int32 Form = 1; Form <= Forms; ++Form)
		{
			Game->GetPickups()->Spawn(EStgPickupKind::Trophy, FVector2D(0.f, (Form - (Forms + 1) * 0.5f) * 60.f), Form);
		}
		Game->GetPickups()->Spawn(EStgPickupKind::YellowOrb, FVector2D(-50.f, 0.f));
		Game->GetPickups()->Spawn(EStgPickupKind::BlueOrb, FVector2D(-50.f, 30.f));
	});
	Then(0.3f, [this]() { Shot(TEXT("D3_trophies")); });
}

// ---------------------------------------------------------------- E: laser, bomb, giant laser
void UStgScenarioRunner::BuildE()
{
	Game->bWavesEnabled = false;
	Then(0.3f, [this]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetLevel(6);
		Check(TEXT("bomb ready at start (A13)"), Pawn()->IsBombReady(), TEXT(""));
		Game->DebugSpawnEnemy(UStgSpecData::EnemyMedium, FVector2D(150.f, 0.f));
		Game->DebugSpawnEnemy(UStgSpecData::EnemyLarge, FVector2D(300.f, 0.f));
		Game->DebugSpawnEnemy(UStgSpecData::EnemySmall, FVector2D(200.f, 250.f));
		Pawn()->DebugSetPosition(FVector2D(-300.f, 0.f));
	});
	Then(4.5f, [this]() { Input.bCharge = true; });
	Then(Cfg(this).LaserChargeMaxSeconds + 0.05f, [this]()
	{
		Check(TEXT("auto-fire at full charge"), Pawn()->GetLaserState() == EStgPlayerLaser::Firing, TEXT(""));
		Input.bCharge = false;
		Input.bFire = true;   // must be blocked while the laser fires (A21)
		Game->GetBullets()->ClearAll();
	});
	Then(0.6f, [this]()
	{
		Check(TEXT("no machine gun while laser fires"), Game->GetBullets()->Num(EStgBulletKind::Player) == 0,
			FString::Printf(TEXT("%d player bullets"), Game->GetBullets()->Num(EStgBulletKind::Player)));
		int32 Damaged = 0;
		for (AStgEnemy* E : Game->GetEnemies()) Damaged += (E->GetHp() < E->GetMaxHp() && FMath::Abs(E->GetPos().Y) < 50.f) ? 1 : 0;
		Check(TEXT("laser pierces (both enemies in line damaged)"), Damaged >= 2, FString::Printf(TEXT("%d damaged"), Damaged));
		Shot(TEXT("E1_laser"));
		Input.bFire = false;
	});
	Then(Cfg(this).LaserChargeMaxSeconds, [this]()
	{
		Check(TEXT("laser fires as long as charged"), Pawn()->GetLaserState() == EStgPlayerLaser::Idle, TEXT(""));
	});
	// Bomb: fill the screen with enemy bullets, then clear them.
	Then(0.1f, [this]()
	{
		for (int32 I = 0; I < 60; ++I)
		{
			Game->GetBullets()->Fire(EStgBulletKind::EnemyRound, FVector2D(-100.f + (I % 6) * 40.f, -250.f + (I / 6) * 50.f), 180.f, 5.f);
		}
		Input.bBomb = true;
	});
	Then(0.05f, [this]()
	{
		// Only bullets inside the ring are cleared; count what is left inside it.
		const FVector2D Center(0.f, Pawn()->GetCameraLateralM());
		int32 Inside = 0, Outside = 0;
		for (EStgBulletKind K : { EStgBulletKind::EnemyRound, EStgBulletKind::EnemyLong })
		{
			for (const FStgBullet& B : Game->GetBullets()->Get(K))
			{
				(FVector2D::Distance(B.Pos, Center) <= Cfg(this).BombRadiusM ? Inside : Outside)++;
			}
		}
		Check(TEXT("bomb clears bullets in range"), Inside == 0, FString::Printf(TEXT("%d left inside %g m, %d outside"), Inside, Cfg(this).BombRadiusM, Outside));
		Check(TEXT("bomb on cooldown"), !Pawn()->IsBombReady() && Pawn()->GetBombCooldown01() < 0.01f,
			FString::Printf(TEXT("bar %.2f"), Pawn()->GetBombCooldown01()));
		Shot(TEXT("E2_bomb"));
	});
	// Giant: telegraph, then laser; damage ticks and a single trophy loss per contact.
	Then(0.6f, [this]()
	{
		Game->DebugKillAllEnemies();
		Game->GetBullets()->ClearAll();
		Pawn()->DebugSetPosition(FVector2D(-300.f, 0.f));
		Game->DebugSpawnEnemy(UStgSpecData::EnemyGiant, FVector2D(250.f, 150.f));
	});
	WaitUntil([this]() { return Game->GetEnemies().Num() > 0 && Game->GetEnemies()[0]->GetLaserPhase() == EStgLaserPhase::Charging; }, 10.f, [this]() {});
	Then(1.5f, [this]() { Shot(TEXT("E3_giant_telegraph")); });
	WaitUntil([this]() { return Game->GetEnemies().Num() > 0 && Game->GetEnemies()[0]->GetLaserPhase() == EStgLaserPhase::Firing; }, 5.f, [this]()
	{
		Pawn()->SetGodMode(false);
		Pawn()->DebugSetHp(Pawn()->GetMaxHp());
		Pawn()->DebugSetTrophyLevel(5);
		Pawn()->DebugResetBomb();
	});
	Then(1.0f, [this]()
	{
		Shot(TEXT("E4_giant_laser"));
		Input.bBomb = true;   // the bomb must not remove the giant's laser (A13)
	});
	Then(0.1f, [this]()
	{
		Check(TEXT("bomb leaves giant laser"), Game->GetEnemies().Num() == 0 || Game->GetEnemies()[0]->GetLaserPhase() == EStgLaserPhase::Firing
			|| !Game->GetEnemies()[0]->IsAlive(), TEXT(""));
	});
	WaitUntil([this]() { return Game->GetEnemies().Num() == 0 || Game->GetEnemies()[0]->GetLaserPhase() == EStgLaserPhase::Cooldown; }, 8.f, [this]()
	{
		const AStgEnemy* G = Game->GetEnemies().Num() ? Game->GetEnemies()[0] : nullptr;
		const UStgWorldConfig& C = Cfg(this);
		const FStgEnemyRow* Row = Spec(this).GetEnemy(UStgSpecData::EnemyGiant);
		const float Expected = (Row->LaserFire_s / C.LaserTickSeconds) * StgRules::EnemyLaserTickDamage(*Row, 0);
		const float Lost = Pawn()->GetMaxHp() - Pawn()->GetHp();
		Check(TEXT("giant laser tick damage"), G && FMath::Abs(Lost - Expected) <= StgRules::EnemyLaserTickDamage(*Row, 0) * 2.f,
			FString::Printf(TEXT("lost %.0f HP, expected about %.0f (%g s / %g s x %d)"), Lost, Expected, Row->LaserFire_s, C.LaserTickSeconds, StgRules::EnemyLaserTickDamage(*Row, 0)));
		Check(TEXT("trophy -1 once per laser contact"), Pawn()->GetTrophyLevel() == 4, FString::Printf(TEXT("trophy level %d (was 5)"), Pawn()->GetTrophyLevel()));
	});
}

// ---------------------------------------------------------------- F: bosses and the defeat loop
void UStgScenarioRunner::BuildF()
{
	auto BossSeated = [this]() { return Game->GetEnemies().Num() == 1 && Game->GetEnemies()[0]->IsBoss() && Game->GetEnemies()[0]->IsSeated(); };
	Then(0.3f, [this]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(FVector2D(-300.f, 0.f));
		Game->bWavesEnabled = true;
		Game->DebugSetNextBoss(TEXT("boss_shotgun"));
		Game->DebugStartWave(10);
	});
	WaitUntil(BossSeated, 10.f, [this]() {});
	// v0.8: each aimed shot is AimedLongCount long bullets at once.
	TSharedRef<int32> Fired0 = MakeShared<int32>(0);
	Then(0.f, [this, Fired0]() { *Fired0 = Game->GetEnemies()[0]->GetLongBulletsFired(); });
	WaitUntil([this, Fired0]() { return Game->GetEnemies()[0]->GetLongBulletsFired() > *Fired0; }, 5.f, [this, Fired0]()
	{
		const int32 N = Game->GetEnemies()[0]->GetLongBulletsFired() - *Fired0;
		const int32 Expected = Spec(this).GetBoss(TEXT("boss_shotgun"))->AimedLongCount;
		Check(TEXT("shotgun aimed shot is a spread"), N == Expected, FString::Printf(TEXT("%d long bullets in one shot, expected %d"), N, Expected));
	});
	Then(0.25f, [this]()
	{
		Check(TEXT("boss_shotgun spawned"), Game->GetEnemies()[0]->GetTypeId() == FName(TEXT("boss_shotgun")), Game->GetEnemies()[0]->GetTypeId().ToString());
		Shot(TEXT("F1_boss_shotgun"));
	});
	Then(0.1f, [this]()
	{
		const int32 Trophies0 = Game->GetPickups()->NumOfKind(EStgPickupKind::Trophy);
		Game->DebugKillAllEnemies();
		Check(TEXT("boss drops BossTrophyDrops trophies"), Game->GetPickups()->NumOfKind(EStgPickupKind::Trophy) - Trophies0 == Cfg(this).BossTrophyDrops,
			FString::Printf(TEXT("%d"), Game->GetPickups()->NumOfKind(EStgPickupKind::Trophy) - Trophies0));
		Check(TEXT("defeat counter +1"), Game->GetBossDefeats() == 1 && Game->GetOwnBossDefeats(TEXT("boss_shotgun")) == 1,
			FString::Printf(TEXT("shared %d, own %d"), Game->GetBossDefeats(), Game->GetOwnBossDefeats(TEXT("boss_shotgun"))));
		Check(TEXT("bosses alternate"), Game->GetNextBossId() == FName(TEXT("boss_machinegun")), Game->GetNextBossId().ToString());
	});
	// After the boss the waves loop to 1 with scaled enemies.
	WaitUntil([this]() { return Game->GetWaveNumber() == 1 && Game->GetEnemies().Num() > 0; }, 6.f, [this]()
	{
		const FStgEnemyRow* Small = Spec(this).GetEnemy(UStgSpecData::EnemySmall);
		const float Hp = Game->GetEnemies()[0]->GetMaxHp();
		Check(TEXT("loop back to wave 1 with scaled HP"), FMath::IsNearlyEqual(Hp, (float)StgRules::EnemyHp(*Small, 1)),
			FString::Printf(TEXT("small HP %.0f (base %d + %d)"), Hp, Small->HpBase, Small->HpPerBossDefeat));
		Game->DebugStartWave(10);
	});
	WaitUntil(BossSeated, 10.f, [this]() {});
	// v1.2: the machine-gun boss alternates 10 s boss grid / 14 s screen grid with no pause. Times below
	// are seconds after it settled (its pattern clock starts then).
	auto Mg = [this]() { return Game->GetEnemies()[0]; };
	auto PhaseName = [](EStgGridPhase P) { return P == EStgGridPhase::Boss ? TEXT("aimed rows") : P == EStgGridPhase::Screen ? TEXT("screen grid") : TEXT("none"); };
	struct FGridProbe { int32 Last = -1; float LastTime = 0.f; float MaxGap = 0.f; float Start = 0.f; int32 BossAtSwitch = 0; };
	TSharedRef<FGridProbe> Probe = MakeShared<FGridProbe>();
	// t = 9 s: still the boss grid, and only the boss has fired long bullets.
	Then(9.f, [this, Mg, PhaseName, Probe]()
	{
		Check(TEXT("machine-gun boss opens with the boss grid"), Mg()->GetGridPhase() == EStgGridPhase::Boss && Mg()->GetLongFiredBossGrid() > 0 && Mg()->GetLongFiredScreenGrid() == 0,
			FString::Printf(TEXT("%s at 9 s; boss grid %d, screen grid %d long bullets"), PhaseName(Mg()->GetGridPhase()), Mg()->GetLongFiredBossGrid(), Mg()->GetLongFiredScreenGrid()));
		Shot(TEXT("F2a_boss_grid"));
		Probe->Start = Probe->LastTime = Game->GetWorld()->GetTimeSeconds();
		Probe->Last = Mg()->GetLongBulletsFired();
	});
	// t = 9..12 s: across the switch the long bullets never stop.
	WaitUntil([this, Mg, Probe]()
	{
		const float Now = Game->GetWorld()->GetTimeSeconds();
		const int32 N = Mg()->GetLongBulletsFired();
		if (N != Probe->Last) { Probe->MaxGap = FMath::Max(Probe->MaxGap, Now - Probe->LastTime); Probe->Last = N; Probe->LastTime = Now; }
		return Now - Probe->Start >= 3.f;
	}, 5.f, [this, Mg, PhaseName, Probe]()
	{
		const FStgBossRow* Row = Spec(this).GetBoss(TEXT("boss_machinegun"));
		const float Limit = FMath::Max(Row->BossGridInterval_s, Row->ScreenGridInterval_s) + 0.02f;
		Check(TEXT("long bullets never stop across the switch"), Probe->MaxGap <= Limit, FString::Printf(TEXT("longest gap %.2f s"), Probe->MaxGap));
		Check(TEXT("switches to the screen grid at 10 s"), Mg()->GetGridPhase() == EStgGridPhase::Screen && Mg()->GetLongFiredScreenGrid() > 0,
			FString::Printf(TEXT("%s at 12 s; screen grid %d long bullets"), PhaseName(Mg()->GetGridPhase()), Mg()->GetLongFiredScreenGrid()));
		Probe->BossAtSwitch = Mg()->GetLongFiredBossGrid();
	});
	// t = 18 s: the screen grid has filled the window (top to bottom takes ~6.5 s).
	Then(6.f, [this, Mg, Probe]()
	{
		Check(TEXT("screen phase fires only the side cannons"), Mg()->GetLongFiredBossGrid() == Probe->BossAtSwitch,
			FString::Printf(TEXT("boss grid %d -> %d"), Probe->BossAtSwitch, Mg()->GetLongFiredBossGrid()));
		const float Cam = Pawn()->GetCameraLateralM();
		int32 OnScreen = 0;
		int32 Low[2][2] = {};   // bottom third of the window: [left / right half][family]
		for (const FStgBullet& B : Game->GetBullets()->Get(EStgBulletKind::EnemyLong))
		{
			const FVector2D P = B.Pos - FVector2D(0.f, Cam);
			if (P.X < -450.f || P.X > 450.f || FMath::Abs(P.Y) > 400.f) continue;
			++OnScreen;
			if (P.X < -150.f && FMath::Abs(P.Y) > 100.f) ++Low[P.Y > 0.f ? 1 : 0][B.Dir.Y > 0.f ? 1 : 0];
		}
		Check(TEXT("screen grid fills the window"), OnScreen >= 200 && OnScreen <= 900,
			FString::Printf(TEXT("%d long bullets in the 800 x 900 m window, %d alive in total"), OnScreen, Game->GetBullets()->Num(EStgBulletKind::EnemyLong)));
		const int32 MinCell = FMath::Min(FMath::Min(Low[0][0], Low[0][1]), FMath::Min(Low[1][0], Low[1][1]));
		Check(TEXT("both line families cross at the bottom, left and right"), MinCell >= 5,
			FString::Printf(TEXT("bottom-left %d / %d, bottom-right %d / %d (left-moving / right-moving)"), Low[0][0], Low[0][1], Low[1][0], Low[1][1]));
		Shot(TEXT("F2b_screen_grid"));
	});
	// t = 24.5 s: back to the boss grid; t = 34.5 s: the screen grid again.
	Then(6.5f, [this, Mg, PhaseName, Probe]()
	{
		Check(TEXT("back to the boss grid at 24 s"), Mg()->GetGridPhase() == EStgGridPhase::Boss && Mg()->GetLongFiredBossGrid() > Probe->BossAtSwitch,
			FString::Printf(TEXT("%s at 24.5 s; boss grid %d -> %d"), PhaseName(Mg()->GetGridPhase()), Probe->BossAtSwitch, Mg()->GetLongFiredBossGrid()));
	});
	Then(10.f, [this, Mg, PhaseName]()
	{
		Check(TEXT("screen grid again at 34 s"), Mg()->GetGridPhase() == EStgGridPhase::Screen, FString::Printf(TEXT("%s at 34.5 s"), PhaseName(Mg()->GetGridPhase())));
	});
	Then(0.1f, [this]()
	{
		Check(TEXT("boss_machinegun spawned"), Game->GetEnemies()[0]->GetTypeId() == FName(TEXT("boss_machinegun")), Game->GetEnemies()[0]->GetTypeId().ToString());
		Shot(TEXT("F2_boss_machinegun"));
	});
	Then(0.1f, [this]()
	{
		Game->DebugKillAllEnemies();
		Check(TEXT("defeat counter 2, alternates back"), Game->GetBossDefeats() == 2 && Game->GetNextBossId() == FName(TEXT("boss_shotgun")),
			FString::Printf(TEXT("shared %d, next %s"), Game->GetBossDefeats(), *Game->GetNextBossId().ToString()));
		Game->bWavesEnabled = false;
	});
}

// ---------------------------------------------------------------- G: HUD
void UStgScenarioRunner::BuildG()
{
	Game->bWavesEnabled = false;
	Then(0.3f, [this]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetLevel(4);
		Pawn()->AddXp(120);
		Pawn()->DebugSetTrophyLevel(3);
		Pawn()->DebugSetHp(Pawn()->GetMaxHp() * 0.7f);
		Pawn()->AddScore(12345);
		Game->DebugStartWave(2);
	});
	Then(4.0f, [this]() { Input.bFire = true; Input.bBomb = true; });
	Then(1.0f, [this]() { Input.bFire = false; Input.bCharge = true; });
	Then(1.2f, [this]() { Shot(TEXT("G1_hud")); });
}

// ---------------------------------------------------------------- BG: background scroll
// Three moments from the game camera, the camera at lateral +200 and -200 m, then pause and game
// over must freeze the scroll. Coverage is also checked numerically (no empty edges).
void UStgScenarioRunner::BuildBG()
{
	Game->bWavesEnabled = false;
	struct FMark { float Station = 0.f; float Star = 0.f; };
	TSharedRef<FMark> Mark = MakeShared<FMark>();
	auto Bg = [this]() { return Game->GetBackground(); };
	auto Covered = [this, Bg](const TCHAR* Label)
	{
		// Compare with what the camera really shows at each layer's depth (section 2).
		const UStgWorldConfig& C = Cfg(this);
		const AStgBackgroundScroller* B = Bg();
		const FStgCameraRig& Rig = UStgSpecSubsystem::Get(this)->CameraRig();
		const float Cam = Pawn()->GetCameraLateralM();
		const FStgViewBounds StarV = StgCamera::Bounds(Rig, C.BgStarDepthM);
		const FStgViewBounds StationV = StgCamera::Bounds(Rig, C.BgDecorDepthM);
		const FVector2D Stars = B->GetStarSpanM();
		const FVector2D Chunks = B->StationCoverageM();
		const bool bSide = FMath::Abs(Cam) + StarV.MaxHalfWidthM() <= B->GetStarHalfWidthM();
		const bool bStars = Stars.X <= StarV.BottomM && Stars.Y >= StarV.TopM;
		const bool bChunks = Chunks.X <= StationV.BottomM && Chunks.Y >= StationV.TopM;
		Check(FString::Printf(TEXT("covers the view (%s)"), Label), bSide && bStars && bChunks,
			FString::Printf(TEXT("camera %.0f m: stars seen to +/-%.0f, plane +/-%.0f; stars seen %.0f..%.0f, plane %.0f..%.0f; chunks %.0f..%.0f cover %.0f..%.0f"),
				Cam, FMath::Abs(Cam) + StarV.MaxHalfWidthM(), B->GetStarHalfWidthM(), StarV.BottomM, StarV.TopM, Stars.X, Stars.Y,
				Chunks.X, Chunks.Y, StationV.BottomM, StationV.TopM));
	};
	auto Remember = [Bg, Mark]() { Mark->Station = Bg()->GetStationScrollM(); Mark->Star = Bg()->GetStarScrollM(); };

	Then(1.0f, [this, Bg, Covered, Remember]()
	{
		const AStgBackgroundScroller* B = Bg();
		Check(TEXT("background spawned"), B && B->NumInstances() > 0 && B->NumPieces() > 0,
			B ? FString::Printf(TEXT("%d pieces, %d chunks, %d instances"), B->NumPieces(), B->NumChunks(), B->NumInstances()) : TEXT("none"));
		if (!B) return;
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, 0.f));
		Covered(TEXT("camera 0"));
		Shot(TEXT("BG1_t1"));
		Remember();
	});
	Then(6.0f, [this, Bg, Mark]()
	{
		const UStgWorldConfig& C = Cfg(this);
		const float Station = Bg()->GetStationScrollM() - Mark->Station;
		const float Star = Bg()->GetStarScrollM() - Mark->Star;
		Check(TEXT("station layer speed"), FMath::IsNearlyEqual(Station, 6.f * C.BgStationSpeedMps, 6.f * C.BgStationSpeedMps * 0.03f),
			FString::Printf(TEXT("%.1f m in 6 s, expected %.1f"), Station, 6.f * C.BgStationSpeedMps));
		Check(TEXT("star layer speed"), FMath::IsNearlyEqual(Star, 6.f * C.BgStarSpeedMps, 6.f * C.BgStarSpeedMps * 0.03f),
			FString::Printf(TEXT("%.1f m in 6 s, expected %.1f"), Star, 6.f * C.BgStarSpeedMps));
		Shot(TEXT("BG2_t7"));
		Game->DebugStartWave(9);
	});
	Then(14.0f, [this, Covered]()
	{
		Covered(TEXT("after a chunk recycle"));
		Shot(TEXT("BG3_t21_wave9"));
	});
	Then(0.1f, [this]() { Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, Cfg(this).PlayerMoveLimitLateralM)); });
	Then(0.3f, [this, Covered]()
	{
		Check(TEXT("camera at +200"), FMath::IsNearlyEqual(Pawn()->GetCameraLateralM(), Cfg(this).CameraMaxLateralOffsetM, 0.01f),
			FString::Printf(TEXT("%.1f m"), Pawn()->GetCameraLateralM()));
		Covered(TEXT("camera +200"));
		Shot(TEXT("BG4_camera_plus200"));
	});
	// Screenshots are taken on the next rendered frame: change the scene one step later.
	Then(0.1f, [this]() { Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, -Cfg(this).PlayerMoveLimitLateralM)); });
	Then(0.3f, [this, Covered]()
	{
		Check(TEXT("camera at -200"), FMath::IsNearlyEqual(Pawn()->GetCameraLateralM(), -Cfg(this).CameraMaxLateralOffsetM, 0.01f),
			FString::Printf(TEXT("%.1f m"), Pawn()->GetCameraLateralM()));
		Covered(TEXT("camera -200"));
		Shot(TEXT("BG5_camera_minus200"));
	});
	// Pause: the world stops (background, bullets, enemies); resume restarts it.
	TSharedRef<int32> BulletsAtPause = MakeShared<int32>(0);
	Then(0.5f, [this, Remember, BulletsAtPause]()
	{
		Game->SetGamePaused(true);
		Remember();
		*BulletsAtPause = Game->GetBullets()->NumTotal();
	});
	Then(1.5f, [this, Bg, Mark, BulletsAtPause, Remember]()
	{
		const float Moved = Bg()->GetStationScrollM() - Mark->Station + Bg()->GetStarScrollM() - Mark->Star;
		Check(TEXT("pause freezes the background"), Game->IsGamePaused() && Moved == 0.f, FString::Printf(TEXT("moved %.3f m while paused"), Moved));
		Check(TEXT("pause freezes gameplay"), Game->GetBullets()->NumTotal() == *BulletsAtPause,
			FString::Printf(TEXT("bullets %d -> %d"), *BulletsAtPause, Game->GetBullets()->NumTotal()));
		Shot(TEXT("BG6_paused"));
	});
	Then(0.2f, [this, Remember]()
	{
		Game->SetGamePaused(false);
		Remember();
	});
	Then(1.0f, [this, Bg, Mark]()
	{
		const float Moved = Bg()->GetStationScrollM() - Mark->Station;
		Check(TEXT("resume scrolls again"), !Game->IsGamePaused() && Moved > 0.f, FString::Printf(TEXT("moved %.1f m in 1 s"), Moved));
		Game->HandlePlayerDeath();
	});
	Then(0.1f, Remember);
	Then(1.5f, [this, Bg, Mark]()
	{
		const float Moved = Bg()->GetStationScrollM() - Mark->Station + Bg()->GetStarScrollM() - Mark->Star;
		Check(TEXT("game over stops the background"), Game->IsGameOver() && Moved == 0.f, FString::Printf(TEXT("moved %.3f m after game over"), Moved));
	});
}

// ---------------------------------------------------------------- MOUSE: mouse movement
// Drives the same target input the controller builds from the cursor: the ship must reach the
// target at the normal move speed, never faster, stop on it, and respect the move limits.
void UStgScenarioRunner::BuildMOUSE()
{
	Game->bWavesEnabled = false;
	// The cursor -> play plane mapping the controller uses (any camera): different pixels give
	// different ground points, and each point projects back onto its pixel.
	Then(0.3f, [this]()
	{
		AStgPlayerController* PC = Cast<AStgPlayerController>(Game->GetWorld()->GetFirstPlayerController());
		FVector2D Size(1920.f, 1080.f);
		if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size);
		const float W = Size.Y * Cfg(this).WindowWidthM / Cfg(this).WindowHeightM;
		const float X0 = (Size.X - W) * 0.5f;
		const FVector2D Pixels[] = { { X0 + W * 0.2f, Size.Y * 0.2f }, { X0 + W * 0.8f, Size.Y * 0.2f }, { X0 + W * 0.5f, Size.Y * 0.5f },
			{ X0 + W * 0.2f, Size.Y * 0.85f }, { X0 + W * 0.8f, Size.Y * 0.85f } };
		float MaxErr = 0.f;
		FBox2D Spread(ForceInit);
		int32 Ok = 0;
		for (const FVector2D& Px : Pixels)
		{
			FVector2D G, Back;
			if (!PC || !PC->ScreenToPlayPlane(Px, G)) continue;
			if (!PC->ProjectWorldLocationToScreen(FVector(G.X, G.Y, 0.f) * UStgSpecSubsystem::Get(this)->UnitsPerMeter(), Back, false)) continue;
			MaxErr = FMath::Max(MaxErr, float(FVector2D::Distance(Back, Px)));
			Spread += G;
			++Ok;
		}
		const FVector2D Ext = Spread.GetSize();
		Check(TEXT("cursor maps onto the play plane"), Ok == UE_ARRAY_COUNT(Pixels) && MaxErr < 1.f && Ext.X > 300.f && Ext.Y > 300.f,
			FString::Printf(TEXT("%d/%d points, back-projection error %.2f px, spread %.0f x %.0f m"), Ok, (int32)UE_ARRAY_COUNT(Pixels), MaxErr, Ext.X, Ext.Y));
	});
	struct FTrack { FVector2D Last = FVector2D::ZeroVector; float MaxSpeed = 0.f; float Time = 0.f; bool bArrived = false; float ArriveTime = 0.f; };
	TSharedRef<FTrack> T = MakeShared<FTrack>();
	const FVector2D Target(100.f, 250.f);
	Then(0.5f, [this, T, Target]()
	{
		Pawn()->SetGodMode(true);
		T->Last = Pawn()->GetCorePos();
		Input.bHasTarget = true;
		Input.TargetM = Target;
		Monitor = [this, T, Target](float Dt)
		{
			const FVector2D P = Pawn()->GetCorePos();
			if (Dt > 0.f) T->MaxSpeed = FMath::Max(T->MaxSpeed, float(FVector2D::Distance(P, T->Last) / Dt));
			T->Last = P;
			T->Time += Dt;
			if (!T->bArrived && P.Equals(Target, 0.01f)) { T->bArrived = true; T->ArriveTime = T->Time; }
		};
	});
	Then(3.0f, [this, T, Target]()
	{
		const UStgWorldConfig& C = Cfg(this);
		const FVector2D Start(C.PlayerStartForwardM, 0.f);
		const float Expected = FVector2D::Distance(Start, Target) / C.PlayerMoveSpeedMps;
		Check(TEXT("never faster than PlayerMoveSpeed"), T->MaxSpeed <= C.PlayerMoveSpeedMps * 1.001f,
			FString::Printf(TEXT("max %.1f m/s, limit %.1f"), T->MaxSpeed, C.PlayerMoveSpeedMps));
		Check(TEXT("reaches the cursor at full speed"), T->bArrived && FMath::Abs(T->ArriveTime - Expected) <= 2.f / 60.f + 0.02f,
			FString::Printf(TEXT("arrived %s after %.3f s, expected %.3f"), T->bArrived ? TEXT("yes") : TEXT("no"), T->ArriveTime, Expected));
		Check(TEXT("stops on the cursor"), Pawn()->GetCorePos().Equals(Target, 0.01f), V2(Pawn()->GetCorePos()));
		Shot(TEXT("MOUSE1_at_target"));
		Input.TargetM = FVector2D(2000.f, 2000.f);   // far outside the field
	});
	Then(3.0f, [this]()
	{
		const UStgWorldConfig& C = Cfg(this);
		const FVector2D P = Pawn()->GetCorePos();
		Check(TEXT("cursor outside the field: stops at the move limits"),
			FMath::IsNearlyEqual(P.X, C.PlayerMoveLimitForwardM, 0.01f) && FMath::IsNearlyEqual(P.Y, C.PlayerMoveLimitLateralM, 0.01f), V2(P));
		Monitor = nullptr;
		Input.bHasTarget = false;
	});
}

// ---------------------------------------------------------------- PERF: frame cost under load
// Wave 9 with god mode and no player fire, so enemy bullets build up to a steady load. After a
// 4 s warm-up it samples 10 s of game thread, render thread, GPU and wall-clock frame times.
void UStgScenarioRunner::BuildPERF()
{
	struct FAcc
	{
		TArray<double> Game, Render, Gpu, Frame;
		double Last = 0.0;
		int64 Bullets = 0;
		int32 MaxBullets = 0;
	};
	TSharedRef<FAcc> Acc = MakeShared<FAcc>();
	Game->bWavesEnabled = false;
	// -StgPerfBoss=<boss id> measures that boss instead of wave 9 (e.g. the machine-gun grid, v1.1).
	FString PerfBoss;
	FParse::Value(FCommandLine::Get(), TEXT("StgPerfBoss="), PerfBoss);
	Then(0.3f, [this, PerfBoss]()
	{
		Pawn()->SetGodMode(true);
		if (PerfBoss.IsEmpty()) { Game->DebugStartWave(9); return; }
		Game->DebugSetNextBoss(FName(*PerfBoss));
		Game->DebugStartWave(10);
	});
	// Boss: start measuring at 10 s, the switch to the screen grid (v1.2), through its fill-in.
	Then(PerfBoss.IsEmpty() ? 4.0f : 13.0f, [this, Acc]()
	{
		Acc->Last = FPlatformTime::Seconds();
		Monitor = [this, Acc](float)
		{
			const double Now = FPlatformTime::Seconds();
			Acc->Frame.Add((Now - Acc->Last) * 1000.0);
			Acc->Last = Now;
			Acc->Game.Add(FPlatformTime::ToMilliseconds(GGameThreadTime));
			Acc->Render.Add(FPlatformTime::ToMilliseconds(GRenderThreadTime));
			Acc->Gpu.Add(FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles()));
			Acc->Bullets += Game->GetBullets()->NumTotal();
			Acc->MaxBullets = FMath::Max(Acc->MaxBullets, Game->GetBullets()->NumTotal());
		};
		Shot(TEXT("PERF_load"));
	});
	Then(10.0f, [this, Acc]()
	{
		Monitor = nullptr;
		auto Stat = [](TArray<double> V)
		{
			if (V.Num() == 0) return FString(TEXT("n/a"));
			V.Sort();
			double Sum = 0.0;
			for (double X : V) Sum += X;
			return FString::Printf(TEXT("mean %.3f p95 %.3f"), Sum / V.Num(), V[FMath::Min(V.Num() - 1, (int32)(V.Num() * 0.95))]);
		};
		const int32 N = Acc->Frame.Num();
		SCN("perf frames %d, avg bullets %.0f, max %d", N, N ? double(Acc->Bullets) / N : 0.0, Acc->MaxBullets);
		SCN("perf game ms   %s", *Stat(Acc->Game));
		SCN("perf render ms %s", *Stat(Acc->Render));
		SCN("perf gpu ms    %s", *Stat(Acc->Gpu));
		SCN("perf frame ms  %s", *Stat(Acc->Frame));
	});
}

// ---------------------------------------------------------------- SHOW: art showcase
// One game-camera screenshot per player form (first level of each form), then one trophy of every
// form beside the ship. No checks: for looking at the art in the real game.
void UStgScenarioRunner::BuildSHOW()
{
	Game->bWavesEnabled = false;
	Then(0.5f, [this]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, 0.f));
	});
	TArray<int32> FirstLevel;   // index = form - 1
	const UStgSpecData& S = Spec(this);
	for (int32 L = 1; L <= S.GetMaxPlayerLevel(); ++L)
	{
		const FStgPlayerLevelRow* Row = S.GetPlayerLevel(L);
		if (Row && Row->Form > FirstLevel.Num()) FirstLevel.Add(L);
	}
	for (int32 F = 0; F < FirstLevel.Num(); ++F)
	{
		const int32 Level = FirstLevel[F];
		Then(0.2f, [this, Level]() { Pawn()->DebugSetLevel(Level); });
		Then(0.3f, [this, F, Level]()
		{
			SCN("form %d (level %d)", F + 1, Level);
			Shot(FString::Printf(TEXT("SHOW_ship_form_%d"), F + 1));
		});
	}
	Then(0.2f, [this]()
	{
		const int32 Forms = Cfg(this).TrophyFormMax;
		for (int32 Form = 1; Form <= Forms; ++Form)
		{
			Game->GetPickups()->Spawn(EStgPickupKind::Trophy,
				FVector2D(Cfg(this).PlayerStartForwardM + 120.f, (Form - (Forms + 1) * 0.5f) * 45.f), Form);
		}
	});
	Then(0.1f, [this]() { Shot(TEXT("SHOW_trophies")); });
}

// ---------------------------------------------------------------- CAM: camera view check + comparison shot
// Uses the real engine camera (PlayerController projection), so it checks what the screen shows:
// visible widths, player limit corners inside the 8:9 window, enemies off screen when they spawn.
// Then a comparable scene: wave 9 seated, player laser firing. Run with -StgCamProjection= and
// -StgCamPitch= to compare camera settings without touching world_config.csv.
void UStgScenarioRunner::BuildCAM()
{
	Game->bWavesEnabled = false;
	auto Window = [this]() -> FBox2D
	{
		FVector2D Size(1920.f, 1080.f);
		if (GEngine && GEngine->GameViewport) GEngine->GameViewport->GetViewportSize(Size);
		const float W = Size.Y * Cfg(this).WindowWidthM / Cfg(this).WindowHeightM;
		return FBox2D(FVector2D((Size.X - W) * 0.5f, 0.f), FVector2D((Size.X + W) * 0.5f, Size.Y));
	};
	auto PC = [this]() { return Game->GetWorld()->GetFirstPlayerController(); };
	auto Upm = [this]() { return UStgSpecSubsystem::Get(this)->UnitsPerMeter(); };
	// Screen point -> play plane (meters), through the engine's own camera.
	auto Ground = [PC, Upm](const FVector2D& Px, FVector2D& Out)
	{
		FVector Loc, Dir;
		if (!PC()->DeprojectScreenPositionToWorld(Px.X, Px.Y, Loc, Dir) || Dir.Z >= 0.f) return false;
		const FVector Hit = Loc + Dir * (-Loc.Z / Dir.Z);
		Out = FVector2D(Hit.X, Hit.Y) / Upm();
		return true;
	};
	auto Seen = [PC, Upm, Window](const FVector2D& PosM, float ZM, bool& bInside)
	{
		FVector2D Px;
		const bool bFront = PC()->ProjectWorldLocationToScreen(FVector(PosM.X, PosM.Y, ZM) * Upm(), Px, false);
		bInside = bFront && Window().IsInside(Px);
		return bFront;
	};

	Then(0.3f, [this, Window, Ground]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, 0.f));
		const FStgCameraRig& Rig = UStgSpecSubsystem::Get(this)->CameraRig();
		SCN("camera %s pitch %.0f fov %.0f: position forward %.1f m, height %.1f m", Rig.bPerspective ? TEXT("perspective") : TEXT("orthographic"),
			Rig.PitchDeg, Rig.VFovDeg, Rig.ForwardM, Rig.HeightM);
	});
	Then(0.1f, [this, Window, Ground]()
	{
		const FBox2D W = Window();
		const TCHAR* Names[] = { TEXT("bottom"), TEXT("center"), TEXT("top") };
		const float Rows[] = { W.Max.Y - 0.5f, (W.Min.Y + W.Max.Y) * 0.5f, W.Min.Y + 0.5f };
		for (int32 R = 0; R < 3; ++R)
		{
			FVector2D L, Rt;
			if (Ground(FVector2D(W.Min.X, Rows[R]), L) && Ground(FVector2D(W.Max.X, Rows[R]), Rt))
			{
				SCN("view %s: forward %.0f m, width %.0f m", Names[R], (L.X + Rt.X) * 0.5f, Rt.Y - L.Y);
			}
			else
			{
				SCN("view %s: above the horizon", Names[R]);
			}
		}
	});
	// Player limit corners and edge middles, the whole hull circle, with the camera following.
	for (int32 Fx = -1; Fx <= 1; ++Fx)
	{
		for (int32 Fy = -1; Fy <= 1; ++Fy)
		{
			if (Fx == 0 && Fy == 0) continue;
			Then(0.1f, [this, Fx, Fy]()
			{
				const UStgWorldConfig& C = Cfg(this);
				Pawn()->DebugSetPosition(FVector2D(Fx * C.PlayerMoveLimitForwardM, Fy * C.PlayerMoveLimitLateralM));
			});
			Then(0.1f, [this, Seen, Fx, Fy]()
			{
				const UStgWorldConfig& C = Cfg(this);
				int32 Out = 0;
				for (int32 A = 0; A < 16; ++A)
				{
					const FVector2D P = Pawn()->GetCorePos() + FVector2D(FMath::Cos(A * PI / 8.f), FMath::Sin(A * PI / 8.f)) * Pawn()->GetHullRadiusM();
					bool bIn = false;
					Seen(P, 0.f, bIn);
					Out += bIn ? 0 : 1;
				}
				Check(FString::Printf(TEXT("player limit (%d, %d) on screen"), Fx, Fy), Out == 0,
					FString::Printf(TEXT("core %s, camera %.0f m, %d of 16 hull points off screen"), *V2(Pawn()->GetCorePos()), Pawn()->GetCameraLateralM(), Out));
			});
		}
	}
	// Spawn: every enemy is completely off screen on its first frame.
	Then(0.1f, [this]()
	{
		Pawn()->DebugSetPosition(FVector2D(Cfg(this).PlayerStartForwardM, 120.f));
		Game->DebugStartWave(9);
	});
	Then(0.0f, [this, Seen]()
	{
		int32 Visible = 0;
		float Lowest = TNumericLimits<float>::Max();
		for (const AStgEnemy* E : Game->GetEnemies())
		{
			Lowest = FMath::Min(Lowest, E->GetPos().X - E->GetRadius());
			for (int32 A = 0; A < 16; ++A)
			{
				const FVector2D P = E->GetPos() + FVector2D(FMath::Cos(A * PI / 8.f), FMath::Sin(A * PI / 8.f)) * E->GetRadius();
				bool bIn = false;
				Seen(P, 0.f, bIn);
				Visible += bIn ? 1 : 0;
			}
		}
		Check(TEXT("enemies spawn off screen"), Game->GetEnemies().Num() > 0 && Visible == 0,
			FString::Printf(TEXT("%d enemies, lowest hull point at %.0f m, %d hull points on screen"), Game->GetEnemies().Num(), Lowest, Visible));
	});
	// Comparable scene for every camera: all seated, then the player laser charges and fires.
	WaitUntil([this]()
	{
		for (const AStgEnemy* E : Game->GetEnemies()) if (!E->IsSeated()) return false;
		return Game->GetEnemies().Num() > 0;
	}, 20.f, [this]() { Input.bCharge = true; });
	Then(3.4f, [this]() { Shot(TEXT("CAM_scene")); });
}

// ---------------------------------------------------------------- BAL: v0.5 balance in the running game
// Player fire rate, enemy bullet speeds and the pickup magnet (A25), measured, not read from the CSV.
void UStgScenarioRunner::BuildBAL()
{
	Game->bWavesEnabled = false;
	const FVector2D Ship(-300.f, 0.f);
	Then(0.3f, [this, Ship]()
	{
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(Ship);
		Input.bFire = true;
	});
	// Fire rate: level 1 has one lane; 0.5 s of fire, every bullet still on screen.
	Then(0.5f, [this]()
	{
		Input.bFire = false;
		const int32 N = Game->GetBullets()->Num(EStgBulletKind::Player);
		const float Expected = 0.5f * Cfg(this).PlayerFireRateHz;
		Check(TEXT("player fire rate"), FMath::Abs(N - Expected) <= 1.f, FString::Printf(TEXT("%d bullets in 0.5 s, expected %.1f (%.0f per s)"), N, Expected, Cfg(this).PlayerFireRateHz));
	});
	// Enemy bullet speeds: one of each, fired straight down from the top; 1 s later.
	Then(0.8f, [this]()
	{
		Game->GetBullets()->Fire(EStgBulletKind::EnemyRound, FVector2D(300.f, -200.f), 180.f, 0.f);
		Game->GetBullets()->Fire(EStgBulletKind::EnemyLong, FVector2D(300.f, 200.f), 180.f, 0.f);
	});
	Then(1.0f, [this]()
	{
		const UStgSpecData& S = Spec(this);
		const TArray<FStgBullet>& R = Game->GetBullets()->Get(EStgBulletKind::EnemyRound);
		const TArray<FStgBullet>& L = Game->GetBullets()->Get(EStgBulletKind::EnemyLong);
		const float RoundMoved = R.Num() ? 300.f - R[0].Pos.X : -1.f;
		const float LongMoved = L.Num() ? 300.f - L[0].Pos.X : -1.f;
		const float RoundWant = S.GetBullet(TEXT("enemy_round"))->Speed_mps, LongWant = S.GetBullet(TEXT("enemy_long"))->Speed_mps;
		Check(TEXT("enemy round bullet speed"), FMath::Abs(RoundMoved - RoundWant) <= RoundWant * 0.03f, FString::Printf(TEXT("%.1f m in 1 s, expected %.0f"), RoundMoved, RoundWant));
		Check(TEXT("enemy long bullet speed"), FMath::Abs(LongMoved - LongWant) <= LongWant * 0.03f, FString::Printf(TEXT("%.1f m in 1 s, expected %.0f"), LongMoved, LongWant));
		Game->GetBullets()->ClearAll();
	});
	// Magnet: an orb inside the radius flies in and is collected; one outside keeps falling.
	TSharedRef<int32> XpBefore = MakeShared<int32>(0);
	Then(0.2f, [this, Ship, XpBefore]()
	{
		const float R = Cfg(this).PickupMagnetRadiusM;
		*XpBefore = Pawn()->GetXp();
		Game->GetPickups()->Spawn(EStgPickupKind::BlueOrb, Ship + FVector2D(0.f, R * 0.8f));
		Game->GetPickups()->Spawn(EStgPickupKind::BlueOrb, Ship + FVector2D(0.f, -R * 1.5f));
		Shot(TEXT("BAL1_magnet"));
	});
	Then(0.5f, [this, XpBefore]()
	{
		Check(TEXT("magnet pulls in an orb inside its radius"), Pawn()->GetXp() > *XpBefore, FString::Printf(TEXT("XP %d -> %d"), *XpBefore, Pawn()->GetXp()));
		Check(TEXT("orb outside the radius keeps falling"), Game->GetPickups()->NumOfKind(EStgPickupKind::BlueOrb) == 1,
			FString::Printf(TEXT("%d blue orbs left"), Game->GetPickups()->NumOfKind(EStgPickupKind::BlueOrb)));
	});
}

// ---------------------------------------------------------------- SND: sound effects and music
// Each event plays its own sound, shooting plays once per volley, orbs are rate-limited and chain
// upward, and the music goes space -> boss -> space -> off at game over. Plays are counted even
// with -nosound, so this runs headless like the others.
void UStgScenarioRunner::BuildSND()
{
	Game->bWavesEnabled = false;
	auto A = [this]() { return Game->GetAudio(); };
	struct FCounts { int32 V[(int32)EStgSfx::Count] = {}; int32 R[(int32)EStgSfx::Count] = {}; };
	TSharedRef<FCounts> Base = MakeShared<FCounts>();
	auto Mark = [A, Base]() { for (int32 I = 0; I < (int32)EStgSfx::Count; ++I) { Base->V[I] = A()->GetSfxPlays((EStgSfx)I); Base->R[I] = A()->GetSfxRequests((EStgSfx)I); } };
	auto Plays = [A, Base](EStgSfx S) { return A()->GetSfxPlays(S) - Base->V[(int32)S]; };
	auto Reqs = [A, Base](EStgSfx S) { return A()->GetSfxRequests(S) - Base->R[(int32)S]; };
	auto Others = [Plays](EStgSfx Except)
	{
		int32 N = 0;
		for (int32 I = 0; I < (int32)EStgSfx::Count; ++I) if ((EStgSfx)I != Except) N += Plays((EStgSfx)I);
		return N;
	};

	Then(0.3f, [this, A]()
	{
		int32 Loaded = 0;
		for (int32 I = 0; I < (int32)EStgSfx::Count; ++I) Loaded += A()->GetSfxSound((EStgSfx)I) ? 1 : 0;
		Check(TEXT("every sound effect is loaded"), Loaded == (int32)EStgSfx::Count, FString::Printf(TEXT("%d of %d"), Loaded, (int32)EStgSfx::Count));
		const USoundBase* Space = A()->GetMusicSound(EStgMusic::Space);
		const USoundBase* Boss = A()->GetMusicSound(EStgMusic::Boss);
		Check(TEXT("both music tracks loaded and looping"), Space && Boss && Space->IsLooping() && Boss->IsLooping(),
			FString::Printf(TEXT("space %s, boss %s"), Space ? (Space->IsLooping() ? TEXT("looping") : TEXT("one-shot")) : TEXT("missing"),
				Boss ? (Boss->IsLooping() ? TEXT("looping") : TEXT("one-shot")) : TEXT("missing")));
		Check(TEXT("space music at start"), A()->GetMusic() == EStgMusic::Space, FString::Printf(TEXT("track %d"), (int32)A()->GetMusic()));
		Pawn()->SetGodMode(true);
		Pawn()->DebugSetPosition(FVector2D(-300.f, 0.f));
		Pawn()->DebugSetLevel(15);
	});
	// Shooting: one sound per volley (level 15 fires 18 bullets per volley).
	Then(0.1f, [this, Mark]() { Mark(); Input.bFire = true; });
	Then(1.0f, [this, Plays, Others]()
	{
		Input.bFire = false;
		const float Expected = Cfg(this).PlayerFireRateHz;
		Check(TEXT("one shoot sound per volley"), FMath::Abs(Plays(EStgSfx::Shoot) - Expected) <= 1.f,
			FString::Printf(TEXT("%d shoot sounds in 1 s, %.0f volleys per s"), Plays(EStgSfx::Shoot), Expected));
		Check(TEXT("shooting plays nothing else"), Others(EStgSfx::Shoot) == 0, FString::Printf(TEXT("%d other sounds"), Others(EStgSfx::Shoot)));
	});
	// Orbs: 30 blue + 10 yellow at once share the chime and are rate-limited.
	Then(0.3f, [this, Mark]()
	{
		Mark();
		for (int32 I = 0; I < 40; ++I)
		{
			Game->GetPickups()->Spawn(I < 30 ? EStgPickupKind::BlueOrb : EStgPickupKind::YellowOrb, Pawn()->GetCorePos() + FVector2D(I * 3.f, 0.f));
		}
	});
	Then(0.6f, [this, Plays, Reqs, Others]()
	{
		Check(TEXT("blue and yellow orbs use the orb chime"), Reqs(EStgSfx::Orb) == 40 && Others(EStgSfx::Orb) == 0,
			FString::Printf(TEXT("%d orb requests, %d other sounds"), Reqs(EStgSfx::Orb), Others(EStgSfx::Orb)));
		Check(TEXT("orb chime is rate-limited"), Plays(EStgSfx::Orb) >= 1 && Plays(EStgSfx::Orb) < Reqs(EStgSfx::Orb),
			FString::Printf(TEXT("%d chimes for %d orbs"), Plays(EStgSfx::Orb), Reqs(EStgSfx::Orb)));
	});
	// Orb chain: orbs arriving 0.1 s apart climb in pitch.
	for (int32 I = 0; I < 5; ++I)
	{
		Then(0.1f, [this]() { Game->GetPickups()->Spawn(EStgPickupKind::BlueOrb, Pawn()->GetCorePos()); });
	}
	Then(0.1f, [this, A]()
	{
		Check(TEXT("orb chain rises in pitch"), A()->GetLastSemitones(EStgSfx::Orb) >= 3,
			FString::Printf(TEXT("last chime %d semitones up"), A()->GetLastSemitones(EStgSfx::Orb)));
	});
	// Trophy.
	Then(0.5f, [this, Mark]() { Mark(); Game->GetPickups()->Spawn(EStgPickupKind::Trophy, Pawn()->GetCorePos(), 1); });
	Then(0.3f, [this, Plays, Others]()
	{
		Check(TEXT("trophy sound"), Plays(EStgSfx::Trophy) == 1 && Others(EStgSfx::Trophy) == 0,
			FString::Printf(TEXT("%d trophy, %d other"), Plays(EStgSfx::Trophy), Others(EStgSfx::Trophy)));
	});
	// Player hit: once per damaging hit, none while invulnerable.
	Then(0.1f, [this, Mark, Plays]()
	{
		Mark();
		Pawn()->SetGodMode(false);
		Pawn()->OnCoreHitByBullet(1.f);
		Pawn()->OnCoreHitByBullet(1.f);   // invulnerable now (A4): no damage, no sound
		Pawn()->SetGodMode(true);
		Check(TEXT("player hit sound once (not while invulnerable)"), Plays(EStgSfx::PlayerHit) == 1, FString::Printf(TEXT("%d"), Plays(EStgSfx::PlayerHit)));
	});
	// Enemy explosion.
	Then(0.1f, [this, Mark]() { Mark(); Game->DebugSpawnEnemy(UStgSpecData::EnemySmall, FVector2D(200.f, 0.f)); });
	WaitUntil([this]() { return Game->GetEnemies().Num() == 1 && Game->GetEnemies()[0]->IsSeated(); }, 10.f, [this, Plays]()
	{
		Game->DebugKillAllEnemies();
		Check(TEXT("enemy explosion sound"), Plays(EStgSfx::EnemyExplode) == 1, FString::Printf(TEXT("%d"), Plays(EStgSfx::EnemyExplode)));
	});
	// Bomb.
	Then(0.3f, [this, Mark]() { Mark(); Pawn()->DebugResetBomb(); Input.bBomb = true; });
	Then(0.2f, [this, Plays]()
	{
		Input.bBomb = false;
		Check(TEXT("bomb sound"), Plays(EStgSfx::Bomb) == 1, FString::Printf(TEXT("%d"), Plays(EStgSfx::Bomb)));
	});
	// Boss music, back to space when the boss dies.
	Then(0.3f, [this]() { Game->DebugSetNextBoss(TEXT("boss_shotgun")); Game->DebugStartWave(10); });
	Then(0.2f, [this, A]()
	{
		Check(TEXT("boss music on the boss wave"), A()->GetMusic() == EStgMusic::Boss, FString::Printf(TEXT("track %d"), (int32)A()->GetMusic()));
	});
	WaitUntil([this]() { return Game->GetEnemies().Num() == 1 && Game->GetEnemies()[0]->IsSeated(); }, 10.f, [this, A, Mark]()
	{
		Mark();
		Game->DebugKillAllEnemies();
		Check(TEXT("space music after the boss dies"), A()->GetMusic() == EStgMusic::Space, FString::Printf(TEXT("track %d"), (int32)A()->GetMusic()));
	});
	Then(0.1f, [this, Plays]()
	{
		Check(TEXT("boss explodes too"), Plays(EStgSfx::EnemyExplode) == 1, FString::Printf(TEXT("%d"), Plays(EStgSfx::EnemyExplode)));
	});
	// Game over: the music fades out.
	Then(1.2f, [this]()
	{
		Pawn()->SetGodMode(false);
		Pawn()->DebugSetHp(1.f);
		Pawn()->OnCoreHitByBullet(1000.f);
	});
	Then(0.2f, [this, A]()
	{
		Check(TEXT("music stops at game over"), Game->IsGameOver() && A()->GetMusic() == EStgMusic::None,
			FString::Printf(TEXT("game over %d, track %d"), Game->IsGameOver() ? 1 : 0, (int32)A()->GetMusic()));
	});
}
