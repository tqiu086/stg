#include "Core/StgBgLayout.h"

#include "Data/StgDataRows.h"
#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"
#include "Math/RandomStream.h"

namespace
{
	// Independent, reproducible streams for (seed, chunk, purpose).
	int32 MixSeed(int32 Seed, int64 Chunk, int32 Salt)
	{
		uint64 H = uint64(uint32(Seed)) * 0x9E3779B97F4A7C15ull;
		H ^= uint64(Chunk) * 0xC2B2AE3D27D4EB4Full;
		H ^= uint64(uint32(Salt)) * 0x165667B19E3779F9ull;
		H ^= H >> 33; H *= 0xFF51AFD7ED558CCDull;
		H ^= H >> 33; H *= 0xC4CEB9FE1A85EC53ull;
		H ^= H >> 33;
		return int32(uint32(H) & 0x7FFFFFFFu);
	}

	enum ESalt : int32 { SaltLane = 10, SaltLaneStart = 100, SaltBridge = 200, SaltDecor = 300 };

	// Screen vectors (Sx = lateral, Sy = forward). Clockwise on screen: (x, y) -> (y, -x).
	FVector2D RotCW(FVector2D S, int32 Q) { for (Q &= 3; Q > 0; --Q) S = FVector2D(S.Y, -S.X); return S; }
	FVector2D RotCCW(FVector2D S, int32 Q) { for (Q &= 3; Q > 0; --Q) S = FVector2D(-S.Y, S.X); return S; }

	/** Image coordinates (meters from the image top-left; u right, v down) of a chunk-local point. */
	FVector2D ToImage(const FStgBgPiece& P, int32 Rot, float Scale, const FVector2D& Center, const FVector2D& PointM)
	{
		FVector2D S((PointM.Y - Center.Y) / Scale, (PointM.X - Center.X) / Scale);
		S = RotCCW(S, Rot);
		return FVector2D(S.X + P.WidthM * 0.5f, P.HeightM * 0.5f - S.Y);
	}

	/** Chunk-local offset from the piece center (scale 1) of an image point (meters, u right, v down). */
	FVector2D FromImage(const FStgBgPiece& P, int32 Rot, const FVector2D& UV)
	{
		const FVector2D S = RotCW(FVector2D(UV.X - P.WidthM * 0.5f, P.HeightM * 0.5f - UV.Y), Rot);
		return FVector2D(S.Y, S.X);
	}

	/** Walkable deck of a platform at a rotation, on a grid aligned with the chunk (local to its center). */
	struct FDeckGrid
	{
		int32 Cols = 0;                    // along Y (lateral)
		int32 Rows = 0;                    // along X (forward), row 0 at the bottom
		float Cell = 1.f;
		FVector2D Origin = FVector2D::ZeroVector;   // bottom-left corner relative to the center (X, Y)
		TArray<bool> Bits;

		bool At(int32 C, int32 R) const { return C >= 0 && R >= 0 && C < Cols && R < Rows && Bits[R * Cols + C]; }
		float ColLeft(int32 C) const { return Origin.Y + C * Cell; }
		float RowBottom(int32 R) const { return Origin.X + R * Cell; }
		int32 RowAt(float LocalX) const { return FMath::FloorToInt32((LocalX - Origin.X) / Cell); }

