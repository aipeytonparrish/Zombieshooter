#include "Raid/ZSRaidSoldier.h"
#include "Core/ZSCost.h"
#include "Seal/ZSSealHold.h"
#include "Seal/ZSSealKit.h"
#include "Raid/ZSFaces.h"
#include "Raid/ZSGameMode_Raid.h"
#include "Zombieshooter.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Combat/ZSHealthComponent.h"
#include "Combat/ZSBloodSubsystem.h"
#include "Combat/ZSTracerSubsystem.h"
#include "Raid/ZSRaidGunFX.h"
#include "Seal/ZSSealRocket.h"
#include "Raid/ZSRaidTerrain.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/ZSAimAssistSubsystem.h"
#include "Core/ZSCharacterCatalog.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Weapons/ZSWeaponTypes.h"
#include "AIController.h"
#include "Navigation/PathFollowingComponent.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "NavigationData.h"
#include "War/ZSWarTown.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/DamageEvents.h"
#include "Engine/SkeletalMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundAttenuation.h"
#include "Sound/SoundBase.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGearCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Raid/ZSRaidGunPickup.h"
#include "War/ZSWar.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "EngineUtils.h"
#include "Seal/ZSStreetLife.h"

static TAutoConsoleVariable<FString> CVarSoldierBlade(TEXT("zs.Soldier.Blade"), TEXT("0:4:12"),
	TEXT("SEAL raid: how far (degrees) a man aiming from the matched stance turns his chest behind the gun: carbines, long guns and shotguns, machine guns."));
static TAutoConsoleVariable<float> CVarSoldierSeat(TEXT("zs.Soldier.ButtBack"), 12.f,
	TEXT("SEAL raid: how far back (cm, at most) an aimed gun is drawn so that its butt lies in the shoulder and not in front of it."));
static TAutoConsoleVariable<float> CVarSoldierButt(TEXT("zs.Soldier.Butt"), 3.f, TEXT("SEAL raid: aiming, a rifle's butt is at least this far (cm) in front of the shoulder joint."));
static TAutoConsoleVariable<FString> CVarSoldierShoulder(TEXT("zs.Soldier.Shoulder"), TEXT("8 5 4"),
	TEXT("A soldier's rifle at the shoulder: where its eye point sits from his head bone (cm forward, right, up)."));
static TAutoConsoleVariable<FString> CVarSoldierTube(TEXT("zs.Soldier.Tube"), TEXT("2 -5 9.5 -17"),
	TEXT("A rocket launcher aimed: the tube from his right shoulder joint (cm forward, right, up), and the place along the tube that lies there."));
static void ZSReadNumbers(const FString& Text, float* Out, int32 Num)
{
	TArray<FString> P;
	Text.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(P);
	for (int32 i = 0; i < Num && i < P.Num(); ++i) { Out[i] = FMath::Clamp(FCString::Atof(*P[i]), -60.f, 60.f); }
}
static void ZSReadHold3(const FString& Text, float (&Out)[3]) { ZSReadNumbers(Text, Out, 3); }
static void ZSReadHold4(const FString& Text, float (&Out)[4]) { ZSReadNumbers(Text, Out, 4); }

static TAutoConsoleVariable<float> CVarSoldierLoiter(TEXT("zs.Soldier.Loiter"), 0.45f,
	TEXT("SEAL raid: how many of the guards at their posts stand bored or smoke with the gun slung (0..1), until something wakes them. 0 = none."));
static TAutoConsoleVariable<FString> CVarSoldierSling(TEXT("zs.Soldier.Sling"), TEXT("-13:13:2:-68:24:90"),
	TEXT("SEAL raid: the slung gun, F:R:U from his chest (cm) and Pitch:Yaw:Roll from the way he faces."));
static TAutoConsoleVariable<int32> CVarRaidPickups(TEXT("zs.Raid.Pickups"), 0,
	TEXT("Raid: 1 = a dead fighter's rifle can be taken (Interact over it swaps it for the gun in your hands, for this mission only). Round 6: 0 by default (the owner: \"we shouldn't be able to pick up any guns on the battlefield\" - you fight with the gun you brought; ammunition is unlimited, zs.Ammo.Unlimited)."));
static TAutoConsoleVariable<float> CVarSoldierGunGlow(TEXT("zs.Soldier.GunGlow"), 0.08f,
	TEXT("How strongly the lit parts of a soldier's gun glow, of the strength the model was made with (1 = as made: the bloom hid the gun, two bars of light in his hands). Read as he gets the gun."));
static TAutoConsoleVariable<float> CVarWarHitSparks(TEXT("zs.War.HitSparks"), 1.f,
	TEXT("1947: sparks and ricochets off a soldier hit by a round, in the round's colour (size; 0 = blood only)."));

static TAutoConsoleVariable<float> CVarRaidEnemyDamage(TEXT("zs.Raid.EnemyDamage"), 26.f,
	TEXT("Raid: damage of one guard's bullet on the player (100 health: 26 = the fourth hit kills; was 22, the fifth). Lethal both ways: cover matters."));
static TAutoConsoleVariable<float> CVarRaidEnemyAccuracy(TEXT("zs.Raid.EnemyAccuracy"), 1.f,
	TEXT("Raid: scales how often the guards' shots are on target (1 = as tuned, 0.5 = half as often)."));
static TAutoConsoleVariable<float> CVarRaidEnemyHealth(TEXT("zs.Raid.EnemyHealth"), 64.f,
	TEXT("Raid: a guard's health when he spawns (rifles do 32-34: 64 = two rounds to the body, three to a limb or from a light gun; was 100, three or four). The Broker's bodyguards have a quarter more."));
static TAutoConsoleVariable<int32> CVarRaidHeadshotKills(TEXT("zs.Raid.HeadshotKills"), 1,
	TEXT("Raid: 1 = one of your rounds in a fighter's head or neck kills him, whatever the gun (a rifle's headshot did 64 of 100 and left him standing). 0 = the gun's own headshot damage."));
static TAutoConsoleVariable<float> CVarRaidArmouredHead(TEXT("zs.Raid.ArmouredHead"), 2.5f,
	TEXT("1947, round 4: a man in a steel helm or a machine skull (their Iron Guard and Machine Knight: toughness 1.9 and up) is not killed by one in the head - it does this many times the round's damage. 0 = killed like anyone."));
static TAutoConsoleVariable<float> CVarWarSquadTaken(TEXT("zs.War.SquadTaken"), 0.6f,
	TEXT("1947: how much of the enemy's damage your three squad mates take (rounds, shells, bombs, strafing; your own fire is zs.Raid.FriendlyFire). Round 4's harder-hitting tiers, tanks and planes lost all three in a won mission (none in round 3), and a man lost goes back to tier 1. 1 = as round 4 made it."));
static TAutoConsoleVariable<float> CVarRaidRangeFalloff(TEXT("zs.Raid.RangeFalloff"), 1.5f,
	TEXT("Raid: how fast the guards' aim falls away past 15 m (1 = in step with the distance, as it was to 50 m; higher = long shots land less often)."));
static TAutoConsoleVariable<float> CVarRaidMinRoundDamage(TEXT("zs.Raid.MinRoundDamage"), 26.f,
	TEXT("Raid: the least one of the team leader's rounds does to a guard, wherever it lands and however far it has flown (26 of a guard's 64: never more than three rounds). 0 = the gun's own numbers."));
static TAutoConsoleVariable<float> CVarRaidPace(TEXT("zs.Raid.Pace"), 0.82f,
	TEXT("Raid: the pace of the whole fight - the team leader's jog, sprint and crouch, and every soldier's walk and run, times this (1 = as it was at first; 0.82 = the default, slow and deliberate (was 0.9)). Read when each one spawns."));
static TAutoConsoleVariable<int32> CVarRaidDeathAnims(TEXT("zs.Raid.DeathAnims"), 1,
	TEXT("Raid: 1 = a man shot dead (or down) falls through a death clip picked by where the round came from, then settles; 0 = straight to physics (with a light push)."));
static TAutoConsoleVariable<int32> CVarRaidDeathSettle(TEXT("zs.Raid.DeathSettle"), 1,
	TEXT("Raid: after the death clip, 1 = the body goes limp (physics, no push) to settle on the ground; 0 = it holds the clip's last frame."));
// ---- Round 6 (deaths-r6): the hit-and-fold deaths ----
static TAutoConsoleVariable<int32> CVarDeathR6(TEXT("zs.Death.R6"), 1,
	TEXT("Round 6: 1 = a man shot dead (or down) takes the hit: a short clip made in Blender, picked by where the round struck (head, chest, gut, leg, shoulder), which way it was going and what he was doing (running, kneeling); the ragdoll takes over part-way with the speed each bone had and a small capped push, so he folds onto whatever is there and never flies. 0 = round 5's deaths."));
static TAutoConsoleVariable<float> CVarDeathPush(TEXT("zs.Death.Push"), 1.f,
	TEXT("Round 6: the round's push on the part it struck as the ragdoll takes over (1 = about 1 m/s on the chest, 1.5 on the head, 1.9 on a limb - that one part only; 0 = none)."));
static TAutoConsoleVariable<float> CVarDeathMaxSpeed(TEXT("zs.Death.MaxSpeed"), 260.f,
	TEXT("Round 6: no part of a dying man starts the ragdoll faster across the ground than this (cm/s), and his hips are held under 1.25 x this while he falls; never more than 0.4 m/s upward. Nobody flies."));
static TAutoConsoleVariable<float> CVarDeathLimp(TEXT("zs.Death.Limp"), 1.f,
	TEXT("Round 6: scales the moment the ragdoll takes over from the death clip (1 = each clip's own, 0.24-0.46 s after the hit; higher = more of the clip shown)."));
static TAutoConsoleVariable<float> CVarDeathBlend(TEXT("zs.Death.Blend"), 0.12f,
	TEXT("Round 6: seconds over which the body goes from the death clip to the ragdoll (0 = at once)."));
static TAutoConsoleVariable<int32> CVarDeathBoneVel(TEXT("zs.Death.BoneVel"), 1,
	TEXT("Round 6: 1 = as the ragdoll takes over every part goes on at the speed the clip had it moving (capped); 0 = the whole body at the hips' speed."));
static TAutoConsoleVariable<float> CVarDeathDepen(TEXT("zs.Death.Depen"), 40.f,
	TEXT("Round 6: the fastest a part of the new ragdoll is pushed out of the ground or another part it starts inside (cm/s; low = no hop as he goes limp)."));
static TAutoConsoleVariable<int32> CVarDeathLog(TEXT("zs.Death.Log"), 0,
	TEXT("Tests: 1 = logs the hips' height and speed for the first frames of every round-6 ragdoll."));
static TAutoConsoleVariable<int32> CVarDeathClip(TEXT("zs.Death.Clip"), -1,
	TEXT("Tests: every death takes this round-6 clip (0 HeadBack, 1 HeadFwd, 2 ChestBack, 3 GutFold, 4 LegL, 5 LegR, 6 ShoulderL, 7 ShoulderR, 8 BackArch, 9 RunTumble, 10 KneelSlump, 11 SideL, 12 SideR); -1 = picked by the hit."));
namespace ZSDeath6
{
	// (Tools/Blender/make_deaths_r6.py writes these numbers to Saved/Blender/Deaths_r6/deaths_r6_table.txt: the moment the
	// ragdoll takes over, and how fast the clip blends in.)
	struct FClip { const TCHAR* Name; float Limp; float BlendIn; };
	enum { HeadBack, HeadFwd, ChestBack, GutFold, LegL, LegR, ShoulderL, ShoulderR, BackArch, RunTumble, KneelSlump, SideL, SideR, SBack, SDrop, SFront, SGut, SKneel, STwist, SRun, Num };
	const FClip Clips[Num] = {
		{ TEXT("HeadBack"), 0.27f, 0.06f }, { TEXT("HeadFwd"), 0.28f, 0.06f }, { TEXT("ChestBack"), 0.40f, 0.06f }, { TEXT("GutFold"), 0.46f, 0.06f },
		{ TEXT("LegL"), 0.36f, 0.06f }, { TEXT("LegR"), 0.36f, 0.06f }, { TEXT("ShoulderL"), 0.40f, 0.06f }, { TEXT("ShoulderR"), 0.40f, 0.06f },
		{ TEXT("BackArch"), 0.42f, 0.06f }, { TEXT("RunTumble"), 0.24f, 0.10f }, { TEXT("KneelSlump"), 0.30f, 0.14f }, { TEXT("SideL"), 0.40f, 0.06f },
		{ TEXT("SideR"), 0.40f, 0.06f },
		// (The SEAL raid's own, from filmed falls: longer, and the ragdoll only settles a man who is already down.)
		{ TEXT("DeathBack"), 0.95f, 0.10f }, { TEXT("DeathDrop"), 0.80f, 0.10f }, { TEXT("DeathFront"), 1.05f, 0.10f }, { TEXT("DeathGut"), 2.35f, 0.14f },
		{ TEXT("DeathKneel"), 0.95f, 0.14f }, { TEXT("DeathTwist"), 1.30f, 0.10f }, { TEXT("DeathRun"), 0.75f, 0.10f },
	};
	int32 LastClip = -1;
	UAnimSequence* Load(int32 K)
	{
		const FString Path = K >= SBack ? FString::Printf(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_%s.A_ZS_Seal_%s"), Clips[K].Name, Clips[K].Name) : FString::Printf(TEXT("/Game/ZS_Imported/Animations/Deaths_r6/A_ZS_D6_%s.A_ZS_D6_%s"), Clips[K].Name, Clips[K].Name);
		return LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	}
}
#if !UE_BUILD_SHIPPING
// Tests: "zs.Death.Test <bone> <degrees> [hurt]" - the nearest standing enemy within 40 m takes a round in that bone
// (head, spine_03, spine_01, thigh_l, calf_r, upperarm_r ...) coming from that many degrees round him (0 = from his
// front, 90 = from his right, 180 = from behind). It kills him, or with "hurt" takes a third of his health.
static FAutoConsoleCommandWithWorldAndArgs CmdDeathTest(TEXT("zs.Death.Test"),
	TEXT("Tests: zs.Death.Test <bone> <degrees round him the round comes from: 0 front, 90 his right, 180 behind> [hurt] - shoots the nearest standing enemy within 40 m there."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		const APawn* Me = PC ? PC->GetPawn() : nullptr;
		if (!Me)
		{
			return;
		}
		AZSRaidSoldier* Best = nullptr;
		float BestD = FMath::Square(4000.f);
		for (TActorIterator<AZSRaidSoldier> It(World); It; ++It)
		{
			const float D = FVector::DistSquared(It->GetActorLocation(), Me->GetActorLocation());
			if (It->Team == EZSRaidTeam::Hostile && It->IsFit() && D < BestD)
			{
				Best = *It;
				BestD = D;
			}
		}
		if (!Best || !Best->GetMesh())
		{
			UE_LOG(LogZS, Log, TEXT("Death test: no standing enemy within 40 m."));
			return;
		}
		const FName Bone(Args.Num() > 0 ? *Args[0] : TEXT("spine_03"));
		const float From = Args.Num() > 1 ? FCString::Atof(*Args[1]) : 0.f;
		const bool bHurt = Args.Num() > 2 && Args[2].Equals(TEXT("hurt"), ESearchCase::IgnoreCase);
		// (Where the round comes from, round him; it travels the other way.)
		const FVector Dir = -FRotator(0.f, Best->GetActorRotation().Yaw + From, 0.f).Vector();
		const FVector At = Best->GetMesh()->GetBoneIndex(Bone) != INDEX_NONE ? Best->GetMesh()->GetBoneLocation(Bone) : Best->GetActorLocation() + FVector(0.f, 0.f, 30.f);
		UZSHealthComponent* H = Best->FindComponentByClass<UZSHealthComponent>();
		const float Dmg = bHurt ? (H ? H->MaxHealth * 0.34f : 40.f) : (H ? H->GetHealth() + 500.f : 9999.f);
		FHitResult Hit;
		Hit.Location = Hit.ImpactPoint = At - Dir * 6.f;
		Hit.ImpactNormal = Hit.Normal = -Dir;
		Hit.BoneName = Bone;
		if (UZSBloodSubsystem* Blood = World->GetSubsystem<UZSBloodSubsystem>())
		{
			Blood->NoteRound(Best, Bone, Hit.ImpactPoint, Dir, Dmg, Bone == TEXT("head"));
		}
		UE_LOG(LogZS, Log, TEXT("Death test: %s, a round in %s from %.0f deg round him%s, %.0f m from you."), *Best->GetName(), *Bone.ToString(), From, bHurt ? TEXT(" (hurt only)") : TEXT(""), FMath::Sqrt(BestD) / 100.f);
		FPointDamageEvent Ev(Dmg, Hit, Dir, UDamageType::StaticClass());
		Best->TakeDamage(Dmg, Ev, nullptr, Best);
	}));
// Tests: "zs.Death.Slomo 0.25" runs the world at a quarter speed (pictures of a death every 0.05 s of game time); 1 = back.
static FAutoConsoleCommandWithWorldAndArgs CmdDeathSlomo(TEXT("zs.Death.Slomo"),
	TEXT("Tests: zs.Death.Slomo <0.05-1> - the world's speed (pictures of a death frame by frame); 1 = normal."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (World)
		{
			UGameplayStatics::SetGlobalTimeDilation(World, FMath::Clamp(Args.Num() > 0 ? FCString::Atof(*Args[0]) : 1.f, 0.05f, 1.f));
		}
	}));
#endif
static TAutoConsoleVariable<int32> CVarRaidAIFire(TEXT("zs.Raid.AIFire"), 1, TEXT("Raid (tests): 0 = nobody but the player shoots."));
static TAutoConsoleVariable<int32> CVarRaidShotLog(TEXT("zs.Raid.ShotLog"), 0,
	TEXT("Raid (tests): 1 = every round of theirs in the log (at whom, how far, its chance, what became of it), and where each of them fell. For balancing: a fight that does no harm shows why."));
static TAutoConsoleVariable<int32> CVarRaidAISight(TEXT("zs.Raid.AISight"), 1, TEXT("Raid (tests): 0 = the guards see nothing."));

// ---- Round 5 (soldiers-r5): how the soldiers move - trained infantry, not game bots ----------------------------------
static TAutoConsoleVariable<int32> CVarSoldierMotion(TEXT("zs.Soldier.Motion"), 1,
	TEXT("Round 5: 1 = the soldiers move like trained infantry: the gun low on a run between covers, bent low and facing where he runs; his feet step round only past an arm's swing of the gun; down behind cover as he gets there; bounding by pairs; a real reload; idles; staggers and limps; gaits by tier. 0 = round 4's soldiers exactly."));
static TAutoConsoleVariable<float> CVarSoldierTurnRate(TEXT("zs.Soldier.TurnRate"), 240.f,
	TEXT("Round 5: degrees a second a standing soldier turns in a fight (round 4: 420, a spin). Tier 1 x1.15, tier 4 x0.6; kneeling at most 130."));
static TAutoConsoleVariable<float> CVarSoldierDeadband(TEXT("zs.Soldier.TurnDeadband"), 28.f,
	TEXT("Round 5: degrees the gun swings across his front before his feet step round (and then all the way round). 0 = the body always follows the aim."));
static TAutoConsoleVariable<FString> CVarSoldierRush(TEXT("zs.Soldier.Rush"), TEXT("13 11"),
	TEXT("Round 5: running between covers in a fight, degrees the spine bends forward and cm the hips come down (tier 1 half again, tier 3 less, tier 4 none)."));
static TAutoConsoleVariable<float> CVarSoldierRushSpeed(TEXT("zs.Soldier.RushSpeed"), 360.f,
	TEXT("Round 5: the most a soldier runs at between covers in a fight (cm/s: the run, not the sprint). Tier 1 x1.1."));
static TAutoConsoleVariable<float> CVarSoldierBound(TEXT("zs.Soldier.Bound"), 4.5f,
	TEXT("Round 5: moving up under fire, one pair moves this many seconds while the other kneels and covers it, by turns (your squad's push and the infantry sections). 0 = all move at once."));
static TAutoConsoleVariable<int32> CVarSoldierReload(TEXT("zs.Soldier.Reload"), 1,
	TEXT("Round 5: 1 = a reload takes the left hand off the gun to the belt and back with the gun canted in, and a man in the open takes a knee for it."));
static TAutoConsoleVariable<int32> CVarSoldierIdles(TEXT("zs.Soldier.Idles"), 1,
	TEXT("Round 5: 1 = waiting, a soldier shifts his weight, scans his arc and checks his gun now and then."));
static TAutoConsoleVariable<float> CVarSoldierWounded(TEXT("zs.Soldier.Wounded"), 0.45f,
	TEXT("Round 5: below this share of his health a soldier is hurt: slower, bent over and limping. 0 = never."));
static TAutoConsoleVariable<float> CVarSealWardrobe(TEXT("zs.Seal.Wardrobe"), 1.f, TEXT("SEAL raid: how much the fighters' clothes differ from man to man (0 = as made). Read as they spawn."));
static TAutoConsoleVariable<float> CVarSealYours(TEXT("zs.Seal.Yours"), 4.f,
	TEXT("SEAL missions: a man you can see is yours for so many seconds - the team shoots at him, mostly to keep his head down - before they finish it. (Round 10: in Kuwait\n")
	TEXT("the team had 60 of 65, and you watched.) Not when he is close to you or you have been hit. 0 = as it was."));
static TAutoConsoleVariable<float> CVarSealSquadHealth(TEXT("zs.Seal.SquadHealth"), 190.f, TEXT("SEAL raid: a team mate's health. Read as he spawns."));
static TAutoConsoleVariable<float> CVarSoldierStagger(TEXT("zs.Soldier.Stagger"), 0.5f,
	TEXT("Round 5: seconds a heavy hit (a fifth of his health or more) puts him back a step or two, his move broken off. 0 = none. Never a tier 4."));
static TAutoConsoleVariable<int32> CVarSoldierTiers(TEXT("zs.Soldier.Tiers"), 1,
	TEXT("Round 5: 1 = gaits by tier: tier 1 quick and low; their tier 4 lumbers - no running, no hiding, he walks at you firing and stops at about 12 m."));
static TAutoConsoleVariable<int32> CVarSoldierSignals(TEXT("zs.Soldier.Signals"), 1,
	TEXT("Round 5: 1 = when you give an order your squad's lead man signals it: a point where you sent them (move up, breach), ahead (follow), a raised fist (hold)."));
static TAutoConsoleVariable<int32> CVarSoldierCam(TEXT("zs.Soldier.Cam"), 0,
	TEXT("Dev (pictures): a camera on one soldier, the nearest to you of: 1 theirs (a man in a fight first), 2 our infantry sections, 3 your squad, 4 their tier 4, 5 theirs in cover, 6 your squad's lead (who signals your orders). It stays on him till 7 s after he falls. 0 = off."));
static TAutoConsoleVariable<FString> CVarSoldierCamGun(TEXT("zs.Soldier.CamGun"), TEXT(""),
	TEXT("Dev (pictures, holds-r6): with zs.Soldier.Cam, only a man holding this gun (the end of its id: MG42, BAR, MP40, GARAND, THOMPSON, G41). Empty = any. Set it before zs.Soldier.Cam."));
static TAutoConsoleVariable<FString> CVarSoldierCamView(TEXT("zs.Soldier.CamView"), TEXT("380 120 70"),
	TEXT("Dev: the soldier camera's distance (cm), height over his feet (cm) and angle round from his facing (degrees, + = to his right)."));
static TAutoConsoleVariable<int32> CVarSoldierDemo(TEXT("zs.Soldier.Demo"), 0,
	TEXT("Dev (pictures): the man under zs.Soldier.Cam does it now: 1 reload, 2 a heavy hit from the camera's side, 3 killed (from the camera's side), 4 a gun check, 5 a point, 6 a raised fist. Goes back to 0."));
static TAutoConsoleVariable<float> CVarSoldierBlindFire(TEXT("zs.Soldier.BlindFire"), 0.3f,
	TEXT("Round 5: the chance, every few seconds, that a Reich soldier (not a machine knight) ducked behind his cover with you known to be out there holds his gun up over it and fires a burst he cannot aim (about a tenth of his aimed chance). 0 = never."));

namespace
{
	/** How far a rifle shot carries, for every fighter's gun: made once, kept for the session. */
	USoundAttenuation* ShotAttenuation()
	{
		static TWeakObjectPtr<USoundAttenuation> Cached;
		if (!Cached.IsValid())
		{
			USoundAttenuation* A = NewObject<USoundAttenuation>(GetTransientPackage());
			A->Attenuation.bAttenuate = true;
			A->Attenuation.bSpatialize = true;
			A->Attenuation.AttenuationShape = EAttenuationShape::Sphere;
			A->Attenuation.AttenuationShapeExtents = FVector(500.f);
			A->Attenuation.FalloffDistance = 14000.f;
			A->AddToRoot();
			Cached = A;
		}
		return Cached.Get();
	}

	float DistPointToSegment(const FVector& P, const FVector& A, const FVector& B)
	{
		return FVector::Dist(P, FMath::ClosestPointOnSegment(P, A, B));
	}
}

AZSRaidSoldier::AZSRaidSoldier()
{
	PrimaryActorTick.bCanEverTick = true;

	// Bullets and sight lines meet the body, not the capsule (the zombies' recipe).
	UCapsuleComponent* Capsule = GetCapsuleComponent();
	Capsule->InitCapsuleSize(34.f, 90.f);
	Capsule->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Capsule->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	USkeletalMeshComponent* Body = GetMesh();
	Body->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -90.f), FRotator(0.f, -90.f, 0.f));
	Body->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Body->SetCollisionObjectType(ECC_PhysicsBody);
	Body->SetCollisionResponseToAllChannels(ECR_Ignore);
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Block);
	Body->SetGenerateOverlapEvents(false);
	// (Forty of them: nobody is animated while nobody is looking.)
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;

	Health = CreateDefaultSubobject<UZSHealthComponent>(TEXT("Health"));

	AimBody = CreateDefaultSubobject<USceneComponent>(TEXT("AimBody"));
	AimBody->SetupAttachment(Body);
	AimHead = CreateDefaultSubobject<USceneComponent>(TEXT("AimHead"));
	AimHead->SetupAttachment(Body);

	AIControllerClass = AAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
	bUseControllerRotationYaw = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->bUseControllerDesiredRotation = false;
	Move->MaxWalkSpeed = 150.f;
	Move->MaxWalkSpeedCrouched = 120.f;
	Move->MaxAcceleration = 1400.f;
	Move->BrakingDecelerationWalking = 1600.f;
	Move->GetNavAgentPropertiesRef().bCanCrouch = true;
	Move->SetCrouchedHalfHeight(62.f);
	Move->bCanWalkOffLedgesWhenCrouching = true;
	Move->bUseRVOAvoidance = true;
	Move->AvoidanceConsiderationRadius = 220.f;
	Move->AvoidanceWeight = 0.5f;
}

void AZSRaidSoldier::BeginPlay()
{
	// No blood or bullet-hole decals on the men themselves: on a moving body they swim, and a pool on the street
	// painted the legs of whoever stood in it. (Again a moment later, for the parts their look adds.)
	auto NoDecals = [](AActor* A)
	{
		TInlineComponentArray<UPrimitiveComponent*> Parts(A);
		for (UPrimitiveComponent* M : Parts)
		{
			if (M->bReceivesDecals) { M->SetReceivesDecals(false); }
		}
	};
	NoDecals(this);
	FTimerHandle NoDecalsLater;
	GetWorldTimerManager().SetTimer(NoDecalsLater, FTimerDelegate::CreateWeakLambda(this, [this, NoDecals]() { NoDecals(this); }), 1.f, false);
	if (!bCustomTuning)
	{
		if (Team == EZSRaidTeam::Seal)
		{
			// The partners: better shots than the guards, quicker to react, and hard to put down.
			MaxHealth = AZSRaidTerrain::IsSealTheatre() ? CVarSealSquadHealth.GetValueOnGameThread() : 320.f;   // (Afghanistan: they go down, and somebody has to go and get them)
			BaseHitChance = 0.5f;
			SightRange = AlertSightRange = 9000.f;
			SightHalfAngle = 100.f;
			RunSpeed = 520.f;
			WalkSpeed = 190.f;
		}
		else
		{
			MaxHealth = FMath::Max(CVarRaidEnemyHealth.GetValueOnGameThread() * Toughness, 1.f);
		}
	}
	Health->MaxHealth = MaxHealth;
	if (Team == EZSRaidTeam::Seal)
	{
		Health->RegenDelay = 6.f;
		Health->RegenRate = 20.f;
	}

	Super::BeginPlay();

	Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();

	// The body, animated by the player's own rifle set.
	USkeletalMeshComponent* Body = GetMesh();
	static IConsoleVariable* KitVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.SealKit"));
	const bool bOwnBody = BodyIndex >= ZSCharacterCatalog::SealBody;   // (the SEAL raid's people: dressed as they were made)
	const bool bFieldKit = !bOwnBody && Team == EZSRaidTeam::Seal && (!KitVar || KitVar->GetInt() != 0)
		&& (CallSign.ToString() == TEXT("Mako") || CallSign.ToString() == TEXT("Brick") || CallSign.ToString() == TEXT("Doc"));
	static IConsoleVariable* MilitiaVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.MilitiaKit"));
	// (1947's soldiers wear their own bodies: the militia's clothes are the desert mission's.)
	const AZSGameMode_Raid* Mode = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
	const bool bWarGame = Mode && Mode->IsWar();
	const bool bMilitia = !bWarGame && !bOwnBody && Team == EZSRaidTeam::Hostile && (!MilitiaVar || MilitiaVar->GetInt() != 0) && ZSCharacterCatalog::LoadBody(ZSCharacterCatalog::ModularBody);
	if (bFieldKit || bMilitia)
	{
		BodyIndex = ZSCharacterCatalog::ModularBody;   // (no gas masks or hazmat hoods: soldiers and fighters, not survivors)
	}
	const bool bKit = BodyIndex == ZSCharacterCatalog::KitBody;
	const ZSSealKit::FKit Kit = !bKit ? ZSSealKit::FKit() : Wears.IsEmpty() ? ZSSealKit::Current(this) : ZSSealKit::Parse(Wears, ZSSealKit::Issue());
	USkeletalMesh* BodyMesh = bKit ? ZSSealKit::LeaderMesh(Kit) : nullptr;
	if (!BodyMesh) { BodyMesh = ZSCharacterCatalog::LoadBody(BodyIndex); }
	if (!BodyMesh)
	{
		BodyMesh = ZSCharacterCatalog::LoadBody(0);
	}
	if (BodyMesh)
	{
		Body->SetSkeletalMeshAsset(BodyMesh);
		Body->SetAnimationMode(EAnimationMode::AnimationBlueprint);
		Body->SetAnimInstanceClass(UZSPlayerBodyAnimInstance::StaticClass());
		BodyAnim = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		if (bFieldKit || bMilitia)
		{
			if (bFieldKit) { PutOnFieldKit(); } else { PutOnMilitiaKit(); }
			// (The kit's face version of the body has its own skeleton: putting it on made a new anim instance.)
			BodyAnim = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		}
		// 1947, round 4: a Reich man whose own model is not imported yet wears a US one, dressed as theirs in code.
		ZSCharacterCatalog::ApplyWarGrade(Body, BodyIndex);
		if (bKit) { ZSSealKit::Dress(this, Body, Kit, WornParts); }
		// (The raid's own men keep their sharp textures from the start: in the helicopter the man beside you sat there in blurred cloth.)
		if (BodyIndex >= ZSCharacterCatalog::SealBody && BodyIndex < ZSCharacterCatalog::SealBodyEnd) { Body->bForceMipStreaming = true; }
		const bool bMako = BodyIndex == ZSCharacterCatalog::MarksmanBody;
		if (Team == EZSRaidTeam::Seal && (bMako || BodyIndex == ZSCharacterCatalog::SealBody + 1 || BodyIndex == ZSCharacterCatalog::CorpsmanBody))
		{
			// (Their packs and vests were painted a yellow tan that glowed orange in the low sun: down to coyote brown.)
			for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
			{
				if (UMaterialInstanceDynamic* MID = Body->CreateAndSetMaterialInstanceDynamic(i))
				{
					FLinearColor Own = FLinearColor::White;
					MID->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Tint")), Own);
					MID->SetVectorParameterValue(TEXT("Tint"), Own * (bMako ? FLinearColor(0.86f, 0.88f, 0.92f) : FLinearColor(0.72f, 0.75f, 0.80f)));
					MID->SetScalarParameterValue(TEXT("Saturation"), bMako ? 0.82f : 0.72f);
				}
			}
		}
		if (bOwnBody && Team == EZSRaidTeam::Hostile && !bLeader && CVarSealWardrobe.GetValueOnGameThread() > 0.f)
		{
			// (Four bodies for fifty men: no two in the same cloth - washed out, dyed darker, more or less of the road on them.)
			static const FLinearColor Cloth[] = { FLinearColor(1.f, 1.f, 1.f), FLinearColor(0.72f, 0.74f, 0.80f), FLinearColor(1.12f, 1.02f, 0.86f), FLinearColor(0.80f, 0.86f, 0.74f),
				FLinearColor(0.62f, 0.58f, 0.55f), FLinearColor(1.18f, 1.14f, 1.08f), FLinearColor(0.95f, 0.80f, 0.68f) };
			const float K = FMath::Clamp(CVarSealWardrobe.GetValueOnGameThread(), 0.f, 1.f);
			const FLinearColor C = FMath::Lerp(FLinearColor::White, Cloth[FMath::RandRange(0, int32(UE_ARRAY_COUNT(Cloth)) - 1)] * FMath::FRandRange(0.9f, 1.1f), K);
			const float Sat = FMath::Lerp(1.f, FMath::FRandRange(0.78f, 1.1f), K), Dust = FMath::FRandRange(0.f, 0.07f) * K;
			for (int32 i = 0; i < Body->GetNumMaterials(); ++i)
			{
				if (UMaterialInstanceDynamic* MID = Body->CreateAndSetMaterialInstanceDynamic(i))
				{
					FLinearColor Own = FLinearColor::White;
					MID->GetVectorParameterValue(FHashedMaterialParameterInfo(TEXT("Tint")), Own);
					MID->SetVectorParameterValue(TEXT("Tint"), Own * C);
					MID->SetScalarParameterValue(TEXT("Saturation"), Sat);
					MID->SetScalarParameterValue(TEXT("Dust"), Dust);
				}
			}
		}
		if (Body->DoesSocketExist(TEXT("spine_02")))
		{
			AimBody->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("spine_02"));
		}
		if (Body->DoesSocketExist(TEXT("head")))
		{
			AimHead->AttachToComponent(Body, FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("head"));
		}
	}

	if (!FMath::IsNearlyEqual(BodyScale, 1.f))
	{
		SetActorScale3D(FVector(FMath::Clamp(BodyScale, 0.8f, 1.3f)));
	}
	SpawnGun();

	Health->OnDamaged.AddDynamic(this, &AZSRaidSoldier::HandleDamaged);
	Health->OnDeath.AddDynamic(this, &AZSRaidSoldier::HandleDeath);

	if (Raid.IsValid())
	{
		Raid->RegisterSoldier(this);
	}
	if (Team == EZSRaidTeam::Hostile)
	{
		if (UZSAimAssistSubsystem* Assist = GetWorld()->GetSubsystem<UZSAimAssistSubsystem>())
		{
			Assist->RegisterTarget(this, AimBody, AimHead, 34.f);
		}
	}

	LookYaw = DesiredYaw = LastYaw = GetActorRotation().Yaw;
	if (!bHasPost)
	{
		PostLocation = GetActorLocation();
		PostYaw = LookYaw;
		bHasPost = true;
	}
	PushDelay = FMath::FRandRange(1.5f, 5.f);
	ThinkTimer = FMath::FRandRange(0.f, 0.2f);
	// (Round 5: each man's own rhythm for his idles - the weight shift's period, the first gun check.)
	IdleSeed = FMath::FRand();
	NextGunCheck = GetWorld()->GetTimeSeconds() + FMath::FRandRange(6.f, 22.f);
	bAlerted = Team == EZSRaidTeam::Seal;
	State = StartState;
	{
		const float Pace = FMath::Clamp(CVarRaidPace.GetValueOnGameThread(), 0.5f, 1.5f);
		WalkSpeed *= Pace;
		RunSpeed *= Pace;
	}
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
	// (The floor under a man who has not moved is still the same floor: asked for all 80 every frame it was 2.8 of the frame's
	// 18 ms in the valley.)
	GetCharacterMovement()->bAlwaysCheckFloor = false;
}

