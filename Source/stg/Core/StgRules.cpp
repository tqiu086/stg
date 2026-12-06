#include "Core/StgRules.h"

#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Math/RandomStream.h"

FStgXpResult StgRules::AddXp(const UStgSpecData& Spec, int32 Level, int32 Xp, int32 Gain)
{
	FStgXpResult R;
	R.Level = Level;
	R.Xp = Xp + FMath::Max(0, Gain);
	const int32 MaxLevel = Spec.GetMaxPlayerLevel();
	while (R.Level < MaxLevel)
	{
		const FStgPlayerLevelRow* Cur = Spec.GetPlayerLevel(R.Level);
		const FStgPlayerLevelRow* Next = Spec.GetPlayerLevel(R.Level + 1);
		if (!Cur || !Next || Cur->XpToNext <= 0 || R.Xp < Cur->XpToNext)
		{
			break;
		}
		R.Xp -= Cur->XpToNext;
		R.MaxHpGain += Next->MaxHp - Cur->MaxHp;
		++R.Level;
		++R.LevelsGained;
	}
	return R;
}

int32 StgRules::TrophyMultiplier(int32 TrophyLevel)
{
	return FMath::Max(1, TrophyLevel);
}

int32 StgRules::ClampTrophyLevel(const UStgWorldConfig& C, int32 TrophyLevel)
{
	return FMath::Clamp(TrophyLevel, 1, C.TrophyLevelMax);
}

int32 StgRules::TrophyFormForLevel(const UStgWorldConfig& C, int32 TrophyLevel)
{
	return FMath::Clamp(TrophyLevel, 1, C.TrophyFormMax);
}

bool StgRules::SfxGateStep(FStgSfxGate& Gate, double Now, float MinGapS, float ChainResetS, int32 MaxSemitones, int32& OutSemitones)
{
	const bool bChained = ChainResetS > 0.f && Now - Gate.LastRequest <= ChainResetS;
	Gate.LastRequest = Now;
	OutSemitones = 0;
	if (Now - Gate.LastPlay < MinGapS) return false;
	Gate.Chain = bChained ? FMath::Min(Gate.Chain + 1, FMath::Max(0, MaxSemitones)) : 0;
	Gate.LastPlay = Now;
	OutSemitones = Gate.Chain;
	return true;
}

float StgRules::SemitonesToPitch(float Semitones)
{
	return FMath::Pow(2.f, Semitones / 12.f);
}

float StgRules::BombCooldown(const UStgSpecData& Spec, int32 Level)
{
	const FStgPlayerLevelRow* Row = Spec.GetPlayerLevel(Level);
	return Row ? Row->BombCooldownS : 0.f;
}

float StgRules::PlayerHullRadius(const FStgPlayerLevelRow& Row, const UStgWorldConfig& C)
{
	return C.PlayerHullRadiusM * Row.ShipScale;
}

TArray<FStgLane> StgRules::PlayerLanes(const FStgPlayerLevelRow& Row, float LaneSpacingM)
{
	TArray<FStgLane> Lanes;
	auto AddGroup = [&](int32 Count, float AngleDeg)
	{
		for (int32 I = 0; I < Count; ++I)
		{
			Lanes.Add({ (I - (Count - 1) * 0.5f) * LaneSpacingM, AngleDeg });
		}
	};
	AddGroup(Row.VerticalLanes, 0.f);
	AddGroup(Row.SideLanesPerSide, Row.SideAngleDeg);
	AddGroup(Row.SideLanesPerSide, -Row.SideAngleDeg);
	return Lanes;
}

int32 StgRules::EnemyHp(const FStgEnemyRow& Row, int32 Defeats)
{
	return Row.HpBase + FMath::Max(0, Defeats) * Row.HpPerBossDefeat;
}

float StgRules::EnemyRoundInterval(const FStgEnemyRow& Row, const UStgWorldConfig& C, int32 Defeats)
{
	return FMath::Max(Row.RoundIntervalMin_s, Row.RoundInterval_s - FMath::Max(0, Defeats) * C.IntervalReducePerBossDefeatSeconds);
}

float StgRules::EnemyLongInterval(const FStgEnemyRow& Row, const UStgWorldConfig& C, int32 Defeats)
{
	return FMath::Max(Row.LongIntervalMin_s, Row.LongInterval_s - FMath::Max(0, Defeats) * C.IntervalReducePerBossDefeatSeconds);
}

int32 StgRules::EnemyBulletDamage(const UStgWorldConfig& C, int32 Defeats)
{
	return C.BulletDamageBase + FMath::Max(0, Defeats) * C.BulletDamagePerBossDefeat;
}

