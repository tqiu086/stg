// Automation tests for the pure rule functions (StgRules), with numbers from GAME_SPEC.md.
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/StgRules.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Math/RandomStream.h"

namespace StgRulesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	static UStgSpecData* Load(FAutomationTestBase& Test)
	{
		TArray<FString> Problems;
		UStgSpecData* D = UStgSpecData::LoadFromCsvDirectory(nullptr, UStgSpecData::DefaultCsvDirectory(), Problems);
		for (const FString& P : Problems) Test.AddError(P);
		return D;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgScalingTest, "Stg.Rules.BossDefeatScaling", StgRulesTests::Flags)
bool FStgScalingTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	const FStgEnemyRow& Small = *D->GetEnemy(UStgSpecData::EnemySmall);
	const FStgEnemyRow& Medium = *D->GetEnemy(UStgSpecData::EnemyMedium);
	const FStgEnemyRow& Large = *D->GetEnemy(UStgSpecData::EnemyLarge);
	const FStgEnemyRow& Giant = *D->GetEnemy(UStgSpecData::EnemyGiant);
	const FStgBossRow& Shotgun = *D->GetBoss(TEXT("boss_shotgun"));
	const FStgBossRow& MachineGun = *D->GetBoss(TEXT("boss_machinegun"));
	constexpr float Tol = 1e-4f;

	// HP: small +5, medium +10, large +15, giant +20 per defeat, no cap.
	// HP growth per boss defeat: x10 in v0.5, x7 more in v0.6 (small +350, medium +700, large +1050, giant +1400).
	// v0.7: giant HP x3 (base 360, +4200 per defeat).
	TestEqual(TEXT("small HP @0"), StgRules::EnemyHp(Small, 0), 10);
	TestEqual(TEXT("small HP @3"), StgRules::EnemyHp(Small, 3), 1060);
	TestEqual(TEXT("medium HP @2"), StgRules::EnemyHp(Medium, 2), 1440);
	TestEqual(TEXT("large HP @1"), StgRules::EnemyHp(Large, 1), 1130);
	TestEqual(TEXT("giant HP @0"), StgRules::EnemyHp(Giant, 0), 360);
	TestEqual(TEXT("giant HP @10"), StgRules::EnemyHp(Giant, 10), 42360);

	// Intervals: -0.1 s per defeat; floors small 0.5, medium/large 0.1.
	TestEqual(TEXT("small long @0"), StgRules::EnemyLongInterval(Small, C, 0), 2.0f, Tol);
	TestEqual(TEXT("small long @5"), StgRules::EnemyLongInterval(Small, C, 5), 1.5f, Tol);
	TestEqual(TEXT("small long floor @15"), StgRules::EnemyLongInterval(Small, C, 15), 0.5f, Tol);
	TestEqual(TEXT("small long floor @40"), StgRules::EnemyLongInterval(Small, C, 40), 0.5f, Tol);
	TestEqual(TEXT("medium round @4"), StgRules::EnemyRoundInterval(Medium, C, 4), 0.6f, Tol);
	TestEqual(TEXT("medium round floor @9"), StgRules::EnemyRoundInterval(Medium, C, 9), 0.1f, Tol);
	TestEqual(TEXT("medium round floor @30"), StgRules::EnemyRoundInterval(Medium, C, 30), 0.1f, Tol);
	TestEqual(TEXT("large round @3"), StgRules::EnemyRoundInterval(Large, C, 3), 0.2f, Tol);
	TestEqual(TEXT("large round floor @6"), StgRules::EnemyRoundInterval(Large, C, 6), 0.1f, Tol);
	TestEqual(TEXT("large long @5"), StgRules::EnemyLongInterval(Large, C, 5), 0.5f, Tol);
	TestEqual(TEXT("large long floor @12"), StgRules::EnemyLongInterval(Large, C, 12), 0.1f, Tol);

	// Bullet damage +5 per defeat (base 5, no cap); laser tick +2; laser cooldown -2 s, min 2 s.
	TestEqual(TEXT("bullet damage @0 (v0.6: base 10)"), StgRules::EnemyBulletDamage(C, 0), 10);
	TestEqual(TEXT("bullet damage @4 (v0.6: +20 per defeat)"), StgRules::EnemyBulletDamage(C, 4), 90);
	TestEqual(TEXT("giant tick @0"), StgRules::EnemyLaserTickDamage(Giant, 0), 2);
	TestEqual(TEXT("giant tick @3"), StgRules::EnemyLaserTickDamage(Giant, 3), 8);
	TestEqual(TEXT("giant cooldown @0"), StgRules::EnemyLaserCooldown(Giant, 0), 10.f, Tol);
	TestEqual(TEXT("giant cooldown @2"), StgRules::EnemyLaserCooldown(Giant, 2), 6.f, Tol);
	TestEqual(TEXT("giant cooldown floor @4"), StgRules::EnemyLaserCooldown(Giant, 4), 2.f, Tol);
	TestEqual(TEXT("giant cooldown floor @9"), StgRules::EnemyLaserCooldown(Giant, 9), 2.f, Tol);

	// Bosses: fixed HP (A11); own interval -0.2 s per own defeat, floor 0.5 s.
	TestEqual(TEXT("boss HP @0 (v0.6: x9)"), StgRules::BossHp(Shotgun, 0), 16200);
	TestEqual(TEXT("boss HP @7 (A11: no growth)"), StgRules::BossHp(MachineGun, 7), 16200);
	// v0.8: aimed shot every 1.5 s (was 3 s), 3 long bullets 10 deg apart.
	TestEqual(TEXT("shotgun aimed @0 (v0.8: 1.5 s)"), StgRules::BossAimedInterval(Shotgun, 0), 1.5f, Tol);
	TestEqual(TEXT("shotgun aimed @2"), StgRules::BossAimedInterval(Shotgun, 2), 1.1f, Tol);
	TestEqual(TEXT("shotgun aimed floor @5"), StgRules::BossAimedInterval(Shotgun, 5), 0.5f, Tol);
	TestEqual(TEXT("shotgun aimed floor @13"), StgRules::BossAimedInterval(Shotgun, 13), 0.5f, Tol);
	const TArray<float> Spread = StgRules::BossAimedSpreadDeg(Shotgun);
	if (TestEqual(TEXT("shotgun aimed bullets per shot (v0.8)"), Spread.Num(), 3))
	{
		TestEqual(TEXT("aimed spread left"), Spread[0], -10.f, Tol);
		TestEqual(TEXT("aimed spread middle hits the player"), Spread[1], 0.f, Tol);
		TestEqual(TEXT("aimed spread right"), Spread[2], 10.f, Tol);
	}
	TestEqual(TEXT("machine-gun boss has no aimed spread"), StgRules::BossAimedSpreadDeg(MachineGun).Num(), 0);
	// v1.1 crossfire grid: 80 m apart, 30 deg, a dash every 0.25 s; see FStgBossGridTest for the geometry.
	TestEqual(TEXT("shotgun boss has no grid"), StgRules::ScreenGridCannons(Shotgun, 200.f, 670.f, -550.f, -555.f, 555.f).Num(), 0);
	TestEqual(TEXT("mg random round @0"), StgRules::BossRandomRoundInterval(MachineGun, 0), 1.0f, Tol);
	TestEqual(TEXT("mg random round @2"), StgRules::BossRandomRoundInterval(MachineGun, 2), 0.6f, Tol);
	TestEqual(TEXT("mg random round floor @3"), StgRules::BossRandomRoundInterval(MachineGun, 3), 0.5f, Tol);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgXpTest, "Stg.Rules.XpAndLevels", StgRulesTests::Flags)