void AZSRaidSoldier::SpawnGun()
{
	const ZSWeaponCatalog::FEntry* Entry = ZSWeaponCatalog::Find(GunId);
	if (!Entry || !Entry->Class)
	{
		Entry = ZSWeaponCatalog::Find(TEXT("SF_M4"));
	}
	if (!Entry || !Entry->Class)
	{
		return;
	}
	AZSWeaponBase* W = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(Entry->Class, GetActorTransform(), this, this, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!W)
	{
		return;
	}
	W->ItemId = Entry->ItemId;
	W->Attachments = GunParts;
	W->FinishSpawning(GetActorTransform());
	W->PrepareThirdPerson();
	W->SetSightGlow(0.f, FMath::Max(CVarSoldierGunGlow.GetValueOnGameThread(), 0.f));
	W->SetActorEnableCollision(false);
	Gun = W;
	RoundsInMag = FMath::Max(W->Stats.MagSize, 5);
	if (W->FireSound)
	{
		ShotSound = W->FireSound;
	}
	else if (W->GetLoadedAnims().FireSounds.Num() > 0)
	{
		ShotSound = W->GetLoadedAnims().FireSounds[0];
	}
}

FLinearColor AZSRaidSoldier::ShotColour() const
{
	if (BoltColor.A <= 0.f)
	{
		return BoltColor;
	}
	const EZSWarSide Make = ZSWar::GunSide(Gun && !Gun->ItemId.IsNone() ? Gun->ItemId : GunId);
	return Make != EZSWarSide::None ? ZSWar::BoltColor(Make) : BoltColor;
}

void AZSRaidSoldier::SetGunAwake(bool bAwake)
{
	// The gun is a full weapon actor (its own tick, a hidden driver rig, an animated mesh): all of that only matters
	// while somebody can see it.
	if (!Gun || bGunAwake == bAwake)
	{
		return;
	}
	bGunAwake = bAwake;
	Gun->SetActorTickEnabled(bAwake);
	if (!bAwake)
	{
		Gun->KillMuzzleLight();   // (its tick fades the flash: asleep, a shot's light stayed lit on a dead man's gun)
	}
	TInlineComponentArray<USkeletalMeshComponent*> Rigs(Gun);
	for (USkeletalMeshComponent* Rig : Rigs)
	{
		Rig->SetComponentTickEnabled(bAwake);
	}
}

void AZSRaidSoldier::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (Raid.IsValid())
	{
		Raid->UnregisterSoldier(this);
	}
	if (UWorld* World = GetWorld())
	{
		if (UZSAimAssistSubsystem* Assist = World->GetSubsystem<UZSAimAssistSubsystem>())
		{
			Assist->UnregisterTarget(this);
		}
	}
	if (Gun)
	{
		Gun->Destroy();
		Gun = nullptr;
	}
	Super::EndPlay(EndPlayReason);
}

// ---- Where things are -------------------------------------------------------------------------------------------

FVector AZSRaidSoldier::GetFeetLocation() const
{
	return GetActorLocation() - FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
}

FVector AZSRaidSoldier::GetEyeLocation() const
{
	return GetFeetLocation() + FVector(0.f, 0.f, bIsCrouched ? 108.f : 166.f);
}

FVector AZSRaidSoldier::GetChestLocation() const
{
	return GetFeetLocation() + FVector(0.f, 0.f, bIsCrouched ? 78.f : 128.f);
}

bool AZSRaidSoldier::GetTargetPoints(const AActor* Actor, FVector& OutChest, FVector& OutHead)
{
	if (const AZSRaidSoldier* Soldier = Cast<AZSRaidSoldier>(Actor))
	{
		OutChest = Soldier->GetChestLocation();
		OutHead = Soldier->GetEyeLocation();
		return true;
	}
	const ACharacter* Char = Cast<ACharacter>(Actor);
	if (!Char)
	{
		return false;
	}
	const FVector Feet = Char->GetActorLocation() - FVector(0.f, 0.f, Char->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	OutChest = Feet + FVector(0.f, 0.f, Char->bIsCrouched ? 72.f : 126.f);
	OutHead = Feet + FVector(0.f, 0.f, Char->bIsCrouched ? 102.f : 164.f);
	if (const AZSPlayerCharacter* Player = Cast<AZSPlayerCharacter>(Char))
	{
		// Leaning out of cover: the head (and a shoulder) go out to the side; the rest stays behind the wall.
		const FVector Right = FRotationMatrix(FRotator(0.f, Player->GetActorRotation().Yaw, 0.f)).GetUnitAxis(EAxis::Y);
		OutHead += Right * Player->GetLean() * 34.f;
		OutChest += Right * Player->GetLean() * 12.f;
	}
	return true;
}

bool AZSRaidSoldier::IsTargetAlive(const AActor* Actor)
{
	if (!IsValid(Actor))
	{
		return false;
	}
	if (const AZSRaidSoldier* Soldier = Cast<AZSRaidSoldier>(Actor))
	{
		return Soldier->IsFit();
	}
	const UZSHealthComponent* H = UZSHealthComponent::FindOn(Actor);
	return H && !H->IsDead();
}

bool AZSRaidSoldier::GetTeamOf(const AActor* Actor, EZSRaidTeam& OutTeam)
{
	if (const AZSRaidSoldier* Soldier = Cast<AZSRaidSoldier>(Actor))
	{
		OutTeam = Soldier->Team;
		return true;
	}
	if (Cast<AZSPlayerCharacter>(Actor))
	{
		OutTeam = EZSRaidTeam::Seal;
		return true;
	}
	return false;
}

// ---- Orders and stimuli -----------------------------------------------------------------------------------------

void AZSRaidSoldier::SetGuardPost(const FVector& Post, float FaceYaw)
{
	PostLocation = Post;
	PostYaw = LookYaw = FaceYaw;
	bHasPost = true;
}

void AZSRaidSoldier::SetPatrol(const TArray<FVector>& Route)
{
	PatrolRoute = Route;
	PatrolIndex = 0;
	PatrolWaitUntil = 0.0;
	if (Route.Num() >= 2 && IsFit() && State == EZSRaidState::Guard)
	{
		EnterState(EZSRaidState::Patrol);
	}
	StartState = Route.Num() >= 2 ? EZSRaidState::Patrol : EZSRaidState::Guard;
}

void AZSRaidSoldier::StandDown()
{
	if (!IsFit())
	{
		return;
	}
	StopMoving();
	Target = nullptr;
	bTargetVisible = false;
	bHasLastKnown = false;
	bGoingToCover = bInCover = bDucked = bChasing = bRejoining = false;
	BurstLeft = 0;
	EnterState(StartState);
	LookYaw = GetActorRotation().Yaw;
}

bool AZSRaidSoldier::IsOnPatrolOutside() const
{
	return StartState == EZSRaidState::Patrol && PatrolRoute.Num() >= 2 && (FMath::Abs(PatrolRoute[0].X) > 3500.f || FMath::Abs(PatrolRoute[0].Y) > 3000.f);
}

void AZSRaidSoldier::SetFollow(AActor* InLeader, const FVector2D& Offset)
{
	Leader = InLeader;
	FollowOffset = Offset;
	StartState = EZSRaidState::Follow;
	if (IsFit() && State != EZSRaidState::Combat)
	{
		EnterState(EZSRaidState::Follow);
	}
}

void AZSRaidSoldier::HearNoise(const FVector& Where, bool bGunfire)
{
	// (The squad is told what matters by the team leader's game mode, not by ear.)
	if (!IsFit() || Team == EZSRaidTeam::Seal)
	{
		return;
	}
	if (State == EZSRaidState::Combat && (bTargetVisible || TimeSinceSeen < 4.f))
	{
		return;   // busy with someone he can see
	}
	if (bGunfire)
	{
		bAlerted = true;
	}
	if (bHoldsPost && State != EZSRaidState::Combat)
	{
		StandTo(Where, bGunfire);   // his job is where he stands
		return;
	}
	// He knows roughly where it came from, not exactly.
	const float Error = bGunfire ? 350.f : 150.f;
	const FVector Heard = Where + FVector(FMath::FRandRange(-Error, Error), FMath::FRandRange(-Error, Error), 0.f);
	if (State == EZSRaidState::Investigate || State == EZSRaidState::Combat)
	{
		// Already on his way to something: he corrects where to, without stopping to wonder again (and not for every
		// shot of a burst: only when the sound has moved).
		if (!bHasLastKnown || FVector::DistSquared2D(LastKnown, Where) > FMath::Square(700.f))
		{
			LastKnown = Heard;
			bHasLastKnown = true;
		}
		return;
	}
	LastKnown = Heard;
	bHasLastKnown = true;
	EnterState(EZSRaidState::Investigate);
}

void AZSRaidSoldier::AlertTo(const FVector& Where, AActor* Enemy)
{
	if (!IsFit())
	{
		return;
	}
	bAlerted = true;
	LastKnown = Where;
	bHasLastKnown = true;
	if (State != EZSRaidState::Combat)
	{
		if (IsTargetAlive(Enemy))
		{
			Target = Enemy;
		}
		TimeSinceSeen = 0.f;
		ReactionUntil = GetWorld()->GetTimeSeconds() + FMath::FRandRange(0.35f, 0.9f);
		EnterState(EZSRaidState::Combat);
	}
}

FString AZSRaidSoldier::Doing() const
{
	const double Now = GetWorld()->GetTimeSeconds();
	const AAIController* AI = Cast<AAIController>(GetController());
	return FString::Printf(TEXT("state %d%s%s%s%s%s%s%s%s, unseen %.0f s, push after %.0f, down %.0f s more, speed %.0f, move %d ok %d, known %.0f m off"), int32(State), bHunter ? TEXT(" hunter") : TEXT(""), bHoldsPost ? TEXT(" post") : TEXT(""), bBounding ? TEXT(" bounding") : TEXT(""),
		bGoingToCover ? TEXT(" to-cover") : TEXT(""), bInCover ? TEXT(" in-cover") : TEXT(""), bDucked ? TEXT(" ducked") : TEXT(""), bIsCrouched ? TEXT(" crouched") : TEXT(""), bChasing ? TEXT(" chasing") : TEXT(""),
		TimeSinceSeen, PushDelay, FMath::Max(0.0, DuckUntil - Now), GetVelocity().Size2D(), AI ? int32(AI->GetMoveStatus()) : -1, bLastMoveOk ? 1 : 0, FVector::Dist2D(LastKnown, GetActorLocation()) / 100.f);
}

void AZSRaidSoldier::StandTo(const FVector& Where, bool bGunfire)
{
	if (!IsFit() || Team == EZSRaidTeam::Seal)
	{
		return;
	}
	if (bGunfire)
	{
		bAlerted = true;
	}
	WatchYaw = (Where - GetActorLocation()).Rotation().Yaw;
	bWatching = true;
	if (State == EZSRaidState::Guard)
	{
		LookYaw = WatchYaw;
		NextLookTime = GetWorld()->GetTimeSeconds() + FMath::FRandRange(2.f, 4.f);
	}
}

void AZSRaidSoldier::Suppress(float Seconds)
{
	if (!IsFit())
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	SuppressedUntil = FMath::Max(SuppressedUntil, Now + Seconds);
	// In a fight and not running somewhere: he gets small. (Round 5: not a machine knight - he keeps walking at you.)
	const bool bKnight = MotionOn() && CVarSoldierTiers.GetValueOnGameThread() != 0 && GaitTier() >= 4;
	if (State == EZSRaidState::Combat && !bMoving && Team == EZSRaidTeam::Hostile && !bKnight)
	{
		if (Seconds > 1.f && FMath::FRand() < 0.3f && Raid.IsValid())
		{
			Raid->EnemyShout(this, AZSGameMode_Raid::EShout::Pinned);
		}
		DuckUntil = FMath::Max(DuckUntil, Now + Seconds * 0.8);
		if (bInCover && TacKind == 2 && UsesTactics()) { if (bPeeking) { Out(false); } return; }      // (at a corner: back behind it)
		bDucked = true;
		Crouch();
	}
}

void AZSRaidSoldier::Flash(float Seconds)
{
	if (!IsFit())
	{
		return;
	}
	FlashedUntil = FMath::Max(FlashedUntil, GetWorld()->GetTimeSeconds() + Seconds);
	BurstLeft = 0;
	Suppress(Seconds + 1.5f);
}

bool AZSRaidSoldier::IsFlashed() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < FlashedUntil;
}

bool AZSRaidSoldier::CoverHides(const FVector& Feet, const FVector& EnemyChest) const
{
	// A man kneeling at Feet (his head about a metre up) against an enemy looking from his own eye height: hidden
	// only if something close stands in that line. (A far wall is not cover; it is just a wall.)
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidCoverHides), false, this);
	if (const AActor* Enemy = Target.Get())
	{
		Q.AddIgnoredActor(Enemy);
	}
	FHitResult Low;
	return GetWorld()->LineTraceSingleByChannel(Low, Feet + FVector(0.f, 0.f, 88.f), EnemyChest + FVector(0.f, 0.f, 36.f), ECC_Visibility, Q) && Low.Distance < 190.f;
}

bool AZSRaidSoldier::FindCover(const FVector& EnemyChest, const FVector& Centre, float MaxRadius, FVector& OutSpot) const
{
	const FZSCost Cost(TEXT("cover"));
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(World);
	if (!Nav)
	{
		return false;
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidCover), false, this);
	if (const AActor* Enemy = Target.Get())
	{
		Q.AddIgnoredActor(Enemy);
	}
	const FVector Me = GetActorLocation();
	const float EnemyDist = FVector::Dist2D(Me, EnemyChest);
	const float Phase = FMath::FRandRange(0.f, 360.f);
	const ANavigationData* NavData = Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate);
	TArray<TPair<float, FVector>, TInlineAllocator<16>> Found;
	for (const float R : { 0.f, 180.f, 360.f, 600.f, 900.f })
	{
		if (R > MaxRadius)
		{
			break;
		}
		const int32 Count = R < 1.f ? 1 : 12;
		for (int32 i = 0; i < Count; ++i)
		{
			const FVector Offset = FRotator(0.f, Phase + i * 30.f, 0.f).Vector() * R;
			FNavLocation On;
			if (!Nav->ProjectPointToNavigation(Centre + Offset, On, FVector(90.f, 90.f, 180.f)))
			{
				continue;
			}
			const FVector Feet = On.Location;
			const float ToEnemy = FVector::Dist2D(Feet, EnemyChest);
			// Not at his feet, not a run toward him, and on the same level as the search (no dropping off a roof).
			if (ToEnemy < 600.f || ToEnemy < EnemyDist * 0.6f || FMath::Abs(Feet.Z - (Centre.Z - GetCapsuleComponent()->GetScaledCapsuleHalfHeight())) > 120.f)
			{
				continue;
			}
			// Not the one he could not get to last time.
			if (!BadCoverSpot.IsZero() && FVector::DistSquared2D(BadCoverSpot, Feet) < FMath::Square(160.f))
			{
				continue;
			}
			// Kneeling there he is hidden by something close; standing there he can shoot.
			if (!CoverHides(Feet, EnemyChest))
			{
				continue;
			}
			FHitResult High;
			if (World->LineTraceSingleByChannel(High, Feet + FVector(0.f, 0.f, 160.f), EnemyChest, ECC_Visibility, Q))
			{
				continue;
			}
			// Nobody else's spot.
			bool bTaken = false;
			if (Raid.IsValid())
			{
				for (const AZSRaidSoldier* Other : Raid->GetSoldiers())
				{
					if (Other && Other != this && Other->IsFit() && (FVector::DistSquared2D(Other->GetActorLocation(), Feet) < FMath::Square(130.f)
						|| ((Other->bGoingToCover || Other->bInCover) && FVector::DistSquared2D(Other->CoverSpot, Feet) < FMath::Square(130.f))))
					{
						bTaken = true;
						break;
					}
					// (Nor where a man lies: the next guard knelt upright on top of the last one's body behind the same crate.)
					if (Other && Other != this && !Other->IsFit() && Other->GetMesh()
						&& FVector::DistSquared2D(Other->GetMesh()->Bounds.Origin, Feet) < FMath::Square(110.f))
					{
						bTaken = true;
						break;
					}
				}
			}
			// (One of Kestrel does not take the crate his team leader is kneeling behind.)
			if (bTaken || (Team == EZSRaidTeam::Seal && Leader.IsValid() && FVector::DistSquared2D(Leader->GetActorLocation(), Feet) < FMath::Square(160.f)))
			{
				continue;
			}
			Found.Emplace(FVector::Dist2D(Me, Feet) + FMath::Abs(ToEnemy - 2500.f) * 0.05f, Feet);
		}
		// The nearest ring that has one he can walk to (and not by way of the far side of the building): the best
		// few are tried in order, so a sill two metres away through a wall does not hide the crate six metres off.
		Found.Sort([](const TPair<float, FVector>& L, const TPair<float, FVector>& R) { return L.Key < R.Key; });
		for (int32 i = 0; i < FMath::Min(Found.Num(), 3); ++i)
		{
			const FVector Spot = Found[i].Value;
			const float Straight = FVector::Dist2D(Me, Spot);
			if (Straight > 110.f && NavData)
			{
				const FPathFindingResult Path = Nav->FindPathSync(FPathFindingQuery(this, *NavData, Me, Spot));
				if (!Path.IsSuccessful() || Path.IsPartial() || !Path.Path.IsValid() || Path.Path->GetLength() > FMath::Max(Straight * 2.f, 600.f))
				{
					continue;
				}
			}
			OutSpot = Spot;
			return true;
		}
		Found.Reset();
	}
	return false;
}

void AZSRaidSoldier::Spot(AActor* Enemy, const FVector& Where)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bWasAlerted = bAlerted;
	bAlerted = true;
	Target = Enemy;
	LastKnown = Where;
	bHasLastKnown = true;
	TimeSinceSeen = 0.f;
	AcquiredTime = Now;
	Notice = 1.f;
	if (State != EZSRaidState::Combat)
	{
		ReactionUntil = Now + (Team == EZSRaidTeam::Seal ? FMath::FRandRange(0.15f, 0.3f) : FMath::FRandRange(0.3f, 0.6f));
		EnterState(EZSRaidState::Combat);
	}
	(void)bWasAlerted;
	Shout(Enemy, Where);
}

void AZSRaidSoldier::Shout(AActor* Enemy, const FVector& Where)
{
	// A shout (the squad: a word on the radio): his side near by knows where to look. Not for every man he sees.
	const double Now = GetWorld()->GetTimeSeconds();
	if (Raid.IsValid() && Now - LastShoutTime > 5.0)
	{
		LastShoutTime = Now;
		Raid->ReportContact(this, Enemy, Where);
	}
}

// ---- Damage -----------------------------------------------------------------------------------------------------

float AZSRaidSoldier::TakeDamage(float Damage, const FDamageEvent& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
	const double HitNow = GetWorld()->GetTimeSeconds();
	const uint8 Round = RoundIncoming;   // (1 or 2 if this is one of the leader's rounds: taken here, whatever follows)
	RoundIncoming = 0;
	if (HitNow < SafeUntil)
	{
		return 0.f;   // (just helped to his feet)
	}
	// His own side: the guards never hurt each other and the partners never hurt each other, but the team leader's
	// rounds and grenades do hurt his own men (zs.Raid.FriendlyFire of their damage), and he is told so.
	EZSRaidTeam Theirs;
	const AActor* Shooter = EventInstigator ? EventInstigator->GetPawn() : DamageCauser;
	if (Shooter && Shooter != this && GetTeamOf(Shooter, Theirs) && Theirs == Team)
	{
		const float Share = Team == EZSRaidTeam::Seal && Cast<AZSPlayerCharacter>(Shooter) ? AZSGameMode_Raid::FriendlyFireScale() : 0.f;
		if (Share <= 0.f)
		{
			return 0.f;
		}
		Damage *= Share;
		if (Raid.IsValid() && IsFit())
		{
			Raid->NoteOwnFire();
		}
		LastHitCallout = HitNow;   // ("check your fire" says it: not "I'm hit" as well)
		if (Raid.IsValid() && HitNow - LastCheckFire > 6.0)
		{
			LastCheckFire = HitNow;
			Raid->Callout(this, FMath::RandBool() ? TEXT("Check your fire!") : TEXT("Friendly! Watch your fire, One!"), 4);
		}
	}
	if (DamageEvent.IsOfType(FPointDamageEvent::ClassID))
	{
		if (Team == EZSRaidTeam::Hostile && Round && EventInstigator && EventInstigator->IsPlayerController() && Raid.IsValid() && IsFit())
		{
			Raid->NotePlayerHit();
			++PlayerRounds;
			// (Two or three rounds put a man down: a hand at eighty metres does not make it six. Not for pellets.)
			if (Round == 1)
			{
				Damage = FMath::Max(Damage, FMath::Max(CVarRaidMinRoundDamage.GetValueOnGameThread(), 0.f));
			}
			// One in the head is the end of him.
			const FString Bone = static_cast<const FPointDamageEvent&>(DamageEvent).HitInfo.BoneName.ToString();
			if (Round >= 1 && CVarRaidHeadshotKills.GetValueOnGameThread() != 0 && (Bone.Contains(TEXT("head"), ESearchCase::IgnoreCase) || Bone.Contains(TEXT("neck"), ESearchCase::IgnoreCase)))
			{
				const float Armoured = CVarRaidArmouredHead.GetValueOnGameThread();
				if (Toughness >= 1.9f && Armoured > 0.f)
				{
					Damage *= Armoured;   // (round 4: the heavy tiers' heads are armoured)
				}
				else if (const UZSHealthComponent* H = FindComponentByClass<UZSHealthComponent>())
				{
					Damage = FMath::Max(Damage, H->GetHealth() + 1.f);
				}
			}
		}
		const FPointDamageEvent& Point = static_cast<const FPointDamageEvent&>(DamageEvent);
		LastHitLocation = Point.HitInfo.ImpactPoint;
		LastHitDirection = Point.ShotDirection.GetSafeNormal();
		LastHitBone = Point.HitInfo.BoneName;
		// (A round: one of the player's, marked as it hits, or a soldier's. A grenade's or a shell's burst and a rifle butt
		// come as point damage too, and threw bullet sparks, a hit kick and a gun jolt in the gun's colour.)
		bLastHitRound = Round != 0 || Cast<AZSRaidSoldier>(DamageCauser) != nullptr;
		// 1947: the round burns the colour of the gun that fired it.
		LastHitColour = FLinearColor::Transparent;
		if (BoltColor.A > 0.f)
		{
			if (const AZSRaidSoldier* By = Cast<AZSRaidSoldier>(Shooter))
			{
				LastHitColour = By->ShotColour();
			}
			else if (const AZSPlayerCharacter* PlayerBy = Cast<AZSPlayerCharacter>(Shooter))
			{
				const AZSWeaponBase* W = PlayerBy->GetWeaponComponent() ? PlayerBy->GetWeaponComponent()->GetCurrentWeapon() : nullptr;
				const FLinearColor Own = ZSWar::BoltColor(ZSWar::PlayerSide(this));
				LastHitColour = W ? W->GetWarTint(Own) : Own;
			}
		}
	}
	else
	{
		LastHitLocation = GetChestLocation();
		LastHitDirection = DamageCauser ? (GetActorLocation() - DamageCauser->GetActorLocation()).GetSafeNormal() : -GetActorForwardVector();
		LastHitBone = NAME_None;
		bLastHitRound = false;
		LastHitColour = FLinearColor::Transparent;
	}
	// 1947: the squad (the three men of yours, not the infantry sections) takes less of the enemy's fire (zs.War.SquadTaken).
	if (Team == EZSRaidTeam::Seal && AZSRaidTerrain::IsWarTheatre() && Raid.IsValid() && !Cast<AZSPlayerCharacter>(Shooter) && Raid->GetSquad().Contains(this))
	{
		Damage *= FMath::Clamp(CVarWarSquadTaken.GetValueOnGameThread(), 0.f, 2.f);
	}
	if (Damage > 0.f) { UZSFaces::Hurt(this); }
	return Super::TakeDamage(Damage, DamageEvent, EventInstigator, DamageCauser);
}

void AZSRaidSoldier::HandleDamaged(UZSHealthComponent* HealthComp, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser)
{
	if (UZSBloodSubsystem* Blood = GetWorld()->GetSubsystem<UZSBloodSubsystem>())
	{
		Blood->SpawnHitBlood(LastHitLocation, LastHitDirection, 0.8f);
		// 1947: the round strikes his plating - sparks thrown back off him and a ricochet or two skipping on, in the
		// colour of the round (the gun that fired it).
		if (bLastHitRound && LastHitColour.A > 0.f && CVarWarHitSparks.GetValueOnGameThread() > 0.f)
		{
			Blood->SpawnBodySparks(LastHitLocation, LastHitDirection, LastHitColour, FMath::Clamp(CVarWarHitSparks.GetValueOnGameThread(), 0.f, 3.f));
		}
	}
	// Every round moves him: the upper body knocked the way it went (dead or alive: the death clip takes over from it),
	// and the gun thrown off his aim.
	if (bLastHitRound && BodyAnim)
	{
		const bool bHeavy = Damage >= 45.f;
		BodyAnim->AddHitKick(LastHitDirection, (bHeavy ? 1.35f : 1.f) / FMath::Max(1.f, FMath::Sqrt(BodyScale)));
		if (Gun && bHasHeldRotation)
		{
			const FRotator Jolt(FMath::FRandRange(2.5f, 6.f), FMath::FRandRange(-5.f, 5.f), FMath::FRandRange(-6.f, 6.f));
			HeldRotation = (HeldRotation * Jolt.Quaternion()).GetNormalized();
			KickBack = FMath::Max(KickBack, 0.8f);
		}
	}
	if (!IsFit() || (HealthComp && HealthComp->IsDead()))
	{
		return;   // (the round that killed him: no flinch, no shout)
	}
	const double Now = GetWorld()->GetTimeSeconds();
	SuppressedUntil = Now + 1.6;
	if (Team == EZSRaidTeam::Seal && Raid.IsValid() && Now - LastHitCallout > 9.0 && Raid->Callout(this, HealthComp && HealthComp->GetHealth() < HealthComp->MaxHealth * 0.45f
		? TEXT("I'm hit! I'm hit bad!") : TEXT("I'm hit! Still in it."), 2))
	{
		LastHitCallout = Now;
	}
	if (BodyAnim && Now - LastHitReactTime > 0.45)
	{
		LastHitReactTime = Now;
		const float Side = FVector::DotProduct(LastHitDirection, GetActorRightVector());
		BodyAnim->PlayAction(Side > 0.45f ? UZSPlayerBodyAnimInstance::EAction::HitLeft
			: (Side < -0.45f ? UZSPlayerBodyAnimInstance::EAction::HitRight : UZSPlayerBodyAnimInstance::EAction::HitFront));
		// The hit throws the aim: a beat before the next shot.
		NextShotTime = FMath::Max(NextShotTime, Now + 0.35);
		BurstLeft = 0;
		NextBurstTime = FMath::Max(NextBurstTime, Now + FMath::FRandRange(0.35f, 0.7f));
	}
	// Round 5: a heavy hit (a fifth of his health or more) puts him back a step or two the way the round went, his move
	// broken off - a stagger, never a throw (zs.Soldier.Stagger; their machine knights only rock).
	const float StaggerFor = CVarSoldierStagger.GetValueOnGameThread();
	if (MotionOn() && StaggerFor > 0.f && bLastHitRound && MenuPose == 0 && !bRiding && (Damage >= (HealthComp ? HealthComp->MaxHealth : MaxHealth) * 0.2f || Damage >= 45.f)
		&& !(CVarSoldierTiers.GetValueOnGameThread() != 0 && GaitTier() >= 4) && Now >= StaggerUntil + 0.6)
	{
		StaggerDir = FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal();
		if (!StaggerDir.IsNearlyZero())
		{
			StaggerUntil = Now + FMath::Clamp(StaggerFor, 0.1f, 1.5f) * FMath::FRandRange(0.85f, 1.15f);
			StopMoving();
			// (Filmed for the SEAL raid: he folds over the shoulder or the leg that was hit, and is out of the fight for a moment.)
			if (AZSRaidTerrain::IsSealTheatre() && BodyAnim && !bIsCrouched && !BodyAnim->IsPlayingOnce())
			{
				const FString Bone = LastHitBone.ToString();
				const bool bLeg = Bone.StartsWith(TEXT("thigh")) || Bone.StartsWith(TEXT("calf")) || Bone.StartsWith(TEXT("foot")) || Bone == TEXT("pelvis");
				if (UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, bLeg ? TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HitLeg.A_ZS_Seal_HitLeg")
					: TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HitShoulder.A_ZS_Seal_HitShoulder"), nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					BodyAnim->PlayOnce(Clip);
					NextShotTime = FMath::Max(NextShotTime, Now + Clip->GetPlayLength() * 0.75f);
					NextBurstTime = FMath::Max(NextBurstTime, NextShotTime);
				}
			}
		}
	}
	// Shot: he knows which way it came from.
	AActor* Shooter = InstigatedBy ? InstigatedBy->GetPawn() : nullptr;
	EZSRaidTeam ShooterTeam;
	if (Shooter && IsTargetAlive(Shooter) && !(GetTeamOf(Shooter, ShooterTeam) && ShooterTeam == Team))
	{
		AlertTo(Shooter->GetActorLocation(), Shooter);
		Shout(Shooter, Shooter->GetActorLocation());
	}
}