int32 StgRules::EnemyLaserTickDamage(const FStgEnemyRow& Row, int32 Defeats)
{
	return Row.LaserTickDamage + FMath::Max(0, Defeats) * Row.LaserTickDamagePerDefeat;
}

float StgRules::EnemyLaserCooldown(const FStgEnemyRow& Row, int32 Defeats)
{
	return FMath::Max(Row.LaserCooldownMin_s, Row.LaserCooldown_s - FMath::Max(0, Defeats) * Row.LaserCooldownReducePerDefeat_s);
}

int32 StgRules::BossHp(const FStgBossRow& Row, int32 Defeats)
{
	return Row.Hp + FMath::Max(0, Defeats) * Row.HpPerBossDefeat;
}

float StgRules::BossAimedInterval(const FStgBossRow& Row, int32 OwnDefeats)
{
	return FMath::Max(Row.IntervalMin_s, Row.AimedLongInterval_s - FMath::Max(0, OwnDefeats) * Row.ReducePerOwnDefeat_s);
}

float StgRules::BossRandomRoundInterval(const FStgBossRow& Row, int32 OwnDefeats)
{
	return FMath::Max(Row.IntervalMin_s, Row.RandomRoundInterval_s - FMath::Max(0, OwnDefeats) * Row.ReducePerOwnDefeat_s);
}

TArray<float> StgRules::BossAimedSpreadDeg(const FStgBossRow& Row)
{
	TArray<float> Out;
	for (int32 I = 0; I < Row.AimedLongCount; ++I)
	{
		Out.Add((I - (Row.AimedLongCount - 1) * 0.5f) * Row.AimedLongSpread_deg);
	}
	return Out;
}

EStgGridPhase StgRules::BossGridPhaseAt(const FStgBossRow& Row, double T)
{
	const double B = Row.BossGridMuzzles > 0 && Row.BossGridLines > 0 && Row.BossGridInterval_s > 0.f ? FMath::Max(0.f, Row.BossGridPhase_s) : 0.0;
	const double S = Row.ScreenGridSpacing_m > 0.f && Row.ScreenGridInterval_s > 0.f ? FMath::Max(0.f, Row.ScreenGridPhase_s) : 0.0;
	if (B <= 0.0 && S <= 0.0) return EStgGridPhase::None;
	if (S <= 0.0) return EStgGridPhase::Boss;
	if (B <= 0.0) return EStgGridPhase::Screen;
	return FMath::Fmod(FMath::Max(0.0, T), B + S) < B ? EStgGridPhase::Boss : EStgGridPhase::Screen;
}

TArray<float> StgRules::BossGridOffsetsM(const FStgBossRow& Row)
{
	TArray<float> Out;
	for (int32 K = 0; K < Row.BossGridMuzzles; ++K)
	{
		Out.Add((K - (Row.BossGridMuzzles - 1) * 0.5f) * Row.BossGridSpacing_m);
	}
	return Out;
}

TArray<float> StgRules::BossGridRowAnglesDeg(const FStgBossRow& Row)
{
	TArray<float> Out;
	for (int32 K = 0; K < Row.BossGridLines; ++K)
	{
		Out.Add((K - (Row.BossGridLines - 1) * 0.5f) * Row.BossGridAngle_deg);
	}
	return Out;
}

TArray<FStgGridCannon> StgRules::ScreenGridCannons(const FStgBossRow& Row, float BulletSpeedMps, float TopM, float BottomM, float LeftM, float RightM)
{
	TArray<FStgGridCannon> Out;
	const float S = Row.ScreenGridSpacing_m;
	if (S <= 0.f || Row.ScreenGridInterval_s <= 0.f || BulletSpeedMps <= 0.f || TopM <= BottomM || RightM <= LeftM) return Out;
	const float Theta = FMath::DegreesToRadians(FMath::Clamp(Row.ScreenGridAngle_deg, 0.f, 80.f));
	const float SinT = FMath::Sin(Theta), CosT = FMath::Cos(Theta);
	const float Drift = (TopM - BottomM) * FMath::Tan(Theta);   // lateral travel from top to bottom
	for (int32 Family = 0; Family < 2; ++Family)
	{
		// Family 0 drifts toward -Y, family 1 toward +Y. Lattice lateral at TopM: k*S (+S/2 for family 0).
		const float Sign = Family == 0 ? -1.f : 1.f;
		const float Shift = Family == 0 ? 0.5f * S : 0.f;
		// Lines that touch the box: lateral at TopM in [LeftM, RightM + Drift] (family 0) or [LeftM - Drift, RightM] (family 1).
		const float Lo = Family == 0 ? LeftM : LeftM - Drift;
		const float Hi = Family == 0 ? RightM + Drift : RightM;
		for (int32 K = FMath::CeilToInt((Lo - Shift) / S); K * S + Shift <= Hi; ++K)
		{
			const float Y0 = K * S + Shift;
			// Outside the box at the top: the line enters through the side it drifts toward.
			const float Outside = Family == 0 ? Y0 - RightM : LeftM - Y0;
			if (Outside > 0.f && SinT <= KINDA_SMALL_NUMBER) continue;   // vertical lines never come in from the side
			const float Travel = Outside > 0.f ? Outside / SinT : 0.f;
			FStgGridCannon C;
			C.PosM = FVector2D(TopM - Travel * CosT, Y0 + Sign * Travel * SinT);
			if (C.PosM.X < BottomM) continue;
			C.AngleDeg = 180.f - Sign * Row.ScreenGridAngle_deg;   // straight down is 180; +GridAngle toward -Y
			C.PhaseS = Travel / BulletSpeedMps;
			C.Family = Family;
			C.LineIndex = K;
			Out.Add(C);
		}
	}
	return Out;
}

