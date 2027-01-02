#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Core/ZSCost.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "BonePose.h"
#include "TwoBoneIK.h"
#include "Animation/AnimData/IAnimationDataModel.h"
#include "AnimationRuntime.h"
#include "Zombieshooter.h"
#include "HAL/IConsoleManager.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/CapsuleComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Movement/ZSMovementComponent.h"

static TAutoConsoleVariable<FString> CVarZSUpright(TEXT("zs.Body.Upright"), TEXT("0.9 0.5"),
	TEXT("SEAL raid: how much of a man standing still stands straight, with his gun down and with it up (0 0 = the rifle set's own bent knees)."));
static TAutoConsoleVariable<int32> CVarZSBodyGrip(TEXT("zs.BodyGrip"), 1,
	TEXT("Third-person hands on the gun: 1 = palms turned to the grip and fingers wrapped round it, 0 = the clip's own hands."));
static TAutoConsoleVariable<float> CVarZSSlidePose(TEXT("zs.Slide.Pose"), 2.f,
	TEXT("The sprint slide's body: 2 = UltimateTraversals' knee slide (upright on the knees, rifle up); 1 = its run-and-slide (legs first, leaning back); below 1, MovementAnimsetPro's slide clip played that far in and held; 0 = no slide pose, only the crouch."));
static TAutoConsoleVariable<FString> CVarZSAimCheek(TEXT("zs.Aim.Cheek"), TEXT("9 -14"),
	TEXT("Third person, aiming: the head goes over onto the stock - degrees of roll to the right, then of pitch down (a Fable review of every gun: no cheek on the comb, the head upright above the sights)."));
static TAutoConsoleVariable<float> CVarZSSlideSkip(TEXT("zs.Slide.Skip"), 0.22f,
	TEXT("Seconds of the slide clip's run-up left out: both start on a running stride (the knee slide drops from 0.27 s, the run-and-slide from 0.37 s), and the game's slide drops at once."));
static TAutoConsoleVariable<float> CVarZSSlideRate(TEXT("zs.Slide.Rate"), 1.3f,
	TEXT("The run-and-slide's speed: its drop is made for a longer run-up than the game's slide."));
static TAutoConsoleVariable<float> CVarZSSlideArms(TEXT("zs.Slide.Arms"), 0.85f,
	TEXT("How much of the rifle crouch's upper body goes over the slide, so the gun stays in his hands (0 = the clip's own arms)."));
static TAutoConsoleVariable<float> CVarZSRoll(TEXT("zs.Roll.Time"), 1.05f,
	TEXT("The dodge roll's length (seconds): the Dodge Animations pack's roll, forward, to a side or back the way the dash went, played over this time - and the mission's roll carries him for all of it (0.85 before 20 Dec; 0 = no roll, only the dash)."));
static TAutoConsoleVariable<float> CVarZSRollBlendIn(TEXT("zs.Roll.BlendIn"), 0.16f,
	TEXT("Seconds the roll takes to take the body over (eased; 0.12 linear before 20 Dec)."));
static TAutoConsoleVariable<float> CVarZSRollBlendOut(TEXT("zs.Roll.BlendOut"), 0.32f,
	TEXT("Seconds the roll's get-up takes to hand the body back to the run or the stand (eased; 0.2 linear before 20 Dec)."));
// Round 4, the weight (the owner: "more weight ... more mature and masculine", "a deliberate jog").
static TAutoConsoleVariable<FString> CVarZSAnimRunBand(TEXT("zs.Anim.RunBand"), TEXT("130 300"),
	TEXT("Ground speeds (cm/s) over which the body goes from the walk cycle to the run cycle. Both play at the real speed (no skating), so a lower band means longer, slower strides at the same speed: at 130-300 the 340 cm/s jog is all run cycle, about 167 steps a minute; the old 200 430 mixed in the walk's short steps, about 190 a minute."));
static TAutoConsoleVariable<float> CVarZSMoveLean(TEXT("zs.Move.Lean"), 4.5f,
	TEXT("The weight: degrees the upper body leans into each change of speed per 1000 cm/s^2 - forward setting off, back as he brakes, into a turn - on a soft spring, so a stop settles with a small rock (0 = none)."));
static TAutoConsoleVariable<FString> CVarZSMoveLeanMax(TEXT("zs.Move.LeanMax"), TEXT("6 4"),
	TEXT("The weight's lean at most: forward/back degrees, then sideways."));
static TAutoConsoleVariable<FString> CVarZSMoveLeanSpring(TEXT("zs.Move.LeanSpring"), TEXT("1.5 0.45"),
	TEXT("The weight's lean spring: its swing (cycles a second), then its damping (1 = no overshoot; lower rocks more as he settles)."));
static TAutoConsoleVariable<int32> CVarZSStops(TEXT("zs.Anim.Stops"), 1,
	TEXT("1 = letting go of the stick plays the rifle set's own stopping steps (forward, back, to a side, or out of a sprint; by the foot that is up), matched to the ground still to cover so the feet do not slide; 0 = the run cycle simply slows into the idle."));
static TAutoConsoleVariable<int32> CVarZSStopFoot(TEXT("zs.Anim.StopFoot"), 0,
	TEXT("Dev: 1 swaps which stopping step goes with which half of the stride."));
static TAutoConsoleVariable<float> CVarZSCoverBlend(TEXT("zs.Anim.CoverBlend"), 0.28f,
	TEXT("Seconds the body crossfades from its last pose going into cover and coming out of it (0 = none, as before 20 Dec)."));

/** Two numbers from a CVar string ("a b", commas or underscores also part them); missing ones keep the default. */
static FVector2D ZSParse2(const FString& S, const FVector2D& Default)
{
	TArray<FString> Parts;
	S.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
	FVector2D Out = Default;
	if (Parts.Num() > 0) { Out.X = FCString::Atof(*Parts[0]); }
	if (Parts.Num() > 1) { Out.Y = FCString::Atof(*Parts[1]); }
	return Out;
}
static TAutoConsoleVariable<float> CVarZSProneRate(TEXT("zs.Prone.Rate"), 1.25f,
	TEXT("How fast the rifle set's going down to prone and getting up again play (1 = as made; theirs is a slow, careful drop)."));
static TAutoConsoleVariable<float> CVarZSProneStride(TEXT("zs.Prone.Stride"), 55.f,
	TEXT("Ground covered by one cycle of the prone crawl (cm): the crawl plays at the speed he really goes."));
static TAutoConsoleVariable<float> CVarZSGripCurlSign(TEXT("zs.GripCurlSign"), 1.f, TEXT("Debug: finger curl direction (1 or -1)."));
static TAutoConsoleVariable<int32> CVarZSGripFlip(TEXT("zs.GripFlip"), 0, TEXT("Debug: flip the computed palm side of the hand frame."));
static TAutoConsoleVariable<int32> CVarZSGripWrap(TEXT("zs.Grip.Wrap"), 1,
	TEXT("Third-person hands: 1 = each finger closes until it meets the gun's grip or handguard (the bars the gun gives); 0 = the old fixed curls."));
static TAutoConsoleVariable<float> CVarZSGripLeftPalm(TEXT("zs.Grip.LeftPalm"), 1.f,
	TEXT("Which side of the left hand is its palm, from its bones (1 or -1; checked on screen: +1, the palm)."));
static TAutoConsoleVariable<float> CVarZSGripRightPalm(TEXT("zs.Grip.RightPalm"), -1.f,
	TEXT("Which side of the right hand is its palm, from its bones (1 or -1; checked on screen: -1, the hands being mirror images)."));
static TAutoConsoleVariable<float> CVarZSGripPad(TEXT("zs.Grip.Pad"), 0.085f,
	TEXT("Third-person hands: a finger's half-thickness, as a share of the hand's length (the fingers stop this far off the gun)."));
static TAutoConsoleVariable<float> CVarZSGripLoose(TEXT("zs.Grip.Loose"), 65.f,   // (30 to 48, 20 Dec: a review saw the support hand cupped under the fore-end with its fingers splayed; 65 later that day: the Thompson's left fingers still open under the fore-end, 48 and 65 compared)
	TEXT("Third-person hands: how far (degrees per joint) a finger bends when it never meets the gun."));
static TAutoConsoleVariable<float> CVarZSGripOffTrigger(TEXT("zs.Grip.OffTrigger"), 10.f,
	TEXT("Right index finger off the trigger (laid along the receiver, above the guard): bend of each of its joints, degrees (4 read as a stiff pointing finger; 16 lost it in the fist)."));
static TAutoConsoleVariable<float> CVarZSGripElbowDown(TEXT("zs.Grip.ElbowDown"), 0.9f,
	TEXT("Gun-holding arms: how far the firing elbow is drawn down under the shoulder-to-hand line (at zs.Grip.ElbowAngle) (0 = where the clip had it, 1 = hanging)."));
static TAutoConsoleVariable<float> CVarZSGripElbowDownL(TEXT("zs.Grip.ElbowDownL"), 0.8f,
	TEXT("The same for the support elbow (under the fore-end)."));
static TAutoConsoleVariable<float> CVarZSGripElbowAngle(TEXT("zs.Grip.ElbowAngle"), 18.f,
	TEXT("Gun-holding arms: the firing elbow's angle out from straight down, degrees (0 = hanging plumb at the ribs, 45 = the modern rifle stance, 90 = out level with the shoulder). 18 since 20 Dec (35 and 25 tried side by side: the owner wants the elbow in near the hip)."));
static TAutoConsoleVariable<float> CVarZSGripElbowAngleL(TEXT("zs.Grip.ElbowAngleL"), 20.f,
	TEXT("The same for the support elbow (low under the fore-end)."));
static TAutoConsoleVariable<float> CVarZSGripElbowAngleLow(TEXT("zs.Grip.ElbowAngleLow"), 10.f,
	TEXT("Gun-holding arms: the elbows' angle out from straight down when the hand is low (the gun at the ready or at the hip, 40 cm or more under the shoulder): near the side. Blends to zs.Grip.ElbowAngle as the gun comes up to the shoulder."));
static TAutoConsoleVariable<FString> CVarZSGripPoleL(TEXT("zs.Grip.PoleL"), TEXT("0.45 0.55 0.7"),
	TEXT("Round 6: with the hand low (the gun at rest, at the hip), which way the support elbow folds: back, out to its own side, down (empty = as before: down only, which let it fold across his chest)."));
static TAutoConsoleVariable<FString> CVarZSGripPoleR(TEXT("zs.Grip.PoleR"), TEXT("0.5 0.3 0.9"),
	TEXT("Round 6: as zs.Grip.PoleL, the firing elbow."));
static TAutoConsoleVariable<float> CVarZSGripLeftElbowOut(TEXT("zs.Grip.LeftElbowOut"), 0.8f,
	TEXT("Round 6: how far the support elbow goes out to its own side while the gun is at the hip or under the arm (times the stance row's elbow number). 0 = it hangs under the arm, the forearm across the top of the gun."));
static TAutoConsoleVariable<float> CVarZSGripElbowBack(TEXT("zs.Grip.ElbowBack"), 1.f,
	TEXT("Round 6, gun-holding arms: how hard the firing elbow is drawn back behind the ribs when the gun is at the hip or under the arm (the stance rows of zs.Hold.R6.<Gun> say when; 0 = it hangs as before)."));
static TAutoConsoleVariable<float> CVarZSGripElbowIn(TEXT("zs.Grip.ElbowIn"), 0.f,
	TEXT("Gun-holding arms: the hanging elbow's pull in toward the chest, as a share of the upper arm's length."));
static TAutoConsoleVariable<float> CVarZSGripShoulderDrop(TEXT("zs.Grip.ShoulderDrop"), 20.f,
	TEXT("Gun-holding arms: the collarbones turned this many degrees down before the arms reach for the gun (the shoulders relaxed, not shrugged). 20 since 20 Dec: at 8 and 14 the aimed shoulder still rode up against the helmet."));
static TAutoConsoleVariable<float> CVarZSGripShoulderDropAim(TEXT("zs.Grip.ShoulderDropAim"), 10.f,
	TEXT("Gun-holding arms: the firing shoulder's drop once the gun is up at the cheek (degrees; zs.Grip.ShoulderDrop with it at the hip). Less, so the shoulder stays under the butt: at the full drop the stock floated over a sunken shoulder (a review of the B pictures, 20 Dec). 20, 14, 10 and 6 compared on the BAR, G41 and Garand: 10 - lower and the shrug of before comes back."));
static TAutoConsoleVariable<float> CVarZSGripLeftShoulderReach(TEXT("zs.Grip.LeftShoulderReach"), 22.f,
	TEXT("Gun-holding arms: when the support hand is still short of its hold after sliding back (zs.Grip.LeftSlide), the left shoulder comes forward toward it by up to this many degrees of the collarbone (0 = off, as it was)."));
static TAutoConsoleVariable<int32> CVarZSGripReachLog(TEXT("zs.Grip.ReachLog"), 0,
	TEXT("Dev: 1 = log (twice a second at most) when the player's shooting hand ends more than 1.5 cm short of the gun's grip, with his stance and move."));
static TAutoConsoleVariable<float> CVarZSGripStretch(TEXT("zs.Grip.Stretch"), 1.f,
	TEXT("Gun-holding arms: how far an arm may stretch (1 = not at all, 1.05 = 5 per cent) when the gun's grip is just out of its reach, so the hand stays on it instead of stopping short."));
static TAutoConsoleVariable<int32> CVarZSGripTriggerHook(TEXT("zs.Grip.TriggerHook"), 1,
	TEXT("Third-person right index on the trigger: 1 = hooked forward into the guard by zs.Grip.TriggerBend; 0 = wrapped round the grip with the other fingers, a little looser (zs.Grip.TriggerReach) - it went into the fist above the guard."));
static TAutoConsoleVariable<int32> CVarZSGripFit(TEXT("zs.Grip.Fit"), 1,
	TEXT("Round 6: 1 = on a gun whose grip and handguard are known as they are (rounded boxes), each finger closes as one: its three joints bend together, as a hand's do, to the pose that lies best on the surface; 0 = joint by joint, each until it would touch."));
static TAutoConsoleVariable<FString> CVarZSGripTriggerBend(TEXT("zs.Grip.TriggerBend"), TEXT("18 42 22"),
	TEXT("Third-person right index on the trigger: the bend (degrees from straight) at its knuckle, middle and last joint - reaching forward into the guard, the pad on the trigger."));
static TAutoConsoleVariable<float> CVarZSGripElbowFollow(TEXT("zs.Grip.ElbowFollow"), 0.f,   // (0.4 to 0, 20 Dec: it lifted the firing elbow out level with the shoulder - the owner's "elbow in the sky")
	TEXT("Third person, hands on the gun: how far the right elbow is drawn toward where a straight wrist would put it, the left half as far (0 = where the clip had it, nudged down; 1 = all the way; past 0.5 the arm comes over the face)."));
static TAutoConsoleVariable<float> CVarZSGripWristTwist(TEXT("zs.Grip.WristTwist"), 0.5f,
	TEXT("Third person, hands on the gun: the share of each hand's turn round its forearm that the forearm takes along its length, so the glove's cuff does not wring into stretched polygons (0 = all at the wrist, as it was)."));
static TAutoConsoleVariable<float> CVarZSGripTriggerReach(TEXT("zs.Grip.TriggerReach"), 2.2f,
	TEXT("Right index finger on the trigger: how far out from the grip's surface it curls (cm), round the trigger blade."));
static TAutoConsoleVariable<float> CVarZSGripThumbSplay(TEXT("zs.Grip.ThumbSplay"), 45.f,
	TEXT("Third-person grip: a thumb resting more than this many degrees out from the line of the hand is laid in to it first (90 = never)."));
static TAutoConsoleVariable<int32> CVarZSKeepProportions(TEXT("zs.Anim.KeepProportions"), 1,
	TEXT("Bodies keep their own bone lengths when they play another skeleton's clips (only the root and the pelvis' height come from the clip). 0 = the clip's lengths (the old squeezed look). Read when a body first loads its clips."));
static TAutoConsoleVariable<int32> CVarZSFootIK(TEXT("zs.Anim.FootIK"), 1,
	TEXT("SEAL mission: 1 = each foot is put on the ground under it (slopes, stairs, rubble) and the hips come down for the lower one; 0 = the clips' feet as they are."));
static TAutoConsoleVariable<float> CVarZSFootLie(TEXT("zs.Anim.FootLie"), 1.f,
	TEXT("SEAL mission: how far a planted foot tilts to lie flat on sloping ground (0 = level soles on every slope, as before round 6)."));
static TAutoConsoleVariable<int32> CVarZSCloseLOD(TEXT("zs.Raid.CloseLOD"), 1,
	TEXT("The player's own body is always drawn at its full detail (LOD 0). 0 = the engine picks by distance."));

void ZSBodyProportions::Keep(USkeleton* Skel)
{
	if (!Skel || CVarZSKeepProportions.GetValueOnGameThread() == 0)
	{
		return;
	}
	static TSet<FObjectKey> Done;
	if (Done.Contains(FObjectKey(Skel)))
	{
		return;
	}
	Done.Add(FObjectKey(Skel));
	const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
	int32 Changed = 0;
	for (int32 i = 0; i < Ref.GetRawBoneNum(); ++i)
	{
		const FString Name = Ref.GetBoneName(i).ToString();
		EBoneTranslationRetargetingMode::Type Want = EBoneTranslationRetargetingMode::Skeleton;
		if (i == 0 || Name.StartsWith(TEXT("ik_")))
		{
			Want = EBoneTranslationRetargetingMode::Animation;          // (the root's motion; the IK targets follow the clip)
		}
		else if (Name == TEXT("pelvis"))
		{
			Want = EBoneTranslationRetargetingMode::AnimationScaled;    // (the hips' rise and fall, scaled to this body's legs)
		}
		if (Skel->GetBoneTranslationRetargetingMode(i) != Want)
		{
			Skel->SetBoneTranslationRetargetingMode(i, Want);
			++Changed;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Body proportions: %s keeps its own bone lengths (%d of %d bones changed)."), *Skel->GetName(), Changed, Ref.GetRawBoneNum());
}

static TAutoConsoleVariable<int32> CVarZSDeathClip(TEXT("zs.Anim.DeathClip"), -1,
	TEXT("Tests: play this death clip (0-24, the table in ZSPlayerBodyAnimInstance.cpp) for every death; -1 = pick by where the round came from."));
static TAutoConsoleVariable<float> CVarZSSprintUpright(TEXT("zs.Anim.SprintUpright"), 14.f,
	TEXT("Degrees the spine is brought back up while sprinting (the rifle set's sprint bends him nearly flat over the gun: from behind it read as crawling). 0 = the clip as it is."));
static TAutoConsoleVariable<float> CVarZSHitKick(TEXT("zs.Anim.HitKick"), 1.f,
	TEXT("How hard each round knocks a soldier's upper body the way it was going before he springs back (1 = about 8 degrees for a rifle round; 0 = only the hit clip)."));
static TAutoConsoleVariable<float> CVarZSGripThumb(TEXT("zs.Grip.Thumb"), 1.f,
	TEXT("Third-person hands: 1 = the thumbs close onto the gun too, 0 = they keep the hand's own pose."));

namespace
{
	const TCHAR* RiflePath = TEXT("/Game/RifleAnimsetPro/Animations/");
	const TCHAR* RifleSkeleton = TEXT("/Game/RifleAnimsetPro/UE4_Mannequin/Mesh/UE4_Mannequin_Skeleton.UE4_Mannequin_Skeleton");

	UAnimSequence* LoadRifle(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("%s%s.%s"), RiflePath, Name, *FPaths::GetBaseFilename(Name));
		return LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}

	/** Death clips (UE4-mannequin bones, like the rifle set). Fall: 0 backward, 1 forward, 2 to his left, 3 to his right,
	 *  4 down where he stands. */
	// Fall: 0 back (shot from the front), 1 forward (from behind), 2 to his left, 3 to his right, 4 a head shot.
	// Limp: the share of the clip after which the body goes limp (1 = the clip lays him down itself; the collapses made in
	// Blender only buckle the knees and fold him, and the ragdoll takes the rest of the way down).
	struct FZSDeathClip { const TCHAR* Path; uint8 Fall; float Limp = 1.f; };
	const FZSDeathClip DeathTable[] = {
		{ TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Death_3.Rifle_Death_3"), 0 },
		{ TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Death_L.Rifle_Death_L"), 2 },
		{ TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Death_R.Rifle_Death_R"), 3 },
		{ TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_1.Death_1"), 4 },
		{ TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Death_2.Death_2"), 0 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_01.AS_UE4_IP_DieFallBack_01"), 0 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_02.AS_UE4_IP_DieFallBack_02"), 0 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallForward_01.AS_UE4_IP_DieFallForward_01"), 1 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallLeft_01.AS_UE4_IP_DieFallLeft_01"), 2 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallLeft_02.AS_UE4_IP_DieFallLeft_02"), 2 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallLeft_03.AS_UE4_IP_DieFallLeft_03"), 2 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallRight_01.AS_UE4_IP_DieFallRight_01"), 3 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallRight_02.AS_UE4_IP_DieFallRight_02"), 3 },
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallRight_03.AS_UE4_IP_DieFallRight_03"), 3 },
		// The collapses (Tools/Blender/make_deaths.py, imported by Tools/Import/import_deaths.py): knees give, hips drop, the head goes - the way most men shot in
		// the head or the chest really fall, and CoD's most common death. Listed under every way they suit.
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_CrumpleFwd.A_ZS_Death_CrumpleFwd"), 4, 0.72f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_CrumpleFwd.A_ZS_Death_CrumpleFwd"), 1, 0.72f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_CrumpleFwd.A_ZS_Death_CrumpleFwd"), 0, 0.72f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_CrumpleBack.A_ZS_Death_CrumpleBack"), 4, 0.70f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_CrumpleBack.A_ZS_Death_CrumpleBack"), 0, 0.70f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_TwistLeft.A_ZS_Death_TwistLeft"), 4, 0.70f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_TwistLeft.A_ZS_Death_TwistLeft"), 2, 0.70f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_TwistRight.A_ZS_Death_TwistRight"), 4, 0.70f },
		{ TEXT("/Game/ZS_Imported/Animations/Deaths/A_ZS_Death_TwistRight.A_ZS_Death_TwistRight"), 3, 0.70f },
		// (A head shot also takes the falls straight back: it was one clip for every head shot.)
		{ TEXT("/Game/Mocap_Zombie/Animation/UE4/InPlace/HitReactions/AS_UE4_IP_DieFallBack_02.AS_UE4_IP_DieFallBack_02"), 4 },
		{ TEXT("/Game/RifleAnimsetPro/Animations/InPlace/Rifle_Death_3.Rifle_Death_3"), 4 },
	};
	// The last few clips played, across every body: the next death picks another while it can.
	TArray<FName> RecentDeaths;

	// Stride per loop cycle (cm) the clips were authored at: playback is locked to the real ground speed so feet don't slide.
	constexpr float WalkStride = 165.f;
	constexpr float RunStride = 245.f;
	constexpr float SprintStride = 390.f;
	constexpr float CrouchStride = 125.f;
}

void UZSPlayerBodyAnimInstance::NativeInitializeAnimation()
{
	Super::NativeInitializeAnimation();
	if (USkeletalMeshComponent* Owner = GetSkelMeshComponent(); Owner && Owner->GetSkeletalMeshAsset())
	{
		// (Only for the SEAL mission and its front end: the zombie modes keep the bodies the way they were tuned.)
		const UWorld* World = Owner->GetWorld();
		const AGameModeBase* Mode = World ? World->GetAuthGameMode() : nullptr;
		const bool bSeal = Mode && (Mode->IsA<AZSGameMode_Raid>() || Mode->IsA<AZSFrontEndGameMode>());
		bSealWorld = bSeal;
		if (bSeal)
		{
			ZSBodyProportions::Keep(Owner->GetSkeletalMeshAsset()->GetSkeleton());
		}
		const APawn* Pawn = Cast<APawn>(Owner->GetOwner());
		if (bSeal && CVarZSCloseLOD.GetValueOnGameThread() != 0 && Pawn && Pawn->IsPlayerControlled())
		{
			Owner->SetForcedLOD(1);   // (1 = LOD 0: his own body, a metre from the camera, at its full detail)
		}
	}
	LoadClips();
	// Round 4: the rolls' own root travel is the mission's roll (zs.Roll.UseClip): the capsule goes as the clip's root
	// goes, so the hands and feet stay put on the ground through it.
	if (bSealWorld)
	{
		const USkeletalMeshComponent* M = GetSkelMeshComponent();
		const ACharacter* RollChar = M ? Cast<ACharacter>(M->GetOwner()) : nullptr;
		UZSMovementComponent* ZM = RollChar ? Cast<UZSMovementComponent>(RollChar->GetCharacterMovement()) : nullptr;
		for (int32 i = 0; ZM && i < 4; ++i)
		{
			const int32 Idx = static_cast<int32>(EAction::RollF) + i;
			const UAnimSequence* Clip = ActionClips.IsValidIndex(Idx) ? ActionClips[Idx].Get() : nullptr;
			TArray<float> Share = RootTravel(Clip, 41);
			const float Total = Share.Num() ? Share.Last() : 0.f;
			if (Total > 40.f)
			{
				for (float& S : Share) { S /= Total; }
				ZM->SetRollProfile(i, Share);
			}
			if (Clip)
			{
				UE_LOG(LogZS, Log, TEXT("Roll clip %s: %.2f s, the root covers %.0f cm (half of it by %.0f%% of the time)."), *Clip->GetName(), Clip->GetPlayLength(), Total,
					Total > 40.f ? 100.f * float(Share.IndexOfByPredicate([](float S) { return S >= 0.5f; })) / 40.f : -1.f);
			}
		}
	}
	// Every death clip, loaded now rather than at the moment of the kill.
	if (bSealWorld && DeathPreload.IsEmpty())
	{
		for (const FZSDeathClip& D : DeathTable)
		{
			if (UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, D.Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
			{
				DeathPreload.AddUnique(Clip);
				bHaveCollapses |= D.Limp < 1.f;
			}
		}
	}
	// The hand's length in the reference pose (wrist -> middle knuckle), for placing the palm on a grip.
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		const FReferenceSkeleton& Ref = Mesh->GetSkeletalMeshAsset()->GetRefSkeleton();
		auto CSPos = [&Ref](int32 I)
		{
			FTransform X = FTransform::Identity;
			for (; I != INDEX_NONE; I = Ref.GetParentIndex(I))
			{
				X = X * Ref.GetRefBonePose()[I];
			}
			return X.GetLocation();
		};
		const int32 Hand = Ref.FindBoneIndex(TEXT("hand_r"));
		const int32 Knuckle = Ref.FindBoneIndex(TEXT("middle_01_r"));
		if (Hand != INDEX_NONE && Knuckle != INDEX_NONE)
		{
			HandLength = FMath::Clamp(FVector::Dist(CSPos(Hand), CSPos(Knuckle)), 6.f, 16.f);
		}
	}
}

