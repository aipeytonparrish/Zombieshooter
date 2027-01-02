#include "Animation/ZSMotionMatch.h"
#include "Zombieshooter.h"
#include "Animation/AnimSequence.h"
#include "Animation/Skeleton.h"
#include "Engine/StreamableManager.h"
#include "HAL/IConsoleManager.h"
#include "Math/VectorRegister.h"
#include "Misc/CoreDelegates.h"

// Round 9 (motion-r9): the soldiers' motion matching - see ZSMotionMatch.h. Game thread only, but for the clips themselves,
// which the animation workers sample as they do every other clip.

static TAutoConsoleVariable<FString> CVarZSMMWeights(TEXT("zs.Soldier.MMWeights"), TEXT("0.8 0.7 1 1.2 1.2"),
	TEXT("Motion matching: how much each part of the match counts - where the feet are, how fast they go, the body's speed, where he will be, which way he will face. Read when the set is built."));
static TAutoConsoleVariable<float> CVarZSMMStay(TEXT("zs.Soldier.MMStay"), 0.25f,
	TEXT("Motion matching: how much better another moment has to be before he leaves the clip he is in (higher = fewer changes, slower to react)."));
static TAutoConsoleVariable<float> CVarZSMMSearch(TEXT("zs.Soldier.MMSearch"), 0.1f,
	TEXT("Motion matching: seconds between looks for a better moment, a man near you (three times as long for the far ones)."));

