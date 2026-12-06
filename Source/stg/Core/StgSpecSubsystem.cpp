#include "Core/StgSpecSubsystem.h"

#include "Core/StgSettings.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Engine/DataTable.h"
#include "Misc/CommandLine.h"
#include "Data/StgWorldConfig.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

DEFINE_LOG_CATEGORY_STATIC(LogStgSpec, Log, All);

void UStgSpecSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	SpecData = UStgSpecData::LoadFromCsvDirectory(this, UStgSpecData::DefaultCsvDirectory(), Problems);
	for (const FString& P : Problems)
	{
		UE_LOG(LogStgSpec, Error, TEXT("%s"), *P);
	}
	UE_LOG(LogStgSpec, Log, TEXT("Spec loaded from %s (%d problems)"), *UStgSpecData::DefaultCsvDirectory(), Problems.Num());

	const UStgWorldConfig& C = *SpecData->WorldConfig;
	int32 Projection = C.CameraProjection;
	float Pitch = C.CameraPitchDeg, Fov = C.CameraFovDeg;
	FParse::Value(FCommandLine::Get(), TEXT("StgCamProjection="), Projection);
	FParse::Value(FCommandLine::Get(), TEXT("StgCamPitch="), Pitch);
	FParse::Value(FCommandLine::Get(), TEXT("StgCamFov="), Fov);
	Rig = StgCamera::MakeRig(Projection != 0, Pitch, Fov, C.WindowWidthM, C.WindowHeightM);
	if (!StgCamera::SeesGroundAtTop(Rig))
	{
		UE_LOG(LogStgSpec, Error, TEXT("Camera pitch %.1f with FOV %.1f sees the horizon: tilt less or narrow the FOV"), Pitch, Fov);
	}
	// The highest drawn gameplay layer is the bullets; the longest bullet sets the cull padding.
	float MaxLength = 0.f, MaxWidth = 0.f;
	if (SpecData->BulletsTable)
	{
		for (const TPair<FName, uint8*>& Row : SpecData->BulletsTable->GetRowMap())
		{
			const FStgBulletRow* B = reinterpret_cast<const FStgBulletRow*>(Row.Value);
			MaxLength = FMath::Max(MaxLength, B->Length_m);
			MaxWidth = FMath::Max(MaxWidth, B->Width_m);
		}
	}
	Area = StgCamera::PlayArea(Rig, C, UStgSettings::Get().BulletHeightM + MaxWidth * 0.5f, MaxLength);
	const FStgViewBounds V = StgCamera::Bounds(Rig, 0.f);
	UE_LOG(LogStgSpec, Log, TEXT("Camera %s pitch %.1f fov %.1f: forward %.0f..%.0f m, width bottom %.0f center %.0f top %.0f m; cull top %.0f bottom %.0f lateral %.0f"),
		Rig.bPerspective ? TEXT("perspective") : TEXT("orthographic"), Pitch, Fov, V.BottomM, V.TopM,
		2.f * V.HalfWidthBottomM, 2.f * V.HalfWidthCenterM, 2.f * V.HalfWidthTopM, Area.CullTopM, Area.CullBottomM, Area.CullLateralM);
}

float UStgSpecSubsystem::SpawnForwardM(float RadiusM) const
{
	return StgCamera::SpawnForwardM(Area, *SpecData->WorldConfig, RadiusM);
}

UStgSpecSubsystem* UStgSpecSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<UStgSpecSubsystem>() : nullptr;
}

const UStgWorldConfig& UStgSpecSubsystem::Config() const
{
	return *SpecData->WorldConfig;
}

float UStgSpecSubsystem::UnitsPerMeter() const
{
	return SpecData->WorldConfig->UnitsPerMeter;
}
