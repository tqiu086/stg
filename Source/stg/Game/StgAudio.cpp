#include "Game/StgAudio.h"

#include "Components/AudioComponent.h"
#include "Core/StgSettings.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Game/StgGameMode.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

DEFINE_LOG_CATEGORY_STATIC(LogStgAudio, Log, All);

void UStgAudio::Init(UWorld* InWorld)
{
	World = InWorld;
	Rng.Initialize(0x5f3);
	const UStgSettings& S = UStgSettings::Get();
	SfxSounds.SetNum((int32)EStgSfx::Count);
	for (int32 I = 0; I < (int32)EStgSfx::Count; ++I)
	{
		const FStgSfxSettings& Sfx = SettingsFor((EStgSfx)I);
		SfxSounds[I] = Sfx.Sound.LoadSynchronous();
		if (!SfxSounds[I])
		{
			UE_LOG(LogStgAudio, Warning, TEXT("Missing sound %s (run tools/gen_audio.py, then tools/import_to_unreal.py --audio)"), *Sfx.Sound.ToString());
		}
	}
	SpaceSound = S.SpaceMusic.LoadSynchronous();
	BossSound = S.BossMusic.LoadSynchronous();
}

UStgAudio* UStgAudio::Get(const UObject* WorldContext)
{
	const UWorld* W = GEngine ? GEngine->GetWorldFromContextObject(WorldContext, EGetWorldErrorMode::ReturnNull) : nullptr;
	const AStgGameMode* GM = W ? W->GetAuthGameMode<AStgGameMode>() : nullptr;
	return GM ? GM->GetAudio() : nullptr;
}

void UStgAudio::Play(const UObject* WorldContext, EStgSfx Sfx, float PitchScale)
{
	if (UStgAudio* A = Get(WorldContext)) A->PlaySfx(Sfx, PitchScale);
}

const FStgSfxSettings& UStgAudio::SettingsFor(EStgSfx Sfx)
{
	const UStgSettings& S = UStgSettings::Get();
	switch (Sfx)
	{
	case EStgSfx::Shoot: return S.ShootSfx;
	case EStgSfx::PlayerHit: return S.PlayerHitSfx;
	case EStgSfx::EnemyExplode: return S.EnemyExplodeSfx;
	case EStgSfx::Orb: return S.OrbSfx;
	case EStgSfx::Trophy: return S.TrophySfx;
	case EStgSfx::Bomb: default: return S.BombSfx;
	}
}

USoundBase* UStgAudio::GetMusicSound(EStgMusic Track) const
{
	switch (Track)
	{
	case EStgMusic::Space: return SpaceSound;
	case EStgMusic::Boss: return BossSound;
	default: return nullptr;
	}
}

void UStgAudio::PlaySfx(EStgSfx Sfx, float PitchScale)
{
	UWorld* W = World.Get();
	if (!W) return;
	const int32 I = (int32)Sfx;
	const FStgSfxSettings& S = SettingsFor(Sfx);
	++Requests[I];
	int32 Semitones = 0;
	if (!StgRules::SfxGateStep(Gates[I], W->GetTimeSeconds(), S.MinGapSeconds, S.ChainResetSeconds, S.ChainMaxSemitones, Semitones)) return;
	++Plays[I];
	LastSemitones[I] = Semitones;

	if (!SfxSounds[I]) return;
	const float Pitch = PitchScale * StgRules::SemitonesToPitch(Semitones) * (1.f + Rng.FRandRange(-S.PitchJitter, S.PitchJitter));
	// Null without an audio device (-nosound). Not a UI sound, so it pauses with the game.
	if (UAudioComponent* C = UGameplayStatics::CreateSound2D(W, SfxSounds[I], S.Volume * UStgSettings::Get().SfxVolume, Pitch, 0.f, nullptr, false, /*bAutoDestroy*/ true))
	{
		C->bIsUISound = false;
		C->Play();
	}
}

void UStgAudio::SetMusic(EStgMusic NewMusic)
{
	if (NewMusic == Music) return;
	Music = NewMusic;
	const UStgSettings& S = UStgSettings::Get();
	if (MusicComp)
	{
		MusicComp->FadeOut(S.MusicFadeSeconds, 0.f);   // auto-destroys when it stops
		MusicComp = nullptr;
	}
	UWorld* W = World.Get();
	USoundBase* Sound = GetMusicSound(NewMusic);
	if (!W || !Sound) return;
	// 2D sounds are UI sounds by default: the music keeps playing while paused (turned down in SetPaused).
	MusicComp = UGameplayStatics::CreateSound2D(W, Sound, S.MusicVolume, 1.f, 0.f, nullptr, false, /*bAutoDestroy*/ true);
	if (MusicComp)
	{
		MusicComp->FadeIn(S.MusicFadeSeconds, bPaused ? S.PausedMusicVolume : 1.f);
	}
}

void UStgAudio::SetPaused(bool bInPaused)
{
	if (bPaused == bInPaused) return;
	bPaused = bInPaused;
	if (MusicComp)
	{
		MusicComp->AdjustVolume(0.3f, bPaused ? UStgSettings::Get().PausedMusicVolume : 1.f);
	}
}