void UZSPlayerBodyAnimInstance::LoadClips()
{
	if (Idle)
	{
		return;
	}
	// The survivors ship their own copies of the UE4 mannequin skeleton: same bone names, so the rifle set plays on them.
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		USkeleton* Mine = Mesh->GetSkeletalMeshAsset()->GetSkeleton();
		USkeleton* Rifle = LoadObject<USkeleton>(nullptr, RifleSkeleton, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (Mine && Rifle && Mine != Rifle && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Rifle)))
		{
			Mine->AddCompatibleSkeleton(Rifle);
		}
	}
	Idle = LoadRifle(TEXT("InPlace/Rifle_Idle"));
	if (!Idle)
	{
		return;
	}
	IdleLowered = LoadRifle(TEXT("InPlace/Rifle_Idle_GunDown"));
	UprightClip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_AtEase.A_ZS_Menu_AtEase"), nullptr, LOAD_NoWarn | LOAD_Quiet);
#if WITH_EDITOR   // (the animation data model is editor-only: a packaged game logs nothing here)
	{
		static bool bLogged = false;
		if (!bLogged)
		{
			bLogged = true;
			const USkeletalMeshComponent* M = GetSkelMeshComponent();
			const IAnimationDataModel* Model = Idle->GetDataModel();
			UE_LOG(LogZS, Log, TEXT("Player body: %s, finger bone %d, idle finger track %d"), M && M->GetSkeletalMeshAsset() ? *M->GetSkeletalMeshAsset()->GetName() : TEXT("?"),
				M ? M->GetBoneIndex(TEXT("index_02_r")) : -2, Model ? (Model->IsValidBoneTrackName(TEXT("index_02_r")) ? 1 : 0) : -1);
		}
	}
