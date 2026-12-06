// Automation tests for the battle camera model (GAME_SPEC section 2): what the window shows, for both
// projections at the pitches offered in world_config.csv, with the real numbers from spec/data.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Core/StgCamera.h"
#include "Core/StgSettings.h"
#include "Data/StgDataRows.h"
#include "Data/StgSpecData.h"
#include "Data/StgWorldConfig.h"
#include "Engine/DataTable.h"

namespace StgCameraTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float Eps = 1e-3f;

	struct FCase
	{
		FString Name;
		FStgCameraRig Rig;
	};

	static UStgSpecData* Load(FAutomationTestBase& Test)
	{
		TArray<FString> Problems;
		UStgSpecData* D = UStgSpecData::LoadFromCsvDirectory(nullptr, UStgSpecData::DefaultCsvDirectory(), Problems);
		for (const FString& P : Problems) Test.AddError(P);
		return D && D->WorldConfig ? D : nullptr;
	}

	/** The CSV camera plus both projections at -90, -80, -70 and -60. */
	static TArray<FCase> Cases(const UStgWorldConfig& C)
	{
		TArray<FCase> Out;
		Out.Add({ TEXT("csv default"), StgCamera::MakeRig(C) });
		for (int32 Persp = 0; Persp <= 1; ++Persp)
		{
			for (float Pitch : { -90.f, -80.f, -70.f, -60.f })
			{
				Out.Add({ FString::Printf(TEXT("%s %g"), Persp ? TEXT("perspective") : TEXT("orthographic"), Pitch),
					StgCamera::MakeRig(Persp != 0, Pitch, C.CameraFovDeg, C.WindowWidthM, C.WindowHeightM) });
			}
		}
		return Out;
	}

	static float CameraFor(const UStgWorldConfig& C, float PlayerLateralM)
	{
		return FMath::Clamp(PlayerLateralM * C.CameraFollowRatio, -C.CameraMaxLateralOffsetM, C.CameraMaxLateralOffsetM);
	}

	static float MaxBullet(const UStgSpecData& D, bool bLength)
	{
		float M = 0.f;
		for (const TPair<FName, uint8*>& Row : D.BulletsTable->GetRowMap())
		{
			const FStgBulletRow* B = reinterpret_cast<const FStgBulletRow*>(Row.Value);
			M = FMath::Max(M, bLength ? B->Length_m : B->Width_m);
		}
		return M;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgCameraLimitsTest, "Stg.Camera.PlayerLimitsOnScreen", StgCameraTests::Flags)
