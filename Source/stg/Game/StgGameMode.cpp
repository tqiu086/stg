#include "Game/StgGameMode.h"

#include "Core/StgRules.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "DrawDebugHelpers.h"
#include "Engine/DataTable.h"
#include "Engine/World.h"
#include "Game/StgAudio.h"
#include "Game/StgBackgroundScroller.h"
#include "Game/StgBulletManager.h"
#include "Game/StgEnemy.h"
#include "Game/StgPickupManager.h"
#include "Game/StgPlayerController.h"
#include "Game/StgPlayerPawn.h"
#include "Game/StgScenario.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "UI/StgHUD.h"

DEFINE_LOG_CATEGORY_STATIC(LogStgGame, Log, All);

AStgGameMode::AStgGameMode()
{
	PrimaryActorTick.bCanEverTick = true;
	// Ticks while paused only so a scenario can keep running; gameplay itself stops (see Tick).
	PrimaryActorTick.bTickEvenWhenPaused = true;
	DefaultPawnClass = AStgPlayerPawn::StaticClass();
	PlayerControllerClass = AStgPlayerController::StaticClass();
	HUDClass = AStgHUD::StaticClass();
}

AActor* AStgGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	return nullptr; // the pawn places itself at PlayerStartForward (A17)
}

void AStgGameMode::StartPlay()
{
	int32 Seed = 0;
	if (!FParse::Value(FCommandLine::Get(), TEXT("StgSeed="), Seed))
	{
		Seed = FMath::Rand();
	}
	Rng.Initialize(Seed);
	bWavesEnabled = !FParse::Param(FCommandLine::Get(), TEXT("StgNoWaves"));

	FActorSpawnParameters P;
	P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	Bullets = GetWorld()->SpawnActor<AStgBulletManager>(P);
	Pickups = GetWorld()->SpawnActor<AStgPickupManager>(P);
	Audio = NewObject<UStgAudio>(this);
	Audio->Init(GetWorld());

	Super::StartPlay();

	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	Wave = 0;
	WaveDelayLeft = C.WaveClearDelaySeconds;
	int32 StartWaveNumber = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("StgWave="), StartWaveNumber))
	{
		Wave = StartWaveNumber - 1; // StepWaves starts Wave + 1
	}
	FString Boss;
	if (FParse::Value(FCommandLine::Get(), TEXT("StgBoss="), Boss))
	{
		NextBossId = FName(*Boss);
	}

	DrawDebugBorders();
	Audio->SetMusic(EStgMusic::Space);

	// Visual only. -StgNoBackground leaves it out (frame-cost comparisons).
	if (!FParse::Param(FCommandLine::Get(), TEXT("StgNoBackground")))
	{
		Background = GetWorld()->SpawnActor<AStgBackgroundScroller>(P);
	}

	FString ScenarioName;
	if (FParse::Value(FCommandLine::Get(), TEXT("StgScenario="), ScenarioName))
	{
		Scenario = NewObject<UStgScenarioRunner>(this);
		Scenario->Start(this, ScenarioName);
	}
	UE_LOG(LogStgGame, Log, TEXT("Battle started (seed %d, waves %s)"), Seed, bWavesEnabled ? TEXT("on") : TEXT("off"));
}

AStgPlayerPawn* AStgGameMode::GetPlayer() const
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? Cast<AStgPlayerPawn>(PC->GetPawn()) : nullptr;
}

void AStgGameMode::Tick(float Dt)
{
	Super::Tick(Dt);
	if (Scenario) Scenario->Tick(Dt);
	if (GetWorld()->IsPaused()) return;
	AStgPlayerPawn* Player = GetPlayer();
	if (!bGameOver)
	{
		if (Player) Player->Step(Dt, *this);
		for (AStgEnemy* E : EnemyView) E->Step(Dt, *this);
		Bullets->Step(Dt, *this);
		Pickups->Step(Dt, *this);
		RemoveDeadEnemies();
		if (bWavesEnabled) StepWaves(Dt);
	}

	const float Upm = UStgSpecSubsystem::Get(this)->UnitsPerMeter();
	if (Player) Player->SyncRender();
	for (AStgEnemy* E : EnemyView) E->SyncRender(Upm);
	Bullets->SyncRender();
	Pickups->SyncRender();

	if (BombRingLeft > 0.f)
	{
		BombRingLeft -= Dt;
		const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
		DrawDebugCircle(GetWorld(), Stg::ToWorld(BombCenter, Upm, UStgSettings::Get().BeamHeightM), C.BombRadiusM * Upm, 128,
			UStgSettings::Get().BombRingColor.ToFColor(true), false, -1.f, 0, 4.f * Upm, FVector(1, 0, 0), FVector(0, 1, 0), false);
	}
}

