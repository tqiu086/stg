#include "Core/StgVisuals.h"

#include "Components/StaticMeshComponent.h"
#include "Core/StgSettings.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"

// Engine basic shapes (Cube, Sphere, Cylinder) are 100 uu across.
static constexpr float BasicShapeSizeUU = 100.f;

UMaterialInstanceDynamic* StgVisuals::MakeColorMaterial(UObject* Outer, const FLinearColor& Color, bool bTranslucent)
{
	const UStgSettings& S = UStgSettings::Get();
	UMaterialInterface* Base = (bTranslucent ? S.UnlitTranslucentMaterial : S.UnlitMaterial).LoadSynchronous();
	if (!Base)
	{
		return nullptr;
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer);
	MID->SetVectorParameterValue(TEXT("Color"), Color);
	MID->SetScalarParameterValue(TEXT("Opacity"), Color.A);
	return MID;
}

UStaticMesh* StgVisuals::LoadMesh(const TSoftObjectPtr<UStaticMesh>& Mesh)
{
	return Mesh.IsNull() ? nullptr : Mesh.LoadSynchronous();
}

void StgVisuals::MakeRenderOnly(UStaticMeshComponent* Comp)
{
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetCanEverAffectNavigation(false);
	Comp->SetCastShadow(false);
	Comp->SetGenerateOverlapEvents(false);
}

FVector StgVisuals::BasicShapeScale(const FVector& SizeM, float UnitsPerMeter)
{
	return SizeM * (UnitsPerMeter / BasicShapeSizeUU);
}

void StgVisuals::PlaceBeam(UStaticMeshComponent* Comp, const FVector2D& A, const FVector2D& B, float WidthM, float HeightM, float UnitsPerMeter)
{
	const FVector2D D = B - A;
	const float Length = D.Size();
	const float Yaw = FMath::RadiansToDegrees(FMath::Atan2(D.Y, D.X));
	const FVector2D Mid = (A + B) * 0.5f;
	const float Z = FMath::Max(HeightM, WidthM * 0.5f);
	// Pitch -90 turns the cylinder's axis (local Z) onto +X; the yaw then aims it from A to B.
	Comp->SetWorldLocationAndRotation(FVector(Mid.X, Mid.Y, Z) * UnitsPerMeter, FRotator(-90.f, Yaw, 0.f));
	Comp->SetWorldScale3D(BasicShapeScale(FVector(WidthM, WidthM, Length), UnitsPerMeter));
}