		static FDeckGrid Build(const FStgBgPiece& P, int32 Rot, float CellM)
		{
			// The grid is the mask's own lattice turned with the piece (mask cells start at the
			// image's top-left corner), so each grid cell is exactly one mask cell.
			FDeckGrid G;
			G.Cell = CellM;
			const FVector2D A = FromImage(P, Rot, FVector2D(0.f, 0.f));
			const FVector2D B = FromImage(P, Rot, FVector2D(P.MaskCols * CellM, P.MaskRows * CellM));
			G.Origin = FVector2D(FMath::Min(A.X, B.X), FMath::Min(A.Y, B.Y));
			G.Rows = FMath::RoundToInt32(FMath::Abs(A.X - B.X) / CellM);
			G.Cols = FMath::RoundToInt32(FMath::Abs(A.Y - B.Y) / CellM);
			G.Bits.SetNumZeroed(G.Cols * G.Rows);
			for (int32 R = 0; R < G.Rows; ++R)
			{
				for (int32 C = 0; C < G.Cols; ++C)
				{
					const FVector2D Local(G.Origin.X + (R + 0.5f) * CellM, G.Origin.Y + (C + 0.5f) * CellM);
					const FVector2D UV = ToImage(P, Rot, 1.f, FVector2D::ZeroVector, Local);
					G.Bits[R * G.Cols + C] = P.Walkable(FMath::FloorToInt32(UV.X / CellM), FMath::FloorToInt32(UV.Y / CellM));
				}
			}
			return G;
		}

		/** Deck runs [left, right) in local Y on the lowest (bLowest) or highest row that has deck. */
		TArray<FVector2D> EdgeRuns(bool bLowest) const
		{
			TArray<FVector2D> Runs;
			for (int32 I = 0; I < Rows; ++I)
			{
				const int32 R = bLowest ? I : Rows - 1 - I;
				for (int32 C = 0; C < Cols; ++C)
				{
					if (!At(C, R)) continue;
					int32 E = C;
					while (At(E + 1, R)) ++E;
					Runs.Add(FVector2D(ColLeft(C), ColLeft(E + 1)));
					C = E;
				}
				if (Runs.Num() > 0) break;
			}
			return Runs;
		}
	};

	struct FPlaced
	{
		int32 Inst = INDEX_NONE;
		int32 Piece = INDEX_NONE;
		FVector2D Center = FVector2D::ZeroVector;
		float Bottom = 0.f;
		float Top = 0.f;
		float AttachWidth = 0.f;           // width of deck shared by the bottom and top edges
		FDeckGrid Grid;
	};

	/** Long axis length and thickness of a connector, and the rotations that lay it along X or Y. */
	struct FConnectorShape
	{
		float Length = 0.f;
		float Thick = 0.f;
		bool bLongIsWidth = true;
	};
	FConnectorShape Shape(const FStgBgPiece& P)
	{
		FConnectorShape S;
		S.bLongIsWidth = P.WidthM >= P.HeightM;
		S.Length = FMath::Max(P.WidthM, P.HeightM);
		S.Thick = FMath::Min(P.WidthM, P.HeightM);
		return S;
	}

	class FChunkBuilder
	{
	public:
		FChunkBuilder(const FStgBgParams& InParams, const TArray<FStgBgPiece>& InPieces, int64 InChunk)
			: Params(InParams), Pieces(InPieces), Chunk(InChunk)
		{
			for (int32 I = 0; I < Pieces.Num(); ++I)
			{
				switch (Pieces[I].Role)
				{
				case EStgBgRole::Platform: Platforms.Add(I); break;
				case EStgBgRole::Link: Links.Add(I); Spans.Add(I); break;
				case EStgBgRole::Bridge: Spans.Add(I); break;
				case EStgBgRole::Junction: Junctions.Add(I); break;
				case EStgBgRole::Decor: Decor.Add(I); break;
				default: break;
				}
			}
			Decor.Sort([this](int32 A, int32 B) { return Pieces[A].WidthM * Pieces[A].HeightM < Pieces[B].WidthM * Pieces[B].HeightM; });
		}

		TArray<FStgBgInstance> Build()
		{
			if (Platforms.Num() == 0 || Links.Num() == 0) return Out;
			TArray<TArray<FPlaced>> Lanes;
			for (int32 L = 0; L < Params.LanesM.Num(); ++L) Lanes.Add(BuildLane(L));
			for (int32 L = 0; L + 1 < Lanes.Num(); ++L) BuildBridges(L, Lanes[L], Lanes[L + 1]);
			int32 Order = 0;
			for (const TArray<FPlaced>& Lane : Lanes)
			{
				for (const FPlaced& P : Lane) PlaceDecor(P, Order++);
			}
			return Out;
		}