#endif
	// Eight directions, clockwise from forward ("45" clips move forward-diagonally, "135" back-diagonally).
	for (const TCHAR* N : { TEXT("InPlace/Rifle_WalkFwdLoop"), TEXT("InPlace/Rifle_StrafeRight45Loop"), TEXT("InPlace/Rifle_StrafeRightLoop"),
		TEXT("InPlace/Rifle_StrafeRight135Loop"), TEXT("InPlace/Rifle_WalkBwdLoop"), TEXT("InPlace/Rifle_StrafeLeft135Loop"),
		TEXT("InPlace/Rifle_StrafeLeftLoop"), TEXT("InPlace/Rifle_StrafeLeft45Loop") })
	{
		Walk.Add(LoadRifle(N));
	}
	for (const TCHAR* N : { TEXT("InPlace/Rifle_RunFwdLoop"), TEXT("InPlace/Rifle_StrafeRun45RightLoop"), TEXT("InPlace/Rifle_StrafeRunRightLoop"),
		TEXT("InPlace/Rifle_StrafeRun135RightLoop"), TEXT("InPlace/Rifle_RunBwdLoop"), TEXT("InPlace/Rifle_StrafeRun135LeftLoop"),
		TEXT("InPlace/Rifle_StrafeRunLeftLoop"), TEXT("InPlace/Rifle_StrafeRun45LeftLoop") })
	{
		Run.Add(LoadRifle(N));
	}
	Sprint = LoadRifle(TEXT("InPlace/Rifle_SprintLoop"));
	CrouchIdle = LoadRifle(TEXT("InPlace/Rifle_CrouchLoop"));
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Crouch_WalkFwd"), TEXT("InPlace/Rifle_Crouch_WalkBwd"), TEXT("InPlace/Rifle_Crouch_WalkLt"), TEXT("InPlace/Rifle_Crouch_WalkRt") })
	{
		CrouchWalk.Add(LoadRifle(N));
	}
	Falling = LoadRifle(TEXT("InPlace/Rifle_FallingLoop"));
	JumpStart = LoadRifle(TEXT("InPlace/Rifle_Jump_Platformer_Start"));
	TurnLeft = LoadRifle(TEXT("InPlace/Rifle_TurnL_90Loop"));
	TurnRight = LoadRifle(TEXT("InPlace/Rifle_TurnR_90Loop"));
	ShootLoop = LoadRifle(TEXT("InPlace/Rifle_ShootLoop_Additive"));   // a full pose despite the name: layered on the upper body
	AimUp = LoadRifle(TEXT("AimOffsets/Aim_U"));
	AimDown = LoadRifle(TEXT("AimOffsets/Aim_D"));
	CrouchAimUp = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CU"));
	CrouchAimDown = LoadRifle(TEXT("AimOffsets/Rifle_Crouch_AimAdditive_CD"));
	ProneIdle = LoadRifle(TEXT("InPlace/Rifle_Prone"));
	ProneFwd = LoadRifle(TEXT("InPlace/Rifle_Prone_WalkFwd"));
	ProneBwd = LoadRifle(TEXT("InPlace/Rifle_Prone_WalkBwd"));
	ProneDown = LoadRifle(TEXT("InPlace/Rifle_Idle2Prone"));
	ProneDownCrouch = LoadRifle(TEXT("InPlace/Rifle_Crouch2Prone"));
	ProneUp = LoadRifle(TEXT("InPlace/Rifle_Prone2Idle"));
	ProneUpCrouch = LoadRifle(TEXT("InPlace/Rifle_Prone2Crouch"));
	ProneAimUp = LoadRifle(TEXT("AimOffsets/Rifle_Prone_AimAdditive_CU"));
	ProneAimDown = LoadRifle(TEXT("AimOffsets/Rifle_Prone_AimAdditive_CD"));
	ProneReload = LoadRifle(TEXT("InPlace/Rifle_Prone_Reload"));
	SlideClip = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/MovementAnimsetPro/Animations/InPlace/Slide.Slide"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	// (The first choice: MovementAnimsetPro's flops right over onto the back, boots at the lens.)
	SlideStart = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/UltimateTraversals/Animations/Version_1_3/InPlace_Version/AnimSeq_Traversal_Movement_Run_n_Slide_Start.AnimSeq_Traversal_Movement_Run_n_Slide_Start"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	SlideLoop = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/UltimateTraversals/Animations/Version_1_3/InPlace_Version/AnimSeq_Traversal_Movement_Run_n_Slide_Loop.AnimSeq_Traversal_Movement_Run_n_Slide_Loop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	KneeSlideStart = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/UltimateTraversals/Animations/Version_1_3/InPlace_Version/AnimSeq_Traversal_Movement_Run_n_KneeSlide_Start.AnimSeq_Traversal_Movement_Run_n_KneeSlide_Start"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	KneeSlideLoop = LoadObject<UAnimSequence>(nullptr, TEXT("/Game/UltimateTraversals/Animations/Version_1_3/InPlace_Version/AnimSeq_Traversal_Movement_Run_n_KneeSlide_Loop.AnimSeq_Traversal_Movement_Run_n_KneeSlide_Loop"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (const USkeletalMeshComponent* Mesh = GetSkelMeshComponent(); Mesh && Mesh->GetSkeletalMeshAsset())
	{
		USkeleton* Mine = Mesh->GetSkeletalMeshAsset()->GetSkeleton();
		for (const UAnimSequence* Clip : { SlideClip.Get(), SlideStart.Get(), SlideLoop.Get(), KneeSlideStart.Get(), KneeSlideLoop.Get() })
		{
			USkeleton* Theirs = Clip ? Clip->GetSkeleton() : nullptr;
			if (Mine && Theirs && Theirs != Mine && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
			{
				Mine->AddCompatibleSkeleton(Theirs);
			}
		}
	}
	// Order matches EAction.
	for (const TCHAR* N : { TEXT("InPlace/Rifle_Reload_2"), TEXT("InPlace/Rifle_Melee_Hard"), TEXT("InPlace/Rifle_Hit_C_1"), TEXT("InPlace/Rifle_Hit_L_1"),
		TEXT("InPlace/Rifle_Hit_R_1"), TEXT("InPlace/EquipRifle"), TEXT("InPlace/Rifle_Vault_1m"), TEXT("InPlace/HolsterRifle"),
		TEXT("InPlace/Rifle_Jump_Platformer_Land"), TEXT("InPlace/Rifle_OpenDoor"), TEXT("InPlace/Rifle_Climb_1m"), TEXT("InPlace/Rifle_Hit_L_2") })
	{
		ActionClips.Add(LoadRifle(N));
	}
	// The dodge rolls (the Dodge Animations pack, on its own copy of the mannequin skeleton): forward over the left
	// shoulder, to either side, and back.
	for (const TCHAR* N : { TEXT("A_Roll_F_L"), TEXT("A_Roll_L"), TEXT("A_Roll_R"), TEXT("A_Roll_B_L") })
	{
		ActionClips.Add(LoadObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("/Game/Dodge_Animations/UE4/Animations/Roll/%s.%s"), N, N), nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	// Round 4: the rifle set's stopping steps - the root-motion copies, whose roots say how far each step still carries
	// him (played in place: the capsule does the travelling). Walking forward, back, left, right, then the sprint's; each
	// with the left foot up, then the right.
	static bool bStopsLogged = false;   // (once a run: every soldier's body loads them)
	if (bSealWorld)
	{
		for (const TCHAR* N : { TEXT("RootMotion/Rifle_WalkFwdStop_LU"), TEXT("RootMotion/Rifle_WalkFwdStop_RU"), TEXT("RootMotion/Rifle_WalkBwdStop_LU"),
			TEXT("RootMotion/Rifle_WalkBwdStop_RU"), TEXT("RootMotion/Rifle_StrafeLeftStop_LU"), TEXT("RootMotion/Rifle_StrafeLeftStop_RU"),
			TEXT("RootMotion/Rifle_StrafeRightStop_LU"), TEXT("RootMotion/Rifle_StrafeRightStop_RU"), TEXT("RootMotion/Rifle_SprintStop_LU"), TEXT("RootMotion/Rifle_SprintStop_RU") })
		{
			UAnimSequence* Clip = LoadRifle(N);
			StopClips.Add(Clip);
			const TArray<float> Travel = RootTravel(Clip, 48);
			TArray<float> Remain;
			for (const float D : Travel)
			{
				Remain.Add(FMath::Max(Travel.Last() - D, 0.f));
			}
			StopRemain.Add(Remain);
			if (Clip && !bStopsLogged)
			{
				UE_LOG(LogZS, Log, TEXT("Stop clip %s: %.2f s, the root covers %.0f cm."), *Clip->GetName(), Clip->GetPlayLength(), Travel.Num() ? Travel.Last() : 0.f);
			}
		}
		bStopsLogged = true;
		// (Round 5, motion-r5: the turn, start, pivot and crouch-strafe clips are loaded by the player's body only, on its
		// first update - LoadMotionClips in NativeUpdateAnimation; the soldiers never use them.)
	}
}

TArray<float> UZSPlayerBodyAnimInstance::RootTravel(const UAnimSequence* Clip, int32 Samples)
{
	TArray<float> Out;
	if (!Clip || Samples < 2 || Clip->GetPlayLength() <= 0.f)
	{
		return Out;
	}
	// (Once per clip: every soldier's body loads the same ones.)
	static TMap<TPair<FObjectKey, int32>, TArray<float>> Cache;
	const TPair<FObjectKey, int32> Key(FObjectKey(Clip), Samples);
	if (const TArray<float>* Found = Cache.Find(Key))
	{
		return *Found;
	}
	const double Len = Clip->GetPlayLength();
	const FVector Start = Clip->ExtractRootTrackTransform(FAnimExtractContext(0.0), nullptr).GetLocation();
	const FVector End = Clip->ExtractRootTrackTransform(FAnimExtractContext(Len), nullptr).GetLocation();
	FVector Way(End.X - Start.X, End.Y - Start.Y, 0.f);
	const float Total = Way.Size();
	Way = Total > 1.f ? Way / Total : FVector::ZeroVector;
	// (Along the clip's overall way, never going back: a shuffle the other way at the start would run him backwards.)
	float Best = 0.f;
	for (int32 i = 0; i < Samples; ++i)
	{
		const FVector P = Clip->ExtractRootTrackTransform(FAnimExtractContext(Len * i / (Samples - 1)), nullptr).GetLocation();
		Best = FMath::Max(Best, static_cast<float>(FVector::DotProduct(P - Start, Way)));
		Out.Add(Best);
	}
	Cache.Add(Key, Out);
	return Out;
}

void UZSPlayerBodyAnimInstance::AddHitKick(const FVector& ShotDirWorld, float Strength)
{
	const float Scale = FMath::Clamp(CVarZSHitKick.GetValueOnGameThread(), 0.f, 4.f) * Strength;
	const USkeletalMeshComponent* M = GetSkelMeshComponent();
	const FVector D = FVector(ShotDirWorld.X, ShotDirWorld.Y, 0.f).GetSafeNormal();
	if (!M || Scale <= 0.f || D.IsNearlyZero())
	{
		return;
	}
	// About up x the round's way: a turn that carries his head and shoulders the way the round was going (a round from
	// the front rocks him back, one from his left throws him to the right), in the mesh's own space.
	const FVector AxisW = FVector::CrossProduct(FVector::UpVector, D).GetSafeNormal();
	const FVector Axis = M->GetComponentTransform().InverseTransformVectorNoScale(AxisW);
	// (A twist as well - the shoulder hit turns away - one way or the other.)
	const FVector Twist = M->GetComponentTransform().InverseTransformVectorNoScale(FVector::UpVector) * FMath::FRandRange(-0.35f, 0.35f);
	KickVel += (Axis + Twist) * 250.f * Scale;
	// (Capped: off screen the spring does not run, and a dozen hits there came back as one lurch to the clamp.)
	KickVel = KickVel.GetClampedToMaxSize(500.f);
}

void UZSPlayerBodyAnimInstance::PlayAction(EAction InAction, float Duration)
{
	const int32 Index = static_cast<int32>(InAction);
	if (!ActionClips.IsValidIndex(Index) || !ActionClips[Index])
	{
		return;
	}
	const UAnimSequence* Clip = ActionClips[Index];
	if (Action.Clip != Index)
	{
		Action.Weight = FMath::Min(Action.Weight, 0.4f);
	}
	Action.Clip = Index;
	Action.Time = 0.f;
	Action.Rate = Duration > 0.f ? Clip->GetPlayLength() / Duration : 1.f;
	Action.bEnding = false;
	Action.bFullBody = InAction == EAction::Vault || InAction == EAction::Land || InAction == EAction::Climb || IsRoll(InAction);
	if (IsRoll(InAction))
	{
		// (Another pack's copy of the mannequin skeleton: same bone names, so it plays on this body.)
		const USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
		USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
		USkeleton* Theirs = Clip->GetSkeleton();
		if (Mine && Theirs && Theirs != Mine && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
		{
			Mine->AddCompatibleSkeleton(Theirs);
		}
	}
}

float UZSPlayerBodyAnimInstance::PlayDeath(const FVector& ShotDirLocal, bool bHead)
{
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	// He goes the way the round was travelling: shot from the front he falls back, from his left he falls to his right.
	const FVector D = ShotDirLocal.GetSafeNormal2D();
	const uint8 Want = bHead ? 4 : (FMath::Abs(D.X) >= FMath::Abs(D.Y) ? (D.X < 0.f ? 0 : 1) : (D.Y > 0.f ? 3 : 2));
	constexpr int32 Num = UE_ARRAY_COUNT(DeathTable);
	TArray<int32> Pick;
	const int32 Forced = CVarZSDeathClip.GetValueOnGameThread();
	if (Forced >= 0 && Forced < Num)
	{
		Pick.Add(Forced);
	}
	else
	{
		for (int32 i = 0; i < Num; ++i) { if (DeathTable[i].Fall == Want) { Pick.Add(i); } }
		for (int32 i = 0; i < Num && Pick.IsEmpty(); ++i) { if (DeathTable[i].Fall == 0) { Pick.Add(i); } }
	}
	// (Not the same fall twice running: clips played in the last few deaths go to the back of the queue.)
	// (A man down on one knee or ducked behind cover takes a collapse, started from its own crouch - a standing clip
	// stood him up half a metre before he fell.)
	// (Not with the ragdoll hand-off turned off, zs.Raid.DeathSettle 0: a collapse only buckles him, and would freeze
	// him half folded.)
	static IConsoleVariable* SettleVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.DeathSettle"));
	const bool bCanCollapse = bHaveCollapses && !(SettleVar && SettleVar->GetInt() <= 0);
	if (!bCanCollapse && Forced < 0)
	{
		Pick = Pick.FilterByPredicate([](int32 i) { return DeathTable[i].Limp >= 1.f; });
		for (int32 i = 0; i < Num && Pick.IsEmpty(); ++i) { if (DeathTable[i].Fall == 0 && DeathTable[i].Limp >= 1.f) { Pick.Add(i); } }
	}
	const bool bLow = CrouchAlpha > 0.5f && Forced < 0 && bCanCollapse;
	if (bLow)
	{
		TArray<int32> Low = Pick.FilterByPredicate([](int32 i) { return DeathTable[i].Limp < 1.f; });
		if (Low.IsEmpty())
		{
			for (int32 i = 0; i < Num; ++i) { if (DeathTable[i].Limp < 1.f) { Low.AddUnique(i); } }
		}
		Pick = Low;
	}
	TArray<int32> Fresh = Pick.FilterByPredicate([](int32 i) { return !RecentDeaths.Contains(FName(DeathTable[i].Path)); });
	while (!Pick.IsEmpty())
	{
		TArray<int32>& From = Fresh.IsEmpty() ? Pick : Fresh;
		const int32 K = From[FMath::RandRange(0, From.Num() - 1)];
		Pick.Remove(K);
		Fresh.Remove(K);
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, DeathTable[K].Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Clip || Clip->GetPlayLength() <= 0.f)
		{
			continue;
		}
		// (Each pack ships its own copy of the mannequin skeleton: same bone names, so the clip plays on this body.)
		USkeleton* Theirs = Clip->GetSkeleton();
		if (Mine && Theirs && Theirs != Mine && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
		{
			Mine->AddCompatibleSkeleton(Theirs);
		}
		DeathClip = Clip;
		bDeathCollapse = DeathTable[K].Limp < 1.f;
		// (From low, the collapse starts a third of the way in - already folding - and blends in over a quarter second.)
		const float Start = bLow && bDeathCollapse ? 0.35f : 0.f;
		DeathTime = Clip->GetPlayLength() * Start;
		DeathBlend = bLow ? 0.25f : 0.08f;
		DeathRate = FMath::FRandRange(0.95f, 1.08f);
		DeathW = 0.f;
		Action = FActionState();
		RecentDeaths.Remove(FName(DeathTable[K].Path));
		RecentDeaths.Add(FName(DeathTable[K].Path));
		while (RecentDeaths.Num() > 4)
		{
			RecentDeaths.RemoveAt(0);
		}
		const float Limp = DeathTable[K].Limp < 1.f ? FMath::Clamp(DeathTable[K].Limp + FMath::FRandRange(-0.08f, 0.08f), 0.45f, 0.95f) : 1.f;
		UE_LOG(LogZS, Log, TEXT("Death clip %d %s (fall %d, limp at %.0f%%)"), K, *Clip->GetName(), Want, Limp * 100.f);
		// (The collapses go limp part-way: return that moment plus the caller's own 0.1 s margin.)
		return Limp < 1.f ? Clip->GetPlayLength() * FMath::Max(Limp - Start, 0.15f) / DeathRate + 0.1f : Clip->GetPlayLength() / DeathRate;
	}
	return 0.f;
}

float UZSPlayerBodyAnimInstance::PlayDeathClip(UAnimSequence* Clip, float BlendIn, float Rate)
{
	if (!Clip || Clip->GetPlayLength() <= 0.f)
	{
		return 0.f;
	}
	// (Each pack ships its own copy of the mannequin skeleton: same bone names, so the clip plays on this body.)
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	USkeleton* Mine = Mesh && Mesh->GetSkeletalMeshAsset() ? Mesh->GetSkeletalMeshAsset()->GetSkeleton() : nullptr;
	USkeleton* Theirs = Clip->GetSkeleton();
	if (Mine && Theirs && Theirs != Mine && !Mine->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
	{
		Mine->AddCompatibleSkeleton(Theirs);
	}
	DeathClip = Clip;
	bDeathCollapse = true;
	DeathTime = 0.f;
	DeathBlend = FMath::Max(BlendIn, 0.02f);
	DeathRate = FMath::Clamp(Rate, 0.5f, 2.f);
	DeathW = 0.f;
	Action = FActionState();
	return Clip->GetPlayLength() / DeathRate;
}

void UZSPlayerBodyAnimInstance::ClearDeath()
{
	DeathClip = nullptr;
	DeathTime = 0.f;
	DeathW = 0.f;
}

void UZSPlayerBodyAnimInstance::UpdateFeet(float Dt)
{
	float WantL = 0.f, WantR = 0.f;
	FVector LieL = FVector::UpVector, LieR = FVector::UpVector;
	USkeletalMeshComponent* Mesh = GetSkelMeshComponent();
	const ACharacter* Char = Mesh ? Cast<ACharacter>(Mesh->GetOwner()) : nullptr;
	const UCharacterMovementComponent* Move = Char ? Char->GetCharacterMovement() : nullptr;
	bool bFilmLow = false;
	// (On his feet, on the ground, seen and near: not falling, dying, riding, or in a ragdoll.)
	bool bOn = bSealWorld && CVarZSFootIK.GetValueOnGameThread() != 0 && Char && Move && Move->IsMovingOnGround() && !DeathClip && !PoseClip
		&& !Mesh->IsAnySimulatingPhysics() && Mesh->WasRecentlyRendered(0.3f) && Char->GetCapsuleComponent();
	if (bOn)
	{
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			bOn = FVector::DistSquared(Cam->GetCameraLocation(), Char->GetActorLocation()) < FMath::Square(4500.f);
		}
	}
	if (bOn)
	{
		// The floor the clips stand on is the capsule's bottom; each foot goes to the ground under it instead.
		// (Round 5: the player's body eased over a step stands that far off the capsule - zs.Move.StepSmooth.)
		const UZSMovementComponent* ZSMove = Cast<UZSMovementComponent>(Move);
		const float Base = Char->GetActorLocation().Z - Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + (ZSMove ? ZSMove->GetStepSmoothZ() : 0.f);
		const float Scale = FMath::Max(Mesh->GetComponentScale().Z, 0.1f);
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSFootIK), false, Char);
		const FCollisionObjectQueryParams Obj(ECC_WorldStatic);
		const FTransform MeshXf = Mesh->GetComponentTransform();
		auto Probe = [&](const TCHAR* Bone, float& Out, FVector& Lie)
		{
			if (Mesh->GetBoneIndex(Bone) == INDEX_NONE)
			{
				return;
			}
			const FVector F = Mesh->GetBoneLocation(Bone), Toe = Mesh->GetBoneLocation(Bone[5] == TEXT('l') ? TEXT("ball_l") : TEXT("ball_r"));
			FHitResult Hit, Fore;
			if (GetWorld()->LineTraceSingleByObjectType(Hit, FVector(F.X, F.Y, Base + 45.f), FVector(F.X, F.Y, Base - 50.f), Obj, Q) && !Hit.bStartPenetrating
				&& !(Hit.GetComponent() && Hit.GetComponent()->CanCharacterStepUpOn == ECB_No))   // (a sack or a table by his knee is not the floor)
			{
				Out = FMath::Clamp(Hit.ImpactPoint.Z - Base, -40.f, 35.f) / Scale;
				// (Ground, not the edge of a rock or a wall: up to about 32 degrees the sole lies on it, past that it stays as it is.)
				if (Hit.ImpactNormal.Z > 0.85f) { Lie = MeshXf.InverseTransformVectorNoScale(Hit.ImpactNormal).GetSafeNormal(); }
				// (A kerb or a stair under the toes and the road under the heel: he stands on the kerb, he is not up to his ankle in it. Standing or slow; a runner's foot finds it by itself.)
				if (Move->Velocity.SizeSquared2D() < FMath::Square(150.f) && Toe.Z < Base + 18.f && GetWorld()->LineTraceSingleByObjectType(Fore, FVector(Toe.X, Toe.Y, Base + 30.f), FVector(Toe.X, Toe.Y, Base - 50.f), Obj, Q) && !Fore.bStartPenetrating
					&& Fore.ImpactNormal.Z > 0.95f && Hit.ImpactNormal.Z > 0.95f && Fore.ImpactPoint.Z > Hit.ImpactPoint.Z + 6.f && Fore.ImpactPoint.Z < Hit.ImpactPoint.Z + 24.f && !(Fore.GetComponent() && Fore.GetComponent()->CanCharacterStepUpOn == ECB_No))
				{
					Out = FMath::Clamp(Fore.ImpactPoint.Z - Base, -40.f, 35.f) / Scale;
				}
			}
		};
		Probe(TEXT("foot_l"), WantL, LieL);
		Probe(TEXT("foot_r"), WantR, LieR);
		// (A filmed move was filmed on one man's legs: on shorter ones his knee hung in the air. Down till something of him is on the ground.)
		if (IsPlayingOnce() && Move->Velocity.SizeSquared2D() < 900.f)
		{
			const float Least = static_cast<float>(FMath::Min3(FMath::Min(Mesh->GetBoneLocation(TEXT("ball_l")).Z, Mesh->GetBoneLocation(TEXT("ball_r")).Z) - 3.0, FMath::Min(Mesh->GetBoneLocation(TEXT("calf_l")).Z, Mesh->GetBoneLocation(TEXT("calf_r")).Z) - 9.0, Mesh->GetBoneLocation(TEXT("pelvis")).Z - 16.0)) - Base;
			bFilmLow = true;
			FilmDrop = FMath::Clamp(FilmDrop - FMath::Clamp(Least - 1.f, -6.f, 6.f) * FMath::Min(1.f, Dt * 6.f), -12.f, 0.f);
		}
	}
	if (!bFilmLow) { FilmDrop = FMath::FInterpTo(FilmDrop, 0.f, Dt, 6.f); }
	// (Quicker the faster he goes: on a slope a running foot was up to seven centimetres in the ground, a step behind it.)
	const float Keep = 14.f + 22.f * (Move ? FMath::Clamp((static_cast<float>(Move->Velocity.Size2D()) - 120.f) / 200.f, 0.f, 1.f) : 0.f);
	FootOffL = FMath::FInterpTo(FootOffL, WantL, Dt, Keep);
	FootOffR = FMath::FInterpTo(FootOffR, WantR, Dt, Keep);
	GroundOffL = FMath::VInterpTo(GroundOffL, LieL, Dt, 11.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	GroundOffR = FMath::VInterpTo(GroundOffR, LieR, Dt, 11.f).GetSafeNormal(UE_SMALL_NUMBER, FVector::UpVector);
	// (The hips come down only as far as the lower foot needs, never up: a foot on a step bends its own knee.)
	// (Down on a knee there is no room for that: with one foot well up the bank the hips sit between the two, or the back
	// leg folds up behind him.)
	const float Low = FMath::Max(FMath::Min3(WantL, WantR, 0.f), -30.f), Lift = FMath::Max(FMath::Max(WantL, WantR) - 6.f, 0.f);
	PelvisOff = FMath::FInterpTo(PelvisOff, FMath::Min(Low + Lift * 0.8f * CrouchAlpha, 22.f) + FilmDrop, Dt, 10.f);
}

float UZSPlayerBodyAnimInstance::GetLeftHandFree() const
{
	return Action.Clip == static_cast<int32>(EAction::Interact) ? Action.Weight : 0.f;
}

bool UZSPlayerBodyAnimInstance::IsPlayingAction(EAction InAction) const
{
	return Action.Clip == static_cast<int32>(InAction) && !Action.bEnding;
}

void UZSPlayerBodyAnimInstance::StopActions()
{
	Action.bEnding = true;
}

void UZSPlayerBodyAnimInstance::UpdateStop(float Dt, const FVector2D& V, float Speed, bool bAir)
{
	// Round 4: the stick let go at a run - the rifle set's own stopping steps, the way he was going (or out of a sprint),
	// by the foot that is up. Distance matched: each frame the clip is at the moment with as much ground left to cover as
	// the braking really leaves, so the feet plant instead of sliding; once he stands, the rest (the settle) plays out.
	const bool bCan = CVarZSStops.GetValueOnGameThread() != 0 && StopClips.Num() == 10 && !bAir && !Input.bSliding && !Input.bMantling
		&& !Input.bInCover && ProneMode == 0 && CrouchAlpha < 0.3f && !DeathClip && !PoseClip && !(Action.Clip != INDEX_NONE && Action.bFullBody);
	if (StopClip == INDEX_NONE && bCan && Input.bNoMoveInput && Speed > 150.f && MoveAlpha > 0.6f)
	{
		int32 Dir = 0;
		if (SprintAlpha > 0.5f && V.X > 0.7f * Speed) { Dir = 4; }
		else if (FMath::Abs(V.X) >= FMath::Abs(V.Y)) { Dir = V.X >= 0.f ? 0 : 1; }
		else { Dir = V.Y < 0.f ? 2 : 3; }   // (Y is to his right: a step left has Y below 0)
		const bool bLeftUp = (FMath::Frac(StridePhase) < 0.5f) != (CVarZSStopFoot.GetValueOnGameThread() != 0);
		const int32 Index = Dir * 2 + (bLeftUp ? 0 : 1);
		if (StopClips.IsValidIndex(Index) && StopClips[Index])
		{
			StopClip = Index;
			StopT = 0.f;
			bStopEnding = false;
		}
	}
	if (StopClip == INDEX_NONE)
	{
		StopW = 0.f;
		return;
	}
	const UAnimSequence* Clip = StopClips.IsValidIndex(StopClip) ? StopClips[StopClip].Get() : nullptr;
	const float Len = Clip ? Clip->GetPlayLength() : 0.f;
	// Moving off again (or anything that takes the legs): the stop gives way at once.
	const bool bAbort = !bCan || !Input.bNoMoveInput || Len <= 0.f;
	bStopEnding |= bAbort;
	if (!bStopEnding)
	{
		float Want = StopT + Dt;
		const TArray<float>* R = StopRemain.IsValidIndex(StopClip) ? &StopRemain[StopClip] : nullptr;
		if (R && R->Num() > 2 && (*R)[0] > 5.f && Speed > 8.f)
		{
			const float D = FMath::Max(Input.StopDistance, 0.f);
			int32 i = 0;
			while (i < R->Num() - 1 && (*R)[i] > D)
			{
				++i;
			}
			float Frac = static_cast<float>(i);
			if (i > 0)
			{
				const float A0 = (*R)[i - 1], A1 = (*R)[i];
				Frac = (i - 1) + FMath::Clamp((A0 - D) / FMath::Max(A0 - A1, 0.01f), 0.f, 1.f);
			}
			// (Never back, and at most 2.5 times real time getting to the match.)
			Want = FMath::Clamp(Len * Frac / (R->Num() - 1), StopT, StopT + Dt * 2.5f);
		}
		StopT = FMath::Min(Want, Len);
		if (Len - StopT < 0.25f)
		{
			bStopEnding = true;
		}
	}
	else
	{
		StopT = FMath::Min(StopT + Dt, Len);
	}
	const float Out = bAbort ? 0.12f : 0.25f;
	StopW = bStopEnding ? FMath::Max(0.f, StopW - Dt / Out) : FMath::Min(1.f, StopW + Dt / 0.15f);
	if (bStopEnding && StopW <= 0.f)
	{
		StopClip = INDEX_NONE;
		StopT = 0.f;
	}
}

void UZSPlayerBodyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("bodies"));
	Super::NativeUpdateAnimation(DeltaSeconds);
	if (!Idle)
	{
		return;
	}
	const float Dt = FMath::Min(DeltaSeconds, 0.1f);
	IdleTime += Dt;
	if (PoseClip)
	{
		PoseTime = FMath::Fmod(PoseTime + Dt, FMath::Max(0.1f, PoseClip->GetPlayLength()));
	}
	if (LoiterClip)
	{
		// (In at his own pace, out as fast as a startled man moves.)
		LoiterW = FMath::FInterpConstantTo(LoiterW, bLoiterOn ? 1.f : 0.f, Dt, bLoiterOnce ? (bLoiterOn ? LoiterIn : 3.2f) : bLoiterOn ? 1.1f : 2.6f);
		if (bLoiterOnce)
		{
			LoiterTime = FMath::Min(LoiterTime + Dt, LoiterClip->GetPlayLength() - 0.01f);
			bLoiterOn = LoiterTime < LoiterClip->GetPlayLength() - 0.35f;
			if (!bLoiterOn && LoiterW <= 0.f) { bLoiterOnce = false; }
		}
		else
		{
			LoiterTime = FMath::Fmod(LoiterTime + Dt, FMath::Max(0.1f, LoiterClip->GetPlayLength()));
		}
	}
	// While a death clip plays, the hips' speed (the ragdoll takes it over, so a collapse does not stop dead mid-fall).
	if (DeathClip)
	{
		USkeletalMeshComponent* M = GetSkelMeshComponent();
		if (M && !M->IsAnySimulatingPhysics() && DeltaSeconds > 0.f)
		{
			const FName PB = M->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
			const FVector P = M->GetBoneLocation(PB);
			DeathPelvisVelW = DeathPelvisPrevW.IsZero() ? FVector::ZeroVector : (P - DeathPelvisPrevW) / DeltaSeconds;
			DeathPelvisPrevW = P;
		}
	}
	else
	{
		DeathPelvisPrevW = DeathPelvisVelW = FVector::ZeroVector;
	}
	// The hit flinch: a damped spring back to nothing (a little under critical, so a hard hit rocks him once).
	if (!KickRot.IsNearlyZero(0.01f) || !KickVel.IsNearlyZero(0.1f))
	{
		constexpr float K = 230.f, C = 21.f;
		// (Two half steps: at 30 fps a single one over-shot on a heavy hit.)
		for (int32 i = 0; i < 2; ++i)
		{
			const float H = Dt * 0.5f;
			KickVel += (-K * KickRot - C * KickVel) * H;
			KickRot += KickVel * H;
		}
		KickRot = KickRot.GetClampedToMaxSize(24.f);
	}
	else
	{
		KickRot = KickVel = FVector::ZeroVector;
	}
	UpdateFeet(Dt);

	// (Left-handed, the whole pose is mirrored after the clips: a step to the right is the right-handed step to the left.)
	const FVector2D V(Input.LocalVelocity.X, Input.LocalVelocity.Y * (LeftyAlpha > 0.5f ? -1.f : 1.f));
	const float Speed = V.Size();
	const bool bAir = Input.bFalling && !Input.bWallRunning;
	AirAlpha = FMath::FInterpTo(AirAlpha, bAir ? 1.f : 0.f, Dt, bAir ? 6.f : 14.f);
	CrouchAlpha = FMath::FInterpTo(CrouchAlpha, (Input.bCrouched || Input.bSliding || Input.bLowCover) ? 1.f : 0.f, Dt, 9.f);
	// The slide: in fast, out a little slower (he gets his feet back under him).
	const bool bSlideOn = Input.bSliding && (SlideClip || SlideStart) && CVarZSSlidePose.GetValueOnGameThread() > 0.f;
	SlideW = FMath::FInterpConstantTo(SlideW, bSlideOn ? 1.f : 0.f, Dt, bSlideOn ? 7.f : 4.f);
	SlideT = bSlideOn ? SlideT + Dt : (SlideW <= 0.f ? 0.f : SlideT);
	// Prone: down to the ground (from a crouch, its own clip), lying, and up again (to the crouch if still crouched),
	// each going down and getting up played to its end - a man half down goes the rest of the way before he rises.
	{
		const bool bWant = Input.bProne && HasProne();
		const float Rate = FMath::Max(CVarZSProneRate.GetValueOnGameThread(), 0.2f);
		switch (ProneMode)
		{
		case 0:
			if (bWant)
			{
				ProneMode = 1;
				ProneT = 0.f;
				ProneMoveClip = (CrouchAlpha > 0.5f && ProneDownCrouch) ? ProneDownCrouch.Get() : ProneDown.Get();
			}
			break;
		case 1:
			ProneT += Dt * Rate;
			if (!ProneMoveClip || ProneT >= ProneMoveClip->GetPlayLength())
			{
				ProneMode = 2;
				ProneT = 0.f;
			}
			break;
		case 2:
			if (!bWant)
			{
				ProneMode = 3;
				ProneT = 0.f;
				ProneMoveClip = (Input.bCrouched && ProneUpCrouch) ? ProneUpCrouch.Get() : ProneUp.Get();
			}
			break;
		default:
			ProneT += Dt * Rate;
			if (!ProneMoveClip || ProneT >= ProneMoveClip->GetPlayLength())
			{
				ProneMode = 0;   // (its last frame stays on while the prone weight runs out)
			}
			break;
		}
		if (ProneMode == 0 && ProneW < 0.01f)
		{
			ProneMoveClip = nullptr;
		}
		ProneW = FMath::FInterpTo(ProneW, ProneMode != 0 ? 1.f : 0.f, Dt, 14.f);
		LyingW = FMath::FInterpTo(LyingW, ProneMode == 2 ? 1.f - 0.5f * FMath::Clamp(ProneCrawl, 0.f, 1.f) : 0.f, Dt, 4.f);
	}
	SprintAlpha = FMath::FInterpTo(SprintAlpha, (Input.bSprinting || Input.bWallRunning) ? 1.f : 0.f, Dt, 8.f);
	{
		const bool bStill = Speed < 25.f && !bAir && !Input.bSliding && !Input.bMantling && ProneMode == 0;   // (a roll moves him: its speed rules it out)
		StandStillAlpha = FMath::FInterpTo(StandStillAlpha, bStill ? 1.f : 0.f, Dt, bStill ? 3.f : 10.f);
		if (bStill != bWasStill)
		{
			bWasStill = bStill;
			UE_LOG(LogZS, Verbose, TEXT("Body: %s (speed %.0f, crouch %.2f, air %d, prone %d)."), bStill ? TEXT("standing still") : TEXT("moving"), Speed, CrouchAlpha, bAir ? 1 : 0, ProneMode);
		}
	}
	LoweredAlpha = FMath::FInterpTo(LoweredAlpha, Input.bHighCover && Input.AimAlpha < 0.5f ? 1.f : 0.f, Dt, 6.f);
	const float MoveTarget = (Input.bSliding ? 0.f : FMath::GetMappedRangeValueClamped(ProneMode == 2 ? FVector2D(4.f, 30.f) : FVector2D(20.f, 90.f), FVector2D(0.f, 1.f), Speed));
	MoveAlpha = FMath::FInterpTo(MoveAlpha, MoveTarget, Dt, 10.f);
	{
		const FVector2D Stand = ZSParse2(CVarZSUpright.GetValueOnGameThread(), FVector2D(0.9f, 0.5f));
		const bool bUp = Input.bUpright && Speed < 25.f && FMath::Abs(Input.YawRate) < 40.f && !bAir;
		UprightW = FMath::FInterpTo(UprightW, bUp ? FMath::Clamp(FMath::Lerp(Stand.X, Stand.Y, Input.AimAlpha), 0.f, 1.f) : 0.f, Dt, bUp ? 3.5f : 9.f);
	}
	// (Round 4: the run cycle from a lower speed - longer, slower strides at the jog: zs.Anim.RunBand.)
	const FVector2D RunBand = ZSParse2(CVarZSAnimRunBand.GetValueOnGameThread(), FVector2D(130.f, 300.f));
	RunAlpha = FMath::FInterpTo(RunAlpha, FMath::GetMappedRangeValueClamped(FVector2D(RunBand.X, FMath::Max(RunBand.Y, RunBand.X + 10.f)), FVector2D(0.f, 1.f), Speed), Dt, 8.f);

	// Round 4, the weight: the upper body leans into each change of speed - forward setting off, back as he brakes, into
	// a turn - on a soft spring, so a stop settles with a small rock instead of freezing him mid-stride (zs.Move.Lean).
	{
		const float PerK = FMath::Clamp(CVarZSMoveLean.GetValueOnGameThread(), 0.f, 20.f) / 1000.f;
		const FVector2D Max = ZSParse2(CVarZSMoveLeanMax.GetValueOnGameThread(), FVector2D(6.f, 4.f));
		const FVector2D Spring = ZSParse2(CVarZSMoveLeanSpring.GetValueOnGameThread(), FVector2D(1.5f, 0.45f));
		const FVector2D Acc(FMath::Clamp(Input.LocalAccel.X, -4000.f, 4000.f), FMath::Clamp(Input.LocalAccel.Y, -4000.f, 4000.f));
		AccelSmooth += (Acc - AccelSmooth) * FMath::Clamp(Dt * 14.f, 0.f, 1.f);
		const bool bLeanOn = PerK > 0.f && !bAir && !Input.bSliding && !Input.bMantling && !IsRolling() && ProneMode == 0 && !DeathClip && !PoseClip && !Input.bInCover;
		// (Aiming steadies it: the sights stay usable.)
		const float Steady = 1.f - 0.7f * FMath::Clamp(Input.AimAlpha, 0.f, 1.f);
		const FVector2D Target = bLeanOn ? FVector2D(FMath::Clamp(AccelSmooth.X * PerK, -Max.X, Max.X), FMath::Clamp(AccelSmooth.Y * PerK, -Max.Y, Max.Y)) * Steady : FVector2D::ZeroVector;
		const float W = 2.f * PI * FMath::Clamp(Spring.X, 0.2f, 6.f);
		const float Z = FMath::Clamp(Spring.Y, 0.05f, 2.f);
		for (int32 i = 0; i < 2; ++i)
		{
			const float H = Dt * 0.5f;
			MoveLeanVel += (Target - MoveLean) * (W * W * H) - MoveLeanVel * (2.f * Z * W * H);
			MoveLean += MoveLeanVel * H;
		}
		MoveLean = FVector2D(FMath::Clamp(MoveLean.X, -12.f, 12.f), FMath::Clamp(MoveLean.Y, -12.f, 12.f));
	}
	UpdateStop(Dt, V, Speed, bAir);
	// Round 5 (motion-r5, the player only): the start steps and the plant-and-pivot (ZSPlayerBodyMotion.cpp).
	if (Input.bPlayerMotion)
	{
		LoadMotionClips();   // (once: the player's body only)
		UpdateStart(Dt, V, Speed, bAir);
		UpdatePivot(Dt, V, Speed, bAir);
	}
	// Into cover and out of it: a short crossfade from the pose he had (zs.Anim.CoverBlend).
	if (Input.bInCover != bWasInCover)
	{
		bWasInCover = Input.bInCover;
		const float B = CVarZSCoverBlend.GetValueOnGameThread();
		if (B > 0.f)
		{
			RequestPoseBlend(FMath::Min(B, 1.f));
		}
	}

	// Direction: squared cos / sin so the four crouch weights always sum to one; the standing set blends the two nearest
	// of eight clips.
	if (Speed > 20.f)
	{
		const float Angle = FMath::Atan2(V.Y, V.X);
		const float C = FMath::Cos(Angle), S = FMath::Sin(Angle);
		const float Target[4] = { C > 0.f ? C * C : 0.f, C < 0.f ? C * C : 0.f, S < 0.f ? S * S : 0.f, S > 0.f ? S * S : 0.f };
		const float Alpha = FMath::Clamp(Dt * 10.f, 0.f, 1.f);
		for (int32 i = 0; i < 4; ++i)
		{
			DirWeights[i] += (Target[i] - DirWeights[i]) * Alpha;
		}
		float Sector = FMath::RadiansToDegrees(Angle) / 45.f;   // 0 forward, +2 right, -2 left, +-4 back
		Sector = FMath::Fmod(Sector + 8.f, 8.f);
		const int32 I0 = FMath::FloorToInt(Sector) % 8;
		const int32 I1 = (I0 + 1) % 8;
		const float T = Sector - FMath::FloorToFloat(Sector);
		for (int32 i = 0; i < 8 && !WarpOn(); ++i)   // (round 5: the player's legs pick one clip and warp - UpdateDirection)
		{
			const float Want = (i == I0 ? 1.f - T : 0.f) + (i == I1 ? T : 0.f);
			Dir8[i] += (Want - Dir8[i]) * Alpha;
		}
	}
	// Round 5 (motion-r5): the player's orientation warp, the feet planted while the body turns (turn in place), and the
	// legs' yaw off the body that both make - the proxy turns the legs by it and the spine back.
	if (WarpOn())
	{
		UpdateDirection(Dt, V, Speed);
	}
	else
	{
		WarpYaw = 0.f;
	}
	UpdateTurnInPlace(Dt, Speed, bAir);
	LegYaw = Input.bPlayerMotion ? FMath::Clamp(WarpYaw + TurnOffset * MirrorSign(), -110.f, 110.f) : 0.f;
	UpdateMatch(Dt, Speed, bAir);   // (round 9: the soldiers' matched legs - ZSPlayerBodyMatch.cpp)

	// Stepping turn in place when the body swings round while standing still. (Round 5: not for the player while the new
	// turn in place has his feet.)
	const bool bCanTurn = !bAir && CrouchAlpha < 0.5f && Speed < 60.f && FMath::Abs(Input.YawRate) > 35.f && !TurnInPlaceOn();
	TurnAlpha = FMath::FInterpTo(TurnAlpha, bCanTurn ? FMath::Clamp(FMath::Abs(Input.YawRate) / 110.f, 0.f, 1.f) : 0.f, Dt, bCanTurn ? 10.f : 5.f);
	if (FMath::Abs(Input.YawRate) > 35.f)
	{
		TurnSide = Input.YawRate > 0.f ? 1.f : -1.f;
	}
	TurnPhase = FMath::Fmod(TurnPhase + Dt * FMath::Min(FMath::Abs(Input.YawRate) / 90.f, 1.8f), 1000.f);

	// Air: the jump's take-off pose first, then the falling loop; a heavy landing from standing plays the landing.
	if (bAir)
	{
		AirTime += Dt;
	}
	else
	{
		if (bWasAir && AirTime > 0.55f && Speed < 140.f && Action.Clip == INDEX_NONE)
		{
			PlayAction(EAction::Land, 0.5f);
		}
		AirTime = 0.f;
	}
	bWasAir = bAir;
	if (Action.Clip == static_cast<int32>(EAction::Land) && !Action.bEnding && Speed > 160.f)
	{
		Action.bEnding = true;   // moving off: the legs go back to the run
	}
	if (Input.DashCount != LastDashCount)
	{
		// A dodge: the roll the way it went - forward, to a side or back - over about the time the dash carries him.
		LastDashCount = Input.DashCount;
		if (!bAir && !Input.bProne && CVarZSRoll.GetValueOnGameThread() > 0.f)
		{
			// (Left-handed the finished pose is mirrored: a roll to his right is the right-handed roll to the left.)
			const float A = FMath::RadiansToDegrees(FMath::Atan2(Input.DashLocal.Y * (LeftyAlpha > 0.5f ? -1.f : 1.f), Input.DashLocal.X));
			const EAction Roll = FMath::Abs(A) <= 50.f ? EAction::RollF : FMath::Abs(A) >= 130.f ? EAction::RollB : (A > 0.f ? EAction::RollR : EAction::RollL);
			PlayAction(Roll, FMath::Clamp(CVarZSRoll.GetValueOnGameThread(), 0.4f, 2.f));
		}
	}
	if (Input.bMantling && Action.Clip != static_cast<int32>(EAction::Climb))
	{
		PlayAction(EAction::Climb, 0.75f);
	}
	else if (!Input.bMantling && Action.Clip == static_cast<int32>(EAction::Climb) && !Action.bEnding)
	{
		Action.bEnding = true;
	}

	// Falling dead: the clip runs to its last frame and stays there.
	if (DeathClip)
	{
		DeathTime = FMath::Min(DeathTime + Dt * DeathRate, DeathClip->GetPlayLength());
		DeathW = FMath::Min(1.f, DeathW + Dt / FMath::Max(DeathBlend, 0.02f));
	}

	// Shoulder recoil while firing.
	FireAlpha = FMath::FInterpTo(FireAlpha, Input.FireAlpha, Dt, Input.FireAlpha > FireAlpha ? 30.f : 8.f);
	FireTime += Dt;

	// One stride phase for every loop, advanced by real ground speed. (Round 5: the player's crouch strides drawn longer and
	// played slower to match - zs.Anim.CrouchStride, the proxy carries the feet.)
	const float Stride = FMath::Lerp(FMath::Lerp(FMath::Lerp(WalkStride, RunStride, RunAlpha), SprintStride, SprintAlpha), CrouchStride * GetCrouchStrideScale(), CrouchAlpha);
	StridePhase += Dt * FMath::Max(Speed, 0.f) / FMath::Max(Stride, 10.f);
	StridePhase = FMath::Fmod(StridePhase, 1000.f);
	// The crawl: its own phase (a crawl cycle is a long pull), forward or back by the way he goes.
	if (ProneMode == 2)
	{
		ProneCrawl = FMath::Fmod(ProneCrawl + Dt * Speed / FMath::Max(CVarZSProneStride.GetValueOnGameThread(), 10.f), 1000.f);
		if (Speed > 10.f)
		{
			ProneDir = FMath::FInterpTo(ProneDir, V.X >= -5.f ? 1.f : 0.f, Dt, 8.f);
		}
	}

	if (Action.Clip != INDEX_NONE)
	{
		const UAnimSequence* Clip = ActionClips.IsValidIndex(Action.Clip) ? ActionClips[Action.Clip].Get() : nullptr;
		if (!Clip)
		{
			Action = FActionState();
		}
		else
		{
			Action.Time = FMath::Min(Action.Time + Dt * Action.Rate, Clip->GetPlayLength());
			// (Round 4: the roll eases in and out over its own times; with the stick back in use after it hands control
			// back, the get-up blends straight into the run.)
			const bool bRollClip = IsRoll(static_cast<EAction>(Action.Clip));
			const float BlendOut = bRollClip ? FMath::Clamp(CVarZSRollBlendOut.GetValueOnGameThread(), 0.05f, 0.8f) : 0.2f;
			const float BlendIn = bRollClip ? FMath::Clamp(CVarZSRollBlendIn.GetValueOnGameThread(), 0.03f, 0.5f) : 0.12f;
			if (!Action.bEnding && (Clip->GetPlayLength() - Action.Time) / FMath::Max(Action.Rate, 0.01f) <= BlendOut)
			{
				Action.bEnding = true;
			}
			if (bRollClip && !Action.bEnding && Input.bRollControlBack && !Input.bNoMoveInput && Speed > 150.f)
			{
				Action.bEnding = true;
			}
			Action.Weight = Action.bEnding ? FMath::Max(0.f, Action.Weight - Dt / BlendOut) : FMath::Min(1.f, Action.Weight + Dt / BlendIn);
			if (Action.bEnding && Action.Weight <= 0.f)
			{
				Action = FActionState();
			}
		}
	}
}

void UZSPlayerBodyAnimInstance::GatherLayers(FZSAnimLayerArray& Out) const
{
	if (!Idle)
	{
		return;
	}
	// A held pose (the front end) is the whole body, under a death if one comes.
	if (PoseClip && !DeathClip)
	{
		AddLayer(Out, PoseClip, PoseTime, 1.f, true);
		return;
	}
	// A death clip takes over the whole body (everything else fades out under it).
	const float Live = DeathClip ? 1.f - DeathW : 1.f;
	// (Eased: a whole-body clip - the roll, a vault - comes in and goes out on an S curve, not a straight ramp.)
	const float ActW = FMath::Clamp(Action.Weight, 0.f, 1.f);
	const float FullAction = (Action.Clip != INDEX_NONE && Action.bFullBody) ? ActW * ActW * (3.f - 2.f * ActW) * Live : 0.f;
	const float Loiter = LoiterClip ? GetLoiter() * (Live - FullAction) : 0.f;
	if (Loiter > 0.001f)
	{
		AddLayer(Out, LoiterClip, LoiterTime, Loiter, true);
	}
	const float Base = Live - FullAction - Loiter;
	const float Ground = Base * (1.f - AirAlpha);
	const float Prone = Ground * ProneW;
	// (Round 4: the stopping steps take their share of the standing body.)
	// (The SEAL raid: the rifle set's idle is a fighter's half squat, and every man resting in it looked broken. Standing still he
	// stands up: nearly all of it with the gun down, part of it at the aim. Any step, turn or fall and it is gone.)
	const float Up = UprightClip ? Ground * (1.f - CrouchAlpha) * (1.f - ProneW) * UprightW : 0.f;
	AddLayer(Out, UprightClip, IdleTime, Up, true);
	const float StandAll = Ground * (1.f - CrouchAlpha) * (1.f - ProneW) - Up;
	// (Round 9: the soldiers' matched clip takes the whole of the standing body, and the crouched one with bMatchCrouch;
	// what is under it here is only for the blend in and out.)
	const float Matched = MatchState.Weight;
	const float StopLayer = StopClip != INDEX_NONE ? StandAll * StopW * (1.f - Matched) : 0.f;
	if (Matched > 0.f)
	{
		if (const ZSMotionMatch::FClip* C = ZSMotionMatch::GetClip(MatchState.Clip))
		{
			const int32 Before = Out.Num();
			// (The SEAL raid, 31 Dec: standing still over the sights he keeps the rifle set's own stance - the knees soft, the
			// chest behind the gun, the head down to it. The matched set's aiming idle stood him bolt upright, the sight at his chin.)
			const bool bOwnStance = Input.bUpright && C->Kind == ZSMotionMatch::EKind::Idle && (C->Stance == ZSMotionMatch::EStance::StandAim || (C->Stance == ZSMotionMatch::EStance::CrouchAim && CrouchIdle));
			AddLayer(Out, bOwnStance ? (C->Stance == ZSMotionMatch::EStance::CrouchAim ? CrouchIdle.Get() : Idle.Get()) : C->Seq, bOwnStance ? IdleTime : MatchState.Time, (StandAll + (Input.bMatchCrouch ? Ground * CrouchAlpha * (1.f - ProneW) : 0.f)) * Matched, C->bLoop);
			if (Out.Num() > Before)
			{
				Out.Last().bLockRoot = !bOwnStance;   // (the capsule does the travelling)
			}
		}
	}
	// (Round 5: the player's start steps and plant-and-pivot take their share of what the stop leaves.)
	const float Stand = Input.bPlayerMotion ? GatherMotionLayers(Out, StandAll - StopLayer) : StandAll * (1.f - Matched) - StopLayer;
	if (StopLayer > 0.f && StopClips.IsValidIndex(StopClip))
	{
		const int32 Before = Out.Num();
		AddLayer(Out, StopClips[StopClip], StopT, StopLayer, false);
		if (Out.Num() > Before)
		{
			Out.Last().bLockRoot = true;   // (the capsule does the travelling)
		}
	}
	const float Crouch = Ground * CrouchAlpha * (1.f - ProneW) * (Input.bMatchCrouch ? 1.f - Matched : 1.f);
	auto Loop = [this](const UAnimSequence* A) { return A ? FMath::Frac(StridePhase) * A->GetPlayLength() : 0.f; };

	// Standing.
	const float StandStill = Stand * (1.f - MoveAlpha);
	const float Turn = (TurnLeft && TurnRight) ? TurnAlpha : 0.f;
	// (Round 5, the player: the rifle set's root-motion turn stepping the feet round, root locked - the turn itself is the
	// legs' yaw. Crouched, its crouch turn in the crouch's share below.)
	const bool bStepTurn = TurnClip != INDEX_NONE && TurnClips.IsValidIndex(TurnClip) && TurnClips[TurnClip] && TurnW > 0.f;
	const float StepTurn = bStepTurn && !bTurnCrouch ? TurnW : 0.f;
	const float StandIdle = StandStill * (1.f - Turn) * (1.f - StepTurn);
	AddLayer(Out, Idle, IdleTime, StandIdle * (1.f - LoweredAlpha), true);
	AddLayer(Out, IdleLowered, IdleTime, StandIdle * LoweredAlpha, true);
	if (Turn > 0.f)
	{
		const UAnimSequence* TurnLoop = TurnSide > 0.f ? TurnRight.Get() : TurnLeft.Get();
		AddLayer(Out, TurnLoop, FMath::Frac(TurnPhase) * TurnLoop->GetPlayLength(), StandStill * Turn, true);
	}
	if (StepTurn > 0.f)
	{
		const int32 Before = Out.Num();
		AddLayer(Out, TurnClips[TurnClip], TurnT, StandStill * StepTurn, false);
		if (Out.Num() > Before)
		{
			Out.Last().bLockRoot = true;
		}
	}
	const float StandMove = Stand * MoveAlpha * (1.f - SprintAlpha);
	for (int32 i = 0; i < 8; ++i)
	{
		if (Walk.IsValidIndex(i)) { AddLayer(Out, Walk[i], Loop(Walk[i]), StandMove * (1.f - RunAlpha) * Dir8[i], true); }
		if (Run.IsValidIndex(i)) { AddLayer(Out, Run[i], Loop(Run[i]), StandMove * RunAlpha * Dir8[i], true); }
	}
	AddLayer(Out, Sprint, Loop(Sprint), Stand * MoveAlpha * SprintAlpha, true);

	// Crouched (also low cover), and the slide's legs and hips over it: from its start into the drop, then held at the
	// point (zs.Slide.Pose, a share of the clip) where he is down on the hip with the legs out; the rifle crouch's upper
	// body over that keeps the gun in his hands.
	// (Some of the crouch kept under it: the run-and-slide lies him flat on his back, boots in the air - with 30% of the
	// crouch he sits up into it; the old clip threw him right over onto his left side.)
	const float SlideLayer = Crouch * SlideW * (CVarZSSlidePose.GetValueOnGameThread() >= 2.f ? 1.f : (CVarZSSlidePose.GetValueOnGameThread() >= 1.f ? 0.7f : 0.8f));   // (the knee slide: all of it)
	const float CrouchOnly = Crouch - SlideLayer;
	// (Round 5, the player: the crouch's own turn stepping round, and its eight directions with the warp - zs.Anim.Crouch8.)
	const float CrouchTurn = bStepTurn && bTurnCrouch ? TurnW : 0.f;
	AddLayer(Out, CrouchIdle, IdleTime, CrouchOnly * (1.f - MoveAlpha) * (1.f - CrouchTurn), true);
	if (CrouchTurn > 0.f)
	{
		const int32 Before = Out.Num();
		AddLayer(Out, TurnClips[TurnClip], TurnT, CrouchOnly * (1.f - MoveAlpha) * CrouchTurn, false);
		if (Out.Num() > Before)
		{
			Out.Last().bLockRoot = true;
		}
	}
	static IConsoleVariable* Crouch8Var = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Anim.Crouch8"));
	if (WarpOn() && Crouch8.Num() == 8 && Crouch8[0] && Crouch8Var && Crouch8Var->GetInt() != 0)
	{
		for (int32 i = 0; i < 8; ++i)
		{
			AddLayer(Out, Crouch8[i] ? Crouch8[i].Get() : nullptr, Loop(Crouch8[i]), CrouchOnly * MoveAlpha * Dir8[i], true);
		}
	}
	else
	{
		for (int32 i = 0; i < 4; ++i)
		{
			if (CrouchWalk.IsValidIndex(i)) { AddLayer(Out, CrouchWalk[i], Loop(CrouchWalk[i]), CrouchOnly * MoveAlpha * DirWeights[i], true); }
		}
	}
	if (SlideLayer > 0.f && (SlideStart || SlideClip))
	{
		const int32 Before = Out.Num();
		const bool bKnee = CVarZSSlidePose.GetValueOnGameThread() >= 2.f && KneeSlideStart && KneeSlideLoop;
		UAnimSequence* SlStart = bKnee ? KneeSlideStart.Get() : SlideStart.Get();
		UAnimSequence* SlLoop = bKnee ? KneeSlideLoop.Get() : SlideLoop.Get();
		if (SlStart && SlLoop && CVarZSSlidePose.GetValueOnGameThread() >= 1.f)
		{
			// The run-and-slide (or the knee slide): its drop at the slide's pace, then its loop for as long as the slide lasts.
			const float T = SlideT * FMath::Clamp(CVarZSSlideRate.GetValueOnGameThread(), 0.5f, 3.f) + FMath::Clamp(CVarZSSlideSkip.GetValueOnGameThread(), 0.f, 0.5f);
			const float StartLen = SlStart->GetPlayLength();
			if (T < StartLen) { AddLayer(Out, SlStart, T, SlideLayer, false); }
			else { AddLayer(Out, SlLoop, T - StartLen, SlideLayer, true); }
		}
		else if (SlideClip)
		{
			const float Hold = SlideClip->GetPlayLength() * FMath::Clamp(CVarZSSlidePose.GetValueOnGameThread(), 0.05f, 0.95f);
			AddLayer(Out, SlideClip, FMath::Min(SlideT * 1.4f, Hold), SlideLayer, false);
		}
		if (Out.Num() > Before)
		{
			Out.Last().bLockRoot = true;
		}
		AddLayer(Out, CrouchIdle, IdleTime, SlideLayer * CVarZSSlideArms.GetValueOnGameThread(), true, true);
	}
	// Prone: going down or getting up (held on its last frame while the rest blends back in), or lying - still, or
	// crawling forward or back.
	if (Prone > 0.f)
	{
		if (ProneMode != 2 && ProneMoveClip)
		{
			AddLayer(Out, ProneMoveClip, FMath::Min(ProneT, ProneMoveClip->GetPlayLength()), Prone, false);
		}
		else if (ProneMode == 2)
		{
			auto Crawl = [this](const UAnimSequence* A) { return A ? FMath::Frac(ProneCrawl) * A->GetPlayLength() : 0.f; };
			AddLayer(Out, ProneIdle, IdleTime, Prone * (1.f - MoveAlpha), true);
			AddLayer(Out, ProneFwd, Crawl(ProneFwd), Prone * MoveAlpha * ProneDir, true);
			AddLayer(Out, ProneBwd, Crawl(ProneBwd), Prone * MoveAlpha * (1.f - ProneDir), true);
		}
	}
	// Take-off pose for the first part of a jump, then the falling loop.
	const float TakeOff = JumpStart ? FMath::Clamp(1.f - (AirTime - 0.3f) / 0.25f, 0.f, 1.f) : 0.f;
	if (TakeOff > 0.f)
	{
		AddLayer(Out, JumpStart, FMath::Min(JumpStart->GetPlayLength() * 0.4f + AirTime, JumpStart->GetPlayLength()), Base * AirAlpha * TakeOff, false);
	}
	AddLayer(Out, Falling, IdleTime, Base * AirAlpha * (1.f - TakeOff), true);

	// Firing: the mocap shoot loop on the upper body (the gun's own kick is procedural).
	if (ShootLoop && FireAlpha > 0.01f)
	{
		AddLayer(Out, ShootLoop, FMath::Fmod(FireTime, ShootLoop->GetPlayLength()), Base * FireAlpha * 0.45f * (1.f - SprintAlpha) * (1.f - ProneW), true, true);
	}

	// Actions.
	if (Action.Clip != INDEX_NONE && ActionClips.IsValidIndex(Action.Clip))
	{
		if (Action.bFullBody)
		{
			const int32 Before = Out.Num();
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, FullAction, false);
			if (Out.Num() > Before && IsRoll(static_cast<EAction>(Action.Clip)))
			{
				Out.Last().bLockRoot = true;   // (the roll's own travel is the dash's: the capsule carries him)
			}
		}
		else
		{
			// Reload, Melee, HitFront, HitLeft, HitRight, Equip, Vault, Holster, Land, Interact, Climb, HitHeavy, the four rolls.
			static const float UpperScale[] = { 0.55f, 0.85f, 0.6f, 0.6f, 0.6f, 0.5f, 1.f, 0.5f, 1.f, 0.8f, 1.f, 0.7f, 1.f, 1.f, 1.f, 1.f };
			static_assert(UE_ARRAY_COUNT(UpperScale) == static_cast<int32>(EAction::Count), "one scale per action");
			AddLayer(Out, ActionClips[Action.Clip], Action.Time, Action.Weight * Live * UpperScale[FMath::Clamp(Action.Clip, 0, UE_ARRAY_COUNT(UpperScale) - 1)] * (1.f - ProneW), false, true);
			// Lying down, the reload is the prone set's own (the standing ones are made upright); the rest stay off.
			if (ProneReload && ProneMode == 2 && Action.Clip == static_cast<int32>(EAction::Reload))
			{
				const float Frac = Action.Time / FMath::Max(ActionClips[Action.Clip]->GetPlayLength(), 0.01f);
				AddLayer(Out, ProneReload, Frac * ProneReload->GetPlayLength(), Action.Weight * Live * ProneW * 0.85f, false, true);
			}
		}
	}
	if (DeathClip)
	{
		AddLayer(Out, DeathClip, DeathTime, DeathW, false);
	}

	// Aim pitch (mesh-space additives), not while sprinting or mid-vault.
	const float Pitch = FMath::Clamp(Input.AimPitch / 90.f, -1.f, 1.f);
	const float AimW = (1.f - SprintAlpha) * Base * (1.f - AirAlpha * 0.5f);
	const float Upright = 1.f - ProneW, Flat = ProneMode == 2 ? ProneW : 0.f;
	AddLayer(Out, AimUp, 0.f, AimW * Upright * (1.f - CrouchAlpha) * FMath::Max(Pitch, 0.f), false);
	AddLayer(Out, AimDown, 0.f, AimW * Upright * (1.f - CrouchAlpha) * FMath::Max(-Pitch, 0.f), false);
	AddLayer(Out, CrouchAimUp, 0.f, AimW * Upright * CrouchAlpha * FMath::Max(Pitch, 0.f), false);
	AddLayer(Out, CrouchAimDown, 0.f, AimW * Upright * CrouchAlpha * FMath::Max(-Pitch, 0.f), false);
	// (Lying, the prone aim offset: its full lift at 45 degrees up or down - a man flat on his front cannot bend further.)
	const float PronePitch = FMath::Clamp(Input.AimPitch / 45.f, -1.f, 1.f);
	AddLayer(Out, ProneAimUp, 0.f, AimW * Flat * FMath::Max(PronePitch, 0.f), false);
	AddLayer(Out, ProneAimDown, 0.f, AimW * Flat * FMath::Max(-PronePitch, 0.f), false);
}

