// Visual/presentation settings (Project Settings > Game > Stg). Rule numbers never live here;
// they come from spec/data/*.csv. This is meshes, materials, colors, draw heights and UI classes.
#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "StgSettings.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UStgHudLeftWidget;
class UStgHudRightWidget;
class UStgGameOverWidget;
class USoundBase;

/** One sound effect: the sound, its volume and how often it may play. */
USTRUCT(BlueprintType)
struct STG_API FStgSfxSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> Sound;
	UPROPERTY(EditAnywhere, Category = "Audio") float Volume = 1.f;
	/** Random pitch change per play, +/- this fraction (variety for repeated sounds). */
	UPROPERTY(EditAnywhere, Category = "Audio") float PitchJitter = 0.f;
	/** Rate limit: requests closer than this to the last play are dropped. */
	UPROPERTY(EditAnywhere, Category = "Audio") float MinGapSeconds = 0.f;
	/** Chain: requests within this time of the previous one raise the pitch a semitone each (0 = off). */
	UPROPERTY(EditAnywhere, Category = "Audio") float ChainResetSeconds = 0.f;
	UPROPERTY(EditAnywhere, Category = "Audio") int32 ChainMaxSemitones = 0;
};

UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Stg"))
class STG_API UStgSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UStgSettings();
	static const UStgSettings& Get() { return *GetDefault<UStgSettings>(); }

	virtual FName GetCategoryName() const override { return TEXT("Game"); }

	// ---- Meshes
	/** Player ship mesh per form (index 0 = form 1). Missing forms fall back to PlaceholderHullMesh. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TArray<TSoftObjectPtr<UStaticMesh>> PlayerFormMeshes;
	/** Enemy/boss mesh by row name (small, medium, large, giant, boss_shotgun, boss_machinegun). */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TMap<FName, TSoftObjectPtr<UStaticMesh>> EnemyMeshes;
	/** Trophy mesh per form (index 0 = form 1), drawn upright at its own size. Missing forms use a colored diamond. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TArray<TSoftObjectPtr<UStaticMesh>> TrophyFormMeshes;
	/** Flat disk used for hulls without art: scaled to the hull diameter. 100 uu diameter, 100 uu tall. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TSoftObjectPtr<UStaticMesh> PlaceholderHullMesh;
	/** 100 uu sphere: bullets, orbs, core. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TSoftObjectPtr<UStaticMesh> SphereMesh;
	/** 100 uu cube: nose markers, trophy placeholders. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TSoftObjectPtr<UStaticMesh> CubeMesh;
	/** 100 uu cylinder (axis = local Z, centered): lasers and the giant's warning beam, so they read as beams under a tilted camera. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TSoftObjectPtr<UStaticMesh> BeamMesh;
	/** Bullet mesh by bullets.csv Id, built at the bullet's collision size (long axis +X). Missing kinds use a scaled SphereMesh. */
	UPROPERTY(Config, EditAnywhere, Category = "Meshes") TMap<FName, TSoftObjectPtr<UStaticMesh>> BulletMeshes;

	// ---- Materials (parameters: vector "Color", scalar "Opacity" on the translucent one)
	UPROPERTY(Config, EditAnywhere, Category = "Materials") TSoftObjectPtr<UMaterialInterface> UnlitMaterial;
	UPROPERTY(Config, EditAnywhere, Category = "Materials") TSoftObjectPtr<UMaterialInterface> UnlitTranslucentMaterial;

	// ---- Colors
	/** Colors for the Color column of bullets.csv. */
	UPROPERTY(Config, EditAnywhere, Category = "Colors") TMap<FName, FLinearColor> NamedColors;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") TMap<FName, FLinearColor> EnemyColors;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor CoreColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor BlueOrbColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor YellowOrbColor;
	/** Trophy color per form (index 0 = form 1). */
	UPROPERTY(Config, EditAnywhere, Category = "Colors") TArray<FLinearColor> TrophyFormColors;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor PlayerLaserColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor EnemyLaserColor;
	/** Giant laser warning beam; alpha = opacity. */
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor TelegraphColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor BombRingColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor FieldBorderColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor MoveLimitColor;
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor SeatZoneColor;
	/** Opaque background of the left/right HUD strips outside the battle window. */
	UPROPERTY(Config, EditAnywhere, Category = "Colors") FLinearColor PanelColor;

	// ---- Draw heights above the play plane (m). Higher draws on top in the top-down view.
	UPROPERTY(Config, EditAnywhere, Category = "Layers") float CoreHeightM;
	UPROPERTY(Config, EditAnywhere, Category = "Layers") float PickupHeightM;
	UPROPERTY(Config, EditAnywhere, Category = "Layers") float BeamHeightM;
	UPROPERTY(Config, EditAnywhere, Category = "Layers") float BulletHeightM;
	/** Visual thickness of placeholder hulls, bullets and beams (m). */
	UPROPERTY(Config, EditAnywhere, Category = "Layers") float FlatThicknessM;

	// ---- Effects
	UPROPERTY(Config, EditAnywhere, Category = "Effects") float CoreBlinkHz;
	UPROPERTY(Config, EditAnywhere, Category = "Effects") float BombRingSeconds;
	/** Debug lines: battlefield (red), player move limits (green), enemy seating zone (yellow). Off by default; -StgDebugBorders also turns them on. */
	UPROPERTY(Config, EditAnywhere, Category = "Effects") bool bDrawDebugBorders;

	// ---- Background assets (made by tools/setup_background.py; every number is in world_config.csv)
	/** 100 uu plane, +Z up, U along local +X: one quad per background piece and the star plane. */
	UPROPERTY(Config, EditAnywhere, Category = "Background") TSoftObjectPtr<UStaticMesh> BgPlaneMesh;
	/** Unlit masked atlas material: per-instance custom data 0..3 = atlas rect; scalars Brightness, Saturation. */
	UPROPERTY(Config, EditAnywhere, Category = "Background") TSoftObjectPtr<UMaterialInterface> BgAtlasMaterial;
	/** Unlit star material in world-space UVs: scalars TileUU, ScrollUU, Brightness, Saturation. */
	UPROPERTY(Config, EditAnywhere, Category = "Background") TSoftObjectPtr<UMaterialInterface> BgStarMaterial;

	// ---- Audio (sounds made by tools/gen_audio.py, imported by tools/import_to_unreal.py --audio)
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings ShootSfx;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings PlayerHitSfx;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings EnemyExplodeSfx;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings OrbSfx;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings TrophySfx;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") FStgSfxSettings BombSfx;
	/** Looping music for normal waves and for the boss wave. */
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> SpaceMusic;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") TSoftObjectPtr<USoundBase> BossMusic;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") float MusicVolume;
	UPROPERTY(Config, EditAnywhere, Category = "Audio") float SfxVolume;
	/** Crossfade between music tracks, and the fade-out at game over. */
	UPROPERTY(Config, EditAnywhere, Category = "Audio") float MusicFadeSeconds;
	/** Music volume multiplier while paused (sound effects stop while paused). */
	UPROPERTY(Config, EditAnywhere, Category = "Audio") float PausedMusicVolume;
	/** Pitch of the explosion when a boss dies (bigger, deeper boom). */
	UPROPERTY(Config, EditAnywhere, Category = "Audio") float BossExplodePitch;

	// ---- UI (create these Widget Blueprints in UMG, then set them here)
	UPROPERTY(Config, EditAnywhere, Category = "UI") TSoftClassPtr<UStgHudLeftWidget> HudLeftWidgetClass;
	UPROPERTY(Config, EditAnywhere, Category = "UI") TSoftClassPtr<UStgHudRightWidget> HudRightWidgetClass;
	UPROPERTY(Config, EditAnywhere, Category = "UI") TSoftClassPtr<UStgGameOverWidget> GameOverWidgetClass;
};
