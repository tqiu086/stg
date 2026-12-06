#include "Game/StgBackgroundScroller.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/StgCamera.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"
#include "Engine/StaticMesh.h"
#include "Game/StgGameMode.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"

DEFINE_LOG_CATEGORY_STATIC(LogStgBackground, Log, All);

namespace
{
	const TCHAR* AtlasTablePath = TEXT("art/export/bg_atlas.csv");   // written by tools/build_bg_atlas.py
	constexpr float PlaneUU = 100.f;           // /Engine/BasicShapes/Plane is 100 uu square
	constexpr float OrderStepM = 0.01f;        // depth step between overlapping pieces of one layer
}

AStgBackgroundScroller::AStgBackgroundScroller()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = false;    // the pause freezes the scroll
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetActorEnableCollision(false);
}

int32 AStgBackgroundScroller::NumInstances() const
{
	int32 N = 0;
	for (const FChunk& C : Chunks) N += C.Mesh ? C.Mesh->GetInstanceCount() : 0;
	return N;
}

bool AStgBackgroundScroller::LoadPieces()
{
	FString Csv;
	const FString Path = FPaths::Combine(FPaths::ProjectDir(), AtlasTablePath);
	if (!FFileHelper::LoadFileToString(Csv, *Path))
	{
		UE_LOG(LogStgBackground, Warning, TEXT("Cannot read %s: station layer off (run tools/build_bg_atlas.py)"), *Path);
		return false;
	}
	TArray<FString> Problems;
	UDataTable* Table = UStgSpecData::CreateTableFromCsv(this, FStgBgPieceRow::StaticStruct(), Csv, TEXT("bg_atlas.csv"), Problems);
	if (Table) StgBgLayout::ParsePieces(*Table, Pieces, Problems);
	for (const FString& P : Problems) UE_LOG(LogStgBackground, Warning, TEXT("%s"), *P);
	return Pieces.Num() > 0;
}