bool FStgXpTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;

	// v0.7: XP per level x6 of the draft (600 / 1500 / 3000 / 6000 / 12000; 57300 in total).
	FStgXpResult R = StgRules::AddXp(*D, 1, 0, 599);
	TestEqual(TEXT("599 XP stays level 1"), R.Level, 1);
	R = StgRules::AddXp(*D, 1, 599, 1);
	TestTrue(TEXT("600 XP -> level 2, 0 XP"), R.Level == 2 && R.Xp == 0);
	TestEqual(TEXT("level-up raises max HP by 50 (A5)"), R.MaxHpGain, 50);

	R = StgRules::AddXp(*D, 1, 0, 57300);
	TestTrue(TEXT("57300 XP from level 1 reaches 15 exactly"), R.Level == 15 && R.Xp == 0);
	TestEqual(TEXT("14 level-ups"), R.LevelsGained, 14);
	TestEqual(TEXT("max HP gain 1 -> 15"), R.MaxHpGain, 700);
	R = StgRules::AddXp(*D, 1, 0, 57299);
	TestEqual(TEXT("57299 XP stops at 14"), R.Level, 14);
	R = StgRules::AddXp(*D, 3, 0, 2100);
	TestTrue(TEXT("tier change: 600 (L3) + 1500 (L4) -> L5"), R.Level == 5 && R.Xp == 0);
	R = StgRules::AddXp(*D, 15, 0, 10000);
	TestEqual(TEXT("level 15 is the max"), R.Level, 15);

	const UStgWorldConfig& C = *D->WorldConfig;
	TestEqual(TEXT("trophy multiplier 3"), StgRules::TrophyMultiplier(3), 3);
	TestEqual(TEXT("trophy clamp low"), StgRules::ClampTrophyLevel(C, 0), 1);
	TestEqual(TEXT("trophy clamp high"), StgRules::ClampTrophyLevel(C, 9), 6);
	TestEqual(TEXT("trophy level 6 uses form 5"), StgRules::TrophyFormForLevel(C, 6), 5);
	TestEqual(TEXT("trophy level 2 uses form 2"), StgRules::TrophyFormForLevel(C, 2), 2);
	TestEqual(TEXT("bomb cooldown L1"), StgRules::BombCooldown(*D, 1), 120.f);
	TestEqual(TEXT("bomb cooldown L15"), StgRules::BombCooldown(*D, 15), 50.f);

	// v0.7: ship size +0.25 per form (every 3 levels); the core radius stays PlayerCoreRadius.
	TestEqual(TEXT("hull radius L1 (form 1)"), StgRules::PlayerHullRadius(*D->GetPlayerLevel(1), C), 18.f);
	TestEqual(TEXT("hull radius L3 (still form 1)"), StgRules::PlayerHullRadius(*D->GetPlayerLevel(3), C), 18.f);
	TestEqual(TEXT("hull radius L4 (form 2, x1.25)"), StgRules::PlayerHullRadius(*D->GetPlayerLevel(4), C), 22.5f);
	TestEqual(TEXT("hull radius L15 (form 5, x2)"), StgRules::PlayerHullRadius(*D->GetPlayerLevel(15), C), 36.f);
	TestEqual(TEXT("core radius does not scale"), C.PlayerCoreRadiusM, 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgLanesTest, "Stg.Rules.MachineGunLanes", StgRulesTests::Flags)
