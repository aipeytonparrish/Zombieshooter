#include "Raid/ZSRaidGunPickup.h"
#include "Player/ZSPlayerCharacter.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Components/BoxComponent.h"
#include "Zombieshooter.h"
#include "HAL/IConsoleManager.h"

AZSRaidGunPickup::AZSRaidGunPickup()
{
	PrimaryActorTick.bCanEverTick = false;
	Reach = CreateDefaultSubobject<UBoxComponent>(TEXT("Reach"));
	SetRootComponent(Reach);
	// (Low over the rifle on the floor: a hip-high box stood in front of doors and caches and took the look.)
	Reach->SetBoxExtent(FVector(40.f, 40.f, 22.f));
	Reach->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Reach->SetCollisionObjectType(ECC_WorldDynamic);
	Reach->SetCollisionResponseToAllChannels(ECR_Ignore);
	Reach->SetCollisionResponseToChannel(ZS_TRACE_INTERACT, ECR_Block);
	Reach->SetCanEverAffectNavigation(false);
	Reach->SetGenerateOverlapEvents(false);
}

void AZSRaidGunPickup::Setup(AZSWeaponBase* InGun, FName InGunId)
{
	Gun = InGun;
	GunId = InGunId;
}

bool AZSRaidGunPickup::PlayerHasIt() const
{
	const APlayerController* PC = GetWorld() ? GetWorld()->GetFirstPlayerController() : nullptr;
	const AZSPlayerCharacter* Me = PC ? Cast<AZSPlayerCharacter>(PC->GetPawn()) : nullptr;
	return Me && Me->GetWeaponComponent() && Me->GetWeaponComponent()->HasWeapon(GunId);
}

FText AZSRaidGunPickup::GetInteractPrompt() const
{
	if (PlayerHasIt())
	{
		return NSLOCTEXT("ZS", "RaidTakeMags", "HOLD: TAKE HIS MAGAZINES");
	}
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(GunId);
	return FText::Format(NSLOCTEXT("ZS", "RaidTakeGun", "HOLD: TAKE {0}"), E ? E->DisplayName.ToUpper() : FText::FromName(GunId));
}

bool AZSRaidGunPickup::CanInteract(const AZSPlayerCharacter* Player) const
{
	// (Round 6: no guns from the battlefield unless zs.Raid.Pickups is turned back on - a pickup made before it was
	// turned off refuses too.)
	static const IConsoleVariable* Pickups = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Raid.Pickups"));
	if (Pickups && Pickups->GetInt() == 0)
	{
		return false;
	}
	const UZSWeaponComponent* Weapons = Player ? Player->GetWeaponComponent() : nullptr;
	return Gun.IsValid() && !Gun->IsHidden() && Weapons && !GunId.IsNone() && !bEmptied && !Weapons->IsReserveFullFor(GunId)
		&& !(Player->GetHealthComponent() && Player->GetHealthComponent()->IsDead());
}

void AZSRaidGunPickup::Interact(AZSPlayerCharacter* Player)
{
	if (!CanInteract(Player))
	{
		return;
	}
	UZSWeaponComponent* Weapons = Player->GetWeaponComponent();
	if (Weapons->HasWeapon(GunId))
	{
		// The same rifle as yours: two of his magazines, and his gun stays where it fell.
		Weapons->AddMagsTo(GunId, 2);
		bEmptied = true;
		UE_LOG(LogZS, Log, TEXT("Raid: Kestrel One takes a fallen fighter's magazines for the %s."), *GunId.ToString());
		Destroy();
		return;
	}
	Weapons->GiveWeapon(GunId, TArray<FName>());
	// (Hidden, not destroyed: the dead man's code still holds the gun, and lets it go with his body.)
	Gun->SetActorHiddenInGame(true);
	UE_LOG(LogZS, Log, TEXT("Raid: Kestrel One takes the %s off a fallen fighter."), *GunId.ToString());
	Destroy();
}