FAnimInstanceProxy* UZSPlayerBodyAnimInstance::CreateAnimInstanceProxy()
{
	return new FZSBodyAnimProxy(this);
}

float UZSPlayerBodyAnimInstance::GetTriggerGap() const
{
	return GetProxyOnAnyThread<FZSBodyAnimProxy>().TriggerOff;
}

FZSHipPose UZSPlayerBodyAnimInstance::GetHipPose(bool bShown) const
{
	const FZSBodyAnimProxy& P = GetProxyOnAnyThread<FZSBodyAnimProxy>();
	return bShown ? P.HipsShown : P.HipsClip;
}

float UZSPlayerBodyAnimInstance::GetRightGripGap() const
{
	return GetProxyOnAnyThread<FZSBodyAnimProxy>().RightGap;   // (a dev check: last update's, no wait on the worker)
}

float UZSPlayerBodyAnimInstance::GetMatchHips() const
{
	return GetProxyOnAnyThread<FZSBodyAnimProxy>().MatchHips;
}

float UZSPlayerBodyAnimInstance::GetLeftGripGap() const
{
	return GetProxyOnAnyThread<FZSBodyAnimProxy>().LeftGap;
}

float UZSPlayerBodyAnimInstance::GetLeftGripSlide() const
{
	return GetProxyOnAnyThread<FZSBodyAnimProxy>().LeftSlid;
}

static TAutoConsoleVariable<float> CVarZSProneSpread(TEXT("zs.Prone.Spread"), 38.f,
	TEXT("Lying prone: each foot is moved out to at least this far (cm) from the hips' centre line - legs apart about 20 degrees each, not together (0 = as the clip lies; 24 changed nothing visible)."));
static TAutoConsoleVariable<float> CVarZSStanceNarrow(TEXT("zs.Stance.Narrow"), 18.f,
	TEXT("Standing still, each foot is brought in to this far (cm) from the hips' centre line - the low ready's clip stands with the feet wide apart (0 = as the clip has them)."));

static TAutoConsoleVariable<FString> CVarZSStanceRest(TEXT("zs.Stance.Rest"), TEXT("22 16"),
	TEXT("Round 6: standing still with a gun: the most the hips and feet stay turned off the way he faces (degrees; the clip stands them side-on, 60 or so), and how far the hips come up toward straight legs (cm; the clip stands in a half squat). Empty = as the clip stands."));

static TAutoConsoleVariable<FString> CVarZSMMCarriage(TEXT("zs.Soldier.MMCarriage"), TEXT("9 11"),
	TEXT("Motion matching: on the move, degrees the chest goes forward, and cm the hips come up out of the clips' low run (no further than the legs reach)."));

static TAutoConsoleVariable<float> CVarZSMMRush(TEXT("zs.Soldier.MMRush"), 0.45f, TEXT("Soldiers on filmed steps: how much of the bent-low run (the bend of the back and the drop of the hips) is put on top of what the film has (1 = all of it, as before round 9)."));
static TAutoConsoleVariable<float> CVarZSMMHipShare(TEXT("zs.Soldier.MMHipShare"), 0.7f,
	TEXT("Motion matching: the share of that lean taken by the hips, the spine bending for the rest (0 = all in the spine: he folds at the belt)."));

