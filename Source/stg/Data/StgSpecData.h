// Loads spec/data/*.csv into DataTables and a UStgWorldConfig, and exposes typed lookups and
// pure rule functions over them. The CSVs are the source of truth; nothing here holds a number.
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Data/StgDataRows.h"
#include "StgSpecData.generated.h"

class UDataTable;
class UStgWorldConfig;

UCLASS(BlueprintType)
class STG_API UStgSpecData : public UObject
{
	GENERATED_BODY()

public:
	/** <ProjectDir>/spec/data */
	static FString DefaultCsvDirectory();

	/**
	 * Build a DataTable of RowStruct from CSV text. Import is strict: an unknown column, a struct
	 * property with no column, or a bad cell value is reported in OutProblems.
	 */
	static UDataTable* CreateTableFromCsv(UObject* Outer, UScriptStruct* RowStruct, const FString& Csv, const FString& Label, TArray<FString>& OutProblems);

	/**
	 * Load all six tables from Directory and fill the world config. Always returns an object;
	 * check OutProblems (empty = every table loaded and validated cleanly).
	 */
	static UStgSpecData* LoadFromCsvDirectory(UObject* Outer, const FString& Directory, TArray<FString>& OutProblems);

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> WorldConfigTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> PlayerLevelsTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> EnemiesTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> WavesTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> BossesTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UDataTable> BulletsTable;
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Stg") TObjectPtr<UStgWorldConfig> WorldConfig;

	// Lookups (nullptr if the row does not exist)
	const FStgPlayerLevelRow* GetPlayerLevel(int32 Level) const;
	const FStgEnemyRow* GetEnemy(FName Type) const;
	const FStgWaveRow* GetWave(int32 Wave) const;
	const FStgBossRow* GetBoss(FName Id) const;
	const FStgBulletRow* GetBullet(FName Id) const;

	/** Highest player level = number of rows in player_levels.csv (rows are validated as 1..N). */
	int32 GetMaxPlayerLevel() const;

	/** Sum of XpToNext over levels 1..Max-1: the XP needed to go from level 1 to the max level. */
	int32 GetTotalXpToMaxLevel() const;

	/** Base HP (no boss-defeat scaling) of all normal enemies in a wave. Excludes the boss column. */
	int32 GetWaveNormalEnemyBaseHp(int32 Wave) const;

	// Row names in enemies.csv that the wave columns refer to.
	static const FName EnemySmall;
	static const FName EnemyMedium;
	static const FName EnemyLarge;
	static const FName EnemyGiant;

private:
	void Validate(TArray<FString>& OutProblems) const;
};
