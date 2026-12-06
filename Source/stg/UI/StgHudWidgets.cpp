#include "UI/StgHudWidgets.h"

#include "Components/Button.h"
#include "Components/ProgressBar.h"
#include "Components/TextBlock.h"
#include "Engine/World.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerPawn.h"

#define LOCTEXT_NAMESPACE "StgHud"

AStgPlayerPawn* UStgHudWidgetBase::GetStgPawn() const
{
	return Cast<AStgPlayerPawn>(GetOwningPlayerPawn());
}

void UStgHudLeftWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AStgPlayerPawn* P = GetStgPawn();
	if (!P) return;
	HpBar->SetPercent(P->GetMaxHp() > 0.f ? P->GetHp() / P->GetMaxHp() : 0.f);
	LaserChargeBar->SetPercent(P->GetLaserBar01());
	BombCooldownBar->SetPercent(P->GetBombCooldown01());
	if (HpText)
	{
		HpText->SetText(FText::Format(LOCTEXT("Hp", "HP {0} / {1}"), FText::AsNumber(FMath::CeilToInt(P->GetHp())), FText::AsNumber(FMath::CeilToInt(P->GetMaxHp()))));
	}
	if (BombReadyText)
	{
		BombReadyText->SetText(P->IsBombReady() ? LOCTEXT("BombReady", "READY") : FText::GetEmpty());
	}
}

void UStgHudRightWidget::NativeTick(const FGeometry& MyGeometry, float InDeltaTime)
{
	Super::NativeTick(MyGeometry, InDeltaTime);
	const AStgPlayerPawn* P = GetStgPawn();
	if (!P) return;
	ScoreText->SetText(FText::AsNumber(P->GetScore()));
	LevelText->SetText(FText::Format(LOCTEXT("Level", "LV {0}"), FText::AsNumber(P->GetPlayerLevel())));
	const int32 Need = P->GetXpToNext();
	XpBar->SetPercent(Need > 0 ? (float)P->GetXp() / Need : 1.f);
	TrophyText->SetText(FText::Format(LOCTEXT("Trophy", "TROPHY x{0}"), FText::AsNumber(P->GetTrophyLevel())));
	if (XpText)
	{
		XpText->SetText(Need > 0 ? FText::Format(LOCTEXT("Xp", "{0} / {1} XP"), FText::AsNumber(P->GetXp()), FText::AsNumber(Need)) : LOCTEXT("XpMax", "MAX"));
	}
	if (WaveText)
	{
		const AStgGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<AStgGameMode>() : nullptr;
		WaveText->SetText(Game ? FText::Format(LOCTEXT("Wave", "WAVE {0}"), FText::AsNumber(Game->GetWaveNumber())) : FText::GetEmpty());
	}
}

void UStgGameOverWidget::NativeConstruct()
{
	Super::NativeConstruct();
	RetryButton->OnClicked.AddUniqueDynamic(this, &UStgGameOverWidget::HandleRetryClicked);
	const AStgPlayerPawn* P = GetStgPawn();
	ScoreText->SetText(FText::AsNumber(P ? P->GetScore() : 0));
}

void UStgGameOverWidget::HandleRetryClicked()
{
	if (AStgGameMode* Game = GetWorld() ? GetWorld()->GetAuthGameMode<AStgGameMode>() : nullptr)
	{
		Game->Retry();
	}
}

#undef LOCTEXT_NAMESPACE