void FZSBodyAnimProxy::PreUpdate(UAnimInstance* InAnimInstance, float DeltaSeconds)
{
	FZSLayeredAnimProxy::PreUpdate(InAnimInstance, DeltaSeconds);
	if (const UZSPlayerBodyAnimInstance* Body = Cast<UZSPlayerBodyAnimInstance>(InAnimInstance))
	{
		IK = Body->GetHandIK();
		Lefty = Body->GetLefty();
		Body->GetFeet(FootL, FootR, PelvisDrop);
		Body->GetGround(GroundL, GroundR);
		{
			const float Upright = 1.f - Body->GetProneAlpha();   // (lying flat, the feet are not on the ground under them)
			FootL *= Upright;
			FootR *= Upright;
			PelvisDrop *= Upright;
		}
		if (Lefty > 0.5f)
		{
			Swap(GroundL, GroundR); GroundL.X = -GroundL.X; GroundR.X = -GroundR.X;
			Swap(FootL, FootR);   // (the mirror after the IK puts the left leg's pose on the right foot's ground)
		}
		// (The lean is put on before the lefty mirror, which turns a roll to the right into one to the left: so it goes
		// on the other way round for a left-handed hold, and comes out the right way after the mirror.)
		IK.Lean = Body->GetLean() * (1.f - 2.f * Lefty);
		NarrowTo = CVarZSStanceNarrow.GetValueOnAnyThread();
		Narrow = NarrowTo > 0.f ? Body->GetStandStill() : 0.f;
		// (Lying prone, the legs go apart, the feet about shoulder width or more and the toes out: the clip lay with its
		// legs together, which a review called wrong for a rifleman on his belly.)
		SpreadTo = CVarZSProneSpread.GetValueOnAnyThread();
		Spread = SpreadTo > 0.f ? Body->GetLyingAlpha() : 0.f;
		SprintBack = Body->GetSprintAlpha() * FMath::Clamp(CVarZSSprintUpright.GetValueOnAnyThread(), 0.f, 30.f);
		HitKick = Body->GetHitKick();
		// Round 4, the weight: the lean into speed changes - forward and back on the spine's bend, sideways on its roll
		// (put on the other way for a left-handed hold, like the lean above, so the mirror turns it the right way).
		{
			const FVector2D Weight = Body->GetMoveLean();
			SprintBack -= Weight.X;
			IK.Lean += Weight.Y * (1.f - 2.f * Lefty);
		}
		// Round 5 (soldiers-r5): an NPC soldier bent low on the run or hurt - the spine forward and the hips down (the legs
		// bend under them in the feet pass). Both 0 for the player, who never sets them.
		// (The filmed steps already lean: with all of it on top he ran folded in two, the chest 50 degrees down and the hips
		// rolling twice as far as in the film. Measured 1 Jan 2027; zs.Soldier.MMRush.)
		const float Rush = FMath::Lerp(1.f, FMath::Clamp(CVarZSMMRush.GetValueOnAnyThread(), 0.f, 1.f), FMath::Clamp(Body->GetMatchWeight(), 0.f, 1.f));
		const float HunchKept = FMath::Clamp(Body->GetHunch(), -10.f, 35.f) * Rush;
		SprintBack -= HunchKept;
		PelvisDrop -= FMath::Clamp(Body->GetLower(), 0.f, 30.f) * Rush * (1.f - Body->GetProneAlpha()) * (1.f - Body->GetDeathWeight());
		bKeepLastPose = true;   // (the crossfades into and out of cover)
		{
			// The cheek on the stock: aiming, the head goes over to the right and down onto the comb (mirrored like the lean).
			float Cheek[2] = { 9.f, -14.f };   // (20 Dec: three reviews running saw the head pitched down onto the gun, the nose at the receiver - up 14 in all; the last also saw the head rolled too far over, 13 -> 9)
			// (6 down bowed the head over a gun now at the eye)
			TArray<FString> Parts;
			CVarZSAimCheek.GetValueOnAnyThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
			for (int32 i = 0; i < 2 && i < Parts.Num(); ++i) { Cheek[i] = FMath::Clamp(FCString::Atof(*Parts[i]), -30.f, 30.f); }
			// (Not over a gun held at the hip.)
			const float A = IK.bHasGun ? FMath::Clamp(Body->GetAimAlpha(), 0.f, 1.f) * (1.f - Body->GetProneAlpha()) * (1.f - FMath::Clamp(IK.ForwardLean / 16.f, 0.f, 1.f)) : 0.f;
			CheekRoll = Cheek[0] * A * (1.f - 2.f * Lefty);
			// (Bent over the MG 42 at the hip, the head comes back up most of the way: he looks at what he is firing at,
			// not at the ground - in the first try he hunched over with his chin on his chest.)
			CheekPitch = Cheek[1] * A - 0.85f * IK.ForwardLean;
		}
		// Falling dead: the hands let go of the gun and the lean goes with the rest of the living pose.
		if (const float Dying = Body->GetDeathWeight(); Dying > 0.f)
		{
			IK.RightAlpha *= 1.f - Dying;
			IK.LeftAlpha *= 1.f - Dying;
			IK.Lean *= 1.f - Dying;
			SprintBack *= 1.f - Dying;
			IK.ForwardLean *= 1.f - Dying;
			IK.TorsoTwist *= 1.f - Dying;   // (round 6 review: the hold's chest turn and lean go with him too - a dead MG 42 man kept
			IK.BackLean *= 1.f - Dying;     // his 30-40 degree turn through the death clip, and every corpse ran the full pass)
			HitKick *= 1.f - Dying;
			CheekRoll *= 1.f - Dying;
			CheekPitch *= 1.f - Dying;
		}
		// Round 5 (motion-r5): the legs' yaw off the body - the warp toward the way he goes, or the feet still planted
		// while the body turned. 0 for the soldiers.
		LegYaw = Body->GetLegYaw() * (1.f - Body->GetDeathWeight());
		// Round 6 (main): the straight back, eased (a crouch, a sprint or the sights change it), none lying down or dead.
		{
			float St[2] = { 22.f, 16.f };
			TArray<FString> Parts;
			CVarZSStanceRest.GetValueOnAnyThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
			for (int32 i = 0; i < 2 && i < Parts.Num(); ++i) { St[i] = FCString::Atof(*Parts[i]); }
			HipsMost = Parts.Num() >= 2 ? FMath::Clamp(St[0], 0.f, 180.f) : 180.f;
			const float Rest = IK.bHasGun && Parts.Num() >= 2 ? Body->GetStandStill() * FMath::Clamp(IK.Rest, 0.f, 1.f) * (1.f - Body->GetProneAlpha()) * (1.f - Body->GetDeathWeight()) : 0.f;
			RestNow = FMath::FInterpTo(RestNow, Rest, DeltaSeconds, 6.f);
			StandTall = FMath::Clamp(St[1], 0.f, 25.f) * RestNow;
		}
		PostureNow = FMath::FInterpTo(PostureNow, IK.bHasGun ? FMath::Clamp(IK.Posture * IK.RightAlpha, 0.f, 1.f) * (1.f - Body->GetProneAlpha()) : 0.f, DeltaSeconds, 7.f);
		BounceKeep = Body->GetBounceKeep();
		BounceDt = DeltaSeconds;
		Body->GetStrideWarp(StrideK, StrideDir);
		// Round 9 (motion-r9): the soldiers' matched legs - the strides fitted to his speed, the planted feet, and the
		// change of clip eased out of the pose he had. Their own stance: the feet are not drawn in as he stands.
		{
			const ZSMotionMatch::FState& M = Body->GetMatch();
			MatchW = Body->GetMatchWeight();
			bInertia = M.Weight > 0.f;
			InertiaSerial = M.Serial;
			MatchStride = FMath::Lerp(1.f, M.Stride, MatchW);
			MatchFeet = M.Feet;
			bPlant = MatchW > 0.9f && M.bNear && Lefty < 0.01f && !(HitKick.Size() > 12.f);
			if (MatchW > 0.f)
			{
				if (StrideK <= 1.001f) { StrideDir = FVector2D(M.Way); }
				Narrow *= 1.f - MatchW;
				HipsMost = FMath::Lerp(HipsMost, 180.f, MatchW);
				// (On the move the chest a little forward and the hips up, over his feet: zs.Soldier.MMCarriage.)
				const FVector2D Carry = ZSParse2(CVarZSMMCarriage.GetValueOnAnyThread(), FVector2D(9.f, 11.f));
				// (A stop or a start stands on bent knees too.)
				const ZSMotionMatch::FClip* Clip = ZSMotionMatch::GetClip(M.Clip);
				const bool bStep = Clip && (Clip->Kind == ZSMotionMatch::EKind::Stop || Clip->Kind == ZSMotionMatch::EKind::Start || Clip->Kind == ZSMotionMatch::EKind::Pivot);
				GoLean = FMath::FInterpTo(GoLean, FMath::Clamp(M.Speed / 250.f, bStep ? 0.7f : 0.f, 1.f), FMath::Min(DeltaSeconds, 0.1f), 6.f);
				const float Go = GoLean;
				HipShare = MatchW * FMath::Clamp(CVarZSMMHipShare.GetValueOnAnyThread(), 0.f, 1.f);
				MatchOver = MatchW * (1.f - Body->GetAimAlpha()) * (1.f - Body->GetCrouchAlpha()) * FMath::Clamp(1.f - (M.Speed - 60.f) / 160.f, 0.f, 1.f);
				SprintBack -= FMath::Max(static_cast<float>(FMath::Clamp(Carry.X, 0.0, 25.0)) * Go * (1.f - 0.4f * Body->GetAimAlpha()) - FMath::Max(HunchKept, 0.f), 0.f) * MatchW;      // (bent low already: not both)
				MatchTall = static_cast<float>(FMath::Clamp(Carry.Y, 0.0, 20.0)) * MatchW * (1.f - Body->GetCrouchAlpha()) * FMath::Clamp(1.f - Body->GetLower() / 12.f, 0.f, 1.f);
			}
			else
			{
				MatchTall = MatchRise = MatchOver = MatchHips = HipShare = 0.f;
			}
		}
	}
}

static TAutoConsoleVariable<int32> CVarZSBodyRaw(TEXT("zs.Body.Raw"), 0, TEXT("Dev: 1 = the clips as they are, without the straight back, the feet, the hands or anything else on top: to see what the layers do to a man."));

static void ReadHips(const FPoseContext& Output, FZSHipPose& To)
{
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	auto One = [&](const TCHAR* Name, float& Pitch, float& Roll, float& Yaw, FVector3f* At)
	{
		const int32 Mesh = Ref.FindBoneIndex(Name);
		FCompactPoseBoneIndex B = Mesh == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(Mesh));
		if (B.GetInt() == INDEX_NONE) { return; }
		FTransform Now = FTransform::Identity, Rest = FTransform::Identity;
		for (; B.IsValid(); B = Bones.GetParentBoneIndex(B)) { Now = Now * Output.Pose[B]; Rest = Rest * Bones.GetRefPoseTransform(B); }
		const FQuat Off = Now.GetRotation() * Rest.GetRotation().Inverse();
		const FVector Up = Off.RotateVector(FVector::ZAxisVector), Fwd = Off.RotateVector(FVector::YAxisVector);   // (the mesh faces +Y, its right is -X)
		Yaw = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-Fwd.X, Fwd.Y)));
		const FVector L = FQuat(FVector::ZAxisVector, -FMath::DegreesToRadians(Yaw)).RotateVector(Up);              // (bent along the way this bone faces)
		Pitch = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(L.Y, L.Z)));
		Roll = static_cast<float>(FMath::RadiansToDegrees(FMath::Atan2(-L.X, L.Z)));
		if (At) { *At = FVector3f(Now.GetLocation()); }
	};
	One(TEXT("pelvis"), To.Pitch, To.Roll, To.Yaw, &To.At);
	One(TEXT("spine_03"), To.ChestPitch, To.ChestRoll, To.ChestYaw, nullptr);
}

void FZSBodyAnimProxy::PostBlend(FPoseContext& Output)
{
	ReadHips(Output, HipsClip);
	if (CVarZSBodyRaw.GetValueOnAnyThread() == 0) { PostBlendHands(Output); }
	ReadHips(Output, HipsShown);
	if (Lefty > 0.001f)
	{
		MirrorForLefty(Output);
	}
}

void FZSBodyAnimProxy::MirrorForLefty(FPoseContext& Output)
{
	FCompactPose& Pose = Output.Pose;
	const FBoneContainer& Bones = Pose.GetBoneContainer();
	const int32 Num = Pose.GetNumBones();
	if (Num <= 0)
	{
		return;
	}
	// ---- The map: each bone to its opposite by name (..._l <-> ..._r), a centre bone to itself ----
	if (MirrorBoneCount != Num || MirrorSerial != Bones.GetSerialNumber())
	{
		MirrorBoneCount = Num;
		MirrorSerial = Bones.GetSerialNumber();
		const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
		MirrorBones.SetNum(Num);
		MirrorRefRotations.SetNum(Num);
		TMap<FName, int32> ByName;
		for (const FCompactPoseBoneIndex B : Pose.ForEachBoneIndex())
		{
			ByName.Add(Ref.GetBoneName(Bones.MakeMeshPoseIndex(B).GetInt()), B.GetInt());
		}
		int32 Paired = 0;
		for (const FCompactPoseBoneIndex B : Pose.ForEachBoneIndex())
		{
			FString Name = Ref.GetBoneName(Bones.MakeMeshPoseIndex(B).GetInt()).ToString();
			FString Other;
			if (Name.EndsWith(TEXT("_l"), ESearchCase::IgnoreCase)) { Other = Name.LeftChop(2) + TEXT("_r"); }
			else if (Name.EndsWith(TEXT("_r"), ESearchCase::IgnoreCase)) { Other = Name.LeftChop(2) + TEXT("_l"); }
			int32 To = B.GetInt();
			if (!Other.IsEmpty())
			{
				if (const int32* Found = ByName.Find(FName(*Other)))
				{
					To = *Found;
					++Paired;
				}
			}
			MirrorBones[B.GetInt()] = FCompactPoseBoneIndex(To);
			// Reference pose, component space: the parent's times this bone's local rotation.
			const FQuat Local = Bones.GetRefPoseTransform(B).GetRotation();
			const FCompactPoseBoneIndex Parent = Bones.GetParentBoneIndex(B);
			MirrorRefRotations[B] = Parent.IsValid() ? MirrorRefRotations[Parent] * Local : Local;
		}
		UE_LOG(LogZS, Log, TEXT("Player body: left-handed mirror ready (%d bones, %d paired left and right)."), Num, Paired);
	}
	// ---- Mirror (across the body's own side-to-side axis: the mesh faces +Y, so X) and blend in ----
	static IConsoleVariable* AxisVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.LeftyAxis"));
	const int32 AxisN = AxisVar ? AxisVar->GetInt() : 1;
	const EAxis::Type Axis = AxisN == 2 ? EAxis::Y : (AxisN == 3 ? EAxis::Z : EAxis::X);
	if (Lefty >= 0.999f)
	{
		FAnimationRuntime::MirrorPose(Pose, Axis, MirrorBones, MirrorRefRotations);
		return;
	}
	FCompactPose Mirrored;
	Mirrored.CopyBonesFrom(Pose);
	FAnimationRuntime::MirrorPose(Mirrored, Axis, MirrorBones, MirrorRefRotations);
	for (const FCompactPoseBoneIndex B : Pose.ForEachBoneIndex())
	{
		FTransform& T = Pose[B];
		const FTransform& M = Mirrored[B];
		T.SetTranslation(FMath::Lerp(T.GetTranslation(), M.GetTranslation(), Lefty));
		T.SetRotation(FQuat::Slerp(T.GetRotation(), M.GetRotation(), Lefty).GetNormalized());
	}
}

static TAutoConsoleVariable<int32> CVarZSGripFitLeft(TEXT("zs.Grip.FitLeft"), 1,
	TEXT("30 Dec: 1 = the support hand rolls round the handguard and slants along it, as a real hand settles, until the wrist is in line with the forearm (the owner: \"our left arms and hands look weird on the guns\"). 0 = square across it, whatever that does to the wrist."));

static TAutoConsoleVariable<float> CVarZSGripMaxSlant(TEXT("zs.Grip.MaxSlant"), 42.f,
	TEXT("The most degrees the support hand's fingers lie along the handguard toward the muzzle (0 = square across it), whatever the wrist would like."));

static TAutoConsoleVariable<int32> CVarZSGripLog(TEXT("zs.Grip.Log"), 0, TEXT("Debug: writes how each finger joint closed (the next so many hands; from 1000 on the fighters' only)."));
static FThreadSafeCounter GZSGripLogged;

namespace
{
	// The hold turned: Roll about the bar, then Slant about the palm (+ = the fingers toward the muzzle). The palm keeps to the bar's surface.
	struct FLeftBar
	{
		FVector Ax, P0, F0, E1, E2;
		float A, B, N, Along, Extra;
		FLeftBar(const FZSBodyHandIK& IK, const FZSHandWrap& W)
		{
			Ax = W.Axis.GetSafeNormal();
			if (FVector::DotProduct(Ax, IK.Gun.GetAxisX()) < 0.f) { Ax = -Ax; }
			P0 = IK.LeftPalm.GetSafeNormal();
			F0 = IK.LeftFingers.GetSafeNormal();
			E1 = W.Across.GetSafeNormal();
			E2 = FVector::CrossProduct(Ax, E1).GetSafeNormal();
			A = FMath::Max(W.A, 0.3f);
			B = FMath::Max(W.B, 0.3f);
			N = FMath::Max(W.Round, 2.f);
			const FVector D = W.Point - IK.Left;
			Along = float(FVector::DotProduct(D, F0));
			Extra = float(FVector::DotProduct(D, P0)) - Radius(P0);
		}
		float Radius(const FVector& Dir) const
		{
			const float U = float(FVector::DotProduct(Dir, E1)) / A, V = float(FVector::DotProduct(Dir, E2)) / B;
			return 1.f / FMath::Max(FMath::Pow(FMath::Pow(FMath::Abs(U), N) + FMath::Pow(FMath::Abs(V), N), 1.f / N), 0.05f);
		}
		void At(float Roll, float Slant, const FVector& Point, FVector& Wrist, FVector& Fingers, FVector& Palm) const
		{
			const FQuat R(Ax, FMath::DegreesToRadians(Roll));
			Palm = R.RotateVector(P0);
			const FVector F = R.RotateVector(F0);
			const FVector Up = (Ax - Palm * FVector::DotProduct(Ax, Palm) - F * FVector::DotProduct(Ax, F)).GetSafeNormal();
			const float S = FMath::DegreesToRadians(Slant);
			Fingers = Up.IsNearlyZero() ? F : (F * FMath::Cos(S) + Up * FMath::Sin(S)).GetSafeNormal();
			Wrist = Point - Palm * (Radius(Palm) + Extra) - Fingers * Along;
		}
	};
}

void ZSHandGrip::PlaceLeft(FZSBodyHandIK& IK, const FZSHandWrap& Wrap, const FFit& Fit)
{
	if (IK.LeftFit == 0 || !Fit.bSet || CVarZSGripFitLeft.GetValueOnAnyThread() == 0) { return; }
	const FLeftBar Bar(IK, Wrap);
	FVector Wrist, F, P;
	Bar.At(Fit.Roll, Fit.Slant, Wrap.Point, Wrist, F, P);
	IK.Left = Wrist;
	IK.LeftFingers = F;
	IK.LeftPalm = P;
}

void ZSHandGrip::EaseLeft(const FZSBodyHandIK& IK, const FZSHandWrap& Wrap, const FVector& Elbow, float Dt, FFit& Fit)
{
	if (IK.LeftFit == 0) { Fit = FFit(); return; }
	const FLeftBar Bar(IK, Wrap);
	const bool bGuard = IK.LeftFit == 1;
	const float RollLo = bGuard ? -35.f : -30.f, RollHi = bGuard ? 40.f : 30.f, SlantLo = bGuard ? -5.f : -10.f, SlantHi = bGuard ? 55.f : 10.f;   // (a fist round a grip stays square to it)
	// (The gun's own row may already lay the hand along the bar: the two together no further than fingers can still close round it. The
	// fighters' rifles start at 45 degrees, and with 55 more their fingers lay straight along the barrel.)
	const float Has = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(float(FVector::DotProduct(Bar.F0, Bar.Ax)), -1.f, 1.f)));
	const float MaxSlant = FMath::Clamp(CVarZSGripMaxSlant.GetValueOnAnyThread(), 0.f, 80.f);
	const float SlantTop = bGuard ? FMath::Min(SlantHi, MaxSlant - Has) : SlantHi, SlantLow = bGuard ? FMath::Min(SlantLo, SlantTop) : SlantLo;
	float Best = 1e9f, BestRoll = 0.f, BestSlant = 0.f, BestBend = 0.f;
	for (float Roll = RollLo; Roll <= RollHi + 0.1f; Roll += 5.f)
	{
		for (float Slant = SlantLow; Slant <= SlantTop + 0.1f; Slant += 5.f)
		{
			FVector Wrist, F, P;
			Bar.At(Roll, Slant, Wrap.Point, Wrist, F, P);
			const float Bend = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct((Wrist - Elbow).GetSafeNormal(), F)), -1.f, 1.f)));
			const float Cost = Bend * Bend + FMath::Square(Roll * 0.35f) + FMath::Square(Slant * 0.3f);
			if (Cost < Best) { Best = Cost; BestRoll = Roll; BestSlant = Slant; BestBend = Bend; }
		}
	}
	const float K = Fit.bSet ? FMath::Clamp(Dt * 9.f, 0.f, 1.f) : 1.f;
	Fit.Roll = FMath::Lerp(Fit.Roll, BestRoll, K);
	Fit.Slant = FMath::Lerp(Fit.Slant, BestSlant, K);
	Fit.Bend = BestBend;
	Fit.bSet = true;
}

static TAutoConsoleVariable<FString> CVarZSGripFitRight(TEXT("zs.Grip.FitRight"), TEXT("-14:14:-12:8"),
	TEXT("The raid's guns: how far the shooting hand may settle on its grip to keep the wrist straight - round it (least:most degrees) and tipped along it (least:most; + = the fingers up). 0:0:0:0 = square on it."));

namespace
{
	// (The same bar, the other hand: the hold's own fields in the left hand's place.)
	FZSBodyHandIK AsLeft(const FZSBodyHandIK& IK)
	{
		FZSBodyHandIK M;
		M.Gun = IK.Gun;
		M.Left = IK.Right;
		M.LeftFingers = IK.RightFingers;
		M.LeftPalm = IK.RightPalm;
		return M;
	}
}

void ZSHandGrip::PlaceRight(FZSBodyHandIK& IK, const FFit& Fit)
{
	if (IK.RightFit == 0 || !Fit.bSet) { return; }
	const FLeftBar Bar(AsLeft(IK), IK.RightWrap);
	FVector Wrist, F, P;
	IK.RightWrap.Point -= IK.RightWrap.Axis.GetSafeNormal() * Fit.Slide;
	Bar.At(Fit.Roll, Fit.Slant, IK.RightWrap.Point, Wrist, F, P);
	IK.Right = Wrist;
	IK.RightFingers = F;
	IK.RightPalm = P;
}

void ZSHandGrip::EaseRight(const FZSBodyHandIK& IK, const FVector& Elbow, float Dt, FFit& Fit)
{
	if (IK.RightFit == 0) { Fit = FFit(); return; }
	const FLeftBar Bar(AsLeft(IK), IK.RightWrap);
	float V[4] = { -14.f, 14.f, -12.f, 8.f };
	{
		TArray<FString> N;
		CVarZSGripFitRight.GetValueOnAnyThread().Replace(TEXT("_"), TEXT(":")).ParseIntoArray(N, TEXT(":"));
		for (int32 i = 0; i < 4 && i < N.Num(); ++i) { V[i] = FMath::Clamp(FCString::Atof(*N[i]), -45.f, 45.f); }
	}
	const FVector Axis = IK.RightWrap.Axis.GetSafeNormal();
	auto BendOf = [&Elbow](const FVector& Wrist, const FVector& F) { return FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(float(FVector::DotProduct((Wrist - Elbow).GetSafeNormal(), F)), -1.f, 1.f))); };
	float Best = 1e9f, BestRoll = 0.f, BestSlant = 0.f, BestBend = 0.f, BestSlide = 0.f;
	for (float Roll = V[0]; Roll <= V[1] + 0.1f; Roll += 4.f)
	{
		for (float Slant = V[2]; Slant <= V[3] + 0.1f; Slant += 4.f)
		{
			FVector Wrist, F, P;
			Bar.At(Roll, Slant, IK.RightWrap.Point, Wrist, F, P);
			const float Bend = BendOf(Wrist, F);
			const float Cost = Bend * Bend + FMath::Square(Roll * 0.6f) + FMath::Square(Slant * 0.6f);
			if (Cost < Best) { Best = Cost; BestRoll = Roll; BestSlant = Slant; BestBend = Bend; }
		}
	}
	if (IK.OnTrigger > 0.01f && IK.HandLen > 1.f)
	{
		// (Aiming: also where the pointing finger, straight ahead of its knuckle and a little down, meets the trigger. The hand comes down
		// the grip and the knuckles tip forward for it: before, it sat high with the finger lying along the gun, over the guard.)
		float BR = 0.f, BS = 0.f, BD = 0.f, BB = 0.f;
		Best = 1e9f;
		for (float Slide = -0.8f; Slide <= 3.3f; Slide += 0.8f)
		{
			for (float Roll = -14.f; Roll <= 14.1f; Roll += 7.f)
			{
				for (float Slant = -34.f; Slant <= 8.1f; Slant += 6.f)
				{
					FVector Wrist, F, P;
					Bar.At(Roll, Slant, IK.RightWrap.Point - Axis * Slide, Wrist, F, P);
					FVector Up = (Axis - P * FVector::DotProduct(Axis, P) - F * FVector::DotProduct(Axis, F)).GetSafeNormal();
					const FVector Knuckle = Wrist + F * (IK.HandLen * 0.97f) + Up * (IK.HandLen * 0.26f), D = IK.TriggerPoint - Knuckle;
					const float Over = -float(FVector::DotProduct(D, Up)), Ahead = float(FVector::DotProduct(D, F)), Bend = BendOf(Wrist, F);
					const float Cost = Bend * Bend + FMath::Square(Roll * 0.6f) + FMath::Square(Slant * 0.5f) + FMath::Square(Slide * 4.f)
						+ FMath::Square(FMath::Max(0.f, FMath::Abs(Over - 0.4f) - 0.5f) * 18.f) + FMath::Square(FMath::Max(0.f, 3.4f - Ahead) * 9.f) + FMath::Square(FMath::Max(0.f, Ahead - 6.4f) * 12.f);
					if (Cost < Best) { Best = Cost; BR = Roll; BS = Slant; BD = Slide; BB = Bend; }
				}
			}
		}
		BestRoll = FMath::Lerp(BestRoll, BR, IK.OnTrigger);
		BestSlant = FMath::Lerp(BestSlant, BS, IK.OnTrigger);
		BestSlide = BD * IK.OnTrigger;
		BestBend = FMath::Lerp(BestBend, BB, IK.OnTrigger);
	}
	const float K = Fit.bSet ? FMath::Clamp(Dt * 9.f, 0.f, 1.f) : 1.f;
	Fit.Roll = FMath::Lerp(Fit.Roll, BestRoll, K);
	Fit.Slide = FMath::Lerp(Fit.Slide, BestSlide, K);
	Fit.Slant = FMath::Lerp(Fit.Slant, BestSlant, K);
	Fit.Bend = BestBend;
	Fit.bSet = true;
}