void AStgBackgroundScroller::BeginPlay()
{
	Super::BeginPlay();
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const UStgSettings& S = UStgSettings::Get();
	UnitsPerMeter = C.UnitsPerMeter;
	Params = FStgBgParams::FromConfig(C);
	StarSpeedMps = C.BgStarSpeedMps;
	StationSpeedMps = C.BgStationSpeedMps;
	// What the camera sees at each layer's depth (section 2): planes below the play plane show
	// a little more than the play plane itself, and a tilted camera shows more at the top.
	const UStgSpecSubsystem* Sys = UStgSpecSubsystem::Get(this);
	const FStgCameraRig& Rig = Sys->CameraRig();
	const float Margin = C.ViewEdgeMarginM;
	const FStgViewBounds StarView = StgCamera::Bounds(Rig, C.BgStarDepthM);
	float StationTop = -TNumericLimits<float>::Max();
	WindowBottomM = TNumericLimits<float>::Max();
	for (float Depth : { C.BgConnectorDepthM, C.BgPlatformDepthM, C.BgDecorDepthM })
	{
		const FStgViewBounds V = StgCamera::Bounds(Rig, Depth);
		WindowBottomM = FMath::Min(WindowBottomM, V.BottomM - Margin);
		StationTop = FMath::Max(StationTop, V.TopM + Margin);
	}
	DepthM[0] = C.BgConnectorDepthM;
	DepthM[1] = C.BgPlatformDepthM;
	DepthM[2] = C.BgDecorDepthM;
	UStaticMesh* Plane = S.BgPlaneMesh.LoadSynchronous();

	// Stars: one plane; the material tiles in world space and scrolls by ScrollUU.
	if (UMaterialInterface* M = S.BgStarMaterial.LoadSynchronous())
	{
		StarPlane = NewObject<UStaticMeshComponent>(this, TEXT("StarPlane"));
		StarPlane->SetupAttachment(RootComponent);
		StarPlane->SetStaticMesh(Plane);
		StarPlane->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		StarPlane->SetCastShadow(false);
		StarPlane->SetGenerateOverlapEvents(false);
		StarPlane->SetCanEverAffectNavigation(false);
		// Covers the view at the star depth with the camera anywhere in its follow range.
		StarHalfWidthM = FMath::Max(C.BgChunkWidthM * 0.5f, StarView.MaxHalfWidthM() + C.CameraMaxLateralOffsetM + Margin);
		StarSpanM = FVector2D(StarView.BottomM - Margin, StarView.TopM + Margin);
		StarPlane->SetRelativeLocation(FVector((StarSpanM.X + StarSpanM.Y) * 0.5f, 0.f, C.BgStarDepthM) * UnitsPerMeter);
		StarPlane->SetRelativeScale3D(FVector((StarSpanM.Y - StarSpanM.X) * UnitsPerMeter / PlaneUU, 2.f * StarHalfWidthM * UnitsPerMeter / PlaneUU, 1.f));
		StarMaterial = UMaterialInstanceDynamic::Create(M, this);
		StarMaterial->SetScalarParameterValue(TEXT("TileUU"), C.BgStarTileSizeM * UnitsPerMeter);
		StarMaterial->SetScalarParameterValue(TEXT("Brightness"), C.BgStarBrightness);
		StarMaterial->SetScalarParameterValue(TEXT("Saturation"), C.BgStarSaturation);
		StarMaterial->SetScalarParameterValue(TEXT("ScrollUU"), 0.f);
		StarPlane->SetMaterial(0, StarMaterial);
		StarPlane->RegisterComponent();
	}
	else
	{
		UE_LOG(LogStgBackground, Warning, TEXT("No star material (run tools/setup_background.py): star layer off"));
	}

	UMaterialInterface* Atlas = S.BgAtlasMaterial.LoadSynchronous();
	if (!Atlas || !Plane || !LoadPieces())
	{
		UE_LOG(LogStgBackground, Warning, TEXT("Station layer off (atlas material %s, %d pieces)"), Atlas ? TEXT("ok") : TEXT("missing"), Pieces.Num());
		return;
	}
	AtlasMaterial = UMaterialInstanceDynamic::Create(Atlas, this);
	AtlasMaterial->SetScalarParameterValue(TEXT("Brightness"), C.BgBrightness);
	AtlasMaterial->SetScalarParameterValue(TEXT("Saturation"), C.BgSaturation);

	// Enough chunks that the window plus the longest overhang is always covered, plus one ahead.
	OverhangM = StgBgLayout::MaxOverhangM(Params, Pieces);
	const int32 Count = FMath::CeilToInt32((StationTop - WindowBottomM + OverhangM) / Params.ChunkLengthM) + 2;
	for (int32 I = 0; I < Count; ++I)
	{
		UInstancedStaticMeshComponent* Ism = NewObject<UInstancedStaticMeshComponent>(this, *FString::Printf(TEXT("Chunk%d"), I));
		Ism->SetupAttachment(RootComponent);
		Ism->SetStaticMesh(Plane);
		Ism->SetMaterial(0, AtlasMaterial);
		Ism->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Ism->SetCastShadow(false);
		// Moved every frame: skip overlap and navigation updates (visual only).
		Ism->SetGenerateOverlapEvents(false);
		Ism->SetCanEverAffectNavigation(false);
		Ism->NumCustomDataFloats = 4;
		Ism->SetMobility(EComponentMobility::Movable);
		Ism->RegisterComponent();
		ChunkMeshes.Add(Ism);
		FChunk Chunk;
		Chunk.Mesh = Ism;
		Chunks.Add(Chunk);
		Fill(Chunks.Last(), I - 1);   // chunk -1 starts below the window so its links reach in
	}
	PlaceChunks();
	UE_LOG(LogStgBackground, Log, TEXT("Background: seed %d, %d pieces, %d chunks, %d instances"), Params.Seed, Pieces.Num(), Chunks.Num(), NumInstances());
}

