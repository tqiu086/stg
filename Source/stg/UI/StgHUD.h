// Creates the UMG HUD panels and game-over screen from Project Settings > Game > Stg > UI.
// Until those Widget Blueprints exist it draws the same information with canvas bars in the side
// strips (greybox fallback), plus a small debug line and enemy HP bars.
#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "StgHUD.generated.h"

class UStgHudLeftWidget;
class UStgHudRightWidget;
class UStgGameOverWidget;

UCLASS()
class STG_API AStgHUD : public AHUD
{
	GENERATED_BODY()

public:
	virtual void DrawHUD() override;

protected:
	virtual void BeginPlay() override;

private:
	void DrawFallbackPanels(float StripWidth);
	void DrawFallbackGameOver();
	void DrawEnemyBars();
	void DrawBar(float X, float Y, float W, float H, float Pct, const FLinearColor& Color, const FString& Label);

	UPROPERTY() TObjectPtr<UStgHudLeftWidget> LeftWidget;
	UPROPERTY() TObjectPtr<UStgHudRightWidget> RightWidget;
	UPROPERTY() TObjectPtr<UStgGameOverWidget> GameOverWidget;
};
