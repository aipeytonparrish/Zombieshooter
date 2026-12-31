#pragma once

#include "CoreMinimal.h"

class UObject;
class UStaticMeshComponent;
struct FZSSealState;

/**
 * The SEAL armoury: the guns a man can sign out, what bolts onto each of them, and the paint on them. A gun's parts travel
 * in its Attachments list like any other attachment ("OPT_ELCAN", "MUZ_CAN", "FIN_TAN" ...); AZSWeapon_Collection puts them
 * on the rails (ZSSealGunFit.inl). Every part is our own Meshy scan.
 */
namespace ZSSealGuns
{
	enum class EPlace : uint8 { Optic, Muzzle, Under, Rail, Finish, Num };

	struct FGun
	{
		const TCHAR* Id;
		bool bSidearm;
		int32 Price;
		uint8 Tier;
		const TCHAR* Line;
		/** What it takes: a bit per EPlace. A place it does not take is moulded on, or not there. */
		uint8 Takes;
		/** What it has on from the armourer, comma separated. */
		const TCHAR* Issue;
	};

	struct FPart
	{
		const TCHAR* Id;
		EPlace Place;
		const TCHAR* Name;
		const TCHAR* Line;
		int32 Price;
		uint8 Tier;
		/** Finishes: the paint's colour (linear), or a printed pattern (T_ZS_Camo_*) at so many cm a tile. */
		FLinearColor Colour = FLinearColor(0.f, 0.f, 0.f, 0.f);
		const TCHAR* Texture = nullptr;
		/** Finishes: how much of the paint has worn off the edges, 0..1. */
		float Wear = 0.45f;
	};

	ZOMBIESHOOTER_API const TArray<FGun>& Guns();
	ZOMBIESHOOTER_API const FGun* FindGun(FName Id);
	ZOMBIESHOOTER_API const TArray<FPart>& Parts();
	ZOMBIESHOOTER_API const FPart* FindPart(FName Id);
	ZOMBIESHOOTER_API const TCHAR* PlaceName(EPlace P);
	/** The parts this gun takes in this place. */
	ZOMBIESHOOTER_API TArray<const FPart*> PartsFor(FName Gun, EPlace P);

	ZOMBIESHOOTER_API bool OwnsGun(const FZSSealState& St, FName Gun);
	ZOMBIESHOOTER_API bool OwnsPart(const FZSSealState& St, const FPart& P);
	/** What is on this gun in this place now; none = bare (or as made). */
	ZOMBIESHOOTER_API FName On(const FZSSealState* St, FName Gun, EPlace P);
	ZOMBIESHOOTER_API void Put(FZSSealState& St, FName Gun, EPlace P, FName Part);
	/** The gun's Attachments as this man has set it up. */
	ZOMBIESHOOTER_API TArray<FName> Fitted(const UObject* World, FName Gun);
	/** ...with one place tried on as something else. */
	ZOMBIESHOOTER_API TArray<FName> FittedWith(const UObject* World, FName Gun, EPlace P, FName Part);
	ZOMBIESHOOTER_API FName Primary(const UObject* World);
	ZOMBIESHOOTER_API FName Sidearm(const UObject* World);

	/** Paints these (M_ZS_SealGun) meshes in the finish among the attachments, if there is one. */
	ZOMBIESHOOTER_API void Paint(const TArray<TObjectPtr<UStaticMeshComponent>>& Meshes, const TArray<TObjectPtr<UStaticMeshComponent>>& Not, const TArray<FName>& Attachments, UObject* Outer);
}