void AZSRaidSoldier::HandleDeath(UZSHealthComponent* HealthComp, AController* Killer, AActor* DamageCauser)
{
	if (CanGoDown())
	{
		GoDown(Killer);
	}
	else
	{
		Die(Killer);
	}
}

void AZSRaidSoldier::Die(AController* Killer)
{
	if (State == EZSRaidState::Dead)
	{
		return;
	}
	const bool bWasDown = State == EZSRaidState::Down;   // (already lying there: nothing knocks him over again)
	State = EZSRaidState::Dead;
	StateTime = 0.f;
	DeathTime = GetWorld()->GetTimeSeconds();
	HelpMate = nullptr;
	bTargetVisible = false;
	Target = nullptr;
	bGoingToCover = bInCover = bDucked = bChasing = bRejoining = false;
	if (LastHitLocation.IsNearlyZero())
	{
		LastHitLocation = GetChestLocation();   // killed without a bullet (a script, a fall)
	}
	// A corpse needs no brain, no health regen, no ticking rifle.
	if (AController* Brain = GetController())
	{
		Brain->StopMovement();
		Brain->UnPossess();
		Brain->Destroy();
	}
	Health->SetComponentTickEnabled(false);
	SetGunAwake(false);
	if (UZSAimAssistSubsystem* Assist = GetWorld()->GetSubsystem<UZSAimAssistSubsystem>())
	{
		Assist->UnregisterTarget(this);
	}

	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	Move->SetComponentTickEnabled(false);

	// He falls as a shot man does - a death clip picked by where the round came from - and only once he is down does
	// the body go limp, with no shove: nobody flies. (Already lying there: nothing knocks him over again.)
	USkeletalMeshComponent* Body = GetMesh();
	if (!bWasDown && !FallThroughClip(LastHitBone == TEXT("head") || LastHitBone == TEXT("neck_01")))
	{
		SettleBody();
		// (No clip to fall through: a light, level push at the chest - never up, never on the head.)
		const FName Bone = Body->GetBoneIndex(TEXT("spine_02")) != INDEX_NONE ? FName(TEXT("spine_02")) : NAME_None;
		Body->AddImpulseAtLocation(FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal() * 400.f, Body->GetBoneLocation(Bone), Bone);
	}
	else if (bWasDown)
	{
		SettleBody();
	}

	// The rifle falls out of his hands to the ground (a fighter's can then be picked up and used: CoD's convention).
	if (Gun && !bWasDown)
	{
		DropGun(Team == EZSRaidTeam::Hostile && CVarRaidPickups.GetValueOnGameThread() != 0);
	}
	else if (Gun && bWasDown && Team == EZSRaidTeam::Hostile && GunDropT < 0.f && CVarRaidPickups.GetValueOnGameThread() != 0)
	{
		bGunDropPickup = true;   // (already lying where it fell: the pickup goes on it now)
		GunDropT = 1.f;
		TickGunDrop(0.f);
	}
	if (Raid.IsValid())
	{
		if (Team == EZSRaidTeam::Hostile && CVarRaidShotLog.GetValueOnGameThread() != 0)
		{
			UE_LOG(LogZS, Log, TEXT("FELL x %.0f y %.0f after %.0f s, prize %s %.0f m off, %d rounds, by %s"), GetActorLocation().X, GetActorLocation().Y, GetGameTimeSinceCreation(),
				*GetNameSafe(Prize.Get()), Prize.IsValid() ? FVector::Dist2D(Prize->GetActorLocation(), GetActorLocation()) / 100.f : -1.f, ShotsFired, *GetNameSafe(Killer ? Killer->GetPawn() : nullptr));
		}
		Raid->NotifySoldierDied(this, Killer);
	}
}

bool AZSRaidSoldier::FallThroughClip(bool bHead)
{
	USkeletalMeshComponent* Body = GetMesh();
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);   // (no more hits on a falling body)
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
	if (StartHitDeath(bHead))
	{
		return true;   // (round 6: the hit, the fold, then the ragdoll - SettleBody on the timer)
	}
	const float Fall = BodyAnim && CVarRaidDeathAnims.GetValueOnGameThread() > 0
		? BodyAnim->PlayDeath(GetActorTransform().InverseTransformVectorNoScale(LastHitDirection), bHead) : 0.f;
	if (Fall <= 0.f)
	{
		return false;
	}
	const bool bLimp = CVarRaidDeathSettle.GetValueOnGameThread() > 0;
	GetWorldTimerManager().SetTimer(SettleTimer, this, &AZSRaidSoldier::SettleBody, FMath::Max(bLimp ? Fall - 0.1f : Fall + 0.1f, 0.2f), false);
	return true;
}

void AZSRaidSoldier::SettleBody()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || Body->IsAnySimulatingPhysics())
	{
		return;
	}
	if (BodyAnim && BodyAnim->IsDying() && CVarRaidDeathSettle.GetValueOnGameThread() <= 0)
	{
		Body->bPauseAnims = true;   // (the last frame, held: nothing left to animate)
		return;
	}
	Body->SetCollisionProfileName(FName(TEXT("Ragdoll")));
	Body->SetCollisionResponseToChannel(ZS_TRACE_WEAPON, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Body->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Body->SetEnableGravity(true);
	Body->SetAllBodiesSimulatePhysics(true);
	Body->SetSimulatePhysics(true);
	Body->SetAllBodiesPhysicsBlendWeight(1.f);
	Body->bBlendPhysics = true;
	// (Damped like a dead weight on sand: a review saw a body roll on over its shoulders, legs over the head.)
	for (FBodyInstance* BI : Body->Bodies)
	{
		if (BI)
		{
			BI->LinearDamping = 0.5f;
			BI->AngularDamping = 3.f;
			BI->UpdateDampingProperties();
		}
	}
	// (The speed the clip had him falling at - capped, so nobody is thrown: at most 2.2 m/s down and 1.2 m/s across.
	// Only from a collapse, which hands over part-way down: a clip that lays him down itself ends at rest, and its last
	// frame's speed made the body slide and bounce on landing.)
	if (HitDeathClip >= 0 && HitDeathT < 0.f)
	{
		// Round 6: every part goes on at the speed the clip had it moving - the head still snapping, the arms still
		// flung, the hips still dropping - capped across the ground and never upward; then the round's own push on the
		// one part it struck. Small numbers: he folds where he stood.
		const float MaxAcross = FMath::Clamp(CVarDeathMaxSpeed.GetValueOnGameThread(), 50.f, 600.f) * (HitDeathClip == ZSDeath6::RunTumble ? 1.25f : 1.f);
		for (int32 i = 0; i < Body->Bodies.Num(); ++i)
		{
			if (FBodyInstance* BI = Body->Bodies[i]; BI && BI->IsValidBodyInstance())
			{
				const FVector BV = CVarDeathBoneVel.GetValueOnGameThread() == 0 ? DeathPelvisVel : (DeathBoneVel.IsValidIndex(i) ? DeathBoneVel[i] : FVector::ZeroVector);
				const FVector BAcross = FVector(BV.X, BV.Y, 0.f).GetClampedToMaxSize(MaxAcross);
				BI->SetLinearVelocity(FVector(BAcross.X, BAcross.Y, FMath::Clamp(BV.Z, -350.f, 40.f)), false);
				// (A part the clip left a little inside the ground or another part eases out of it: at the engine's speed the
				// trooper in the long coat hopped 18 cm as he went limp.)
				BI->SetMaxDepenetrationVelocity(FMath::Max(CVarDeathDepen.GetValueOnGameThread(), 1.f));
			}
		}
		const float Push = FMath::Clamp(CVarDeathPush.GetValueOnGameThread(), 0.f, 3.f);
		FVector Dir = FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal();
		if (Push > 0.f && !Dir.IsNearlyZero())
		{
			// (The part struck, or the nearest part above it that has a body; else the chest.)
			FName PushBone = LastHitBone;
			while (!PushBone.IsNone() && Body->GetBoneIndex(PushBone) != INDEX_NONE && !Body->GetBodyInstance(PushBone, false))
			{
				PushBone = Body->GetParentBone(PushBone);
			}
			if (PushBone.IsNone() || Body->GetBoneIndex(PushBone) == INDEX_NONE || !Body->GetBodyInstance(PushBone, false))
			{
				PushBone = TEXT("spine_02");
			}
			const FString PB = PushBone.ToString();
			const float Speed = PB.Contains(TEXT("head")) || PB.Contains(TEXT("neck")) ? 150.f : (PB.Contains(TEXT("spine")) || PB.Contains(TEXT("pelvis")) ? 100.f : 190.f);
			Dir.Z = -0.12f;
			Body->AddImpulse(Dir * Speed * Push, PushBone, true);
		}
		HitDeathT = 0.f;
		if (CVarDeathBlend.GetValueOnGameThread() > 0.f)
		{
			Body->SetAllBodiesPhysicsBlendWeight(0.f);   // (TickHitDeath brings the ragdoll in over the next moment)
		}
		Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
		return;
	}
	FVector V = BodyAnim && BodyAnim->IsDeathCollapse() ? DeathPelvisVel : FVector::ZeroVector;
	const FVector Across = FVector(V.X, V.Y, 0.f).GetClampedToMaxSize(120.f);
	V = FVector(Across.X, Across.Y, FMath::Clamp(V.Z, -220.f, 30.f));
	Body->SetAllPhysicsLinearVelocity(V);
	Body->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::AlwaysTickPoseAndRefreshBones;
}

bool AZSRaidSoldier::StartHitDeath(bool bHead)
{
	using namespace ZSDeath6;
	if (CVarDeathR6.GetValueOnGameThread() <= 0 || CVarRaidDeathAnims.GetValueOnGameThread() <= 0 || CVarRaidDeathSettle.GetValueOnGameThread() <= 0 || !BodyAnim)
	{
		return false;
	}
	USkeletalMeshComponent* Body = GetMesh();
	// Where the round struck and which way it was going, in his own frame (X forward, Y to his right).
	const FVector L = GetActorTransform().InverseTransformVectorNoScale(LastHitDirection).GetSafeNormal2D();
	const FVector At = GetActorTransform().InverseTransformPositionNoScale(LastHitLocation);
	const FString Bone = LastHitBone.ToString().ToLower();
	const float Half = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const float Up = (At.Z + Half) / FMath::Max(2.f * Half, 1.f);
	enum { ZHead, ZChest, ZGut, ZLeg, ZArm };
	int32 Zone;
	if (bHead || Bone.Contains(TEXT("head")) || Bone.Contains(TEXT("neck"))) { Zone = ZHead; }
	else if (Bone.Contains(TEXT("thigh")) || Bone.Contains(TEXT("calf")) || Bone.Contains(TEXT("foot")) || Bone.Contains(TEXT("ball"))) { Zone = ZLeg; }
	else if (Bone.Contains(TEXT("arm")) || Bone.Contains(TEXT("hand")) || Bone.Contains(TEXT("clavicle"))) { Zone = ZArm; }
	else if (Bone.Contains(TEXT("pelvis")) || Bone == TEXT("spine_01")) { Zone = ZGut; }
	else if (Bone.Contains(TEXT("spine"))) { Zone = ZChest; }
	else { Zone = Up > 0.86f ? ZHead : (Up > 0.62f ? ZChest : (Up > 0.47f ? ZGut : ZLeg)); }
	const bool bRightSide = Bone.EndsWith(TEXT("_r")) || (!Bone.EndsWith(TEXT("_l")) && At.Y > 0.f);
	// (What he was doing: the movement was stopped a line ago, its last update still says how fast he ran.)
	const FVector Vel = GetCharacterMovement()->GetLastUpdateVelocity();
	const bool bWasRunning = Vel.Size2D() > 260.f && FVector::DotProduct(Vel.GetSafeNormal2D(), GetActorForwardVector()) > 0.5f;
	const bool bLow = BodyAnim->GetCrouchAlpha() > 0.5f;
	const bool bFromBehind = L.X > 0.5f;
	const bool bFromSide = FMath::Abs(L.Y) > FMath::Abs(L.X);
	int32 K;
	if (bLow) { K = KneelSlump; }
	else if (bWasRunning) { K = RunTumble; }
	else if (Zone == ZHead) { K = bFromBehind ? HeadFwd : HeadBack; }
	else if (Zone == ZLeg) { K = bRightSide ? LegR : LegL; }
	else if (bFromBehind) { K = BackArch; }
	else if (bFromSide) { K = L.Y > 0.f ? SideR : SideL; }   // (he goes the way the round was going)
	else if (Zone == ZArm) { K = bRightSide ? ShoulderR : ShoulderL; }
	else if (Zone == ZGut) { K = GutFold; }
	else
	{
		// The chest, from the front: punched back - or, struck well off the middle, turned by that shoulder. Not the same
		// fall twice running.
		const int32 Turn = At.Y > 0.f ? ShoulderR : ShoulderL;
		K = FMath::Abs(At.Y) > 11.f ? Turn : ChestBack;
		if (K == LastClip)
		{
			K = K == ChestBack ? (FMath::RandBool() ? GutFold : Turn) : ChestBack;
		}
	}
	if (BodyIndex >= ZSCharacterCatalog::SealBody && Load(SBack))
	{
		int32 Picks[3] = { SBack, STwist, SDrop };
		if (bLow) { Picks[0] = Picks[1] = Picks[2] = SKneel; }
		else if (bWasRunning) { Picks[0] = Picks[1] = SRun; Picks[2] = SFront; }
		else if (Zone == ZHead) { Picks[0] = Picks[1] = Picks[2] = SDrop; }
		else if (bFromBehind) { Picks[0] = Picks[1] = SFront; Picks[2] = SDrop; }
		else if (Zone == ZGut || Zone == ZLeg) { Picks[0] = SGut; Picks[1] = SGut; Picks[2] = STwist; }
		else if (bFromSide || Zone == ZArm) { Picks[0] = Picks[1] = STwist; Picks[2] = SDrop; }
		K = Picks[FMath::RandRange(0, 2)];
		if (K == LastClip) { K = Picks[FMath::RandRange(0, 2)]; }
	}
	if (const int32 Forced = CVarDeathClip.GetValueOnGameThread(); Forced >= 0 && Forced < Num)
	{
		K = Forced;
	}
	UAnimSequence* Clip = Load(K);
	const float Rate = FMath::FRandRange(0.94f, 1.06f);
	const float Len = Clip ? BodyAnim->PlayDeathClip(Clip, Clips[K].BlendIn, Rate) : 0.f;
	if (Len <= 0.f)
	{
		return false;   // (the clips are not on this PC: round 5's deaths)
	}
	LastClip = K;
	HitDeathClip = K;
	HitDeathT = -1.f;
	bHitDeathHeavy = false;
	HitDeathCapped = 0;
	DeathBonePrev.Reset();
	DeathBoneVel.Reset();
	DeathPeakSpeed = DeathRise = 0.f;
	DeathFrom = Body->GetBoneLocation(Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01")));
	const float LimpAt = FMath::Clamp(Clips[K].Limp * FMath::Clamp(CVarDeathLimp.GetValueOnGameThread(), 0.3f, 3.f) / Rate, 0.1f, FMath::Max(Len - 0.03f, 0.1f));
	static const TCHAR* ZoneNames[] = { TEXT("head"), TEXT("chest"), TEXT("gut"), TEXT("leg"), TEXT("arm") };
	UE_LOG(LogZS, Log, TEXT("Death r6: %s takes clip %d %s (hit in the %s, bone %s, the round going %s%s%s), limp at %.2f s"), *GetName(), K, Clips[K].Name, ZoneNames[Zone], *LastHitBone.ToString(),
		bFromBehind ? TEXT("forward: from behind") : (bFromSide ? (L.Y > 0.f ? TEXT("to his right") : TEXT("to his left")) : TEXT("back: from the front")),
		bWasRunning ? TEXT(", running") : TEXT(""), bLow ? TEXT(", low") : TEXT(""), LimpAt);
	GetWorldTimerManager().SetTimer(SettleTimer, this, &AZSRaidSoldier::SettleBody, LimpAt, false);
	return true;
}

void AZSRaidSoldier::TickHitDeath(float Dt)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || Dt <= 0.f)
	{
		return;
	}
	Dt = FMath::Max(Dt, 1.f / 240.f);
	if (HitDeathT < 0.f)
	{
		// The clip still has him: the speed of every part that has a body, for the hand-over.
		const int32 N = Body->Bodies.Num();
		const bool bFirst = DeathBonePrev.Num() != N;
		if (bFirst)
		{
			DeathBonePrev.SetNumZeroed(N);
			DeathBoneVel.SetNumZeroed(N);
		}
		for (int32 i = 0; i < N; ++i)
		{
			const FBodyInstance* BI = Body->Bodies[i];
			if (!BI || BI->InstanceBoneIndex == INDEX_NONE)
			{
				continue;
			}
			const FVector P = Body->GetBoneTransform(BI->InstanceBoneIndex).GetLocation();
			if (!bFirst)
			{
				DeathBoneVel[i] = FMath::Lerp(DeathBoneVel[i], (P - DeathBonePrev[i]) / Dt, 0.65f);
			}
			DeathBonePrev[i] = P;
		}
		return;
	}
	const float Before = HitDeathT;
	HitDeathT += Dt;
	// The ragdoll comes in over a moment (no pop from the clip's pose to the bodies').
	if (const float Blend = CVarDeathBlend.GetValueOnGameThread(); Blend > 0.f && Before < Blend)
	{
		Body->SetAllBodiesPhysicsBlendWeight(FMath::Clamp(HitDeathT / Blend, 0.f, 1.f));
	}
	if (bSettled || HitDeathT > 6.f)
	{
		return;
	}
	// Nobody flies: the hips held under a walking pace across the ground and never rising - whatever the ragdoll, a
	// wall, a stair or another body does to him.
	const FName PelvisBone = Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
	const FVector P = Body->GetBoneLocation(PelvisBone);
	const FVector V = Body->GetPhysicsLinearVelocity(PelvisBone);
	const float Cap = FMath::Clamp(CVarDeathMaxSpeed.GetValueOnGameThread(), 50.f, 600.f) * (HitDeathClip == ZSDeath6::RunTumble ? 1.5f : 1.25f);
	if (V.Size2D() > Cap || V.Z > 60.f)
	{
		const float K = FMath::Min(1.f, Cap / FMath::Max(V.Size2D(), 1.f));
		for (FBodyInstance* BI : Body->Bodies)
		{
			if (BI && BI->IsValidBodyInstance())
			{
				const FVector B = BI->GetUnrealWorldVelocity();
				BI->SetLinearVelocity(FVector(B.X * K, B.Y * K, FMath::Min(B.Z, 60.f)), false);
			}
		}
		++HitDeathCapped;
	}
	DeathPeakSpeed = FMath::Max(DeathPeakSpeed, static_cast<float>(FMath::Min(V.Size(), 5000.0)));
	if (CVarDeathLog.GetValueOnGameThread() != 0 && HitDeathT < 0.6f)
	{
		UE_LOG(LogZS, Log, TEXT("Death trace: %s %.3f s, dt %.4f, hips %.0f above where they were, moving %.0f across %.0f up"), *GetName(), HitDeathT, Dt, P.Z - DeathFrom.Z, V.Size2D(), V.Z);
	}
	DeathRise = FMath::Max(DeathRise, static_cast<float>(P.Z - DeathFrom.Z));
	// Down: a dead weight from here - it settles, and does not slide on down a slope or a stair.
	if (!bHitDeathHeavy && HitDeathT > 0.9f)
	{
		bHitDeathHeavy = true;
		for (FBodyInstance* BI : Body->Bodies)
		{
			if (BI)
			{
				BI->LinearDamping = 1.4f;
				BI->AngularDamping = 5.f;
				BI->UpdateDampingProperties();
			}
		}
	}
}

void AZSRaidSoldier::TrackFallSpeed(float Dt)
{
	if (HitDeathClip >= 0)
	{
		TickHitDeath(Dt);
	}
	if (GetMesh()->IsAnySimulatingPhysics() || Dt <= 0.f)
	{
		return;
	}
	const FName PelvisBone = GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
	const FVector P = GetMesh()->GetBoneLocation(PelvisBone);
	DeathPelvisVel = DeathPelvisPrev.IsZero() ? FVector::ZeroVector : (P - DeathPelvisPrev) / Dt;
	DeathPelvisPrev = P;
}

void AZSRaidSoldier::DropGun(bool bPickup)
{
	if (!Gun)
	{
		return;
	}
	// From where his hands held it, a little forward of the way the round pushed him, down to the floor under it - or
	// the sand, when nothing is under it (a roof's edge, a tower).
	GunDropFrom = Gun->GetActorTransform();
	const FVector From = GunDropFrom.GetLocation();
	const FVector Drift = FVector(LastHitDirection.X, LastHitDirection.Y, 0.f).GetSafeNormal() * FMath::FRandRange(10.f, 35.f);
	FHitResult Ground;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidGunDrop), false, this);
	Q.AddIgnoredActor(Gun);
	FVector Land;
	// (Ground and walls only: a body or a mate under it caught the rifle in mid-air.)
	if (GetWorld()->LineTraceSingleByObjectType(Ground, From + Drift, From + Drift - FVector(0.f, 0.f, 600.f), FCollisionObjectQueryParams(ECC_WorldStatic), Q))
	{
		Land = Ground.ImpactPoint;
	}
	else
	{
		Land = FVector(From.X + Drift.X, From.Y + Drift.Y, AZSRaidTerrain::HeightAt(From.X + Drift.X, From.Y + Drift.Y));
	}
	GunDropTo = FTransform(FRotator(0.f, GunDropFrom.Rotator().Yaw + FMath::FRandRange(-40.f, 40.f), 90.f), Land + FVector(0.f, 0.f, 4.f));
	// (As long as a fall from that height takes, between 0.2 and 0.6 s.)
	GunDropTime = FMath::Clamp(FMath::Sqrt(2.f * FMath::Max(From.Z - Land.Z, 1.f) / 980.f), 0.2f, 0.6f);
	GunDropT = 0.f;
	bGunDropPickup = bPickup;
}

void AZSRaidSoldier::TickGunDrop(float Dt)
{
	if (GunDropT < 0.f || !Gun)
	{
		return;
	}
	GunDropT = FMath::Min(1.f, GunDropT + Dt / FMath::Max(GunDropTime, 0.05f));
	const float Fall = GunDropT * GunDropT;   // (gathering speed, as a dropped thing does)
	const FVector P = FMath::Lerp(GunDropFrom.GetLocation(), GunDropTo.GetLocation(), FVector(GunDropT, GunDropT, Fall));
	const FQuat R = FQuat::Slerp(GunDropFrom.GetRotation(), GunDropTo.GetRotation(), FMath::Min(1.f, GunDropT * 1.3f));
	Gun->SetActorLocationAndRotation(P, R);
	if (GunDropT >= 1.f)
	{
		GunDropT = -1.f;
		if (bGunDropPickup)
		{
			bGunDropPickup = false;
			FActorSpawnParameters SP;
			SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AZSRaidGunPickup* Pick = GetWorld()->SpawnActor<AZSRaidGunPickup>(Gun->GetActorLocation() + FVector(0.f, 0.f, 15.f), FRotator::ZeroRotator, SP))
			{
				Pick->Setup(Gun, Gun->ItemId.IsNone() ? GunId : Gun->ItemId);
			}
		}
	}
}

// ---- Tick -------------------------------------------------------------------------------------------------------

void AZSRaidSoldier::UpdateLensHide()
{
	// (A partner who stepped into the shoulder camera filled half the frame with the blurred inside of his hood: while
	// the lens is within his body, he and his rifle are not drawn - as One's own body is not, the same way.)
	bool bInLens = false;
	// (On his feet only: a downed man's capsule stays where he stood while his body lies elsewhere - he vanished while
	// One stood over the spot helping him up.)
	if (Team == EZSRaidTeam::Seal && IsFit())
	{
		if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
		{
			const FVector C = Cam->GetCameraLocation();
			const FVector F = GetActorLocation();
			const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f;
			bInLens = FVector::Dist2D(C, F) < 58.f && C.Z > F.Z - Half - 10.f && C.Z < F.Z + Half + 30.f;
			// (The set shot over the Broker: a partner standing between it and the body filled the foreground - the
			// review took him for One. Out of the picture while he is in front of the body, in the middle of it.)
			// (Against the shot's own fixed place, not the moving camera, and only from halfway through the move into it -
			// at the start of the hold the camera is still at One's shoulder, and a man beside him vanished from the
			// shoulder view. Hidden inside 34 degrees, shown again only outside 38, so he cannot blink at the edge.)
			const AZSPlayerCharacter* One = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
			bool bShot = false;
			if (!bInLens && One && One->IsInConfirmShot() && One->GetConfirmCam() > 0.5f)
			{
				const FVector SC = One->GetConfirmShotPos();
				const FVector Fwd = One->GetConfirmShotRot().Vector();
				const FVector ToMe = F - SC;
				const float Along = FVector::DotProduct(ToMe, Fwd);
				const float BodyAlong = FVector::DotProduct(One->GetConfirmBodyAt() - SC, Fwd);
				const float Cone = bShotHidden ? 38.f : 34.f;
				bShot = Along > 0.f && Along < BodyAlong + 40.f && FVector::DotProduct(ToMe.GetSafeNormal(), Fwd) > FMath::Cos(FMath::DegreesToRadians(Cone));
			}
			bShotHidden = bShot;
			bInLens |= bShot;
		}
	}
	if (bInLens == (LensHidden.Num() > 0))
	{
		return;
	}
	if (bInLens)
	{
		TArray<UPrimitiveComponent*> Parts;
		GetComponents<UPrimitiveComponent>(Parts);
		if (Gun)
		{
			TArray<UPrimitiveComponent*> FallenGun;
			Gun->GetComponents<UPrimitiveComponent>(FallenGun);
			Parts.Append(FallenGun);
		}
		for (UPrimitiveComponent* P : Parts)
		{
			if (P && P->IsVisible() && !P->bHiddenInGame)
			{
				P->SetVisibility(false);
				LensHidden.Add(P);
			}
		}
		if (LensHidden.Num() == 0)
		{
			LensHidden.Add(nullptr);   // (nothing to hide, but remember the state so it is not tried every frame)
		}
	}
	else
	{
		for (const TWeakObjectPtr<UPrimitiveComponent>& P : LensHidden)
		{
			if (P.IsValid())
			{
				P->SetVisibility(true);
			}
		}
		LensHidden.Reset();
		if (TeamLaser && !IsFit())
		{
			TeamLaser->SetVisibility(false);
		}
	}
}

bool AZSRaidSoldier::CanCrouch() const
{
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (Move && AZSRaidTerrain::IsSealTheatre() && !bIsCrouched && Move->CurrentFloor.bBlockingHit && Move->CurrentFloor.HitResult.ImpactNormal.Z < 0.92f) { return false; }
	// (A lookout's gallery is 80 cm deep behind a rail of 114: kneeling he sees nothing and has a foot in the boards.)
	if (bLookout && AZSRaidTerrain::IsSealTheatre()) { return false; }
	return Super::CanCrouch();
}

void AZSRaidSoldier::FreeIfWedged(float Dt)
{
	// (Round 10: two of the team began every lake mission inside the map's own edge, and a guard in the hospital stood half a
	// minute with his head in a shelf, walking on the spot. Only a man who wants to go, gets nowhere, and really is inside
	// something is moved, and only to the nearest clear floor.)
	const FVector At = GetActorLocation();
	if (!AZSRaidTerrain::IsSealTheatre() || GetLastMovementInputVector().IsNearlyZero(0.05) && GetVelocity().Size2D() < 5.f || FVector::DistSquared(At, WedgedAt) > 36.0)
	{
		WedgedAt = At;
		WedgedFor = 0.f;
		return;
	}
	WedgedFor += Dt;
	if (WedgedFor < 1.6f) { return; }
	WedgedFor = 0.f;
	const float R = GetCapsuleComponent()->GetScaledCapsuleRadius(), H = GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSWedged), false, this);
	for (TActorIterator<APawn> It(GetWorld()); It; ++It) { Q.AddIgnoredActor(*It); }
	auto Blocked = [&](const FVector& Mid) { return GetWorld()->OverlapBlockingTestByChannel(Mid, FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(R - 2.f, H - 4.f), Q); };
	UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
	if (!Nav || !Blocked(At)) { return; }
	for (const float Far : { 60.f, 110.f, 170.f, 250.f })
	{
		for (int32 k = 0; k < 12; ++k)
		{
			FNavLocation On;
			if (!Nav->ProjectPointToNavigation(At + FRotator(0.f, 30.f * k, 0.f).Vector() * Far, On, FVector(40.f, 40.f, 130.f))) { continue; }
			const FVector Mid = On.Location + FVector(0.f, 0.f, H + 3.f);
			if (Blocked(Mid)) { continue; }
			SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics);
			NextRepathTime = 0.0;
			UE_LOG(LogZS, Log, TEXT("%s was wedged at %s and is set free, %.0f cm off."), *GetName(), *At.ToCompactString(), FVector::Dist2D(At, Mid));
			return;
		}
	}
}