void AStgBackgroundScroller::Fill(FChunk& Chunk, int64 Index)
{
	Chunk.Index = Index;
	UInstancedStaticMeshComponent* Ism = Chunk.Mesh;
	Ism->ClearInstances();
	const TArray<FStgBgInstance> Items = StgBgLayout::GenerateChunk(Params, Pieces, Index);

	TArray<FTransform> Transforms;
	Transforms.Reserve(Items.Num());
	int32 Order[3] = { 0, 0, 0 };
	for (const FStgBgInstance& It : Items)
	{
		const FStgBgPiece& P = Pieces[It.Piece];
		const int32 Layer = It.Role == EStgBgRole::Platform ? 1 : It.Role == EStgBgRole::Decor ? 2 : 0;
		const float Z = DepthM[Layer] + OrderStepM * Order[Layer]++;
		// Engine plane: U (image columns) along local +X, V (rows) along local +Y. Yaw 90 puts the
		// image width along +Y and its top toward +X (Rot 0); each Rot adds 90 degrees clockwise.
		Transforms.Add(FTransform(
			FRotator(0.f, 90.f + 90.f * It.Rot, 0.f),
			FVector(It.CenterM.X, It.CenterM.Y, Z) * UnitsPerMeter,
			FVector(P.WidthM * It.Scale * UnitsPerMeter / PlaneUU, P.HeightM * It.Scale * UnitsPerMeter / PlaneUU, 1.f)));
	}
	Ism->AddInstances(Transforms, false);
	for (int32 I = 0; I < Items.Num(); ++I)
	{
		const FVector4f& UV = Pieces[Items[I].Piece].UV;
		const float Data[4] = { UV.X, UV.Y, UV.Z - UV.X, UV.W - UV.Y };
		Ism->SetCustomData(I, TArrayView<const float>(Data, 4), I == Items.Num() - 1);
	}
}

float AStgBackgroundScroller::ChunkBottomM(const FChunk& Chunk) const
{
	return WindowBottomM + Chunk.Index * Params.ChunkLengthM - StationScrollM;
}

void AStgBackgroundScroller::PlaceChunks()
{
	// Recycle every chunk whose content (including its overhang) is fully below the window.
	int64 Highest = MIN_int64;
	for (const FChunk& C : Chunks) Highest = FMath::Max(Highest, C.Index);
	for (FChunk& C : Chunks)
	{
		if (ChunkBottomM(C) + Params.ChunkLengthM + OverhangM < WindowBottomM)
		{
			Fill(C, ++Highest);
		}
	}
	for (FChunk& C : Chunks)
	{
		C.Mesh->SetRelativeLocation(FVector(ChunkBottomM(C) * UnitsPerMeter, 0.f, 0.f));
	}
}

FVector2D AStgBackgroundScroller::StationCoverageM() const
{
	if (Chunks.Num() == 0) return FVector2D::ZeroVector;
	float Lo = TNumericLimits<float>::Max();
	float Hi = -TNumericLimits<float>::Max();
	for (const FChunk& C : Chunks)
	{
		Lo = FMath::Min(Lo, ChunkBottomM(C));
		Hi = FMath::Max(Hi, ChunkBottomM(C) + Params.ChunkLengthM);
	}
	return FVector2D(Lo, Hi);
}

void AStgBackgroundScroller::Tick(float Dt)
{
	Super::Tick(Dt);
	const AStgGameMode* Game = GetWorld()->GetAuthGameMode<AStgGameMode>();
	if (Game && Game->IsGameOver()) return;   // the background stops with the game
	if (GetWorld()->IsPaused()) return;       // also within the frame the pause was requested
	StarScrollM += StarSpeedMps * Dt;
	StationScrollM += StationSpeedMps * Dt;
	if (StarMaterial) StarMaterial->SetScalarParameterValue(TEXT("ScrollUU"), StarScrollM * UnitsPerMeter);
	if (Chunks.Num() > 0) PlaceChunks();
}
