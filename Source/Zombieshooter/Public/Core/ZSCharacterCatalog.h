#pragma once

#include "CoreMinimal.h"

class USkeletalMesh;
class UAnimSequence;
class USkinnedMeshComponent;
class USkeletalMeshComponent;
class UZSBodyGlovesComponent;
struct FZSCharacterLook;

/**
 * Character creator content: survivor bodies (Survivors Mega Pack, each on its own skeleton with its own idle / run),
 * first-person arm sets (AAA FPS Gloves 1-11, all on the UE5 Manny skeleton) and a tint palette for the arms.
 * Outfits are never lost on a failed run.
 */
namespace ZSCharacterCatalog
{
	struct FBody
	{
		FText DisplayName;
		const TCHAR* Mesh;
		const TCHAR* Idle;
		const TCHAR* Run;
		/** Arms set used when "match arms" is on. */
		int32 MatchingArms = 0;
		int32 MatchingTint = 0;
		int32 RequiredLevel = 1;
		/** Round 4: worn when Mesh is not on this PC yet (not imported): another body, re-dressed in code (ApplyWarGrade). */
		const TCHAR* Fallback = nullptr;
	};

	/** The modular survivor's index in Bodies() (the default body). */
	constexpr int32 ModularBody = 5;
	/** 1947: the US soldiers by tier (1-4) are Bodies()[WarUSBody + tier - 1]; the Reich's converted heavy is WarReichBody. */
	constexpr int32 WarUSBody = 6;
	constexpr int32 WarReichBody = 10;
	/** The campaign (20 Dec): the one hero everyone plays (the green-jumpsuit commando the gear is fitted to), and the
	 *  Reich's Dread Commander, met only in the last mission. */
	constexpr int32 WarHeroBody = 11;
	constexpr int32 WarLeaderBody = 12;
	/** Round 4 (the owner: "the normal German soldiers... they have skin"): the Reich's men, tiers 1-3, are
	 *  Bodies()[WarReichMenBody + tier - 1] - the Grenadier (a man with a machine forearm), the Converted (half his face
	 *  metal, a red eye) and the Iron Guard (heavy plate). Tier 4, the Machine Knight, is the big cyborg (WarReichBody).
	 *  To swap a tier's model: its row's Mesh in Bodies(). (Added at the end: the saved looks keep their indices.) */
	constexpr int32 WarReichMenBody = 13;
	/** The SEAL raid (Tools/Seal): seven SEALs (assaulter, breacher, recon, corpsman, night, desert, mountain), four
	 *  fighters, the Quartermaster, two villagers, the helicopter's crew. */
	constexpr int32 SealBody = 16;
	constexpr int32 SealBodies = 7;
	constexpr int32 FighterBody = 23;
	constexpr int32 CommanderBody = 27;
	constexpr int32 VillagerBody = 28;
	constexpr int32 AircrewBody = 30;
	/** The elder, the other woman, the shopkeeper (round 6). */
	constexpr int32 VillagerMoreBody = 44;
	constexpr int32 SealBodyEnd = 68;
	/** Round 9: the garrison by the lake, the diver, the soldiers of the hospital, and the people in it. */
	constexpr int32 LakeGuard = 47, LakeHeavy = 48, LakeLeader = 49, LakePatrol = 50, LakeRifleman = 51, LakeTech = 52, DiverBody = 53;
	constexpr int32 HospGuard = 54, HospGunner = 55, HospOfficer = 56, HospRifleman = 57, HospTanker = 58, HospDoctor = 59, HospNurse = 60, HospPatientM = 61, HospPatientF = 62;
	/** The people of that city: a man in a white robe, one in a shirt, a woman in black, one in a green blouse, an old man. */
	constexpr int32 GulfBody = 63, GulfBodies = 5;
	/** Whether anybody in that place (AZSSealMap::SetPlace) wears it: only those are read off the disk. */
	inline bool BelongsIn(int32 Body, int32 Place) { return Body < LakeGuard || (Body <= DiverBody ? Place == 3 : Place == 4); }
	/** The operator put together piece by piece (ZSSealKit): his shirt is the body, the rest are parts on it. */
	constexpr int32 KitBody = 37;
	/** The team as it goes out by default: one camouflage (the player's own outfit is his choice). */
	constexpr int32 MarksmanBody = 31;
	constexpr int32 CorpsmanBody = 32;
	/** Fourteen fighters, in three runs of the list (the last six since round 6). */
	constexpr int32 FighterBodies = 14;
	inline int32 Fighter(int32 K) { K = FMath::Abs(K) % FighterBodies; return K < 4 ? FighterBody + K : K < 8 ? 33 + K - 4 : 38 + K - 8; }
	/** A Reich man's body (tiers 1-3, WarReichMenBody..+2). */
	ZOMBIESHOOTER_API bool IsReichMan(int32 Index);
	/**
	 * Dresses a body that is worn in place of a Reich man not on this PC yet (his row's Fallback: a US soldier) as one of
	 * theirs: field grey, the colour pulled out of the olive (zs.War.ReichGrade), the lights burning red, and for the
	 * Converted a red eye (a part on the owner, tagged ZSReichEye, made on first use). Nothing on any other body, or when
	 * the Reich man's own model is there. Call it after every change of mesh.
	 */
	ZOMBIESHOOTER_API void ApplyWarGrade(USkeletalMeshComponent* Body, int32 Index);
	/** A 1947 soldier's body (the owner's Meshy models): its own hands, no glove meshes over them. */
	ZOMBIESHOOTER_API bool IsWarBody(const USkeletalMeshComponent* Body);

	struct FArms
	{
		FText DisplayName;
		const TCHAR* Mesh;
		int32 RequiredLevel = 1;
	};

	struct FTint
	{
		FText DisplayName;
		FLinearColor Color;   // alpha 0 = keep the material's own colours
		int32 RequiredPrestige = 0;
	};

	ZOMBIESHOOTER_API const TArray<FBody>& Bodies();
	ZOMBIESHOOTER_API const TArray<FArms>& Arms();
	ZOMBIESHOOTER_API const TArray<FTint>& Tints();

	/** Arms set / tint actually used for a look (resolves "match arms"). */
	ZOMBIESHOOTER_API int32 ResolveArms(const FZSCharacterLook& Look);
	ZOMBIESHOOTER_API int32 ResolveTint(const FZSCharacterLook& Look);

	ZOMBIESHOOTER_API USkeletalMesh* LoadBody(int32 Index);
	ZOMBIESHOOTER_API USkeletalMesh* LoadArms(int32 Index);
	/** The gloves of an arms set on their own (no sleeves), for the hands of a third-person body. */
	ZOMBIESHOOTER_API USkeletalMesh* LoadGloves(int32 Index);
	/**
	 * Puts the look's gloves (and their tint) on a body's hands, and hides the body's own hands under them: a second
	 * mesh that copies the body's pose, made on first use and returned (keep it and pass it back in). Call it after
	 * every change of the body's mesh. zs.BodyGloves 0 takes them off.
	 */
	ZOMBIESHOOTER_API UZSBodyGlovesComponent* ApplyBodyGloves(USkeletalMeshComponent* Body, UZSBodyGlovesComponent* Gloves, const FZSCharacterLook& Look);
	ZOMBIESHOOTER_API UAnimSequence* LoadIdle(int32 Body);
	ZOMBIESHOOTER_API UAnimSequence* LoadRun(int32 Body);

	/** Applies the tint to every material slot of an arms mesh component ("Tint A" on the gloves' materials). */
	ZOMBIESHOOTER_API void ApplyTint(USkinnedMeshComponent* Comp, int32 Tint);
}
