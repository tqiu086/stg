#include "Game/StgPickupManager.h"

#include "Core/StgRules.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Core/StgVisuals.h"
#include "Data/StgWorldConfig.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerPawn.h"

AStgPickupManager::AStgPickupManager()
{
	PrimaryActorTick.bCanEverTick = false; // stepped by AStgGameMode
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
}

void AStgPickupManager::BeginPlay()
{
	Super::BeginPlay();
	UnitsPerMeter = UStgSpecSubsystem::Get(this)->UnitsPerMeter();
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const UStgSettings& S = UStgSettings::Get();

	auto AddSlot = [&](const TSoftObjectPtr<UStaticMesh>& Mesh, const FLinearColor& Color, UStaticMesh* Art = nullptr)
	{
		UInstancedStaticMeshComponent* ISM = NewObject<UInstancedStaticMeshComponent>(this);
		ISM->SetupAttachment(RootComponent);
		ISM->SetStaticMesh(Art ? Art : StgVisuals::LoadMesh(Mesh));
		StgVisuals::MakeRenderOnly(ISM);
		if (!Art)
		{
			ISM->SetMaterial(0, StgVisuals::MakeColorMaterial(this, Color));
		}
		ISM->RegisterComponent();
		Meshes.Add(ISM);
		SlotIsArt.Add(Art != nullptr);
	};
	AddSlot(S.SphereMesh, S.BlueOrbColor);
	AddSlot(S.SphereMesh, S.YellowOrbColor);
	for (int32 Form = 1; Form <= C.TrophyFormMax; ++Form)
	{
		const int32 Ci = FMath::Clamp(Form - 1, 0, FMath::Max(0, S.TrophyFormColors.Num() - 1));
		UStaticMesh* Art = S.TrophyFormMeshes.IsValidIndex(Form - 1) ? StgVisuals::LoadMesh(S.TrophyFormMeshes[Form - 1]) : nullptr;
		AddSlot(S.CubeMesh, S.TrophyFormColors.IsValidIndex(Ci) ? S.TrophyFormColors[Ci] : FLinearColor::Yellow, Art);
	}
	ScratchTransforms.SetNum(Meshes.Num());
}

void AStgPickupManager::Spawn(EStgPickupKind Kind, const FVector2D& PosM, int32 TrophyForm)
{
	Pickups.Add({ PosM, Kind, TrophyForm });
}

int32 AStgPickupManager::NumOfKind(EStgPickupKind Kind) const
{
	int32 N = 0;
	for (const FStgPickup& P : Pickups) N += P.Kind == Kind ? 1 : 0;
	return N;
}

int32 AStgPickupManager::SlotOf(const FStgPickup& P) const
{
	switch (P.Kind)
	{
	case EStgPickupKind::BlueOrb: return 0;
	case EStgPickupKind::YellowOrb: return 1;
	default: return FMath::Clamp(1 + P.TrophyForm, 2, Meshes.Num() - 1);
	}
}

void AStgPickupManager::Step(float Dt, AStgGameMode& Game)
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	AStgPlayerPawn* Player = Game.GetPlayer();
	const bool bCanCollect = Player && Player->IsAlive();
	const FVector2D Hull = bCanCollect ? Player->GetCorePos() : FVector2D::ZeroVector;
	const float WindowBottom = -C.WindowHeightM * 0.5f;

	for (int32 I = Pickups.Num() - 1; I >= 0; --I)
	{
		FStgPickup& P = Pickups[I];
		const bool bTrophy = P.Kind == EStgPickupKind::Trophy;
		// Falls, or flies to the ship once it is within the magnet radius (A25).
		P.Pos = StgRules::StepPickup(P.Pos, bCanCollect, Hull, bTrophy ? C.TrophyFallSpeedMps : C.OrbFallSpeedMps,
			C.PickupMagnetRadiusM, C.PickupMagnetSpeedMps, Dt);

		if (bCanCollect && FVector2D::Distance(P.Pos, Hull) <= C.PlayerPickupRadiusM)
		{
			Player->CollectPickup(P.Kind);
			Pickups.RemoveAtSwap(I, EAllowShrinking::No);
			continue;
		}
		const float HalfSize = (bTrophy ? C.TrophyDiameterM : C.OrbDiameterM) * 0.5f;
		if (P.Pos.X + HalfSize < WindowBottom)
		{
			if (bTrophy && Player)
			{
				Player->ChangeTrophyLevel(-1); // missed trophy
			}
			Pickups.RemoveAtSwap(I, EAllowShrinking::No);
		}
	}
}

void AStgPickupManager::SyncRender()
{
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const float Z = UStgSettings::Get().PickupHeightM;
	for (TArray<FTransform>& T : ScratchTransforms) T.Reset();
	const FVector OrbScale = StgVisuals::BasicShapeScale(FVector(C.OrbDiameterM), UnitsPerMeter);
	const FVector TrophyScale = StgVisuals::BasicShapeScale(FVector(C.TrophyDiameterM, C.TrophyDiameterM, UStgSettings::Get().FlatThicknessM), UnitsPerMeter);
	for (const FStgPickup& P : Pickups)
	{
		const bool bTrophy = P.Kind == EStgPickupKind::Trophy;
		const int32 Slot = SlotOf(P);
		if (SlotIsArt[Slot])
		{
			// Art meshes are built at TrophyDiameter size (manifest), nose/top toward +X.
			ScratchTransforms[Slot].Add(FTransform(FRotator::ZeroRotator, Stg::ToWorld(P.Pos, UnitsPerMeter, Z), FVector::OneVector));
			continue;
		}
		ScratchTransforms[Slot].Add(FTransform(FRotator(0, bTrophy ? 45.f : 0.f, 0), Stg::ToWorld(P.Pos, UnitsPerMeter, Z), bTrophy ? TrophyScale : OrbScale));
	}
	for (int32 S = 0; S < Meshes.Num(); ++S)
	{
		UInstancedStaticMeshComponent* ISM = Meshes[S];
		if (ISM->GetInstanceCount() != ScratchTransforms[S].Num())
		{
			ISM->ClearInstances();
			ISM->AddInstances(ScratchTransforms[S], false, true);
		}
		else if (ScratchTransforms[S].Num() > 0)
		{
			ISM->BatchUpdateInstancesTransforms(0, ScratchTransforms[S], true, true, true);
		}
	}
}
