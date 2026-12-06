#include "Core/StgCamera.h"

#include "Data/StgWorldConfig.h"

namespace
{
	double DownRad(const FStgCameraRig& R) { return FMath::DegreesToRadians(FMath::Clamp(-(double)R.PitchDeg, 1.0, 90.0)); }
	double TanHalfV(const FStgCameraRig& R) { return FMath::Tan(FMath::DegreesToRadians((double)R.VFovDeg * 0.5)); }
	double Aspect(const FStgCameraRig& R) { return R.WindowHeightM > 0.f ? (double)R.WindowWidthM / R.WindowHeightM : 1.0; }
}

FVector FStgCameraRig::ViewDir() const
{
	const double P = DownRad(*this);
	return FVector(FMath::Cos(P), 0.0, -FMath::Sin(P));
}

FVector FStgCameraRig::UpDir() const
{
	const double P = DownRad(*this);
	return FVector(FMath::Sin(P), 0.0, FMath::Cos(P));
}

bool FStgCameraRig::Project(const FVector& PointM, float CameraLateralM, FVector2D& OutWindow) const
{
	const FVector D = PointM - Position(CameraLateralM);
	const double Z = FVector::DotProduct(D, ViewDir());
	if (Z <= 0.0) return false;
	const double X = D.Y;                         // camera right = +Y
	const double Y = FVector::DotProduct(D, UpDir());
	if (bPerspective)
	{
		const double T = TanHalfV(*this);
		OutWindow = FVector2D(X / Z / (Aspect(*this) * T), Y / Z / T);
	}
	else
	{
		OutWindow = FVector2D(X / (WindowWidthM * 0.5), Y / (WindowHeightM * 0.5));
	}
	return true;
}

bool FStgCameraRig::Deproject(const FVector2D& Window, float PlaneZM, float CameraLateralM, FVector2D& OutGroundM) const
{
	FVector Origin = Position(CameraLateralM);
	FVector Dir = ViewDir();
	if (bPerspective)
	{
		const double T = TanHalfV(*this);
		Dir += UpDir() * (Window.Y * T) + FVector(0.0, Window.X * Aspect(*this) * T, 0.0);
	}
	else
	{
		Origin += UpDir() * (Window.Y * WindowHeightM * 0.5) + FVector(0.0, Window.X * WindowWidthM * 0.5, 0.0);
	}
	if (Dir.Z >= -1e-9) return false;
	const double T = (PlaneZM - Origin.Z) / Dir.Z;
	if (T <= 0.0) return false;
	const FVector Hit = Origin + Dir * T;
	OutGroundM = FVector2D(Hit.X, Hit.Y);
	return true;
}

float FStgCameraRig::ViewportHFovDeg(float ViewportAspect) const
{
	const double Wide = FMath::Max((double)ViewportAspect, Aspect(*this));
	return FMath::RadiansToDegrees(2.0 * FMath::Atan(TanHalfV(*this) * Wide));
}

FStgCameraRig StgCamera::MakeRig(bool bPerspective, float PitchDeg, float VFovDeg, float WindowWidthM, float WindowHeightM)
{
	FStgCameraRig R;
	R.bPerspective = bPerspective;
	R.PitchDeg = PitchDeg;
	R.VFovDeg = VFovDeg;
	R.WindowWidthM = WindowWidthM;
	R.WindowHeightM = WindowHeightM;
	const double P = DownRad(R);
	const double SinP = FMath::Sin(P), CosP = FMath::Cos(P);
	const double Bottom = -WindowHeightM * 0.5;   // ground seen by the window's bottom edge
	if (bPerspective)
	{
		// Bottom-edge ray (window Y = -1): depth along the view axis where it is WindowWidth wide.
		const double T = TanHalfV(R);
		const double Depth = (WindowWidthM * 0.5) / (Aspect(R) * T);
		R.HeightM = Depth * (SinP + T * CosP);
		R.ForwardM = Bottom - Depth * (CosP - T * SinP);
	}
	else
	{
		// Image plane WindowWidth x WindowHeight; the ground depth is WindowHeight / sin(pitch).
		const double Center = Bottom + WindowHeightM * 0.5 / SinP;
		const double Distance = WindowHeightM;   // any distance works for orthographic; this keeps today's 900 m at -90
		R.ForwardM = Center - Distance * CosP;
		R.HeightM = Distance * SinP;
	}
	return R;
}

FStgCameraRig StgCamera::MakeRig(const UStgWorldConfig& C)
{
	return MakeRig(C.CameraProjection != 0, C.CameraPitchDeg, C.CameraFovDeg, C.WindowWidthM, C.WindowHeightM);
}

bool StgCamera::SeesGroundAtTop(const FStgCameraRig& Rig)
{
	FVector2D G;
	return Rig.Deproject(FVector2D(0.f, 1.f), 0.f, 0.f, G);
}

FStgViewBounds StgCamera::Bounds(const FStgCameraRig& Rig, float PlaneZM)
{
	FStgViewBounds B;
	FVector2D G;
	auto Row = [&](float Y, float& OutX, float& OutHalf)
	{
		if (Rig.Deproject(FVector2D(0.f, Y), PlaneZM, 0.f, G)) OutX = G.X; else OutX = TNumericLimits<float>::Max();
		if (Rig.Deproject(FVector2D(1.f, Y), PlaneZM, 0.f, G)) OutHalf = FMath::Abs(G.Y); else OutHalf = TNumericLimits<float>::Max();
	};
	Row(-1.f, B.BottomM, B.HalfWidthBottomM);
	Row(0.f, B.CenterM, B.HalfWidthCenterM);
	Row(1.f, B.TopM, B.HalfWidthTopM);
	return B;
}

FStgPlayArea StgCamera::PlayArea(const FStgCameraRig& Rig, const UStgWorldConfig& C, float MaxHeightM, float MaxLengthM)
{
	// Union of what is visible on the play plane and at the highest drawn layer.
	const FStgViewBounds Low = Bounds(Rig, 0.f);
	const FStgViewBounds High = Bounds(Rig, MaxHeightM);
	const float Top = FMath::Max(Low.TopM, High.TopM);
	const float Bottom = FMath::Min(Low.BottomM, High.BottomM);
	const float Half = FMath::Max(Low.MaxHalfWidthM(), High.MaxHalfWidthM());
	const float Pad = C.ViewEdgeMarginM + MaxLengthM;
	FStgPlayArea A;
	A.ViewTopM = Low.TopM;
	A.CullTopM = FMath::Max(C.CullForwardM, Top + Pad);
	A.CullBottomM = FMath::Min(-C.CullForwardM, Bottom - Pad);
	A.CullLateralM = FMath::Max(C.CullLateralM, Half + C.CameraMaxLateralOffsetM + Pad);
	A.ViewHalfWidthM = Half;
	return A;
}

float StgCamera::SpawnForwardM(const FStgPlayArea& Area, const UStgWorldConfig& C, float RadiusM)
{
	return FMath::Max(C.EnemySpawnForwardM, Area.ViewTopM + RadiusM + C.ViewEdgeMarginM);
}