	private:
		const FStgBgParams& Params;
		const TArray<FStgBgPiece>& Pieces;
		int64 Chunk;
		TArray<int32> Platforms, Links, Spans, Junctions, Decor;
		TArray<FStgBgInstance> Out;

		int32 Add(int32 Piece, const FVector2D& Center, int32 Rot, float Scale = 1.f, int32 OnPlatform = INDEX_NONE)
		{
			FStgBgInstance I;
			I.Piece = Piece;
			I.Role = Pieces[Piece].Role;
			I.CenterM = Center;
			I.Rot = Rot & 3;
			I.Scale = Scale;
			I.OnPlatform = OnPlatform;
			return Out.Add(I);
		}

		TArray<FPlaced> BuildLane(int32 LaneIndex)
		{
			TArray<FPlaced> Placed;
			FRandomStream R(MixSeed(Params.Seed, Chunk, SaltLane + LaneIndex));
			const float LaneY = Params.LanesM[LaneIndex];
			const float Limit = Params.ChunkLengthM + StgBgLayout::LaneStartM(Params, Chunk + 1, LaneIndex);
			const float Cell = Params.MaskCellM;
			float Cursor = StgBgLayout::LaneStartM(Params, Chunk, LaneIndex);

			for (int32 Guard = 0; Guard < 32; ++Guard)
			{
				bool bPlaced = false;
				for (int32 Attempt = 0; Attempt < 16 && !bPlaced; ++Attempt)
				{
					const int32 Piece = Platforms[R.RandRange(0, Platforms.Num() - 1)];
					const int32 Rot = R.RandRange(0, 3);
					const FVector2D Ext = StgBgLayout::Extent(Pieces[Piece], Rot, 1.f);
					if (Cursor + Ext.X > Limit - Params.GapMinM) continue;

					// The lane line must cross deck on both the bottom and the top edge, so links
					// above and below attach to the platform where it really has a floor.
					FDeckGrid Grid = FDeckGrid::Build(Pieces[Piece], Rot, Cell);
					FVector2D Best(0.f, -1.f);
					for (const FVector2D& A : Grid.EdgeRuns(true))
					{
						for (const FVector2D& B : Grid.EdgeRuns(false))
						{
							const FVector2D I(FMath::Max(A.X, B.X), FMath::Min(A.Y, B.Y));
							if (I.Y - I.X > Best.Y - Best.X) Best = I;
						}
					}
					if (Best.Y - Best.X < Cell) continue;
					const float Attach = R.FRandRange(Best.X + Cell * 0.5f, Best.Y - Cell * 0.5f);

					FPlaced P;
					P.Piece = Piece;
					P.Center = FVector2D(Cursor + Ext.X * 0.5f, LaneY - Attach);
					P.Bottom = Cursor;
					P.Top = Cursor + Ext.X;
					P.AttachWidth = Best.Y - Best.X;
					P.Grid = MoveTemp(Grid);
					P.Inst = Add(Piece, P.Center, Rot);
					if (Placed.Num() > 0)
					{
						const FPlaced& Prev = Placed.Last();
						AddSpan(R, true, LaneY, Prev.Top, P.Bottom, FMath::Min(Prev.AttachWidth, P.AttachWidth) + 2.f * Cell, false);
					}
					Placed.Add(MoveTemp(P));
					Cursor = Placed.Last().Top + R.FRandRange(Params.GapMinM, Params.GapMaxM);
					bPlaced = true;
				}
				if (!bPlaced) break;
			}
			// Into the next chunk: ends under that chunk's first platform in this lane.
			if (Placed.Num() > 0)
			{
				AddSpan(R, true, LaneY, Placed.Last().Top, Limit, Placed.Last().AttachWidth + 2.f * Cell, false);
			}
			return Placed;
		}