// ------------------------------------------------------------------ waves

void AStgGameMode::StepWaves(float Dt)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	if (bWaveActive)
	{
		if (EnemyView.Num() == 0)
		{
			bWaveActive = false;
			WaveDelayLeft = C.WaveClearDelaySeconds;   // A8
		}
		return;
	}
	WaveDelayLeft -= Dt;
	if (WaveDelayLeft <= 0.f)
	{
		StartWave(Wave % C.WavesPerLoop + 1);       // A12: endless loop of waves 1..WavesPerLoop
	}
}

void AStgGameMode::StartWave(int32 WaveNumber)
{
	const UStgSpecData& Spec = UStgSpecSubsystem::Get(this)->Spec();
	const UStgWorldConfig& C = Spec.WorldConfig ? *Spec.WorldConfig : UStgSpecSubsystem::Get(this)->Config();
	const FStgWaveRow* Row = Spec.GetWave(WaveNumber);
	if (!Row) return;
	Wave = WaveNumber;
	bWaveActive = true;

	if (Row->Boss > 0)
	{
		if (NextBossId.IsNone())
		{
			const TArray<FName> Ids = Spec.BossesTable->GetRowNames();
			NextBossId = Ids[Rng.RandRange(0, Ids.Num() - 1)];  // first boss is random
		}
		SpawnBoss(NextBossId);
		Audio->SetMusic(EStgMusic::Boss);
		UE_LOG(LogStgGame, Log, TEXT("Wave %d: boss %s (defeats %d)"), Wave, *NextBossId.ToString(), BossDefeats);
		return;
	}

	Audio->SetMusic(EStgMusic::Space);
	TArray<FName> Types;
	const TPair<FName, int32> Counts[] = {
		{ UStgSpecData::EnemySmall, Row->Small }, { UStgSpecData::EnemyMedium, Row->Medium },
		{ UStgSpecData::EnemyLarge, Row->Large }, { UStgSpecData::EnemyGiant, Row->Giant } };
	for (const TPair<FName, int32>& Pair : Counts)
	{
		for (int32 I = 0; I < Pair.Value; ++I) Types.Add(Pair.Key);
	}
	TArray<float> Radii;
	for (FName T : Types) Radii.Add(Spec.GetEnemy(T)->Size_m * 0.5f);

	bool bAllFit = true;
	const TArray<FVector2D> Seats = StgRules::PlaceSeats(Radii, C.EnemySeatLateralHalfM, C.EnemySeatForwardMinM, C.EnemySeatForwardMaxM,
		C.EnemySeatMinGapM, Rng, bAllFit);
	if (!bAllFit)
	{
		UE_LOG(LogStgGame, Warning, TEXT("Wave %d: could not seat every enemy with the %g m gap"), Wave, C.EnemySeatMinGapM);
	}
	for (int32 I = 0; I < Types.Num(); ++I)
	{
		AStgEnemy* E = GetWorld()->SpawnActor<AStgEnemy>();
		// Spawn fully above the camera view (section 2), straight above the seat.
		const float SpawnX = UStgSpecSubsystem::Get(this)->SpawnForwardM(Radii[I]);
		E->InitNormal(Types[I], *Spec.GetEnemy(Types[I]), FVector2D(SpawnX, Seats[I].Y), Seats[I], BossDefeats, Rng.RandHelper(MAX_int32));
		Enemies.Add(E);
		EnemyView.Add(E);
	}
	UE_LOG(LogStgGame, Log, TEXT("Wave %d: %d enemies (defeats %d)"), Wave, Types.Num(), BossDefeats);
}

void AStgGameMode::SpawnBoss(FName BossId)
{
	const UStgSpecData& Spec = UStgSpecSubsystem::Get(this)->Spec();
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const FStgBossRow* Row = Spec.GetBoss(BossId);
	if (!Row) return;
	const FVector2D Seat((C.EnemySeatForwardMinM + C.EnemySeatForwardMaxM) * 0.5f, 0.f); // A23
	AStgEnemy* E = GetWorld()->SpawnActor<AStgEnemy>();
	E->InitBoss(BossId, *Row, FVector2D(UStgSpecSubsystem::Get(this)->SpawnForwardM(Row->Size_m * 0.5f), 0.f), Seat, BossDefeats, GetOwnBossDefeats(BossId), Rng.RandHelper(MAX_int32));
	Enemies.Add(E);
	EnemyView.Add(E);
}