namespace ZSMotionMatch
{
namespace
{
	const TCHAR* Folder = TEXT("/Game/RifleMotionMatchingLoco/Animation/");
	const TCHAR* const Names[] = {
		TEXT("StandIdle/Stand_Aim_Idle_01"), TEXT("StandIdle/Stand_Aim_Turn_L180"), TEXT("StandIdle/Stand_Aim_Turn_L45"),
		TEXT("StandIdle/Stand_Aim_Turn_L90"), TEXT("StandIdle/Stand_Aim_Turn_R180"), TEXT("StandIdle/Stand_Aim_Turn_R45"),
		TEXT("StandIdle/Stand_Aim_Turn_R90"), TEXT("StandIdle/Stand_Tense_Idle_01"), TEXT("StandIdle/Stand_Tense_Turn_L180"),
		TEXT("StandIdle/Stand_Tense_Turn_L90"), TEXT("StandIdle/Stand_Tense_Turn_R180"), TEXT("StandIdle/Stand_Tense_Turn_R90"),
		TEXT("StandRun/Stand_Aim_Run_Loop_B"), TEXT("StandRun/Stand_Aim_Run_Loop_BL"), TEXT("StandRun/Stand_Aim_Run_Loop_Fwd"),
		TEXT("StandRun/Stand_Aim_Run_Loop_LL"), TEXT("StandRun/Stand_Aim_Run_Loop_LR"), TEXT("StandRun/Stand_Aim_Run_Loop_RL"),
		TEXT("StandRun/Stand_Aim_Run_Loop_RR"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_F_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_F_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_B_LL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_LL_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_LR_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_B_LR_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_RL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_RL_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_B_RR_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_B_RR_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_B_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_F_B_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_LL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_LL_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_F_LR_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_LR_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_RL_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_F_RL_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_RR_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_F_RR_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_LL_B_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LL_B_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LL_F_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_LL_F_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LL_RL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LL_RL_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_LL_RR_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LR_B_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LR_F_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_LR_F_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LR_RL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_LR_RR_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_RL_B_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RL_F_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RL_F_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_RL_LL_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RL_LR_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RR_B_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_RR_B_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RR_LL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RR_LL_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Pivot_RR_LR_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Pivot_RR_LR_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Reface_Start_B_L180"), TEXT("StandRun/Stand_Aim_Run_Reface_Start_B_L90"),
		TEXT("StandRun/Stand_Aim_Run_Reface_Start_B_R180"), TEXT("StandRun/Stand_Aim_Run_Reface_Start_B_R90"),
		TEXT("StandRun/Stand_Aim_Run_Reface_Start_F_L180"), TEXT("StandRun/Stand_Aim_Run_Reface_Start_F_L90"),
		TEXT("StandRun/Stand_Aim_Run_Reface_Start_F_R180"), TEXT("StandRun/Stand_Aim_Run_Reface_Start_F_R90"), TEXT("StandRun/Stand_Aim_Run_Start_B_LFoot"),
		TEXT("StandRun/Stand_Aim_Run_Start_B_RFoot"), TEXT("StandRun/Stand_Aim_Run_Start_F_LFoot"), TEXT("StandRun/Stand_Aim_Run_Start_F_RFoot"),
		TEXT("StandRun/Stand_Aim_Run_Start_LL_LFoot"), TEXT("StandRun/Stand_Aim_Run_Start_LR_LFoot"), TEXT("StandRun/Stand_Aim_Run_Start_RL_LFoot"),
		TEXT("StandRun/Stand_Aim_Run_Start_RL_RFoot"), TEXT("StandRun/Stand_Aim_Run_Start_RR_RFoot"), TEXT("StandRun/Stand_Aim_Run_Stop_B_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Stop_B_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_F_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_F_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Stop_LL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_LL_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_LR_Lfoot"),
		TEXT("StandRun/Stand_Aim_Run_Stop_LR_Rfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_RL_Lfoot"), TEXT("StandRun/Stand_Aim_Run_Stop_RL_Rfoot"),
		TEXT("StandRun/Stand_Aim_Run_Stop_RR_Rfoot"), TEXT("StandRun/Stand_Shuffle_Aim_Run_LL_to_LR_LFoot"),
		TEXT("StandRun/Stand_Shuffle_Aim_Run_LR_to_LL_LFoot"), TEXT("StandRun/Stand_Shuffle_Aim_Run_RL_to_RR_RFoot"),
		TEXT("StandRun/Stand_Shuffle_Aim_Run_RR_to_RL_RFoot"), TEXT("StandRun/Stand_Tense_Run_Loop_Fwd"), TEXT("StandRun/Stand_Tense_Run_Start_L180"),
		TEXT("StandRun/Stand_Tense_Run_Start_L90"), TEXT("StandRun/Stand_Tense_Run_Start_LFoot"), TEXT("StandRun/Stand_Tense_Run_Start_R180"),
		TEXT("StandRun/Stand_Tense_Run_Start_R90"), TEXT("StandRun/Stand_Tense_Run_Start_RFoot"), TEXT("StandRun/Stand_Tense_Run_Stop_LFoot"),
		TEXT("StandRun/Stand_Tense_Run_Stop_RFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_L180_LFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_L180_RFoot"),
		TEXT("StandRun/Stand_Tense_Run_Turn_L90_LFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_L90_RFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_R180_LFoot"),
		TEXT("StandRun/Stand_Tense_Run_Turn_R180_RFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_R90_LFoot"), TEXT("StandRun/Stand_Tense_Run_Turn_R90_RFoot"),
		TEXT("StandRun/Stand_Tense_Walk_to_Run_LFoot"), TEXT("StandRun/Stand_Tense_Walk_to_Run_RFoot"), TEXT("StandSprint/Stand_Tense_Sprint_Loop_Fwd"),
		TEXT("StandSprint/Stand_Tense_Sprint_Start_L180"), TEXT("StandSprint/Stand_Tense_Sprint_Start_L90"),
		TEXT("StandSprint/Stand_Tense_Sprint_Start_LFoot"), TEXT("StandSprint/Stand_Tense_Sprint_Start_R180"),
		TEXT("StandSprint/Stand_Tense_Sprint_Start_R90"), TEXT("StandSprint/Stand_Tense_Sprint_Start_RFoot"),
		TEXT("StandSprint/Stand_Tense_Sprint_Stop_LFoot"), TEXT("StandSprint/Stand_Tense_Sprint_Stop_RFoot"),
		TEXT("StandSprint/Stand_Tense_Walk_to_Sprint_LFoot"), TEXT("StandSprint/Stand_Tense_Walk_to_Sprint_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Loop_B"),
		TEXT("StandWalk/Stand_Aim_Walk_Loop_Fwd"), TEXT("StandWalk/Stand_Aim_Walk_Loop_LL"), TEXT("StandWalk/Stand_Aim_Walk_Loop_LR"),
		TEXT("StandWalk/Stand_Aim_Walk_Loop_RL"), TEXT("StandWalk/Stand_Aim_Walk_Loop_RR"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_F_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_F_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_LL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_LR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_LR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_RL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_RL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_RR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_B_RR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_B_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_LL_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_LL_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_LR_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_LR_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_RL_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_RL_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_F_RR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_B_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_B_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_F_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_F_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_RL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_RL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_RR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LL_RR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_B_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_B_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_F_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_F_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_RL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_RL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_RR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_LR_RR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_B_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_B_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_F_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_F_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_LL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_LL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_LR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RL_LR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_B_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_B_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_F_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_F_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_LL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_LL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_LR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Pivot_RR_LR_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_B_L180"), TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_B_L90"),
		TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_B_R180"), TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_B_R90"),
		TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_F_L180"), TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_F_L90"),
		TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_F_R180"), TEXT("StandWalk/Stand_Aim_Walk_Reface_Start_F_R90"),
		TEXT("StandWalk/Stand_Aim_Walk_Start_BL_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_BR_LFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_BR_RFoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Start_B_LFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_B_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_F_LFoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Start_F_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_LL_LFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_LR_LFoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Start_RL_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Start_RR_RFoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_B_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Stop_B_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_F_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_F_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Stop_LL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_LL_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_LR_Lfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Stop_LR_Rfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_RL_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_RL_Rfoot"),
		TEXT("StandWalk/Stand_Aim_Walk_Stop_RR_Lfoot"), TEXT("StandWalk/Stand_Aim_Walk_Stop_RR_Rfoot"),
		TEXT("StandWalk/Stand_Shuffle_Aim_Walk_LL_to_LR_LFoot"), TEXT("StandWalk/Stand_Shuffle_Aim_Walk_LL_to_LR_RFoot"),
		TEXT("StandWalk/Stand_Shuffle_Aim_Walk_LR_to_LL_LFoot"), TEXT("StandWalk/Stand_Shuffle_Aim_Walk_LR_to_LL_RFoot"),
		TEXT("StandWalk/Stand_Shuffle_Aim_Walk_RL_to_RR_LFoot"), TEXT("StandWalk/Stand_Shuffle_Aim_Walk_RR_to_RL_RFoot"),
		TEXT("StandWalk/Stand_Tense_Run_to_Walk_LFoot"), TEXT("StandWalk/Stand_Tense_Run_to_Walk_RFoot"), TEXT("StandWalk/Stand_Tense_Walk_Loop_Fwd"),
		TEXT("StandWalk/Stand_Tense_Walk_Start_L180"), TEXT("StandWalk/Stand_Tense_Walk_Start_L90"), TEXT("StandWalk/Stand_Tense_Walk_Start_LFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Start_R180"), TEXT("StandWalk/Stand_Tense_Walk_Start_R90"), TEXT("StandWalk/Stand_Tense_Walk_Start_RFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Stop_LFoot"), TEXT("StandWalk/Stand_Tense_Walk_Stop_RFoot"), TEXT("StandWalk/Stand_Tense_Walk_Turn_L180_LFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Turn_L180_RFoot"), TEXT("StandWalk/Stand_Tense_Walk_Turn_L90_LFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Turn_L90_RFoot"), TEXT("StandWalk/Stand_Tense_Walk_Turn_R180_LFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Turn_R180_RFoot"), TEXT("StandWalk/Stand_Tense_Walk_Turn_R90_LFoot"),
		TEXT("StandWalk/Stand_Tense_Walk_Turn_R90_RFoot"), TEXT("CrouchIdle/Crouch_Aim_Idle_01"), TEXT("CrouchIdle/Crouch_Aim_Turn_L180"),
		TEXT("CrouchIdle/Crouch_Aim_Turn_L90"), TEXT("CrouchIdle/Crouch_Aim_Turn_R180"), TEXT("CrouchIdle/Crouch_Aim_Turn_R90"),
		TEXT("CrouchIdle/Crouch_Tense_Idle_01"), TEXT("CrouchIdle/Crouch_Tense_Turn_L180"), TEXT("CrouchIdle/Crouch_Tense_Turn_L90"),
		TEXT("CrouchIdle/Crouch_Tense_Turn_R180"), TEXT("CrouchIdle/Crouch_Tense_Turn_R90"), TEXT("CrouchRun/Crouch_Tense_Run_Loop_Fwd"),
		TEXT("CrouchRun/Crouch_Tense_Run_Start_L180_LFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Start_L90_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Start_LFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Start_R180_RFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Start_R90_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Start_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Stop_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Stop_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Turn_L180_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Turn_L180_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Turn_L90_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Turn_L90_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Turn_R180_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Turn_R180_RFoot"), TEXT("CrouchRun/Crouch_Tense_Run_Turn_R90_LFoot"),
		TEXT("CrouchRun/Crouch_Tense_Run_Turn_R90_RFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_B"), TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_Fwd"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_LL"), TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_LR"), TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_RL"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Loop_RR"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_F_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_LL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_LL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_LR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_LR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_RL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_RL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_RR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_B_RR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_LL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_LL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_LR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_LR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_RL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_RL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_RR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_F_RR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_F_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_RL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_RL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_RR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LL_RR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_F_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_RL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_RL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_RR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_LR_RR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_F_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_LL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_LL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_LR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RL_LR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_F_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_LL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_LL_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_LR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Pivot_RR_LR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_B_L180"), TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_B_L90"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_B_R180"), TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_B_R90"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_F_L180"), TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_F_L90"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_F_R180"), TEXT("CrouchWalk/Crouch_Aim_Walk_Reface_Start_F_R90"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Start_B_LFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Start_B_RFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Start_F_LFoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Start_F_RFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Start_LL_LFoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Start_LR_LFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Start_RL_RFoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Start_RR_RFoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_B_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_B_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_F_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_F_Rfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_LL_Lfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_LL_Rfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_LR_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_LR_Rfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_RL_Lfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_RL_Rfoot"), TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_RR_Lfoot"),
		TEXT("CrouchWalk/Crouch_Aim_Walk_Stop_RR_Rfoot"), TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_LL_to_LR_LFoot"),
		TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_LL_to_LR_RFoot"), TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_LR_to_LL_LFoot"),
		TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_LR_to_LL_RFoot"), TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_RL_to_RR_LFoot"),
		TEXT("CrouchWalk/Crouch_Shuffle_Aim_Walk_RR_to_RL_RFoot"), TEXT("CrouchWalk/Crouch_Tense_Run_to_Walk_LFoot"),
		TEXT("CrouchWalk/Crouch_Tense_Run_to_Walk_RFoot"), TEXT("CrouchWalk/Crouch_Tense_Walk_Loop_Fwd"), TEXT("CrouchWalk/Crouch_Tense_Walk_Start_L180_LF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Start_L90_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Start_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Start_R180_RF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Start_R90_RF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Start_RF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Stop_LF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Stop_RF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_L180_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_L180_RF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_L90_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_L90_RF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_R180_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_R180_RF"),
		TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_R90_LF"), TEXT("CrouchWalk/Crouch_Tense_Walk_Turn_R90_RF")
	};

	TArray<FClip> Clips;
	TArray<int32> ByStance[static_cast<int32>(EStance::Count)];
	TArray<float> Rows;        // (Dims a row, weighted: a match is a plain sum of squares)
	float Mean[Dims] = {};
	float Scale[Dims] = {};
	enum class EPhase : uint8 { Off, Loading, Sampling, Ready, Failed };
	EPhase Phase = EPhase::Off;
	int32 NextName = 0;
	double SampleMs = 0.0;
	TSharedPtr<FStreamableHandle> Handle;   // (keeps the clips in memory)
	double CostMs = 0.0;
	int32 CostSearches = 0;

	FStreamableManager& Streamable()
	{
		static FStreamableManager M;
		return M;
	}

	/** The mesh faces +Y and its left is +X: component space to X forward, Y right. */
	FVector2f Flat(const FVector& V)
	{
		return FVector2f(static_cast<float>(V.Y), static_cast<float>(-V.X));
	}

	/** A flat vector turned by a yaw (degrees, + = right). */
	FVector2f Turn(const FVector2f& V, float Deg)
	{
		float S, C;
		FMath::SinCos(&S, &C, FMath::DegreesToRadians(Deg));
		return FVector2f(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}

	EKind KindOf(const FString& N)
	{
		if (N.Contains(TEXT("_Idle_"))) { return EKind::Idle; }
		if (N.Contains(TEXT("_Loop"))) { return EKind::Loop; }
		if (N.Contains(TEXT("_Stop"))) { return EKind::Stop; }
		if (N.Contains(TEXT("_Pivot")) || N.Contains(TEXT("Shuffle")) || N.Contains(TEXT("Run_Turn")) || N.Contains(TEXT("Walk_Turn"))) { return EKind::Pivot; }
		if (N.Contains(TEXT("_Turn_"))) { return EKind::Turn; }
		return EKind::Start;
	}

	/** Reads one clip into rows (not yet weighted). */
	void Sample(const UAnimSequence* Seq, const FString& Name)
	{
		const USkeleton* Skel = Seq ? Seq->GetSkeleton() : nullptr;
		if (!Skel || Seq->GetPlayLength() < 0.2f)
		{
			return;
		}
		const FReferenceSkeleton& Ref = Skel->GetReferenceSkeleton();
		// (Each foot's chain down from the hips; the root is read on its own.)
		static const TCHAR* const Chain[2][5] = {
			{ TEXT("pelvis"), TEXT("thigh_l"), TEXT("calf_l"), TEXT("foot_l"), TEXT("ball_l") },
			{ TEXT("pelvis"), TEXT("thigh_r"), TEXT("calf_r"), TEXT("foot_r"), TEXT("ball_r") } };
		int32 Bone[2][5];
		for (int32 f = 0; f < 2; ++f)
		{
			for (int32 b = 0; b < 5; ++b)
			{
				Bone[f][b] = Ref.FindBoneIndex(Chain[f][b]);
				if (Bone[f][b] == INDEX_NONE) { return; }
			}
		}
		FClip& C = Clips.AddDefaulted_GetRef();
		C.Seq = Seq;
		C.Name = Name;
		C.Kind = KindOf(Name);
		C.bLoop = C.Kind == EKind::Loop || C.Kind == EKind::Idle;
		C.Length = Seq->GetPlayLength();
		const bool bCrouch = Name.Contains(TEXT("Crouch")), bAim = Name.Contains(TEXT("_Aim_"));
		C.Stance = bCrouch ? (bAim ? EStance::CrouchAim : EStance::CrouchEasy) : (bAim ? EStance::StandAim : EStance::StandEasy);
		const int32 N = FMath::FloorToInt(C.Length * Rate) + 1;
		C.Num = N;
		C.First = Rows.Num() / Dims;
		TArray<FVector2f> Root;
		TArray<float> Yaw;
		TArray<FVector3f> Foot[2], Ball[2];   // (X forward, Y right, Z up, from the root)
		float LowBall[2] = { 1000.f, 1000.f };
		for (int32 i = 0; i < N; ++i)
		{
			const FAnimExtractContext Ctx(FMath::Min(static_cast<double>(i) / Rate, static_cast<double>(C.Length)), false);
			const FTransform R = Seq->ExtractRootTrackTransform(Ctx, nullptr);
			Root.Add(Flat(R.GetLocation()));
			const FVector Faces = R.GetRotation().RotateVector(FVector::YAxisVector);
			const float Y = FMath::RadiansToDegrees(FMath::Atan2(static_cast<float>(-Faces.X), static_cast<float>(Faces.Y)));
			Yaw.Add(i == 0 ? Y : Yaw.Last() + FMath::FindDeltaAngleDegrees(Yaw.Last(), Y));
			FTransform Pelvis;
			Seq->GetBoneTransform(Pelvis, FSkeletonPoseBoneIndex(Bone[0][0]), Ctx, false);
			for (int32 f = 0; f < 2; ++f)
			{
				FTransform X = Pelvis;
				for (int32 b = 1; b < 5; ++b)
				{
					FTransform L;
					Seq->GetBoneTransform(L, FSkeletonPoseBoneIndex(Bone[f][b]), Ctx, false);
					X = L * X;
					if (b >= 3)
					{
						const FVector2f P = Flat(X.GetLocation());
						(b == 3 ? Foot : Ball)[f].Add(FVector3f(P.X, P.Y, static_cast<float>(X.GetLocation().Z)));
					}
				}
				LowBall[f] = FMath::Min(LowBall[f], Ball[f].Last().Z);
			}
		}
		// Where the root is, and faces, at any row - past the end a loop goes round again, the rest carry on as they ended.
		const float LoopYaw = Yaw.Last() - Yaw[0];
		const FVector2f LoopGo = Turn(Root.Last() - Root[0], -Yaw[0]);
		const FVector2f EndVel = N > 4 ? (Root[N - 1] - Root[N - 4]) / 3.f : FVector2f::ZeroVector;   // (a row)
		auto At = [&](int32 i, FVector2f& P, float& Y)
		{
			if (i < N) { P = Root[i]; Y = Yaw[i]; return; }
			if (!C.bLoop) { P = Root[N - 1] + EndVel * static_cast<float>(i - N + 1); Y = Yaw[N - 1]; return; }
			const int32 Round = FMath::Max(N - 1, 1);
			const int32 K = i / Round, J = i % Round;
			P = Root[0];
			Y = Yaw[0];
			for (int32 k = 0; k < K; ++k) { P += Turn(LoopGo, Y); Y += LoopYaw; }
			P += Turn(Root[J] - Root[0], Y - Yaw[0]);
			Y += Yaw[J] - Yaw[0];
		};
		auto WorldAt = [&](const TArray<FVector3f>& From, int32 i)
		{
			const FVector2f G = Root[i] + Turn(FVector2f(From[i].X, From[i].Y), Yaw[i]);
			return FVector3f(G.X, G.Y, From[i].Z);
		};
		for (int32 i = 0; i < N; ++i)
		{
			const int32 A = FMath::Max(i - 1, 0), B = FMath::Min(i + 1, N - 1);
			const float Dt = FMath::Max(B - A, 1) / Rate;
			float Row[Dims] = {};
			C.Vel.Add(Turn((Root[B] - Root[A]) / Dt, -Yaw[i]));
			C.YawRate.Add((Yaw[B] - Yaw[A]) / Dt);
			uint8 Down = 0;
			for (int32 f = 0; f < 2; ++f)
			{
				const FVector3f V = (WorldAt(Foot[f], B) - WorldAt(Foot[f], A)) / Dt;
				const FVector2f VL = Turn(FVector2f(V.X, V.Y), -Yaw[i]);
				Row[f * 3 + 0] = Foot[f][i].X;
				Row[f * 3 + 1] = Foot[f][i].Y;
				Row[f * 3 + 2] = Foot[f][i].Z;
				Row[6 + f * 3 + 0] = VL.X;
				Row[6 + f * 3 + 1] = VL.Y;
				Row[6 + f * 3 + 2] = V.Z;
				// On the ground: the ball of the foot low and all but still.
				const FVector3f BV = (WorldAt(Ball[f], B) - WorldAt(Ball[f], A)) / Dt;
				if (Ball[f][i].Z < LowBall[f] + 3.5f && FVector2f(BV.X, BV.Y).Size() < 45.f)
				{
					Down |= 1 << f;
				}
			}
			C.Feet.Add(Down);
			Row[12] = C.Vel[i].X;
			Row[13] = C.Vel[i].Y;
			for (int32 t = 0; t < TrajNum; ++t)
			{
				FVector2f P;
				float Y;
				At(i + FMath::RoundToInt32(TrajTimes[t] * Rate), P, Y);
				const FVector2f L = Turn(P - Root[i], -Yaw[i]);
				Row[14 + t * 2] = L.X;
				Row[15 + t * 2] = L.Y;
				Row[20 + t * 2] = FMath::Cos(FMath::DegreesToRadians(Y - Yaw[i]));
				Row[21 + t * 2] = FMath::Sin(FMath::DegreesToRadians(Y - Yaw[i]));
			}
			Rows.Append(Row, Dims);
		}
	}

	void Finish()
	{
		// Each group of numbers scaled by how much it varies over the whole set, times its weight.
		float W[5] = { 0.8f, 0.7f, 1.f, 1.2f, 1.2f };
		TArray<FString> P;
		CVarZSMMWeights.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).ParseIntoArrayWS(P);
		for (int32 i = 0; i < 5 && i < P.Num(); ++i) { W[i] = FCString::Atof(*P[i]); }
		const int32 N = Rows.Num() / Dims;
		double Sum[Dims] = {}, Sq[Dims] = {};
		for (int32 r = 0; r < N; ++r)
		{
			for (int32 d = 0; d < Dims; ++d) { const double V = Rows[r * Dims + d]; Sum[d] += V; Sq[d] += V * V; }
		}
		struct FGroup { int32 From, To; int32 Weight; };
		static const FGroup Groups[] = { { 0, 6, 0 }, { 6, 12, 1 }, { 12, 14, 2 }, { 14, 16, 3 }, { 16, 18, 3 }, { 18, 20, 3 }, { 20, 22, 4 }, { 22, 24, 4 }, { 24, 26, 4 } };
		for (const FGroup& G : Groups)
		{
			double Var = 0.0;
			for (int32 d = G.From; d < G.To; ++d) { const double M = Sum[d] / FMath::Max(N, 1); Mean[d] = static_cast<float>(M); Var += Sq[d] / FMath::Max(N, 1) - M * M; }
			const float Dev = FMath::Sqrt(FMath::Max(static_cast<float>(Var) / (G.To - G.From), 1.e-4f));
			for (int32 d = G.From; d < G.To; ++d) { Scale[d] = W[G.Weight] / (Dev * FMath::Sqrt(static_cast<float>(G.To - G.From))); }
		}
		for (int32 r = 0; r < N; ++r)
		{
			for (int32 d = 0; d < Dims; ++d) { Rows[r * Dims + d] = (Rows[r * Dims + d] - Mean[d]) * Scale[d]; }
		}
		int32 Odd = 0;
		for (int32 i = 0; i < Clips.Num(); ++i)
		{
			ByStance[static_cast<int32>(Clips[i].Stance)].Add(i);
			if (Clips[i].Kind == EKind::Loop)
			{
				FVector2f V = FVector2f::ZeroVector;
				int32 Down = 0;
				for (int32 r = 0; r < Clips[i].Num; ++r) { V += Clips[i].Vel[r]; Down += Clips[i].Feet[r] ? 1 : 0; }
				V /= static_cast<float>(FMath::Max(Clips[i].Num, 1));
				Clips[i].Pace = V.Size();
				UE_LOG(LogZS, Log, TEXT("Motion match: %s %.2f s, %.0f cm/s (%.0f forward, %.0f right), a foot down %.0f%% of it."), *Clips[i].Name, Clips[i].Length, V.Size(), V.X, V.Y, 100.f * Down / FMath::Max(Clips[i].Num, 1));
				Odd += V.Size() < 20.f ? 1 : 0;
			}
		}
		UE_LOG(LogZS, Log, TEXT("Motion match: ready - %d clips, %d moments (%d relaxed, %d aiming, %d and %d crouched), read in %.0f ms spread over the frames%s."), Clips.Num(), N, ByStance[0].Num(), ByStance[1].Num(),
			ByStance[2].Num(), ByStance[3].Num(), SampleMs, Odd ? TEXT("; SOME LOOPS DO NOT TRAVEL") : TEXT(""));
	}

	float Distance(const float* A, const float* B, float Worst)
	{
		// (Where he is going first: it tells the most rows apart, so most are given up after one or two steps.)
		static constexpr int32 Order[] = { 16, 12, 20, 24, 4, 8, 0 };
		static_assert(UE_ARRAY_COUNT(Order) * 4 == Dims, "every number once");
		float D = 0.f;
		for (const int32 k : Order)
		{
			const VectorRegister4Float X = VectorSubtract(VectorLoad(A + k), VectorLoad(B + k));
			D += VectorGetComponent(VectorDot4(X, X), 0);
			if (D >= Worst) { break; }
		}
		return D;
	}

	void BuildQuery(const FState& S, const FQuery& Q, float (&Out)[Dims])
	{
		FMemory::Memzero(Out);
		// The feet: as the clip he is in has them (what he shows, but for the easing), or the hips' width apart, still.
		if (const FClip* C = GetClip(S.Clip))
		{
			const int32 R = C->First + FMath::Clamp(FMath::RoundToInt32(S.Time * Rate), 0, C->Num - 1);
			FMemory::Memcpy(Out, &Rows[R * Dims], sizeof(float) * 12);
		}
		else
		{
			const float Feet[12] = { 0.f, -14.f, 9.f, 0.f, 14.f, 9.f, 0.f, 0.f, 0.f, 0.f, 0.f, 0.f };
			for (int32 d = 0; d < 12; ++d) { Out[d] = (Feet[d] - Mean[d]) * Scale[d]; }
		}
		float Raw[Dims] = {};
		Raw[12] = Q.Vel.X;
		Raw[13] = Q.Vel.Y;
		for (int32 t = 0; t < TrajNum; ++t)
		{
			Raw[14 + t * 2] = Q.Pos[t].X;
			Raw[15 + t * 2] = Q.Pos[t].Y;
			Raw[20 + t * 2] = FMath::Cos(FMath::DegreesToRadians(Q.Yaw[t]));
			Raw[21 + t * 2] = FMath::Sin(FMath::DegreesToRadians(Q.Yaw[t]));
		}
		for (int32 d = 12; d < 26; ++d) { Out[d] = (Raw[d] - Mean[d]) * Scale[d]; }
	}

	/** Whether this kind of clip may start now. */
	bool Allowed(EKind K, const FQuery& Q)
	{
		if (Q.bStill) { return K == EKind::Idle; }
		if (K == EKind::Idle) { return false; }
		// (Turning on the spot: a turn on the spot, not a start that wheels round.)
		const bool bSpot = Q.Vel.Size() < 40.f && FMath::Abs(Q.Yaw[TrajNum - 1]) > 15.f && Q.Pos[TrajNum - 1].Size() < 20.f;
		return (K == EKind::Turn) == bSpot;
	}

	/** Going on as he goes, neither faster nor slower nor turning off. */
	bool IsSteady(const FQuery& Q)
	{
		const float Speed = Q.Vel.Size(), Ahead = TrajTimes[TrajNum - 1];
		return Speed > 60.f && (Q.Pos[TrajNum - 1] - Q.Vel * Ahead).Size() < Speed * Ahead * 0.15f;
	}

	/** How many times its own pace a loop may be made to go: played faster, and its strides drawn out a little. */
	constexpr float LongestWalk = 1.5f;

	/** What a loop is asked when he goes on as he goes: the same way at the loop's own pace, since it is played slower or
	 *  faster to fit him. (The pack walks at 130 and runs at 470 with nothing between: a man at 300 was given the moment of
	 *  that speed in the clip that slows from a run to a walk, over and over, his hips pitching 40 degrees. 1 Jan 2027.) */
	float AtItsPace(const FClip& C, const FQuery& Q, const float (&Want)[Dims], float (&Out)[Dims])
	{
		const float K = C.Pace / FMath::Max(Q.Vel.Size(), 1.f);
		FMemory::Memcpy(Out, Want, sizeof(Want));
		const float Raw[8] = { Q.Vel.X, Q.Vel.Y, Q.Pos[0].X, Q.Pos[0].Y, Q.Pos[1].X, Q.Pos[1].Y, Q.Pos[2].X, Q.Pos[2].Y };
		for (int32 d = 0; d < 8; ++d) { Out[12 + d] = (Raw[d] * K - Mean[12 + d]) * Scale[12 + d]; }
		// (Round 11: a walk cannot be stretched into a jog. At 3 m/s one went on walking, his feet sliding over a metre a second.)
		return 1.2f * FMath::Square(FMath::Loge(FMath::Max(K, 0.01f))) + (Q.Vel.Size() > LongestWalk * C.Pace ? 2.f : 0.f);
	}

	/** Going on as he goes: a loop, not the run-in of a stop or the tail of a start, which match for a moment and then
	 *  leave him in a pose made for something else. */
	float KindCost(EKind K, const FQuery& Q)
	{
		if (K == EKind::Loop) { return -0.05f; }
		if (K != EKind::Start && K != EKind::Stop && K != EKind::Pivot) { return 0.f; }
		if (IsSteady(Q)) { return 1.5f; }
		// (Round 11: no stop for a man who means to go on, however he wavers: one waded ashore at a walk on the legs of somebody standing still.)
		const float Speed = Q.Vel.Size();
		return K == EKind::Stop && Speed > 60.f && Q.Pos[TrajNum - 1].Size() > 0.65f * Speed * TrajTimes[TrajNum - 1] ? 1.2f : 0.f;
	}

	FResult Search(const FState& S, const FQuery& Q, const float (&Want)[Dims])
	{
		FResult Best;
		Best.Cost = TNumericLimits<float>::Max();
		const bool bSteady = IsSteady(Q);
		auto Look = [&](EStance Stance, float Extra)
		{
			for (const int32 Index : ByStance[static_cast<int32>(Stance)])
			{
				const FClip& C = Clips[Index];
				if (!Allowed(C.Kind, Q)) { continue; }
				// (Not into the last of a clip that ends; a loop may be joined anywhere, and is a little liked.)
				const int32 Last = C.bLoop ? C.Num - 1 : FMath::Max(C.Num - FMath::RoundToInt32(0.3f * Rate), 1);
				const bool bPaced = bSteady && C.Kind == EKind::Loop && C.Pace > 20.f;
				float Paced[Dims];
				const float Bias = Extra + KindCost(C.Kind, Q) + (bPaced ? AtItsPace(C, Q, Want, Paced) : 0.f);
				const float* Asked = bPaced ? Paced : Want;
				for (int32 r = 0; r < Last; r += 2)   // (every other row: a fifteenth of a second)
				{
					if (Index == S.Clip && FMath::Abs(r / Rate - S.Time) < 0.25f) { continue; }
					const float D = Distance(&Rows[(C.First + r) * Dims], Asked, Best.Cost - Bias) + Bias;
					if (D < Best.Cost)
					{
						Best.Cost = D;
						Best.Clip = Index;
						Best.Time = r / Rate;
					}
				}
			}
		};
		Look(Q.Stance, 0.f);
		// (The relaxed set only goes forward: a step back or to the side comes out of the aiming one.)
		if (Q.Stance == EStance::StandEasy && !Q.bStill) { Look(EStance::StandAim, 2.f); }
		if (Q.Stance == EStance::CrouchEasy && !Q.bStill) { Look(EStance::CrouchAim, 2.f); }
		return Best;
	}
}

