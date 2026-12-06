#include "UI/StgHUD.h"

#include "Core/StgSettings.h"
#include "Core/StgSpecSubsystem.h"
#include "Data/StgWorldConfig.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Game/StgBulletManager.h"
#include "Game/StgEnemy.h"
#include "Game/StgGameMode.h"
#include "Game/StgPlayerController.h"
#include "Game/StgPlayerPawn.h"
#include "UI/StgHudWidgets.h"

void AStgHUD::BeginPlay()
{
	Super::BeginPlay();
	APlayerController* PC = GetOwningPlayerController();
	const UStgSettings& S = UStgSettings::Get();
	if (UClass* Left = S.HudLeftWidgetClass.LoadSynchronous())
	{
		LeftWidget = CreateWidget<UStgHudLeftWidget>(PC, Left);
		LeftWidget->AddToViewport(0);
	}
	if (UClass* Right = S.HudRightWidgetClass.LoadSynchronous())
	{
		RightWidget = CreateWidget<UStgHudRightWidget>(PC, Right);
		RightWidget->AddToViewport(0);
	}
}

void AStgHUD::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas) return;
	const UStgWorldConfig& C = UStgSpecSubsystem::Get(this)->Config();
	const float WindowPx = Canvas->ClipY * C.WindowWidthM / C.WindowHeightM;   // the 8:9 battle window
	const float Strip = FMath::Max(0.f, (Canvas->ClipX - WindowPx) * 0.5f);

	DrawEnemyBars();
	// Side panels are opaque: they hide the world outside the 8:9 window.
	const FLinearColor Panel = UStgSettings::Get().PanelColor;
	DrawRect(Panel, 0.f, 0.f, Strip, Canvas->ClipY);
	DrawRect(Panel, Canvas->ClipX - Strip, 0.f, Strip, Canvas->ClipY);
	if (!LeftWidget || !RightWidget)
	{
		DrawFallbackPanels(Strip);
	}

	const AStgGameMode* Game = GetWorld()->GetAuthGameMode<AStgGameMode>();
	if (Game && Game->IsGamePaused())
	{
		// Pause overlay over the battle window.
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.45f), Strip, 0.f, WindowPx, Canvas->ClipY);
		float W = 0.f, H = 0.f;
		const FString Text = TEXT("PAUSED");
		GetTextSize(Text, W, H, GEngine->GetLargeFont(), 2.f);
		DrawText(Text, FLinearColor::White, (Canvas->ClipX - W) * 0.5f, Canvas->ClipY * 0.45f - H * 0.5f, GEngine->GetLargeFont(), 2.f);
		const FString Hint = TEXT("P to resume");
		GetTextSize(Hint, W, H, GEngine->GetMediumFont(), 1.f);
		DrawText(Hint, FLinearColor::Gray, (Canvas->ClipX - W) * 0.5f, Canvas->ClipY * 0.45f + 40.f, GEngine->GetMediumFont(), 1.f);
	}
	if (Game && Game->IsGameOver())
	{
		if (!GameOverWidget)
		{
			if (UClass* Cls = UStgSettings::Get().GameOverWidgetClass.LoadSynchronous())
			{
				GameOverWidget = CreateWidget<UStgGameOverWidget>(GetOwningPlayerController(), Cls);
				GameOverWidget->AddToViewport(10);
			}
		}
		if (!GameOverWidget)
		{
			DrawFallbackGameOver();
		}
	}
}

void AStgHUD::DrawBar(float X, float Y, float W, float H, float Pct, const FLinearColor& Color, const FString& Label)
{
	DrawRect(FLinearColor(0.08f, 0.08f, 0.1f), X, Y, W, H);
	DrawRect(Color, X, Y, W * FMath::Clamp(Pct, 0.f, 1.f), H);
	DrawText(Label, FLinearColor::White, X, Y - 26.f, GEngine->GetMediumFont(), 1.f);
}