void AZSRaidSoldier::Tick(float DeltaSeconds)
{
	const FZSCost Cost(TEXT("soldiers"));
	Super::Tick(DeltaSeconds);
	UpdateLensHide();
	if (TeamLaser && !IsFit())
	{
		TeamLaser->SetVisibility(false);
	}
	if (State == EZSRaidState::Dead)
	{
		TrackFallSpeed(DeltaSeconds);
		TickGunDrop(DeltaSeconds);
		// Once the body has come to rest it costs nothing more: put to sleep when it has lain still for a second (not
		// at a fixed time - one sliding down a dune froze mid-slide), and at the latest after 15 s.
		if (!bSettled && GetMesh()->IsAnySimulatingPhysics())
		{
			const FName PelvisBone = GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
			StillFor = GetMesh()->GetPhysicsLinearVelocity(PelvisBone).SizeSquared() < FMath::Square(6.f) ? StillFor + DeltaSeconds : 0.f;
		}
		const double Since = GetWorld()->GetTimeSeconds() - DeathTime;
		if (!bSettled && GunDropT < 0.f && ((StillFor > 1.f && Since > 2.0) || Since > 15.0))
		{
			if (HitDeathClip >= 0)
			{
				const FName PelvisNow = GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? FName(TEXT("pelvis")) : FName(TEXT("spine_01"));
				UE_LOG(LogZS, Log, TEXT("Death r6: %s at rest %.1f s after the hit, his hips %.0f cm along the ground from where he stood and %.0f cm lower (peak speed %.0f cm/s, rose %.0f cm, held back %d times)."),
					*GetName(), Since, FVector::Dist2D(GetMesh()->GetBoneLocation(PelvisNow), DeathFrom), DeathFrom.Z - GetMesh()->GetBoneLocation(PelvisNow).Z, DeathPeakSpeed, FMath::Max(DeathRise, 0.f), HitDeathCapped);
			}
			bSettled = true;
			GetMesh()->PutAllRigidBodiesToSleep();
			GetMesh()->bPauseAnims = true;
			SetActorTickEnabled(false);
		}
		return;
	}
	if (State == EZSRaidState::Down)
	{
		TrackFallSpeed(DeltaSeconds);
		TickGunDrop(DeltaSeconds);
		// Lying wounded: nothing to think about, only time running out.
		if (GetWorld()->GetTimeSeconds() >= BleedOutAt && !(Raid.IsValid() && (Raid->IsMissionOver() || Raid->IsOutro())))
		{
			Die(nullptr);
		}
		return;
	}
	SetGunAwake(GetMesh()->WasRecentlyRendered(0.4f));
	UpdateDetail(DeltaSeconds);
	TickSoldierCam(DeltaSeconds);   // (dev pictures: once a frame, whichever soldier ticks first)
	if (bRiding)
	{
		UpdateGunAndAnim(DeltaSeconds);
		if (TeamLaser)
		{
			TeamLaser->SetVisibility(false);
		}
		return;
	}
	if (DevAim >= 0.f)
	{
		if (bDevCrouch && !bIsCrouched) { Crouch(); }
		UpdateGunAndAnim(DeltaSeconds);
		return;
	}
	if (bOnCourse && TickCourse(DeltaSeconds))
	{
		return;   // (round 9, dev: the motion test course has him)
	}
	StateTime += DeltaSeconds;
	ThinkTimer -= DeltaSeconds;
	TickSteps(DeltaSeconds);
	// Round 5: knocked back a step or two by a heavy hit - no thinking, no going anywhere, until he has his feet again.
	const bool bMotion = MotionOn() && MenuPose == 0;
	const double TickNow = GetWorld()->GetTimeSeconds();
	const bool bStaggering = bMotion && TickNow < StaggerUntil;
	if (bStaggering)
	{
		GetCharacterMovement()->MaxWalkSpeed = 120.f;
		AddMovementInput(StaggerDir, 1.f);
	}
	if (ThinkTimer <= 0.f)
	{
		const float Step = 0.2f;
		ThinkTimer += Step;
		if (ThinkTimer <= 0.f)
		{
			ThinkTimer = Step;
		}
		if (!bStaggering)
		{
			Think(Step);
			FreeIfWedged(Step);
		}
	}
	if (bMotion && !bStaggering)
	{
		// Round 5: how fast he may go - a run between covers on the run clips (not a sprint), bent low; their machine
		// knights never run; a hurt man is slower. (Caps on what the thinking asked for, so nothing compounds.)
		UCharacterMovementComponent* Move = GetCharacterMovement();
		const int32 Gait = CVarSoldierTiers.GetValueOnGameThread() != 0 ? GaitTier() : 2;
		float Cap = TNumericLimits<float>::Max();
		if (State == EZSRaidState::Combat && bRunning && !(bRejoining && Leader.IsValid() && FVector::DistSquared2D(GetActorLocation(), Leader->GetActorLocation()) > FMath::Square(2600.f)))
		{
			Cap = FMath::Max(CVarSoldierRushSpeed.GetValueOnGameThread() * (UsesTactics() ? 1.3f : 1.f), 150.f) * (Gait == 1 ? 1.1f : 1.f);
		}
		const bool bSquadMan = Raid.IsValid() && Raid->GetSquad().Contains(this);
		if (Gait >= 4 && !bSquadMan)
		{
			Cap = FMath::Min(Cap, Team == EZSRaidTeam::Hostile ? 190.f : 300.f);
		}
		const float Hurt = CVarSoldierWounded.GetValueOnGameThread();
		if (Hurt > 0.f && Health && Health->GetHealth() < Health->MaxHealth * Hurt && Gait < 4)
		{
			Cap = FMath::Min(Cap, FMath::Max(RunSpeed * 0.62f, 200.f));
		}
		Move->MaxWalkSpeed = FMath::Min(Move->MaxWalkSpeed, Cap);
	}
	TickTacSlide(DeltaSeconds);
	UpdateFacing(DeltaSeconds);
	UpdateFire(DeltaSeconds);
	UpdateGunAndAnim(DeltaSeconds);
	UpdateTeamLaser();   // (after the gun is placed this frame)
}

void AZSRaidSoldier::EnterState(EZSRaidState NewState)
{
	if (State == EZSRaidState::Dead)
	{
		return;
	}
	State = NewState;
	StateTime = 0.f;
	NextRepathTime = 0.0;
	if (NewState != EZSRaidState::Combat)
	{
		BurstLeft = 0;
		bGoingToCover = bInCover = bDucked = false;
		bPeeking = bTucked = TacSlide = bHaveNext = bSearching = Look11.bOn = false;
		TacPeeks = TacWiden = 0;
		bRejoining = bChasing = false;
		FarSince = 0.0;
		CoverFails = 0;
		BadCoverSpot = FVector::ZeroVector;
		if (bAlerted)
		{
			Notice = 0.f;   // (only an unalerted guard's "is that someone?" look uses it)
		}
		if (bIsCrouched)
		{
			UnCrouch();
		}
	}
	if (NewState == EZSRaidState::Guard || NewState == EZSRaidState::Patrol || NewState == EZSRaidState::Follow)
	{
		bTargetVisible = false;
	}
}

void AZSRaidSoldier::Think(float Dt)
{
	if (bMoving)
	{
		// Arrived (or gave up): the path follower says so.
		const AAIController* AI = Cast<AAIController>(GetController());
		if (!AI || AI->GetMoveStatus() == EPathFollowingStatus::Idle)
		{
			bMoving = false;
			bRunning = false;
		}
	}
	Perceive(Dt);
	// Out of the road of his own side's tank before anything else (AZSWarTank asks; a few seconds at the roadside).
	if (State != EZSRaidState::Dead && State != EZSRaidState::Down && GetWorld()->GetTimeSeconds() < RoadUntil)
	{
		if (bIsCrouched) { UnCrouch(); }
		MoveToward(RoadSpot, true, 40.f);
		return;
	}
	if (Team == EZSRaidTeam::Seal && HelpMate.IsValid() && ThinkHelp(Dt))
	{
		return;   // (on his way to a man who is down, or kneeling over him)
	}
	switch (State)
	{
	case EZSRaidState::Guard: ThinkGuard(Dt); break;
	case EZSRaidState::Patrol: ThinkPatrol(Dt); break;
	case EZSRaidState::Investigate: ThinkInvestigate(Dt); break;
	case EZSRaidState::Combat: ThinkCombat(Dt); break;
	case EZSRaidState::Follow:
	case EZSRaidState::Hold:
	case EZSRaidState::MoveTo: ThinkFollow(Dt); break;
	default: break;
	}
}

bool AZSRaidSoldier::CanSee(const AActor* Other, float Range, float HalfAngleDeg, FVector& OutPoint, bool& bOutHeadOnly) const
{
	FVector Chest, Head;
	if (!GetTargetPoints(Other, Chest, Head))
	{
		return false;
	}
	const FVector Eye = GetEyeLocation();
	const FVector To = Chest - Eye;
	if (To.SizeSquared() > FMath::Square(Range))
	{
		return false;
	}
	if (HalfAngleDeg < 179.f)
	{
		const FVector Fwd = FRotator(0.f, GetActorRotation().Yaw, 0.f).Vector();
		if (FVector::DotProduct(Fwd, To.GetSafeNormal2D()) < FMath::Cos(FMath::DegreesToRadians(HalfAngleDeg)))
		{
			return false;
		}
	}
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidSight), false, this);
	Q.AddIgnoredActor(Other);
	if (Gun)
	{
		Q.AddIgnoredActor(Gun);
	}
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Chest, ECC_Visibility, Q))
	{
		OutPoint = Chest;
		bOutHeadOnly = false;
		return true;
	}
	if (!GetWorld()->LineTraceSingleByChannel(Hit, Eye, Head, ECC_Visibility, Q))
	{
		OutPoint = Head;
		bOutHeadOnly = true;
		return true;
	}
	return false;
}

void AZSRaidSoldier::Perceive(float Dt)
{
	if (!Raid.IsValid())
	{
		return;
	}
	const bool bBlind = (Team == EZSRaidTeam::Hostile && CVarRaidAISight.GetValueOnGameThread() == 0) || IsFlashed();

	// Everyone on the other side who can still fight.
	TArray<AActor*, TInlineAllocator<48>> Enemies;
	if (!bBlind)
	{
		for (AZSRaidSoldier* Other : Raid->GetSoldiers())
		{
			if (Other && Other != this && Other->Team != Team && Other->IsFit())
			{
				Enemies.Add(Other);
			}
		}
		if (Team == EZSRaidTeam::Hostile)
		{
			if (ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0); Player && IsTargetAlive(Player))
			{
				Enemies.Add(Player);
			}
		}
		if (AActor* Extra = Raid->GetExtraEnemy(Team); Extra && IsTargetAlive(Extra))
		{
			Enemies.Add(Extra);
		}
	}

	// (In the dark a man without goggles sees a third as far, a little further once he knows where to look; the team has goggles.)
	const bool bDark = Team == EZSRaidTeam::Hostile && AZSRaidTerrain::IsSealNight();
	const float Range = (bAlerted ? AlertSightRange : SightRange) * (bDark ? (bAlerted ? 0.62f : 0.36f) : AZSRaidTerrain::IsSealDust() ? (bAlerted ? 0.66f : 0.5f) : 1.f);   // (and in the dust nobody does, the team no better than they)
	const float HalfAngle = bAlerted ? 115.f : SightHalfAngle;
	const FVector Eye = GetEyeLocation();

	AActor* Best = nullptr;
	FVector BestPoint = FVector::ZeroVector;
	bool bBestHeadOnly = false;
	float BestScore = 1.e12f;
	float BestNoticeRate = 0.f;
	// In a fight: look at the man he is already fighting, and look round at everyone else only now and then (a full
	// scan is two traces a head, and there can be forty heads).
	if (bAlerted && Target.IsValid() && (++ScanCounter % 3) != 0 && Enemies.Contains(Target.Get()))
	{
		FVector Point;
		bool bHeadOnly = false;
		if (CanSee(Target.Get(), Range, HalfAngle, Point, bHeadOnly))
		{
			Best = Target.Get();
			BestPoint = Point;
			bBestHeadOnly = bHeadOnly;
			Enemies.Reset();
		}
	}
	for (AActor* Enemy : Enemies)
	{
		// Dusk: a crouched, slow figure is harder to pick out.
		const ACharacter* EnemyChar = Cast<ACharacter>(Enemy);
		const bool bLow = EnemyChar && EnemyChar->bIsCrouched;
		const float Speed = Enemy->GetVelocity().Size2D();
		float EnemyRange = Range * (bLow ? 0.7f : 1.f) * (Speed > 420.f ? 1.15f : 1.f);
		if (Team == EZSRaidTeam::Hostile) { EnemyRange *= Raid->SightShare(this, Enemy); }
		if (bDark)
		{
			// (A white light on a rifle is the one thing everybody in the valley can see.)
			const AZSPlayerCharacter* You = Cast<AZSPlayerCharacter>(Enemy);
			if (You && You->IsFlashlightOn()) { EnemyRange = FMath::Max(EnemyRange, 9000.f); }
		}
		// Anyone within a few metres is noticed whichever way he faces.
		const float D = FVector::Dist(Enemy->GetActorLocation(), GetActorLocation());
		const float Angle = D < 350.f ? 180.f : HalfAngle;
		FVector Point;
		bool bHeadOnly = false;
		if (!CanSee(Enemy, EnemyRange, Angle, Point, bHeadOnly))
		{
			continue;
		}
		float Score = D - (Enemy == Target.Get() ? 500.f : 0.f) - (Enemy == Prize.Get() ? PrizePull : 0.f);
		if (Team == EZSRaidTeam::Seal)
		{
			// The team shares the work: first whoever is shooting at the team leader, and not three rifles on one man
			// while another is left alone.
			const AZSRaidSoldier* Guard = Cast<AZSRaidSoldier>(Enemy);
			if (Guard && Leader.IsValid() && Guard->bTargetVisible && Guard->Target.Get() == Leader.Get())
			{
				Score -= 700.f;
			}
			// (But never past the man in his face, or the one shooting at him from across the room.)
			if (D < 500.f || (Guard && D < 900.f && Guard->bTargetVisible && Guard->Target.Get() == this))
			{
				Score -= 1500.f;
			}
			for (const AZSRaidSoldier* Mate : Raid->GetSquad())
			{
				if (Mate && Mate != this && Mate->IsFit() && Mate->bTargetVisible && Mate->Target.Get() == Enemy)
				{
					Score += 450.f;
				}
			}
		}
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Enemy;
			BestPoint = Point;
			bBestHeadOnly = bHeadOnly;
			// Near: under half a second. At the edge of sight: a couple of seconds. Only a head showing: slower.
			BestNoticeRate = FMath::Lerp(2.6f, 0.45f, FMath::Clamp(D / FMath::Max(EnemyRange, 1.f), 0.f, 1.f)) * (bLow ? 0.7f : 1.f) * (bHeadOnly ? 0.6f : 1.f)
				* (Speed > 420.f ? 1.4f : 1.f);
		}
	}

	if (!bAlerted)
	{
		if (Best)
		{
			Notice = FMath::Min(1.f, Notice + BestNoticeRate * Dt);
			NoticePoint = BestPoint;
			if (Notice >= 1.f)
			{
				Spot(Best, Best->GetActorLocation());
			}
		}
		else
		{
			Notice = FMath::Max(0.f, Notice - 0.35f * Dt);
		}
	}
	else if (Best && Target.Get() != Best)
	{
		Spot(Best, Best->GetActorLocation());
	}

	if (bAlerted && Best)
	{
		Target = Best;
		bTargetVisible = true;
		bTargetHeadOnly = bBestHeadOnly;
		AimPoint = BestPoint;
		LastKnown = Best->GetActorLocation();
		bHasLastKnown = true;
		TimeSinceSeen = 0.f;
		if (State != EZSRaidState::Combat)
		{
			Spot(Best, LastKnown);
		}
	}
	else
	{
		bTargetVisible = false;
		TimeSinceSeen += Dt;
		if (Target.IsValid() && !IsTargetAlive(Target.Get()))
		{
			Target = nullptr;
		}
	}
}

void AZSRaidSoldier::ThinkGuard(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (FVector::DistSquared2D(GetActorLocation(), PostLocation) > FMath::Square(160.f))
	{
		MoveToward(PostLocation, bAlerted, 60.f);   // (at a run once the alarm is up)
		return;
	}
	StopMoving();
	if (Notice > 0.3f && !bAlerted)
	{
		// Something out there: he turns to look.
		LookYaw = (NoticePoint - GetActorLocation()).Rotation().Yaw;
		NextLookTime = Now + 2.0;
	}
	else if (Now >= NextLookTime)
	{
		// (Stood to: he watches the way the trouble is, not his usual arc.)
		LookYaw = bWatching && bAlerted ? WatchYaw + FMath::FRandRange(-35.f, 35.f) : PostYaw + FMath::FRandRange(-55.f, 55.f);
		NextLookTime = Now + FMath::FRandRange(3.f, 7.f);
	}
}

void AZSRaidSoldier::ThinkPatrol(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (PatrolRoute.Num() < 2)
	{
		EnterState(EZSRaidState::Guard);
		return;
	}
	if (Notice > 0.3f && !bAlerted)
	{
		StopMoving();
		LookYaw = (NoticePoint - GetActorLocation()).Rotation().Yaw;
		return;
	}
	const FVector Goal = PatrolRoute[PatrolIndex % PatrolRoute.Num()];
	if (FVector::DistSquared2D(GetActorLocation(), Goal) < FMath::Square(190.f))
	{
		StopMoving();
		if (PatrolWaitUntil <= 0.0)
		{
			PatrolWaitUntil = Now + FMath::FRandRange(2.f, 5.f);
			LookYaw = GetActorRotation().Yaw + FMath::FRandRange(-70.f, 70.f);
		}
		else if (Now >= PatrolWaitUntil)
		{
			PatrolWaitUntil = 0.0;
			PatrolIndex = (PatrolIndex + 1) % PatrolRoute.Num();
		}
		return;
	}
	MoveToward(Goal, bAlerted, 90.f);   // (no strolling once the compound is awake)
	LookYaw = GetActorRotation().Yaw;
}

void AZSRaidSoldier::ThinkInvestigate(float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	if (!bHasLastKnown)
	{
		EnterState(StartState);
		return;
	}
	const float D2 = FVector::DistSquared2D(GetActorLocation(), LastKnown);
	if (D2 > FMath::Square(220.f) && StateTime < 25.f)
	{
		// A beat of "what was that?" first, then he goes: at a run if it was gunfire.
		if (StateTime < 0.8f)
		{
			StopMoving();
			LookYaw = (LastKnown - GetActorLocation()).Rotation().Yaw;
			return;
		}
		if (!MoveToward(LastKnown, bAlerted, 150.f) && StateTime > 3.f)
		{
			// Nowhere he can walk to: watch from here.
			LookYaw = (LastKnown - GetActorLocation()).Rotation().Yaw;
		}
		return;
	}
	// There: look about for a while, then back to what he was doing (wary now, if it was gunfire).
	StopMoving();
	if (Now >= NextLookTime)
	{
		LookYaw = GetActorRotation().Yaw + FMath::FRandRange(60.f, 150.f) * (FMath::RandBool() ? 1.f : -1.f);
		NextLookTime = Now + FMath::FRandRange(1.2f, 2.4f);
	}
	if (StateTime > 25.f || (D2 <= FMath::Square(220.f) && StateTime > 9.f))
	{
		bHasLastKnown = false;
		Notice = 0.f;
		EnterState(StartState);
	}
}

void AZSRaidSoldier::ThinkCombat(float Dt)
{
	CountTactics();
	if (UsesTactics() && ThinkTactics(Dt)) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	AActor* Enemy = Target.Get();
	const bool bGuard = Team == EZSRaidTeam::Hostile;
	// A guard fights for his own ground: he does not run off across the desert after anyone.
	const bool bHome = !bGuard || !bHasPost || FVector::DistSquared2D(GetActorLocation(), PostLocation) < FMath::Square(2800.f);
	const bool bWasChasing = bChasing;
	bChasing = false;
	// One of Kestrel: he fights from cover like anyone with sense, but close to his team leader.
	const bool bSquadMan = !bGuard && StartState == EZSRaidState::Follow && Leader.IsValid() && Raid.IsValid();
	// (Where his cover has to stay near: the team leader when following, the place he was sent or told to hold.)
	FVector SquadAnchor = GetActorLocation();
	float SquadLeash = 1100.f;
	// Up again after ducking (a reload, rounds going past, a breather behind cover).
	if (bDucked && Now >= DuckUntil && Now >= ReloadUntil && Now >= SuppressedUntil - 0.4)
	{
		bDucked = false;
		UnCrouch();
		NextDuckTime = Now + FMath::FRandRange(2.5f, 5.f);
	}
	// A partner does not let the team leader go on without him: if the leader has moved off, he breaks off and comes,
	// shooting as he goes if he still has a target.
	if (!bGuard && StartState == EZSRaidState::Follow && Leader.IsValid())
	{
		const bool bFollowing = !Raid.IsValid() || Raid->IsSquadFollowing() || !Raid->GetSquad().Contains(this);   // (round 4: the infantry sections follow their own marker, whatever you tell your squad)
		FVector Slot = Leader->GetActorLocation();
		float Yaw = 0.f;
		const bool bSlot = Raid.IsValid() && Raid->GetSquadSlot(this, Slot, Yaw);
		if (!bSlot && MotionOn() && !FollowOffset.IsZero())
		{
			// (Round 5: an infantry section's man moving up goes to his own place round its marker, in his pair - not all
			// four to the marker itself, bunched.)
			Slot += FRotator(0.f, Leader->GetActorRotation().Yaw, 0.f).RotateVector(FVector(FollowOffset.X, FollowOffset.Y, 0.f));
		}
		// Out of the leader's line of fire and out of his way (he keeps shooting as he steps).
		FVector Step;
		if (bSlot && Raid->IsDoorMan(this))
		{
			// (Sent to the door: that comes before the shooting.)
			if (bIsCrouched) { UnCrouch(); bDucked = false; }
			bGoingToCover = bInCover = false;
			NextCoverSearch = Now + 1.0;
			if (FVector::Dist2D(GetFeetLocation(), Slot) > 40.f) { MoveToward(Slot, true, 25.f); } else { StopMoving(); }
			return;
		}
		if (Raid.IsValid() && Raid->MakeWay(this, Step))
		{
			if (bIsCrouched) { UnCrouch(); bDucked = false; }
			bGoingToCover = bInCover = false;
			NextCoverSearch = Now;   // (and something to get behind, from where he ends up)
			MoveToward(Step, true, 25.f);
			return;
		}
		const float ToLead = FVector::Dist2D(GetActorLocation(), Leader->GetActorLocation());
		SquadAnchor = bFollowing || !bSlot ? Leader->GetActorLocation() : Slot;
		SquadLeash = bFollowing || !bSlot ? 1100.f : 700.f;
		if (!bFollowing && bSlot && FVector::DistSquared2D(GetActorLocation(), Slot) > FMath::Square(SquadLeash))
		{
			SquadAnchor = GetActorLocation();   // (a long way from his place: he takes what cover is by him)
		}
		if (bFollowing)
		{
			if (ToLead > 1300.f) { bRejoining = true; }
			else if (bRejoining && (ToLead < 550.f || FVector::DistSquared2D(GetFeetLocation(), Slot) < FMath::Square(150.f))) { bRejoining = false; StopMoving(); }
		}
		else
		{
			// Sent somewhere: he keeps going through the fight until he is there. Told to hold: he fights from there.
			// (Once he has got there he fights from it as he sees fit, cover and all: the push is over for him.)
			const float ToSlot = FVector::Dist2D(GetFeetLocation(), Slot);
			const bool bWas = bRejoining;
			bRejoining = bSlot && Raid->IsSquadPushing() && !HasArrived(Raid->GetOrderSerial());
			if (bWas && !bRejoining) { StopMoving(); }
		}
		// Nobody fights from a doorway: on to the cover he was making for, or to his place.
		if (!bRejoining && !bMoving && bSlot && Raid->IsNarrowPlace(GetFeetLocation()) && FVector::DistSquared2D(GetFeetLocation(), Slot) > FMath::Square(120.f))
		{
			if (bIsCrouched) { UnCrouch(); bDucked = false; }
			const bool bOn = bGoingToCover && FVector::DistSquared2D(GetFeetLocation(), CoverSpot) > FMath::Square(60.f);
			bInCover = false;
			bGoingToCover = bOn;
			MoveToward(bOn ? CoverSpot : Slot, true, bOn ? 40.f : 60.f);
			return;
		}
		// Round 5, bounding: moving up under fire, one pair goes while the other kneels where it is and covers it, by turns
		// (zs.Soldier.Bound). Not when he is far behind (he just goes), nor out of contact.
		bBoundHold = false;
		if (bRejoining && MotionOn() && CVarSoldierBound.GetValueOnGameThread() > 0.f && (bTargetVisible || TimeSinceSeen < 4.f)
			&& FVector::DistSquared2D(GetFeetLocation(), Slot) < FMath::Square(2600.f) && !IsBoundTurn(Now))
		{
			bBoundHold = true;
			bRejoining = false;
			StopMoving();
			if (!bInCover)
			{
				// (Down on a knee where the last bound left him, the gun on the enemy - UpdateFire still lets him shoot, he is
				// not behind anything. Nothing below this think: the fight code's cover search would stand him up and send
				// him off, and the next think would kneel him again - a stop-start creep, never a steady knee.)
				bDucked = true;
				bGoingToCover = false;
				DuckUntil = FMath::Max(DuckUntil, Now + 0.6);
				if (!bIsCrouched) { Crouch(); }
				return;
			}
		}
		if (bRejoining)
		{
			if (bIsCrouched) { UnCrouch(); }
			bGoingToCover = bInCover = bDucked = false;
			MoveToward(Slot, true, 60.f);
			// (With a man in his sights he is facing him and shooting: a fast walk, not a sprint backwards.)
			GetCharacterMovement()->MaxWalkSpeed = bTargetVisible && ToLead < 1700.f ? 380.f
				: (bFollowing ? FMath::Clamp(Leader->GetVelocity().Size2D() + (ToLead - 200.f) * 1.1f, RunSpeed, RunSpeed * 1.6f) : RunSpeed * 1.15f);
			if (!bTargetVisible && TimeSinceSeen > 3.f)
			{
				EnterState(StartState);
			}
			return;
		}
	}
	if (bTargetVisible && Enemy)
	{
		const float D = FVector::Dist2D(Enemy->GetActorLocation(), GetActorLocation());
		const float Engage = Team == EZSRaidTeam::Seal ? 6500.f : 4800.f;
		if (D > Engage && !bGoingToCover && !bInCover)
		{
			if (bGuard && (bHoldsPost || !bHome))
			{
				StopMoving();   // long shots from where he is
			}
			else if (Now >= DuckUntil)   // (not while he is keeping his head down)
			{
				// Too far to hit much: close in.
				if (bIsCrouched) { UnCrouch(); bDucked = false; }
				MoveToward(Enemy->GetActorLocation(), true, Engage * 0.75f);
				return;
			}
		}
		if (bGuard && MotionOn() && CVarSoldierTiers.GetValueOnGameThread() != 0 && GaitTier() >= 4)
		{
			// Round 5: their machine knights do not hide or run - they walk at you, firing as they come, and stand at
			// about twelve metres (zs.Soldier.Tiers).
			bGoingToCover = bInCover = bDucked = false;
			if (bIsCrouched) { UnCrouch(); }
			if (D > 1300.f && !bHoldsPost && bHome)
			{
				MoveToward(Enemy->GetActorLocation(), false, 1150.f);
				GetCharacterMovement()->MaxWalkSpeed = 165.f;
			}
			else
			{
				StopMoving();
			}
			return;
		}
		if (bGuard && AssaultTo > 0.f && !bHoldsPost && Prize.IsValid())
		{
			// Sent for somebody (Paris, 22 Dec): he goes at him in bounds. Forty metres off nearly every round of his missed, and
			// he stood there missing until one of ours got him.
			const FVector Goal = Prize->GetActorLocation();
			const float ToHim = FVector::Dist2D(Goal, GetActorLocation());
			if (bBounding && (Now >= BoundUntil || ToHim <= AssaultTo || !MoveToward(Goal, true, AssaultTo * 0.9f)))
			{
				bBounding = false;
				NextBound = Now + FMath::FRandRange(2.5f, 4.5f);
				NextCoverSearch = Now;   // (down behind whatever is here, and shoot)
				StopMoving();
			}
			else if (!bBounding && !bGoingToCover && ToHim > AssaultTo + 300.f && Now >= NextBound && Now >= DuckUntil && Now >= ReloadUntil && Now >= SuppressedUntil)
			{
				if (bIsCrouched) { UnCrouch(); }
				bInCover = bDucked = false;
				bBounding = MoveToward(Goal, true, AssaultTo * 0.9f);
				BoundUntil = Now + FMath::FRandRange(2.2f, 3.6f);
				NextBound = Now + 4.0;   // (no way there: he asks again in a while)
			}
			if (bBounding)
			{
				return;
			}
		}
		if (bGuard || bSquadMan)
		{
			// ---- Cover: get to something he can kneel behind and shoot over, then work from it ----
			if (bGoingToCover)
			{
				const float ToSpot = FVector::Dist2D(GetActorLocation(), CoverSpot);
				if (ToSpot < 110.f || StateTime - CoverRunStart > (bFellBack ? 16.f : 7.f))
				{
					bGoingToCover = false;
					bInCover = ToSpot < 170.f;
					if (!bInCover) { BadCoverSpot = CoverSpot; }   // (could not get there in time: not that one again)
					NextDuckTime = Now + FMath::FRandRange(1.5f, 3.5f);
					StopMoving();
					if (bInCover && MotionOn() && !bDucked)
					{
						// Round 5: he gets down behind it first, then comes up to look and shoot - not stand at the wall.
						bDucked = true;
						DuckUntil = Now + FMath::FRandRange(0.6f, 1.3f);
						Crouch();
					}
				}
				else if (MoveToward(CoverSpot, true, 40.f))
				{
					return;
				}
				else
				{
					bGoingToCover = false;   // no way there: not that one again
					BadCoverSpot = CoverSpot;
				}
			}
			if (bInCover && Now >= NextCoverSearch)
			{
				// Is it still cover? The man he is hiding from may have walked round it, or be a different man now.
				NextCoverSearch = Now + FMath::FRandRange(2.f, 3.5f);
				FVector Chest, Head;
				// (Twice running: one look at a different man for a moment does not send him running.)
				CoverFails = GetTargetPoints(Enemy, Chest, Head) && !CoverHides(CoverSpot, Chest) ? CoverFails + 1 : 0;
				if (CoverFails == 1)
				{
					NextCoverSearch = Now + 0.8f;   // (but he does not kneel in the open for long finding out)
				}
				if (CoverFails >= 2)
				{
					CoverFails = 0;
					bInCover = bDucked = false;
					if (bIsCrouched && Now >= DuckUntil) { UnCrouch(); }
					NextCoverSearch = Now;   // (and look for something better at once, below)
				}
			}
			// His group is dead: back to the next one, once (AZSGameMode_Raid::WhereToFallBack).
			if (bGuard && !bHoldsPost && !bFellBack && Now >= NextFallBackCheck && Raid.IsValid() && AZSRaidTerrain::IsSealTheatre())
			{
				NextFallBackCheck = Now + FMath::FRandRange(1.5f, 3.f);
				FVector Chest, Head, To, Spot;
				if (Raid->WhereToFallBack(this, Enemy, To) && GetTargetPoints(Enemy, Chest, Head))
				{
					if (!FindCover(Chest, To, 900.f, Spot))
					{
						const UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
						FNavLocation On;
						Spot = Nav && Nav->ProjectPointToNavigation(To, On, FVector(300.f, 300.f, 300.f)) ? On.Location : FVector::ZeroVector;
					}
					if (!Spot.IsZero() && MoveToward(Spot, true, 40.f))
					{
						if (bIsCrouched) { UnCrouch(); }
						bInCover = bDucked = false;
						CoverSpot = Spot;
						CoverFails = 0;
						CoverRunStart = StateTime;
						bGoingToCover = bFellBack = true;
						Raid->NoteFallBack(this, Spot);
						return;
					}
				}
			}
			// Round the side: one man at a time goes to take a dug-in team leader from an angle (AZSGameMode_Raid::MayFlank).
			if (bGuard && !bHoldsPost && !bFlanked && Now >= NextFlankCheck && Raid.IsValid())
			{
				NextFlankCheck = Now + FMath::FRandRange(2.f, 3.5f);
				FVector Chest, Head;
				if (Raid->MayFlank(this, Enemy) && GetTargetPoints(Enemy, Chest, Head))
				{
					// (From his feet: the search wants a capsule centre, ours, at the height he stands.)
					const ACharacter* EnemyChar = Cast<ACharacter>(Enemy);
					const FVector P = Enemy->GetActorLocation() - FVector(0.f, 0.f, EnemyChar ? EnemyChar->GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 90.f);
					const FVector Out = (GetActorLocation() - P).GetSafeNormal2D();
					const bool bValley = AZSRaidTerrain::IsSealTheatre();   // (more room out there: he goes wide)
					const float Reach = FMath::Clamp(FVector::Dist2D(P, GetActorLocation()) * 0.75f, 700.f, bValley ? 3800.f : 1300.f);
					const float First = FMath::RandBool() ? 1.f : -1.f;
					for (const float S : { First, -First })
					{
						FVector Spot;
						FVector Want = P + Out.RotateAngleAxis(S * (bValley ? 68.f : 80.f), FVector::UpVector) * Reach + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
						if (bValley) { Want.Z = AZSRaidTerrain::HeightAt(Want.X, Want.Y) + GetCapsuleComponent()->GetScaledCapsuleHalfHeight(); }   // (a hillside: his feet's height is not theirs)
						if (!FindCover(Chest, Want, bValley ? 900.f : 500.f, Spot))
						{
							// (Out in the valley there is not always a wall where he wants one: the open flank will do.)
							const UNavigationSystemV1* Nav = bValley ? UNavigationSystemV1::GetCurrent(GetWorld()) : nullptr;
							FNavLocation On;
							if (!Nav || !Nav->ProjectPointToNavigation(Want, On, FVector(300.f, 300.f, 300.f))) { continue; }
							Spot = On.Location;
						}
						if (MoveToward(Spot, true, 40.f))
						{
							if (bIsCrouched) { UnCrouch(); }
							bInCover = bDucked = false;
							CoverSpot = Spot;
							CoverFails = 0;
							CoverRunStart = StateTime;
							bGoingToCover = true;
							bFlanked = true;
							NextCoverSearch = Now + 10.f;   // (he holds the new angle)
							Raid->NoteFlank(this, Spot);
							return;
						}
						BadCoverSpot = Spot;   // (no way there: not that one again)
					}
				}
			}
			if (!bInCover && Now >= NextCoverSearch)
			{
				NextCoverSearch = Now + FMath::FRandRange(4.f, 7.f);
				FVector Chest, Head, Spot;
				if (GetTargetPoints(Enemy, Chest, Head) && FindCover(Chest, bHoldsPost && bHasPost ? PostLocation + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight()) : GetActorLocation(),
					bHoldsPost ? 380.f : (bGuard ? 900.f : 600.f), Spot)
					&& (!bSquadMan || FVector::DistSquared2D(Spot, SquadAnchor) < FMath::Square(SquadLeash))
					&& (!bSquadMan || !Raid->IsNarrowPlace(Spot) || (BadCoverSpot = Spot, false)))
				{
					CoverSpot = Spot;
					CoverFails = 0;
					CoverRunStart = StateTime;
					if (FVector::Dist2D(GetActorLocation(), Spot) < 110.f)
					{
						bInCover = true;   // already behind something: he stays put and stands to shoot over it
						NextDuckTime = Now + FMath::FRandRange(1.5f, 3.5f);
						StopMoving();
						if (bIsCrouched && !bDucked) { UnCrouch(); }
					}
					else
					{
						if (bIsCrouched) { UnCrouch(); bDucked = false; }
						if (MoveToward(Spot, true, 40.f))
						{
							bGoingToCover = true;
							return;
						}
						BadCoverSpot = Spot;
					}
				}
			}
			if (bInCover)
			{
				// Up to shoot, down to reload and to breathe.
				// (A guard also takes a breather now and then; one of Kestrel only when he is hit, and keeps shooting.)
				if (!bDucked && (Now < ReloadUntil || (bGuard ? Now >= NextDuckTime : Now < SuppressedUntil - 0.9)))
				{
					bDucked = true;
					DuckUntil = Now + FMath::FRandRange(1.2f, 2.4f);
					Crouch();
				}
				return;
			}
		}
		if (Now >= NextSidestepTime && !bDucked)
		{
			NextSidestepTime = Now + FMath::FRandRange(2.5f, 6.f);
			const float Roll = FMath::FRand();
			if (Roll < 0.3f && !bIsCrouched && bGuard)
			{
				// Nothing to get behind: drop to a knee, a smaller target.
				StopMoving();
				Crouch();
			}
			else if (Roll < 0.65f && !bHoldsPost)
			{
				// Shift a few steps sideways so he is not where the last burst went.
				if (bIsCrouched) { UnCrouch(); }
				const FVector Right = FVector::CrossProduct(FVector::UpVector, (Enemy->GetActorLocation() - GetActorLocation()).GetSafeNormal2D());
				const FVector Want = GetActorLocation() + Right * FMath::FRandRange(220.f, 420.f) * (FMath::RandBool() ? 1.f : -1.f);
				FNavLocation OnNav;
				if (UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld()); Nav && Nav->ProjectPointToNavigation(Want, OnNav, FVector(150.f, 150.f, 250.f)))
				{
					MoveToward(OnNav.Location, false, 50.f);
				}
			}
		}
		return;
	}

	// Lost him.
	if (!bHasLastKnown)
	{
		EnterState(StartState);
		return;
	}
	if (bGoingToCover)
	{
		// Keep going to where he was going: he will look again from there.
		if (FVector::Dist2D(GetActorLocation(), CoverSpot) < 110.f || StateTime - CoverRunStart > 7.f)
		{
			bGoingToCover = false;
			bInCover = FVector::Dist2D(GetActorLocation(), CoverSpot) < 170.f;
			if (!bInCover) { BadCoverSpot = CoverSpot; }
			NextDuckTime = Now + FMath::FRandRange(1.f, 2.f);
			StopMoving();
		}
		else
		{
			MoveToward(CoverSpot, true, 40.f);
		}
		return;
	}
	if (bInCover && TimeSinceSeen < (bGuard ? 9.f : 4.f))
	{
		return;   // behind his wall, coming up for another look (above)
	}
	if (TimeSinceSeen < PushDelay)
	{
		// Hold on the last place he was seen.
		return;
	}
	if (Team == EZSRaidTeam::Seal)
	{
		// The squad does not chase: back to the team leader.
		if (TimeSinceSeen > 3.f)
		{
			EnterState(StartState);
		}
		return;
	}
	if (Now < DuckUntil)
	{
		return;   // keeping his head down: he does not bob up between rounds
	}
	if (bIsCrouched) { UnCrouch(); bDucked = false; }
	// Only a guard with no post to hold goes after him, only on his own ground, and only a few at a time: the rest
	// stay and watch for him.
	const bool bChase = bHunter || (!bHoldsPost && (!bHasPost || FVector::DistSquared2D(LastKnown, PostLocation) < FMath::Square(4500.f))
		&& (bWasChasing || !Raid.IsValid() || Raid->CountLooking() < 5));
	if (!bChase)
	{
		if (TimeSinceSeen > 10.f)
		{
			Target = nullptr;
			StandTo(LastKnown, true);
			EnterState(StartState);
		}
		return;
	}
	bInCover = false;
	const float D2 = FVector::DistSquared2D(GetActorLocation(), LastKnown);
	if (D2 > FMath::Square(260.f) && (TimeSinceSeen < 30.f || bHunter))
	{
		bChasing = true;
		const bool bWay = MoveToward(LastKnown, true, 180.f);
		// (Paris, 22 Dec: seven of 87 stood for ever, short of a place they could not quite get to, and the mission never ended.
		// Lost him, and not getting any nearer: on to the one they all came for.)
		StuckChasing = TimeSinceSeen > 6.f && (!bWay || GetVelocity().Size2D() < 40.f) ? StuckChasing + Dt : 0.f;
		if (StuckChasing > 4.f && PressTo.IsValid())
		{
			StuckChasing = 0.f;
			++PressedOn;
			Target = nullptr;
			LastKnown = PressTo->GetActorLocation();
			NextRepathTime = 0.0;
			if (CVarRaidShotLog.GetValueOnGameThread() != 0)
			{
				UE_LOG(LogZS, Log, TEXT("PRESS %s at %s: stuck on the way (way %d), now for %s, %.0f m off, time %d"), *GetName(), *GetActorLocation().ToCompactString(), bWay ? 1 : 0,
					*GetNameSafe(PressTo.Get()), FVector::Dist2D(LastKnown, GetActorLocation()) / 100.f, PressedOn);
				const UNavigationPath* Way = UNavigationSystemV1::FindPathToLocationSynchronously(GetWorld(), GetFeetLocation(), LastKnown - FVector(0.f, 0.f, 90.f));
				const FVector Next = Way && Way->PathPoints.Num() > 1 ? Way->PathPoints[1] : LastKnown;
				UE_LOG(LogZS, Log, TEXT("PRESS   his path: %s, %d points, the next at %s"), !Way || !Way->IsValid() ? TEXT("NONE") : Way->IsPartial() ? TEXT("PARTIAL") : TEXT("whole"),
					Way ? Way->PathPoints.Num() : 0, *Next.ToCompactString());
				AZSWarTown::ExplainStuck(this, Next - GetActorLocation());
			}
		}
		return;
	}
	// Got there and nobody: search.
	Target = nullptr;
	EnterState(EZSRaidState::Investigate);
}

