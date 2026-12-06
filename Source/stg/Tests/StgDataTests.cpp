// Automation tests: the CSVs in spec/data load cleanly and match the numbers in GAME_SPEC.md.
// Run: UnrealEditor-Cmd.exe stg.uproject -ExecCmds="Automation RunTests Stg; Quit" -unattended -nullrhi
// The literals below are the spec's numbers on purpose: a failing test means the CSV and the
// spec disagree, and one of them must be fixed (with a spec note), not the test silenced.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"

namespace StgDataTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Load spec/data; report every load problem as a test error. Returns nullptr only on hard failure. */
	static UStgSpecData* Load(FAutomationTestBase& Test)
	{
		TArray<FString> Problems;
		UStgSpecData* Data = UStgSpecData::LoadFromCsvDirectory(nullptr, UStgSpecData::DefaultCsvDirectory(), Problems);
		for (const FString& P : Problems)
		{
			Test.AddError(P);
		}
		return Data;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgDataLoadTest, "Stg.Data.LoadsAllTablesCleanly", StgDataTests::Flags)
bool FStgDataLoadTest::RunTest(const FString&)
{
	UStgSpecData* D = StgDataTests::Load(*this);
	if (!TestNotNull(TEXT("spec data"), D)) return false;

	auto Rows = [](const UDataTable* T) { return T ? T->GetRowMap().Num() : -1; };
	TestEqual(TEXT("world_config rows (54 gameplay + 4 camera + 29 background)"), Rows(D->WorldConfigTable), 87);
	TestEqual(TEXT("player_levels rows"), Rows(D->PlayerLevelsTable), 15);
	TestEqual(TEXT("enemies rows"), Rows(D->EnemiesTable), 4);
	TestEqual(TEXT("waves rows"), Rows(D->WavesTable), 10);
	TestEqual(TEXT("bosses rows"), Rows(D->BossesTable), 2);
	TestEqual(TEXT("bullets rows"), Rows(D->BulletsTable), 3);
	TestEqual(TEXT("every world_config row is bound to a UStgWorldConfig field"), UStgWorldConfig::NumBindings(), Rows(D->WorldConfigTable));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgDataStrictImportTest, "Stg.Data.ImportRejectsUnknownColumns", StgDataTests::Flags)