bool IsReady()
{
	return Phase == EPhase::Ready;
}

const FClip* GetClip(int32 Index)
{
	return Phase == EPhase::Ready && Clips.IsValidIndex(Index) ? &Clips[Index] : nullptr;
}

bool Prepare()
{
	if (Phase == EPhase::Ready || Phase == EPhase::Failed)
	{
		return Phase == EPhase::Ready;
	}
	static uint64 Frame = 0;
	if (Frame == GFrameCounter)
	{
		return false;
	}
	Frame = GFrameCounter;
	if (Phase == EPhase::Off)
	{
		TArray<FSoftObjectPath> Paths;
		for (const TCHAR* N : Names)
		{
			const FString Base = FString(TEXT("A_Manny_Rifle_")) + FPaths::GetBaseFilename(N);
			Paths.Add(FSoftObjectPath(FString::Printf(TEXT("%s%s/%s.%s"), Folder, *FPaths::GetPath(N), *Base, *Base)));
		}
		Handle = Streamable().RequestAsyncLoad(MoveTemp(Paths), FStreamableDelegate(), FStreamableManager::AsyncLoadHighPriority);
		Phase = Handle.IsValid() ? EPhase::Loading : EPhase::Failed;
		FCoreDelegates::OnEnginePreExit.AddLambda([]() { Phase = EPhase::Failed; Handle.Reset(); });
		return false;
	}
	if (Phase == EPhase::Loading)
	{
		if (Handle->HasLoadCompleted())
		{
			Phase = EPhase::Sampling;
			NextName = 0;
		}
		return false;
	}
	const double From = FPlatformTime::Seconds();
	while (NextName < UE_ARRAY_COUNT(Names) && FPlatformTime::Seconds() - From < (NextName < 40 ? 0.0015 : 0.004))
	{
		const FString Short = FPaths::GetBaseFilename(Names[NextName]);
		const FString Base = FString(TEXT("A_Manny_Rifle_")) + Short;
		Sample(FindObject<UAnimSequence>(nullptr, *FString::Printf(TEXT("%s%s/%s.%s"), Folder, *FPaths::GetPath(Names[NextName]), *Base, *Base)), Short);
		++NextName;
	}
	SampleMs += (FPlatformTime::Seconds() - From) * 1000.0;
	if (NextName >= UE_ARRAY_COUNT(Names))
	{
		// (Without the pack on this PC the soldiers keep the legs they had.)
		Phase = Clips.Num() > 50 ? EPhase::Ready : EPhase::Failed;
		if (Phase == EPhase::Ready) { Finish(); }
		else { UE_LOG(LogZS, Log, TEXT("Motion match: the locomotion pack is not here (%d clips): the soldiers keep the old legs."), Clips.Num()); }
	}
	return Phase == EPhase::Ready;
}