void AZSRaidSoldier::ThinkFollow(float Dt)
{
	const AActor* Lead = Leader.Get();
	if (!Lead)
	{
		StopMoving();
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	// His place in the team's formation (the game mode keeps it); on his own, a fixed offset from the leader.
	const FRotator LeadYaw(0.f, Lead->GetActorRotation().Yaw, 0.f);
	FVector Slot = Lead->GetActorLocation() + LeadYaw.RotateVector(FVector(FollowOffset.X, FollowOffset.Y, 0.f));
	float FaceYaw = LeadYaw.Yaw + (FollowOffset.Y >= 0.f ? 1.f : -1.f) * (FollowOffset.X < -250.f ? 150.f : 55.f);
	bool bTeamRuns = Lead->GetVelocity().SizeSquared2D() > FMath::Square(330.f);
	bool bKneel = false;
	bool bGoodSlot = false;
	if (Raid.IsValid() && Raid->GetSquadSlot(this, Slot, FaceYaw, &bGoodSlot))
	{
		bTeamRuns = Raid->IsSquadRunning();
		bKneel = Raid->IsSquadKneeling();
	}
	const bool bFollowing = !Raid.IsValid() || Raid->IsSquadFollowing() || !Raid->GetSquad().Contains(this);   // (round 4: the infantry sections follow their own marker, whatever you tell your squad)
	// Out of the leader's line of fire and out of his way, before anything else.
	FVector Step;
	if (Raid.IsValid() && Raid->MakeWay(this, Step))
	{
		if (bIsCrouched) { UnCrouch(); }
		MoveToward(Step, true, 25.f);
		return;
	}
	const FVector LeadVel = Lead->GetVelocity();
	const float LeadSpeed = LeadVel.Size2D();
	const bool bLeadMoving = bFollowing && LeadSpeed > 60.f;
	const bool bLeadLow = bFollowing && Raid.IsValid() && Raid->IsLeaderLow() && Raid->GetSquad().Contains(this);
	const float D = FVector::Dist2D(GetFeetLocation(), Slot);
	const float ToLead = bFollowing ? FVector::Dist2D(GetActorLocation(), Lead->GetActorLocation()) : 0.f;
	// Behind a moving leader he keeps moving at the leader's pace (he does not stop and start every second);
	// otherwise he walks to his place and stops there.
	const bool bDoorMan = Raid.IsValid() && Raid->IsDoorMan(this);
	const bool bGo = bDoorMan ? D > 40.f : bLeadMoving ? D > 25.f : D > (bMoving ? 90.f : 190.f);
	bKneel = bKneel || bLeadLow;   // (low while the leader is low, moving or not: no bobbing up at each halt)
	if (bGo)
	{
		// A crouching leader is followed at a crouch-walk.
		if (bLeadLow)
		{
			if (!bIsCrouched) { Crouch(); }
		}
		else if (bIsCrouched)
		{
			UnCrouch();
		}
		// Aim a little ahead of a moving place, so he is walking to where it will be.
		FVector Goal = Slot;
		if (bLeadMoving)
		{
			FNavLocation Ahead;
			UNavigationSystemV1* Nav = UNavigationSystemV1::GetCurrent(GetWorld());
			if (Nav && Nav->ProjectPointToNavigation(Slot + FVector(LeadVel.X, LeadVel.Y, 0.f) * 0.4f + LeadVel.GetSafeNormal2D() * 150.f, Ahead, FVector(60.f, 60.f, 200.f)))
			{
				Goal = Ahead.Location;
			}
		}
		MoveToward(Goal, bTeamRuns || D > 450.f, 45.f);
		if (bFollowing)
		{
			// The leader's own pace, and faster the farther the man has dropped behind (so he closes up rather than
			// trailing ten metres back when the leader sprints).
			const float Pace = FMath::Clamp(LeadSpeed + (D - 60.f) * 1.1f, FMath::Clamp(LeadSpeed * 0.6f, 70.f, WalkSpeed), RunSpeed * 1.6f);
			GetCharacterMovement()->MaxWalkSpeed = Pace;
			GetCharacterMovement()->MaxWalkSpeedCrouched = FMath::Min(Pace, 330.f);
		}
		LookYaw = GetActorRotation().Yaw;
		FarSince = ToLead > 4500.f ? (FarSince > 0.0 ? FarSince : Now) : 0.0;
		// Left behind for good (stuck, a path that does not exist): he is brought up to the team rather than lost,
		// to a place that is known to be good, and not in front of the leader's eyes.
		const APawn* LeadPawn = Cast<APawn>(Lead);
		// (An allied section follows a marker, not a pawn: then out of the player's sight instead, so a stuck ally is not
		// stuck all mission. A review, 20 Dec 20:49.)
		bool bUnseen = false;
		if (LeadPawn)
		{
			bUnseen = FVector::DotProduct((Slot - Lead->GetActorLocation()).GetSafeNormal(), LeadPawn->GetControlRotation().Vector()) < 0.3f;
		}
		else if (APlayerController* ViewPC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr)
		{
			FVector Eye;
			FRotator View;
			ViewPC->GetPlayerViewPoint(Eye, View);
			bUnseen = FVector::DotProduct((Slot - Eye).GetSafeNormal(), View.Vector()) < 0.3f || FVector::DistSquared(Slot, Eye) > FMath::Square(6000.f);
		}
		if (FarSince > 0.0 && Now - FarSince > 12.0 && bGoodSlot && Lead && bUnseen)
		{
			if (TeleportTo(Slot + FVector(0.f, 0.f, GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 4.f), GetActorRotation(), false, false))
			{
				FarSince = 0.0;
				UE_LOG(LogZS, Log, TEXT("Raid squad: %s was left behind (%.0f m) and is brought up."), *CallSign.ToString(), ToLead / 100.f);
			}
		}
	}
	else
	{
		FarSince = 0.0;
		StopMoving();
		GetCharacterMovement()->MaxWalkSpeedCrouched = 120.f;
		// Stopped: each man watches his own arc, and after a few seconds (or when the leader gets low) takes a knee.
		LookYaw = FaceYaw;
		if (MotionOn() && CVarSoldierIdles.GetValueOnGameThread() != 0)
		{
			// (Round 5: and scans it - a look one way and the other across his arc, now and then, not a fixed stare.)
			if (Now >= NextScan)
			{
				ScanOff = FMath::RandBool() ? 0.f : FMath::FRandRange(-42.f, 42.f);
				NextScan = Now + FMath::FRandRange(3.5f, 7.5f);
			}
			LookYaw = FaceYaw + ScanOff;
		}
		if (bKneel && !bIsCrouched)
		{
			Crouch();
		}
		else if (!bKneel && bIsCrouched)
		{
			UnCrouch();
		}
	}
}

bool AZSRaidSoldier::MoveToward(const FVector& Goal, bool bRun, float Acceptance)
{
	const FZSCost Cost(TEXT("their way"));
	const double Now = GetWorld()->GetTimeSeconds();
	bRunning = bRun;
	GetCharacterMovement()->MaxWalkSpeed = bRun ? RunSpeed : WalkSpeed;
	AAIController* AI = Cast<AAIController>(GetController());
	if (!AI)
	{
		return false;
	}
	// One request per goal: asked again only when the goal has moved, the last request has had its time, or he has
	// stopped short of it.
	const bool bOnPath = AI->GetMoveStatus() != EPathFollowingStatus::Idle;
	if (Now < NextRepathTime && FVector::DistSquared(Goal, MoveGoal) < FMath::Square(bOnPath ? 120.f : 30.f))
	{
		bMoving = bOnPath;
		return bLastMoveOk;
	}
	MoveGoal = Goal;
	const EPathFollowingRequestResult::Type Result = AI->MoveToLocation(Goal, Acceptance, true, true, true, true);
	bMoving = Result == EPathFollowingRequestResult::RequestSuccessful;
	bLastMoveOk = Result != EPathFollowingRequestResult::Failed;
	// (No way there: he does not ask the path finder again five times a second.)
	NextRepathTime = Now + (bLastMoveOk ? 0.8 : 2.5);
	return bLastMoveOk;
}

void AZSRaidSoldier::StopMoving()
{
	if (bMoving)
	{
		bMoving = false;
		if (AAIController* AI = Cast<AAIController>(GetController()))
		{
			AI->StopMovement();
		}
	}
	bRunning = false;
}

void AZSRaidSoldier::UpdateFacing(float Dt)
{
	const FVector Vel = GetVelocity();
	const bool bFight = State == EZSRaidState::Combat || State == EZSRaidState::Investigate;
	// Round 5: running between covers he faces where he runs, the gun low - not a strafe at a run with the rifle on the
	// man (he turns back to him as he stops). Set here each frame, with a little give so a slowing step does not flick it.
	const bool bMotion = MotionOn() && MenuPose == 0;
	const float Speed2D = Vel.Size2D();
	FaceRate = 0.f;
	if (!bMotion || State != EZSRaidState::Combat)
	{
		bRushing = false;
	}
	else if (bRushing)
	{
		bRushing = bMoving && Speed2D > 140.f;
	}
	else
	{
		// (A dash to cover, or a long way to go: run low. A short move up with a man in his sights: he walks it with
		// the gun up and shooting, as round 4 - the fire in "fire and movement".)
		bRushing = bMoving && bRunning && Speed2D > 230.f && FVector::DistSquared2D(GetActorLocation(), MoveGoal) > FMath::Square(260.f)
			&& (!bTargetVisible || bGoingToCover || FVector::DistSquared2D(GetActorLocation(), MoveGoal) > FMath::Square(900.f));
	}
	// (Kicking a door in: square to it, whoever is shooting.)
	const bool bFilming = bFilmFirst && FilmHands >= 0;
	FVector DoorSlot;
	float DoorFace = 0.f;
	const bool bAtDoor = Raid.IsValid() && Raid->IsDoorMan(this) && Raid->GetSquadSlot(this, DoorSlot, DoorFace) && FVector::DistSquared2D(GetActorLocation(), DoorSlot) < FMath::Square(90.f);
	if (State == EZSRaidState::Combat && (bTargetVisible || TimeSinceSeen < 6.f) && bHasLastKnown && !bRushing && !bFilming && !bAtDoor)
	{
		const FVector At = bTargetVisible ? AimPoint : LastKnown;
		DesiredYaw = (At - GetActorLocation()).Rotation().Yaw;
	}
	else if (Vel.SizeSquared2D() > FMath::Square(40.f))
	{
		DesiredYaw = Vel.Rotation().Yaw;
	}
	else if (bAtDoor || bFilming) { DesiredYaw = bAtDoor ? DoorFace : GetActorRotation().Yaw; }
	else
	{
		DesiredYaw = LookYaw;
	}
	float Rate = bFight ? 420.f : 170.f;
	if (bMotion)
	{
		// Round 5: a standing man turns on his feet at a man's pace (the turn-in-place steps play), and only once the
		// target is further round than the gun swings across his front; then all the way. On the move, quick to the way
		// he goes. Their machine knights turn slowly; a grenadier quickly.
		const int32 Gait = CVarSoldierTiers.GetValueOnGameThread() != 0 ? GaitTier() : 2;
		const float TierRate = Gait == 1 ? 1.15f : (Gait >= 4 ? 0.6f : 1.f);
		Rate = (bFight ? FMath::Max(CVarSoldierTurnRate.GetValueOnGameThread(), 30.f) : 150.f) * TierRate;
		if (Speed2D > 250.f)
		{
			Rate = 330.f * TierRate;
		}
		else if (bIsCrouched && Speed2D < 60.f)
		{
			Rate = FMath::Min(Rate, 130.f);
		}
		const float Band = FMath::Max(CVarSoldierDeadband.GetValueOnGameThread(), 0.f);
		if (Speed2D < 60.f && Band > 0.f && !bRiding)
		{
			const float Off = FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, DesiredYaw));
			if (!bTurningInPlace && Off > Band)
			{
				bTurningInPlace = true;
			}
			else if (bTurningInPlace && Off < 3.f)
			{
				bTurningInPlace = false;
			}
			if (!bTurningInPlace)
			{
				return;   // (his feet stay where they are: the gun does the swinging)
			}
		}
		else
		{
			bTurningInPlace = false;
		}
	}
	if (bMatchMoves && Speed2D < 60.f)
	{
		Rate = FMath::Min(Rate, 190.f);   // (round 9: on the spot, the pace of the turning steps)
	}
	FaceRate = Rate;
	FRotator Rot = GetActorRotation();
	Rot.Yaw = FMath::FixedTurn(Rot.Yaw, DesiredYaw, Rate * Dt);
	Rot.Pitch = Rot.Roll = 0.f;
	SetActorRotation(Rot);
}

static TAutoConsoleVariable<int32> CVarRaidTeamLasers(TEXT("zs.Raid.TeamLasers"), 0,
	TEXT("Raid: your partners' rifles show a faint green aiming laser while the gun is up. 0 = off."));
static TAutoConsoleVariable<float> CVarRaidTeamLaserGlow(TEXT("zs.Raid.TeamLaserGlow"), 0.09f,
	TEXT("Raid: how bright the partners' aiming lasers are."));
static TAutoConsoleVariable<float> CVarRaidDetailRange(TEXT("zs.Raid.DetailRange"), 3000.f,
	TEXT("Raid: fighters closer than this to the camera (cm) are drawn at full detail (LOD 0); the team always is. 0 = the engine picks by distance."));

void AZSRaidSoldier::UpdateDetail(float Dt)
{
	DetailTimer -= Dt;
	if (DetailTimer > 0.f)
	{
		return;
	}
	DetailTimer = 0.5f;
	const float Range = CVarRaidDetailRange.GetValueOnGameThread();
	bool bNear = false;
	if (Range > 0.f)
	{
		bNear = Team == EZSRaidTeam::Seal;
		if (!bNear)
		{
			if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
			{
				bNear = FVector::DistSquared(PC->PlayerCameraManager->GetCameraLocation(), GetActorLocation()) < FMath::Square(Range);
			}
		}
	}
	const int32 Want = bNear ? 1 : 0;   // (forced LOD 1 = LOD 0; 0 = automatic)
	if (Want != DetailLOD)
	{
		DetailLOD = Want;
		GetMesh()->SetForcedLOD(Want);
	}
}

void AZSRaidSoldier::UpdateTeamLaser()
{
	// (Not while he is hidden from the camera: a laser hung in the set shot with no man on it.)
	const bool bWant = Team == EZSRaidTeam::Seal && Gun && IsFit() && !bRiding && AimAlpha > 0.55f && (CVarRaidTeamLasers.GetValueOnGameThread() != 0 || AZSRaidTerrain::IsNightVision())
		&& GetMesh()->WasRecentlyRendered(0.3f) && LensHidden.Num() == 0;
	if (!bWant)
	{
		if (TeamLaser)
		{
			TeamLaser->SetVisibility(false);
		}
		return;
	}
	if (!TeamLaser)
	{
		UStaticMesh* Cyl = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
		UMaterialInterface* Mat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Laser.M_ZS_Laser"), nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Cyl || !Mat)
		{
			return;
		}
		TeamLaser = NewObject<UStaticMeshComponent>(this, TEXT("TeamLaser"));
		TeamLaser->SetStaticMesh(Cyl);
		TeamLaser->SetMobility(EComponentMobility::Movable);
		TeamLaser->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TeamLaser->SetCastShadow(false);
		TeamLaser->SetUsingAbsoluteLocation(true);
		TeamLaser->SetUsingAbsoluteRotation(true);
		TeamLaser->SetUsingAbsoluteScale(true);
		TeamLaser->SetupAttachment(GetRootComponent());
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Mat, TeamLaser);
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.22f, 1.f, 0.32f, 1.f));
		MID->SetScalarParameterValue(TEXT("Intensity"), CVarRaidTeamLaserGlow.GetValueOnGameThread());
		TeamLaser->SetMaterial(0, MID);
		TeamLaser->RegisterComponent();
	}
	// From the side of the rail just behind the muzzle, along the barrel, to whatever it meets (60 m at most).
	const FVector Dir = Gun->GetActorForwardVector();
	const FVector Origin = Gun->GetMuzzleWorldLocation() - Dir * 12.f + Gun->GetActorRightVector() * 2.5f + Gun->GetActorUpVector() * 1.5f;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSTeamLaser), false, this);
	Q.AddIgnoredActor(Gun);
	FHitResult Hit;
	const float Len = GetWorld()->LineTraceSingleByChannel(Hit, Origin, Origin + Dir * 6000.f, ECC_Visibility, Q) ? FMath::Max(Hit.Distance, 10.f) : 6000.f;
	// Never across the lens: a 2 mm line a hand's width from the camera fills half the screen. Within 2 m of the camera
	// it is not drawn (it starts where it leaves that ball), and a beam passing right through the view goes altogether.
	float From = 0.f;
	if (const APlayerController* PC = GetWorld()->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
	{
		const FVector C = PC->PlayerCameraManager->GetCameraLocation();
		const float Along = FMath::Clamp(FVector::DotProduct(C - Origin, Dir), 0.f, Len);
		const float Miss = FVector::Dist(C, Origin + Dir * Along);
		constexpr float Clear = 200.f;
		if (Miss < 35.f && Along > Clear)
		{
			TeamLaser->SetVisibility(false);
			return;
		}
		if (Miss < Clear)
		{
			From = FMath::Max(From, Along + FMath::Sqrt(FMath::Square(Clear) - FMath::Square(Miss)));
		}
	}
	if (From >= Len - 10.f)
	{
		TeamLaser->SetVisibility(false);
		return;
	}
	const float Thick = 0.0022f;   // (the engine cylinder is a metre across: 2.2 mm - a thin line, not a beam)
	TeamLaser->SetWorldLocationAndRotation(Origin + Dir * ((From + Len) * 0.5f), FRotationMatrix::MakeFromZ(Dir).Rotator());
	TeamLaser->SetWorldScale3D(FVector(Thick, Thick, (Len - From) / 100.f));
	TeamLaser->SetVisibility(true);
}

bool AZSRaidSoldier::IsMachineGunner() const
{
	return Team == EZSRaidTeam::Hostile && Gun && Gun->Stats.WeaponClass == EZSWeaponClass::LMG && AZSRaidTerrain::IsSealTheatre();
}

bool AZSRaidSoldier::IsRocketMan() const
{
	return GunId == FName(TEXT("SF_RPG")) && Gun != nullptr;
}

void AZSRaidSoldier::DropLauncher()
{
	if (Gun)
	{
		// (It is left lying where he stands, a tube on the ground; the rifle comes off his back.)
		Gun->SetActorTickEnabled(false);
		FVector At = GetFeetLocation() + GetActorRightVector() * 45.f;
		FHitResult Floor;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSLauncherDown), false, this);
		if (GetWorld()->LineTraceSingleByChannel(Floor, At + FVector(0.f, 0.f, 80.f), At - FVector(0.f, 0.f, 120.f), ECC_Visibility, Q)) { At = Floor.ImpactPoint; }
		Gun->SetActorLocationAndRotation(At + FVector(0.f, 0.f, 5.f), FRotator(0.f, GetActorRotation().Yaw + 24.f, 88.f));
		Gun->SetLifeSpan(90.f);
		Gun = nullptr;
	}
	GunId = TEXT("SF_AK");
	bGunAwake = true;
	bHasHeldRotation = false;
	SpawnGun();
	RocketAimFrom = -1.0;
	NextBurstTime = GetWorld()->GetTimeSeconds() + 1.4;
}

bool AZSRaidSoldier::FireRocket(AActor* Enemy)
{
	const FVector Muzzle = Gun->GetMuzzleWorldLocation();
	const float D = FVector::Dist(Muzzle, Enemy->GetActorLocation());
	// At the ground by his feet, a metre or two out: it is the blast that hurts him, and only if he is still there.
	const float Off = FMath::GetMappedRangeValueClamped(FVector2D(1500.f, 9000.f), FVector2D(70.f, 260.f), D);
	const FVector2D Miss = FMath::RandPointInCircle(Off);
	const FVector At = Enemy->GetActorLocation() + FVector(Miss.X, Miss.Y, -55.f);
	const FVector Dir = (At - Muzzle).GetSafeNormal();
	// (Not into the back of a friend, and not into the wall he is standing behind.)
	if (Raid.IsValid())
	{
		for (AZSRaidSoldier* Friend : Raid->GetSoldiers())
		{
			if (Friend && Friend != this && Friend->Team == Team && Friend->IsFit() && (DistPointToSegment(Friend->GetChestLocation(), Muzzle, At) < 110.f || FVector::Dist(Friend->GetActorLocation(), At) < 450.f)) { return false; }
		}
	}
	FHitResult Near;
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRocketClear), true, this);
	Q.AddIgnoredActor(Gun);
	if (GetWorld()->LineTraceSingleByChannel(Near, Muzzle, Muzzle + Dir * 900.f, ECC_Visibility, Q)) { return false; }
	if (AZSSealRocket* R = AZSSealRocket::Launch(this, Muzzle + Dir * 20.f, At); R && Raid.IsValid()) { Raid->MarkHostileBlaster(R); }
	ZSRaidGunFX::PlayRecordedShot(this, EZSWeaponClass::Marksman, GunId, Muzzle, false, false, 1.f, 3);
	if (Raid.IsValid())
	{
		Raid->AudioGunshot(Muzzle, false, false, 2.6f);
		Raid->ReportNoise(LastKnown, GetActorLocation(), 9000.f, Team, true);
	}
	FireAlpha = 1.f;
	KickBack = 1.f;
	++ShotsFired;
	return true;
}

// Tests: why the team did not fire, counted once a frame for each of them while the alarm is on (logged with the squad's stats).
int32 GZSTeamWhy[8] = {};

