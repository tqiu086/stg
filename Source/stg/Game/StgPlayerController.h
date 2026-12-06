// Reads keys/mouse each frame into the pawn's input (A1: WASD or arrows, LMB or N fire, RMB or M
// charge laser, Space bomb). T switches movement between the keys and the mouse (the ship flies
// toward the crosshair cursor at the normal move speed). P or Pause pauses and resumes (keyboard only, so it
// works in mouse mode). Debug keys (non-shipping): ] / [ level up/down, G god mode, K kill all.
// On game over it shows the cursor; R or the Retry button restarts.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "StgPlayerController.generated.h"

UCLASS()
class STG_API AStgPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AStgPlayerController();
	virtual void PlayerTick(float DeltaSeconds) override;
	void OnGameOver();

	bool IsMouseMovement() const { return bMouseMovement; }
	/** The point of the play plane (meters) under a screen pixel, for any camera. */
	bool ScreenToPlayPlane(const FVector2D& ScreenPx, FVector2D& OutM) const;
	void SetMouseMovement(bool bOn);

protected:
	virtual void BeginPlay() override;

private:
	bool bMouseMovement = false;
};