void AllowOn(USkeleton* Skeleton)
{
	const FClip* C = GetClip(0);
	USkeleton* Theirs = C ? C->Seq->GetSkeleton() : nullptr;
	if (Skeleton && Theirs && Theirs != Skeleton && !Skeleton->GetCompatibleSkeletons().Contains(TSoftObjectPtr<USkeleton>(Theirs)))
	{
		Skeleton->AddCompatibleSkeleton(Theirs);
	}
}

void Update(FState& S, const FQuery& Q, float Dt, float YawRate, bool bNear)
{
	const double From = FPlatformTime::Seconds();
	S.bNear = bNear;
	const FClip* C = GetClip(S.Clip);
	bool bEnded = false;
	if (C)
	{
		S.Time += Dt * S.PlayRate;
		if (C->bLoop) { S.Time = FMath::Fmod(S.Time, FMath::Max(C->Length, 0.1f)); }
		else if (S.Time >= C->Length - 0.05f) { S.Time = FMath::Min(S.Time, C->Length); bEnded = true; }
	}
	S.SinceSwitch += Dt;
	S.NextSearch -= Dt;
	// (Standing: a stop or a turn on the spot plays out to its end before the idle takes over.)
	// (A stop only its last step: the clips stay down on bent knees a good second longer.)
	S.Still = Q.bStill ? S.Still + Dt : 0.f;
	const bool bSettling = C && Q.bStill && (C->Kind == EKind::Turn || (C->Kind == EKind::Stop && S.Still < 0.4f)) && !bEnded && S.Time < C->Length - 0.2f;
	const bool bIdling = C && Q.bStill && C->Kind == EKind::Idle && C->Stance == Q.Stance;
	const bool bWrongStance = C && C->Stance != Q.Stance && !(Q.Stance == EStance::StandEasy && C->Stance == EStance::StandAim && !Q.bStill)
		&& !(Q.Stance == EStance::CrouchEasy && C->Stance == EStance::CrouchAim && !Q.bStill);
	const bool bUnidle = C && C->Kind == EKind::Idle && !Q.bStill;
	// (He goes much faster than these steps can be stretched to, as when he runs on out of a stop or a turn: other steps at once, or his feet drag. 1 Jan.)
	const bool bOutrun = C && !Q.bStill && !C->bLoop && S.SinceSwitch > 0.2f
		&& Q.Vel.Size() > (C->Kind == EKind::Stop ? 75.f : 200.f) && Q.Vel.Size() > 1.5f * C->Vel[FMath::Clamp(FMath::RoundToInt32(S.Time * Rate), 0, C->Num - 1)].Size() + (Q.Vel.Size() > 200.f ? 0.f : 15.f);
	const bool bOutpaced = C && !Q.bStill && C->bLoop && S.SinceSwitch > 0.15f && C->Pace > 20.f && Q.Vel.Size() > 1.1f * LongestWalk * C->Pace && IsSteady(Q);
	const bool bMust = !C || bEnded || bOutrun || bOutpaced || (bWrongStance && S.SinceSwitch > 0.2f) || bUnidle || (Q.bStill && !bSettling && !bIdling);
	if (bMust || (S.NextSearch <= 0.f && S.SinceSwitch > 0.15f && !bSettling && !bIdling))
	{
		S.NextSearch = FMath::Clamp(CVarZSMMSearch.GetValueOnGameThread(), 0.02f, 1.f) * (bNear ? 1.f : 3.f);
		float Want[Dims];
		BuildQuery(S, Q, Want);
		const FResult R = Search(S, Q, Want);
		++CostSearches;
		if (R.Clip != INDEX_NONE)
		{
			float Stay = TNumericLimits<float>::Max();
			if (!bMust)
			{
				const int32 Row = C->First + FMath::Clamp(FMath::RoundToInt32(S.Time * Rate), 0, C->Num - 1);
				float Paced[Dims];
				const bool bPaced = C->Kind == EKind::Loop && C->Pace > 20.f && IsSteady(Q);
				const float Off = bPaced ? AtItsPace(*C, Q, Want, Paced) : 0.f;
				Stay = Distance(&Rows[Row * Dims], bPaced ? Paced : Want, TNumericLimits<float>::Max()) + FMath::Max(KindCost(C->Kind, Q), 0.f) + Off;
			}
			// (Flat out, 20 km/h and more: into the sprint as soon as it fits better. Held back like any other change he went on in the run, played as fast as it goes, and his feet dragged.)
			const FClip* To = GetClip(R.Clip);
			const bool bSprint = C && To && Q.Vel.Size() > 560.f && IsSteady(Q) && To->Kind == EKind::Loop && To->Pace > C->Pace + 40.f;
			if (bMust || R.Cost < Stay * 0.9f - (bSprint ? 0.02f : FMath::Max(CVarZSMMStay.GetValueOnGameThread(), 0.f)))
			{
				S.Clip = R.Clip;
				S.Time = R.Time;
				S.SinceSwitch = 0.f;
				++S.Serial;
			}
		}
	}
	C = GetClip(S.Clip);
	if (!C)
	{
		return;
	}
	// The clip fitted to the ground he really covers: played a little faster or slower, the strides drawn in or out for
	// the rest, and the legs turned the last few degrees to the way he goes.
	const int32 Row = FMath::Clamp(FMath::RoundToInt32(S.Time * Rate), 0, C->Num - 1);
	const FVector2f CV = C->Vel[Row];
	const float ClipSpeed = CV.Size(), Speed = Q.Vel.Size();
	S.Speed = FMath::FInterpTo(S.Speed, Speed, Dt, 6.f);
	float WantRate = 1.f, WantStride = 1.f, WantWarp = 0.f;
	if (ClipSpeed > 40.f)
	{
		WantRate = FMath::Clamp(Speed / ClipSpeed, 0.74f, 1.25f);
		WantStride = FMath::Clamp(Speed / (ClipSpeed * WantRate), 0.4f, 1.5f);
		S.Way = CV / ClipSpeed;
		if (Speed > 40.f)
		{
			const float Off = FMath::FindDeltaAngleDegrees(FMath::RadiansToDegrees(FMath::Atan2(CV.Y, CV.X)), FMath::RadiansToDegrees(FMath::Atan2(Q.Vel.Y, Q.Vel.X)));
			WantWarp = FMath::Abs(Off) < 60.f ? FMath::Clamp(Off, -45.f, 45.f) : 0.f;
		}
	}
	else if (C->Kind == EKind::Turn && FMath::Abs(C->YawRate[Row]) > 20.f)
	{
		WantRate = FMath::Clamp(FMath::Abs(YawRate) / FMath::Abs(C->YawRate[Row]), 0.8f, 1.6f);
	}
	S.PlayRate = FMath::FInterpTo(S.PlayRate, WantRate, Dt, 12.f);
	S.Stride = FMath::FInterpTo(S.Stride, WantStride, Dt, 12.f);
	S.Warp = FMath::FInterpTo(S.Warp, WantWarp, Dt, 9.f);
	S.Feet = C->Feet[Row];
	CostMs += (FPlatformTime::Seconds() - From) * 1000.0;
}

void TakeCost(double& OutMs, int32& OutSearches)
{
	OutMs = CostMs;
	OutSearches = CostSearches;
	CostMs = 0.0;
	CostSearches = 0;
}
}