void AZSRaidSoldier::UpdateFire(float Dt)
{
	FireAlpha = FMath::FInterpTo(FireAlpha, 0.f, Dt, 7.f);
	KickBack = FMath::FInterpTo(KickBack, 0.f, Dt, 14.f);
	{
		// Round 5: the Reich's blind fire - ducked behind his cover with you known to be out there, now and then he holds
		// the gun up over it and lets off a burst he cannot aim (zs.Soldier.BlindFire).
		const double BNow = GetWorld()->GetTimeSeconds();
		const float BlindChance = CVarSoldierBlindFire.GetValueOnGameThread();
		const bool bCan = MotionOn() && BlindChance > 0.f && MenuPose == 0 && Team == EZSRaidTeam::Hostile && State == EZSRaidState::Combat && bDucked && bInCover
			&& !bHoldFire && !IsFlashed() && Target.IsValid() && IsTargetAlive(Target.Get()) && bHasLastKnown && TimeSinceSeen < 8.f && RoundsInMag > 3 && BNow >= ReloadUntil
			&& !(CVarSoldierTiers.GetValueOnGameThread() != 0 && GaitTier() >= 4) && CVarRaidAIFire.GetValueOnGameThread() != 0 && !IsRocketMan()
			&& !(Raid.IsValid() && (Raid->IsMissionOver() || Raid->IsOutro()));
		if (!bCan)
		{
			BlindUntil = 0.0;
		}
		else if (BlindUntil <= 0.0 && BNow >= NextBlindTry)
		{
			NextBlindTry = BNow + FMath::FRandRange(2.5f, 5.f);
			if (FMath::FRand() < BlindChance)
			{
				BlindUntil = BNow + FMath::FRandRange(0.9f, 1.6f);
				NextShotTime = BNow + 0.35;   // (the gun up over the top first)
				if (CVarSoldierCam.GetValueOnGameThread() > 0)
				{
					UE_LOG(LogZS, Log, TEXT("Soldier motion: %s fires blind over his cover."), *CallSign.ToString());   // (tests only)
				}
			}
		}
		if (BlindUntil > 0.0)
		{
			if (BNow >= BlindUntil)
			{
				BlindUntil = 0.0;
				NextBurstTime = FMath::Max(NextBurstTime, BNow + 1.0);
				return;
			}
			if (BNow >= NextShotTime)
			{
				bBlindShot = true;
				const bool bShot = FireOneShot();
				bBlindShot = false;
				if (bShot)
				{
					--RoundsInMag;
				}
				NextShotTime = BNow + (Gun ? FMath::Clamp(Gun->Stats.GetShotInterval(), 0.08f, 0.25f) : 0.1f) * 1.3f;
			}
			return;
		}
	}
	// The SEAL raid's machine gunners: out of sight is not out of danger. He goes on working the place he last saw a man, in
	// long bursts, for as long as his patience lasts: it holds you there while the others come round.
	if (State == EZSRaidState::Combat && !bTargetVisible && (IsMachineGunner() || (bPeeking && UsesTactics())) && bHasLastKnown && !bDucked && !bHoldFire && !IsFlashed() && TimeSinceSeen < (IsMachineGunner() ? 6.f : 4.f) && AimAlpha > 0.8f
		&& Target.IsValid() && IsTargetAlive(Target.Get()) && RoundsInMag > 0 && CVarRaidAIFire.GetValueOnGameThread() != 0 && !(Raid.IsValid() && (Raid->IsMissionOver() || Raid->IsOutro())))
	{
		const double PNow = GetWorld()->GetTimeSeconds();
		if (PNow >= ReloadUntil && BurstLeft <= 0 && PNow >= NextBurstTime)
		{
			// (Only with a clear run out of his own window or over his own wall.)
			const FVector From = Gun->GetMuzzleWorldLocation(), To = LastKnown + FVector(0.f, 0.f, 30.f);
			FHitResult Wall;
			FCollisionQueryParams PQ(SCENE_QUERY_STAT(ZSRaidPin), true, this);
			PQ.AddIgnoredActor(Gun);
			const float Whole = FVector::Dist(From, To);
			const bool bClear = !GetWorld()->LineTraceSingleByChannel(Wall, From, To, ECC_Visibility, PQ) || Wall.Distance > Whole * 0.7f;
			BurstLeft = bClear ? FMath::Min(RoundsInMag, IsMachineGunner() ? FMath::RandRange(6, 13) : FMath::RandRange(2, 4)) : 0;
			NextBurstTime = PNow + (bClear ? 0.0 : 1.0);
			NextShotTime = FMath::Max(NextShotTime, PNow);
			TracerCount = 0;
		}
		if (BurstLeft > 0 && PNow >= NextShotTime)
		{
			bPinShot = true;
			const bool bShot = FireOneShot();
			bPinShot = false;
			NextShotTime = PNow + (bShot ? FMath::Clamp(Gun->Stats.GetShotInterval(), 0.08f, 0.25f) : 0.3f);
			if (bShot) { --BurstLeft; --RoundsInMag; ++PinRounds; }
			if (BurstLeft <= 0) { NextBurstTime = PNow + FMath::FRandRange(0.7f, 1.6f); }
		}
		return;
	}
	const bool bCount = Team == EZSRaidTeam::Seal && Raid.IsValid() && IsFit();
	if (bCount) { ++GZSTeamWhy[bHoldFire ? 0 : State != EZSRaidState::Combat ? 1 : !bTargetVisible ? 2 : 3]; }
	if (!bTargetVisible) { RocketAimFrom = -1.0; }
	if (State != EZSRaidState::Combat || !bTargetVisible || bHoldFire || IsFlashed() || CVarRaidAIFire.GetValueOnGameThread() == 0 || (Raid.IsValid() && (Raid->IsMissionOver() || Raid->IsOutro())))
	{
		BurstLeft = 0;
		return;
	}
	AActor* Enemy = Target.Get();
	if (!Enemy || !IsTargetAlive(Enemy))
	{
		BurstLeft = 0;
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now < ReactionUntil || AimAlpha < 0.8f || (bDucked && bInCover))
	{
		return;
	}
	// On him?
	const float YawTo = (AimPoint - GetActorLocation()).Rotation().Yaw;
	// (Round 5: within the arc the gun swings across his front before his feet turn, zs.Soldier.TurnDeadband.)
	const float OnArc = MotionOn() ? FMath::Clamp(CVarSoldierDeadband.GetValueOnGameThread() + 4.f, 14.f, 34.f) : 14.f;
	if (FMath::Abs(FMath::FindDeltaAngleDegrees(GetActorRotation().Yaw, YawTo)) > OnArc)
	{
		return;
	}
	if (IsRocketMan())
	{
		const float D = FVector::Dist(Enemy->GetActorLocation(), GetActorLocation());
		if (RocketsLeft <= 0 || D < 1300.f)
		{
			DropLauncher();
			return;
		}
		if (Now < NextBurstTime || D > 11000.f) { return; }
		if (RocketAimFrom < 0.0)
		{
			// Up on his shoulder, and anyone who sees it says so: a second and a bit to be somewhere else.
			RocketAimFrom = Now;
			if (Raid.IsValid() && Raid->NearestOfSquad(Enemy->GetActorLocation())) { Raid->Callout(Raid->NearestOfSquad(Enemy->GetActorLocation()), GetFeetLocation().Z > Enemy->GetActorLocation().Z + 60.f ? TEXT("RPG! On the roof! Move!") : TEXT("RPG! RPG! Get out of there!"), 7); }
			return;
		}
		if (Now - RocketAimFrom < 1.3) { return; }
		RocketAimFrom = -1.0;
		if (!FireRocket(Enemy))
		{
			NextBurstTime = Now + 1.5;
			return;
		}
		--RocketsLeft;
		NextBurstTime = Now + FMath::FRandRange(8.f, 12.f);
		ReloadUntil = Now + 5.0;
		bDucked = true;
		DuckUntil = Now + 4.5;
		if (!bIsCrouched) { Crouch(); }
		return;
	}
	if (BurstLeft <= 0)
	{
		if (Now < NextBurstTime)
		{
			return;
		}
		if (RoundsInMag <= 0)
		{
			// Dry: a reload's worth of quiet (your moment to move).
			RoundsInMag = Gun ? FMath::Max(Gun->Stats.MagSize, 5) : 30;
			NextBurstTime = Now + FMath::FRandRange(2.4f, 3.2f);
			ReloadUntil = NextBurstTime - 0.3;
			StartReload(Now, ReloadUntil);   // (round 5: a knee in the open, the hands' timing)
			if (Team == EZSRaidTeam::Seal && Raid.IsValid())
			{
				Raid->Callout(this, FMath::RandBool() ? TEXT("Reloading!") : TEXT("Reloading, cover me."), 0);   // ("Changing mags" was wrong for a man with a Garand)
			}
			else if (Raid.IsValid())
			{
				Raid->EnemyShout(this, AZSGameMode_Raid::EShout::Reload);
			}
			if (BodyAnim)
			{
				BodyAnim->PlayAction(UZSPlayerBodyAnimInstance::EAction::Reload, 2.3f);
			}
			return;
		}
		TracerCount = 0;   // (the first round of every burst is a tracer)
		BurstLeft = FMath::Min(RoundsInMag, Team == EZSRaidTeam::Seal ? FMath::RandRange(2, 4) : IsMachineGunner() ? FMath::RandRange(6, 14) : FMath::RandRange(2, 5));
		NextShotTime = Now;
	}
	if (Now >= NextShotTime)
	{
		if (!FireOneShot())
		{
			// A friend on the line: he waits for it to clear (the round stays in the magazine).
			NextShotTime = Now + 0.25;
			return;
		}
		--BurstLeft;
		--RoundsInMag;
		NextShotTime = Now + (Gun ? FMath::Clamp(Gun->Stats.GetShotInterval(), 0.08f, 0.25f) : 0.1f);
		if (BurstLeft <= 0)
		{
			NextBurstTime = Now + (Team == EZSRaidTeam::Seal ? FMath::FRandRange(0.35f, 0.8f) : FMath::FRandRange(0.6f, 1.5f));
		}
	}
}

bool AZSRaidSoldier::ShootNow(AActor* At)
{
	if (!IsFit() || !IsTargetAlive(At)) { return false; }
	Target = At;
	bTargetHeadOnly = false;
	bSureShot = true;
	const bool bWent = FireOneShot();
	bSureShot = false;
	return bWent;
}

bool AZSRaidSoldier::FireOneShot()
{
	AActor* Enemy = Target.Get();
	UWorld* World = GetWorld();
	if (!Enemy || !World)
	{
		return false;
	}
	const double Now = World->GetTimeSeconds();
	FVector Chest, Head;
	if (!GetTargetPoints(Enemy, Chest, Head))
	{
		return false;
	}
	const FVector Muzzle = Gun ? Gun->GetMuzzleWorldLocation() : GetEyeLocation();
	const FVector At = bPinShot ? LastKnown + FVector(FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(-45.f, 45.f), FMath::FRandRange(0.f, 50.f)) : bTargetHeadOnly ? Head : Chest;
	const float Dist = FVector::Dist(Muzzle, At);
	const FVector Dir = (At - Muzzle).GetSafeNormal();

	// The team never fires with a civilian on the line (the village, the compound's workers).
	if (Team == EZSRaidTeam::Seal && Raid.IsValid() && Raid->IsCivilianInLine(Muzzle, At, AZSRaidTerrain::IsSealTheatre() && Dist < 1500.f ? 55.f : 75.f))
	{
		++GZSTeamWhy[4];
		return false;
	}
	// Never through a friend: if one of his own is on the line, he holds this round.
	if (Raid.IsValid())
	{
		for (AZSRaidSoldier* Friend : Raid->GetSoldiers())
		{
			if (Friend && Friend != this && Friend->Team == Team && Friend->IsFit() &&
				DistPointToSegment(Friend->GetChestLocation(), Muzzle, At) < 55.f)
			{
				GZSTeamWhy[5] += Team == EZSRaidTeam::Seal ? 1 : 0;
				return false;
			}
		}
		if (Team == EZSRaidTeam::Seal)
		{
			FVector PChest, PHead;
			if (const ACharacter* Player = UGameplayStatics::GetPlayerCharacter(this, 0); Player && GetTargetPoints(Player, PChest, PHead) &&
				DistPointToSegment(PChest, Muzzle, At) < 60.f)
			{
				return false;
			}
		}
	}

	// ---- Is this round on target? ----
	float Chance = BaseHitChance * FMath::Clamp(1500.f / FMath::Max(Dist, 1.f), 0.3f, 1.5f);
	if (Team == EZSRaidTeam::Hostile)
	{
		// (A guard's long shots: past 15 m his aim falls away faster than the distance grows, and keeps falling.
		// At 30 m about a third of what it is at 15, at 60 m an eighth, at 90 m a fifteenth.)
		if (Dist > 1500.f)
		{
			Chance = BaseHitChance * FMath::Max(FMath::Pow(1500.f / Dist, FMath::Clamp(CVarRaidRangeFalloff.GetValueOnGameThread(), 0.5f, 3.f)), 0.04f);
		}
		Chance *= FMath::Max(CVarRaidEnemyAccuracy.GetValueOnGameThread(), 0.f);
		if (FarAim != 1.f && Enemy != UGameplayStatics::GetPlayerPawn(this, 0))
		{
			Chance *= FMath::Lerp(1.f, FarAim, FMath::Clamp((Dist - 1500.f) / 1500.f, 0.f, 1.f));
		}
	}
	const ACharacter* EnemyChar = Cast<ACharacter>(Enemy);
	if (Enemy->GetVelocity().Size2D() > 300.f) { Chance *= 0.65f; }
	if (EnemyChar && EnemyChar->bIsCrouched) { Chance *= 0.8f; }
	if (bTargetHeadOnly) { Chance *= 0.6f; }
	if (const AZSRaidSoldier* Man = Cast<AZSRaidSoldier>(Enemy); Man) { Chance *= Man->IsRiding() ? Man->InAirChance : Man->OnFootChance; }
	if (GetVelocity().Size2D() > 60.f) { Chance *= 0.5f; }
	if (Now < SuppressedUntil) { Chance *= 0.5f; }
	const bool bHisTurn = !Raid.IsValid() || Raid->ClaimAimedShot(this, Enemy);
	if (!bHisTurn) { Chance *= 0.12f; }   // not his turn: fire in the man's direction
	if (Now - AcquiredTime < 0.9) { Chance *= 0.4f; }   // the first rounds are hurried
	if (const float Yours = CVarSealYours.GetValueOnGameThread(); Yours > 0.f && Team == EZSRaidTeam::Seal && AZSRaidTerrain::IsSealTheatre())
	{
		const AZSRaidSoldier* His = Cast<AZSRaidSoldier>(Enemy);
		const AZSPlayerCharacter* OnePawn = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
		const UZSHealthComponent* OneHealth = OnePawn ? OnePawn->GetHealthComponent() : nullptr;
		if (His && OneHealth && OneHealth->GetHealth() > 80.f)      // (hit once, and they fire in earnest)
		{
			const FVector Eye = OnePawn->GetPawnViewLocation(), To = His->GetChestLocation() - Eye;
			const double Off = To.Size();
			if (Off > 1100.0 && Off < 7000.0 && (To.GetSafeNormal() | OnePawn->GetBaseAimRotation().Vector()) > 0.80)
			{
				FHitResult Between;
				FCollisionQueryParams LQ(SCENE_QUERY_STAT(ZSRaidYours), false, OnePawn);
				LQ.AddIgnoredActor(His);
				if (!World->LineTraceSingleByChannel(Between, Eye, His->GetChestLocation(), ECC_Visibility, LQ) || Cast<APawn>(Between.GetActor()))
				{
					if (Now - His->LeaderSawLast > 3.0) { His->LeaderSawFirst = Now; }
					His->LeaderSawLast = Now;
					if (Now - His->LeaderSawFirst < Yours) { Chance *= 0.25f; }
				}
			}
		}
	}
	if (Team == EZSRaidTeam::Seal && Raid.IsValid() && AZSRaidTerrain::IsSealTheatre() && Raid->JustHitLeader(Enemy)) { Chance = FMath::Max(Chance * 2.f, Dist < 1500.f ? 0.65f : Dist < 4000.f ? 0.4f : 0.12f); }      // (in a room, at 5 m, he had the time to hit him four times)
	// (The least chance is for a man whose turn it is. Without that, thirty men firing in his direction from the far
	// wall at two in a hundred each were the whole of the danger, and the turns counted for nothing.)
	Chance = FMath::Clamp(Chance, bHisTurn ? 0.02f : 0.004f, 0.92f);
	bool bOnTarget = bSureShot || FMath::FRand() < Chance;
	if (bSureShot) {}
	else if (bPinShot || (bBlindShot && FMath::FRand() > 0.1f))
	{
		bOnTarget = false;   // (round 5: fired blind over his cover)
	}
	// (Somebody in the way is in the way of both: his men held their fire for the people in an alley, and the fighters shot all four of them
	// through the same people.)
	if (bOnTarget && Team == EZSRaidTeam::Hostile && Raid.IsValid() && AZSRaidTerrain::IsSealTheatre() && Raid->IsCivilianInLine(Muzzle, At, 42.f)) { bOnTarget = false; ++GZSTeamWhy[6]; }
	// The team leader is only hit so often, however many rifles are on him: the further the shooter, the longer
	// between hits. (Four or five hits kill him: this is what gives him the time to do something about it.)
	const bool bAtLeader = Team == EZSRaidTeam::Hostile && Enemy == UGameplayStatics::GetPlayerPawn(this, 0);
	if (bAtLeader && Raid.IsValid()) { Raid->LeaderShotAt(); }
	if (bOnTarget && bAtLeader && Raid.IsValid() && !Raid->MayHitLeader(Dist))
	{
		bOnTarget = false;
	}

	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSRaidShot), true, this);
	Q.AddIgnoredActor(Enemy);
	if (Gun) { Q.AddIgnoredActor(Gun); }
	FVector End;
	FHitResult Hit;
	bool bCoverTookIt = false;
	if (bOnTarget)
	{
		if (World->LineTraceSingleByChannel(Hit, Muzzle, At, ECC_Visibility, Q))
		{
			// His cover took it.
			bCoverTookIt = true;
			End = Hit.ImpactPoint;
			if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
			{
				FX->SpawnImpact(Hit, Dir, true);
			}
		}
		else
		{
			const bool bSoldier = Enemy->IsA<AZSRaidSoldier>();
			const bool bHeadShot = bSoldier && (bSureShot || bTargetHeadOnly || FMath::FRand() < 0.07f);
			// (The guards' damage is the game's lethality dial; the squad's rifles do what the player's do.)
			float Damage = bCustomTuning ? ShotDamage : (Team == EZSRaidTeam::Hostile ? CVarRaidEnemyDamage.GetValueOnGameThread() : (Gun ? Gun->Stats.Damage : 32.f));
			if (bHeadShot) { Damage *= bSureShot ? 50.f : 2.5f; }
			FHitResult Body;
			Body.Location = Body.ImpactPoint = At + FMath::VRand() * 6.f;
			Body.ImpactNormal = Body.Normal = -Dir;
			Body.BoneName = bHeadShot ? FName(TEXT("head")) : FName(TEXT("spine_02"));
			Body.HitObjectHandle = FActorInstanceHandle(Enemy);
			Body.bBlockingHit = true;
			Body.TraceStart = Muzzle;
			Body.TraceEnd = At;
			End = Body.ImpactPoint;
			if (bAtLeader && Raid.IsValid())
			{
				Raid->NoteLeaderHit(this, Dist);
				Damage *= AZSGameMode_Raid::LeaderHurt();
			}
			UGameplayStatics::ApplyPointDamage(Enemy, Damage, Dir, Body, GetController(), this, UDamageType::StaticClass());
		}
	}
	else
	{
		// A miss: past him by a degree or three, into whatever is behind (close enough to hear).
		const float Off = FMath::DegreesToRadians(FMath::FRandRange(1.1f, 3.4f));
		const FVector Side = FVector::CrossProduct(Dir, FVector::UpVector).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Side, Dir);
		const float Around = FMath::FRandRange(0.f, 2.f * PI);
		const FVector MissDir = (Dir + (Side * FMath::Cos(Around) + Up * FMath::Sin(Around) * 0.6f) * FMath::Tan(Off)).GetSafeNormal();
		End = Muzzle + MissDir * 26000.f;
		if (World->LineTraceSingleByChannel(Hit, Muzzle, End, ECC_Visibility, Q))
		{
			End = Hit.ImpactPoint;
			if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
			{
				FX->SpawnImpact(Hit, MissDir, true);
			}
		}
		if (Team == EZSRaidTeam::Hostile && Raid.IsValid())
		{
			Raid->NotifyNearMiss(Muzzle, End);
		}
	}

	if (Team == EZSRaidTeam::Hostile && CVarRaidShotLog.GetValueOnGameThread() != 0)
	{
		UE_LOG(LogZS, Log, TEXT("SHOT at %s d %.0f chance %.3f turn %d on %d cover %d head %d"), bAtLeader ? TEXT("you") : *GetNameSafe(Enemy), Dist / 100.f, Chance, bHisTurn ? 1 : 0,
			bOnTarget ? 1 : 0, bCoverTookIt ? 1 : 0, bTargetHeadOnly ? 1 : 0);
	}

	// ---- What it looks and sounds like ----
	// (One round in four is a tracer, the first of a burst always, so a man firing at you still shows where from.)
	// 1947: the colour of the gun's make, which is his side's unless he picked up the other side's gun.
	const FLinearColor Bolt = BoltColor.A > 0.f ? ShotColour() : FLinearColor::Transparent;
	if (Bolt.A > 0.f)
	{
		// 1947: every round is a bolt you can see.
		if (UZSTracerSubsystem* Tracers = World->GetSubsystem<UZSTracerSubsystem>())
		{
			Tracers->Fire(Muzzle, End, false, 26000.f, 190.f, Bolt);
		}
		// The muzzle light in the same colour, for the men near enough to light the street round them.
		if (Gun && bGunAwake)
		{
			if (const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0))
			{
				const float D = FVector::Dist(Cam->GetCameraLocation(), Muzzle);
				if (D < 4000.f)
				{
					// (Dimmer close to the lens, as the player's mates' always were.)
					Gun->PulseMuzzleLight(Bolt, FMath::Square(FMath::GetMappedRangeValueClamped(FVector2D(60.f, 400.f), FVector2D(0.32f, 1.f), D)));
				}
			}
		}
	}
	else if (UZSTracerSubsystem* Tracers = World->GetSubsystem<UZSTracerSubsystem>(); Tracers && (TracerCount++ % 4) == 0)
	{
		Tracers->Fire(Muzzle, End, false, 32000.f, 110.f);   // (170 cm read as beams across the screen)
	}
	const EZSWeaponClass GunClass = Gun ? Gun->Stats.WeaponClass : EZSWeaponClass::AssaultRifle;
	if (!ZSRaidGunFX::FXOn(this) || !ZSRaidGunFX::Muzzle(this, GunClass, Muzzle, Dir, Gun ? Gun->GetRootComponent() : nullptr, 1.f, Bolt))
	{
		if (UZSBloodSubsystem* FX = World->GetSubsystem<UZSBloodSubsystem>())
		{
			FX->SpawnMuzzleFlash(Muzzle, Dir, 1.f, 1.f);
		}
	}
	if (ZSRaidGunFX::FXOn(this) && GunClass != EZSWeaponClass::Shotgun && bGunAwake)
	{
		ZSRaidGunFX::Eject(this, GunClass, Muzzle - Dir * (GunClass == EZSWeaponClass::Pistol ? 14.f : 48.f), Dir.Rotation(), false);
	}
	{
		static IConsoleVariable* GunVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.TheirGunVolume"));
		const float Vol = 0.9f * (GunVar ? GunVar->GetFloat() : 1.f);
		USoundBase* Sound = ShotSound;
		USoundBase* TailSound = nullptr;
		float Far = 0.f;
		// The owner's recordings of this gun at his distance, echo and all (the older shot and tail below without them).
		if (ZSRaidGunFX::PlayRecordedShot(this, GunClass, Gun && !Gun->ItemId.IsNone() ? Gun->ItemId : GunId, Muzzle, bSuppressedGun, false, Vol,
			int32(GetTypeHash(GetFName()) & 0x7fffffff)))
		{
			Sound = nullptr;
		}
		else if (ZSRaidGunFX::SoundsOn(this))
		{
			const APlayerCameraManager* Cam = UGameplayStatics::GetPlayerCameraManager(this, 0);
			Far = Cam ? FVector::Dist(Cam->GetCameraLocation(), Muzzle) : 0.f;
			if (USoundBase* Pack = ZSRaidGunFX::Shot(GunClass)) { Sound = Pack; }
			// (Past a few metres the ground's answer: a short slap close by, a long roll across the sand far off.)
			TailSound = Far > 900.f ? ZSRaidGunFX::Tail(GunClass, Far) : nullptr;
		}
		if (Sound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Muzzle, Vol, FMath::FRandRange(0.95f, 1.05f), 0.f, ShotAttenuation());
		}
		if (TailSound)
		{
			// (No distance falloff on the tail - it is the whole valley answering - but quieter the further off.)
			UGameplayStatics::PlaySoundAtLocation(this, TailSound, Muzzle, Vol * FMath::Clamp(0.55f - Far / 40000.f, 0.2f, 0.55f), FMath::FRandRange(0.96f, 1.03f),
				FMath::Min(Far / 34300.f, 0.4f));
		}
	}
	if (Raid.IsValid())
	{
		Raid->AudioGunshot(Muzzle, false, bSuppressedGun);
	}
	FireAlpha = 1.f;
	KickBack = 1.f;
	++ShotsFired;
	if (Raid.IsValid() && Now - LastNoiseTime > 0.6)
	{
		LastNoiseTime = Now;
		// The others hear the fight and come to where it is.
		Raid->ReportNoise(bHasLastKnown ? LastKnown : GetActorLocation(), GetActorLocation(), bSuppressedGun ? 1100.f : 6000.f, Team, !bSuppressedGun);
		if (AZSStreetLife* Street = bSuppressedGun ? AZSStreetLife::Get(GetWorld()) : nullptr) { Street->Scare(GetActorLocation(), 1800.f); }
	}
	return true;
}

// (zs.Hold.Period, round 4: the period carry measured off the Blender reference - ZSWeaponBase.cpp.)
bool ZSPeriodCarry(const AZSWeaponBase* W, const USkeletalMeshComponent* Body, float BodyYawDeg, float Crouch, float (&LR)[6], float (&SP)[6]);

// (20 Dec, evening: the soldiers carry their guns as the player does - zs.Hold.LowReady and zs.Hold.Sprint, six numbers each:
// forward, right, up from the head; pitch, yaw, roll. One change of the carry moves everyone.)
static void ZSReadHold(const TCHAR* Name, float (&Out)[6])
{
	// (Looked up once and parsed again only when the setting changes: every soldier calls this every frame - a QA pass
	// on the logs, 20 Dec, found 500 FindConsoleObject calls in the first 14 frames of a mission.)
	struct FHoldCache { IConsoleVariable* Var = nullptr; bool bLooked = false; FString Last; float V[6] = {}; int32 Num = 0; };
	static TMap<UPTRINT, FHoldCache> Caches;   // (by the call site's literal, its address: no name hashing each frame)
	FHoldCache& C = Caches.FindOrAdd(reinterpret_cast<UPTRINT>(Name));
	if (!C.bLooked)
	{
		C.Var = IConsoleManager::Get().FindConsoleVariable(Name);
		C.bLooked = true;
		C.Num = -1;
	}
	if (!C.Var)
	{
		return;
	}
	const FString S = C.Var->GetString();
	if (C.Num < 0 || S != C.Last)
	{
		TArray<FString> Parts;
		S.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(Parts);
		C.Num = FMath::Min(6, Parts.Num());
		for (int32 i = 0; i < C.Num; ++i) { C.V[i] = FCString::Atof(*Parts[i]); }
		C.Last = S;
	}
	for (int32 i = 0; i < C.Num; ++i) { Out[i] = C.V[i]; }
}