void AStgHUD::DrawFallbackPanels(float Strip)
{
	const AStgPlayerPawn* P = Cast<AStgPlayerPawn>(GetOwningPawn());
	const AStgGameMode* Game = GetWorld()->GetAuthGameMode<AStgGameMode>();
	if (!P || Strip < 100.f) return;
	const float Pad = 40.f;
	const float W = Strip - 2.f * Pad;
	const float H = 22.f;
	UFont* Font = GEngine->GetLargeFont();

	// Left strip: HP, laser charge, bomb cooldown (spec section 2).
	float Y = 80.f;
	DrawBar(Pad, Y, W, H, P->GetMaxHp() > 0.f ? P->GetHp() / P->GetMaxHp() : 0.f, FLinearColor(0.2f, 0.85f, 0.3f),
		FString::Printf(TEXT("HP %d / %d"), FMath::CeilToInt(P->GetHp()), FMath::CeilToInt(P->GetMaxHp())));
	Y += 90.f;
	DrawBar(Pad, Y, W, H, P->GetLaserBar01(), FLinearColor(0.3f, 0.75f, 1.f),
		P->GetLaserState() == EStgPlayerLaser::Firing ? TEXT("LASER  FIRING") : TEXT("LASER  CHARGE"));
	Y += 90.f;
	DrawBar(Pad, Y, W, H, P->GetBombCooldown01(), FLinearColor(1.f, 0.25f, 0.2f), P->IsBombReady() ? TEXT("BOMB  READY [Space]") : TEXT("BOMB"));
	Y += 70.f;
	const AStgPlayerController* PC = Cast<AStgPlayerController>(GetOwningPlayerController());
	DrawText(FString::Printf(TEXT("MOVE  %s [T]     PAUSE [P]"), PC && PC->IsMouseMovement() ? TEXT("MOUSE") : TEXT("KEYS")),
		FLinearColor::Gray, Pad, Y, GEngine->GetSmallFont(), 1.f);

	// Right strip: score, XP and level, trophy level.
	const float X = Canvas->ClipX - Strip + Pad;
	Y = 50.f;
	DrawText(TEXT("SCORE"), FLinearColor::Gray, X, Y, Font, 1.f);
	DrawText(FString::FromInt(P->GetScore()), FLinearColor::White, X, Y + 26.f, Font, 1.5f);
	Y += 120.f;
	const int32 Need = P->GetXpToNext();
	DrawBar(X, Y, W, H, Need > 0 ? (float)P->GetXp() / Need : 1.f, FLinearColor(0.3f, 0.6f, 1.f),
		Need > 0 ? FString::Printf(TEXT("LV %d   %d / %d XP"), P->GetPlayerLevel(), P->GetXp(), Need) : FString::Printf(TEXT("LV %d   MAX"), P->GetPlayerLevel()));
	Y += 70.f;
	DrawText(FString::Printf(TEXT("TROPHY  x%d"), P->GetTrophyLevel()), FLinearColor(1.f, 0.8f, 0.3f), X, Y, Font, 1.2f);

	// Debug line.
	const AStgBulletManager* B = Game ? Game->GetBullets() : nullptr;
	DrawText(FString::Printf(TEXT("wave %d  boss defeats %d  bullets %d%s"), Game ? Game->GetWaveNumber() : 0, Game ? Game->GetBossDefeats() : 0,
		B ? B->NumTotal() : 0, P->IsGodMode() ? TEXT("  GOD") : TEXT("")), FLinearColor::Gray, Pad, Canvas->ClipY - 40.f, GEngine->GetSmallFont(), 1.f);
}

void AStgHUD::DrawEnemyBars()
{
	const AStgGameMode* Game = GetWorld()->GetAuthGameMode<AStgGameMode>();
	if (!Game) return;
	const float Upm = UStgSpecSubsystem::Get(this)->UnitsPerMeter();
	for (const AStgEnemy* E : Game->GetEnemies())
	{
		if (!E->IsAlive()) continue;
		const FVector Top = Project(Stg::ToWorld(E->GetPos() + FVector2D(E->GetRadius(), 0.f), Upm));
		const FVector Side = Project(Stg::ToWorld(E->GetPos() + FVector2D(0.f, E->GetRadius()), Upm));
		const FVector Center = Project(Stg::ToWorld(E->GetPos(), Upm));
		const float HalfW = FMath::Abs(Side.X - Center.X);
		DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), Center.X - HalfW, Top.Y - 10.f, HalfW * 2.f, 4.f);
		DrawRect(FLinearColor(1.f, 0.3f, 0.3f), Center.X - HalfW, Top.Y - 10.f, HalfW * 2.f * E->GetHp() / FMath::Max(1.f, E->GetMaxHp()), 4.f);
	}
}

void AStgHUD::DrawFallbackGameOver()
{
	const AStgPlayerPawn* P = Cast<AStgPlayerPawn>(GetOwningPawn());
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.6f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	UFont* Font = GEngine->GetLargeFont();
	const float Cx = Canvas->ClipX * 0.5f;
	const float Cy = Canvas->ClipY * 0.5f;
	DrawText(TEXT("GAME OVER"), FLinearColor(1.f, 0.3f, 0.3f), Cx - 150.f, Cy - 90.f, Font, 3.f);
	DrawText(FString::Printf(TEXT("SCORE  %d"), P ? P->GetScore() : 0), FLinearColor::White, Cx - 90.f, Cy, Font, 1.6f);
	DrawText(TEXT("[R] Retry"), FLinearColor(0.8f, 0.8f, 0.8f), Cx - 60.f, Cy + 60.f, Font, 1.3f);
}
