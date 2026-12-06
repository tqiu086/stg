// Battle camera model (GAME_SPEC section 2). Pure math, no world: the pawn places the real camera
// from it, gameplay derives spawn and cull bounds from it, and tests check what it shows.
//
// Units are meters, X forward (up the screen), Y lateral (right), Z up. The camera has no yaw or
// roll; it pitches down by -PitchDeg (90 = straight down) and follows the player sideways.
// "Window" coordinates: X -1 (left) .. +1 (right), Y -1 (bottom) .. +1 (top) of the 8:9 battle window.
//
// Placement rule (computed, nothing hard-coded): the window's bottom edge shows the play plane at
// forward -WindowHeight/2, WindowWidth wide, exactly like the straight-down view. Tilting keeps that
// edge and shows more of the field further up. Perspective: CameraFovDeg is the window's vertical
// field of view; the camera's height and position follow from the rule. Orthographic: the image
// plane is WindowWidth x WindowHeight, so the ground depth is WindowHeight / sin(pitch).
#pragma once

#include "CoreMinimal.h"

class UStgWorldConfig;

struct STG_API FStgCameraRig
{
	bool bPerspective = false;
	float PitchDeg = -90.f;        // negative = looking down
	float VFovDeg = 0.f;           // perspective: vertical field of view of the window
	float WindowWidthM = 0.f;
	float WindowHeightM = 0.f;
	float ForwardM = 0.f;          // camera position (X); Y = the follow lateral
	float HeightM = 0.f;           // camera position (Z)

	FVector ViewDir() const;       // unit, forward and down
	FVector UpDir() const;         // unit, screen up
	FVector Position(float CameraLateralM) const { return FVector(ForwardM, CameraLateralM, HeightM); }

	/** World point -> window coordinates. False if the point is behind the camera. */
	bool Project(const FVector& PointM, float CameraLateralM, FVector2D& OutWindow) const;
	/** The ray through window coordinates meets the plane Z = PlaneZM at OutGroundM (X, Y). False if it never does. */
	bool Deproject(const FVector2D& Window, float PlaneZM, float CameraLateralM, FVector2D& OutGroundM) const;
	/** Perspective: horizontal field of view (deg) of the whole viewport (aspect = width / height). */
	float ViewportHFovDeg(float ViewportAspect) const;
};

/** What the window shows on one horizontal plane, camera lateral 0 (shift Y by the follow lateral). */
struct STG_API FStgViewBounds
{
	float BottomM = 0.f;
	float CenterM = 0.f;
	float TopM = 0.f;
	float HalfWidthBottomM = 0.f;
	float HalfWidthCenterM = 0.f;
	float HalfWidthTopM = 0.f;
	float MaxHalfWidthM() const { return FMath::Max3(HalfWidthBottomM, HalfWidthCenterM, HalfWidthTopM); }
};

/** Gameplay bounds derived from the view (never tighter than the CSV values). */
struct STG_API FStgPlayArea
{
	float ViewTopM = 0.f;          // top edge of the view for anything at or above the play plane
	float CullTopM = 0.f;          // bullets are removed beyond these
	float CullBottomM = 0.f;
	float CullLateralM = 0.f;
	float ViewHalfWidthM = 0.f;    // widest half-width of the view around the camera (any drawn layer)
};

namespace StgCamera
{
	STG_API FStgCameraRig MakeRig(bool bPerspective, float PitchDeg, float VFovDeg, float WindowWidthM, float WindowHeightM);
	/** From world_config.csv (CameraProjection, CameraPitchDeg, CameraFovDeg, WindowWidth, WindowHeight). */
	STG_API FStgCameraRig MakeRig(const UStgWorldConfig& C);
	/** True if the rig sees the play plane up to the window's top edge (pitch steeper than half the FOV). */
	STG_API bool SeesGroundAtTop(const FStgCameraRig& Rig);

	STG_API FStgViewBounds Bounds(const FStgCameraRig& Rig, float PlaneZM);

	/**
	 * Spawn and cull bounds for objects between the play plane and MaxHeightM above it, with the camera
	 * anywhere in its follow range. Culling also allows MaxLengthM for the longest bullet.
	 */
	STG_API FStgPlayArea PlayArea(const FStgCameraRig& Rig, const UStgWorldConfig& C, float MaxHeightM, float MaxLengthM);

	/** Forward position where an enemy of RadiusM spawns: fully above the view, never nearer than EnemySpawnForward. */
	STG_API float SpawnForwardM(const FStgPlayArea& Area, const UStgWorldConfig& C, float RadiusM);
}