bool FStgCameraLimitsTest::RunTest(const FString&)
{
	using namespace StgCameraTests;
	UStgSpecData* D = Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	const UStgSettings& S = UStgSettings::Get();
	int32 Bad = 0;
	for (const FCase& K : Cases(C))
	{
		TestTrue(K.Name + TEXT(": sees the ground at the top edge"), StgCamera::SeesGroundAtTop(K.Rig));
		// Every limit corner and edge middle, the whole hull circle around it, from the play plane
		// up to the core's height, with the camera where the follow rule puts it.
		for (float Fx : { -1.f, 0.f, 1.f })
		{
			for (float Fy : { -1.f, 0.f, 1.f })
			{
				const FVector2D Core(Fx * C.PlayerMoveLimitForwardM, Fy * C.PlayerMoveLimitLateralM);
				const float Cam = CameraFor(C, Core.Y);
				for (int32 A = 0; A < 16; ++A)
				{
					const FVector2D P = Core + FVector2D(FMath::Cos(A * PI / 8.f), FMath::Sin(A * PI / 8.f)) * C.PlayerHullRadiusM;
					for (float Z : { 0.f, S.CoreHeightM })
					{
						FVector2D W;
						const bool bIn = K.Rig.Project(FVector(P.X, P.Y, Z), Cam, W) && FMath::Abs(W.X) <= 1.f + Eps && FMath::Abs(W.Y) <= 1.f + Eps;
						if (!bIn && ++Bad <= 10)
						{
							AddError(FString::Printf(TEXT("%s: hull point %s (z %g, camera %g) is off screen at %s"),
								*K.Name, *P.ToString(), Z, Cam, *W.ToString()));
						}
					}
				}
			}
		}
		// At least WindowWidth is visible on the player's lowest row.
		FVector2D W, G;
		K.Rig.Project(FVector(-C.PlayerMoveLimitForwardM, 0.f, 0.f), 0.f, W);
		K.Rig.Deproject(FVector2D(1.f, W.Y), 0.f, 0.f, G);
		TestTrue(FString::Printf(TEXT("%s: width at the lowest player row %.0f m >= %.0f"), *K.Name, 2.f * G.Y, C.WindowWidthM),
			2.f * G.Y >= C.WindowWidthM - Eps);
	}
	TestEqual(TEXT("hull points off screen"), Bad, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgCameraSpawnTest, "Stg.Camera.SpawnOutsideView", StgCameraTests::Flags)
bool FStgCameraSpawnTest::RunTest(const FString&)
{
	using namespace StgCameraTests;
	UStgSpecData* D = Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	const float MaxHeight = UStgSettings::Get().BulletHeightM + MaxBullet(*D, false) * 0.5f;
	TArray<float> Radii;
	for (const TPair<FName, uint8*>& Row : D->EnemiesTable->GetRowMap()) Radii.Add(reinterpret_cast<const FStgEnemyRow*>(Row.Value)->Size_m * 0.5f);
	for (const TPair<FName, uint8*>& Row : D->BossesTable->GetRowMap()) Radii.Add(reinterpret_cast<const FStgBossRow*>(Row.Value)->Size_m * 0.5f);
	int32 Bad = 0;
	for (const FCase& K : Cases(C))
	{
		const FStgPlayArea Area = StgCamera::PlayArea(K.Rig, C, MaxHeight, MaxBullet(*D, true));
		for (float R : Radii)
		{
			const float X = StgCamera::SpawnForwardM(Area, C, R);
			for (float Y : { -C.EnemySeatLateralHalfM, 0.f, C.EnemySeatLateralHalfM })
			{
				for (float Cam : { -C.CameraMaxLateralOffsetM, 0.f, C.CameraMaxLateralOffsetM })
				{
					for (int32 A = 0; A < 16; ++A)
					{
						const FVector2D P = FVector2D(X, Y) + FVector2D(FMath::Cos(A * PI / 8.f), FMath::Sin(A * PI / 8.f)) * R;
						for (float Z : { 0.f, MaxHeight })
						{
							FVector2D W;
							const bool bSeen = K.Rig.Project(FVector(P.X, P.Y, Z), Cam, W) && FMath::Abs(W.X) <= 1.f && W.Y <= 1.f && W.Y >= -1.f;
							if (bSeen && ++Bad <= 10)
							{
								AddError(FString::Printf(TEXT("%s: radius %g spawned at %.0f m is visible at %s (camera %g)"), *K.Name, R, X, *W.ToString(), Cam));
							}
						}
					}
				}
			}
		}
	}
	TestEqual(TEXT("spawn points seen on screen"), Bad, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgCameraCullTest, "Stg.Camera.CullCoversView", StgCameraTests::Flags)
bool FStgCameraCullTest::RunTest(const FString&)
{
	using namespace StgCameraTests;
	UStgSpecData* D = Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	const float MaxHeight = UStgSettings::Get().BulletHeightM + MaxBullet(*D, false) * 0.5f;
	int32 Bad = 0;
	for (const FCase& K : Cases(C))
	{
		const FStgPlayArea Area = StgCamera::PlayArea(K.Rig, C, MaxHeight, MaxBullet(*D, true));
		TestTrue(K.Name + TEXT(": cull box never tighter than the CSV"), Area.CullTopM >= C.CullForwardM && Area.CullBottomM <= -C.CullForwardM && Area.CullLateralM >= C.CullLateralM);
		// Every point the window shows, on the play plane and at bullet height, is inside the cull box.
		for (float Cam : { -C.CameraMaxLateralOffsetM, 0.f, C.CameraMaxLateralOffsetM })
		{
			for (int32 I = 0; I <= 10; ++I)
			{
				for (int32 J = 0; J <= 10; ++J)
				{
					for (float Z : { 0.f, MaxHeight })
					{
						FVector2D G;
						if (!K.Rig.Deproject(FVector2D(I / 5.f - 1.f, J / 5.f - 1.f), Z, Cam, G)) continue;
						const bool bIn = G.X < Area.CullTopM && G.X > Area.CullBottomM && FMath::Abs(G.Y) < Area.CullLateralM;
						if (!bIn && ++Bad <= 10)
						{
							AddError(FString::Printf(TEXT("%s: visible point %s (z %g) is outside the cull box"), *K.Name, *G.ToString(), Z));
						}
					}
				}
			}
		}
	}
	TestEqual(TEXT("visible points outside the cull box"), Bad, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FStgCameraStraightDownTest, "Stg.Camera.StraightDownMatchesWindow", StgCameraTests::Flags)
bool FStgCameraStraightDownTest::RunTest(const FString&)
{
	using namespace StgCameraTests;
	UStgSpecData* D = Load(*this);
	if (!D) return false;
	const UStgWorldConfig& C = *D->WorldConfig;
	for (int32 Persp = 0; Persp <= 1; ++Persp)
	{
		const FStgCameraRig Rig = StgCamera::MakeRig(Persp != 0, -90.f, C.CameraFovDeg, C.WindowWidthM, C.WindowHeightM);
		const FStgViewBounds B = StgCamera::Bounds(Rig, 0.f);
		const FString N = Persp ? TEXT("perspective -90") : TEXT("orthographic -90");
		TestEqual(N + TEXT(": bottom"), B.BottomM, -C.WindowHeightM * 0.5f, 0.05f);
		TestEqual(N + TEXT(": top"), B.TopM, C.WindowHeightM * 0.5f, 0.05f);
		TestEqual(N + TEXT(": width at bottom"), 2.f * B.HalfWidthBottomM, C.WindowWidthM, 0.05f);
		TestEqual(N + TEXT(": width at top"), 2.f * B.HalfWidthTopM, C.WindowWidthM, 0.05f);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