void ZSHandGrip::Apply(FCSPose<FCompactPose>& CS, const FZSBodyHandIK& IK, const FZSHandWrap& LeftWrapUse)
{
	// (Lifted out of PostBlendHands, 22 Dec, so the first-person arms close their hands on each gun the way the body does.)
	const FBoneContainer& Bones = CS.GetPose().GetBoneContainer();
	const FReferenceSkeleton& GripRef = Bones.GetReferenceSkeleton();
	auto Find = [&Bones, &GripRef](const TCHAR* Name)
	{
		const int32 MeshIndex = GripRef.FindBoneIndex(FName(Name));
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};
	if (IK.bHasGun && CVarZSBodyGrip.GetValueOnAnyThread() != 0)
	{
		const float CurlSign = CVarZSGripCurlSign.GetValueOnAnyThread() < 0.f ? -1.f : 1.f;
		const bool bFlip = CVarZSGripFlip.GetValueOnAnyThread() != 0;
		const bool bWrapOn = CVarZSGripWrap.GetValueOnAnyThread() != 0;
		const float LeftPalmSign = CVarZSGripLeftPalm.GetValueOnAnyThread() < 0.f ? -1.f : 1.f;
		const float RightPalmSign = CVarZSGripRightPalm.GetValueOnAnyThread() < 0.f ? -1.f : 1.f;
		const float PadShare = FMath::Clamp(CVarZSGripPad.GetValueOnAnyThread(), 0.f, 0.3f);
		const float Loose = FMath::Clamp(CVarZSGripLoose.GetValueOnAnyThread(), 0.f, 90.f);
		const float OffTrigger = FMath::Clamp(CVarZSGripOffTrigger.GetValueOnAnyThread(), -20.f, 60.f);
		const float TriggerReach = FMath::Clamp(CVarZSGripTriggerReach.GetValueOnAnyThread(), 0.f, 8.f);
		// (On the trigger: a hooked finger of its own, not wrapped round the grip with the others - wrapped, its knuckle
		// already inside the grip gave it the plain curl and it went into the fist over the guard: the owner, 20 Dec, "his
		// fingers are on the trigger always", and the pictures that day showed an empty guard on every gun.)
		float TriggerBend[3] = { 18.f, 42.f, 22.f };
		const bool bTriggerHook = CVarZSGripTriggerHook.GetValueOnAnyThread() != 0;
		{
			TArray<FString> Parts;
			CVarZSGripTriggerBend.GetValueOnAnyThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
			for (int32 i = 0; i < 3 && i < Parts.Num(); ++i) { TriggerBend[i] = FMath::Clamp(FCString::Atof(*Parts[i]), -20.f, 90.f); }
		}
		const bool bFitOn = CVarZSGripFit.GetValueOnAnyThread() != 0;
		const bool bThumbWrap = CVarZSGripThumb.GetValueOnAnyThread() != 0;
		const float ThumbSplay = FMath::Clamp(CVarZSGripThumbSplay.GetValueOnAnyThread(), 0.f, 90.f);
		// Hand grip: turn the palm onto the gun (the weapon's grip frame), then close the fingers round it. The clip's own
		// fingers hold an imaginary rifle at the clip's hand angle, so they are replaced, not added to.
		auto Grip = [&](bool bRight, const FVector& FingersCS, const FVector& PalmCS, const FVector& Curl, float Alpha)
		{
			if (Alpha <= 0.01f)
			{
				return;
			}
			const FZSHandWrap& Wrap = bRight ? IK.RightWrap : LeftWrapUse;
			const bool bWrap = bWrapOn && Wrap.Alpha > 0.01f;
			// Which way the bone rule below points: out of the back of the right hand and the palm of the left (mirror images,
			// checked on screen). The wrap needs the true palm; the old fixed curls kept the old rule.
			const float PalmSign = bWrap ? (bRight ? RightPalmSign : LeftPalmSign) : 1.f;
			const TCHAR* Side = bRight ? TEXT("r") : TEXT("l");
			auto B = [&](const TCHAR* Base) { return Find(*FString::Printf(TEXT("%s_%s"), Base, Side)); };
			const FCompactPoseBoneIndex Hand = B(TEXT("hand")), Mid = B(TEXT("middle_01")), Idx = B(TEXT("index_01")), Pky = B(TEXT("pinky_01"));
			if (Hand.GetInt() == INDEX_NONE || Mid.GetInt() == INDEX_NONE || Idx.GetInt() == INDEX_NONE || Pky.GetInt() == INDEX_NONE)
			{
				return;
			}
			// A bone's reference-pose transform hung under a given hand transform.
			auto UnderHand = [&](FCompactPoseBoneIndex Bone, const FTransform& HandXf)
			{
				TArray<FCompactPoseBoneIndex, TInlineAllocator<4>> Path;
				for (FCompactPoseBoneIndex I = Bone; I.GetInt() != INDEX_NONE && I != Hand && Path.Num() < 4; I = Bones.GetParentBoneIndex(I))
				{
					Path.Add(I);
				}
				FTransform X = HandXf;
				for (int32 k = Path.Num() - 1; k >= 0; --k)
				{
					X = Bones.GetRefPoseTransform(Path[k]) * X;
				}
				return X;
			};
			// The hand's own frame: X = wrist -> knuckles, Z = the way the palm faces.
			auto FrameOf = [&](const FTransform& HandXf)
			{
				const FVector H = HandXf.GetLocation();
				const FVector F = (UnderHand(Mid, HandXf).GetLocation() - H).GetSafeNormal();
				const FVector Across = (UnderHand(Idx, HandXf).GetLocation() - UnderHand(Pky, HandXf).GetLocation()).GetSafeNormal();
				FVector N = (bFlip ? FVector::CrossProduct(F, Across) : FVector::CrossProduct(Across, F)) * PalmSign;
				return FRotationMatrix::MakeFromXZ(F, N).ToQuat();
			};

			FTransform HandXf = CS.GetComponentSpaceTransform(Hand);
			const FVector Fd = FingersCS.GetSafeNormal();
			const FVector Nd = (PalmCS - Fd * FVector::DotProduct(PalmCS, Fd)).GetSafeNormal();
			if (!Fd.IsNearlyZero() && !Nd.IsNearlyZero())
			{
				const FQuat Desired = FRotationMatrix::MakeFromXZ(Fd, Nd).ToQuat();
				const FQuat Gripped = (Desired * FrameOf(HandXf).Inverse() * HandXf.GetRotation()).GetNormalized();
				HandXf.SetRotation(FQuat::Slerp(HandXf.GetRotation(), Gripped, FMath::Clamp(Alpha, 0.f, 1.f)).GetNormalized());
				TArray<FBoneTransform> HandSet = { FBoneTransform(Hand, HandXf) };
				CS.SafeSetCSBoneTransforms(HandSet);
			}
			const FVector PalmN = FrameOf(HandXf).GetAxisZ();
			const float HandLen = FMath::Max(1.f, (UnderHand(Mid, HandXf).GetLocation() - HandXf.GetLocation()).Size());

			// The bar the hand closes round: is a point inside it (grown by a finger's thickness, plus any reach)?
			const FVector E1 = Wrap.Across.GetSafeNormal();
			const FVector E2 = FVector::CrossProduct(Wrap.Axis, E1).GetSafeNormal();
			auto Inside = [&](const FVector& P, float Grow)
			{
				const FVector Q = P - Wrap.Point;
				const float U = FVector::DotProduct(Q, E1) / FMath::Max(Wrap.A + Grow, 0.1f);
				const float V = FVector::DotProduct(Q, E2) / FMath::Max(Wrap.B + Grow, 0.1f);
				return Wrap.Round > 2.01f ? FMath::Pow(FMath::Abs(U), Wrap.Round) + FMath::Pow(FMath::Abs(V), Wrap.Round) < 1.f : U * U + V * V < 1.f;
			};
			const float Pad = PadShare * HandLen;

			TArray<FBoneTransform> FingerSet;
			// (Round 5, zs.Grip.Pose: this gun's own finger pose, made in Blender against its mesh - see FZSHandPoseData.)
			const bool bPose = bWrap && IK.Pose && IK.Pose->bValid;
			int32 FingerIndex = -1;
			const bool bLog = CVarZSGripLog.GetValueOnAnyThread() > 0 && (CVarZSGripLog.GetValueOnAnyThread() < 1000 || GetNameSafe(Bones.GetAsset()).Contains(TEXT("Fighter"))) && GZSGripLogged.Increment() <= CVarZSGripLog.GetValueOnAnyThread();
			if (bLog)
			{
				const FVector Hp = HandXf.GetLocation(), Kn = UnderHand(Mid, HandXf).GetLocation() - Wrap.Point;
				UE_LOG(LogZS, Display, TEXT("GRIP %s %s hand %.1f bar %.1f x %.1f knuckle at %.1f %.1f %.1f palm.want %.2f fingers.want %.2f pose %d alpha %.2f"), *GetNameSafe(Bones.GetAsset()), Side, HandLen, Wrap.A, Wrap.B,
					FVector::DotProduct(Kn, E1), FVector::DotProduct(Kn, E2), FVector::DotProduct(Kn, Wrap.Axis), FVector::DotProduct(PalmN, Nd), FVector::DotProduct(FrameOf(HandXf).GetAxisX(), Fd), bPose ? 1 : 0, Alpha);
			}
			for (const TCHAR* Finger : { TEXT("thumb"), TEXT("index"), TEXT("middle"), TEXT("ring"), TEXT("pinky") })
			{
				++FingerIndex;
				const bool bThumb = Finger[0] == TEXT('t');
				const bool bIndex = Finger[0] == TEXT('i');
				// A positive turn about (finger x palm) bends the finger toward the palm (checked on screen).
				const float C = (bThumb ? Curl.Z : (bIndex ? Curl.Y : Curl.X)) * Alpha * CurlSign;
				FCompactPoseBoneIndex Chain[3];
				int32 Count = 0;
				for (int32 j = 1; j <= 3; ++j)
				{
					const FCompactPoseBoneIndex Bone = B(*FString::Printf(TEXT("%s_0%d"), Finger, j));
					if (Bone.GetInt() == INDEX_NONE)
					{
						break;
					}
					Chain[Count++] = Bone;
				}
				if (Count == 0)
				{
					continue;
				}
				const FCompactPoseBoneIndex Root = Bones.GetParentBoneIndex(Chain[0]);
				FTransform Parent = Root == Hand ? HandXf : UnderHand(Root, HandXf);
				if (bWrap)
				{
					// Closing round the bar: from the straight reference pose, each joint bends (about one hinge across the
					// finger, so it folds in a plane) just until the next joint - or the tip - would go into the gun.
					const bool bTrigger = bRight && bIndex && !IK.bFist;
					FVector Hinge = FVector::ZeroVector;
					// Bends are counted from a straight finger (in line with the hand, then with the joint before), not from
					// the rest pose: some skeletons rest with the fingers half closed, and from there a "straight" finger
					// already ran into the gun and was lifted off it instead of closing round it.
					const FVector HandDir = (UnderHand(Mid, HandXf).GetLocation() - HandXf.GetLocation()).GetSafeNormal();
					FVector PrevDir = HandDir;
					const bool bThin = Wrap.A < 1.f;   // (the rocket launcher's thin grip: the index closes round it with the others)
					const bool bFit = bFitOn && Wrap.Round > 2.01f && !bThumb && Count == 3 && (!bTrigger || bThin);
					float FitBend[3] = { 0.f, 0.f, 0.f };
					if (bThumb && IK.bThumbsForward && Count >= 2)
					{
						// (31 Dec: both thumbs forward along the left of a pistol's frame, the shooting hand's above the other's.)
						const FVector Gx = IK.Gun.GetAxisX(), Gy = IK.Gun.GetAxisY(), Gz = IK.Gun.GetAxisZ();
						const float K = FMath::Clamp(Wrap.Alpha * Alpha, 0.f, 1.f), Clear = bRight ? -2.1f : -2.6f;
						for (int32 j = 0; j < Count; ++j)
						{
							FTransform X = Bones.GetRefPoseTransform(Chain[j]) * Parent;
							const FVector P = X.GetLocation();
							const FVector EndLocal = j + 1 < Count ? Bones.GetRefPoseTransform(Chain[j + 1]).GetLocation() : Bones.GetRefPoseTransform(Chain[j]).GetLocation() * 0.8f;
							const FVector Seg = X.TransformPosition(EndLocal) - P;
							const float Len = float(Seg.Size());
							FVector D = j == 0 ? (Seg.GetSafeNormal() * 0.45f + Gx * 0.75f - Gy * (bRight ? 0.5f : 0.f)).GetSafeNormal() : (Gx - Gz * (bRight ? 0.12f : 0.05f) + Gy * 0.15f).GetSafeNormal();
							for (int32 n = 0; n < 14 && FVector::DotProduct(P + D * Len - Wrap.Point, Gy) > Clear; ++n) { D = (D - Gy * 0.1f).GetSafeNormal(); }
							X.SetRotation((FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(Seg, D), K) * X.GetRotation()).GetNormalized());
							FingerSet.Add(FBoneTransform(Chain[j], X));
							Parent = X;
						}
						continue;
					}
					if (bThumb && !bRight && IK.LeftFit == 1 && bThumbWrap && Count >= 2)
					{
						// (30 Dec: on a handguard the support thumb lies forward along its side, over the top of the fist, pointing where
						// the gun points; closed like a finger it stood straight up in the air.)
						FVector Ax = Wrap.Axis.GetSafeNormal();
						if (FVector::DotProduct(Ax, IK.Gun.GetAxisX()) < 0.f) { Ax = -Ax; }
						const float K = FMath::Clamp(Wrap.Alpha * Alpha, 0.f, 1.f);
						for (int32 j = 0; j < Count; ++j)
						{
							FTransform X = Bones.GetRefPoseTransform(Chain[j]) * Parent;
							const FVector P = X.GetLocation();
							const FVector EndLocal = j + 1 < Count ? Bones.GetRefPoseTransform(Chain[j + 1]).GetLocation() : Bones.GetRefPoseTransform(Chain[j]).GetLocation() * 0.8f;
							const FVector Seg = X.TransformPosition(EndLocal) - P;
							const FVector Q = P - Wrap.Point;
							const FVector Out = (Q - Ax * FVector::DotProduct(Q, Ax)).GetSafeNormal();   // (off the bar, where this joint is)
							const FVector Way = PalmN * 0.8f - FingersCS.GetSafeNormal() * 0.45f, Over = (Way - Ax * FVector::DotProduct(Way, Ax)).GetSafeNormal();   // (round it, the way the thumb goes)
							const float Len = float(Seg.Size());
							// (31 Dec: laid ON it. Each joint leans in as far as the gun lets it; before, it stood a thumb's width off the rail.)
							const FVector Along = j == 0 ? Seg.GetSafeNormal() * 0.75f + Ax * 0.8f : Ax + Over * (j == 1 ? 0.35f : 0.2f);
							FVector D = Along.GetSafeNormal();
							for (float In = j == 0 ? 1.15f : 1.4f; In > -0.9f; In -= 0.1f)
							{
								D = (Along - Out * In).GetSafeNormal();
								if (!Inside(P + D * Len, Pad * 0.9f) && !Inside(P + D * (Len * 0.55f), Pad * 0.9f)) { break; }
							}
							X.SetRotation((FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(Seg, D), K) * X.GetRotation()).GetNormalized());
							FingerSet.Add(FBoneTransform(Chain[j], X));
							Parent = X;
						}
						continue;
					}
					for (int32 j = 0; j < Count; ++j)
					{
						FTransform X = Bones.GetRefPoseTransform(Chain[j]) * Parent;
						const FTransform Anim = CS.GetLocalSpaceTransform(Chain[j]) * Parent;
						const FVector P = X.GetLocation();
						const FVector EndLocal = j + 1 < Count ? Bones.GetRefPoseTransform(Chain[j + 1]).GetLocation() : Bones.GetRefPoseTransform(Chain[j]).GetLocation() * 0.8f;
						FVector Seg = X.TransformPosition(EndLocal) - P;
						if (bThumb && j == 0 && ThumbSplay < 89.f)
						{
							// A thumb that rests splayed far out (some skeletons have it sticking straight up off the palm)
							// is first laid in toward the line of the hand, as it lies along a handguard or round a grip.
							const FVector S0 = Seg.GetSafeNormal();
							const float Splay = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(S0, HandDir), -1.f, 1.f)));
							const FVector Ax = FVector::CrossProduct(S0, HandDir).GetSafeNormal();
							if (Splay > ThumbSplay && !Ax.IsNearlyZero())
							{
								const FQuat Pre(Ax, FMath::DegreesToRadians((Splay - ThumbSplay) * FMath::Clamp(Wrap.Alpha, 0.f, 1.f)));
								X.SetRotation((Pre * X.GetRotation()).GetNormalized());
								Seg = Pre.RotateVector(Seg);
							}
						}
						if (j == 0)
						{
							Hinge = FVector::CrossProduct(Seg.GetSafeNormal(), PalmN).GetSafeNormal() * CurlSign;
						}
						// How far the rest pose already has this joint closed (about the hinge), from straight. (The thumb's
						// first joint rests out to the side by nature: its rest is its straight.)
						float RestCurl = 0.f;
						if (!Hinge.IsNearlyZero() && !(bThumb && j == 0))
						{
							const FVector A = (PrevDir - Hinge * FVector::DotProduct(PrevDir, Hinge)).GetSafeNormal();
							const FVector Bv = (Seg - Hinge * FVector::DotProduct(Seg, Hinge)).GetSafeNormal();
							if (!A.IsNearlyZero() && !Bv.IsNearlyZero())
							{
								RestCurl = FMath::RadiansToDegrees(FMath::Atan2(FVector::DotProduct(FVector::CrossProduct(A, Bv), Hinge), FVector::DotProduct(A, Bv)));
								RestCurl = FMath::Clamp(RestCurl, -10.f, 80.f);
							}
						}
						if (bFit && j == 0 && !Hinge.IsNearlyZero())
						{
							// The whole finger at once: closed by one amount T (0 open .. 1 a fist) and its knuckle set a little further
							// open or shut; the pose whose bones lie nearest to a finger's thickness off the surface, going in weighing most.
							const FVector S0 = FQuat(Hinge, FMath::DegreesToRadians(-RestCurl)).RotateVector(Seg.GetSafeNormal());
							const FVector S1 = FVector::CrossProduct(Hinge, S0);
							const float L[3] = { float(Seg.Size()), float(Bones.GetRefPoseTransform(Chain[2]).GetLocation().Size()), float(Bones.GetRefPoseTransform(Chain[2]).GetLocation().Size()) * 0.8f };
							auto Off = [&](const FVector& Q3)
							{
								const FVector Q = Q3 - Wrap.Point;
								const float U = FVector::DotProduct(Q, E1), V = FVector::DotProduct(Q, E2);
								const float Au = FMath::Abs(U) / FMath::Max(Wrap.A, 0.1f), Av = FMath::Abs(V) / FMath::Max(Wrap.B, 0.1f);
								const float Rad = FMath::Pow(Au * Au * Au + Av * Av * Av, 1.f / 3.f);
								return FMath::Sqrt(U * U + V * V) * (1.f - 1.f / FMath::Max(Rad, 0.15f)) - Pad;   // cm off the surface less the finger's own half
							};
							auto Cost = [&](float T, float Open)
							{
								const float D[3] = { 75.f * T + Open, 95.f * T, 55.f * T };
								FVector P0 = P; float Sum = 0.f, A = 0.f;
								for (int32 k = 0; k < 3; ++k)
								{
									A += FMath::DegreesToRadians(D[k]);
									const FVector Dir2 = S0 * FMath::Cos(A) + S1 * FMath::Sin(A);
									for (const float Share : { 0.5f, 1.f })
									{
										const float O = Off(P0 + Dir2 * (L[k] * Share));
										Sum += (O < 0.f ? 5.f * O * O : FMath::Min(O * O, 9.f)) * (k == 0 ? 0.6f : 1.f);
									}
									P0 += Dir2 * L[k];
								}
								return Sum + FMath::Square(Open / 25.f) * 0.4f + (T < 0.2f ? FMath::Square((0.2f - T) * 8.f) : 0.f);
							};
							float BT = 0.4f, BO = 0.f, Best = MAX_flt;
							for (float T = 0.05f; T <= 1.01f; T += 0.095f)
							{
								for (const float O : { -20.f, 0.f, 20.f })
								{
									const float C2 = Cost(T, O);
									if (C2 < Best) { Best = C2; BT = T; BO = O; }
								}
							}
							for (float St = 0.05f, So = 10.f; St > 0.003f; St *= 0.5f, So *= 0.5f)
							{
								for (const float K : { -1.f, 1.f })
								{
									float C2 = Cost(FMath::Clamp(BT + K * St, 0.f, 1.f), BO);
									if (C2 < Best) { Best = C2; BT = FMath::Clamp(BT + K * St, 0.f, 1.f); }
									C2 = Cost(BT, FMath::Clamp(BO + K * So, -30.f, 30.f));
									if (C2 < Best) { Best = C2; BO = FMath::Clamp(BO + K * So, -30.f, 30.f); }
								}
							}
							FitBend[0] = 75.f * BT + BO; FitBend[1] = 95.f * BT; FitBend[2] = 55.f * BT;
							if (bLog) { UE_LOG(LogZS, Display, TEXT("GRIP   %s fit %.2f open %.0f cost %.2f"), Finger, BT, BO, Best); }
						}
						float Bend = 0.f;
						if (!Hinge.IsNearlyZero() && !(bThumb && !bThumbWrap))
						{
							const float MaxBend = bThumb ? (j == 0 ? 30.f : 55.f) : (j == 0 ? 95.f : (j == 1 ? 105.f : 75.f));
							const float MinBend = j == 0 ? -30.f : -8.f;
							auto Solve = [&](float Grow)
							{
								auto Meets = [&](float Deg)
								{
									const FVector E = P + FQuat(Hinge, FMath::DegreesToRadians(Deg - RestCurl)).RotateVector(Seg);
									return Inside(E, Grow) || Inside(P + (E - P) * 0.5f, Grow);
								};
								if (Inside(P, Grow))
								{
									return FMath::Min(Loose, MaxBend);   // already in it (hand too close): a plain curl
								}
								float Lo, Hi;
								if (Meets(0.f))
								{
									// Straight already touches: lift it off the gun.
									Lo = MinBend; Hi = 0.f;
									if (Meets(Lo)) { return MinBend; }
								}
								else
								{
									Lo = 0.f; Hi = -1000.f;
									for (float D = 5.f; D <= MaxBend + 0.01f; D += 5.f)
									{
										if (Meets(D)) { Hi = D; break; }
										Lo = D;
									}
									if (Hi < -999.f)
									{
										return FMath::Min(Loose * (bThumb ? 0.5f : 1.f), MaxBend);   // never meets the gun
									}
								}
								for (int32 k = 0; k < 6; ++k)
								{
									const float M = 0.5f * (Lo + Hi);
									if (Meets(M)) { Hi = M; } else { Lo = M; }
								}
								return Lo;
							};
							// (The posed fingers, zs.Grip.Pose: this joint's bend as made in Blender against the gun's mesh, the carry's
							// to the aimed one as the gun comes up. The trigger finger keeps its hook and the thumb its own lay.)
							const bool bPosed = bPose && (bRight || IK.bPoseLeft) && !bThumb && !bTrigger && j < 3;
							const float Posed = bPosed ? FMath::Clamp(FMath::Lerp(IK.Pose->Bend[0][bRight ? 0 : 1][FingerIndex][j], IK.Pose->Bend[1][bRight ? 0 : 1][FingerIndex][j], FMath::Clamp(IK.PoseAim, 0.f, 1.f)), 0.f, MaxBend) : 0.f;
							Bend = bFit ? FitBend[j] : bTrigger ? FMath::Lerp(OffTrigger, (bTriggerHook ? TriggerBend[FMath::Min(j, 2)] : Solve(Pad + TriggerReach)), FMath::Clamp(IK.Trigger, 0.f, 1.f)) : (bPosed ? Posed : Solve(Pad));
							if (bLog) { UE_LOG(LogZS, Display, TEXT("GRIP   %s %d rest %.0f bend %.0f%s seg %.1f"), Finger, j + 1, RestCurl, Bend, Inside(P, Pad) ? TEXT(" (starts inside)") : TEXT(""), Seg.Size()); }
							// (From straight, as solved, to the turn from the rest pose; none at all as the wrap fades out.)
							Bend = (Bend - RestCurl) * FMath::Clamp(Wrap.Alpha, 0.f, 1.f);
						}
						X.SetRotation((FQuat(Hinge.IsNearlyZero() ? FVector::UpVector : Hinge, FMath::DegreesToRadians(Bend)) * X.GetRotation()).GetNormalized());
						PrevDir = FQuat(Hinge.IsNearlyZero() ? FVector::UpVector : Hinge, FMath::DegreesToRadians(Bend)).RotateVector(Seg).GetSafeNormal();
						if (Alpha < 0.999f)
						{
							X.SetRotation(FQuat::Slerp(Anim.GetRotation(), X.GetRotation(), FMath::Clamp(Alpha, 0.f, 1.f)).GetNormalized());
						}
						FingerSet.Add(FBoneTransform(Chain[j], X));
						Parent = X;
					}
					if (bTrigger && IK.OnTrigger > 0.01f && IK.HandLen > 1.f && Count == 3)
					{
						// (31 Dec: the pad of the finger on the trigger itself. The finger goes out past the side of the gun and hooks in, in
						// one plane; the two far joints bend together, as much as the way there is shorter than the finger.)
						FTransform Old[3];
						for (int32 j = 0; j < 3; ++j) { Old[j] = FingerSet[FingerSet.Num() - 3 + j].Transform; }
						const FVector Gx = IK.Gun.GetAxisX(), Gy = IK.Gun.GetAxisY(), P0 = Old[0].GetLocation();
						const float L1 = float(FVector::Dist(P0, Old[1].GetLocation())), L2 = float(FVector::Dist(Old[1].GetLocation(), Old[2].GetLocation())), L3 = L2 * 0.62f;
						const FVector Goal = IK.TriggerPoint + Gx * (Pad * 0.95f), To = Goal - P0;
						const float Far = float(To.Size()), Most = (L1 + L2 + L3) * 0.995f;
						const FVector Dn = To.GetSafeNormal(), Bulge = (Gy + Gx * 0.45f - Dn * FVector::DotProduct(Gy + Gx * 0.45f, Dn)).GetSafeNormal();
						auto End = [&](float A, float& X, float& Y) { X = L1 + L2 * FMath::Cos(A) + L3 * FMath::Cos(1.6f * A); Y = L2 * FMath::Sin(A) + L3 * FMath::Sin(1.6f * A); };
						float Lo = 0.f, Hi = FMath::DegreesToRadians(100.f), X2, Y2;
						for (int32 k = 0; k < 14; ++k)
						{
							const float M = 0.5f * (Lo + Hi);
							End(M, X2, Y2);
							if (FMath::Sqrt(X2 * X2 + Y2 * Y2) > FMath::Min(Far, Most)) { Lo = M; } else { Hi = M; }
						}
						End(Lo, X2, Y2);
						const float First = FMath::Atan2(Y2, X2), W = FMath::Clamp(IK.OnTrigger * Alpha, 0.f, 1.f);
						const float Way[3] = { First, First - Lo, First - 1.6f * Lo };
						FVector P = P0;
						for (int32 j = 0; j < 3; ++j)
						{
							const FVector D = Dn * FMath::Cos(Way[j]) + Bulge * FMath::Sin(Way[j]);
							const FVector EndLocal = j < 2 ? Bones.GetRefPoseTransform(Chain[j + 1]).GetLocation() : Bones.GetRefPoseTransform(Chain[2]).GetLocation() * 0.8f;
							const FVector Was = Old[j].TransformVectorNoScale(EndLocal);
							FTransform X = Old[j];
							X.SetLocation(P);
							X.SetRotation((FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenVectors(Was, D), W) * Old[j].GetRotation()).GetNormalized());
							FingerSet[FingerSet.Num() - 3 + j].Transform = X;
							if (j == 2) { IK.TriggerGap = float(FVector::Dist(P + X.TransformVectorNoScale(EndLocal).GetSafeNormal() * L3, Goal)); }
							P += X.TransformVectorNoScale(EndLocal);
						}
					}
					continue;
				}
				for (int32 j = 0; j < Count; ++j)
				{
					// Straighten toward the reference pose, then curl round the grip.
					const FTransform AnimLocal = CS.GetLocalSpaceTransform(Chain[j]);
					const FTransform& RefLocal = Bones.GetRefPoseTransform(Chain[j]);
					FTransform Local = AnimLocal;
					Local.SetRotation(FQuat::Slerp(AnimLocal.GetRotation(), RefLocal.GetRotation(), FMath::Clamp(Alpha, 0.f, 1.f)).GetNormalized());
					FTransform X = Local * Parent;
					const FVector P = X.GetLocation();
					const FVector Dir = (j + 1 < Count ? (Bones.GetRefPoseTransform(Chain[j + 1]) * X).GetLocation() - P : P - Parent.GetLocation()).GetSafeNormal();
					const FVector Axis = FVector::CrossProduct(Dir, PalmN).GetSafeNormal();
					if (!Axis.IsNearlyZero())
					{
						const float JointCurl = bThumb ? C * (j == 0 ? 0.4f : 1.f) : C * (j == 2 ? 0.8f : 1.f);
						X.SetRotation((FQuat(Axis, FMath::DegreesToRadians(JointCurl)) * X.GetRotation()).GetNormalized());
					}
					FingerSet.Add(FBoneTransform(Chain[j], X));
					Parent = X;
				}
			}
			if (FingerSet.Num() > 0)
			{
				FingerSet.Sort(FCompareBoneTransformIndex());
				CS.SafeSetCSBoneTransforms(FingerSet);
			}
		};
		Grip(true, IK.RightFingers, IK.RightPalm, IK.RightCurl, IK.RightAlpha);
		Grip(false, IK.LeftFingers, IK.LeftPalm, IK.LeftCurl, IK.LeftAlpha);
	}
	// The wrists: the grip turns each hand round its forearm, often a long way from the pose the skin was bound in, and
	// the skin at the wrist is weighted only between the forearm and the hand (the rig's twist bones do not deform), so
	// it wrung into a spiky fan of stretched polygons at every glove's cuff. A share of the turn goes up the forearm,
	// which turns along its length, and the cuff takes only the rest. The hand itself stays exactly where it was put.
	const float WristShare = FMath::Clamp(CVarZSGripWristTwist.GetValueOnAnyThread(), 0.f, 0.9f);
	if (WristShare > 0.01f)
	{
		auto SpreadTwist = [&CS, &Find, &Bones, WristShare](const TCHAR* Lower, const TCHAR* Hand, float Alpha)
		{
			const FCompactPoseBoneIndex B = Find(Lower), C = Find(Hand);
			if (Alpha <= 0.001f || B.GetInt() == INDEX_NONE || C.GetInt() == INDEX_NONE)
			{
				return;
			}
			const FTransform TB = CS.GetComponentSpaceTransform(B);
			const FTransform TC = CS.GetComponentSpaceTransform(C);
			const FTransform& RefHand = Bones.GetRefPoseTransform(C);   // the hand in the forearm's frame, as skinned
			const FVector Axis = RefHand.GetLocation().GetSafeNormal();   // (the forearm's own length)
			if (Axis.IsNearlyZero())
			{
				return;
			}
			const FQuat HandLocal = TB.GetRotation().Inverse() * TC.GetRotation();
			const FQuat Delta = (HandLocal * RefHand.GetRotation().Inverse()).GetNormalized();
			const float Angle = FMath::UnwindRadians(Delta.GetTwistAngle(Axis));
			if (FMath::Abs(Angle) < FMath::DegreesToRadians(4.f))
			{
				return;
			}
			FTransform NewB = TB;
			NewB.SetRotation((TB.GetRotation() * FQuat(Axis, Angle * WristShare * FMath::Clamp(Alpha, 0.f, 1.f))).GetNormalized());
			TArray<FBoneTransform> SetB = { FBoneTransform(B, NewB) };
			CS.SafeSetCSBoneTransforms(SetB);
			TArray<FBoneTransform> SetC = { FBoneTransform(C, TC) };
			CS.SafeSetCSBoneTransforms(SetC);
		};
		SpreadTwist(TEXT("lowerarm_r"), TEXT("hand_r"), IK.RightAlpha);
		SpreadTwist(TEXT("lowerarm_l"), TEXT("hand_l"), IK.LeftAlpha);
	}
}