void AStgGameMode::RemoveDeadEnemies()
{
	for (int32 I = Enemies.Num() - 1; I >= 0; --I)
	{
		if (!Enemies[I] || !Enemies[I]->IsAlive())
		{
			if (Enemies[I]) Enemies[I]->Destroy();
			Enemies.RemoveAt(I);
		}
	}
	EnemyView.Reset();
	for (AStgEnemy* E : Enemies) EnemyView.Add(E);
}

// ------------------------------------------------------------------ hits, kills, drops

void AStgGameMode::OnPlayerBulletHitEnemy(AStgEnemy* Enemy, const FVector2D& HitPosM, float Damage)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgPlayerPawn* Player = GetPlayer();
	// Yellow orb if the core is within the pickup magnet range of the enemy hull edge (A3, A25), else blue.
	const bool bYellow = Player && FVector2D::Distance(Player->GetCorePos(), Enemy->GetPos()) - Enemy->GetRadius() <= C.PickupMagnetRadiusM;
	Pickups->Spawn(bYellow ? EStgPickupKind::YellowOrb : EStgPickupKind::BlueOrb, HitPosM);
	if (C.bTrophyDropOnHit)
	{
		RollTrophy(Enemy, HitPosM);
	}
	if (Enemy->ApplyDamage(Damage))
	{
		OnEnemyKilled(Enemy);
	}
}

void AStgGameMode::DamageEnemiesInBeam(const FVector2D& A, const FVector2D& B, float HalfWidthM, float Damage)
{
	for (AStgEnemy* E : EnemyView)
	{
		if (E->CanBeHit() && Stg::PointSegmentDistance(E->GetPos(), A, B) <= HalfWidthM + E->GetRadius())   // A26
		{
			if (E->ApplyDamage(Damage)) OnEnemyKilled(E);
		}
	}
}

void AStgGameMode::DetonateBomb(float Damage)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgPlayerPawn* Player = GetPlayer();
	BombCenter = FVector2D(0.f, Player ? Player->GetCameraLateralM() : 0.f); // the window center
	BombRingLeft = UStgSettings::Get().BombRingSeconds;
	Audio->PlaySfx(EStgSfx::Bomb);
	const int32 Cleared = Bullets->ClearEnemyBulletsInCircle(BombCenter, C.BombRadiusM);
	for (AStgEnemy* E : EnemyView)
	{
		if (E->CanBeHit() && FVector2D::Distance(E->GetPos(), BombCenter) - E->GetRadius() <= C.BombRadiusM)   // A26
		{
			if (E->ApplyDamage(Damage)) OnEnemyKilled(E);   // A13: instant damage; giant lasers stay
		}
	}
	UE_LOG(LogStgGame, Log, TEXT("Bomb: %g damage, %d bullets cleared"), Damage, Cleared);
}

void AStgGameMode::RollTrophy(const AStgEnemy* Enemy, const FVector2D& PosM)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	if (Enemy->CanDropTrophy() && Rng.FRand() < C.TrophyDropChance)
	{
		DropTrophy(PosM);
	}
}

void AStgGameMode::DropTrophy(const FVector2D& PosM)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const AStgPlayerPawn* Player = GetPlayer();
	// The trophy's form matches the player's trophy level when it dropped (level 6 uses form 5).
	Pickups->Spawn(EStgPickupKind::Trophy, PosM, StgRules::TrophyFormForLevel(C, Player ? Player->GetTrophyLevel() : 1));
}

void AStgGameMode::OnEnemyKilled(AStgEnemy* Enemy)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	if (AStgPlayerPawn* Player = GetPlayer())
	{
		Player->AddScore(Enemy->GetScore());
	}
	Audio->PlaySfx(EStgSfx::EnemyExplode, Enemy->IsBoss() ? UStgSettings::Get().BossExplodePitch : 1.f);
	if (Enemy->IsBoss())
	{
		Audio->SetMusic(EStgMusic::Space);   // back to the space track as soon as the boss dies
		// Boss drops BossTrophyDrops trophies across its width (A23), then the loop scales up.
		for (int32 I = 0; I < C.BossTrophyDrops; ++I)
		{
			const float T = C.BossTrophyDrops > 1 ? (float)I / (C.BossTrophyDrops - 1) : 0.5f;
			DropTrophy(Enemy->GetPos() + FVector2D(0.f, (T - 0.5f) * 2.f * Enemy->GetRadius()));
		}
		const FName Id = Enemy->GetTypeId();
		++BossDefeats;
		OwnBossDefeats.FindOrAdd(Id)++;
		// Bosses alternate: next time, the first boss that is not this one.
		for (const FName& Other : UStgSpecSubsystem::Get(this)->Spec().BossesTable->GetRowNames())
		{
			if (Other != Id) { NextBossId = Other; break; }
		}
		UE_LOG(LogStgGame, Log, TEXT("Boss %s defeated: shared defeats %d, own %d, next boss %s"),
			*Id.ToString(), BossDefeats, OwnBossDefeats[Id], *NextBossId.ToString());
	}
	else if (!C.bTrophyDropOnHit)
	{
		RollTrophy(Enemy, Enemy->GetPos());   // A6: one roll on kill
	}
}

