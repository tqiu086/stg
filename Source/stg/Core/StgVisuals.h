// Helpers for greybox visuals: colored unlit materials and render-only mesh components.
#pragma once

#include "CoreMinimal.h"

class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

namespace StgVisuals
{
	/** Dynamic instance of the unlit (or unlit translucent) greybox material with "Color" (and "Opacity" = alpha). */
	STG_API UMaterialInstanceDynamic* MakeColorMaterial(UObject* Outer, const FLinearColor& Color, bool bTranslucent = false);

	/** Synchronous load of a soft mesh reference (greybox meshes are tiny). */
	STG_API UStaticMesh* LoadMesh(const TSoftObjectPtr<UStaticMesh>& Mesh);

	/** Render-only: no collision, no shadows, no navigation. */
	STG_API void MakeRenderOnly(UStaticMeshComponent* Comp);

	/** Scale for a 100 uu basic shape so it spans SizeM meters per axis. */
	STG_API FVector BasicShapeScale(const FVector& SizeM, float UnitsPerMeter);

	/**
	 * Lay the 100 uu BeamMesh cylinder from A to B (meters, play plane) as a round beam of WidthM,
	 * its axis at HeightM (raised to WidthM/2 so it never dips below the play plane).
	 */
	STG_API void PlaceBeam(UStaticMeshComponent* Comp, const FVector2D& A, const FVector2D& B, float WidthM, float HeightM, float UnitsPerMeter);
}