void FZSBodyAnimProxy::PostBlendHands(FPoseContext& Output)
{
	RightGap = 0.f;
	const bool bLean = FMath::Abs(IK.Lean) >= 0.05f;
	const bool bFeet = GroundL.Z < 0.9995f || GroundR.Z < 0.9995f || FMath::Abs(PelvisDrop) > 0.2f || FMath::Abs(FootL) > 0.2f || FMath::Abs(FootR) > 0.2f || Narrow > 0.01f || Spread > 0.01f || StrideK > 1.001f || StandTall > 0.1f || MatchW > 0.f;
	// (Back up while sprinting; forward over the MG 42 at the hip.)
	// (Round 6: and back a little against a heavy gun carried at the hip, IK.BackLean.)
	const float SpineBack = SprintBack - IK.ForwardLean + IK.BackLean;
	const bool bUpright = FMath::Abs(SpineBack) > 0.2f;
	const bool bTwist = FMath::Abs(IK.TorsoTwist) > 0.1f;
	const float KickDeg = HitKick.Size();
	const bool bKick = KickDeg > 0.15f;
	const bool bCheek = FMath::Abs(CheekRoll) > 0.1f || FMath::Abs(CheekPitch) > 0.1f;
	const bool bLegYaw = FMath::Abs(LegYaw) >= 0.05f;
	const bool bBounce = BounceKeep < 0.999f;
	const bool bPosture = PostureNow > 0.01f;
	const bool bRest = RestNow > 0.01f;
	if (!bBounce)
	{
		bHaveBounce = false;
	}
	if (IK.RightAlpha <= 0.001f && IK.LeftAlpha <= 0.001f && !bLean && !bFeet && !bUpright && !bKick && !bCheek && !bLegYaw && !bBounce && !bTwist && !bPosture && !bRest)
	{
		return;
	}
	const FBoneContainer& Bones = Output.Pose.GetBoneContainer();
	const FReferenceSkeleton& Ref = Bones.GetReferenceSkeleton();
	auto Find = [&Bones, &Ref](const TCHAR* Name)
	{
		const int32 MeshIndex = Ref.FindBoneIndex(FName(Name));
		return MeshIndex == INDEX_NONE ? FCompactPoseBoneIndex(INDEX_NONE) : Bones.MakeCompactPoseIndex(FMeshPoseBoneIndex(MeshIndex));
	};

	FCSPose<FCompactPose> CS;
	CS.InitPose(Output.Pose);

	if (bLegYaw)
	{
		// Round 5 (motion-r5): the legs turned off the body - toward the way he really goes (the orientation warp), or
		// still where the feet are planted while the body turned with the aim (turn in place). The whole body turns about
		// the root, then the spine turns it back out, a third at each joint, so the chest, the head and the gun stay on
		// the aim. First of all: the lean, the feet and the arms below work on the result.
		const FCompactPoseBoneIndex Root(0);
		FTransform R = CS.GetComponentSpaceTransform(Root);
		const FQuat LegTurn(FVector::ZAxisVector, FMath::DegreesToRadians(LegYaw));
		R.SetRotation((LegTurn * R.GetRotation()).GetNormalized());
		R.SetTranslation(LegTurn.RotateVector(R.GetTranslation()));
		TArray<FBoneTransform> SetR = { FBoneTransform(Root, R) };
		CS.SafeSetCSBoneTransforms(SetR);
		static const TPair<const TCHAR*, float> Back[] = { { TEXT("spine_01"), 0.3f }, { TEXT("spine_02"), 0.35f }, { TEXT("spine_03"), 0.35f } };
		for (const TPair<const TCHAR*, float>& J : Back)
		{
			const FCompactPoseBoneIndex B = Find(J.Key);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation((FQuat(FVector::ZAxisVector, -FMath::DegreesToRadians(LegYaw * J.Value)) * T.GetRotation()).GetNormalized());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}
	if (bBounce)
	{
		// Round 5 (motion-r5): the weight - the run's up-and-down stays in the hips and legs, but the chest, the head and the
		// gun ride it at zs.Anim.Bounce of its size: a heavy man's carriage, the shoulders level. Measured from the hips'
		// slow mean height (a third of a second), at most 3.5 cm either way, so a crouch or a step down is not held up.
		const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis")), Spine = Find(TEXT("spine_01"));
		if (Pelvis.GetInt() != INDEX_NONE && Spine.GetInt() != INDEX_NONE)
		{
			const float Z = static_cast<float>(CS.GetComponentSpaceTransform(Pelvis).GetLocation().Z);
			if (!bHaveBounce)
			{
				PelvisZAvg = Z;
				bHaveBounce = true;
			}
			PelvisZAvg += (Z - PelvisZAvg) * FMath::Clamp(BounceDt / 0.33f, 0.f, 1.f);
			const float Off = -FMath::Clamp(Z - PelvisZAvg, -3.5f, 3.5f) * (1.f - BounceKeep);
			FTransform T = CS.GetComponentSpaceTransform(Spine);
			T.AddToTranslation(FVector(0.f, 0.f, Off));
			TArray<FBoneTransform> Set = { FBoneTransform(Spine, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	if (bPosture)
	{
		// Round 6 (main): the back straightened. The owner, 21 Dec: "why is my model's back broken ... it looks like he has
		// scoliosis". The body plays an aiming clip whatever he does: the spine bent forward over the rifle, the chest
		// turned off the hips, the shoulders rolled up and in - and the gun's own chest turn (zs.Hold.R6), about the
		// vertical, swung that forward bend out to one side: an S from the hips to the neck. So first the spine goes most of
		// the way back to how the body stands in its own reference pose - upright, the turn between the hips and the chest
		// shared up the lower back, no bend sideways - with the head kept looking where it looked; the lean, the turn and
		// the rest below then work on a straight back.
		auto RefCS = [&Bones](FCompactPoseBoneIndex B)
		{
			FQuat Q = FQuat::Identity;
			for (; B.IsValid(); B = Bones.GetParentBoneIndex(B))
			{
				Q = Bones.GetRefPoseTransform(B).GetRotation() * Q;
			}
			return Q.GetNormalized();
		};
		const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis")), Head = Find(TEXT("head"));
		if (Pelvis.GetInt() != INDEX_NONE && Head.GetInt() != INDEX_NONE)
		{
			// (The mesh faces +Y: a turn of t about Z carries +Y to (-sin t, cos t).)
			const FVector Faces = (CS.GetComponentSpaceTransform(Pelvis).GetRotation() * RefCS(Pelvis).Inverse()).RotateVector(FVector::YAxisVector);
			float HipsYaw = FMath::Atan2(-float(Faces.X), float(Faces.Y));
			const FQuat HeadWas = CS.GetComponentSpaceTransform(Head).GetRotation();
			static int32 GLoggedHips = 0;
			if (GLoggedHips < 3 && RestNow > 0.9f)
			{
				++GLoggedHips;
				UE_LOG(LogZS, Log, TEXT("Body: at rest the clip's hips are turned %.0f degrees off the way he faces; kept to %.0f."), FMath::RadiansToDegrees(HipsYaw) - LegYaw, HipsMost);
			}
			const float ClipYaw = FMath::FindDeltaAngleRadians(FMath::DegreesToRadians(LegYaw), HipsYaw);   // (without the turn of planted feet, put on above)
			if (const float Most = FMath::DegreesToRadians(HipsMost); bRest && FMath::Abs(ClipYaw) > Most)
			{
				// Standing still: the whole lower body turned back toward the way he faces, the feet with it, about the hips -
				// the clip stands side-on behind a raised rifle. (Only standing: a walking clip's legs step the way he goes.)
				const float Turn = (FMath::Sign(ClipYaw) * Most - ClipYaw) * FMath::Clamp(RestNow, 0.f, 1.f);
				const FQuat Q(FVector::ZAxisVector, Turn);
				FTransform R = CS.GetComponentSpaceTransform(FCompactPoseBoneIndex(0));
				FVector About = CS.GetComponentSpaceTransform(Pelvis).GetLocation();
				About.Z = 0.f;
				R.SetRotation((Q * R.GetRotation()).GetNormalized());
				R.SetTranslation(About + Q.RotateVector(R.GetTranslation() - About));
				TArray<FBoneTransform> SetR = { FBoneTransform(FCompactPoseBoneIndex(0), R) };
				CS.SafeSetCSBoneTransforms(SetR);
				HipsYaw += Turn;
			}
			struct FJoint { const TCHAR* Name; float Hips; float Weight; };
			static const FJoint Joints[] = { { TEXT("spine_01"), 0.6f, 1.f }, { TEXT("spine_02"), 0.25f, 1.f }, { TEXT("spine_03"), 0.f, 1.f }, { TEXT("neck_01"), 0.f, 0.8f } };
			for (const FJoint& J : Joints)
			{
				const FCompactPoseBoneIndex B = Find(J.Name);
				if (B.GetInt() == INDEX_NONE)
				{
					continue;
				}
				FTransform T = CS.GetComponentSpaceTransform(B);
				const FQuat Straight = FQuat(FVector::ZAxisVector, HipsYaw * J.Hips) * RefCS(B);
				T.SetRotation(FQuat::Slerp(T.GetRotation(), Straight, PostureNow * J.Weight).GetNormalized());
				TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
				CS.SafeSetCSBoneTransforms(Set);
			}
			FTransform H = CS.GetComponentSpaceTransform(Head);
			H.SetRotation(FQuat::Slerp(HeadWas, RefCS(Head), PostureNow * 0.6f).GetNormalized());
			TArray<FBoneTransform> SetH = { FBoneTransform(Head, H) };
			CS.SafeSetCSBoneTransforms(SetH);
			// The shoulders back out of the clip's shrug, to where they sit on the chest in the reference pose.
			const FCompactPoseBoneIndex Chest = Find(TEXT("spine_03"));
			for (const TCHAR* Name : { TEXT("clavicle_l"), TEXT("clavicle_r") })
			{
				const FCompactPoseBoneIndex B = Find(Name);
				if (B.GetInt() == INDEX_NONE || Chest.GetInt() == INDEX_NONE)
				{
					continue;
				}
				FTransform T = CS.GetComponentSpaceTransform(B);
				const FQuat OnChest = CS.GetComponentSpaceTransform(Chest).GetRotation() * (RefCS(Chest).Inverse() * RefCS(B));
				T.SetRotation(FQuat::Slerp(T.GetRotation(), OnChest, PostureNow * 0.8f).GetNormalized());
				TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
				CS.SafeSetCSBoneTransforms(Set);
			}
		}
	}

	if (bLean)
	{
		// Lean: roll the spine about the body's forward axis, a third at each of three joints, so the head, shoulders
		// and gun go out to the side while the hips and feet stay where they are. (The mesh faces +Y in its own
		// space; a positive turn about +Y carries "up" toward the body's left, hence the minus.)
		const FQuat Step(FVector::YAxisVector, -FMath::DegreesToRadians(IK.Lean / 3.f));
		for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") })
		{
			const FCompactPoseBoneIndex B = Find(Name);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation(Step * T.GetRotation());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	if (bTwist)
	{
		// Round 6 (holds-r6, zs.Hold.R6): the chest bladed - turned about the spine, the left shoulder forward (+), a third
		// at each joint, as a man stands behind a long gun or carries a heavy one at the hip, so the support arm reaches
		// the fore-end bent instead of locked out. The neck and head turn back, so he still looks where he aims. (The mesh
		// faces +Y and its left is +X: a positive turn about Z carries the left shoulder forward.)
		static const TPair<const TCHAR*, float> Joints[] = { { TEXT("spine_01"), 0.3f }, { TEXT("spine_02"), 0.35f }, { TEXT("spine_03"), 0.35f }, { TEXT("neck_01"), -0.45f }, { TEXT("head"), -0.45f } };
		for (const TPair<const TCHAR*, float>& J : Joints)
		{
			const FCompactPoseBoneIndex B = Find(J.Key);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation((FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(IK.TorsoTwist * J.Value)) * T.GetRotation()).GetNormalized());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	if (bUpright)
	{
		// Sprinting: the spine back up a few degrees, a third at each joint, about the body's side-to-side axis (the
		// mesh's X: a positive turn carries "up" toward the back), so he runs bent over the rifle, not folded flat on it.
		float InSpine = SpineBack;
		if (const FCompactPoseBoneIndex Hips = Find(TEXT("pelvis")), Thigh[2] = { Find(TEXT("thigh_l")), Find(TEXT("thigh_r")) };
			SpineBack < 0.f && HipShare > 0.01f && Hips.GetInt() != INDEX_NONE && Thigh[0].GetInt() != INDEX_NONE && Thigh[1].GetInt() != INDEX_NONE)
		{
			// Leaning into it: the hips tip with the back, the legs as they were under them. (All of it in the spine folded
			// him at the belt with his seat out behind: the owner, 1 Jan 2027.)
			const FQuat Was[2] = { CS.GetComponentSpaceTransform(Thigh[0]).GetRotation(), CS.GetComponentSpaceTransform(Thigh[1]).GetRotation() };
			FTransform T = CS.GetComponentSpaceTransform(Hips);
			T.SetRotation((FQuat(FVector::XAxisVector, FMath::DegreesToRadians(SpineBack * HipShare)) * T.GetRotation()).GetNormalized());
			TArray<FBoneTransform> Set = { FBoneTransform(Hips, T) };
			CS.SafeSetCSBoneTransforms(Set);
			for (int32 i = 0; i < 2; ++i)
			{
				FTransform L = CS.GetComponentSpaceTransform(Thigh[i]);
				L.SetRotation(Was[i]);
				TArray<FBoneTransform> SetL = { FBoneTransform(Thigh[i], L) };
				CS.SafeSetCSBoneTransforms(SetL);
			}
			InSpine = SpineBack * (1.f - HipShare);
		}
		const FQuat Step(FVector::XAxisVector, FMath::DegreesToRadians(InSpine / 3.f));
		for (const TCHAR* Name : { TEXT("spine_01"), TEXT("spine_02"), TEXT("spine_03") })
		{
			const FCompactPoseBoneIndex B = Find(Name);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation(Step * T.GetRotation());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	if (bKick)
	{
		// Hit: the upper body knocked the way the round went, shared down the spine and into the neck (the hands follow
		// the gun, which follows the head a frame later).
		const FVector Axis = HitKick / KickDeg;
		static const TPair<const TCHAR*, float> Joints[] = { { TEXT("spine_01"), 0.3f }, { TEXT("spine_02"), 0.3f }, { TEXT("spine_03"), 0.22f }, { TEXT("neck_01"), 0.18f } };
		for (const TPair<const TCHAR*, float>& J : Joints)
		{
			const FCompactPoseBoneIndex B = Find(J.Key);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation((FQuat(Axis, FMath::DegreesToRadians(KickDeg * J.Value)) * T.GetRotation()).GetNormalized());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	if (bCheek)
	{
		// Aiming: the head over to the right and down onto the stock's comb - two thirds at the head, a third at the neck
		// (the mesh faces +Y: a turn about -Y rolls "up" to the right; about -X it brings the chin down).
		const FQuat Turn = FQuat(FVector::YAxisVector, -FMath::DegreesToRadians(CheekRoll)) * FQuat(FVector::XAxisVector, -FMath::DegreesToRadians(CheekPitch));
		for (const TPair<const TCHAR*, float>& J : { TPair<const TCHAR*, float>(TEXT("neck_01"), 0.34f), TPair<const TCHAR*, float>(TEXT("head"), 0.66f) })
		{
			const FCompactPoseBoneIndex B = Find(J.Key);
			if (B.GetInt() == INDEX_NONE)
			{
				continue;
			}
			FTransform T = CS.GetComponentSpaceTransform(B);
			T.SetRotation((FQuat::Slerp(FQuat::Identity, Turn, J.Value) * T.GetRotation()).GetNormalized());
			TArray<FBoneTransform> Set = { FBoneTransform(B, T) };
			CS.SafeSetCSBoneTransforms(Set);
		}
	}

	// Feet on the ground: the hips come down for the lower foot, then each leg bends so its foot meets the ground under
	// it - on the dunes' slopes and the house's stairs a foot no longer hangs in the air or sinks into the sand.
	if (bFeet)
	{
		const FCompactPoseBoneIndex Pelvis = Find(TEXT("pelvis"));
		struct FLeg { const TCHAR* Thigh; const TCHAR* Calf; const TCHAR* Foot; float Off; };
		const FLeg Legs[] = { { TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), FootL }, { TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), FootR } };
		FVector FootAt[2], KneeIn[2] = { FVector::ZeroVector, FVector::ZeroVector };
		bool bOk = Pelvis.GetInt() != INDEX_NONE;
		for (int32 i = 0; i < 2 && bOk; ++i)
		{
			const FCompactPoseBoneIndex F = Find(Legs[i].Foot);
			bOk = F.GetInt() != INDEX_NONE && Find(Legs[i].Thigh).GetInt() != INDEX_NONE && Find(Legs[i].Calf).GetInt() != INDEX_NONE;
			FootAt[i] = bOk ? CS.GetComponentSpaceTransform(F).GetLocation() : FVector::ZeroVector;
		}
		if (bOk && (Narrow > 0.01f || Spread > 0.01f))
		{
			// Standing still: the feet in to shoulder width, across the line of his hips (taken from the hip joints: the
			// hero's own rig is not turned the way the mannequin's is). A review saw the low ready standing with the feet
			// wide apart, as if braced for a fall.
			FVector Across = CS.GetComponentSpaceTransform(Find(TEXT("thigh_l"))).GetLocation() - CS.GetComponentSpaceTransform(Find(TEXT("thigh_r"))).GetLocation();
			Across.Z = 0.f;
			if (Across.Normalize())
			{
				const FVector Mid = CS.GetComponentSpaceTransform(Pelvis).GetLocation();
				for (int32 i = 0; i < 2; ++i)
				{
					const float D = FVector::DotProduct(FootAt[i] - Mid, Across);
					static int32 GLoggedFeet = 0;
					if (GLoggedFeet < 2 && Narrow > 0.9f)
					{
						++GLoggedFeet;
						UE_LOG(LogZS, Log, TEXT("Body: foot %d is %.1f cm across from the hips (axis %s), brought to %.1f."), i, D, *Across.ToCompactString(), NarrowTo);
					}
					if (FMath::Abs(D) > NarrowTo)
					{
						const float To = FMath::Sign(D) * FMath::Lerp(FMath::Abs(D), NarrowTo, FMath::Clamp(Narrow, 0.f, 1.f));
						FootAt[i] += Across * (To - D);
						KneeIn[i] = Across * (To - D) * 0.8f;   // (the knee in with it: with only the foot moved, the legs bowed out)
					}
					// Lying prone: out to at least SpreadTo, each to its own side (Across runs from the right hip to the left).
					const float Out = i == 0 ? 1.f : -1.f;
					static int32 GLoggedSpread = 0;
					if (GLoggedSpread < 2 && Spread > 0.9f)
					{
						++GLoggedSpread;
						UE_LOG(LogZS, Log, TEXT("Body: lying, foot %d is %.1f cm out from the hips (axis %s), spread to %.1f."), i, D * Out, *Across.ToCompactString(), SpreadTo);
					}
					if (Spread > 0.01f && D * Out < SpreadTo)
					{
						const float To = FMath::Lerp(D, Out * SpreadTo, FMath::Clamp(Spread, 0.f, 1.f));
						FootAt[i] += Across * (To - D);
						KneeIn[i] = Across * (To - D) * 0.6f;
					}
				}
			}
		}
		if (bOk && StrideK > 1.001f)
		{
			// Round 5 (motion-r5): the crouch walk's strides drawn longer - each foot carried further fore and aft of the
			// hips along the way he goes, while UpdateAnim plays the clip slower by the same share, so the planted foot
			// still holds the ground (zs.Anim.CrouchStride). The mesh faces +Y; his right is -X.
			const FVector Way(-StrideDir.Y, StrideDir.X, 0.f);
			const FVector Mid = CS.GetComponentSpaceTransform(Pelvis).GetLocation();
			for (int32 i = 0; i < 2; ++i)
			{
				FootAt[i] += Way * (FVector::DotProduct(FootAt[i] - Mid, Way) * (StrideK - 1.f));
			}
		}
		FQuat FootTurn[2] = { FQuat::Identity, FQuat::Identity };
		if (bOk && MatchW > 0.f)
		{
			// Round 9 (motion-r9): the soldiers' strides, longer or shorter to his real speed, then the feet that are down
			// held where they came down.
			if (FMath::Abs(MatchStride - 1.f) > 0.01f)
			{
				const FVector Way = FQuat(FVector::ZAxisVector, FMath::DegreesToRadians(LegYaw)).RotateVector(FVector(-StrideDir.Y, StrideDir.X, 0.f));
				const FVector Mid = CS.GetComponentSpaceTransform(Pelvis).GetLocation();
				for (int32 i = 0; i < 2; ++i)
				{
					FootAt[i] += Way * (FVector::DotProduct(FootAt[i] - Mid, Way) * (MatchStride - 1.f));
				}
			}
			PlantFeet(CS, FootAt, FootTurn);
		}
		if (bOk)
		{
			FTransform P = CS.GetComponentSpaceTransform(Pelvis);
			float Rise = 0.f;
			const float Tall = FMath::Max(StandTall, MatchTall);
			if (Tall > 0.1f)
			{
				// Round 6 (main): standing still, up out of the clip's half squat - as far as the shorter-reaching leg allows
				// with its knee still a little soft.
				Rise = Tall;
				for (int32 i = 0; i < 2; ++i)
				{
					const FVector Hip = CS.GetComponentSpaceTransform(Find(Legs[i].Thigh)).GetLocation(), Knee = CS.GetComponentSpaceTransform(Find(Legs[i].Calf)).GetLocation();
					const FVector Foot = CS.GetComponentSpaceTransform(Find(Legs[i].Foot)).GetLocation();
					const float Len = float(FVector::Dist(Hip, Knee) + FVector::Dist(Knee, Foot)) * 0.975f;
					const FVector To = FootAt[i] + FVector(0.f, 0.f, Legs[i].Off);
					const float Flat = float(FVector::Dist2D(Hip, To));
					Rise = FMath::Min(Rise, FMath::Sqrt(FMath::Max(Len * Len - Flat * Flat, 0.f)) - float(Hip.Z + PelvisDrop - To.Z));
				}
				Rise = FMath::Max(Rise, 0.f);
			}
			if (MatchW > 0.f)
			{
				// (Eased: a stride at full reach would pull him down at every step.)
				MatchRise = FMath::FInterpTo(MatchRise, Rise, FMath::Min(ProxyDelta, 0.1f), 8.f);
				Rise = MatchRise;
			}
			if (MatchW > 0.f)
			{
				// (Pulling up and standing, gun low: the hips in over the feet. The clips keep them well back and bow the chest
				// forward for balance; with the back straight he sat on air.)
				const float Over = FMath::Clamp(static_cast<float>((FootAt[0].Y + FootAt[1].Y) * 0.5 + 5.0 - P.GetLocation().Y), 0.f, 14.f) * MatchOver;
				MatchHips = FMath::FInterpTo(MatchHips, Over, FMath::Min(ProxyDelta, 0.1f), 8.f);
				P.AddToTranslation(FVector(0.f, MatchHips, 0.f));
			}
			P.AddToTranslation(FVector(0.f, 0.f, PelvisDrop + Rise));
			TArray<FBoneTransform> SetP = { FBoneTransform(Pelvis, P) };
			CS.SafeSetCSBoneTransforms(SetP);
			for (int32 i = 0; i < 2; ++i)
			{
				const FCompactPoseBoneIndex A = Find(Legs[i].Thigh), B = Find(Legs[i].Calf), C = Find(Legs[i].Foot);
				FTransform TA = CS.GetComponentSpaceTransform(A);
				FTransform TB = CS.GetComponentSpaceTransform(B);
				FTransform TC = CS.GetComponentSpaceTransform(C);
				const FQuat FootRot = TC.GetRotation();
				const FVector Effector = FootAt[i] + FVector(0.f, 0.f, Legs[i].Off);
				// (The knee stays in the plane the animation bent it in, pushed a little forward so it never locks back.)
				const FVector Hint = TB.GetLocation() + KneeIn[i] + (TB.GetLocation() - (TA.GetLocation() + TC.GetLocation()) * 0.5f).GetSafeNormal() * 20.f;
				AnimationCore::SolveTwoBoneIK(TA, TB, TC, Hint, Effector, false, 1.0, 1.0);
				// (The foot keeps its own angle to the ground - and the ground may slope: the sole lies along it while the foot is
				// down, and lets go of it as it lifts.)
				const float Down = 1.f - FMath::SmoothStep(14.f, 26.f, float(FootAt[i].Z));
				const FQuat Lie = FQuat::Slerp(FQuat::Identity, FQuat::FindBetweenNormals(FVector::UpVector, i == 0 ? GroundL : GroundR), Down * FMath::Clamp(CVarZSFootLie.GetValueOnAnyThread(), 0.f, 1.f));
				TC.SetRotation((Lie * FootTurn[i] * FootRot).GetNormalized());
				TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
				CS.SafeSetCSBoneTransforms(Set);
			}
		}
	}

	const float ElbowFollow = FMath::Clamp(CVarZSGripElbowFollow.GetValueOnAnyThread(), 0.f, 1.f);
	// The owner, 20 Dec: "his elbow is in the sky ... his shoulder looks dislocated. His elbow needs to be inside near his
	// hip, his shoulders down and relaxed." The elbows now hang: each arm's elbow is drawn down under the line from the
	// shoulder to the hand and in toward the ribs, the way a soldier holds a rifle with the shoulders dropped, and no
	// longer follows the clip's own elbow (which swung in and out with every running stride) or the old "keep the wrist
	// straight" pull (zs.Grip.ElbowFollow, now 0), which lifted the firing elbow out level with the shoulder.
	const float ElbowDownR = FMath::Clamp(CVarZSGripElbowDown.GetValueOnAnyThread(), 0.f, 1.f);
	const float ElbowDownL = FMath::Clamp(CVarZSGripElbowDownL.GetValueOnAnyThread(), 0.f, 1.f);
	const float ElbowIn = FMath::Clamp(CVarZSGripElbowIn.GetValueOnAnyThread(), -1.f, 1.f);
	FVector ChestCS = FVector::ZeroVector;
	{
		const FCompactPoseBoneIndex Sp = Find(TEXT("spine_03"));
		if (Sp.GetInt() != INDEX_NONE) { ChestCS = CS.GetComponentSpaceTransform(Sp).GetLocation(); }
	}
	// The shoulders down: each collarbone turned so the shoulder joint drops (zs.Grip.ShoulderDrop degrees) before the
	// arms reach for the gun - the aiming clips carry the shoulders shrugged up round the ears.
	// (Round 6, main: less of it as the posture above has already taken the shrug out.)
	const float ShoulderDrop = FMath::Clamp(CVarZSGripShoulderDrop.GetValueOnAnyThread(), 0.f, 20.f) * (1.f - 0.75f * PostureNow);
	auto DropShoulder = [&CS, &Find](const TCHAR* Clav, const TCHAR* Upper, float Deg)
	{
		const FCompactPoseBoneIndex Cl = Find(Clav), Up = Find(Upper);
		if (Deg < 0.1f || Cl.GetInt() == INDEX_NONE || Up.GetInt() == INDEX_NONE)
		{
			return;
		}
		FTransform TCl = CS.GetComponentSpaceTransform(Cl);
		const FVector Out = CS.GetComponentSpaceTransform(Up).GetLocation() - TCl.GetLocation();
		const FVector Axis = FVector::CrossProduct(Out, FVector(0.f, 0.f, -1.f)).GetSafeNormal();
		if (Axis.IsNearlyZero())
		{
			return;
		}
		TCl.SetRotation((FQuat(Axis, FMath::DegreesToRadians(Deg)) * TCl.GetRotation()).GetNormalized());
		TArray<FBoneTransform> Set = { FBoneTransform(Cl, TCl) };
		CS.SafeSetCSBoneTransforms(Set);
	};
	if (IK.RightAlpha > 0.001f)
	{
		// The firing shoulder: all the way down with the gun low, less once it is up at the cheek, where the butt sits in the
		// shoulder (the same hand-height blend as the elbow's, below).
		float RightDrop = ShoulderDrop;
		const FCompactPoseBoneIndex UpR = Find(TEXT("upperarm_r"));
		if (UpR.GetInt() != INDEX_NONE)
		{
			const float HandDrop = CS.GetComponentSpaceTransform(UpR).GetLocation().Z - IK.Right.Z;
			const float Low = FMath::Clamp((HandDrop - 18.f) / 22.f, 0.f, 1.f);
			RightDrop = FMath::Lerp(FMath::Min(ShoulderDrop, FMath::Clamp(CVarZSGripShoulderDropAim.GetValueOnAnyThread(), 0.f, 20.f)), ShoulderDrop, Low);
		}
		DropShoulder(TEXT("clavicle_r"), TEXT("upperarm_r"), RightDrop * FMath::Clamp(IK.RightAlpha, 0.f, 1.f));
	}
	if (IK.LeftAlpha > 0.001f) { DropShoulder(TEXT("clavicle_l"), TEXT("upperarm_l"), ShoulderDrop * 0.6f * FMath::Clamp(IK.LeftAlpha, 0.f, 1.f)); }
	// (Which way each elbow folds with the hand low: zs.Grip.PoleL / PoleR, "back out down". The mesh faces +Y, his left +X.)
	auto PoleOf = [](const TAutoConsoleVariable<FString>& Var, float OutSign)
	{
		TArray<FString> Parts;
		Var.GetValueOnAnyThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		return Parts.Num() < 3 ? FVector::ZeroVector : FVector(OutSign * FCString::Atof(*Parts[1]), -FCString::Atof(*Parts[0]), -FCString::Atof(*Parts[2])).GetSafeNormal();
	};
	auto Solve = [&CS, &Find, &ChestCS, ElbowIn](const TCHAR* Upper, const TCHAR* Lower, const TCHAR* Hand, const FVector& Target, float Alpha, const FVector& HandAlong, float ElbowFollow, float ElbowDown, float ElbowAngle, float ElbowBack, float ElbowOut, const FVector& Pole) -> float
	{
		const FCompactPoseBoneIndex A = Find(Upper), B = Find(Lower), C = Find(Hand);
		if (Alpha <= 0.001f || A.GetInt() == INDEX_NONE || B.GetInt() == INDEX_NONE || C.GetInt() == INDEX_NONE)
		{
			return 0.f;
		}
		FTransform TA = CS.GetComponentSpaceTransform(A);
		FTransform TB = CS.GetComponentSpaceTransform(B);
		FTransform TC = CS.GetComponentSpaceTransform(C);
		const FVector Effector = FMath::Lerp(TC.GetLocation(), Target, FMath::Clamp(Alpha, 0.f, 1.f));
		// Elbow keeps the side the animation put it on, nudged down so it never flips up.
		FVector Hint = TB.GetLocation() + FVector(0.f, 0.f, -12.f);
		// (The old pull toward where a straight wrist would put the elbow, kept for comparison: zs.Grip.ElbowFollow.)
		if (ElbowFollow > 0.01f && !HandAlong.IsNearlyZero())
		{
			const float Fore = FVector::Dist(TB.GetLocation(), TC.GetLocation());
			const FVector Straight = Effector - HandAlong.GetSafeNormal() * Fore;
			Hint = FMath::Lerp(Hint, Straight, ElbowFollow);
		}
		if (ElbowDown > 0.01f)
		{
			// Hanging: half way from the shoulder to the hand, then an upper arm's length down - tipped out to the side by
			// ElbowAngle degrees (0 = straight down, 90 = out level with the shoulder, the old "elbow in the sky") - and a
			// share of that in toward the chest. The elbow folds into that side of the reach.
			// (Straight down, 20 Dec, first try: with the hand at the cheek the upper arm hung plumb and the forearm came
			// back up past the chest, and the shoulder plate wrung round. Real shooters hold it about 45 degrees down.)
			const FVector Shoulder = TA.GetLocation();
			const float UpperLen = FMath::Max(FVector::Dist(Shoulder, TB.GetLocation()), 10.f);
			FVector In = ChestCS - Shoulder;
			In.Z = 0.f;
			In = In.GetSafeNormal();
			// (With the hand low - the gun at the ready or at the hip, crouched, walking - the elbow hangs nearly at the side: a
			// review, 20 Dec, saw it still winged 45 degrees off the ribs there. The full angle only as the hand comes up to the
			// shoulder, the gun shouldered.)
			const float HandDrop = Shoulder.Z - Effector.Z;
			const float Low = FMath::Clamp((HandDrop - 18.f) / 22.f, 0.f, 1.f);
			const float UseAngle = FMath::Lerp(ElbowAngle, FMath::Min(ElbowAngle, CVarZSGripElbowAngleLow.GetValueOnAnyThread()), Low);
			const float Ang = FMath::DegreesToRadians(FMath::Clamp(UseAngle, 0.f, 90.f));
			const FVector Dir = FVector(0.f, 0.f, -FMath::Cos(Ang)) - In * FMath::Sin(Ang);
			// (Round 6, IK.ElbowBack: the gun at the hip or under the arm - the elbow goes back behind the ribs, the forearm
			// along the gun, not out to the side. The mesh faces +Y.)
			const FVector Hang = (Shoulder + Effector) * 0.5f + Dir * UpperLen + In * (UpperLen * ElbowIn) + FVector(0.f, -UpperLen * 1.5f * FMath::Clamp(ElbowBack, 0.f, 1.f) * FMath::Clamp(CVarZSGripElbowBack.GetValueOnAnyThread(), 0.f, 2.f), 0.f)
				- In * (UpperLen * 1.2f * FMath::Clamp(ElbowOut, 0.f, 1.5f) * FMath::Clamp((float(FVector::Dist(Shoulder, Effector)) / (UpperLen + float(FVector::Dist(TB.GetLocation(), TC.GetLocation())) + 1.f) - 0.62f) / 0.25f, 0.f, 1.f));   // (round 6: the support elbow out to its own side, so the forearm comes to a gun at the hip from beside and below, not across the top of it)
			Hint = FMath::Lerp(Hint, Hang, ElbowDown);
			// Round 6 (main): with the hand low. The owner, 21 Dec: "why is his left arm inverted ... bending all the way to
			// the right". "Down" says nothing about which way an arm folds when the hand itself hangs down in front: the hint
			// then lay along the reach and what was left of it - the clip's elbow, the turned chest - put the support elbow
			// across his chest with the forearm over the top of the gun. So the way the elbow folds is given outright - down,
			// back and out to its own side - and squared to the line from the shoulder to the hand, so it holds for any reach.
			if (Pole.SizeSquared() > 0.01f)
			{
				const FVector Reach = (Effector - Shoulder).GetSafeNormal();
				const FVector Fold = Pole - Reach * FVector::DotProduct(Pole, Reach);
				if (Fold.SizeSquared() > 0.0025f)
				{
					Hint = FMath::Lerp(Hint, (Shoulder + Effector) * 0.5f + Fold.GetSafeNormal() * (UpperLen * 2.f), Low);
				}
			}
		}
		// (A grip just out of the arm's reach: a few per cent of stretch keeps the hand on it instead of short of it -
		// zs.Grip.Stretch; the owner, 20 Dec: the shooting hand always on the handle, at the trigger.)
		const float Stretch = FMath::Clamp(CVarZSGripStretch.GetValueOnAnyThread(), 1.f, 1.15f);
		AnimationCore::SolveTwoBoneIK(TA, TB, TC, Hint, Effector, Stretch > 1.001f, 1.0, Stretch);
		TArray<FBoneTransform> Set = { FBoneTransform(A, TA), FBoneTransform(B, TB), FBoneTransform(C, TC) };
		CS.SafeSetCSBoneTransforms(Set);
		return FVector::Dist(TC.GetLocation(), Effector);
	};
	// (The shooting hand settled on its grip for a straight wrist, from where the elbow came out last.)
	FZSBodyHandIK Settled = IK;
	const bool bFitRight = IK.RightFit != 0 && IK.RightWrap.Alpha > 0.5f && IK.RightAlpha > 0.5f;
	auto RightElbow = [&CS, &Find]()
	{
		const FCompactPoseBoneIndex E = Find(TEXT("lowerarm_r"));
		return E.GetInt() == INDEX_NONE ? FVector::ZeroVector : CS.GetComponentSpaceTransform(E).GetLocation();
	};
	if (!bFitRight) { RightFit = ZSHandGrip::FFit(); }
	else { ZSHandGrip::PlaceRight(Settled, RightFit); }
	RightGap = Solve(TEXT("upperarm_r"), TEXT("lowerarm_r"), TEXT("hand_r"), Settled.Right, IK.RightAlpha, IK.RightFingers, ElbowFollow, ElbowDownR, CVarZSGripElbowAngle.GetValueOnAnyThread(), IK.ElbowBack, 0.f, PoleOf(CVarZSGripPoleR, -1.f));
	if (bFitRight) { ZSHandGrip::EaseRight(IK, RightElbow(), FMath::Min(ProxyDelta, 0.1f), RightFit); }
	// (Round 5, zs.Grip.LeftSlide: where the support arm cannot reach its hold - the gun low at the hip, a long handguard -
	// the hand comes back along what it holds, toward the receiver, just far enough to reach, and the fingers close there:
	// on the gun, not short of it in the air. The owner: the hands on the gun, always.)
	FVector LeftTarget = IK.Left;
	FZSHandWrap LeftWrapUse = IK.LeftWrap;
	LeftSlid = 0.f;
	if (IK.LeftAlpha > 0.5f && IK.LeftSlideMax > 0.1f && IK.LeftWrap.Alpha > 0.5f)
	{
		const FCompactPoseBoneIndex SA = Find(TEXT("upperarm_l")), SB = Find(TEXT("lowerarm_l")), SC = Find(TEXT("hand_l"));
		if (SA.GetInt() != INDEX_NONE && SB.GetInt() != INDEX_NONE && SC.GetInt() != INDEX_NONE)
		{
			const FVector Sh = CS.GetComponentSpaceTransform(SA).GetLocation();
			const FVector El = CS.GetComponentSpaceTransform(SB).GetLocation();
			const float Reach = (FVector::Dist(Sh, El) + FVector::Dist(El, CS.GetComponentSpaceTransform(SC).GetLocation())) * 0.995f;
			FVector Back = -IK.LeftWrap.Axis.GetSafeNormal();
			if (FVector::DotProduct(Back, IK.Gun.GetAxisX()) > 0.f) { Back = -Back; }   // (toward the butt)
			float Best = 0.f, BestD = FVector::Dist(Sh, LeftTarget);
			for (float S = 0.5f; BestD > Reach && S <= IK.LeftSlideMax + 0.01f; S += 0.5f)
			{
				const float D = FVector::Dist(Sh, LeftTarget + Back * S);
				if (D < BestD) { BestD = D; Best = S; }
			}
			LeftSlid = Best;
			LeftTarget += Back * Best;
			LeftWrapUse.Point += Back * Best;
			// (zs.Grip.LeftShoulderReach: still short - the MG 42 fired from the hip - the support shoulder comes forward
			// toward the hold, as a man's does reaching: the collarbone turned a few degrees, no further than it needs.)
			const FCompactPoseBoneIndex Cl = Find(TEXT("clavicle_l"));
			const float MaxDeg = FMath::Clamp(CVarZSGripLeftShoulderReach.GetValueOnAnyThread(), 0.f, 25.f);
			if (BestD > Reach && MaxDeg > 0.5f && Cl.GetInt() != INDEX_NONE)
			{
				FTransform TCl = CS.GetComponentSpaceTransform(Cl);
				const FVector Out = Sh - TCl.GetLocation();
				const FVector Axis = FVector::CrossProduct(Out, LeftTarget - TCl.GetLocation()).GetSafeNormal();
				if (!Axis.IsNearlyZero())
				{
					float Deg = 0.f;
					for (float D = 1.f; D <= MaxDeg + 0.01f; D += 1.f)
					{
						Deg = D;
						if (FVector::Dist(TCl.GetLocation() + FQuat(Axis, FMath::DegreesToRadians(D)).RotateVector(Out), LeftTarget) <= Reach) { break; }
					}
					TCl.SetRotation((FQuat(Axis, FMath::DegreesToRadians(Deg)) * TCl.GetRotation()).GetNormalized());
					TArray<FBoneTransform> Set = { FBoneTransform(Cl, TCl) };
					CS.SafeSetCSBoneTransforms(Set);
				}
			}
		}
	}
	// (The support arm half as far: a review saw the left elbow flare up to the chin at the full setting.)
	FZSBodyHandIK Held = Settled;
	Held.Left = LeftTarget;
	const FZSBodyHandIK Given = Held;
	auto ElbowNow = [&CS, &Find]()
	{
		const FCompactPoseBoneIndex E = Find(TEXT("lowerarm_l"));
		return E.GetInt() == INDEX_NONE ? FVector::ZeroVector : CS.GetComponentSpaceTransform(E).GetLocation();
	};
	const bool bFit = IK.LeftFit != 0 && IK.LeftWrap.Alpha > 0.5f && IK.LeftAlpha > 0.5f;
	if (!bFit) { LeftFit = ZSHandGrip::FFit(); }
	else
	{
		// (The first time, twice over: the arm to the hold as given, the turn from where the elbow came out.)
		if (!LeftFit.bSet)
		{
			for (int32 i = 0; i < 3; ++i)
			{
				Solve(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), Held.Left, IK.LeftAlpha, Held.LeftFingers, ElbowFollow * 0.5f, ElbowDownL, CVarZSGripElbowAngleL.GetValueOnAnyThread(), 0.f, IK.ElbowBack * FMath::Clamp(CVarZSGripLeftElbowOut.GetValueOnAnyThread(), 0.f, 1.5f), PoleOf(CVarZSGripPoleL, 1.f));
				LeftFit.bSet = false;
				ZSHandGrip::EaseLeft(Given, LeftWrapUse, ElbowNow(), 1.f, LeftFit);
				Held = Given;
				ZSHandGrip::PlaceLeft(Held, LeftWrapUse, LeftFit);
			}
		}
		else { ZSHandGrip::PlaceLeft(Held, LeftWrapUse, LeftFit); }
		LeftTarget = Held.Left;
	}
	LeftGap = Solve(TEXT("upperarm_l"), TEXT("lowerarm_l"), TEXT("hand_l"), LeftTarget, IK.LeftAlpha, IK.LeftFingers, ElbowFollow * 0.5f, ElbowDownL, CVarZSGripElbowAngleL.GetValueOnAnyThread(), 0.f, IK.ElbowBack * FMath::Clamp(CVarZSGripLeftElbowOut.GetValueOnAnyThread(), 0.f, 1.5f), PoleOf(CVarZSGripPoleL, 1.f));

	if (bFit) { ZSHandGrip::EaseLeft(Given, LeftWrapUse, ElbowNow(), FMath::Min(ProxyDelta, 0.1f), LeftFit); }
	Held.RightWrap = Settled.RightWrap;
	Held.TriggerGap = 0.f;
	ZSHandGrip::Apply(CS, Held, LeftWrapUse);
	TriggerOff = IK.OnTrigger > 0.98f ? Held.TriggerGap : 0.f;   // (on its way there it is not yet a fault)
	FCSPose<FCompactPose>::ConvertComponentPosesToLocalPoses(CS, Output.Pose);
}
