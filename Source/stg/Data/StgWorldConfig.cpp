#include "Data/StgWorldConfig.h"

#include "Data/StgDataRows.h"
#include "Engine/DataTable.h"
#include "UObject/UnrealType.h"

namespace StgWorldConfigPrivate
{
	struct FBinding
	{
		const TCHAR* CsvKey;  // value of the Name column in world_config.csv
		const TCHAR* Field;   // UStgWorldConfig member it fills
	};

#define STG_BIND(Key, Member) FBinding{ TEXT(Key), GET_MEMBER_NAME_STRING_CHECKED(UStgWorldConfig, Member) }

	static const FBinding Bindings[] = {
		STG_BIND("UnitsPerMeter", UnitsPerMeter),
		STG_BIND("WindowWidth", WindowWidthM),
		STG_BIND("WindowHeight", WindowHeightM),
		STG_BIND("WindowAspect", WindowAspect),
		STG_BIND("FieldWidth", FieldWidthM),
		STG_BIND("FieldHeight", FieldHeightM),
		STG_BIND("CameraFollowRatio", CameraFollowRatio),
		STG_BIND("CameraMaxLateralOffset", CameraMaxLateralOffsetM),
		STG_BIND("CameraProjection", CameraProjection),
		STG_BIND("CameraPitchDeg", CameraPitchDeg),
		STG_BIND("CameraFovDeg", CameraFovDeg),
		STG_BIND("ViewEdgeMargin", ViewEdgeMarginM),
		STG_BIND("PlayerMoveLimitLateral", PlayerMoveLimitLateralM),
		STG_BIND("PlayerMoveLimitForward", PlayerMoveLimitForwardM),
		STG_BIND("PlayerMoveSpeed", PlayerMoveSpeedMps),
		STG_BIND("PlayerBulletSpeed", PlayerBulletSpeedMps),
		STG_BIND("PlayerFireRateHz", PlayerFireRateHz),
		STG_BIND("PlayerLaneSpacing", PlayerLaneSpacingM),
		STG_BIND("PlayerCoreRadius", PlayerCoreRadiusM),
		STG_BIND("PlayerHullRadius", PlayerHullRadiusM),
		STG_BIND("PlayerPickupRadius", PlayerPickupRadiusM),
		STG_BIND("PickupMagnetRadius", PickupMagnetRadiusM),
		STG_BIND("PickupMagnetSpeed", PickupMagnetSpeedMps),
		STG_BIND("PlayerInvulnSeconds", PlayerInvulnSeconds),
		STG_BIND("PlayerKnockbackSpeed", PlayerKnockbackSpeedMps),
		STG_BIND("PlayerKnockbackDuration", PlayerKnockbackSeconds),
		STG_BIND("LaserChargeMax", LaserChargeMaxSeconds),
		STG_BIND("LaserExtendSpeed", LaserExtendSpeedMps),
		STG_BIND("LaserTickSeconds", LaserTickSeconds),
		STG_BIND("BombRadius", BombRadiusM),
		STG_BIND("BombStartsReady", bBombStartsReady),
		STG_BIND("EnemySeatLateralHalf", EnemySeatLateralHalfM),
		STG_BIND("EnemySeatForwardMin", EnemySeatForwardMinM),
		STG_BIND("EnemySeatForwardMax", EnemySeatForwardMaxM),
		STG_BIND("EnemySpawnForward", EnemySpawnForwardM),
		STG_BIND("EnemySeatMinGap", EnemySeatMinGapM),
		STG_BIND("CullLateral", CullLateralM),
		STG_BIND("CullForward", CullForwardM),
		STG_BIND("OrbDiameter", OrbDiameterM),
		STG_BIND("TrophyDiameter", TrophyDiameterM),
		STG_BIND("OrbFallSpeed", OrbFallSpeedMps),
		STG_BIND("TrophyFallSpeed", TrophyFallSpeedMps),
		STG_BIND("BlueOrbXp", BlueOrbXp),
		STG_BIND("YellowOrbXp", YellowOrbXp),
		STG_BIND("YellowOrbHp", YellowOrbHp),
		STG_BIND("TrophyDropChance", TrophyDropChance),
		STG_BIND("TrophyDropOnHit", bTrophyDropOnHit),
		STG_BIND("TrophyLevelMax", TrophyLevelMax),
		STG_BIND("TrophyFormMax", TrophyFormMax),
		STG_BIND("BossTrophyDrops", BossTrophyDrops),
		STG_BIND("WaveClearDelay", WaveClearDelaySeconds),
		STG_BIND("WavesPerLoop", WavesPerLoop),
		STG_BIND("IntervalReducePerBossDefeat", IntervalReducePerBossDefeatSeconds),
		STG_BIND("BulletDamageBase", BulletDamageBase),
		STG_BIND("BulletDamagePerBossDefeat", BulletDamagePerBossDefeat),
		STG_BIND("PlayerStartForward", PlayerStartForwardM),
		STG_BIND("EnemyEntrySpeed", EnemyEntrySpeedMps),
		STG_BIND("EnemyLaneSpacing", EnemyLaneSpacingM),
		STG_BIND("BgSeed", BgSeed),
		STG_BIND("BgChunkLength", BgChunkLengthM),
		STG_BIND("BgChunkWidth", BgChunkWidthM),
		STG_BIND("BgStarSpeed", BgStarSpeedMps),
		STG_BIND("BgStationSpeed", BgStationSpeedMps),
		STG_BIND("BgStarDepth", BgStarDepthM),
		STG_BIND("BgConnectorDepth", BgConnectorDepthM),
		STG_BIND("BgPlatformDepth", BgPlatformDepthM),
		STG_BIND("BgDecorDepth", BgDecorDepthM),
		STG_BIND("BgStarTileSize", BgStarTileSizeM),
		STG_BIND("BgLaneLateral1", BgLaneLateral1M),
		STG_BIND("BgLaneLateral2", BgLaneLateral2M),
		STG_BIND("BgLaneLateral3", BgLaneLateral3M),
		STG_BIND("BgLaneGapMin", BgLaneGapMinM),
		STG_BIND("BgLaneGapMax", BgLaneGapMaxM),
		STG_BIND("BgConnectorTuckMin", BgConnectorTuckMinM),
		STG_BIND("BgConnectorTuckMax", BgConnectorTuckMaxM),
		STG_BIND("BgBridgesPerLanePair", BgBridgesPerLanePair),
		STG_BIND("BgJunctionChance", BgJunctionChance),
		STG_BIND("BgDecorMin", BgDecorMin),
		STG_BIND("BgDecorMax", BgDecorMax),
		STG_BIND("BgDecorScale", BgDecorScale),
		STG_BIND("BgDecorMargin", BgDecorMarginM),
		STG_BIND("BgMaskCell", BgMaskCellM),
		STG_BIND("BgDeckRim", BgDeckRimM),
		STG_BIND("BgBrightness", BgBrightness),
		STG_BIND("BgSaturation", BgSaturation),
		STG_BIND("BgStarBrightness", BgStarBrightness),
		STG_BIND("BgStarSaturation", BgStarSaturation),
	};

#undef STG_BIND