		/**
		 * Lay straight connectors from From to To (forward if bAlongX, else lateral) at the fixed
		 * cross position, ends tucked under the platforms. Pieces are never stretched: a long gap
		 * gets several segments that overlap evenly. Returns the number of segments.
		 */
		int32 AddSpan(FRandomStream& R, bool bAlongX, float Fixed, float From, float To, float MaxThick, bool bAllowBridges,
			int32 ForcePiece = INDEX_NONE)
		{
			const float Tuck = R.FRandRange(Params.TuckMinM, Params.TuckMaxM);
			const float Start = From - Tuck;
			const float End = To + Tuck;
			const float Span = End - Start;

			int32 Piece = ForcePiece;
			if (Piece == INDEX_NONE)
			{
				const TArray<int32>& Pool = bAllowBridges ? Spans : Links;
				TArray<int32> Fit;
				for (int32 C : Pool)
				{
					const FConnectorShape S = Shape(Pieces[C]);
					const bool bThin = S.Thick <= MaxThick;
					const bool bNotTooLong = S.Length <= Span + 2.f * Params.TuckMaxM;
					if (bThin && bNotTooLong) Fit.Add(C);
				}
				if (Fit.Num() == 0)
				{
					for (int32 C : Pool)
					{
						if (Shape(Pieces[C]).Length <= Span + 2.f * Params.TuckMaxM) Fit.Add(C);
					}
				}
				if (Fit.Num() == 0)
				{
					Fit = Pool;
					Fit.Sort([this](int32 A, int32 B) { return Shape(Pieces[A]).Length < Shape(Pieces[B]).Length; });
					Fit.SetNum(1);
				}
				Piece = Fit[R.RandRange(0, Fit.Num() - 1)];
			}
			const FConnectorShape S = Shape(Pieces[Piece]);
			// Long axis along X needs the image width turned to forward (odd rotation) unless the
			// image is already tall; along Y the opposite.
			const bool bOdd = (bAlongX == S.bLongIsWidth);
			const int32 Rot = (bOdd ? 1 : 0) + 2 * R.RandRange(0, 1);

			const int32 N = FMath::Max(1, FMath::CeilToInt32(Span / S.Length));
			const float Step = N > 1 ? (Span - S.Length) / (N - 1) : 0.f;
			for (int32 J = 0; J < N; ++J)
			{
				const float Along = N > 1 ? Start + S.Length * 0.5f + J * Step : (Start + End) * 0.5f;
				Add(Piece, bAlongX ? FVector2D(Along, Fixed) : FVector2D(Fixed, Along), Rot);
			}
			if (!bAlongX && N >= 3 && Junctions.Num() > 0 && R.FRand() < Params.JunctionChance)
			{
				const int32 J = Junctions[R.RandRange(0, Junctions.Num() - 1)];
				Add(J, FVector2D(Fixed, (Start + End) * 0.5f), R.RandRange(0, 3));
			}
			return N;
		}

		/** Deck edge of a platform at local row R: rightmost (bRight) or leftmost, plus the rim. */
		static bool DeckEdge(const FPlaced& P, int32 Row, bool bRight, float& OutY)
		{
			const FDeckGrid& G = P.Grid;
			for (int32 I = 0; I < G.Cols; ++I)
			{
				const int32 C = bRight ? G.Cols - 1 - I : I;
				if (G.At(C, Row))
				{
					OutY = P.Center.Y + (bRight ? G.ColLeft(C + 1) + G.Cell : G.ColLeft(C) - G.Cell);
					return true;
				}
			}
			return false;
		}