void StgRules::GridShots(const FStgGridCannon& Cannon, float IntervalS, double Clock, float Dt, TFunctionRef<void(float AgeS)> Fire)
{
	if (IntervalS <= 0.f) return;
	// The virtual cannon at TopM fires at m * Interval; its bullet reaches this cannon PhaseS later.
	const double Local = Clock - Cannon.PhaseS;
	if (Local < 0.0) return;
	const int64 Last = FMath::FloorToInt64(Local / IntervalS);
	const int64 First = Local - Dt < 0.0 ? 0 : FMath::FloorToInt64((Local - Dt) / IntervalS) + 1;
	for (int64 M = First; M <= Last; ++M)
	{
		Fire(float(Local - M * IntervalS));
	}
}

TArray<FVector2D> StgRules::PlaceSeats(const TArray<float>& RadiiM, float LateralHalfM, float ForwardMinM, float ForwardMaxM,
	float GapM, FRandomStream& Stream, bool& bOutAllFit)
{
	constexpr int32 AttemptsPerSeat = 400;
	bOutAllFit = true;
	TArray<FVector2D> Seats;
	Seats.SetNum(RadiiM.Num());

	TArray<int32> Order;
	for (int32 I = 0; I < RadiiM.Num(); ++I) Order.Add(I);
	Order.Sort([&](int32 A, int32 B) { return RadiiM[A] > RadiiM[B]; });

	TArray<int32> Placed;
	for (int32 Idx : Order)
	{
		const float R = RadiiM[Idx];
		FVector2D Best(0, 0);
		float BestClearance = -TNumericLimits<float>::Max();
		for (int32 Attempt = 0; Attempt < AttemptsPerSeat; ++Attempt)
		{
			const FVector2D P(Stream.FRandRange(ForwardMinM, ForwardMaxM), Stream.FRandRange(-LateralHalfM, LateralHalfM));
			float Clearance = TNumericLimits<float>::Max();
			for (int32 J : Placed)
			{
				Clearance = FMath::Min(Clearance, FVector2D::Distance(P, Seats[J]) - R - RadiiM[J] - GapM);
			}
			if (Clearance > BestClearance)
			{
				BestClearance = Clearance;
				Best = P;
			}
			if (Clearance >= 0.f)
			{
				break;
			}
		}
		if (BestClearance < 0.f)
		{
			bOutAllFit = false;
		}
		Seats[Idx] = Best;
		Placed.Add(Idx);
	}
	return Seats;
}

FVector2D StgRules::MoveTowardInput(const FVector2D& Pos, const FVector2D& Target, float MaxStepM)
{
	const FVector2D D = Target - Pos;
	if (MaxStepM <= 0.f || D.IsNearlyZero()) return FVector2D::ZeroVector;
	return D / FMath::Max(D.Size(), MaxStepM);
}

FVector2D StgRules::StepPickup(const FVector2D& PosM, bool bHasShip, const FVector2D& ShipM, float FallSpeedMps,
	float MagnetRadiusM, float MagnetSpeedMps, float Dt)
{
	if (bHasShip)
	{
		const FVector2D D = ShipM - PosM;
		const float Dist = D.Size();
		if (Dist <= MagnetRadiusM)
		{
			const float Step = MagnetSpeedMps * Dt;
			return Dist <= Step ? ShipM : PosM + D / Dist * Step;
		}
	}
	return PosM - FVector2D(FallSpeedMps * Dt, 0.f);
}