	static bool IsWhole(double V) { return FMath::IsNearlyEqual(V, FMath::RoundToDouble(V)); }
}

int32 UStgWorldConfig::NumBindings()
{
	return UE_ARRAY_COUNT(StgWorldConfigPrivate::Bindings);
}

bool UStgWorldConfig::ApplyTable(const UDataTable& Table, TArray<FString>& OutProblems)
{
	using namespace StgWorldConfigPrivate;
	const int32 ProblemsBefore = OutProblems.Num();

	if (Table.GetRowStruct() != FStgWorldConfigRow::StaticStruct())
	{
		OutProblems.Add(TEXT("world_config: table row struct is not FStgWorldConfigRow."));
		return false;
	}

	TSet<FName> Consumed;
	for (const FBinding& B : Bindings)
	{
		const FName Key(B.CsvKey);
		const FStgWorldConfigRow* Row = Table.FindRow<FStgWorldConfigRow>(Key, TEXT(""), /*bWarnIfRowMissing*/ false);
		if (!Row)
		{
			OutProblems.Add(FString::Printf(TEXT("world_config: missing row '%s' (needed by %s)."), B.CsvKey, B.Field));
			continue;
		}
		Consumed.Add(Key);

		FProperty* Prop = FindFProperty<FProperty>(GetClass(), FName(B.Field));
		check(Prop); // guaranteed by GET_MEMBER_NAME_CHECKED
		void* Addr = Prop->ContainerPtrToValuePtr<void>(this);
		const double V = Row->Value;

		if (FBoolProperty* BoolProp = CastField<FBoolProperty>(Prop))
		{
			if (V != 0.0 && V != 1.0)
			{
				OutProblems.Add(FString::Printf(TEXT("world_config: '%s' must be 0 or 1, got %g."), B.CsvKey, V));
			}
			BoolProp->SetPropertyValue(Addr, V != 0.0);
		}
		else if (FNumericProperty* NumProp = CastField<FNumericProperty>(Prop))
		{
			if (NumProp->IsFloatingPoint())
			{
				NumProp->SetFloatingPointPropertyValue(Addr, V);
			}
			else
			{
				if (!IsWhole(V))
				{
					OutProblems.Add(FString::Printf(TEXT("world_config: '%s' must be a whole number, got %g."), B.CsvKey, V));
				}
				NumProp->SetIntPropertyValue(Addr, static_cast<int64>(FMath::RoundToDouble(V)));
			}
		}
		else
		{
			OutProblems.Add(FString::Printf(TEXT("world_config: field %s has an unsupported type."), B.Field));
		}
	}

	for (const FName& RowName : Table.GetRowNames())
	{
		if (!Consumed.Contains(RowName))
		{
			OutProblems.Add(FString::Printf(TEXT("world_config: row '%s' has no field in UStgWorldConfig."), *RowName.ToString()));
		}
	}

	return OutProblems.Num() == ProblemsBefore;
}