void AZSRaidSoldier::UpdateGunAndAnim(float Dt)
{
	if (bMatchMoves)
	{
		KeepMomentum(Dt);   // (round 9: he runs a stop off instead of freezing)
	}
	USkeletalMeshComponent* Body = GetMesh();
	const bool bWeaponUp = State == EZSRaidState::Combat || State == EZSRaidState::Investigate;
	const bool bMotionOn = MotionOn() && MenuPose == 0;
	float AimWant = bWeaponUp ? 1.f : 0.f;
	if (bMotionOn)
	{
		// Round 5: the gun up on a man only when there is one to shoot at. Running between covers it rides low; ducked
		// behind cover, held in close; a man lost from sight a while is watched for at the ready, the muzzle a little down
		// (not aimed at nothing); reloading, pulled in to the chest; going to look at a noise, at the ready.
		const double AimNow = GetWorld()->GetTimeSeconds();
		if (State == EZSRaidState::Combat)
		{
			if (bRushing) { AimWant = 0.f; }
			else if (bDucked && bInCover) { AimWant = 0.25f; }
			else if (!bTargetVisible && TimeSinceSeen > (IsMachineGunner() ? 6.f : 2.5f)) { AimWant = 0.45f; }
			if (AimNow < ReloadUntil) { AimWant = FMath::Min(AimWant, 0.3f); }
			if (AimNow < BlindUntil) { AimWant = 1.f; }
		}
		else if (State == EZSRaidState::Investigate)
		{
			AimWant = 0.5f;
		}
	}
	if (bOnCourse)
	{
		AimWant = CourseAim;
	}
	if (DevAim >= 0.f)
	{
		AimWant = GetWorld()->GetTimeSeconds() < ReloadUntil ? FMath::Min(DevAim, 0.3f) : DevAim;
	}
	AimAlpha = FMath::FInterpTo(AimAlpha, AimWant, Dt, 7.f);

	const float Yaw = GetActorRotation().Yaw;
	const float YawRate = Dt > KINDA_SMALL_NUMBER ? FMath::FindDeltaAngleDegrees(LastYaw, Yaw) / Dt : 0.f;
	LastYaw = Yaw;

	// Where the gun points: at the man he is shooting at, or level ahead.
	const FRotator BodyYaw(0.f, Yaw, 0.f);
	const FVector HeadLoc = Body->DoesSocketExist(TEXT("head")) ? Body->GetSocketLocation(TEXT("head")) : GetEyeLocation();
	FRotator AimRot = BodyYaw;
	if (State == EZSRaidState::Combat && bHasLastKnown && (bTargetVisible || TimeSinceSeen < 6.f))
	{
		const FVector At = bTargetVisible ? AimPoint : LastKnown + FVector(0.f, 0.f, 40.f);
		AimRot = (At - HeadLoc).Rotation();
		// The body turns toward him at its own rate; the gun never swings further off the chest than an arm can.
		AimRot.Yaw = Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, AimRot.Yaw), -35.f, 35.f);
		AimRot.Pitch = FMath::Clamp(FRotator::NormalizeAxis(AimRot.Pitch), -50.f, 50.f);
	}

	if (BodyAnim)
	{
		FZSBodyAnimInput In;
		In.LocalVelocity = DevRun > 0.f ? FVector(DevRun, 0.f, 0.f) : GetActorRotation().UnrotateVector(GetVelocity());
		In.bCrouched = bIsCrouched;
		In.bFalling = GetCharacterMovement()->IsFalling();
		In.bSprinting = DevRun > 380.f || (bRunning && !bWeaponUp && GetVelocity().SizeSquared2D() > FMath::Square(380.f));
		In.AimPitch = FRotator::NormalizeAxis(AimRot.Pitch);
		In.AimAlpha = AimAlpha;
		In.YawRate = YawRate;
		In.FireAlpha = FireAlpha;
		In.bUpright = AZSRaidTerrain::IsSealTheatre();
		if (bMotionOn)
		{
			UpdateMotionInput(In, Dt);   // (round 5: the weight, the stop, bent low, hurt)
		}
		else if (LeanNow != 0.f)
		{
			LeanNow = HunchNow = LowerNow = 0.f;
			BodyAnim->SetLean(0.f);
		}
		UpdateMatchInput(In);   // (round 9: the matched legs)
		BodyAnim->SetInput(In);
	}

	if (!Gun)
	{
		return;
	}
	if (MenuPose > 0 && UpdateMenuPose())
	{
		return;
	}
	// The same hold as the player's third-person body: cheek weld by the head, hands pinned on by IK.
	const float Sprint = DevRun > 380.f || (bRunning && !bWeaponUp && GetVelocity().SizeSquared2D() > FMath::Square(380.f)) ? 1.f : 0.f;
	const bool bPistol = Gun->Stats.WeaponClass == EZSWeaponClass::Pistol;   // (low in front of the chest, as the player's)
	bool bOwnCarry = false;
	float LR[6] = { 18.f, 17.f, -40.f, -24.f, 16.f, -8.f };
	float SP[6] = { 14.f, 12.f, -38.f, -30.f, 38.f, -24.f };
	ZSReadHold(TEXT("zs.Hold.LowReady"), LR);
	ZSReadHold(TEXT("zs.Hold.Sprint"), SP);
	{
		// (zs.Hold.Period 1: the period carry, the grip placed from his pelvis, as the player's.)
		float PeriodSP[6];
		bOwnCarry = ZSPeriodCarry(Gun, Body, Yaw, bIsCrouched ? 1.f : 0.f, LR, PeriodSP);
		if (bOwnCarry)
		{
			for (int32 i = 0; i < 6; ++i) { SP[i] = PeriodSP[i]; }
		}
	}
	const FVector Relaxed = bPistol && !bOwnCarry ? FVector(2.f, 5.f, -13.f) : FVector(LR[0], LR[1], LR[2]);
	// (30 Dec: the owner - "not holding the guns correctly". They aimed from the collarbone, the sights at the chin: now at the
	// eye, as the player's own body holds it, by each gun's own cheek weld.)
	float SH[3] = { 8.f, 5.f, 4.f };
	ZSReadHold3(CVarSoldierShoulder.GetValueOnGameThread(), SH);
	const FVector Shouldered = bPistol ? FVector(10.f, 8.f, -9.f) : FVector(SH[0] + Gun->Stats.TPCheekFwd, SH[1], SH[2] + Gun->Stats.TPCheekUp);
	FVector Local = FMath::Lerp(Relaxed, Shouldered, AimAlpha);
	// (Round 6, holds-r6: the gun's stance - an MG 42 is fired from the hip, the chest bladed, the lean; as the player's.)
	float StanceLean = 0.f;
	ZSHoldR6Stance(Gun, Body, Yaw, AimRot, AimAlpha, Gun->Stats.WeaponClass == EZSWeaponClass::LMG ? AimAlpha : 0.f, Sprint, Local, StanceLean);
	if (BodyAnim && !bPistol && AimAlpha > 0.01f && AZSRaidTerrain::IsSealTheatre())
	{
		// (31 Dec: the matched aiming stance stands square to the target, and a square man's left arm does not reach the front
		// of a long gun. The chest is turned behind it: a little for a carbine, more for the long and the heavy ones.)
		float Bl[3] = { 0.f, 4.f, 12.f };
		ZSReadHold3(CVarSoldierBlade.GetValueOnGameThread(), Bl);
		const EZSWeaponClass C = Gun->Stats.WeaponClass;
		Gun->HoldTwist += (C == EZSWeaponClass::LMG ? Bl[2] : (C == EZSWeaponClass::Marksman || C == EZSWeaponClass::Shotgun) ? Bl[1] : Bl[0]) * AimAlpha * BodyAnim->GetMatchShare();
	}
	Local = FMath::Lerp(Local, FVector(SP[0], SP[1], SP[2]), Sprint * (1.f - AimAlpha));
	FVector Anchor = HeadLoc + BodyYaw.RotateVector(Local);

	const FRotator RelaxedRot = bPistol && !bOwnCarry ? FRotator(-40.f, Yaw + 4.f, 0.f) : FRotator(LR[3], Yaw + LR[4], LR[5]);
	FQuat Q = FQuat::Slerp(RelaxedRot.Quaternion(), AimRot.Quaternion(), AimAlpha);
	Q = FQuat::Slerp(Q, FRotator(SP[3], Yaw + SP[4], SP[5]).Quaternion(), Sprint * (1.f - AimAlpha));
	if (!bHasHeldRotation)
	{
		HeldRotation = Q;
		bHasHeldRotation = true;
	}
	HeldRotation = FQuat::Slerp(HeldRotation, Q, FMath::Min(1.f, Dt * 18.f));
	FRotator Rot = HeldRotation.Rotator();
	Anchor -= Rot.Vector() * KickBack * 2.2f;
	Rot.Pitch += KickBack * 1.2f;

	FQuat Final = Rot.Quaternion();
	if (bMotionOn)
	{
		MotionGunOffset(Anchor, Final, Dt);   // (round 5: the reload, a gun check, a hand signal)
	}
	const float Slung = UpdateLoiter(Dt);
	if (Slung > 0.f)
	{
		// On its sling behind his right hip, muzzle down, going with his chest; it swings up into his hands as the idle goes out.
		static FString LastSling;
		static float SL[6] = { -13.f, 13.f, 2.f, -68.f, 24.f, 90.f };
		const FString Sling = CVarSoldierSling.GetValueOnGameThread();
		if (Sling != LastSling)
		{
			LastSling = Sling;
			TArray<FString> P;
			Sling.Replace(TEXT(","), TEXT(":")).ParseIntoArray(P, TEXT(":"));
			for (int32 i = 0; i < 6 && i < P.Num(); ++i) { SL[i] = FCString::Atof(*P[i]); }
		}
		const FVector Chest = Body->GetSocketLocation(TEXT("spine_03"));
		const FQuat SlungQ = FRotator(SL[3], Yaw + SL[4], SL[5]).Quaternion();
		const FVector SlungAt = Chest + FRotator(0.f, Yaw, 0.f).RotateVector(FVector(SL[0], SL[1], SL[2]));
		Anchor = FMath::Lerp(Anchor, SlungAt, Slung);
		Final = FQuat::Slerp(Final, SlungQ, Slung);
	}
	FTransform WeaponToWorld(Final, Anchor - Final.RotateVector(Gun->TPEyeAnchor));
	if (IsRocketMan() && AimAlpha > 0.01f)
	{
		// The launcher lies ON his right shoulder, the wooden shield against his neck, both hands on the grips below it.
		float RS[4] = { 2.f, -5.f, 9.5f, -17.f };   // from the shoulder joint: forward, right, up; and which place of the tube lies there
		ZSReadHold4(CVarSoldierTube.GetValueOnGameThread(), RS);
		const FVector On = Body->GetSocketLocation(TEXT("upperarm_r")) + BodyYaw.RotateVector(FVector(RS[0], RS[1], RS[2]));
		const FVector At = On - Final.RotateVector(FVector(RS[3], 0.f, 0.f));
		WeaponToWorld.SetLocation(FMath::Lerp(WeaponToWorld.GetLocation(), At, FMath::SmoothStep(0.f, 1.f, AimAlpha)));
	}
	else if (!bPistol && AimAlpha > 0.01f && AZSRaidTerrain::IsSealTheatre())
	{
		// The butt goes into the front of the shoulder, not over it: a long-stocked rifle placed by its sights alone ran on
		// behind his neck, the shooting hand under his chin (31 Dec). Forward along the bore, never back.
		const float Short = CVarSoldierButt.GetValueOnGameThread() - float(FVector::DotProduct(WeaponToWorld.TransformPosition(FVector(Gun->GetButtX(), 0.f, 0.f)) - Body->GetSocketLocation(TEXT("upperarm_r")), Final.GetAxisX()));
		// (And back into it when the sights alone would leave it hanging in front of him: as far as the face allows.)
		const float Seat = Short > 0.f ? FMath::Min(Short, 24.f) : FMath::Clamp(Short + 2.f, -CVarSoldierSeat.GetValueOnGameThread(), 0.f);
		WeaponToWorld.AddToTranslation(Final.GetAxisX() * Seat * FMath::SmoothStep(0.f, 1.f, AimAlpha));
		if (DevAim >= 0.99f && !bButtLogged && AimAlpha > 0.95f) { bButtLogged = true; UE_LOG(LogZS, Log, TEXT("Holds: %s butt at %.0f, forward %.1f cm to the shoulder."), *Gun->ItemId.ToString(), Gun->GetButtX(), Short); }
	}
	Gun->SetActorTransform(WeaponToWorld);

	if (BodyAnim)
	{
		const FTransform& BodyXf = Body->GetComponentTransform();
		FZSBodyHandIK IK;
		// Finger off the trigger until the gun comes up, as the player's.
		Gun->FillBodyHandIK(IK, WeaponToWorld, BodyXf, BodyAnim->GetHandLength(), FMath::Clamp((AimAlpha - 0.4f) / 0.4f, 0.f, 1.f));
		IK.ForwardLean = StanceLean;
		IK.RightAlpha = 1.f;
		IK.LeftAlpha = 1.f - BodyAnim->GetLeftHandFree();
		if (bMotionOn)
		{
			IK.TorsoTwist -= 9.f * RunSwing * RunLife;   // (the shoulders against the legs)
			MotionHands(IK, BodyXf);   // (round 5: the left hand to the belt for a magazine, or a signal)
		}
		IK.RightAlpha *= 1.f - FMath::SmoothStep(0.05f, 0.6f, Slung);
		IK.LeftAlpha *= 1.f - FMath::SmoothStep(0.05f, 0.6f, FilmHands == 1 ? BodyAnim->GetLoiter() : Slung);
		if (Mount.IsValid()) { MountHands(IK, BodyXf); }
		BodyAnim->SetHandIK(IK);
	}
}

void AZSRaidSoldier::SetMount(USceneComponent* On, const FVector& HandleLeft, const FVector& HandleRight)
{
	Mount = On;
	MountHandle[0] = HandleLeft;
	MountHandle[1] = HandleRight;
	if (Gun) { Gun->SetActorHiddenInGame(On != nullptr); }
}

void AZSRaidSoldier::MountHands(FZSBodyHandIK& IK, const FTransform& BodyXf) const
{
	// Each fist round an upright handle: the palm from behind and outside it, the fingers going round its front to the middle.
	const FTransform G = Mount->GetComponentTransform();
	auto Dir = [&](const FVector& V) { return BodyXf.InverseTransformVectorNoScale(G.TransformVectorNoScale(V)); };
	auto At = [&](const FVector& P) { return BodyXf.InverseTransformPosition(G.TransformPosition(P)); };
	const float Hand = BodyAnim->GetHandLength();
	for (int32 i = 0; i < 2; ++i)
	{
		const float Side = i == 0 ? -1.f : 1.f;
		FZSGripHold H;
		H.Point = MountHandle[i];
		H.Axis = FVector::UpVector;
		H.Across = FVector::RightVector;
		H.A = H.B = H.Reach = 1.65f;
		H.Palm = FVector(0.77f, -0.64f * Side, 0.f);       // (forward and in)
		H.Fingers = FVector(0.62f, 0.75f * Side, 0.f) * 0.f + FVector::CrossProduct(H.Axis, H.Palm) * -Side;
		if (H.Fingers.X < 0.f) { H.Fingers = -H.Fingers; }
		H.Fingers = (H.Fingers + FVector(0.f, 0.f, 0.18f)).GetSafeNormal();
		(i == 0 ? IK.Left : IK.Right) = At(H.Wrist(Hand));
		(i == 0 ? IK.LeftFingers : IK.RightFingers) = Dir(H.Fingers);
		(i == 0 ? IK.LeftPalm : IK.RightPalm) = Dir(H.Palm);
		FZSHandWrap& W = i == 0 ? IK.LeftWrap : IK.RightWrap;
		W.Point = At(H.Point);
		W.Axis = Dir(H.Axis);
		W.Across = Dir(H.Across);
		W.A = H.A;
		W.B = H.B;
		W.Round = 2.f;
		W.Alpha = 1.f;
	}
	IK.Gun = BodyXf.InverseTransformRotation(G.GetRotation());
	IK.Pose = nullptr;
	IK.Trigger = 1.f;
	IK.LeftFit = 0;
	IK.LeftSlideMax = 0.f;
	IK.RightAlpha = IK.LeftAlpha = 1.f;
	IK.TorsoTwist = IK.BackLean = IK.ElbowBack = 0.f;
	IK.ForwardLean = 6.f;
}

bool AZSRaidSoldier::IsInOwnMove() const
{
	return FilmHands >= 0 || MenuPose > 0 || bReloadKnee || (BodyAnim && BodyAnim->IsPlayingOnce());
}

bool AZSRaidSoldier::PlayFilm(const TCHAR* Clip, int32 Hands, float From, bool bAnyway)
{
	if (!BodyAnim || !IsFit() || MenuPose > 0 || BodyAnim->IsPlayingOnce() || (!bAnyway && (GetVelocity().Size2D() > 60.f || HasTargetInSight() || bIsCrouched))) { return false; }
	const FString Path = FString::Printf(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_%s.A_ZS_Seal_%s"), Clip, Clip);
	UAnimSequence* Seq = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
	if (!Seq) { return false; }
	BodyAnim->PlayOnce(Seq, From, 3.5f);
	FilmHands = FMath::Clamp(Hands, 0, 2);
	bFilmFirst = bAnyway;
	UE_LOG(LogZS, Log, TEXT("Seal film: %s, %s."), *CallSign.ToString(), Clip);
	return true;
}

// What a guard does with himself while nothing is happening (the filmed idles). 0..1 comes back: how far his gun is on its sling.
float AZSRaidSoldier::UpdateLoiter(float Dt)
{
	if (BodyAnim && FilmHands >= 0)
	{
		// A filmed move he was told to make: over when it is over, or when something more important comes up.
		if (!BodyAnim->IsPlayingOnce()) { FilmHands = -1; bHelpFilm = false; }
		else if (bHelpFilm && !HelpMate.IsValid())
		{
			bHelpFilm = bFilmFirst = false;
			BodyAnim->StopOnce();
			return FilmHands >= 2 ? BodyAnim->GetLoiter() : 0.f;
		}
		else
		{
			if (!IsFit() || (!bFilmFirst && (GetVelocity().Size2D() > 70.f || HasTargetInSight()))) { BodyAnim->StopOnce(); }
			return FilmHands >= 2 ? BodyAnim->GetLoiter() : 0.f;
		}
	}
	if (!BodyAnim || LoiterKind == 0 || DevAim >= 0.f)
	{
		return 0.f;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (LoiterKind < 0)
	{
		// Decided once: the leader has his map; four men in ten stand bored or smoke; the rest keep their guns in their hands.
		const float Roll = FMath::FRand();
		const float Share = CVarSoldierLoiter.GetValueOnGameThread();
		// (Everyone else, the team too, waits as the man on film did: rifle in his hands, weight from one leg to the other, a look round.)
		LoiterKind = (!AZSRaidTerrain::IsSealTheatre() || Share <= 0.f) ? 0 : (Team != EZSRaidTeam::Hostile || bLookout) ? 4
			: bLeader ? 3 : Roll < Share * 0.3f ? 1 : Roll < Share * 0.55f ? 2 : Roll < Share * 0.8f ? 6 : Roll < Share ? 5 : 4;
		if (LoiterKind > 0)
		{
			static const TCHAR* Clips[] = { nullptr, TEXT("GuardBored"), TEXT("GuardSmoke"), TEXT("Commander"), TEXT("MoIdle"), TEXT("GuardSquat"), TEXT("GuardStretch") };
			const FString Path = FString::Printf(TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_%s.A_ZS_Seal_%s"), Clips[LoiterKind], Clips[LoiterKind]);
			LoiterSeq = LoadObject<UAnimSequence>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
			LoiterKind = LoiterSeq ? LoiterKind : 0;
		}
		LoiterFrom = Now + FMath::FRandRange(0.5f, 6.f);
	}
	const bool bIdle = LoiterKind > 0 && (State == EZSRaidState::Guard || (Team != EZSRaidTeam::Hostile && MenuPose == 0 && !HasTargetInSight())) && IsFit() && !bIsCrouched && AimAlpha < 0.05f && GetVelocity().Size2D() < 12.f;
	if (!bIdle)
	{
		LoiterFrom = Now + (LoiterKind == 4 ? FMath::FRandRange(1.5, 4.0) : 5.0);
	}
	// (The team, with a minute to spare: a look at the rifle, a tug at the magazine, eyes up again.)
	if (Team == EZSRaidTeam::Seal && LoiterKind == 4)
	{
		if (!bIdle || NextGearCheck <= 0.0) { NextGearCheck = Now + FMath::FRandRange(9.0, 32.0); }
		else if (Now >= NextGearCheck && Now >= LoiterFrom)
		{
			NextGearCheck = Now + FMath::FRandRange(30.0, 70.0);
			if (PlayFilm(TEXT("GearCheck"), 1)) { return 0.f; }
		}
	}
	BodyAnim->SetLoiterClip(bIdle && Now >= LoiterFrom ? LoiterSeq.Get() : nullptr, LoiterSeq ? FMath::FRand() * LoiterSeq->GetPlayLength() : 0.f);
	return BodyAnim->IsPlayingOnce() || LoiterKind == 4 ? 0.f : BodyAnim->GetLoiter();
}

// The front end's relaxed holds: where the gun's cheek point sits (cm forward, right and up from the feet) and how
// it is turned (pitch, yaw from the way he faces, roll), per pose. "F:R:U:P:Y:R".
static TAutoConsoleVariable<FString> CVarMenuHold1(TEXT("zs.Menu.HoldEase"), TEXT("22:6:120:-24:-58:-38"),   // (20 Dec: across the body, the right elbow at the side - was 20:14:122:-30:-40:-28, the elbow out)
	TEXT("Front end: the gun at ease (low ready, muzzle down ahead), F:R:U:Pitch:Yaw:Roll from his feet and facing."));
static TAutoConsoleVariable<FString> CVarMenuHoldPort(TEXT("zs.Menu.HoldPort"), TEXT("20:2:126:50:-70:-22"),
	TEXT("Front end: a rifle stood at ease is held at port arms (across the chest, muzzle up past the left shoulder, the right hand low at the small of the stock - the elbow down at the side), F:R:U:Pitch:Yaw:Roll. 20 Dec: the low-ready hold put the right elbow out at the side."));
static TAutoConsoleVariable<FString> CVarMenuHoldHip(TEXT("zs.Menu.HoldHip"), TEXT("24:8:104:-4:-24:-6"),
	TEXT("Front end: a machine gun stood at ease is held at the hip on its sling (muzzle forward and a little down, the left hand on the bipod), F:R:U:Pitch:Yaw:Roll."));
static TAutoConsoleVariable<int32> CVarMenuHoldByClass(TEXT("zs.Menu.HoldByClass"), 1,
	TEXT("Front end: 1 = the standing hold goes by the gun (rifles at port arms - zs.Menu.HoldPort; machine guns at the hip - zs.Menu.HoldHip; the rest at low ready - zs.Menu.HoldEase); 0 = every gun at low ready."));
static TAutoConsoleVariable<FString> CVarMenuHold3(TEXT("zs.Menu.HoldSit"), TEXT("34:2:50:72:0:0"),
	TEXT("Front end: the gun sat on the crate (stood between his knees, muzzle up), F:R:U:Pitch:Yaw:Roll."));
static TAutoConsoleVariable<FString> CVarMenuHold4(TEXT("zs.Menu.HoldKneel"), TEXT("24:10:80:-22:-30:-14"),
	TEXT("Front end: the gun on one knee (across his left thigh, muzzle down ahead), F:R:U:Pitch:Yaw:Roll."));

static TAutoConsoleVariable<FString> CVarSealHoldSit(TEXT("zs.Seal.HoldSit"), TEXT("16:4:78:-34:-38:-12"),
	TEXT("SEAL raid: the gun of a man sitting in the helicopter (across his lap, muzzle down and out), F:R:U:Pitch:Yaw:Roll."));

static TAutoConsoleVariable<FString> CVarSealHoldOut(TEXT("zs.Seal.HoldOut"), TEXT("20:6:4:-30:-34:-12"),
	TEXT("SEAL raid: the gun of a man on his way out of the helicopter (before his chest, muzzle down and out), F:R:U from his breastbone:Pitch:Yaw:Roll."));

static TAutoConsoleVariable<FString> CVarMenuHoldHero(TEXT("zs.Menu.HoldHero"), TEXT("16:15:-8:-36:-58:-14"),
	TEXT("Front end: the operator's portrait: the rifle low across him, stock by the right ribs, muzzle down past the left hip; it goes with his chest as he breathes. F:R:U from his breastbone:Pitch:Yaw:Roll."));

bool AZSRaidSoldier::Rewear(const FString& NewWears)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (BodyIndex != ZSCharacterCatalog::KitBody || !Body) { return false; }
	const ZSSealKit::FKit Kit = NewWears.IsEmpty() ? ZSSealKit::Current(this) : ZSSealKit::Parse(NewWears, ZSSealKit::Issue());
	USkeletalMesh* Top = ZSSealKit::LeaderMesh(Kit);
	if (!Top) { return false; }
	Wears = NewWears;
	if (Body->GetSkeletalMeshAsset() != Top)
	{
		// (Another shirt is another mesh with the same bones: the pose goes on from the same moment.)
		const float At = BodyAnim ? BodyAnim->GetPoseTime() : 0.f;
		Body->SetSkeletalMeshAsset(Top);
		BodyAnim = Cast<UZSPlayerBodyAnimInstance>(Body->GetAnimInstance());
		if (MenuPose > 0) { MenuPhase = At; bMenuPoseOn = false; }
	}
	ZSSealKit::Dress(this, Body, Kit, WornParts);
	return true;
}

void AZSRaidSoldier::Rearm(FName NewGun, const TArray<FName>& Parts)
{
	if (Gun) { Gun->Destroy(); Gun = nullptr; }
	GunId = NewGun;
	GunParts = Parts;
	SpawnGun();
	if (MenuPose > 0) { MenuPhase = BodyAnim ? BodyAnim->GetPoseTime() : 0.f; bMenuPoseOn = false; }
}

void AZSRaidSoldier::SetMenuPose(int32 Pose, float Phase)
{
	MenuPose = Pose;
	MenuPhase = Phase;
	bMenuPoseOn = false;
	bRiding = bRiding || Pose > 0;
	if (Pose <= 0 && BodyAnim && BodyAnim->HasPoseClip())
	{
		// (The clip holds his whole body until it is taken away: without this the men who had ridden in the helicopter went
		// through the raid sat on the air.)
		BodyAnim->SetPoseClip(nullptr);
		BodyAnim->RequestPoseBlend(0.35f);
	}
}

bool AZSRaidSoldier::UpdateMenuPose()
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!BodyAnim || !Gun || !Body)
	{
		return false;
	}
	static const TCHAR* Clips[] = { nullptr,
		TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_AtEase.A_ZS_Menu_AtEase"), TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_AtEaseB.A_ZS_Menu_AtEaseB"),
		TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_Sit.A_ZS_Menu_Sit"), TEXT("/Game/ZS_Imported/Animations/Menu/A_ZS_Menu_Kneel.A_ZS_Menu_Kneel"),
		TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeloSit.A_ZS_Seal_HeloSit"), TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeloOut.A_ZS_Seal_HeloOut"),
		TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeloIn.A_ZS_Seal_HeloIn"), TEXT("/Game/ZS_Imported/Animations/Seal/A_ZS_Seal_HeroA.A_ZS_Seal_HeroA") };
	const int32 P = FMath::Clamp(MenuPose, 1, 8);
	if (!bMenuPoseOn)
	{
		UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Clips[P], nullptr, LOAD_NoWarn | LOAD_Quiet);
		if (!Clip)
		{
			MenuPose = 0;   // (not imported on this PC: the usual hold)
			return false;
		}
		BodyAnim->SetPoseClip(Clip, MenuPhase);
		bMenuPoseOn = true;
	}
	if (P == 5 && bSitUp && BodyAnim->GetPoseTime() > 1.5f && BodyAnim->GetPoseTime() < 3.9f)
	{
		// (The film has him bow over his knees for two seconds: as he looks down in a helicopter, and like a man asleep beside a driver. He sits the same
		// before it and after it, so it is left out.)
		if (UAnimSequence* Clip = LoadObject<UAnimSequence>(nullptr, Clips[P], nullptr, LOAD_NoWarn | LOAD_Quiet)) { BodyAnim->SetPoseClip(Clip, 4.f); BodyAnim->RequestPoseBlend(0.3f); }
	}
	const EZSWeaponClass HoldClass = Gun->Stats.WeaponClass;
	const bool bByClass = CVarMenuHoldByClass.GetValueOnGameThread() != 0 && P <= 2;
	const bool bPort = bByClass && (HoldClass == EZSWeaponClass::Marksman || HoldClass == EZSWeaponClass::AssaultRifle);
	const bool bHip = bByClass && HoldClass == EZSWeaponClass::LMG;
	const FString Spec = (P == 8 ? CVarMenuHoldHero : P >= 6 ? CVarSealHoldOut : P == 5 ? CVarSealHoldSit : P == 3 ? CVarMenuHold3 : P == 4 ? CVarMenuHold4 : bPort ? CVarMenuHoldPort : bHip ? CVarMenuHoldHip : CVarMenuHold1).GetValueOnGameThread();
	TArray<FString> N;
	Spec.Replace(TEXT(","), TEXT(":")).Replace(TEXT("_"), TEXT(":")).ParseIntoArray(N, TEXT(":"));
	float V[6] = { 22.f, 6.f, 120.f, -24.f, -58.f, -38.f };
	for (int32 i = 0; i < 6 && i < N.Num(); ++i) { V[i] = FCString::Atof(*N[i]); }
	const float Yaw = GetActorRotation().Yaw;
	const FRotator Facing(0.f, Yaw, 0.f);
	const float Half = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 96.f * BodyScale;
	// (Climbing out he leaves his own feet behind, as filmed: the gun goes with his chest.)
	const FVector Feet = P >= 6 ? Body->GetBoneLocation(TEXT("spine_03")) : GetActorLocation() - FVector(0.f, 0.f, Half);
	const FVector Anchor = Feet + Facing.RotateVector(FVector(V[0], V[1], V[2]) * BodyScale);
	const FQuat Q = FRotator(V[3], Yaw + V[4], V[5]).Quaternion();
	FTransform WeaponToWorld(Q, Anchor - Q.RotateVector(Gun->TPEyeAnchor));
	// (Standing, he holds each gun as he carries it in the raid.)
	if (P == 8 || P <= 2) { ZSSealHold::Place(Gun, Body, Yaw, WeaponToWorld); }
	Gun->SetActorTransform(WeaponToWorld);
	FZSBodyHandIK IK;
	Gun->FillBodyHandIK(IK, WeaponToWorld, Body->GetComponentTransform(), BodyAnim->GetHandLength(), 0.f);   // (finger along the guard)
	IK.RightAlpha = 1.f;
	IK.LeftAlpha = 1.f;
	BodyAnim->SetHandIK(IK);
	return true;
}

static TAutoConsoleVariable<int32> CVarRaidSealKit(TEXT("zs.Raid.SealKit"), 1,
	TEXT("Raid and the SEAL front end: 1 = Mako, Brick and Doc wear the team's field kit on the modular body (balaclava or head wrap, shemagh, field trousers, pouches, radio); 0 = the survivor bodies they wore before."));

void AZSRaidSoldier::PutOnFieldKit()
{
	// What is in the project: the modular survivor's clothes, recoloured dark and olive, with the bolt-on balaclava
	// and wraps. (Soldier models are on the asset list; this is the nearest to a SEAL the packs can dress.)
	FZSCharacterLook Kit;
	Kit.Body = ZSCharacterCatalog::ModularBody;
	Kit.Legs = TEXT("LEGS_PANTS_3");
	const FString Name = CallSign.ToString();
	if (Name == TEXT("Mako"))
	{
		Kit.Head = TEXT("HEAD_HOOD_BLK"); Kit.Face = TEXT("FACE_SHEMAGH"); Kit.Top = TEXT("TOP_HOODIE_4"); Kit.Belt = TEXT("BELT_POUCHES"); Kit.Kit = TEXT("KIT_RADIO");
	}
	else if (Name == TEXT("Brick"))
	{
		// (Not the sand wrap: against the low sun it reads as a blank pale mask.)
		// (Nor the olive hood: in the sun its crown read cream, a bald mannequin's head - the brightest thing on screen.)
		Kit.Head = TEXT("HEAD_HOOD_BLK"); Kit.Face = TEXT("FACE_WRAP_OLIVE"); Kit.Top = TEXT("TOP_HOODIE_3"); Kit.Belt = TEXT("BELT_PACK_3"); Kit.Kit = TEXT("KIT_FLASHLIGHT");
	}
	else
	{
		// (Not the "night balaclava": the pack draws it as a smooth blue theatre mask.)
		Kit.Head = TEXT("HEAD_HOOD_BLK"); Kit.Face = TEXT("FACE_BANDANA_BLK"); Kit.Top = TEXT("TOP_HOODIE_4"); Kit.Belt = TEXT("BELT_POUCHES"); Kit.Kit = TEXT("KIT_RADIO");
	}
	ZSGearCatalog::ApplyOutfit(GetMesh(), Kit);
	auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
	ZSGearCatalog::ApplyToBody(this, GetMesh(), BoltOn(Kit.Face), BoltOn(Kit.Head), KitParts);
}

static TAutoConsoleVariable<int32> CVarRaidMilitiaKit(TEXT("zs.Raid.MilitiaKit"), 1,
	TEXT("Raid: 1 = the Sarab Network's fighters wear local clothes on the modular body (face wraps, shemaghs, pouch belts); 0 = the survivor bodies (gas masks, hazmat) they wore before. Read as each one spawns."));

void AZSRaidSoldier::PutOnMilitiaKit()
{
	FZSCharacterLook Kit;
	Kit.Body = ZSCharacterCatalog::ModularBody;
	if (bLeader)
	{
		// The Broker: dark, clean, no wrap over his face - the man the team came for has to be known on sight.
		Kit.Top = TEXT("TOP_HOODIE_4"); Kit.Legs = TEXT("LEGS_PANTS_2"); Kit.Head = TEXT("HEAD_HOOD_BLK");
	}
	else
	{
		// Mismatched: each man his own mix (by his name, so the same man looks the same every time).
		const uint32 H = GetTypeHash(GetFName()) * 2654435761u;
		static const TCHAR* Tops[] = { TEXT("TOP_HOODIE_2"), TEXT("TOP_HOODIE_3"), nullptr, TEXT("TOP_HOODIE_3") };
		static const TCHAR* Legs[] = { TEXT("LEGS_PANTS_2"), TEXT("LEGS_PANTS_3") };
		// (No sand wrap: in shadow against the low sun it read as a blank pale egg where the face should be.)
		static const TCHAR* Faces[] = { TEXT("FACE_SHEMAGH"), TEXT("FACE_BANDANA_BLK"), TEXT("FACE_WRAP_OLIVE"), TEXT("FACE_BANDANA_RED"), TEXT("FACE_SHEMAGH"), nullptr };
		static const TCHAR* Heads[] = { TEXT("HEAD_HOOD_BLK"), nullptr, TEXT("HEAD_HOOD_BLK"), nullptr };   // (the olive hood's crown reads cream in the sun)
		static const TCHAR* Belts[] = { TEXT("BELT_POUCHES"), TEXT("BELT_PACK_2"), TEXT("BELT_POUCHES"), TEXT("BELT_PACK_3") };
		auto Pick = [H](const TCHAR* const* From, int32 Num, int32 Salt) { const TCHAR* P = From[((H >> (Salt * 5)) ^ (H >> 13)) % (uint32)Num]; return P ? FName(P) : NAME_None; };
		Kit.Top = Pick(Tops, UE_ARRAY_COUNT(Tops), 0);
		Kit.Legs = Pick(Legs, UE_ARRAY_COUNT(Legs), 1);
		Kit.Face = Pick(Faces, UE_ARRAY_COUNT(Faces), 2);
		Kit.Head = Pick(Heads, UE_ARRAY_COUNT(Heads), 3);
		Kit.Belt = Pick(Belts, UE_ARRAY_COUNT(Belts), 4);
	}
	ZSGearCatalog::ApplyOutfit(GetMesh(), Kit);
	auto BoltOn = [](FName Id) { const ZSGearCatalog::FGear* G = ZSGearCatalog::Find(Id); return G && !G->bModularOnly ? Id : NAME_None; };
	ZSGearCatalog::ApplyToBody(this, GetMesh(), BoltOn(Kit.Face), BoltOn(Kit.Head), KitParts);
}

