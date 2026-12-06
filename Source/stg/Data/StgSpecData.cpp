#include "Data/StgSpecData.h"

#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

const FName UStgSpecData::EnemySmall(TEXT("small"));
const FName UStgSpecData::EnemyMedium(TEXT("medium"));
const FName UStgSpecData::EnemyLarge(TEXT("large"));
const FName UStgSpecData::EnemyGiant(TEXT("giant"));

namespace StgSpecDataPrivate
{
	static FName IntRowName(int32 N) { return FName(*FString::FromInt(N)); }

	template <typename RowT>
	static const RowT* Find(const UDataTable* Table, FName Row)
	{
		return Table ? Table->FindRow<RowT>(Row, TEXT(""), /*bWarnIfRowMissing*/ false) : nullptr;
	}

	/** Rows of an integer-keyed table must be exactly "1".."N". */
	static void ValidateSequentialKeys(const UDataTable* Table, const TCHAR* Label, TArray<FString>& OutProblems)
	{
		if (!Table) return;
		const int32 N = Table->GetRowMap().Num();
		for (int32 I = 1; I <= N; ++I)
		{
			if (!Table->GetRowMap().Contains(IntRowName(I)))
			{
				OutProblems.Add(FString::Printf(TEXT("%s: rows must be numbered 1..%d; row %d is missing."), Label, N, I));
			}
		}
	}
}

FString UStgSpecData::DefaultCsvDirectory()
{
	return FPaths::Combine(FPaths::ProjectDir(), TEXT("spec"), TEXT("data"));
}

UDataTable* UStgSpecData::CreateTableFromCsv(UObject* Outer, UScriptStruct* RowStruct, const FString& Csv, const FString& Label, TArray<FString>& OutProblems)
{
	UDataTable* Table = NewObject<UDataTable>(Outer ? Outer : GetTransientPackage(), NAME_None, RF_Transient);
	Table->RowStruct = RowStruct;
	for (const FString& P : Table->CreateTableFromCSVString(Csv))
	{
		OutProblems.Add(FString::Printf(TEXT("%s: %s"), *Label, *P));
	}
	return Table;
}

UStgSpecData* UStgSpecData::LoadFromCsvDirectory(UObject* Outer, const FString& Directory, TArray<FString>& OutProblems)
{
	UStgSpecData* Data = NewObject<UStgSpecData>(Outer ? Outer : GetTransientPackage(), NAME_None, RF_Transient);

	auto Load = [&](const TCHAR* FileName, UScriptStruct* Struct) -> UDataTable*
	{
		const FString Path = FPaths::Combine(Directory, FileName);
		FString Csv;
		if (!FFileHelper::LoadFileToString(Csv, *Path))
		{
			OutProblems.Add(FString::Printf(TEXT("%s: cannot read %s"), FileName, *FPaths::ConvertRelativePathToFull(Path)));
			return nullptr;
		}
		return CreateTableFromCsv(Data, Struct, Csv, FileName, OutProblems);
	};

	Data->WorldConfigTable  = Load(TEXT("world_config.csv"),  FStgWorldConfigRow::StaticStruct());
	Data->PlayerLevelsTable = Load(TEXT("player_levels.csv"), FStgPlayerLevelRow::StaticStruct());
	Data->EnemiesTable      = Load(TEXT("enemies.csv"),       FStgEnemyRow::StaticStruct());
	Data->WavesTable        = Load(TEXT("waves.csv"),         FStgWaveRow::StaticStruct());
	Data->BossesTable       = Load(TEXT("bosses.csv"),        FStgBossRow::StaticStruct());
	Data->BulletsTable      = Load(TEXT("bullets.csv"),       FStgBulletRow::StaticStruct());

	Data->WorldConfig = NewObject<UStgWorldConfig>(Data, NAME_None, RF_Transient);
	if (Data->WorldConfigTable)
	{
		Data->WorldConfig->ApplyTable(*Data->WorldConfigTable, OutProblems);
	}

	Data->Validate(OutProblems);
	return Data;
}

void UStgSpecData::Validate(TArray<FString>& OutProblems) const
{
	using namespace StgSpecDataPrivate;

	ValidateSequentialKeys(PlayerLevelsTable, TEXT("player_levels.csv"), OutProblems);
	ValidateSequentialKeys(WavesTable, TEXT("waves.csv"), OutProblems);

	if (WavesTable && WorldConfig && WavesTable->GetRowMap().Num() != WorldConfig->WavesPerLoop)
	{
		OutProblems.Add(FString::Printf(TEXT("waves.csv has %d rows but world_config WavesPerLoop is %d."),
			WavesTable->GetRowMap().Num(), WorldConfig->WavesPerLoop));
	}

	for (const FName& Type : { EnemySmall, EnemyMedium, EnemyLarge, EnemyGiant })
	{
		if (EnemiesTable && !GetEnemy(Type))
		{
			OutProblems.Add(FString::Printf(TEXT("enemies.csv: missing row '%s' (referenced by waves.csv)."), *Type.ToString()));
		}
	}
}

const FStgPlayerLevelRow* UStgSpecData::GetPlayerLevel(int32 Level) const
{
	return StgSpecDataPrivate::Find<FStgPlayerLevelRow>(PlayerLevelsTable, StgSpecDataPrivate::IntRowName(Level));
}

const FStgEnemyRow* UStgSpecData::GetEnemy(FName Type) const
{
	return StgSpecDataPrivate::Find<FStgEnemyRow>(EnemiesTable, Type);
}

const FStgWaveRow* UStgSpecData::GetWave(int32 Wave) const
{
	return StgSpecDataPrivate::Find<FStgWaveRow>(WavesTable, StgSpecDataPrivate::IntRowName(Wave));
}

const FStgBossRow* UStgSpecData::GetBoss(FName Id) const
{
	return StgSpecDataPrivate::Find<FStgBossRow>(BossesTable, Id);
}

const FStgBulletRow* UStgSpecData::GetBullet(FName Id) const
{
	return StgSpecDataPrivate::Find<FStgBulletRow>(BulletsTable, Id);
}

int32 UStgSpecData::GetMaxPlayerLevel() const
{
	return PlayerLevelsTable ? PlayerLevelsTable->GetRowMap().Num() : 0;
}

int32 UStgSpecData::GetTotalXpToMaxLevel() const
{
	int32 Total = 0;
	for (int32 Level = 1; Level < GetMaxPlayerLevel(); ++Level)
	{
		if (const FStgPlayerLevelRow* Row = GetPlayerLevel(Level))
		{
			Total += Row->XpToNext;
		}
	}
	return Total;
}

int32 UStgSpecData::GetWaveNormalEnemyBaseHp(int32 Wave) const
{
	const FStgWaveRow* W = GetWave(Wave);
	if (!W) return 0;

	auto Hp = [this](FName Type) { const FStgEnemyRow* E = GetEnemy(Type); return E ? E->HpBase : 0; };
	return W->Small * Hp(EnemySmall)
		+ W->Medium * Hp(EnemyMedium)
		+ W->Large * Hp(EnemyLarge)
		+ W->Giant * Hp(EnemyGiant);
}
