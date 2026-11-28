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

protected:
	/** Builds Stats (handling + parts + view model) for the gun named as in the import (e.g. "SCARL"). */
	void InitGun(const TCHAR* Gun);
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