static TAutoConsoleVariable<float> CVarRaidTheirGunVolume(TEXT("zs.Raid.TheirGunVolume"), 1.25f,
	TEXT("Raid: loudness of every other man's gun - your team's and the enemy's (1 = as before)."));

// ---- Round 5 (soldiers-r5): the motion layer - trained infantry, not game bots -----------------------------------
// (All of it behind zs.Soldier.Motion; the player's body never sees any of it: the soldiers' own inputs to the shared
// body animation are FZSBodyAnimInput::Hunch and Lower, the lean, and the hand targets set here.)

bool AZSRaidSoldier::MotionOn()
{
	return CVarSoldierMotion.GetValueOnGameThread() != 0;
}

int32 AZSRaidSoldier::GaitTier() const
{
	// (The war's tiers by their toughness, ZSWar::ToughnessFor: 1, 1.4, 2, 4.)
	return Toughness >= 3.f ? 4 : (Toughness >= 1.7f ? 3 : (Toughness >= 1.2f ? 2 : 1));
}

void AZSRaidSoldier::StartReload(double Now, double Until)
{
	ReloadStart = Now;
	bReloadKnee = false;
	if (!MotionOn() || CVarSoldierReload.GetValueOnGameThread() == 0 || MenuPose > 0)
	{
		return;
	}
	// In the open and standing still: down on a knee for it (not on the move, not a machine knight). Behind cover the
	// fight code already has him ducked while the reload runs.
	const bool bKnight = CVarSoldierTiers.GetValueOnGameThread() != 0 && GaitTier() >= 4;
	if (State == EZSRaidState::Combat && !bInCover && !bMoving && !bIsCrouched && !bKnight)
	{
		bDucked = true;
		bReloadKnee = true;
		DuckUntil = FMath::Max(DuckUntil, Until + 0.15);
		Crouch();
	}
}

bool AZSRaidSoldier::IsBoundTurn(double Now)
{
	if (BoundGroup < 0)
	{
		// (Your squad: the first and third man against the second. A section: by its pairs - the front pair, the one behind.)
		const int32 InSquad = Raid.IsValid() ? Raid->GetSquad().IndexOfByKey(this) : INDEX_NONE;
		BoundGroup = InSquad != INDEX_NONE ? InSquad % 2 : (FMath::RoundToInt32(FMath::Abs(static_cast<float>(FollowOffset.X)) / 260.f) % 2);
	}
	const double Period = FMath::Clamp(CVarSoldierBound.GetValueOnGameThread(), 1.f, 20.f);
	// (Each section on its own clock, so the street is not all moving at once.)
	const double Offset = Leader.IsValid() ? static_cast<double>(PointerHash(Leader.Get()) % 97u) / 97.0 : 0.0;
	return (static_cast<int64>(FMath::FloorToDouble(Now / Period + Offset)) % 2) == BoundGroup;
}

void AZSRaidSoldier::UpdateMotionInput(FZSBodyAnimInput& In, float Dt)
{
	const FVector V = GetVelocity();
	const float Speed = V.Size2D();
	const double Now = GetWorld()->GetTimeSeconds();
	// The weight: the upper body leans into each change of speed on the body's spring, as the player's does.
	FVector Acc = Dt > KINDA_SMALL_NUMBER ? (V - PrevVelocity) / Dt : FVector::ZeroVector;
	PrevVelocity = V;
	Acc.Z = 0.f;
	In.LocalAccel = GetActorRotation().UnrotateVector(Acc.GetClampedToMaxSize(3000.f));
	// The stop: the path is done and he is braking - the rifle set's stopping steps, matched to the ground he has left.
	// (From the path follower itself, not the think's bookkeeping: that notices the arrival up to 0.2 s late, when the
	// stop is half over.)
	const AAIController* PathAI = Cast<AAIController>(GetController());
	const bool bOnPath = PathAI && PathAI->GetMoveStatus() != EPathFollowingStatus::Idle;
	In.bNoMoveInput = !bOnPath && Now >= StaggerUntil;
	const float Brake = FMath::Max(GetCharacterMovement()->GetMaxBrakingDeceleration(), 200.f);
	In.StopDistance = Speed * Speed / (2.f * Brake);
	// Bent low on the run between covers (a grenadier lower still, a machine knight upright), and a hurt man bent over.
	const int32 Gait = CVarSoldierTiers.GetValueOnGameThread() != 0 ? GaitTier() : 2;
	float Hunch = 0.f, Lower = 0.f;
	if (bRushing && !bIsCrouched)
	{
		// (Parsed again only when the setting changes, not every frame for every running man.)
		static FString LastRush;
		static float H = 13.f, L = 11.f;
		const FString Rush = CVarSoldierRush.GetValueOnGameThread();
		if (Rush != LastRush)
		{
			LastRush = Rush;
			TArray<FString> P;
			Rush.Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(P);
			H = P.Num() > 0 ? FCString::Atof(*P[0]) : 13.f;
			L = P.Num() > 1 ? FCString::Atof(*P[1]) : 11.f;
		}
		const float K = (Gait == 1 ? 1.5f : (Gait == 3 ? 0.7f : (Gait >= 4 ? 0.f : 1.f))) * FMath::Clamp((Speed - 120.f) / 160.f, 0.f, 1.f);
		Hunch = H * K;
		Lower = L * K;
	}
	const float HurtAt = CVarSoldierWounded.GetValueOnGameThread();
	const bool bHurt = HurtAt > 0.f && Health && Health->GetHealth() < Health->MaxHealth * HurtAt && Gait < 4 && IsFit();
	if (bHurt)
	{
		Hunch += 7.f;
		Lower += 2.f;
	}
	if (bIsCrouched && bMatchMoves && MatchesCrouch())
	{
		// (The recorded crouched steps with the gun up are half standing: brought down, so he stays behind what he is behind.)
		Lower += 15.f * AimAlpha * FMath::Clamp((Speed - 30.f) / 60.f, 0.f, 1.f);
	}
	HunchNow = FMath::FInterpTo(HunchNow, Hunch, Dt, 5.f);
	LowerNow = FMath::FInterpTo(LowerNow, Lower, Dt, 5.f);
	In.Hunch = HunchNow;
	In.Lower = LowerNow;
	// Sideways: the weight shifted from foot to foot while he waits; a hurt man favours a leg - he dips off the bad one
	// each stride, and stands off it.
	float Lean = 0.f;
	if (CVarSoldierIdles.GetValueOnGameThread() != 0 && Speed < 20.f && !bIsCrouched && AimAlpha < 0.3f && !bRiding)
	{
		const float Period = 7.f + 3.f * IdleSeed;
		Lean = 1.6f * FMath::Sin(2.f * PI * (static_cast<float>(FMath::Fmod(Now, 1000.0)) / Period + IdleSeed));
	}
	if (bHurt && !bIsCrouched)
	{
		const float Side = IdleSeed > 0.5f ? 1.f : -1.f;
		const float Phase = BodyAnim ? FMath::Frac(BodyAnim->GetStridePhase()) : 0.f;
		Lean += Speed > 40.f ? Side * 4.5f * FMath::Max(0.f, FMath::Sin(2.f * PI * Phase)) : Side * 2.5f;
	}
	LeanNow = FMath::FInterpTo(LeanNow, Lean, Dt, 8.f);
	if (BodyAnim)
	{
		BodyAnim->SetLean(LeanNow);
	}
	// The order signal: when you give your squad an order, its lead man (the first still on his feet) signals it.
	if (CVarSoldierSignals.GetValueOnGameThread() != 0 && Team == EZSRaidTeam::Seal && Raid.IsValid() && Raid->GetSquad().Contains(this))
	{
		const int32 Serial = Raid->GetOrderSerial();
		if (SeenOrderSerial < 0)
		{
			SeenOrderSerial = Serial;   // (not for the order the mission starts with)
		}
		else if (Serial != SeenOrderSerial)
		{
			const AZSRaidSoldier* Lead = nullptr;
			for (const TObjectPtr<AZSRaidSoldier>& M : Raid->GetSquad())
			{
				if (M && M->IsFit()) { Lead = M.Get(); break; }
			}
			// (Mid-burst or reloading, he finishes first - up to 2 s - then signals.)
			if (OrderNoticed < 0.0)
			{
				OrderNoticed = Now;
			}
			const bool bBusy = BurstLeft > 0 || Now < ReloadUntil;
			if (Lead != this || !bBusy || Now - OrderNoticed > 2.0)
			{
				SeenOrderSerial = Serial;
				OrderNoticed = -1.0;
			}
			if (Lead == this && !bBusy)
			{
				SignalStart = Now;
				FVector Slot = GetActorLocation();
				float SlotYaw = 0.f;
				if (Raid->IsSquadPushing())
				{
					SignalKind = 1;   // (a point at where you sent them)
					SignalAt = Raid->GetSquadSlot(this, Slot, SlotYaw) ? Slot : GetActorLocation() + GetActorForwardVector() * 1000.f;
				}
				else if (Raid->IsSquadFollowing())
				{
					SignalKind = 1;   // (on you: a point the way you are going)
					const APawn* One = UGameplayStatics::GetPlayerPawn(this, 0);
					SignalAt = One ? One->GetActorLocation() + One->GetActorForwardVector() * 1500.f : GetActorLocation() + GetActorForwardVector() * 1000.f;
				}
				else
				{
					SignalKind = 2;   // (hold: a raised fist)
				}
				UE_LOG(LogZS, Log, TEXT("Soldier motion: %s signals the order (%s)."), *CallSign.ToString(), SignalKind == 2 ? TEXT("fist") : TEXT("point"));
			}
		}
	}
}

static TAutoConsoleVariable<float> CVarSoldierRunLife(TEXT("zs.Soldier.RunLife"), 1.f,
	TEXT("Round 11: how much the chest and the carried gun answer each stride - the shoulders against the legs, the gun's weight a little behind them (0 = a chest like a board, as before)."));

void AZSRaidSoldier::MotionGunOffset(FVector& Anchor, FQuat& Rot, float Dt)
{
	const double Now = GetWorld()->GetTimeSeconds();
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	const FVector Fwd = Facing.Vector();
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	const float Speed = GetVelocity().Size2D();
	if (bMatchMoves && BodyAnim)
	{
		Anchor += Fwd * BodyAnim->GetMatchHips();   // (round 9: his body brought in over his feet, the gun with it)
	}
	if (const USkeletalMeshComponent* Legs = GetMesh(); Legs && Dt > 0.f)
	{
		// (Which foot is ahead, from the legs themselves, so it is always in step with them. The hands stay where the hold has them: gun and hands swing as one.)
		const float Ahead = static_cast<float>(FVector::DotProduct(Legs->GetBoneLocation(TEXT("foot_l")) - Legs->GetBoneLocation(TEXT("foot_r")), GetVelocity().GetSafeNormal2D()));
		const float Life = CVarSoldierRunLife.GetValueOnGameThread() * FMath::Clamp((Speed - 50.f) / 330.f, 0.f, 1.2f) * (1.f - 0.8f * AimAlpha) * (bIsCrouched ? 0.6f : 1.f);
		RunLife = FMath::FInterpTo(RunLife, Life, Dt, 6.f);
		RunSwing = FMath::FInterpTo(RunSwing, FMath::Clamp(Ahead / 55.f, -1.f, 1.f), Dt, 22.f);
		RunBounce = FMath::FInterpTo(RunBounce, FMath::Abs(FMath::Clamp(Ahead / 55.f, -1.f, 1.f)) - 0.5f, Dt, 14.f);
		if (RunLife > 0.01f)
		{
			Anchor += (Right * (-2.6f * RunSwing) + Fwd * (-1.2f * RunBounce) + FVector::UpVector * (-3.6f * RunBounce)) * RunLife;
			Rot = FQuat(FVector::UpVector, FMath::DegreesToRadians(-7.f * RunSwing * RunLife)) * Rot * FRotator(-4.f * RunBounce * RunLife, 0.f, 3.5f * RunSwing * RunLife).Quaternion();
		}
	}
	// The reload: the gun pulled in to the middle of his chest and canted, the muzzle up a little, while the left hand
	// goes for a fresh magazine (MotionHands).
	if (CVarSoldierReload.GetValueOnGameThread() != 0 && Now < ReloadUntil && ReloadUntil > ReloadStart)
	{
		const float T = FMath::Clamp(static_cast<float>((Now - ReloadStart) / (ReloadUntil - ReloadStart)), 0.f, 1.f);
		const float W = FMath::SmoothStep(0.f, 0.14f, T) * (1.f - FMath::SmoothStep(0.84f, 1.f, T));
		Anchor += (Fwd * -3.f + Right * -7.f + FVector::UpVector * 5.f) * W;
		Rot = Rot * FQuat::Slerp(FQuat::Identity, FRotator(14.f, -12.f, 28.f).Quaternion(), W);
	}
	// The gun check, now and then while he waits: up to the chest, rolled to look at the action, a tug at the bolt.
	const bool bWaiting = CVarSoldierIdles.GetValueOnGameThread() != 0 && AimAlpha < 0.2f && Speed < 20.f && !bRiding
		&& (State == EZSRaidState::Guard || State == EZSRaidState::Follow || State == EZSRaidState::Hold || State == EZSRaidState::Patrol);
	if (bWaiting && DevAim < 0.f && Now >= NextGunCheck && Now - GunCheckStart > 3.0)
	{
		GunCheckStart = Now;
		NextGunCheck = Now + FMath::FRandRange(14.f, 32.f);
	}
	const float GT = static_cast<float>(Now - GunCheckStart) / 2.6f;
	const bool bChecking = DevAim < 0.f && GT >= 0.f && GT < 1.f;
	CheckW = FMath::FInterpTo(CheckW, bChecking && (bWaiting || AimAlpha < 0.3f) ? FMath::Pow(FMath::Sin(PI * FMath::Clamp(GT, 0.f, 1.f)), 0.7f) : 0.f, Dt, 9.f);
	if (CheckW > 0.01f)
	{
		const float Tug = bChecking && GT > 0.45f && GT < 0.7f ? FMath::Sin(PI * (GT - 0.45f) / 0.25f) * 1.6f : 0.f;
		Anchor += (FVector::UpVector * 9.f - Right * 6.f + Fwd * (5.f - Tug)) * CheckW;
		Rot = Rot * FQuat::Slerp(FQuat::Identity, FRotator(10.f, -15.f, -55.f).Quaternion(), CheckW);
	}
	// Blind fire: the gun pushed up over his cover at arm's length, his head still down.
	BlindW = FMath::FInterpTo(BlindW, Now < BlindUntil ? 1.f : 0.f, Dt, 9.f);
	if (BlindW > 0.01f)
	{
		Anchor += (FVector::UpVector * 30.f + Fwd * 14.f) * BlindW;
	}
	// A hand signal: the gun held a little lower in the right hand while the left arm is up.
	const float ST = static_cast<float>(Now - SignalStart) / 1.4f;
	if (SignalKind > 0 && ST >= 0.f && ST < 1.f)
	{
		const float W = FMath::SmoothStep(0.f, 0.18f, ST) * (1.f - FMath::SmoothStep(0.78f, 1.f, ST));
		Anchor += FVector::UpVector * -5.f * W;
	}
}

void AZSRaidSoldier::MotionHands(FZSBodyHandIK& IK, const FTransform& BodyXf)
{
	USkeletalMeshComponent* Body = GetMesh();
	if (!Body || !Gun)
	{
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FRotator Facing(0.f, GetActorRotation().Yaw, 0.f);
	const FVector Fwd = Facing.Vector();
	const FVector Right = FRotationMatrix(Facing).GetUnitAxis(EAxis::Y);
	const FVector Up = FVector::UpVector;
	const FVector OnGun = BodyXf.TransformPosition(IK.Left);   // (where the left hand holds the gun, world)
	FVector To = OnGun;
	float Off = 0.f;   // (0 the hand on the gun .. 1 at To)
	// The reload: the left hand to the magazine, down to the pouch on his belt, back up and in, a push to seat it, and
	// back onto the fore-end. (A Garand's clip, a G41's strippers and the MG 42's belt go in from the top.)
	if (CVarSoldierReload.GetValueOnGameThread() != 0 && Now < ReloadUntil && ReloadUntil > ReloadStart)
	{
		const float T = FMath::Clamp(static_cast<float>((Now - ReloadStart) / (ReloadUntil - ReloadStart)), 0.f, 1.f);
		const FVector RightW = BodyXf.TransformPosition(IK.Right);
		const FVector GunUp = Gun->GetActorQuat().GetUpVector();
		const FString Id = (Gun->ItemId.IsNone() ? GunId : Gun->ItemId).ToString();
		const bool bTop = Id.Contains(TEXT("GARAND")) || Id.Contains(TEXT("G41")) || Id.Contains(TEXT("MG42"));
		const FVector Well = FMath::Lerp(RightW, OnGun, 0.32f) + GunUp * (bTop ? 8.f : -9.f);
		const FVector Hips = Body->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE ? Body->GetBoneLocation(TEXT("pelvis")) : GetActorLocation();
		const FVector Pouch = Hips + Fwd * 15.f - Right * 13.f + Up * 6.f;
		auto S = [T](float A, float B) { return FMath::SmoothStep(A, B, T); };
		if (T < 0.10f) { To = OnGun; }
		else if (T < 0.22f) { To = FMath::Lerp(OnGun, Well, S(0.10f, 0.22f)); }
		else if (T < 0.40f) { To = FMath::Lerp(Well, Pouch, S(0.22f, 0.40f)); }
		else if (T < 0.50f) { To = Pouch; }
		else if (T < 0.66f) { To = FMath::Lerp(Pouch, Well, S(0.50f, 0.66f)); }
		else if (T < 0.76f) { To = Well + GunUp * (bTop ? -3.f : 3.f) * FMath::Sin(PI * (T - 0.66f) / 0.10f); }
		else if (T < 0.88f) { To = FMath::Lerp(Well, OnGun, S(0.76f, 0.88f)); }
		else { To = OnGun; }
		Off = 1.f;
		// (The fingers open off the fore-end and close on it again.)
		IK.LeftWrap.Alpha *= 1.f - S(0.08f, 0.14f) * (1.f - S(0.84f, 0.90f));
	}
	// A hand signal: the left arm out pointing where you sent them, or up in a fist to hold.
	const float ST = static_cast<float>(Now - SignalStart) / 1.4f;
	if (SignalKind > 0 && ST >= 0.f && ST < 1.f)
	{
		const float W = FMath::SmoothStep(0.f, 0.18f, ST) * (1.f - FMath::SmoothStep(0.78f, 1.f, ST));
		const FVector Shoulder = Body->GetBoneIndex(TEXT("upperarm_l")) != INDEX_NONE ? Body->GetBoneLocation(TEXT("upperarm_l")) : GetEyeLocation() - Right * 18.f - Up * 15.f;
		FVector HandAt;
		if (SignalKind == 2)
		{
			HandAt = Shoulder + Up * 30.f - Right * 14.f + Fwd * 8.f;
		}
		else
		{
			FVector Dir = SignalAt - Shoulder;
			Dir.Z = 0.f;
			Dir = Dir.GetSafeNormal();
			if (Dir.IsNearlyZero()) { Dir = Fwd; }
			if (FVector::DotProduct(Dir, Fwd) < 0.25f) { Dir = (Dir + Fwd * 0.9f).GetSafeNormal(); }   // (round his front, not behind him)
			HandAt = Shoulder + Dir * 56.f + Up * 8.f;
		}
		To = FMath::Lerp(Off > 0.f ? To : OnGun, HandAt, W);
		Off = FMath::Max(Off, W);
		IK.LeftWrap.Alpha *= 1.f - W;
	}
	if (Off > 0.f)
	{
		IK.Left = FMath::Lerp(IK.Left, BodyXf.InverseTransformPosition(To), Off);
		IK.LeftAlpha = 1.f;
	}
}

void AZSRaidSoldier::TickSoldierCam(float Dt)
{
	// Dev pictures: a camera on one soldier (zs.Soldier.Cam), run once a frame by whichever soldier ticks first.
	static uint64 Frame = 0;
	if (Frame == GFrameCounter)
	{
		return;
	}
	Frame = GFrameCounter;
	static TWeakObjectPtr<ACameraActor> Cam;
	static TWeakObjectPtr<AZSRaidSoldier> Subject;
	static int32 LastMode = 0;
	static double DownSince = 0.0;
	static FVector CamPos = FVector::ZeroVector;
	static float CamYaw = 0.f;
	static float FeetZ = 0.f;
	const int32 Mode = CVarSoldierCam.GetValueOnGameThread();
	UWorld* World = GetWorld();
	APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
	if (!PC)
	{
		return;
	}
	if (Mode <= 0)
	{
		if (Cam.IsValid())
		{
			if (PC->GetViewTarget() == Cam.Get() && PC->GetPawn())
			{
				PC->SetViewTarget(PC->GetPawn());
			}
			Cam->Destroy();
		}
		Cam = nullptr;
		Subject = nullptr;
		LastMode = 0;
		return;
	}
	const double Now = World->GetTimeSeconds();
	AZSRaidSoldier* S = Subject.Get();
	bool bPick = !S || Mode != LastMode || S->GetWorld() != World;
	if (S && !S->IsFit())
	{
		DownSince = DownSince > 0.0 ? DownSince : Now;
		bPick |= Now - DownSince > 7.0;   // (his fall seen through, then the next man)
	}
	else
	{
		DownSince = 0.0;
	}
	if (bPick && Raid.IsValid())
	{
		const APawn* Me = PC->GetPawn();
		const FVector From = Me ? Me->GetActorLocation() : GetActorLocation();
		AZSRaidSoldier* Best = nullptr;
		float BestD = TNumericLimits<float>::Max();
		for (AZSRaidSoldier* C : Raid->GetSoldiers())
		{
			if (!C || !C->IsFit() || C->IsHidden() || (C->Team != EZSRaidTeam::Hostile && (C->bRiding || C->MenuPose > 0)))
			{
				continue;
			}
			// (Dev, holds-r6: zs.Soldier.CamGun MG42 - only a man holding that gun, for pictures of each gun's hold.)
			if (const FString WantGun = CVarSoldierCamGun.GetValueOnGameThread(); !WantGun.IsEmpty() && (!C->Gun || !C->Gun->ItemId.ToString().EndsWith(WantGun, ESearchCase::IgnoreCase)))
			{
				continue;
			}
			const bool bSquad = Raid->GetSquad().Contains(C);
			bool bOk = false;
			switch (Mode)
			{
			case 1: bOk = C->Team == EZSRaidTeam::Hostile; break;
			case 2: bOk = C->Team == EZSRaidTeam::Seal && !bSquad && C->StartState == EZSRaidState::Follow; break;
			case 3: bOk = bSquad; break;
			case 4: bOk = C->Team == EZSRaidTeam::Hostile && C->GaitTier() >= 4; break;
			case 5: bOk = C->Team == EZSRaidTeam::Hostile && C->bInCover; break;
			case 6: bOk = bSquad && C == Raid->GetSquad().FindByPredicate([](const TObjectPtr<AZSRaidSoldier>& M) { return M && M->IsFit(); })->Get(); break;   // (the lead, who signals your orders)
			default: bOk = true; break;
			}
			if (!bOk)
			{
				continue;
			}
			float D = FVector::DistSquared(C->GetActorLocation(), From);
			if (Mode == 1 && C->State == EZSRaidState::Combat)
			{
				D *= 0.25f;   // (a man in a fight first)
			}
			if (D < BestD)
			{
				BestD = D;
				Best = C;
			}
		}
		Subject = S = Best;
		LastMode = Mode;
		DownSince = 0.0;
		CamPos = FVector::ZeroVector;
		if (S)
		{
			UE_LOG(LogZS, Log, TEXT("Soldier cam %d: on %s (team %d, tier %d, state %d) %.0f m from you."), Mode, *S->CallSign.ToString(), static_cast<int32>(S->Team), S->GaitTier(),
				static_cast<int32>(S->State), FMath::Sqrt(BestD) / 100.f);
		}
	}
	if (!S)
	{
		return;
	}
	// Where to look from: a few metres off his side, at about chest height, swinging round only slowly as he turns (so
	// his own turns show).
	TArray<FString> V;
	CVarSoldierCamView.GetValueOnGameThread().Replace(TEXT(","), TEXT(" ")).Replace(TEXT("_"), TEXT(" ")).ParseIntoArrayWS(V);
	const float Dist = V.Num() > 0 ? FMath::Clamp(FCString::Atof(*V[0]), 100.f, 3000.f) : 380.f;
	const float Height = V.Num() > 1 ? FCString::Atof(*V[1]) : 120.f;
	const float Round = V.Num() > 2 ? FCString::Atof(*V[2]) : 70.f;
	FVector Focus = S->GetActorLocation();
	if (S->IsFit())
	{
		FeetZ = S->GetFeetLocation().Z;
	}
	else if (S->GetMesh() && S->GetMesh()->GetBoneIndex(TEXT("pelvis")) != INDEX_NONE)
	{
		Focus = S->GetMesh()->GetBoneLocation(TEXT("pelvis"));
	}
	// (A clear line to him: the side asked for first, else further round either way, else from higher up - not a lens
	// pulled into a wall, a car or a mate's helmet. Chosen afresh twice a second; the swing between choices is slow.)
	static float SideOff = 0.f;
	static double NextSide = 0.0;
	static float Lift = 0.f;
	const FVector From(Focus.X, Focus.Y, FeetZ + Height);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSSoldierCam), false, S);
	if (APawn* Me = PC->GetPawn()) { Q.AddIgnoredActor(Me); }
	FCollisionObjectQueryParams Solid(ECC_WorldStatic);
	Solid.AddObjectTypesToQuery(ECC_WorldDynamic);
	auto Clear = [&](float Off, float Up) -> float
	{
		const FVector To = From + FVector(0.f, 0.f, Up) + FRotator(0.f, S->GetActorRotation().Yaw + Round + Off, 0.f).Vector() * Dist;
		FHitResult Hit;
		return World->LineTraceSingleByObjectType(Hit, From + FVector(0.f, 0.f, Up * 0.5f), To, Solid, Q) ? Hit.Distance : Dist;
	};
	if (CamPos.IsZero() || Now >= NextSide)
	{
		NextSide = Now + 0.5;
		if (Clear(SideOff, Lift) < Dist * 0.85f)
		{
			static const float Offs[] = { 0.f, -45.f, 45.f, -100.f, 100.f, 150.f, -150.f };
			bool bFound = false;
			for (const float Up : { 0.f, 160.f })
			{
				for (const float O : Offs)
				{
					if (Clear(O, Up) >= Dist * 0.85f)
					{
						SideOff = O;
						Lift = Up;
						bFound = true;
						break;
					}
				}
				if (bFound) { break; }
			}
		}
	}
	const float WantYaw = S->GetActorRotation().Yaw + Round + SideOff;
	CamYaw = CamPos.IsZero() ? WantYaw : FMath::FixedTurn(CamYaw, WantYaw, 40.f * Dt);
	FVector Want = From + FVector(0.f, 0.f, Lift) + FRotator(0.f, CamYaw, 0.f).Vector() * Dist;
	{
		// (Whatever is left in the way: the lens in front of it, never nearer him than a metre and a half.)
		FHitResult Hit;
		if (World->LineTraceSingleByObjectType(Hit, From, Want, Solid, Q) && Hit.Distance > 150.f)
		{
			Want = Hit.ImpactPoint + (From - Want).GetSafeNormal() * 25.f;
		}
		// (And never in the ground, nor down among the rubble scraps, which have no collision to find.)
		Want.Z = FMath::Max(Want.Z, AZSRaidTerrain::HeightAt(Want.X, Want.Y) + 140.f);
	}
	CamPos = CamPos.IsZero() ? Want : FMath::VInterpTo(CamPos, Want, Dt, 3.f);
	const FVector LookAt = S->IsFit() ? FVector(Focus.X, Focus.Y, FeetZ + 105.f * S->BodyScale) : Focus;
	const FRotator Look = (LookAt - CamPos).Rotation();
	if (!Cam.IsValid())
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Cam = World->SpawnActor<ACameraActor>(ACameraActor::StaticClass(), FTransform(Look, CamPos), P);
		if (Cam.IsValid() && Cam->GetCameraComponent())
		{
			Cam->GetCameraComponent()->SetFieldOfView(55.f);
		}
	}
	if (!Cam.IsValid())
	{
		return;
	}
	Cam->SetActorLocationAndRotation(CamPos, Look);
	if (PC->GetViewTarget() != Cam.Get())
	{
		PC->SetViewTarget(Cam.Get());
	}
	// zs.Soldier.Demo: he acts now (pictures of a reload, a hit, a death, a gun check, a signal).
	static int32 LastDemo = 0;
	const int32 Demo = CVarSoldierDemo.GetValueOnGameThread();
	if (Demo != LastDemo)
	{
		LastDemo = Demo;
		if (Demo != 0)
		{
			// (Back to 0 at once, so the same act can be asked for again.)
			CVarSoldierDemo.AsVariable()->Set(TEXT("0"), ECVF_SetByConsole);
			LastDemo = 0;
		}
		if (Demo != 0 && S->IsFit())
		{
			UE_LOG(LogZS, Log, TEXT("Soldier demo %d on %s."), Demo, *S->CallSign.ToString());
			const FVector Dir = (S->GetChestLocation() - CamPos).GetSafeNormal();
			if (Demo == 1)
			{
				S->BurstLeft = 0;
				S->RoundsInMag = S->Gun ? FMath::Max(S->Gun->Stats.MagSize, 5) : 30;
				S->NextBurstTime = Now + 2.8;
				S->ReloadUntil = S->NextBurstTime - 0.3;
				S->StartReload(Now, S->ReloadUntil);
				if (S->BodyAnim)
				{
					S->BodyAnim->PlayAction(UZSPlayerBodyAnimInstance::EAction::Reload, 2.3f);
				}
			}
			else if (Demo == 2 || Demo == 3)
			{
				const float Dmg = Demo == 3 ? (S->Health ? S->Health->GetHealth() + 500.f : 9999.f) : S->MaxHealth * 0.3f;
				FHitResult Hit;
				Hit.Location = Hit.ImpactPoint = S->GetChestLocation();
				Hit.ImpactNormal = Hit.Normal = -Dir;
				Hit.BoneName = TEXT("spine_02");
				FPointDamageEvent Ev(Dmg, Hit, Dir, UDamageType::StaticClass());
				S->TakeDamage(Dmg, Ev, nullptr, S);
			}
			else if (Demo == 4)
			{
				S->GunCheckStart = Now;
			}
			else if (Demo == 5 || Demo == 6)
			{
				S->SignalStart = Now;
				S->SignalKind = Demo == 5 ? 1 : 2;
				S->SignalAt = S->GetActorLocation() + S->GetActorForwardVector() * 1000.f + S->GetActorRightVector() * 400.f;
			}
		}
	}
}