bool FStgLanesTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;
	const float Spacing = D->WorldConfig->PlayerLaneSpacingM;
	struct FCase { int32 Level; int32 Vertical; int32 PerSide; };
	// Spec 3: 1: 1 vertical. 3: 2. 6: 4. 9: 4 + 2 per side. 12: 6 + 3 per side. 15: 6 + 6 per side.
	for (const FCase& K : { FCase{ 1, 1, 0 }, FCase{ 3, 2, 0 }, FCase{ 6, 4, 0 }, FCase{ 9, 4, 2 }, FCase{ 12, 6, 3 }, FCase{ 15, 6, 6 } })
	{
		const TArray<FStgLane> L = StgRules::PlayerLanes(*D->GetPlayerLevel(K.Level), Spacing);
		int32 V = 0, Plus = 0, Minus = 0;
		for (const FStgLane& Lane : L)
		{
			V += Lane.AngleDeg == 0.f ? 1 : 0;
			Plus += FMath::IsNearlyEqual(Lane.AngleDeg, 15.f) ? 1 : 0;
			Minus += FMath::IsNearlyEqual(Lane.AngleDeg, -15.f) ? 1 : 0;
		}
		TestTrue(FString::Printf(TEXT("L%d: %d vertical, %d at +15, %d at -15"), K.Level, V, Plus, Minus),
			V == K.Vertical && Plus == K.PerSide && Minus == K.PerSide);
	}
	const TArray<FStgLane> L3 = StgRules::PlayerLanes(*D->GetPlayerLevel(3), Spacing);
	TestEqual(TEXT("L3 lanes are 10 m apart"), FMath::Abs(L3[1].LateralM - L3[0].LateralM), 10.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgSeatsTest, "Stg.Rules.Seating", StgRulesTests::Flags)
