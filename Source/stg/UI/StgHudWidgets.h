// C++ bases for the UMG HUD. Make Widget Blueprints that inherit from these, add widgets with the
// exact names below (BindWidget = required, BindWidgetOptional = optional), then set the classes in
// Project Settings > Game > Stg > UI. The C++ fills them every frame; the layout is yours.
#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "StgHudWidgets.generated.h"

class AStgPlayerPawn;
class UButton;
class UProgressBar;
class UTextBlock;

UCLASS(Abstract)
class STG_API UStgHudWidgetBase : public UUserWidget
{
	GENERATED_BODY()

protected:
	AStgPlayerPawn* GetStgPawn() const;
};

/** Left strip, top to bottom: HP bar, laser charge bar, bomb cooldown bar. */
UCLASS(Abstract)
class STG_API UStgHudLeftWidget : public UStgHudWidgetBase
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> HpBar;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> LaserChargeBar;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> BombCooldownBar;
	/** "HP 230 / 350" */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> HpText;
	/** "READY" when the bomb is available, empty otherwise. */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> BombReadyText;
};

/** Right strip, top to bottom: score, XP and level, trophy level. */
UCLASS(Abstract)
class STG_API UStgHudRightWidget : public UStgHudWidgetBase
{
	GENERATED_BODY()

protected:
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ScoreText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> LevelText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UProgressBar> XpBar;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> TrophyText;
	/** "120 / 250 XP" (or "MAX" at the top level) */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> XpText;
	/** "Wave 3" */
	UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UTextBlock> WaveText;
};

/** Game-over screen: final score and a Retry button. */
UCLASS(Abstract)
class STG_API UStgGameOverWidget : public UStgHudWidgetBase
{
	GENERATED_BODY()

protected:
	virtual void NativeConstruct() override;

	UFUNCTION()
	void HandleRetryClicked();

	UPROPERTY(meta = (BindWidget)) TObjectPtr<UTextBlock> ScoreText;
	UPROPERTY(meta = (BindWidget)) TObjectPtr<UButton> RetryButton;
};