		void BuildBridges(int32 LeftLane, const TArray<FPlaced>& Left, const TArray<FPlaced>& Right)
		{
			FRandomStream R(MixSeed(Params.Seed, Chunk, SaltBridge + LeftLane));
			TArray<TPair<int32, int32>> Pairs;
			for (int32 A = 0; A < Left.Num(); ++A)
			{
				for (int32 B = 0; B < Right.Num(); ++B) Pairs.Add({ A, B });
			}
			for (int32 I = Pairs.Num() - 1; I > 0; --I) Pairs.Swap(I, R.RandRange(0, I));

			TArray<float> Used;
			int32 Made = 0;
			for (const TPair<int32, int32>& Pair : Pairs)
			{
				if (Made >= Params.BridgesPerLanePair) break;
				const FPlaced& P = Left[Pair.Key];
				const FPlaced& Q = Right[Pair.Value];
				const int32 Piece = Spans[R.RandRange(0, Spans.Num() - 1)];
				const float Thick = Shape(Pieces[Piece]).Thick;
				const float Cell = Params.MaskCellM;
				const float Lo = FMath::Max(P.Bottom, Q.Bottom) + Thick * 0.5f + Cell;
				const float Hi = FMath::Min(P.Top, Q.Top) - Thick * 0.5f - Cell;
				if (Hi < Lo) continue;
				for (int32 Try = 0; Try < 6; ++Try)
				{
					const float X = R.FRandRange(Lo, Hi);
					bool bClear = true;
					for (float U : Used) bClear &= FMath::Abs(U - X) >= Thick + Params.GapMinM;
					if (!bClear) continue;
					// Both decks must reach their facing edge across the bridge's whole width.
					float PEdge = TNumericLimits<float>::Max();
					float QEdge = -TNumericLimits<float>::Max();
					bool bOk = true;
					for (float Off = -Thick * 0.5f; Off <= Thick * 0.5f && bOk; Off += Cell * 0.5f)
					{
						float Y = 0.f;
						bOk &= DeckEdge(P, P.Grid.RowAt(X + Off - P.Center.X), true, Y);
						PEdge = FMath::Min(PEdge, Y);
						bOk &= bOk && DeckEdge(Q, Q.Grid.RowAt(X + Off - Q.Center.X), false, Y);
						QEdge = FMath::Max(QEdge, Y);
					}
					if (!bOk || QEdge - PEdge < Params.GapMinM) continue;
					AddSpan(R, false, X, PEdge, QEdge, Thick, true, Piece);
					Used.Add(X);
					++Made;
					break;
				}
			}
		}