bool FStgSeatsTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	// Every wave composition, many seeds: all fit with the gap, inside the zone.
	for (int32 Wave = 1; Wave <= C.WavesPerLoop; ++Wave)
	{
		const FStgWaveRow& W = *D->GetWave(Wave);
		TArray<float> Radii;
		auto Add = [&](FName T, int32 N) { for (int32 I = 0; I < N; ++I) Radii.Add(D->GetEnemy(T)->Size_m * 0.5f); };
		Add(UStgSpecData::EnemySmall, W.Small);
		Add(UStgSpecData::EnemyMedium, W.Medium);
		Add(UStgSpecData::EnemyLarge, W.Large);
		Add(UStgSpecData::EnemyGiant, W.Giant);
		if (Radii.Num() == 0) continue;
		int32 Failures = 0;
		for (int32 Seed = 1; Seed <= 200; ++Seed)
		{
			FRandomStream S(Seed);
			bool bFit = false;
			const TArray<FVector2D> P = StgRules::PlaceSeats(Radii, C.EnemySeatLateralHalfM, C.EnemySeatForwardMinM, C.EnemySeatForwardMaxM, C.EnemySeatMinGapM, S, bFit);
			bool bOk = bFit;
			for (int32 I = 0; I < P.Num(); ++I)
			{
				bOk &= P[I].X >= C.EnemySeatForwardMinM && P[I].X <= C.EnemySeatForwardMaxM && FMath::Abs(P[I].Y) <= C.EnemySeatLateralHalfM;
				for (int32 J = I + 1; J < P.Num(); ++J)
				{
					bOk &= FVector2D::Distance(P[I], P[J]) - Radii[I] - Radii[J] >= C.EnemySeatMinGapM - 1e-3f;
				}
			}
			Failures += bOk ? 0 : 1;
		}
		TestEqual(FString::Printf(TEXT("wave %d seats fit with the gap (200 seeds)"), Wave), Failures, 0);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgPickupMagnetTest, "Stg.Rules.PickupMagnet", StgRulesTests::Flags)
bool FStgPickupMagnetTest::RunTest(const FString&)
{
	// A7 fall 120 m/s, A25 magnet 150 m at 600 m/s; one 60 fps step.
	const float Dt = 1.f / 60.f;
	const FVector2D Ship(-300.f, 0.f);
	TestTrue(TEXT("outside the radius: falls"), StgRules::StepPickup(FVector2D(0.f, 0.f), true, Ship, 120.f, 150.f, 600.f, Dt).Equals(FVector2D(-2.f, 0.f), 1e-3f));
	TestTrue(TEXT("no ship (dead): falls"), StgRules::StepPickup(FVector2D(-250.f, 0.f), false, Ship, 120.f, 150.f, 600.f, Dt).Equals(FVector2D(-252.f, 0.f), 1e-3f));
	const FVector2D Pulled = StgRules::StepPickup(FVector2D(-200.f, 0.f), true, Ship, 120.f, 150.f, 600.f, Dt);
	TestTrue(TEXT("inside the radius: 10 m toward the ship"), Pulled.Equals(FVector2D(-210.f, 0.f), 1e-3f));
	const FVector2D Side = StgRules::StepPickup(FVector2D(-300.f, 100.f), true, Ship, 120.f, 150.f, 600.f, Dt);
	TestTrue(TEXT("pulled sideways too"), Side.Equals(FVector2D(-300.f, 90.f), 1e-3f));
	TestTrue(TEXT("never overshoots"), StgRules::StepPickup(FVector2D(-295.f, 0.f), true, Ship, 120.f, 150.f, 600.f, Dt).Equals(Ship, 1e-4f));
	return true;
}

