#include "Game/StgPlayerController.h"

#include "Core/StgSpecSubsystem.h"
#include "Engine/World.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerPawn.h"
#include "InputCoreTypes.h"

AStgPlayerController::AStgPlayerController()
{
	bShowMouseCursor = false;
	DefaultMouseCursor = EMouseCursor::Crosshairs;
	// Keep reading keys while paused so P can resume.
	PrimaryActorTick.bTickEvenWhenPaused = true;
	bShouldPerformFullTickWhenPaused = true;
}

void AStgPlayerController::SetMouseMovement(bool bOn)
{
	bMouseMovement = bOn;
	bShowMouseCursor = bOn;
	if (bOn)
	{
		FInputModeGameAndUI Mode;
		Mode.SetHideCursorDuringCapture(false);
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::LockAlways);
		SetInputMode(Mode);
	}
	else
	{
		SetInputMode(FInputModeGameOnly());
	}
}

void AStgPlayerController::BeginPlay()
{
	Super::BeginPlay();
	SetInputMode(FInputModeGameOnly());
}

void AStgPlayerController::PlayerTick(float DeltaSeconds)
{
	Super::PlayerTick(DeltaSeconds);
	AStgGameMode* Game = GetWorld()->GetAuthGameMode<AStgGameMode>();
	AStgPlayerPawn* P = Cast<AStgPlayerPawn>(GetPawn());
	if (!Game || !P) return;

	if (Game->IsGameOver())
	{
		if (WasInputKeyJustPressed(EKeys::R)) Game->Retry();
		return;
	}

	if (WasInputKeyJustPressed(EKeys::P) || WasInputKeyJustPressed(EKeys::Pause))
	{
		Game->SetGamePaused(!Game->IsGamePaused());
	}
	if (Game->IsGamePaused()) return;
	if (WasInputKeyJustPressed(EKeys::T)) SetMouseMovement(!bMouseMovement);

	if (!Game->bAutopilot)
	{
		auto Axis = [this](FKey A, FKey B, FKey C, FKey D) { return (IsInputKeyDown(A) || IsInputKeyDown(B) ? 1.f : 0.f) - (IsInputKeyDown(C) || IsInputKeyDown(D) ? 1.f : 0.f); };
		FStgPawnInput In;
		In.Move.X = Axis(EKeys::W, EKeys::Up, EKeys::S, EKeys::Down);
		In.Move.Y = Axis(EKeys::D, EKeys::Right, EKeys::A, EKeys::Left);
		// Mouse movement: fly toward the point of the play plane under the cursor; held movement keys still win.
		FVector2D Cursor, TargetM;
		if (bMouseMovement && In.Move.IsZero() && GetMousePosition(Cursor.X, Cursor.Y) && ScreenToPlayPlane(Cursor, TargetM))
		{
			In.bHasTarget = true;
			In.TargetM = TargetM;
		}
		In.bFire = IsInputKeyDown(EKeys::LeftMouseButton) || IsInputKeyDown(EKeys::N);
		In.bCharge = IsInputKeyDown(EKeys::RightMouseButton) || IsInputKeyDown(EKeys::M);
		In.bBomb = WasInputKeyJustPressed(EKeys::SpaceBar);
		P->SetInput(In);
	}

#if !UE_BUILD_SHIPPING
	if (WasInputKeyJustPressed(EKeys::RightBracket)) P->DebugSetLevel(P->GetPlayerLevel() + 1);
	if (WasInputKeyJustPressed(EKeys::LeftBracket)) P->DebugSetLevel(P->GetPlayerLevel() - 1);
	if (WasInputKeyJustPressed(EKeys::G)) P->SetGodMode(!P->IsGodMode());
	if (WasInputKeyJustPressed(EKeys::K)) Game->DebugKillAllEnemies();
#endif
}

void AStgPlayerController::OnGameOver()
{
	bShowMouseCursor = true;
	SetInputMode(FInputModeGameAndUI());
}

bool AStgPlayerController::ScreenToPlayPlane(const FVector2D& ScreenPx, FVector2D& OutM) const
{
	// The cursor ray starts on the camera's near plane; with a tilted or perspective camera that
	// point is not on the ground, so follow the ray down to the play plane (Z = 0).
	FVector Origin, Dir;
	if (!DeprojectScreenPositionToWorld(ScreenPx.X, ScreenPx.Y, Origin, Dir) || Dir.Z >= -KINDA_SMALL_NUMBER) return false;
	const FVector Hit = Origin + Dir * (-Origin.Z / Dir.Z);
	OutM = FVector2D(Hit.X, Hit.Y) / UStgSpecSubsystem::Get(this)->UnitsPerMeter();
	return true;
}