		void PlaceDecor(const FPlaced& P, int32 Order)
		{
			if (Decor.Num() == 0) return;
			FRandomStream R(MixSeed(Params.Seed, Chunk, SaltDecor + Order));
			const FDeckGrid& G = P.Grid;
			TArray<FIntPoint> Deck;
			for (int32 Row = 0; Row < G.Rows; ++Row)
			{
				for (int32 C = 0; C < G.Cols; ++C)
				{
					if (G.At(C, Row)) Deck.Add(FIntPoint(C, Row));
				}
			}
			if (Deck.Num() == 0) return;

			const int32 Want = R.RandRange(Params.DecorMin, Params.DecorMax);
			TArray<FBox2D> Boxes;    // local X/Y
			auto TryPlace = [&](int32 Piece, int32 Rot, const FVector2D& C) -> bool
			{
				const FVector2D Ext = StgBgLayout::Extent(Pieces[Piece], Rot, Params.DecorScale);
				const FBox2D Box(C - Ext * 0.5f, C + Ext * 0.5f);
				// Every deck cell under the footprint must be walkable (the rim is never walkable).
				const int32 R0 = FMath::FloorToInt32((Box.Min.X - G.Origin.X) / G.Cell);
				const int32 R1 = FMath::FloorToInt32((Box.Max.X - G.Origin.X - KINDA_SMALL_NUMBER) / G.Cell);
				const int32 C0 = FMath::FloorToInt32((Box.Min.Y - G.Origin.Y) / G.Cell);
				const int32 C1 = FMath::FloorToInt32((Box.Max.Y - G.Origin.Y - KINDA_SMALL_NUMBER) / G.Cell);
				for (int32 Row = R0; Row <= R1; ++Row)
				{
					for (int32 Col = C0; Col <= C1; ++Col)
					{
						if (!G.At(Col, Row)) return false;
					}
				}
				const FBox2D Padded = Box.ExpandBy(Params.DecorMarginM);
				for (const FBox2D& B : Boxes)
				{
					if (Padded.Intersect(B)) return false;
				}
				Boxes.Add(Box);
				Add(Piece, P.Center + C, Rot, Params.DecorScale, P.Inst);
				return true;
			};

			// Random tries over all decor first.
			for (int32 A = 0; A < Want * 30 && Boxes.Num() < Want; ++A)
			{
				const FIntPoint Cell = Deck[R.RandRange(0, Deck.Num() - 1)];
				const FVector2D C(G.RowBottom(Cell.Y) + R.FRandRange(0.f, G.Cell), G.ColLeft(Cell.X) + R.FRandRange(0.f, G.Cell));
				TryPlace(Decor[R.RandRange(0, Decor.Num() - 1)], R.RandRange(0, 3), C);
			}
			// Then make sure of the minimum: the smallest pieces, every deck cell, in a shuffled order.
			if (Boxes.Num() < Params.DecorMin)
			{
				TArray<FIntPoint> Order = Deck;
				for (int32 I = Order.Num() - 1; I > 0; --I) Order.Swap(I, R.RandRange(0, I));
				const int32 Small = FMath::Max(1, Decor.Num() / 3);
				for (int32 S = 0; S < Small && Boxes.Num() < Params.DecorMin; ++S)
				{
					const int32 Piece = Decor[(S + R.RandRange(0, Small - 1)) % Small];
					for (int32 Rot = 0; Rot < 2 && Boxes.Num() < Params.DecorMin; ++Rot)
					{
						for (const FIntPoint& Cell : Order)
						{
							// Cell centers and cell corners, so pieces an even or odd number of cells wide both fit.
							for (int32 Off = 0; Off < 4 && Boxes.Num() < Params.DecorMin; ++Off)
							{
								const FVector2D C(G.RowBottom(Cell.Y) + G.Cell * ((Off & 1) ? 1.f : 0.5f),
									G.ColLeft(Cell.X) + G.Cell * ((Off & 2) ? 1.f : 0.5f));
								if (TryPlace(Piece, Rot, C)) break;
							}
						}
					}
				}
			}
		}
	};
}

FStgBgParams FStgBgParams::FromConfig(const UStgWorldConfig& C)
{
	FStgBgParams P;
	P.Seed = C.BgSeed;
	P.ChunkLengthM = C.BgChunkLengthM;
	P.ChunkWidthM = C.BgChunkWidthM;
	P.LanesM = { C.BgLaneLateral1M, C.BgLaneLateral2M, C.BgLaneLateral3M };
	P.LanesM.Sort();
	P.GapMinM = C.BgLaneGapMinM;
	P.GapMaxM = C.BgLaneGapMaxM;
	P.TuckMinM = C.BgConnectorTuckMinM;
	P.TuckMaxM = C.BgConnectorTuckMaxM;
	P.BridgesPerLanePair = C.BgBridgesPerLanePair;
	P.JunctionChance = C.BgJunctionChance;
	P.DecorMin = C.BgDecorMin;
	P.DecorMax = C.BgDecorMax;
	P.DecorScale = C.BgDecorScale;
	P.DecorMarginM = C.BgDecorMarginM;
	P.MaskCellM = C.BgMaskCellM;
	return P;
}