#endif

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgSfxGateTest, "Stg.Rules.SfxGate", StgRulesTests::Flags)
bool FStgSfxGateTest::RunTest(const FString&)
{
	// Orb settings from UStgSettings: 0.05 s rate limit, chain resets after 0.35 s, up to 12 semitones.
	constexpr float Gap = 0.05f, Reset = 0.35f;
	constexpr int32 Max = 12;
	FStgSfxGate G;
	int32 Semi = -1;
	TestTrue(TEXT("first orb plays"), StgRules::SfxGateStep(G, 10.0, Gap, Reset, Max, Semi));
	TestEqual(TEXT("first orb at base pitch"), Semi, 0);
	TestFalse(TEXT("second orb in the same frame is dropped"), StgRules::SfxGateStep(G, 10.0, Gap, Reset, Max, Semi));
	TestFalse(TEXT("orb 0.03 s later is dropped (rate limit)"), StgRules::SfxGateStep(G, 10.03, Gap, Reset, Max, Semi));
	TestTrue(TEXT("orb 0.06 s later plays"), StgRules::SfxGateStep(G, 10.06, Gap, Reset, Max, Semi));
	TestEqual(TEXT("chained orb one semitone up"), Semi, 1);

	// A steady stream climbs one semitone per play, capped at an octave.
	double T = 10.06;
	for (int32 I = 0; I < 20; ++I)
	{
		T += 0.1;
		StgRules::SfxGateStep(G, T, Gap, Reset, Max, Semi);
	}
	TestEqual(TEXT("chain capped at 12 semitones"), Semi, 12);
	TestTrue(TEXT("after a 0.5 s pause the orb plays"), StgRules::SfxGateStep(G, T + 0.5, Gap, Reset, Max, Semi));
	TestEqual(TEXT("chain restarts at base pitch after a pause"), Semi, 0);

	// Dropped requests still keep a chain alive: orbs every 0.02 s for 1 s never pause long enough to reset.
	FStgSfxGate S;
	int32 PlaysN = 0, LastPlayedSemi = -1;
	for (int32 I = 0; I <= 50; ++I)
	{
		if (StgRules::SfxGateStep(S, 20.0 + I * 0.02, Gap, Reset, Max, Semi)) { ++PlaysN; LastPlayedSemi = Semi; }
	}
	TestTrue(TEXT("rate limit: 51 orbs in 1 s give at most 21 chimes"), PlaysN <= 21 && PlaysN >= 15);
	TestEqual(TEXT("dense stream still chains to the cap"), LastPlayedSemi, 12);

	// No chain (ChainResetS 0): always base pitch.
	FStgSfxGate N;
	StgRules::SfxGateStep(N, 1.0, 0.f, 0.f, 0, Semi);
	StgRules::SfxGateStep(N, 1.01, 0.f, 0.f, 0, Semi);
	TestEqual(TEXT("no chain without ChainResetSeconds"), Semi, 0);

	TestEqual(TEXT("12 semitones = octave"), StgRules::SemitonesToPitch(12.f), 2.f, 1e-4f);
	TestEqual(TEXT("0 semitones = 1"), StgRules::SemitonesToPitch(0.f), 1.f, 1e-6f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgBossGridTest, "Stg.Rules.ScreenGrid", StgRulesTests::Flags)
bool FStgBossGridTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;
	const FStgBossRow& Row = *D->GetBoss(TEXT("boss_machinegun"));
	const float Speed = D->GetBullet(TEXT("enemy_long"))->Speed_mps;
	// The game's box with the default camera centered: cannons at forward 670, cull bottom -550, view +/-555.
	constexpr float Top = 670.f, Bottom = -550.f, Left = -555.f, Right = 555.f, Tol = 0.01f;
	const TArray<FStgGridCannon> Cannons = StgRules::ScreenGridCannons(Row, Speed, Top, Bottom, Left, Right);
	const float TanT = FMath::Tan(FMath::DegreesToRadians(Row.ScreenGridAngle_deg));

	int32 PerFamily[2] = {}, SideEntries = 0, Bad = 0, OffLine = 0;
	for (const FStgGridCannon& C : Cannons)
	{
		++PerFamily[C.Family];
		const bool bOnTop = FMath::IsNearlyEqual(C.PosM.X, Top, Tol) && C.PosM.Y >= Left - Tol && C.PosM.Y <= Right + Tol;
		const bool bOnSide = FMath::IsNearlyEqual(C.PosM.Y, C.Family == 0 ? Right : Left, Tol) && C.PosM.X <= Top + Tol && C.PosM.X >= Bottom - Tol;
		Bad += (bOnTop && C.PhaseS == 0.f) || (bOnSide && C.PhaseS > 0.f) ? 0 : 1;
		SideEntries += bOnSide && !bOnTop ? 1 : 0;
		// Each cannon is on its line: lateral at TopM = k x spacing (+ half for family 0); the virtual
		// cannon there plus PhaseS of travel lands exactly on this cannon.
		const float Y0 = C.LineIndex * Row.ScreenGridSpacing_m + (C.Family == 0 ? 0.5f * Row.ScreenGridSpacing_m : 0.f);
		const FVector2D Virtual = FVector2D(Top, Y0) + Stg::DirFromDeg(C.AngleDeg) * (Speed * C.PhaseS);
		OffLine += Virtual.Equals(C.PosM, 0.05f) ? 0 : 1;
	}
	TestTrue(TEXT("both line families have cannons"), PerFamily[0] >= 20 && PerFamily[1] >= 20);
	TestEqual(TEXT("every cannon sits on the box edge (top: phase 0, side: phase > 0)"), Bad, 0);
	TestTrue(TEXT("lines heading for the bottom corners enter from the sides"), SideEntries > 10);
	TestEqual(TEXT("every cannon is on its fixed line and in step with it"), OffLine, 0);

	// Directions: family 0 drifts toward -Y, family 1 toward +Y, both GridAngle from straight down.
	for (const FStgGridCannon& C : Cannons)
	{
		const FVector2D Dir = Stg::DirFromDeg(C.AngleDeg);
		if (!(Dir.X < 0.f && (C.Family == 0 ? Dir.Y < 0.f : Dir.Y > 0.f))) { AddError(TEXT("wrong grid direction")); break; }
	}
	// It is a grid at the player's row too (forward -300): both families' lines span the whole window width.
	float Min[2] = { 1e9f, 1e9f }, Max[2] = { -1e9f, -1e9f };
	for (const FStgGridCannon& C : Cannons)
	{
		const float Y0 = C.LineIndex * Row.ScreenGridSpacing_m + (C.Family == 0 ? 0.5f * Row.ScreenGridSpacing_m : 0.f);
		const float Y = Y0 + (C.Family == 0 ? -1.f : 1.f) * (Top - (-300.f)) * TanT;
		Min[C.Family] = FMath::Min(Min[C.Family], Y);
		Max[C.Family] = FMath::Max(Max[C.Family], Y);
	}
	TestTrue(TEXT("family 0 crosses the whole window at the player row"), Min[0] <= -400.f && Max[0] >= 400.f);
	TestTrue(TEXT("family 1 crosses the whole window at the player row"), Min[1] <= -400.f && Max[1] >= 400.f);
	// Room between parallel lines for the core: 80 x cos 30 = 69.3 m apart.
	TestEqual(TEXT("perpendicular distance between parallel lines"), Row.ScreenGridSpacing_m * FMath::Cos(FMath::DegreesToRadians(Row.ScreenGridAngle_deg)), 69.282f, 0.01f);

	// Shots: a cannon with phase 0.1 s, interval 0.25 s, stepped at 60 fps for 1 s fires at 0.1, 0.35,
	// 0.6, 0.85 s; each shot's age is under one frame.
	FStgGridCannon One;
	One.PhaseS = 0.1f;
	int32 Shots = 0;
	float MaxAge = 0.f;
	double Clock = 0.0;
	const float Dt = 1.f / 60.f;
	for (int32 F = 0; F < 60; ++F)
	{
		Clock += Dt;
		StgRules::GridShots(One, Row.ScreenGridInterval_s, Clock, Dt, [&](float Age) { ++Shots; MaxAge = FMath::Max(MaxAge, Age); });
	}
	TestEqual(TEXT("4 shots in 1 s with phase 0.1 s"), Shots, 4);
	TestTrue(TEXT("each shot younger than one frame"), MaxAge < Dt + 1e-4f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgBossGridPhaseTest, "Stg.Rules.BossGridPhase", StgRulesTests::Flags)
bool FStgBossGridPhaseTest::RunTest(const FString&)
{
	UStgSpecData* D = StgRulesTests::Load(*this);
	if (!D) return false;
	const FStgBossRow& Mg = *D->GetBoss(TEXT("boss_machinegun"));
	const FStgBossRow& Shotgun = *D->GetBoss(TEXT("boss_shotgun"));
	// v1.2: 10 s boss grid, then 14 s screen grid, repeating with no pause.
	auto Phase = [&](double T) { return (int32)StgRules::BossGridPhaseAt(Mg, T); };
	TestEqual(TEXT("boss grid at 0 s"), Phase(0.0), (int32)EStgGridPhase::Boss);
	TestEqual(TEXT("boss grid at 9.99 s"), Phase(9.99), (int32)EStgGridPhase::Boss);
	TestEqual(TEXT("screen grid at 10 s"), Phase(10.0), (int32)EStgGridPhase::Screen);
	TestEqual(TEXT("screen grid at 23.99 s"), Phase(23.99), (int32)EStgGridPhase::Screen);
	TestEqual(TEXT("boss grid again at 24 s"), Phase(24.0), (int32)EStgGridPhase::Boss);
	TestEqual(TEXT("screen grid again at 34 s"), Phase(34.0), (int32)EStgGridPhase::Screen);
	TestEqual(TEXT("boss grid at 48 s (third cycle)"), Phase(48.0), (int32)EStgGridPhase::Boss);
	TestEqual(TEXT("shotgun boss has no grid phase"), (int32)StgRules::BossGridPhaseAt(Shotgun, 5.0), (int32)EStgGridPhase::None);
	FStgBossRow OnlyScreen = Mg;
	OnlyScreen.BossGridPhase_s = 0.f;
	TestEqual(TEXT("no boss-grid phase: always the screen grid"), (int32)StgRules::BossGridPhaseAt(OnlyScreen, 3.0), (int32)EStgGridPhase::Screen);
	FStgBossRow OnlyBoss = Mg;
	OnlyBoss.ScreenGridPhase_s = 0.f;
	TestEqual(TEXT("no screen-grid phase: always the boss grid"), (int32)StgRules::BossGridPhaseAt(OnlyBoss, 15.0), (int32)EStgGridPhase::Boss);

	// v1.4 aimed rows: 5 muzzles 50 m apart across the boss, each 2 rows 5 deg apart centered on the aim.
	const TArray<float> Offsets = StgRules::BossGridOffsetsM(Mg);
	if (TestEqual(TEXT("5 aimed-row muzzles"), Offsets.Num(), 5))
	{
		TestEqual(TEXT("first muzzle offset"), Offsets[0], -100.f, 1e-4f);
		TestEqual(TEXT("middle muzzle offset"), Offsets[2], 0.f, 1e-4f);
		TestEqual(TEXT("last muzzle offset"), Offsets[4], 100.f, 1e-4f);
		TestTrue(TEXT("all muzzles on the hull"), FMath::Abs(Offsets[4]) <= Mg.Size_m * 0.5f);
	}
	const TArray<float> Angles = StgRules::BossGridRowAnglesDeg(Mg);
	if (TestEqual(TEXT("2 aimed rows"), Angles.Num(), 2))
	{
		TestEqual(TEXT("left row -2.5 deg"), Angles[0], -2.5f, 1e-4f);
		TestEqual(TEXT("right row +2.5 deg"), Angles[1], 2.5f, 1e-4f);
		TestEqual(TEXT("rows 5 deg apart"), Angles[1] - Angles[0], 5.f, 1e-4f);
	}
	return true;
}
