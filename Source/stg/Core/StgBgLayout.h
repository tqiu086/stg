// Background station layout: a pure function of (seed, chunk index). No world access, so the same
// seed always gives the same chunks and automation tests can check the layout directly.
//
// Chunk-local coordinates, meters: X = forward from the chunk bottom (0..ChunkLength, up the screen),
// Y = lateral (right), 0 = field center. A piece at Rot 0 shows its image upright (image width along
// +Y, image top toward +X); each Rot step turns it a further 90 degrees clockwise on screen.
//
// Layout (GAME_SPEC section 7): platforms walk up each lane with a random gap; consecutive platforms
// are joined by straight link connectors laid along the lane line, their ends tucked under the
// platform edges; the last link of a lane reaches into the next chunk's first platform, so lanes run
// on across chunk seams. Bridges join neighbouring lanes where two platforms line up, from one deck
// edge to the other. Decorations sit only on walkable deck cells, never overlapping.
#pragma once

#include "CoreMinimal.h"

class UDataTable;
class UStgWorldConfig;

enum class EStgBgRole : uint8 { Platform, Link, Bridge, Junction, Spare, Decor };

struct STG_API FStgBgPiece
{
	FName Id;
	EStgBgRole Role = EStgBgRole::Spare;
	float WidthM = 0.f;            // image width, unrotated (decor: before BgDecorScale)
	float HeightM = 0.f;
	FVector4f UV = FVector4f(0, 0, 1, 1);   // atlas rect: U0, V0, U1, V1
	int32 MaskCols = 0;            // walkable deck mask (platforms), row 0 = image top
	int32 MaskRows = 0;
	TArray<bool> Mask;

	bool Walkable(int32 Col, int32 Row) const
	{
		return Col >= 0 && Row >= 0 && Col < MaskCols && Row < MaskRows && Mask[Row * MaskCols + Col];
	}
};

struct STG_API FStgBgParams
{
	int32 Seed = 0;
	float ChunkLengthM = 0.f;
	float ChunkWidthM = 0.f;
	TArray<float> LanesM;
	float GapMinM = 0.f;
	float GapMaxM = 0.f;
	float TuckMinM = 0.f;
	float TuckMaxM = 0.f;
	int32 BridgesPerLanePair = 0;
	float JunctionChance = 0.f;
	int32 DecorMin = 0;
	int32 DecorMax = 0;
	float DecorScale = 0.f;
	float DecorMarginM = 0.f;
	float MaskCellM = 0.f;

	static FStgBgParams FromConfig(const UStgWorldConfig& C);
};

struct STG_API FStgBgInstance
{
	int32 Piece = INDEX_NONE;      // index into the piece array
	EStgBgRole Role = EStgBgRole::Spare;
	FVector2D CenterM = FVector2D::ZeroVector;
	int32 Rot = 0;                 // quarter turns clockwise on screen
	float Scale = 1.f;
	int32 OnPlatform = INDEX_NONE; // decor: index of its platform instance in the same chunk

	bool operator==(const FStgBgInstance& O) const
	{
		return Piece == O.Piece && Role == O.Role && CenterM == O.CenterM && Rot == O.Rot && Scale == O.Scale && OnPlatform == O.OnPlatform;
	}
};

namespace StgBgLayout
{
	/** Read the rows of bg_atlas.csv. Returns false (with problems) if a row is malformed. */
	STG_API bool ParsePieces(const UDataTable& Table, TArray<FStgBgPiece>& OutPieces, TArray<FString>& OutProblems);

	/** All instances of one chunk. Deterministic in (Params.Seed, ChunkIndex). */
	STG_API TArray<FStgBgInstance> GenerateChunk(const FStgBgParams& Params, const TArray<FStgBgPiece>& Pieces, int64 ChunkIndex);

	/** On-screen size of an instance: X = forward extent, Y = lateral extent (rotation and scale applied). */
	STG_API FVector2D Extent(const FStgBgPiece& Piece, int32 Rot, float Scale);

	/** True if the chunk-local point lies on a walkable deck cell of the platform instance. */
	STG_API bool IsOnDeck(const FStgBgPiece& Platform, const FStgBgInstance& Inst, const FVector2D& PointM, float MaskCellM);

	/** Forward position (chunk-local) where lane LaneIndex's first platform starts in chunk ChunkIndex. */
	STG_API float LaneStartM(const FStgBgParams& Params, int64 ChunkIndex, int32 LaneIndex);

	/** How far a chunk's pieces can reach above its top edge (lane links into the next chunk). */
	STG_API float MaxOverhangM(const FStgBgParams& Params, const TArray<FStgBgPiece>& Pieces);
}
