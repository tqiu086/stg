// Scripted runs for verification: -StgScenario=<A|B|C|D|E|F|G|BG|PERF|MOUSE|SHOW|CAM|BAL|SND> drives the pawn, checks measured
// values against the spec tables (lines start with "SCN:"), saves screenshots to Saved/StgShots/,
// then quits. Example:
//   UnrealEditor-Cmd.exe stg.uproject /Game/Maps/L_Battle -game -RenderOffscreen -ResX=1920 -ResY=1080
//     -windowed -benchmark -fps=60 -nosound -unattended -StgSeed=7 -StgScenario=B
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "Game/StgPlayerPawn.h"
#include "StgScenario.generated.h"

class AStgGameMode;

UCLASS()
class STG_API UStgScenarioRunner : public UObject
{
	GENERATED_BODY()

public:
	void Start(AStgGameMode* InGame, const FString& Name);
	void Tick(float DeltaSeconds);

private:
	struct FStep
	{
		float Wait = 0.f;                 // seconds after the previous step finished
		TFunction<bool()> Until;          // optional: also wait for this (up to Timeout)
		float Timeout = 0.f;
		TFunction<void()> Do;
	};

	/** Queue a step. Called from inside a running step, it is inserted right after that step. */
	void Then(float Wait, TFunction<void()> Do) { AddStep({ Wait, nullptr, 0.f, MoveTemp(Do) }); }
	void WaitUntil(TFunction<bool()> Cond, float Timeout, TFunction<void()> Do) { AddStep({ 0.f, MoveTemp(Cond), Timeout, MoveTemp(Do) }); }
	void AddStep(FStep&& Step)
	{
		if (InsertAt != INDEX_NONE) Steps.Insert(MoveTemp(Step), InsertAt++);
		else Steps.Add(MoveTemp(Step));
	}
	void Check(const FString& Label, bool bOk, const FString& Detail);
	void Shot(const FString& Name);
	void Finish();
	AStgPlayerPawn* Pawn() const;

	void BuildA();
	void BuildB();
	void BuildC();
	void BuildD();
	void BuildE();
	void BuildF();
	void BuildG();
	void BuildBG();
	void BuildPERF();
	void BuildMOUSE();
	void BuildSHOW();
	void BuildCAM();
	void BuildBAL();
	void BuildSND();

	TWeakObjectPtr<AStgGameMode> Game;
	FString ScenarioName;
	TArray<FStep> Steps;
	int32 Index = 0;
	int32 InsertAt = INDEX_NONE;
	float StepClock = 0.f;
	float TotalClock = 0.f;
	FStgPawnInput Input;              // held input applied every frame
	TFunction<void(float)> Monitor;   // optional per-frame probe
	int32 Passed = 0;
	int32 Failed = 0;
};
