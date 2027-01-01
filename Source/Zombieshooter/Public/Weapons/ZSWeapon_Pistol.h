#pragma once

#include "CoreMinimal.h"
#include "Weapons/ZSWeaponBase.h"
#include "ZSWeapon_Pistol.generated.h"

/**
 * Sidearm. No pistol mesh has been supplied yet (see Docs/AssetRequests.md), so it is built from
 * engine shapes. Swap Stats.Parts for imported meshes when one arrives.
 */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_Pistol : public AZSWeaponBase
{
	GENERATED_BODY()

public:
	AZSWeapon_Pistol();
};

/** The SEAL raid's sidearm (Tools/Seal: one scan cut into slide and frame), on the P9's hands and handling. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFPistol : public AZSWeapon_Pistol
{
	GENERATED_BODY()

public:
	AZSWeapon_SFPistol();

protected:
	virtual void DressRig() override;
	virtual void BeginPlay() override;
	/** The scan it wears, and how that sits on the rig (zs.Seal.Pistol's three numbers, added). */
	const TCHAR* Scan = TEXT("SFPistol");
	FVector Seat = FVector::ZeroVector;
};

/** ...and the small one. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFCompact : public AZSWeapon_SFPistol
{
	GENERATED_BODY()

public:
	AZSWeapon_SFCompact();
};

/** ...the big .45. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFP45 : public AZSWeapon_SFPistol
{
	GENERATED_BODY()

public:
	AZSWeapon_SFP45();
};

/** ...the old one. */
UCLASS()
class ZOMBIESHOOTER_API AZSWeapon_SFP1911 : public AZSWeapon_SFPistol
{
	GENERATED_BODY()

public:
	AZSWeapon_SFP1911();
};
