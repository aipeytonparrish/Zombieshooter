#pragma once

#include "CoreMinimal.h"
#include "Weapons/ZSWeaponBase.h"
#include "ZSWeapon_Collection.generated.h"

/** What a collection gun's part is (import_gun_collection.py classifies them by name). */
enum class EZSGunPartRole : uint8
{
	Receiver, Barrel, Handguard, Rail, Mount, Stock, Grip, Magazine, Optic, Reticle, Ironsight, Suppressor, Brake, Vgrip
};

/**
 * A gun from the owner's big weapon collection (assault rifles, SMGs, marksman rifles; the RD-704's artist), imported part
 * by part by Tools/Import/import_gun_collection.py into /Game/ZS_Imported/Weapons/Collection/<Gun>. The script also writes
 * ZSGunCollectionParts.inl: every part with its role and bounds, from which this class works out the view model - the
 * sight line (the optic's reticle), the muzzle, where the procedural first-person hands grip the gun - so a new gun
 * needs only its handling numbers. Suppressors, muzzle brakes and vertical grips are the attachment-system parts.
 * Falls back to grey boxes of the right sizes if the import hasn't been run.
 */
UCLASS(Abstract)
class ZOMBIESHOOTER_API AZSWeapon_Collection : public AZSWeaponBase
{
	GENERATED_BODY()

public:
	/** The attachments a collection gun takes: suppressor / brake / vertical grip only when it has those parts. */
	static TArray<FName> AttachmentsFor(const TCHAR* Gun);
	/** A part of a collection or 1947 gun as a point in its weapon space (cm): the middle of the part's box (Barrel: the
	 *  muzzle end; Stock: the back of the body; Optic falls back to the iron sight). Gun: the import name ("Garand") or
	 *  the catalog id ("WW_GARAND"). False if the gun or the part is not known. The 1947 gunsmith's callouts. */
	static bool PartPoint(const FString& Gun, EZSGunPartRole Role, FVector& Out);

protected:
	/** Builds Stats (handling + parts + view model) for the gun named as in the import (e.g. "SCARL"). */
	void InitGun(const TCHAR* Gun);
	virtual void BeginPlay() override;
	/** The SEAL raid: what is on its rails and muzzle, from Attachments (ZSSealGunFit.inl). */
	void FitRaidParts();
	/** The gun as the import names it ("SFM4"), on the raid's guns only. */
	const TCHAR* RaidGun = nullptr;
};

UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MP7A2 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MP7A2() { InitGun(TEXT("MP7A2")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_Vector : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_Vector() { InitGun(TEXT("Vector")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_EVO3 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_EVO3() { InitGun(TEXT("EVO3")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MP9 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MP9() { InitGun(TEXT("MP9")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MPX : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MPX() { InitGun(TEXT("MPX")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_M4A1 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_M4A1() { InitGun(TEXT("M4A1")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MK47 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MK47() { InitGun(TEXT("MK47")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SA58 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SA58() { InitGun(TEXT("SA58")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SCARH : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SCARH() { InitGun(TEXT("SCARH")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SCARL : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SCARL() { InitGun(TEXT("SCARL")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_RSASS : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_RSASS() { InitGun(TEXT("RSASS")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SR25 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SR25() { InitGun(TEXT("SR25")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_G28 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_G28() { InitGun(TEXT("G28")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_G28P : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_G28P() { InitGun(TEXT("G28P")); }
};
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MK18 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MK18() { InitGun(TEXT("MK18")); }
};

/** The Modular Guns Bundle's AKS-74: wood furniture, folding stock, iron sights. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_AKS74 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_AKS74() { InitGun(TEXT("AKS74")); }
};

/** The same rifle in a polymer kit on a 60-round drum. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_AKS74T : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_AKS74T() { InitGun(TEXT("AKS74T")); }
};

/** The bundle's A15 carbine on iron sights. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_A15 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_A15() { InitGun(TEXT("A15")); }
};

/** The bundle's T21 bullpup. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_T21 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_T21() { InitGun(TEXT("T21")); }
};

/** The bundle's MS5: the classic 9 mm room-clearer. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MP5 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MP5() { InitGun(TEXT("MP5")); }
};

/** The bundle's UPR: a .45 in polymer. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_UMP45 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_UMP45() { InitGun(TEXT("UMP45")); }
};

// ---- 1947: the owner's Meshy AI guns (one textured body each; Tools/Blender/prep_meshy_gun.py, Tools/Import/import_meshy.py) ----

/** US: the Thompson rebuilt round a blue charge cell. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_Thompson : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_Thompson() { InitGun(TEXT("Thompson")); }
};

/** US: the M1 Garand with a reflex sight and a charged barrel. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_Garand : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_Garand() { InitGun(TEXT("Garand")); }
};

/** US: the Browning Automatic Rifle, charged. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_BAR : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_BAR() { InitGun(TEXT("BAR")); }
};

/** Reich: the MP 40, red cell in the magazine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MP40 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MP40() { InitGun(TEXT("MP40")); }
};

/** Reich: the Gewehr 41 with a red-lit barrel. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_G41 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_G41() { InitGun(TEXT("G41")); }
};

/** Reich: the MG 42 on a drum. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_MG42 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_MG42() { InitGun(TEXT("MG42")); }
};

/** A Gewehr 41 the US took and refitted with a blue sight. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_G41B : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_G41B() { InitGun(TEXT("G41B")); }
};

/** The SEAL raid: the short 5.56 carbine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFCQB : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFCQB() { InitGun(TEXT("SFCQB")); }
};

/** The SEAL raid: Battle Rifle. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFSCAR : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFSCAR() { InitGun(TEXT("SFSCAR")); }
};

/** The SEAL raid: Marksman Rifle. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFDMR : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFDMR() { InitGun(TEXT("SFDMR")); }
};

/** The SEAL raid: Squad Machine Gun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFLMG : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFLMG() { InitGun(TEXT("SFLMG")); }
};

/** The SEAL raid: Breaching Shotgun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFShot : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFShot() { InitGun(TEXT("SFShot")); }
};

/** The SEAL raid: the 14.5-inch carbine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFM4 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFM4() { InitGun(TEXT("SFM4")); }
};

/** The SEAL raid: the piston carbine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SF416 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SF416() { InitGun(TEXT("SF416")); }
};

/** The SEAL raid: the 7.62 machine gun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFMK48 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFMK48() { InitGun(TEXT("SFMK48")); }
};

/** The SEAL raid: the .300 bolt gun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFBolt : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFBolt() { InitGun(TEXT("SFBolt")); }
};

/** The SEAL raid: the little one. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFPDW : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFPDW() { InitGun(TEXT("SFPDW")); }
};

/** The SEAL raid: Kalashnikov. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFAK : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFAK() { InitGun(TEXT("SFAK")); }
};

/** The SEAL raid: Belt-fed PK. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFPKM : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFPKM() { InitGun(TEXT("SFPKM")); }
};

/** The SEAL raid: Dragunov. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFSVD : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFSVD() { InitGun(TEXT("SFSVD")); }
};

/** The SEAL raid: their rocket launcher. Never the player's: the man who carries it fires AZSSealRocket from it. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFRPG : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFRPG() { InitGun(TEXT("SFRPG")); }
};

/** The SEAL raid: the quiet nine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFSMG : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFSMG() { InitGun(TEXT("SFSMG")); }
};

/** The SEAL raid: the quiet carbine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFBLK : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFBLK() { InitGun(TEXT("SFBLK")); }
};

/** The SEAL raid: the long rifle with the carrying handle. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFLong : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFLong() { InitGun(TEXT("SFLong")); }
};

/** The SEAL raid: the 5.56 marksman's rifle. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFSPR : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFSPR() { InitGun(TEXT("SFSPR")); }
};

/** The SEAL raid: the light bolt gun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFEBR : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFEBR() { InitGun(TEXT("SFEBR")); }
};

/** The SEAL raid: the 7.62 carbine. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFAR10 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFAR10() { InitGun(TEXT("SFAR10")); }
};

/** The SEAL raid: the self-loading shotgun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFAuto : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFAuto() { InitGun(TEXT("SFAuto")); }
};

/** The SEAL raid: the .50. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFFifty : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFFifty() { InitGun(TEXT("SFFifty")); }
};

/** The SEAL raid: the old 7.62 machine gun. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFMG60 : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFMG60() { InitGun(TEXT("SFMG60")); }
};

/** The SEAL raid: the short Kalashnikov. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFAKS : public AZSWeapon_Collection
{
	GENERATED_BODY()

public:
	AZSWeapon_SFAKS() { InitGun(TEXT("SFAKS")); }
};
