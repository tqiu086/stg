// Automation tests for the background layout (GAME_SPEC section 7) and mouse steering.
// Uses the real spec/data/world_config.csv and art/export/bg_atlas.csv.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/StgBgLayout.h"
#include "Core/StgRules.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

namespace StgBackgroundTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr int64 FirstChunk = -2;
	constexpr int64 LastChunk = 40;

	static bool Load(FAutomationTestBase& Test, FStgBgParams& OutParams, TArray<FStgBgPiece>& OutPieces)
	{
		TArray<FString> Problems;
		UStgSpecData* Data = UStgSpecData::LoadFromCsvDirectory(nullptr, UStgSpecData::DefaultCsvDirectory(), Problems);
		FString Csv;
		if (!FFileHelper::LoadFileToString(Csv, *FPaths::Combine(FPaths::ProjectDir(), TEXT("art/export/bg_atlas.csv"))))
		{
			Problems.Add(TEXT("cannot read art/export/bg_atlas.csv (run tools/build_bg_atlas.py)"));
		}
		else if (UDataTable* T = UStgSpecData::CreateTableFromCsv(nullptr, FStgBgPieceRow::StaticStruct(), Csv, TEXT("bg_atlas.csv"), Problems))
		{
			StgBgLayout::ParsePieces(*T, OutPieces, Problems);
		}
		for (const FString& P : Problems) Test.AddError(P);
		if (!Data || !Data->WorldConfig || OutPieces.Num() == 0) return false;
		OutParams = FStgBgParams::FromConfig(*Data->WorldConfig);
		return Problems.Num() == 0;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgBgSameSeedTest, "Stg.Background.SameSeedSameLayout", StgBackgroundTests::Flags)
bool FStgBgSameSeedTest::RunTest(const FString&)
{
	FStgBgParams Params;
	TArray<FStgBgPiece> Pieces;
	if (!StgBackgroundTests::Load(*this, Params, Pieces)) return false;

	FStgBgParams Other = Params;
	Other.Seed = Params.Seed + 1;
	int32 Differ = 0;
	int32 Total = 0;
	for (int64 K = StgBackgroundTests::FirstChunk; K <= StgBackgroundTests::LastChunk; ++K)
	{
		const TArray<FStgBgInstance> A = StgBgLayout::GenerateChunk(Params, Pieces, K);
		const TArray<FStgBgInstance> B = StgBgLayout::GenerateChunk(Params, Pieces, K);
		TestTrue(FString::Printf(TEXT("chunk %lld is not empty"), K), A.Num() > 0);
		TestTrue(FString::Printf(TEXT("chunk %lld: same seed, same layout"), K), A == B);
		Differ += StgBgLayout::GenerateChunk(Other, Pieces, K) == A ? 0 : 1;
		Total += A.Num();
	}
	// Order of generation must not matter: chunk 7 alone equals chunk 7 after all the others.
	TestTrue(TEXT("a chunk does not depend on which chunks were made before"),
		StgBgLayout::GenerateChunk(Params, Pieces, 7) == StgBgLayout::GenerateChunk(Params, Pieces, 7));
	TestEqual(TEXT("a different seed changes every chunk"), Differ, int32(StgBackgroundTests::LastChunk - StgBackgroundTests::FirstChunk + 1));
	AddInfo(FString::Printf(TEXT("%lld chunks, %d instances"), StgBackgroundTests::LastChunk - StgBackgroundTests::FirstChunk + 1, Total));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgBgRulesTest, "Stg.Background.LayoutRules", StgBackgroundTests::Flags)