bool FStgDataStrictImportTest::RunTest(const FString&)
{
	// A column the struct does not know must be reported, so CSV edits can never be silently dropped.
	TArray<FString> Problems;
	UStgSpecData::CreateTableFromCsv(nullptr, FStgBulletRow::StaticStruct(),
		TEXT("Id,Speed_mps,Length_m,Width_m,Color,Note,Typo_mps\nx,1,1,1,red,n,1\n"), TEXT("test"), Problems);
	TestTrue(TEXT("unknown column is reported"), Problems.ContainsByPredicate([](const FString& P) { return P.Contains(TEXT("Typo_mps")); }));

	// A column missing from the CSV must be reported too.
	Problems.Reset();
	UStgSpecData::CreateTableFromCsv(nullptr, FStgBulletRow::StaticStruct(),
		TEXT("Id,Speed_mps,Length_m,Width_m,Color\nx,1,1,1,red\n"), TEXT("test"), Problems);
	TestTrue(TEXT("missing column is reported"), Problems.Num() > 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgPlayerLevelsTest, "Stg.Data.PlayerLevels", StgDataTests::Flags)
bool FStgPlayerLevelsTest::RunTest(const FString&)
{
	UStgSpecData* D = StgDataTests::Load(*this);
	if (!D) return false;

	TestEqual(TEXT("max level"), D->GetMaxPlayerLevel(), 15);
	TestEqual(TEXT("total XP from level 1 to 15 (v0.6: x2, v0.7: x3)"), D->GetTotalXpToMaxLevel(), 57300);

	const FStgPlayerLevelRow* L1 = D->GetPlayerLevel(1);
	const FStgPlayerLevelRow* L4 = D->GetPlayerLevel(4);
	const FStgPlayerLevelRow* L15 = D->GetPlayerLevel(15);
	if (!TestNotNull(TEXT("level 1"), L1) || !TestNotNull(TEXT("level 4"), L4) || !TestNotNull(TEXT("level 15"), L15)) return false;

	TestEqual(TEXT("L1 max HP"), L1->MaxHp, 100);
	TestEqual(TEXT("L1 bullet damage"), L1->BulletDamage, 1);
	TestEqual(TEXT("L1 laser tick damage (v0.5: x2.5)"), L1->LaserTickDamage, 5.f);
	TestEqual(TEXT("L1 laser width m"), L1->LaserWidthM, 5.f);
	TestEqual(TEXT("L1 bomb damage"), L1->BombDamage, 40);
	TestEqual(TEXT("L1 bomb cooldown s"), L1->BombCooldownS, 120.f);
	TestEqual(TEXT("L1 XP to next (v0.7: x3)"), L1->XpToNext, 600);
	TestEqual(TEXT("L1 ship scale"), L1->ShipScale, 1.f);
	TestEqual(TEXT("L4 form"), L4->Form, 2);
	TestEqual(TEXT("L4 XP to next (v0.7: x3)"), L4->XpToNext, 1500);
	TestEqual(TEXT("L4 ship scale (v0.7: +0.25 per form)"), L4->ShipScale, 1.25f);
	TestEqual(TEXT("L15 ship scale"), L15->ShipScale, 2.f);
	TestEqual(TEXT("L15 bomb cooldown s"), L15->BombCooldownS, 50.f);
	TestEqual(TEXT("L15 max HP"), L15->MaxHp, 800);
	TestEqual(TEXT("L15 bullet damage"), L15->BulletDamage, 15);
	TestEqual(TEXT("L15 form"), L15->Form, 5);
	TestEqual(TEXT("L15 XP to next (max level)"), L15->XpToNext, 0);
	TestEqual(TEXT("L15 vertical lanes"), L15->VerticalLanes, 6);
	TestEqual(TEXT("L15 side lanes per side"), L15->SideLanesPerSide, 6);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgWavesTest, "Stg.Data.Waves", StgDataTests::Flags)
bool FStgWavesTest::RunTest(const FString&)
{
	UStgSpecData* D = StgDataTests::Load(*this);
	if (!D) return false;

	int32 Total = 0;
	for (int32 Wave = 1; Wave <= 9; ++Wave)
	{
		Total += D->GetWaveNormalEnemyBaseHp(Wave);
	}
	TestEqual(TEXT("waves 1-9 total base HP (v0.7: giant x3)"), Total, 3060);
	TestEqual(TEXT("wave 1 base HP (6 small)"), D->GetWaveNormalEnemyBaseHp(1), 60);

	const FStgWaveRow* W10 = D->GetWave(10);
	if (!TestNotNull(TEXT("wave 10"), W10)) return false;
	TestEqual(TEXT("wave 10 is the boss"), W10->Boss, 1);
	TestEqual(TEXT("wave 10 has no normal enemies"), D->GetWaveNormalEnemyBaseHp(10), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgEnemiesBossesBulletsTest, "Stg.Data.EnemiesBossesBullets", StgDataTests::Flags)
bool FStgEnemiesBossesBulletsTest::RunTest(const FString&)
{
	UStgSpecData* D = StgDataTests::Load(*this);
	if (!D) return false;

	const FStgEnemyRow* Small = D->GetEnemy(UStgSpecData::EnemySmall);
	const FStgEnemyRow* Giant = D->GetEnemy(UStgSpecData::EnemyGiant);
	const FStgBossRow* Shotgun = D->GetBoss(TEXT("boss_shotgun"));
	const FStgBossRow* MachineGun = D->GetBoss(TEXT("boss_machinegun"));
	const FStgBulletRow* Round = D->GetBullet(TEXT("enemy_round"));
	const FStgBulletRow* Long = D->GetBullet(TEXT("enemy_long"));
	const FStgBulletRow* Player = D->GetBullet(TEXT("player_bullet"));
	if (!TestNotNull(TEXT("small"), Small) || !TestNotNull(TEXT("giant"), Giant)
		|| !TestNotNull(TEXT("boss_shotgun"), Shotgun) || !TestNotNull(TEXT("boss_machinegun"), MachineGun)
		|| !TestNotNull(TEXT("enemy_round"), Round) || !TestNotNull(TEXT("enemy_long"), Long) || !TestNotNull(TEXT("player_bullet"), Player))
	{
		return false;
	}

	TestEqual(TEXT("small size m (v0.2: x1.5)"), Small->Size_m, 45.f);
	TestEqual(TEXT("small long interval s"), Small->LongInterval_s, 2.f);
	TestEqual(TEXT("giant HP (v0.7: x3)"), Giant->HpBase, 360);
	TestFalse(TEXT("small drops no trophy"), Small->DropsTrophy);
	TestTrue(TEXT("giant can drop a trophy"), Giant->DropsTrophy);
	TestEqual(TEXT("giant laser width m"), Giant->LaserWidth_m, 15.f);
	TestEqual(TEXT("giant laser charge/fire/cooldown"), FVector(Giant->LaserCharge_s, Giant->LaserFire_s, Giant->LaserCooldown_s), FVector(3.0, 6.0, 10.0));
	TestEqual(TEXT("shotgun boss HP (v0.6: x9)"), Shotgun->Hp, 16200);
	TestEqual(TEXT("shotgun fan lanes"), Shotgun->FanLanes, 12);
	TestEqual(TEXT("shotgun pattern"), Shotgun->Pattern, FName(TEXT("fan")));
	TestEqual(TEXT("machine-gun screen grid spacing m (v1.1)"), MachineGun->ScreenGridSpacing_m, 80.f);
	TestEqual(TEXT("machine-gun screen grid angle deg"), MachineGun->ScreenGridAngle_deg, 30.f);
	TestEqual(TEXT("machine-gun screen grid interval s"), MachineGun->ScreenGridInterval_s, 0.25f);
	TestEqual(TEXT("machine-gun phases s (v1.2)"), FVector2D(MachineGun->BossGridPhase_s, MachineGun->ScreenGridPhase_s), FVector2D(10.0, 14.0));
	TestEqual(TEXT("machine-gun aimed muzzles / spacing (v1.4)"), FVector2D(MachineGun->BossGridMuzzles, MachineGun->BossGridSpacing_m), FVector2D(5.0, 50.0));
	TestEqual(TEXT("machine-gun aimed rows per muzzle (v1.3)"), MachineGun->BossGridLines, 2);
	TestEqual(TEXT("machine-gun aimed rows angle deg (v1.3)"), MachineGun->BossGridAngle_deg, 5.f);
	TestEqual(TEXT("round bullet speed (v0.2: /4, v0.5: /2.5)"), Round->Speed_mps, 50.f);
	TestEqual(TEXT("long bullet speed (v0.2: /4, v0.5: /2.5)"), Long->Speed_mps, 200.f);
	TestEqual(TEXT("player bullet speed"), Player->Speed_mps, 1500.f);
	TestEqual(TEXT("player fire rate (v0.7: /3)"), D->WorldConfig->PlayerFireRateHz, 5.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgWorldConfigTest, "Stg.Data.WorldConfig", StgDataTests::Flags)
bool FStgWorldConfigTest::RunTest(const FString&)
{
	UStgSpecData* D = StgDataTests::Load(*this);
	if (!D || !TestNotNull(TEXT("world config"), D->WorldConfig.Get())) return false;
	const UStgWorldConfig& C = *D->WorldConfig;

	TestEqual(TEXT("units per meter"), C.UnitsPerMeter, 100.f);
	TestEqual(TEXT("Meters(1) in Unreal units"), C.Meters(1.f), 100.f);
	TestEqual(TEXT("window width m"), C.WindowWidthM, 800.f);
	TestEqual(TEXT("window height m"), C.WindowHeightM, 900.f);
	TestEqual(TEXT("field width m"), C.FieldWidthM, 1200.f);
	TestEqual(TEXT("camera follow ratio = 200/560"), C.CameraFollowRatio, 200.f / 560.f, 1e-5f);
	TestEqual(TEXT("player core radius m"), C.PlayerCoreRadiusM, 5.f);
	TestEqual(TEXT("laser charge max s"), C.LaserChargeMaxSeconds, 3.f);
	TestEqual(TEXT("bomb radius m"), C.BombRadiusM, 450.f);
	TestTrue(TEXT("bomb starts ready (A13)"), C.bBombStartsReady);
	TestFalse(TEXT("trophy rolls on kill, not hit (A6)"), C.bTrophyDropOnHit);
	TestEqual(TEXT("trophy drop chance"), C.TrophyDropChance, 0.2f);
	TestEqual(TEXT("trophy level max"), C.TrophyLevelMax, 6);
	TestEqual(TEXT("boss trophy drops"), C.BossTrophyDrops, 6);
	TestEqual(TEXT("waves per loop"), C.WavesPerLoop, 10);
	TestEqual(TEXT("bullet damage base (v0.6: x2)"), C.BulletDamageBase, 10);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