bool StgBgLayout::ParsePieces(const UDataTable& Table, TArray<FStgBgPiece>& OutPieces, TArray<FString>& OutProblems)
{
	static const TMap<FString, EStgBgRole> Roles = {
		{ TEXT("platform"), EStgBgRole::Platform }, { TEXT("link"), EStgBgRole::Link }, { TEXT("bridge"), EStgBgRole::Bridge },
		{ TEXT("junction"), EStgBgRole::Junction }, { TEXT("spare"), EStgBgRole::Spare }, { TEXT("decor"), EStgBgRole::Decor } };
	const int32 Before = OutProblems.Num();
	for (const FName& Name : Table.GetRowNames())
	{
		const FStgBgPieceRow* Row = Table.FindRow<FStgBgPieceRow>(Name, TEXT("bg_atlas"));
		if (!Row) continue;
		FStgBgPiece P;
		P.Id = Name;
		const EStgBgRole* Role = Roles.Find(Row->Role);
		if (!Role)
		{
			OutProblems.Add(FString::Printf(TEXT("bg_atlas.csv %s: unknown role '%s'"), *Name.ToString(), *Row->Role));
			continue;
		}
		P.Role = *Role;
		P.WidthM = Row->WidthM;
		P.HeightM = Row->HeightM;
		P.UV = FVector4f(Row->U0, Row->V0, Row->U1, Row->V1);
		if (P.WidthM <= 0.f || P.HeightM <= 0.f)
		{
			OutProblems.Add(FString::Printf(TEXT("bg_atlas.csv %s: size must be positive"), *Name.ToString()));
			continue;
		}
		if (P.Role == EStgBgRole::Platform)
		{
			TArray<FString> Lines;
			Row->Mask.ParseIntoArray(Lines, TEXT("/"));
			if (Row->MaskCols <= 0 || Lines.Num() != Row->MaskRows)
			{
				OutProblems.Add(FString::Printf(TEXT("bg_atlas.csv %s: mask has %d rows, expected %d"), *Name.ToString(), Lines.Num(), Row->MaskRows));
				continue;
			}
			P.MaskCols = Row->MaskCols;
			P.MaskRows = Row->MaskRows;
			for (const FString& L : Lines)
			{
				if (L.Len() != P.MaskCols)
				{
					OutProblems.Add(FString::Printf(TEXT("bg_atlas.csv %s: mask row length %d, expected %d"), *Name.ToString(), L.Len(), P.MaskCols));
					break;
				}
				for (TCHAR Ch : L) P.Mask.Add(Ch == TEXT('1'));
			}
			if (P.Mask.Num() != P.MaskCols * P.MaskRows) continue;
		}
		OutPieces.Add(MoveTemp(P));
	}
	return OutProblems.Num() == Before;
}

TArray<FStgBgInstance> StgBgLayout::GenerateChunk(const FStgBgParams& Params, const TArray<FStgBgPiece>& Pieces, int64 ChunkIndex)
{
	return FChunkBuilder(Params, Pieces, ChunkIndex).Build();
}

FVector2D StgBgLayout::Extent(const FStgBgPiece& Piece, int32 Rot, float Scale)
{
	return (Rot & 1) ? FVector2D(Piece.WidthM, Piece.HeightM) * Scale : FVector2D(Piece.HeightM, Piece.WidthM) * Scale;
}

bool StgBgLayout::IsOnDeck(const FStgBgPiece& Platform, const FStgBgInstance& Inst, const FVector2D& PointM, float MaskCellM)
{
	const FVector2D UV = ToImage(Platform, Inst.Rot, Inst.Scale, Inst.CenterM, PointM);
	return Platform.Walkable(FMath::FloorToInt32(UV.X / MaskCellM), FMath::FloorToInt32(UV.Y / MaskCellM));
}

float StgBgLayout::LaneStartM(const FStgBgParams& Params, int64 ChunkIndex, int32 LaneIndex)
{
	FRandomStream R(MixSeed(Params.Seed, ChunkIndex, SaltLaneStart + LaneIndex));
	return R.FRandRange(0.f, Params.GapMinM * 0.5f);
}

float StgBgLayout::MaxOverhangM(const FStgBgParams& Params, const TArray<FStgBgPiece>& Pieces)
{
	float Longest = 0.f;
	for (const FStgBgPiece& P : Pieces)
	{
		if (P.Role == EStgBgRole::Link) Longest = FMath::Max(Longest, FMath::Max(P.WidthM, P.HeightM));
	}
	return Params.GapMinM * 0.5f + 2.f * Params.TuckMaxM + Longest;
}