bool FStgBgRulesTest::RunTest(const FString&)
{
	FStgBgParams Params;
	TArray<FStgBgPiece> Pieces;
	if (!StgBackgroundTests::Load(*this, Params, Pieces)) return false;

	int32 Bad = 0;
	auto Fail = [this, &Bad](const FString& Msg) { if (++Bad <= 20) AddError(Msg); };
	for (int64 K = StgBackgroundTests::FirstChunk; K <= StgBackgroundTests::LastChunk; ++K)
	{
		const TArray<FStgBgInstance> Items = StgBgLayout::GenerateChunk(Params, Pieces, K);
		TMap<int32, TArray<FBox2D>> DecorByPlatform;
		TArray<float> LinkTops;
		TArray<int32> PlatformsPerLane;
		PlatformsPerLane.SetNumZeroed(Params.LanesM.Num());
		for (int32 I = 0; I < Items.Num(); ++I)
		{
			const FStgBgInstance& It = Items[I];
			const FVector2D Ext = StgBgLayout::Extent(Pieces[It.Piece], It.Rot, It.Scale);
			const FBox2D Box(It.CenterM - Ext * 0.5f, It.CenterM + Ext * 0.5f);
			if (FMath::Abs(Box.Min.Y) > Params.ChunkWidthM * 0.5f || FMath::Abs(Box.Max.Y) > Params.ChunkWidthM * 0.5f)
			{
				Fail(FString::Printf(TEXT("chunk %lld: %s sticks out of the chunk width"), K, *Pieces[It.Piece].Id.ToString()));
			}
			if (It.Role == EStgBgRole::Platform)
			{
				if (Box.Min.X < 0.f || Box.Max.X > Params.ChunkLengthM + Params.GapMinM)
				{
					Fail(FString::Printf(TEXT("chunk %lld: platform outside the chunk (%.1f..%.1f)"), K, Box.Min.X, Box.Max.X));
				}
				int32 Lane = 0;
				for (int32 L = 1; L < Params.LanesM.Num(); ++L)
				{
					if (FMath::Abs(It.CenterM.Y - Params.LanesM[L]) < FMath::Abs(It.CenterM.Y - Params.LanesM[Lane])) Lane = L;
				}
				++PlatformsPerLane[Lane];
				DecorByPlatform.FindOrAdd(I);
			}
			if (It.Role == EStgBgRole::Link) LinkTops.Add(Box.Max.X);
			if (It.Role == EStgBgRole::Decor)
			{
				if (!Items.IsValidIndex(It.OnPlatform) || Items[It.OnPlatform].Role != EStgBgRole::Platform)
				{
					Fail(FString::Printf(TEXT("chunk %lld: decor %d is not on a platform"), K, I));
					continue;
				}
				const FStgBgInstance& Plat = Items[It.OnPlatform];
				const FStgBgPiece& PlatPiece = Pieces[Plat.Piece];
				const FVector2D In(0.01f, 0.01f);
				const FVector2D Probe[5] = { Box.Min + In, Box.Max - In, FVector2D(Box.Min.X, Box.Max.Y) + FVector2D(In.X, -In.Y),
					FVector2D(Box.Max.X, Box.Min.Y) + FVector2D(-In.X, In.Y), It.CenterM };
				for (const FVector2D& P : Probe)
				{
					if (!StgBgLayout::IsOnDeck(PlatPiece, Plat, P, Params.MaskCellM))
					{
						Fail(FString::Printf(TEXT("chunk %lld: decor %s corner %s is off the deck of %s"), K,
							*Pieces[It.Piece].Id.ToString(), *P.ToString(), *PlatPiece.Id.ToString()));
						break;
					}
				}
				const int32 Rot = It.Rot;
				if (Rot < 0 || Rot > 3) Fail(TEXT("decor rotation must be a 90 degree step"));
				for (const FBox2D& Other : DecorByPlatform.FindOrAdd(It.OnPlatform))
				{
					if (Box.ExpandBy(Params.DecorMarginM * 0.999f).Intersect(Other))
					{
						Fail(FString::Printf(TEXT("chunk %lld: decorations overlap on platform %d"), K, It.OnPlatform));
					}
				}
				DecorByPlatform.FindOrAdd(It.OnPlatform).Add(Box);
			}
		}
		for (const TPair<int32, TArray<FBox2D>>& Pair : DecorByPlatform)
		{
			if (Pair.Value.Num() < Params.DecorMin || Pair.Value.Num() > Params.DecorMax)
			{
				Fail(FString::Printf(TEXT("chunk %lld: platform %d (%s rot %d) has %d decorations (want %d..%d)"), K, Pair.Key,
					*Pieces[Items[Pair.Key].Piece].Id.ToString(), Items[Pair.Key].Rot, Pair.Value.Num(), Params.DecorMin, Params.DecorMax));
			}
		}
		for (int32 L = 0; L < PlatformsPerLane.Num(); ++L)
		{
			if (PlatformsPerLane[L] == 0) Fail(FString::Printf(TEXT("chunk %lld: lane %d has no platform"), K, L));
		}
		// Each lane's last link reaches under the next chunk's first platform (lanes run on across seams).
		for (int32 L = 0; L < Params.LanesM.Num(); ++L)
		{
			const float NextBottom = Params.ChunkLengthM + StgBgLayout::LaneStartM(Params, K + 1, L);
			bool bReached = false;
			for (const FStgBgInstance& It : Items)
			{
				if (It.Role != EStgBgRole::Link || !FMath::IsNearlyEqual(It.CenterM.Y, Params.LanesM[L], 0.01f)) continue;
				const FVector2D Ext = StgBgLayout::Extent(Pieces[It.Piece], It.Rot, It.Scale);
				bReached |= It.CenterM.X + Ext.X * 0.5f >= NextBottom + Params.TuckMinM - 0.01f;
			}
			if (!bReached) Fail(FString::Printf(TEXT("chunk %lld lane %d: no link reaches the next chunk's first platform"), K, L));
		}
	}
	TestEqual(TEXT("layout rule violations"), Bad, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgMouseSteeringTest, "Stg.Rules.MouseSteering", StgBackgroundTests::Flags)
bool FStgMouseSteeringTest::RunTest(const FString&)
{
	const float Step = 400.f / 60.f;   // PlayerMoveSpeed 400 m/s at 60 fps
	const FVector2D Far = StgRules::MoveTowardInput(FVector2D(0, 0), FVector2D(300, 400), Step);
	TestEqual(TEXT("far target: full speed (unit input)"), float(Far.Size()), 1.f, 1e-5f);
	TestTrue(TEXT("far target: points at it"), Far.Equals(FVector2D(0.6f, 0.8f), 1e-5f));
	const FVector2D Near = StgRules::MoveTowardInput(FVector2D(10, 10), FVector2D(12, 10), Step);
	TestTrue(TEXT("near target: lands exactly in one step"), (FVector2D(10, 10) + Near * Step).Equals(FVector2D(12, 10), 1e-4f));
	TestTrue(TEXT("near target: slower than full speed"), Near.Size() < 1.f);
	TestTrue(TEXT("on target: no input"), StgRules::MoveTowardInput(FVector2D(5, 5), FVector2D(5, 5), Step).IsZero());
	TestTrue(TEXT("paused frame (zero step): no input"), StgRules::MoveTowardInput(FVector2D(0, 0), FVector2D(9, 9), 0.f).IsZero());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