// ------------------------------------------------------------------ game over

void AStgGameMode::HandlePlayerDeath()
{
	if (bGameOver) return;
	bGameOver = true;
	Audio->SetMusic(EStgMusic::None);   // fades out
	UE_LOG(LogStgGame, Log, TEXT("Game over: score %d"), GetPlayer() ? GetPlayer()->GetScore() : 0);
	if (AStgPlayerController* PC = Cast<AStgPlayerController>(GetWorld()->GetFirstPlayerController()))
	{
		PC->OnGameOver();
	}
}

void AStgGameMode::SetGamePaused(bool bPaused)
{
	if (bGameOver && bPaused) return;
	UGameplayStatics::SetGamePaused(this, bPaused);
	Audio->SetPaused(bPaused);
}

bool AStgGameMode::IsGamePaused() const
{
	return GetWorld() && GetWorld()->IsPaused();
}

void AStgGameMode::Retry()
{
	SetGamePaused(false);
	UGameplayStatics::OpenLevel(this, FName(*UGameplayStatics::GetCurrentLevelName(this)));
}

// ------------------------------------------------------------------ debug

void AStgGameMode::DebugKillAllEnemies()
{
	for (AStgEnemy* E : EnemyView)
	{
		if (E->IsAlive() && E->ApplyDamage(E->GetHp())) OnEnemyKilled(E);
	}
}

void AStgGameMode::DebugStartWave(int32 WaveNumber)
{
	for (AStgEnemy* E : Enemies) if (E) E->Destroy();
	Enemies.Reset();
	EnemyView.Reset();
	Bullets->ClearAll();
	StartWave(WaveNumber);
}

AStgEnemy* AStgGameMode::DebugSpawnEnemy(FName Type, const FVector2D& SeatM)
{
	const UStgSpecData& Spec = UStgSpecSubsystem::Get(this)->Spec();
	const FStgEnemyRow* Row = Spec.GetEnemy(Type);
	if (!Row) return nullptr;
	AStgEnemy* E = GetWorld()->SpawnActor<AStgEnemy>();
	E->InitNormal(Type, *Row, FVector2D(UStgSpecSubsystem::Get(this)->SpawnForwardM(Row->Size_m * 0.5f), SeatM.Y), SeatM, BossDefeats, Rng.RandHelper(MAX_int32));
	Enemies.Add(E);
	EnemyView.Add(E);
	return E;
}

void AStgGameMode::DrawDebugBorders() const
{
	if (!UStgSettings::Get().bDrawDebugBorders && !FParse::Param(FCommandLine::Get(), TEXT("StgDebugBorders"))) return;
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const float Upm = C.UnitsPerMeter;
	const UStgSettings& S = UStgSettings::Get();
	auto Rect = [&](float X0, float X1, float Y0, float Y1, const FLinearColor& Color, float ThickM)
	{
		const FVector P[] = { FVector(X0, Y0, 0), FVector(X1, Y0, 0), FVector(X1, Y1, 0), FVector(X0, Y1, 0) };
		for (int32 I = 0; I < 4; ++I)
		{
			DrawDebugLine(GetWorld(), P[I] * Upm, P[(I + 1) % 4] * Upm, Color.ToFColor(true), true, -1.f, 0, ThickM * Upm);
		}
	};
	// Battlefield (wider than the window), the player's move limits, and the enemy seating zone.
	Rect(-C.FieldHeightM * 0.5f, C.FieldHeightM * 0.5f, -C.FieldWidthM * 0.5f, C.FieldWidthM * 0.5f, S.FieldBorderColor, 4.f);
	Rect(-C.PlayerMoveLimitForwardM, C.PlayerMoveLimitForwardM, -C.PlayerMoveLimitLateralM, C.PlayerMoveLimitLateralM, S.MoveLimitColor, 3.f);
	Rect(C.EnemySeatForwardMinM, C.EnemySeatForwardMaxM, -C.EnemySeatLateralHalfM, C.EnemySeatLateralHalfM, S.SeatZoneColor, 3.f);
}
