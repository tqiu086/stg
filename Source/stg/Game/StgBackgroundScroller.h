// Scrolling background (GAME_SPEC section 7). Visual only: no collision, nothing in gameplay reads it.
//
// Two layers below the play plane:
//  - Stars: one fixed plane (BgChunkWidth x 2 * BgChunkLength) whose material scrolls a world-space
//    tiled texture down the screen at BgStarSpeed.
//  - Stations: a ring of chunks, each BgChunkLength tall and BgChunkWidth wide, each one instanced
//    mesh of atlas quads (platforms, connectors, decorations). Chunks move down at BgStationSpeed; a
//    chunk that has left the window is refilled with the next chunk index and moved to the top. The
//    content of chunk k is StgBgLayout::GenerateChunk(BgSeed, k), so a seed always gives one layout.
// Scrolling stops on game over and while the world is paused (this actor does not tick when paused).
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/StgBgLayout.h"
#include "StgBackgroundScroller.generated.h"

class UInstancedStaticMeshComponent;
class UMaterialInstanceDynamic;
class UStaticMeshComponent;

UCLASS()
class STG_API AStgBackgroundScroller : public AActor
{
	GENERATED_BODY()

public:
	AStgBackgroundScroller();
	virtual void Tick(float DeltaSeconds) override;

	// ---- For scenarios and tests
	float GetStationScrollM() const { return StationScrollM; }
	float GetStarScrollM() const { return StarScrollM; }
	int32 NumChunks() const { return Chunks.Num(); }
	int32 NumInstances() const;
	/** Lowest chunk bottom and highest chunk top (forward meters, world) of the station layer. */
	FVector2D StationCoverageM() const;
	/** Lateral half width (m) of the star plane around field center. */
	float GetStarHalfWidthM() const { return StarHalfWidthM; }
	/** Forward span (m) of the star plane: bottom, top. */
	FVector2D GetStarSpanM() const { return StarSpanM; }
	/** Bottom of the view at the station layers (chunks are recycled below it). */
	float GetViewBottomM() const { return WindowBottomM; }
	int32 NumPieces() const { return Pieces.Num(); }

protected:
	virtual void BeginPlay() override;

private:
	struct FChunk
	{
		TObjectPtr<UInstancedStaticMeshComponent> Mesh;
		int64 Index = 0;
	};

	bool LoadPieces();
	void Fill(FChunk& Chunk, int64 Index);
	float ChunkBottomM(const FChunk& Chunk) const;
	void PlaceChunks();

	UPROPERTY() TObjectPtr<UStaticMeshComponent> StarPlane;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> StarMaterial;
	UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> AtlasMaterial;
	UPROPERTY() TArray<TObjectPtr<UInstancedStaticMeshComponent>> ChunkMeshes;   // keeps them alive
	TArray<FChunk> Chunks;

	FStgBgParams Params;
	TArray<FStgBgPiece> Pieces;
	float UnitsPerMeter = 0.f;
	float WindowBottomM = 0.f;
	float OverhangM = 0.f;
	float StarSpeedMps = 0.f;
	float StationSpeedMps = 0.f;
	float StationScrollM = 0.f;
	float StarScrollM = 0.f;
	float StarHalfWidthM = 0.f;
	FVector2D StarSpanM = FVector2D::ZeroVector;
	float DepthM[3] = { 0.f, 0.f, 0.f };   // connectors, platforms, decor
};
