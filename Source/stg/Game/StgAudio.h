// Sound effects and music for one battle. Owned by AStgGameMode; gameplay code calls
// UStgAudio::Play(this, EStgSfx::...) at the event. Sounds, volumes and rate limits come from
// UStgSettings (Audio); the sound files are made by tools/gen_audio.py.
// Sound effects pause with the game; the music keeps playing, turned down, while paused.
// Plays and requests are counted even without an audio device (-nosound), so scenarios can check them.
#pragma once

#include "CoreMinimal.h"
#include "Core/StgRules.h"
#include "Core/StgTypes.h"
#include "Math/RandomStream.h"
#include "UObject/Object.h"
#include "StgAudio.generated.h"

class UAudioComponent;
class USoundBase;
struct FStgSfxSettings;

UCLASS()
class STG_API UStgAudio : public UObject
{
	GENERATED_BODY()

public:
	void Init(UWorld* InWorld);

	/** The battle's audio (null outside a battle). */
	static UStgAudio* Get(const UObject* WorldContext);
	/** Play a sound effect if there is a battle; PitchScale multiplies the sound's own pitch. */
	static void Play(const UObject* WorldContext, EStgSfx Sfx, float PitchScale = 1.f);

	void PlaySfx(EStgSfx Sfx, float PitchScale = 1.f);
	/** Switch the music track (crossfade); None fades the music out. */
	void SetMusic(EStgMusic NewMusic);
	void SetPaused(bool bPaused);

	EStgMusic GetMusic() const { return Music; }
	int32 GetSfxPlays(EStgSfx Sfx) const { return Plays[(int32)Sfx]; }
	int32 GetSfxRequests(EStgSfx Sfx) const { return Requests[(int32)Sfx]; }
	/** Pitch (semitones above the base) of the last play of Sfx: the orb chain. */
	int32 GetLastSemitones(EStgSfx Sfx) const { return LastSemitones[(int32)Sfx]; }
	USoundBase* GetSfxSound(EStgSfx Sfx) const { return SfxSounds.IsValidIndex((int32)Sfx) ? SfxSounds[(int32)Sfx].Get() : nullptr; }
	USoundBase* GetMusicSound(EStgMusic Track) const;

private:
	static const FStgSfxSettings& SettingsFor(EStgSfx Sfx);

	UPROPERTY() TArray<TObjectPtr<USoundBase>> SfxSounds;   // index = EStgSfx
	UPROPERTY() TObjectPtr<USoundBase> SpaceSound;
	UPROPERTY() TObjectPtr<USoundBase> BossSound;
	UPROPERTY() TObjectPtr<UAudioComponent> MusicComp;

	TWeakObjectPtr<UWorld> World;
	EStgMusic Music = EStgMusic::None;
	bool bPaused = false;
	FRandomStream Rng;
	FStgSfxGate Gates[(int32)EStgSfx::Count];
	int32 Plays[(int32)EStgSfx::Count] = {};
	int32 Requests[(int32)EStgSfx::Count] = {};
	int32 LastSemitones[(int32)EStgSfx::Count] = {};
};
