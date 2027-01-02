#pragma once

#include "CoreMinimal.h"

class UAnimSequence;
class USkeleton;

/**
 * Round 9 (motion-r9): motion matching for the soldiers' legs. The clips are the Rifle Locomotion Pro pack's (starts,
 * stops, pivots, turns, strafes and loops, with their own root travel); the matcher is our own, because the pack's Pose
 * Search databases want the UE5 mannequin, an Anim Blueprint's pose history and the engine plugin in every build, and
 * the soldiers have none of those. It works the same way: every thirtieth of a second of every clip is a row of numbers -
 * where the feet are and how fast they go, how fast the body goes, where it will be and which way it will face 0.2, 0.4
 * and 0.7 s on - and ten times a second each man looks for the row nearest to where his own feet are and where his path
 * takes him. Whatever clip that row is in plays on from there; the change is eased out of the pose he had.
 */
namespace ZSMotionMatch
{
	enum class EStance : uint8 { StandEasy, StandAim, CrouchEasy, CrouchAim, Count };
	enum class EKind : uint8 { Idle, Loop, Start, Stop, Pivot, Turn };

	/** How far ahead the way he goes is compared (s). */
	constexpr int32 TrajNum = 3;
	constexpr float TrajTimes[TrajNum] = { 0.2f, 0.4f, 0.7f };
	/** Rows a second. */
	constexpr float Rate = 30.f;
	/** Numbers in a row: feet 6, their speeds 6, the body's speed 2, the way ahead 6 + 6, two spare. */
	constexpr int32 Dims = 28;

	struct FClip
	{
		const UAnimSequence* Seq = nullptr;
		FString Name;
		EStance Stance = EStance::StandEasy;
		EKind Kind = EKind::Loop;
		bool bLoop = false;
		float Length = 0.f;
		float Pace = 0.f;  // (a loop: the speed it goes at, cm/s)
		int32 First = 0;   // (its first row)
		int32 Num = 0;
		/** Per row: the root's velocity in its own frame (X forward, Y right, cm/s), its yaw speed (deg/s, + = right), and
		 *  which feet are on the ground (1 left, 2 right). */
		TArray<FVector2f> Vel;
		TArray<float> YawRate;
		TArray<uint8> Feet;
	};

	/** What a man asks for. All in his own frame: X forward, Y right (cm), yaw + = right (degrees). */
	struct FQuery
	{
		EStance Stance = EStance::StandEasy;
		FVector2f Vel = FVector2f::ZeroVector;
		FVector2f Pos[TrajNum] = { FVector2f::ZeroVector, FVector2f::ZeroVector, FVector2f::ZeroVector };
		float Yaw[TrajNum] = { 0.f, 0.f, 0.f };
		/** Standing, and going to stay so. */
		bool bStill = false;
	};

	struct FResult
	{
		int32 Clip = INDEX_NONE;
		float Time = 0.f;
		float Cost = 0.f;
	};

	/** One man's place in the set (game thread). */
	struct FState
	{
		int32 Clip = INDEX_NONE;
		float Time = 0.f;
		float PlayRate = 1.f;
		float SinceSwitch = 0.f;
		float NextSearch = 0.f;
		float Weight = 0.f;        // (0 = the old legs .. 1 = the matched ones)
		int32 Serial = 0;          // (each change of clip: the pose is eased from what was shown)
		float Warp = 0.f;          // (degrees the legs are turned to the way he really goes)
		float Stride = 1.f;        // (the strides drawn longer or shorter to his real speed)
		FVector2f Way = FVector2f(1.f, 0.f);
		uint8 Feet = 0;
		bool bNear = false;
		float Speed = 0.f;         // (his real speed, cm/s)
		float Still = 0.f;         // (seconds he has stood)
	};

	/** Starts loading the clips (once a run, in the background), and works through them a millisecond and a half a frame.
	 *  True when everything is ready. */
	bool Prepare();
	bool IsReady();
	const FClip* GetClip(int32 Index);
	/** Lets this body play the pack's clips (they are on the UE5 mannequin: same bone names, its own rest pose). */
	void AllowOn(USkeleton* Skeleton);
	/** Moves the state on by Dt and looks for a better row when it is time to. YawRate: how fast the body turns (deg/s). */
	void Update(FState& State, const FQuery& Query, float Dt, float YawRate, bool bNear);
	/** Dev: matcher time on the game thread since the last call (ms), the searches made, and the frames it covers. */
	void TakeCost(double& OutMs, int32& OutSearches);
}
