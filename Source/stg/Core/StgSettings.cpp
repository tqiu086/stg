#include "Core/StgSettings.h"

#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "Sound/SoundBase.h"

namespace
{
	FStgSfxSettings MakeSfx(const TCHAR* Id, float Volume, float PitchJitter = 0.f, float MinGapSeconds = 0.f, float ChainResetSeconds = 0.f, int32 ChainMaxSemitones = 0)
	{
		FStgSfxSettings S;
		S.Sound = TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/Audio/SW_%s.SW_%s"), Id, Id)));
		S.Volume = Volume;
		S.PitchJitter = PitchJitter;
		S.MinGapSeconds = MinGapSeconds;
		S.ChainResetSeconds = ChainResetSeconds;
		S.ChainMaxSemitones = ChainMaxSemitones;
		return S;
	}
}

UStgSettings::UStgSettings()
{
	PlayerFormMeshes.Add(TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Game/Art/player_form_1/SM_player_form_1.SM_player_form_1"))));
	PlaceholderHullMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	SphereMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
	CubeMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cube.Cube")));
	BeamMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
	UnlitMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Greybox/M_StgUnlit.M_StgUnlit")));
	UnlitTranslucentMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Greybox/M_StgUnlitTranslucent.M_StgUnlitTranslucent")));

	NamedColors.Add(TEXT("blue"), FLinearColor(0.15f, 0.55f, 1.f));
	NamedColors.Add(TEXT("red"), FLinearColor(1.f, 0.12f, 0.1f));
	EnemyColors.Add(TEXT("small"), FLinearColor(0.55f, 0.6f, 0.65f));
	EnemyColors.Add(TEXT("medium"), FLinearColor(0.45f, 0.5f, 0.7f));
	EnemyColors.Add(TEXT("large"), FLinearColor(0.6f, 0.45f, 0.65f));
	EnemyColors.Add(TEXT("giant"), FLinearColor(0.7f, 0.55f, 0.35f));
	EnemyColors.Add(TEXT("boss_shotgun"), FLinearColor(0.75f, 0.3f, 0.3f));
	EnemyColors.Add(TEXT("boss_machinegun"), FLinearColor(0.3f, 0.45f, 0.75f));
	CoreColor = FLinearColor(1.f, 0.2f, 0.6f);
	BlueOrbColor = FLinearColor(0.2f, 0.6f, 1.f);
	YellowOrbColor = FLinearColor(1.f, 0.85f, 0.1f);
	TrophyFormColors = {
		FLinearColor(0.72f, 0.45f, 0.2f),   // bronze
		FLinearColor(0.75f, 0.75f, 0.8f),   // silver
		FLinearColor(1.f, 0.8f, 0.2f),      // gold
		FLinearColor(0.3f, 0.9f, 0.9f),
		FLinearColor(0.85f, 0.4f, 1.f) };
	PlayerLaserColor = FLinearColor(0.4f, 0.8f, 1.f);
	EnemyLaserColor = FLinearColor(1.f, 0.3f, 0.2f);
	TelegraphColor = FLinearColor(1.f, 1.f, 1.f, 0.3f);
	BombRingColor = FLinearColor(1.f, 0.1f, 0.1f);
	FieldBorderColor = FLinearColor(1.f, 0.3f, 0.3f);
	MoveLimitColor = FLinearColor(0.3f, 1.f, 0.3f);
	SeatZoneColor = FLinearColor(1.f, 0.8f, 0.2f);
	PanelColor = FLinearColor(0.035f, 0.035f, 0.05f);

	CoreHeightM = 4.f;
	PickupHeightM = 6.f;
	BeamHeightM = 7.f;
	BulletHeightM = 8.f;
	FlatThicknessM = 1.f;

	CoreBlinkHz = 2.f;
	BombRingSeconds = 0.6f;
	bDrawDebugBorders = false;   // -StgDebugBorders turns them on for one run

	// Audio. The orb chime is rate-limited (dozens of orbs a second at high level) and climbs a
	// semitone per orb in a chain, up to an octave; explosions vary a little and never stack up.
	ShootSfx = MakeSfx(TEXT("sfx_shoot"), 0.5f, 0.03f);
	PlayerHitSfx = MakeSfx(TEXT("sfx_player_hit"), 1.f, 0.f, 0.1f);
	EnemyExplodeSfx = MakeSfx(TEXT("sfx_enemy_explode"), 0.8f, 0.08f, 0.04f);
	OrbSfx = MakeSfx(TEXT("sfx_orb"), 0.6f, 0.f, 0.05f, 0.35f, 12);
	TrophySfx = MakeSfx(TEXT("sfx_trophy"), 0.9f, 0.f, 0.05f);
	BombSfx = MakeSfx(TEXT("sfx_bomb"), 1.f);
	SpaceMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SW_bgm_space.SW_bgm_space")));
	BossMusic = TSoftObjectPtr<USoundBase>(FSoftObjectPath(TEXT("/Game/Audio/SW_bgm_boss.SW_bgm_boss")));
	MusicVolume = 0.45f;
	SfxVolume = 1.f;
	MusicFadeSeconds = 1.5f;
	PausedMusicVolume = 0.35f;
	BossExplodePitch = 0.7f;

	BgPlaneMesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Plane.Plane")));
	BgAtlasMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Background/M_StgBgAtlas.M_StgBgAtlas")));
	BgStarMaterial = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/Background/M_StgBgStars.M_StgBgStars")));
}
