#include "Player/ZSPlayerController.h"
#include "Framework/Application/SlateApplication.h"
#include "GenericPlatform/GenericPlatformInputDeviceMapper.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealMenus.h"
#include "Zombies/ZSPackSubsystem.h"
#include "Core/ZSValuableCatalog.h"
#include "Dev/ZSIconStudio.h"
#include "GameFramework/HUD.h"
#include "Player/ZSCoverComponent.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Input/ZSInputSet.h"
#include "AudioMixerBlueprintLibrary.h"
#include "Misc/App.h"
#include "Core/ZSGameUserSettings.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Weapons/ZSWeaponBase.h"
#include "Player/ZSPlayerCharacter.h"
#include "Animation/ZSPlayerBodyAnimInstance.h"
#include "Misc/CommandLine.h"
#include "TimerManager.h"
#include "Containers/Ticker.h"
#include "HAL/IConsoleManager.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "Zombies/ZSZombieBase.h"
#include "Player/ZSCameraComponent.h"
#include "Bunker/ZSFrontEndGameMode.h"
#include "Bunker/ZSStation.h"
#include "Camera/CameraComponent.h"
#include "Movement/ZSMovementComponent.h"
#include "World/ZSWallBuy.h"
#include "World/ZSMysteryBox.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "GameFramework/DamageType.h"
#include "Rounds/ZSGameMode_Survival.h"
#include "Rounds/ZSGameMode_Expedition.h"
#include "World/ZSExfilTower.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "UI/ZSHUD.h"
#include "World/ZSLootCrate.h"
#include "World/ZSLootHouse.h"
#include "World/ZSLootItem.h"
#include "World/ZSFireSpot.h"
#include "EngineUtils.h"
#include "Bunker/ZSBunkerGameMode.h"
#include "Rounds/ZSRoundManagerComponent.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Rounds/ZSGameState_Survival.h"
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"
#include "Bunker/ZSBunkerMenus.h"
#include "Engine/DamageEvents.h"
#include "Rounds/ZSRunTaskComponent.h"
#include "Combat/ZSHealthComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "PhysicsEngine/BodyInstance.h"
#include "NavigationSystem.h"
#include "NavigationPath.h"
#include "World/ZSSpawnPoint.h"
#include "World/ZSBarricade.h"
#include "PhysicsEngine/PhysicsAsset.h"
#include "PhysicsEngine/SkeletalBodySetup.h"
#include "World/ZSCityLife.h"
#include "Zombieshooter.h"
#include "World/ZSBuyDoor.h"
#include "World/ZSBarricade.h"
#include "World/ZSMachines.h"
#include "Weapons/ZSWeaponTypes.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Raid/ZSGameMode_Raid.h"
#include "War/ZSGameMode_War.h"
#include "War/ZSWar.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "UnrealClient.h"

AZSPlayerController::AZSPlayerController()
{
}

UZSInputSet* AZSPlayerController::GetInputSet()
{
	if (!InputSet)
	{
		InputSet = NewObject<UZSInputSet>(this, TEXT("ZSInputSet"));
		InputSet->Build();
	}
	return InputSet;
}

bool AZSPlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (KeyAsked && Params.Event == IE_Pressed)
	{
		// (A key that will not do is let go by, and he is still asked.)
		const bool bNever = Params.Key == EKeys::Escape || Params.Key == EKeys::Gamepad_FaceButton_Right || Params.Key == EKeys::Gamepad_Special_Right;
		if (bNever || UZSInputSet::MayUse(Params.Key))
		{
			const TFunction<void(const FKey&)> Then = MoveTemp(KeyAsked);
			KeyAsked = nullptr;
			Then(bNever ? EKeys::Invalid : Params.Key);
		}
		return true;
	}
	return Super::InputKey(Params);
}

void AZSPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	if (!IsLocalPlayerController())
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
	{
		Subsystem->AddMappingContext(GetInputSet()->GameplayContext, 0);
	}
	if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
	{
		const UZSInputSet* Set = GetInputSet();
		EIC->BindAction(Set->Pause, ETriggerEvent::Started, this, &ThisClass::Input_Pause);
		EIC->BindAction(Set->MapToggle, ETriggerEvent::Started, this, &ThisClass::Input_MapToggle);
		EIC->BindAction(Set->Flashlight, ETriggerEvent::Triggered, this, &ThisClass::Input_Flashlight);
		EIC->BindAction(Set->NightVision, ETriggerEvent::Triggered, this, &ThisClass::Input_NightVision);
		EIC->BindAction(Set->MenuConfirm, ETriggerEvent::Started, this, &ThisClass::Input_MenuConfirm);
		EIC->BindAction(Set->MenuBack, ETriggerEvent::Started, this, &ThisClass::Input_MenuBack);
		EIC->BindAction(Set->MenuUp, ETriggerEvent::Started, this, &ThisClass::Input_MenuUp);
		EIC->BindAction(Set->MenuDown, ETriggerEvent::Started, this, &ThisClass::Input_MenuDown);
		EIC->BindAction(Set->MenuLeft, ETriggerEvent::Started, this, &ThisClass::Input_MenuLeft);
		EIC->BindAction(Set->MenuRight, ETriggerEvent::Started, this, &ThisClass::Input_MenuRight);
		EIC->BindAction(Set->LookMouse, ETriggerEvent::Triggered, this, &ThisClass::Input_MenuLookMouse);
		EIC->BindAction(Set->LookGamepad, ETriggerEvent::Triggered, this, &ThisClass::Input_MenuLookGamepad);
	}
	else
	{
		UE_LOG(LogZS, Warning, TEXT("Enhanced Input subsystem missing - is the EnhancedInput plugin enabled?"));
	}
}

void AZSPlayerController::SaveSettings()
{
	UZSGameUserSettings::Get()->SaveSettings();
}

void AZSPlayerController::ZSFov(float NewFOV)
{
	UZSGameUserSettings::Get()->SetFieldOfView(NewFOV);
	SaveSettings();
}

void AZSPlayerController::ZSSens(float GamepadSensitivity, float MouseSensitivity)
{
	UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	Settings->SetGamepadLookSensitivity(GamepadSensitivity);
	Settings->SetMouseSensitivity(MouseSensitivity);
	SaveSettings();
}

void AZSPlayerController::ZSDeadZone(float LookDeadZone, float MoveDeadZone, float OuterDeadZone)
{
	UZSGameUserSettings::Get()->SetGamepadDeadZones(LookDeadZone, MoveDeadZone, OuterDeadZone);
	SaveSettings();
}

void AZSPlayerController::ZSCurve(float Exponent)
{
	UZSGameUserSettings::Get()->SetGamepadResponseExponent(Exponent);
	SaveSettings();
}

void AZSPlayerController::ZSReduceFlashes(bool bEnabled)
{
	UZSGameUserSettings::Get()->bReduceFlashes = bEnabled;
	SaveSettings();
}

void AZSPlayerController::ZSHeadBob(bool bEnabled)
{
	UZSGameUserSettings::Get()->bHeadBob = bEnabled;
	SaveSettings();
}

void AZSPlayerController::ZSInvertY(bool bInvert)
{
	UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	Settings->bInvertGamepadY = bInvert;
	Settings->bInvertMouseY = bInvert;
	SaveSettings();
}

void AZSPlayerController::ZSToggleSprint(bool bToggle)
{
	UZSGameUserSettings::Get()->bToggleSprintGamepad = bToggle;
	SaveSettings();
}

void AZSPlayerController::ZSToggleCrouch(bool bToggle)
{
	UZSGameUserSettings::Get()->bToggleCrouch = bToggle;
	SaveSettings();
}

void AZSPlayerController::ZSMoveDebug()
{
	ToggleMovementDebug();
}

void AZSPlayerController::PlayerTick(float DeltaTime)
{
	Super::PlayerTick(DeltaTime);
	UpdateMenuMouse();
	UpdateMenuFocus();   // here, not in the HUD's draw pass: a focus callback can spawn and destroy the preview actors
}

void AZSPlayerController::ZSKeys(const FString& Keys)
{
	for (const TCHAR K : Keys)
	{
		const FInputActionValue V;
		switch (K)
		{
		case 'D': Input_MenuDown(V); break;
		case 'U': Input_MenuUp(V); break;
		case 'L': Input_MenuLeft(V); break;
		case 'R': Input_MenuRight(V); break;
		case 'C': Input_MenuConfirm(V); break;
		case 'B': Input_MenuBack(V); break;
		case 'W': case 'E':
		{
			// (The wheel one notch down, and the Escape key itself: as the window sends them.)
			const FKey Key = K == 'W' ? EKeys::MouseScrollDown : EKeys::Escape;
			InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
			InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
			break;
		}
		default: break;
		}
	}
}

void AZSPlayerController::UpdateMenuMouse()
{
	// The SEAL menus take a mouse: the row under it is the highlight, a click presses it, the right button goes back, the wheel
	// runs through the rows, and a drag over the scene turns the man (the look input does that while a button is held).
	AZSHUD* Hud = Cast<AZSHUD>(GetHUD());
	const bool bWant = MenuStack.Num() > 0 && Hud && !Hud->IsDeploying() && IsLocalController();
	if (bWant != bMenuMouse)
	{
		bMenuMouse = bWant;
		if (bWant) { FInputModeGameAndUI M; M.SetHideCursorDuringCapture(false); M.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock); SetInputMode(M); }
		else { SetInputMode(FInputModeGameOnly()); }
		bShowMouseCursor = false;
		MenuMouseAt = FVector2D(-1.f, -1.f);
	}
	if (!bWant) { return; }
	// (Round 10: the wheel before anything else. Each notch hides the cursor, and behind the lines that give up without one it
	// turned one row and then did nothing until the mouse was moved.)
	if (WasInputKeyJustPressed(EKeys::MouseScrollDown)) { MoveMenuSelection(0, 1); }
	else if (WasInputKeyJustPressed(EKeys::MouseScrollUp)) { MoveMenuSelection(0, -1); }
	float X = 0.f, Y = 0.f;
	if (!GetMousePosition(X, Y)) { return; }
	const FVector2D At(X, Y);
	if (MenuMouseAt.X < 0.f) { MenuMouseAt = At; }
	const bool bLeft = WasInputKeyJustPressed(EKeys::LeftMouseButton), bRight = WasInputKeyJustPressed(EKeys::RightMouseButton);
	if (!bShowMouseCursor && (FVector2D::Distance(At, MenuMouseAt) > 6.f || bLeft)) { bShowMouseCursor = true; MenuMouseAt = At + FVector2D(9.f, 9.f); }
	if (!bShowMouseCursor) { return; }
	FZSMenuPage& P = MenuStack.Last();
	const int32 On = Hud->MenuItemAt(At);
	if (FVector2D::Distance(At, MenuMouseAt) > 1.5f)
	{
		MenuMouseAt = At;
		if (P.Items.IsValidIndex(On) && On != P.Index && !IsInputKeyDown(EKeys::LeftMouseButton))
		{
			P.Index = On;
			PlayMenuSound(EMenuSound::Move);
			ForgetConfirms();
		}
	}
	if (bRight) { Input_MenuBack(FInputActionValue(true)); }
	else if (bLeft && P.Items.IsValidIndex(On)) { P.Index = On; Input_MenuConfirm(FInputActionValue(true)); }
}

void AZSPlayerController::UpdateMenuFocus()
{
	if (MenuStack.Num() == 0)
	{
		LastFocusKey.Reset();
		return;
	}
	const FZSMenuPage& P = MenuStack.Last();
	const FString PageKey = FString::Printf(TEXT("%d|%u|%s|"), MenuStack.Num(), MenuGeneration, *P.Title.ToString());
	const FString Key = PageKey + FString::FromInt(P.Index);
	if (Key == LastFocusKey)
	{
		PendingFocusKey.Reset();
		return;
	}
	// A new page previews at once; moving along a list waits until the highlight rests for 0.12 s, so holding the stick
	// down doesn't rebuild the preview gun on every row.
	const double Now = FPlatformTime::Seconds();
	if (Key != PendingFocusKey)
	{
		PendingFocusKey = Key;
		PendingFocusSince = Now;
	}
	if (LastFocusKey.StartsWith(PageKey) && Now - PendingFocusSince < 0.12)
	{
		return;
	}
	LastFocusKey = Key;
	PendingFocusKey.Reset();
	if (P.Items.IsValidIndex(P.Index) && P.Items[P.Index].OnFocus)
	{
		const TFunction<void()> Focus = P.Items[P.Index].OnFocus;   // a copy: it may rebuild the page
		Focus();
	}
}

void AZSPlayerController::Input_Flashlight(const FInputActionValue& Value)
{
	if (AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn()); Char && !IsMenuOpen())
	{
		Char->ToggleFlashlight();
	}
}

void AZSPlayerController::Input_NightVision(const FInputActionValue& Value)
{
	if (IsMenuOpen() || !GetPawn() || !AZSRaidTerrain::IsSealNight()) { return; }
	AZSRaidTerrain::SetNightVision(!AZSRaidTerrain::IsNightVision());
	if (USoundBase* Click = LoadObject<USoundBase>(nullptr, TEXT("/Game/ZS/Audio/UI/ZS_UI_Move.ZS_UI_Move"), nullptr, LOAD_NoWarn | LOAD_Quiet))
	{
		UGameplayStatics::PlaySound2D(this, Click, 0.8f, AZSRaidTerrain::IsNightVision() ? 1.5f : 0.75f);
	}
}

void AZSPlayerController::Input_MapToggle(const FInputActionValue& Value)
{
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	if (IsMenuOpen() || !GS || GS->bShowResults || GS->Phase == EZSRoundPhase::GameOver || !Char
		|| (Char->GetHealthComponent() && Char->GetHealthComponent()->IsDead()))
	{
		return;
	}
	if (AZSHUD* HUD = GetHUD<AZSHUD>(); HUD && GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>())
	{
		HUD->ToggleFullMap();
	}
}

void AZSPlayerController::ZSHorde()
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>(); GM && GM->GetRoundManager())
	{
		GM->GetRoundManager()->ForceHorde();
		UE_LOG(LogZS, Log, TEXT("Dev: horde forced"));
	}
}

void AZSPlayerController::ZSBlackout()
{
#if UE_BUILD_SHIPPING
	return;
#endif
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>(); GM && GM->GetRoundManager())
	{
		GM->GetRoundManager()->ForceBlackout();
		UE_LOG(LogZS, Log, TEXT("Dev: blackout forced"));
	}
}

void AZSPlayerController::ZSSearchCrate()
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	for (const TWeakObjectPtr<AZSLootCrate>& W : AZSLootCrate::GetAll())
	{
		AZSLootCrate* C = W.Get();
		if (Char && C && C->CanInteract(Char) && FVector::Dist(C->GetActorLocation(), Char->GetActorLocation()) < 320.f)
		{
			C->Interact(Char);
			UE_LOG(LogZS, Log, TEXT("SearchCrate: searching %s"), *C->GetKindName().ToString());
			return;
		}
	}
	UE_LOG(LogZS, Log, TEXT("SearchCrate: none in reach"));
}

void AZSPlayerController::ZSMap()
{
	Input_MapToggle(FInputActionValue());
}

void AZSPlayerController::ZSEquip(int32 Index)
{
	if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		if (UZSWeaponComponent* Weapons = Char->GetWeaponComponent())
		{
			Weapons->RequestSwitchWeapon();   // two slots: switching is the same as picking the other
		}
	}
}

void AZSPlayerController::ZSGiveAmmo()
{
	if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		if (UZSWeaponComponent* Weapons = Char->GetWeaponComponent())
		{
			Weapons->RefillAllAmmo();
		}
	}
}

void AZSPlayerController::ZSAimAssist(float Strength)
{
	UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
	Settings->AimAssistStrength = FMath::Clamp(Strength, 0.f, 1.5f);
	Settings->bAimAssist = Strength > 0.f;
	SaveSettings();
}

void AZSPlayerController::ZSDamageNumbers(bool bEnabled)
{
	UZSGameUserSettings::Get()->bShowDamageNumbers = bEnabled;
	SaveSettings();
}

void AZSPlayerController::ZSRange()
{
	if (APawn* P = GetPawn())
	{
		P->TeleportTo(FVector(-250.f, 5650.f, 100.f), FRotator::ZeroRotator);
		SetControlRotation(FRotator::ZeroRotator);
	}
}

void AZSPlayerController::BeginPlay()
{
	Super::BeginPlay();
	StartAutoShotIfRequested();
	// (The pad's A. CommonUI's pad cursor turned every press of it into a left mouse click and kept the press: in the raid A fired the
	// gun and never jumped. The owner, 31 December. This game's menus listen for A themselves, so the click is not wanted anywhere.)
	if (IConsoleVariable* Click = IConsoleManager::Get().FindConsoleVariable(TEXT("CommonUI.ShouldVirtualAcceptSimulateMouseButton"))) { Click->Set(0, ECVF_SetByCode); }
	if (IsLocalController()) { UZSGameUserSettings::Get()->ApplySound(this); }
	// (Another window in front, or the controller gone: one life, and the fight went on without him. The pause menu comes up by itself. Round 10.)
	if (IsLocalController() && !GIsEditor)
	{
		if (FSlateApplication::IsInitialized())
		{
			FSlateApplication::Get().OnApplicationActivationStateChanged().AddWeakLambda(this, [this](const bool bActive) { if (!bActive) { PauseWhileAway(TEXT("another window is in front"), false); } });
		}
		IPlatformInputDeviceMapper::Get().GetOnInputDeviceConnectionChange().AddWeakLambda(this, [this](EInputDeviceConnectionState Now, FPlatformUserId, FInputDeviceId)
		{
			if (Now == EInputDeviceConnectionState::Disconnected && AZSHUD::PadInHand(this)) { PauseWhileAway(TEXT("the controller is gone"), false); }
		});
	}

	// Once per launch: a full-screen game must actually run at the monitor's native size (a saved windowed size made
	// full screen blurry). Launches that ask for a size or a window (-ResX / -windowed) are left alone.
	static bool bResolutionChecked = false;
	if (!bResolutionChecked && IsLocalController() && !GIsEditor)
	{
		bResolutionChecked = true;
		const TCHAR* Cmd = FCommandLine::Get();
		int32 Dummy = 0;
		if (!FParse::Param(Cmd, TEXT("windowed")) && !FParse::Value(Cmd, TEXT("ResX="), Dummy))
		{
			UZSGameUserSettings* Settings = UZSGameUserSettings::Get();
			const FIntPoint Desktop = Settings->GetDesktopResolution();
			if (Settings->GetFullscreenMode() != EWindowMode::Windowed && Desktop.X > 0 && Settings->GetScreenResolution() != Desktop)
			{
				Settings->SetScreenResolution(Desktop);
				Settings->ApplyResolutionSettings(false);
			}
		}
	}
}

// Dev harness so visuals can be checked without a person at the keyboard:
//   -ZSAutoShot=3      take a screenshot 3 s after spawning, then quit
//   -ZSAutoRange       teleport to the shooting range first
//   -ZSAutoADS         hold aim-down-sights        -ZSAutoFire   hold the trigger
//   -ZSAutoWeapon=1    switch to weapon slot 1     -ZSAutoPitch=-10 / -ZSAutoYaw=20  look offset

#if !UE_BUILD_SHIPPING
namespace
{
	/** Dev aim bot: a severed (hidden) bone's transform is junk, so aim at its nearest visible parent. */
	FName VisibleAimBone(USkeletalMeshComponent* M, FName Bone)
	{
		while (!Bone.IsNone() && M->IsBoneHiddenByName(Bone))
		{
			Bone = M->GetParentBone(Bone);
		}
		return Bone.IsNone() ? FName(TEXT("pelvis")) : Bone;
	}
}
#endif

#if !UE_BUILD_SHIPPING
namespace
{
	// A test's console line: a screenshot ("shot") is skipped while the game window is minimised - its back buffer is then
	// 8 x 8, and the engine's copy of a full-size picture out of it asserts and takes the game down (a test run, 20 Dec).
	void RunTestLine(APlayerController* PC, const FString& Line)
	{
		const FString L = Line.Replace(TEXT("+"), TEXT(" ")).TrimStartAndEnd();
		if (L.Equals(TEXT("shot"), ESearchCase::IgnoreCase) || L.StartsWith(TEXT("HighResShot"), ESearchCase::IgnoreCase))
		{
			const FViewport* VP = GEngine && GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
			if (!VP || VP->GetSizeXY().X < 64 || VP->GetSizeXY().Y < 64)
			{
				UE_LOG(LogZS, Warning, TEXT("Test shot skipped: the game window is minimised (%d x %d)."), VP ? VP->GetSizeXY().X : 0, VP ? VP->GetSizeXY().Y : 0);
				return;
			}
		}
		PC->ConsoleCommand(L);
	}
}
#endif

void AZSPlayerController::StartAutoShotIfRequested()
{
#if !UE_BUILD_SHIPPING
	float Delay = 0.f;
	if (!IsLocalPlayerController() || !FParse::Value(FCommandLine::Get(), TEXT("ZSAutoShot="), Delay))
	{
		return;
	}
	const TCHAR* Cmd = FCommandLine::Get();
	const bool bRange = FParse::Param(Cmd, TEXT("ZSAutoRange")) && !FParse::Param(Cmd, TEXT("ZSAutoNoRange"));
	const bool bADS = FParse::Param(Cmd, TEXT("ZSAutoADS"));
	const bool bFire = FParse::Param(Cmd, TEXT("ZSAutoFire"));
	if (FParse::Param(Cmd, TEXT("ZSAutoArmsDebug")))
	{
		if (IConsoleVariable* Var = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.ArmsDebug")))
		{
			Var->Set(FParse::Param(FCommandLine::Get(), TEXT("ZSAutoArmsTest")) ? 2 : 1);
		}
	}
	int32 WeaponSlot = 0;
	FParse::Value(Cmd, TEXT("ZSAutoWeapon="), WeaponSlot);
	float Pitch = 0.f, Yaw = 0.f;
	FParse::Value(Cmd, TEXT("ZSAutoPitch="), Pitch);
	FParse::Value(Cmd, TEXT("ZSAutoYaw="), Yaw);
	int32 AutoZombies = 0, AutoZombieType = 2;
	FParse::Value(Cmd, TEXT("ZSAutoZombies="), AutoZombies);
	FParse::Value(Cmd, TEXT("ZSAutoZombieType="), AutoZombieType);
	const bool bGod = FParse::Param(Cmd, TEXT("ZSAutoGod"));
	const bool bBursts = FParse::Param(Cmd, TEXT("ZSAutoBursts"));
	if (FParse::Param(Cmd, TEXT("ZSAutoKillAll")))
	{
		FTimerHandle KillTimer;
		GetWorldTimerManager().SetTimer(KillTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { ZSKillZombies(); }), 2.f, true, 2.f);
	}
	// -ZSAutoExec=ZSRunCash+400|ZSUseDoors -ZSAutoExecAt=12: console commands at a given time ('+' for spaces).
	// A second timed batch (-ZSAutoExec2= / -ZSAutoExec2At=): e.g. set a scene up with the first, act on it later.
	FString Exec2Str;
	if (FParse::Value(Cmd, TEXT("ZSAutoExec2="), Exec2Str, false))
	{
		float Exec2At = 6.f;
		FParse::Value(Cmd, TEXT("ZSAutoExec2At="), Exec2At);
		FTimerHandle Exec2Timer;
		GetWorldTimerManager().SetTimer(Exec2Timer, FTimerDelegate::CreateWeakLambda(this, [this, Exec2Str]()
		{
			TArray<FString> Lines;
			Exec2Str.ParseIntoArray(Lines, TEXT("|"));
			for (const FString& L : Lines) { RunTestLine(this, L); }
		}), FMath::Max(0.1f, Exec2At), false);
	}
	// -ZSAutoSteps=A|B,C|D -ZSAutoStepsAt=6 -ZSAutoStepsEvery=1.5: one step every SeqStep seconds ('|' between steps, ','
	// between commands of a step, '+' for spaces) - e.g. walk every menu page with a screenshot of each in one launch.
	FString SeqStr;
	if (FParse::Value(Cmd, TEXT("ZSAutoSteps="), SeqStr, false))
	{
		float SeqAt = 6.f, SeqStep = 1.5f;
		FParse::Value(Cmd, TEXT("ZSAutoStepsAt="), SeqAt);
		FParse::Value(Cmd, TEXT("ZSAutoStepsEvery="), SeqStep);
		TArray<FString> Steps;
		SeqStr.ParseIntoArray(Steps, TEXT("|"));
		// (From the menu into a mission the steps begin again with the new level. Played out a second time, the menu's own left the test player
		// standing in the street for a minute before he woke up: here they are over and done with.)
		if (const int32 LastPick = Steps.FindLastByPredicate([](const FString& T) { return T.StartsWith(TEXT("ZSMenuPick")); }); LastPick != INDEX_NONE && !FString(GetWorld()->URL.GetOption(TEXT("game="), TEXT(""))).StartsWith(TEXT("FrontEnd")))
		{
			const bool bQuit = Steps[0].Contains(TEXT("quitwhenover"));
			Steps.RemoveAt(0, LastPick + 1);
			if (bQuit) { Steps.Insert(TEXT("ZSRaid quitwhenover"), 0); }
			SeqAt = 1.f;
		}
		for (int32 i = 0; i < Steps.Num(); ++i)
		{
			FTimerHandle StepTimer;
			GetWorldTimerManager().SetTimer(StepTimer, FTimerDelegate::CreateWeakLambda(this, [this, Step = Steps[i]]()
			{
				TArray<FString> Lines;
				Step.ParseIntoArray(Lines, TEXT(","));
				for (const FString& L : Lines) { RunTestLine(this, L); }
			}), FMath::Max(0.1f, SeqAt + i * FMath::Max(0.03f, SeqStep)), false);
		}
	}
	FString ExecStr;
	if (FParse::Value(Cmd, TEXT("ZSAutoExec="), ExecStr, false))
	{
		float ExecAt = 3.f;
		FParse::Value(Cmd, TEXT("ZSAutoExecAt="), ExecAt);
		FTimerHandle ExecTimer;
		GetWorldTimerManager().SetTimer(ExecTimer, FTimerDelegate::CreateWeakLambda(this, [this, ExecStr]()
		{
			TArray<FString> Lines;
			ExecStr.ParseIntoArray(Lines, TEXT("|"));
			for (const FString& L : Lines) { RunTestLine(this, L); }   // '+' = space
		}), FMath::Max(0.1f, ExecAt), false);
	}
	FString TeleportStr;
	if (FParse::Value(Cmd, TEXT("ZSAutoTeleport="), TeleportStr, false))
	{
		TArray<FString> Parts;
		TeleportStr.ParseIntoArray(Parts, TEXT(","));
		if (Parts.Num() >= 3)
		{
			const FVector Where(FCString::Atof(*Parts[0]), FCString::Atof(*Parts[1]), FCString::Atof(*Parts[2]));
			// Optional 4th value: face that yaw (and look slightly down).
			const float FaceYaw = Parts.Num() >= 4 ? FCString::Atof(*Parts[3]) : TNumericLimits<float>::Max();
			float TeleportAt = 0.7f;   // -ZSAutoTeleportAt=6 waits until the player has stood on the ground
			FParse::Value(Cmd, TEXT("ZSAutoTeleportAt="), TeleportAt);
			FTimerHandle TeleportTimer;
			GetWorldTimerManager().SetTimer(TeleportTimer, FTimerDelegate::CreateWeakLambda(this, [this, Where, FaceYaw]() { if (FaceYaw != TNumericLimits<float>::Max()) { SetControlRotation(FRotator(-8.f, FaceYaw, 0.f)); if (APawn* P = GetPawn()) { P->SetActorRotation(FRotator(0.f, FaceYaw, 0.f)); } } if (APawn* P = GetPawn()) { bool bOk = false; for (const float Up : { 0.f, 100.f, 250.f, 500.f }) { if ((bOk = P->TeleportTo(Where + FVector(0.f, 0.f, Up), P->GetActorRotation()))) { break; } } UE_LOG(LogZS, Warning, TEXT("Teleport %s -> %s"), bOk ? TEXT("ok") : TEXT("FAILED"), *P->GetActorLocation().ToCompactString()); } }), TeleportAt, false);
		}
	}
	// -ZSAutoProbe="x,y,z;x,y,z": teleport to each point and log ZSProbe.
	FString ProbePts;
	if (FParse::Value(Cmd, TEXT("ZSAutoProbe="), ProbePts, false))
	{
		TArray<FString> Pts;
		ProbePts.ParseIntoArray(Pts, TEXT(";"));
		for (int32 i = 0; i < Pts.Num(); ++i)
		{
			TArray<FString> C;
			Pts[i].ParseIntoArray(C, TEXT(","));
			if (C.Num() != 3) { continue; }
			const FVector Loc(FCString::Atof(*C[0]), FCString::Atof(*C[1]), FCString::Atof(*C[2]));
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, Loc]()
			{
				if (APawn* Me = GetPawn()) { Me->TeleportTo(Loc, Me->GetActorRotation()); }
				FTimerHandle H2;
				GetWorldTimerManager().SetTimer(H2, FTimerDelegate::CreateWeakLambda(this, [this]() { ZSProbe(); }), 0.3f, false);
			}), 1.5f + i * 0.6f, false);
		}
	}
	if (FParse::Param(Cmd, TEXT("ZSAutoLeftShoulder")))
	{
		FTimerHandle TPTimer;
		GetWorldTimerManager().SetTimer(TPTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { ZSShoulder(); }), 0.6f, false);
	}
	// -ZSAutoCover=<seconds>[ -ZSAutoCoverAction=2 at +1.5 s]: take cover toward the view (cover / vault tests).
	float AutoCoverAt = 0.f;
	if (GetWorld()->GetAuthGameMode<AZSBunkerGameMode>() == nullptr && FParse::Value(Cmd, TEXT("ZSAutoCover="), AutoCoverAt))
	{
		FTimerHandle CoverTimer;
		GetWorldTimerManager().SetTimer(CoverTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { ZSCover(0); }), FMath::Max(0.1f, AutoCoverAt), false);
		int32 Then = -1;
		if (FParse::Value(Cmd, TEXT("ZSAutoCoverAction="), Then) && Then >= 0)
		{
			FTimerHandle ThenTimer;
			GetWorldTimerManager().SetTimer(ThenTimer, FTimerDelegate::CreateWeakLambda(this, [this, Then]() { ZSCover(Then); }), FMath::Max(0.1f, AutoCoverAt) + 1.5f, false);
		}
	}
	// -ZSAutoHurt="bone,damage;bone,damage" one entry per second from 3 s (gore tests).
	FString AutoHurt;
	if (FParse::Value(Cmd, TEXT("ZSAutoHurt="), AutoHurt, false))
	{
		TArray<FString> Hits;
		AutoHurt.ParseIntoArray(Hits, TEXT(";"));
		for (int32 i = 0; i < Hits.Num(); ++i)
		{
			FString B, D;
			if (!Hits[i].Split(TEXT(","), &B, &D)) { continue; }
			const float Dmg = FCString::Atof(*D);
			FTimerHandle HurtTimer;
			GetWorldTimerManager().SetTimer(HurtTimer, FTimerDelegate::CreateWeakLambda(this, [this, B, Dmg]() { ZSHurtBone(B, Dmg); }), 3.f + i, false);
		}
	}
	// -ZSAutoFaceBoss=<seconds>: stand 10 m in front of the boss, looking at it (screenshots).
	float FaceBossAt = 0.f;
	if (FParse::Value(Cmd, TEXT("ZSAutoFaceBoss="), FaceBossAt))
	{
		FTimerHandle FaceTimer;
		GetWorldTimerManager().SetTimer(FaceTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
			{
				if (It->IsBoss() && GetPawn())
				{
					const FVector BossLoc = It->GetActorLocation();
					const FVector Spot = BossLoc + It->GetActorForwardVector() * 1000.f - FVector(0, 0, 100.f);
					GetPawn()->TeleportTo(Spot, GetPawn()->GetActorRotation());
					SetControlRotation((BossLoc + FVector(0, 0, 60.f) - (Spot + FVector(0, 0, 70.f))).Rotation());
					break;
				}
			}
		}), FaceBossAt, false);
	}
	if (FParse::Param(Cmd, TEXT("ZSAutoBoss")))
	{
		FTimerHandle BossTimer;
		GetWorldTimerManager().SetTimer(BossTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { ZSBoss(); }), 1.0f, false);
	}
	int32 AutoPowerUp = 0;
	if (FParse::Value(Cmd, TEXT("ZSAutoPowerUp="), AutoPowerUp))
	{
		FTimerHandle PUTimer;
		GetWorldTimerManager().SetTimer(PUTimer, FTimerDelegate::CreateWeakLambda(this, [this, AutoPowerUp]() { ZSPowerUp(AutoPowerUp); }), 2.5f, false);
	}
	int32 AutoTask = 0;
	if (FParse::Value(Cmd, TEXT("ZSAutoTask="), AutoTask))
	{
		FTimerHandle TaskTimer;
		GetWorldTimerManager().SetTimer(TaskTimer, FTimerDelegate::CreateWeakLambda(this, [this, AutoTask]() { ZSTask(AutoTask); }), 2.0f, false);
	}
	// Bunker menus: -ZSAutoMenu=Map|Armory|Market|Character|Missions [-ZSAutoMenuKeys=DDC] (D down, U up, C confirm, B back).
	int32 AutoCash = 0;
	if (FParse::Value(Cmd, TEXT("ZSAutoCash="), AutoCash)) { ZSGiveCash(AutoCash); }
	int32 AutoXP = 0;
	if (FParse::Value(Cmd, TEXT("ZSAutoXP="), AutoXP)) { ZSGiveXP(AutoXP); }
	FString AutoMenu;
	if (FParse::Value(Cmd, TEXT("ZSAutoMenu="), AutoMenu))
	{
		FString Keys;
		FParse::Value(Cmd, TEXT("ZSAutoMenuKeys="), Keys);
		FTimerHandle MenuTimer;
		GetWorldTimerManager().SetTimer(MenuTimer, FTimerDelegate::CreateWeakLambda(this, [this, AutoMenu, Keys]()
		{
			static const TMap<FString, EZSStationType> Names = { { TEXT("Map"), EZSStationType::MapTable }, { TEXT("Armory"), EZSStationType::Armory },
				{ TEXT("Market"), EZSStationType::Market }, { TEXT("Character"), EZSStationType::Character }, { TEXT("Missions"), EZSStationType::Missions } };
			if (const EZSStationType* T = Names.Find(AutoMenu)) { ZSBunkerMenus::Open(this, *T); }
			ZSKeys(Keys);
		}), 1.5f, false);
	}

	if (FParse::Param(Cmd, TEXT("ZSAutoWin")) || FParse::Param(Cmd, TEXT("ZSAutoAbandon")) || FParse::Param(Cmd, TEXT("ZSAutoPause")))
	{
		const bool bWin = FParse::Param(Cmd, TEXT("ZSAutoWin"));
		const bool bAbandon = FParse::Param(Cmd, TEXT("ZSAutoAbandon"));
		FTimerHandle EndTimer;
		GetWorldTimerManager().SetTimer(EndTimer, FTimerDelegate::CreateWeakLambda(this, [this, bWin, bAbandon]()
		{
			ZSProfile();
			if (bWin) { ZSWinRun(); }
			else if (bAbandon) { if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>()) { GM->AbandonRun(); } }
			else { OpenPauseMenu(); if (MenuStack.Num() > 0) { MenuStack.Last().Index = 1; } }
			ZSProfile();
		}), 2.f, false);
	}
	int32 AutoRound = 0;
	FParse::Value(Cmd, TEXT("ZSAutoRound="), AutoRound);
	if (AutoRound > 0)
	{
		FTimerHandle RoundTimer;
		GetWorldTimerManager().SetTimer(RoundTimer, FTimerDelegate::CreateWeakLambda(this, [this, AutoRound]() { ZSRound(AutoRound); }), 0.6f, false);
	}

	FTimerHandle Setup;
	GetWorldTimerManager().SetTimer(Setup, FTimerDelegate::CreateWeakLambda(this, [this, bRange, bADS, bFire, WeaponSlot, Pitch, Yaw, AutoZombies, AutoZombieType, bGod]()
	{
		if (bRange)
		{
			ZSRange();
		}
		if (bGod)
		{
			ZSGod();
		}
		if (AutoZombies > 0)
		{
			ZSZombies(AutoZombies, AutoZombieType, 6.f);
		}
		SetControlRotation(FRotator(Pitch, Yaw, 0.f) + (bRange ? FRotator::ZeroRotator : GetControlRotation()));
		if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn()))
		{
			if (UZSWeaponComponent* Weapons = Char->GetWeaponComponent())
			{
				for (int32 i = 0; i < WeaponSlot; ++i)
				{
					Weapons->RequestSwitchWeapon();
				}
				Weapons->SetADSHeld(bADS);
				Weapons->SetTriggerHeld(bFire);
			}
		}
	}), 0.5f, false);

	if (bBursts)
	{
		// Short controlled bursts: press 0.18 s, release 0.3 s, repeat. -ZSAutoBurstsAt=6 holds fire until 6 s (lets
		// zombies walk up for close-up shots).
		float BurstsAt = 1.f;
		FParse::Value(Cmd, TEXT("ZSAutoBurstsAt="), BurstsAt);
		FTimerHandle BurstTimer;
		GetWorldTimerManager().SetTimer(BurstTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
			if (UZSWeaponComponent* Weapons = Char ? Char->GetWeaponComponent() : nullptr)
			{
				Weapons->SetTriggerHeld(true);
				FTimerHandle Release;
				GetWorldTimerManager().SetTimer(Release, FTimerDelegate::CreateWeakLambda(this, [Weapons]() { Weapons->SetTriggerHeld(false); }), 0.18f, false);
			}
		}), 0.48f, true, FMath::Max(0.1f, BurstsAt));
	}

	// -ZSAutoSlide[=hold]: run forward with sprint on, tap crouch at 1.5 s (released 0.1 s later), log the movement every
	// 0.1 s. "hold" uses hold-to-crouch (the release is what used to cancel slides).
	FString SlideMode;
	if (FParse::Value(Cmd, TEXT("ZSAutoSlide="), SlideMode) || FParse::Param(Cmd, TEXT("ZSAutoSlide")))
	{
		const bool bToggle = SlideMode != TEXT("hold");
		const double T0 = GetWorld()->GetTimeSeconds();
		FTimerHandle SlideTimer;
		GetWorldTimerManager().SetTimer(SlideTimer, FTimerDelegate::CreateWeakLambda(this, [this, T0, bToggle]()
		{
			AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
			UZSMovementComponent* Move = Char ? Char->GetZSMovement() : nullptr;
			if (!Move) { return; }
			const double T = GetWorld()->GetTimeSeconds() - T0;
			if (T > 4.0) { return; }
			Char->AddMovementInput(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), 1.f);
			if (T < 1.5 && Move->IsMovingOnGround()) { Move->Velocity = FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector() * 780.f; }   // stand-in for a sprint
			Move->SetSprintInput(T < 3.5);
			static int32 Step = 0;
			if (T >= 1.5 && Step == 0) { Step = 1; Move->HandleCrouchPressed(bToggle); UE_LOG(LogZS, Warning, TEXT("AutoSlide: crouch pressed (%s)"), bToggle ? TEXT("toggle") : TEXT("hold")); }
			if (T >= 1.6 && Step == 1) { Step = 2; Move->HandleCrouchReleased(bToggle); UE_LOG(LogZS, Warning, TEXT("AutoSlide: crouch released")); }
			static double NextLog = 0.0;
			if (T >= NextLog && T > 1.0)
			{
				NextLog = T + 0.1;
				UE_LOG(LogZS, Warning, TEXT("AutoSlide t=%.2f ign=%d acc=%.0f maxspd=%.0f mode=%d custom=%d sliding=%d crouched=%d speed=%.0f"), T, Char->IsMoveInputIgnored() ? 1 : 0, Move->GetCurrentAcceleration().Size(), Move->GetMaxSpeed(), (int32)Move->MovementMode.GetValue(),
					(int32)Move->CustomMovementMode, Move->IsSliding() ? 1 : 0, Char->bIsCrouched ? 1 : 0, Move->Velocity.Size2D());
			}
		}), 0.01f, true);
	}

	// -ZSAutoPlay: soak test. Stats every 10 s (round, alive, kills, cash, fps), ammo topped up, doors bought as cash
	// allows. Combine with -ZSAutoAim -ZSAutoBursts -ZSAutoGod and a long -ZSAutoShot.
	if (FParse::Param(Cmd, TEXT("ZSAutoPlay")))
	{
		// Frame stats between reports: frames, worst frame, hitches (> 50 ms).
		struct FFrameStats { int32 Frames = 0; double Time = 0.0; double Worst = 0.0; int32 Hitches = 0; };
		TSharedRef<FFrameStats> Stats = MakeShared<FFrameStats>();
		TWeakObjectPtr<AZSPlayerController> WeakPC(this);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Stats, WeakPC](float Dt)
		{
			if (!WeakPC.IsValid())
			{
				return false;
			}
			++Stats->Frames;
			Stats->Time += Dt;
			Stats->Worst = FMath::Max(Stats->Worst, (double)Dt);
			Stats->Hitches += Dt > 0.05f ? 1 : 0;
			return true;
		}));
		FTimerHandle StatsTimer;
		GetWorldTimerManager().SetTimer(StatsTimer, FTimerDelegate::CreateWeakLambda(this, [this, Stats]()
		{
			const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
			const AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>();
			const UZSRoundManagerComponent* RM = GM ? GM->GetRoundManager() : nullptr;
			const float Avg = Stats->Time > 0.0 ? Stats->Frames / Stats->Time : 0.f;
			const float Min = Stats->Worst > 0.0 ? 1.0 / Stats->Worst : 0.f;
			const FPlatformMemoryStats Mem = FPlatformMemory::GetStats();
			const APawn* P = GetPawn();
			const AZSPlayerCharacter* PC = Cast<AZSPlayerCharacter>(P);
			// Where the frame goes (game thread / render thread / GPU, ms), and how many zombies are in the world.
			const float GTms = FPlatformTime::ToMilliseconds(GGameThreadTime), RTms = FPlatformTime::ToMilliseconds(GRenderThreadTime);
			const float GPUms = FPlatformTime::ToMilliseconds(RHIGetGPUFrameCycles());
			UE_LOG(LogZS, Warning, TEXT("AutoPlay gt=%.1f rt=%.1f gpu=%.1f zombies=%d"), GTms, RTms, GPUms, AZSZombieBase::GetLiveCount());
			UE_LOG(LogZS, Warning, TEXT("AutoPlay t=%.0f round=%d left=%d alive=%d kills=%d cash=%d fps=%.0f min=%.0f hitches=%d mem=%.0fMB cover=%d int=%.2f dir=%d combo=%d at %s"), GetWorld()->GetTimeSeconds(),
				GS ? GS->Round : -1, GS ? GS->ZombiesRemaining : -1, RM ? RM->GetAliveCount() : -1, GS ? GS->Kills : -1, GS ? GS->RunCash : -1, Avg, Min,
				Stats->Hitches, Mem.UsedPhysical / (1024.0 * 1024.0), PC && PC->GetCover() && PC->GetCover()->IsInCover() ? 1 : 0,
				GS ? GS->Intensity : -1.f, GS ? (int32)GS->DirectorPhase : -1, GS ? GS->Combo : -1,
				P ? *P->GetActorLocation().ToCompactString() : TEXT("-"));
			*Stats = FFrameStats();
		}), 10.f, true);
		FTimerHandle UpkeepTimer;
		GetWorldTimerManager().SetTimer(UpkeepTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			ZSGiveAmmo();
			ZSUseDoors();
		}), 20.f, true);
	}

	// -ZSAutoAim: keep the view on the nearest live zombie's chest (repeatable damage tests).
	if (FParse::Param(Cmd, TEXT("ZSAutoAim")))
	{
		FString AimBoneStr = TEXT("spine_02");
		FParse::Value(Cmd, TEXT("ZSAutoAimBone="), AimBoneStr);
		const FName AimBone(*AimBoneStr);
		FTimerHandle AimTimer;
		GetWorldTimerManager().SetTimer(AimTimer, FTimerDelegate::CreateWeakLambda(this, [this, AimBone]()
		{
			const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
			if (!Char) { return; }
			// Third person: sight lines from the head (the camera orbits it); a target between the camera and the player
			// can't be shot from the shoulder, so the bot swings the view round to put it in front first.
			const FVector Cam = Char->GetFirstPersonCamera()->GetComponentLocation();
			const FVector Eye = Char->GetActorLocation() + FVector(0.f, 0.f, Char->BaseEyeHeight);
			const AZSZombieBase* Best = nullptr;
			float BestD = 1.e9f;
			for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
			{
				const float D = FVector::Dist(It->GetActorLocation(), Eye);
				if (It->IsDead() || D >= BestD) { continue; }
				FHitResult Hit;
				FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSAutoAim), false, Char);
				const FVector Chest = It->GetMesh()->GetBoneLocation(VisibleAimBone(It->GetMesh(), AimBone));
				if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, Chest, ECC_Visibility, Q) && Hit.GetActor() != *It)
				{
					static double LastLog = 0.0;
					if (D < 400.f && FPlatformTime::Seconds() - LastLog > 2.0)
					{
						LastLog = FPlatformTime::Seconds();
						UE_LOG(LogZS, Warning, TEXT("AutoAim: %s at %.0f cm hidden by %s/%s (%.0f cm short of %s, bone z %.0f, capsule z %.0f)"), *It->GetName(), D,
							*GetNameSafe(Hit.GetActor()), *GetNameSafe(Hit.GetComponent()), FVector::Dist(Hit.ImpactPoint, Chest), *AimBone.ToString(), Chest.Z, It->GetActorLocation().Z);
					}
					continue;   // behind a wall
				}
				Best = *It; BestD = D;
			}
			if (Best)
			{
				const FVector Chest = Best->GetMesh()->GetBoneLocation(VisibleAimBone(Best->GetMesh(), AimBone));
				const bool bInFront = FVector::DotProduct(Chest - Char->GetActorLocation(), (Chest - Cam).GetSafeNormal()) > 40.f;
				SetControlRotation((Chest - (bInFront ? Cam : Eye)).Rotation());
			}
		}), 0.02f, true);
	}

	// Core ticker (not world timers) so the shot and quit still happen while the game is paused.
	TWeakObjectPtr<AZSPlayerController> WeakThis(this);
	// -ZSAutoSeq=4 -ZSAutoSeqStep=0.25: extra screenshots that many steps before the final one (a short film strip).
	int32 SeqCount = 0;
	float SeqStep = 0.25f;
	FParse::Value(Cmd, TEXT("ZSAutoSeq="), SeqCount);
	FParse::Value(Cmd, TEXT("ZSAutoSeqStep="), SeqStep);
	for (int32 i = FMath::Min(SeqCount, 12); i >= 1; --i)
	{
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
		{
			if (AZSPlayerController* PC = WeakThis.Get()) { PC->ConsoleCommand(TEXT("HighResShot 1")); }
			return false;
		}), FMath::Max(0.5f, FMath::Max(Delay, 1.f) - i * SeqStep));
	}
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
	{
		if (AZSPlayerController* PC = WeakThis.Get()) { PC->ZSZombieInfo(); PC->ConsoleCommand(TEXT("HighResShot 1")); }
		return false;
	}), FMath::Max(Delay, 1.f));
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
	{
		if (AZSPlayerController* PC = WeakThis.Get()) { PC->ConsoleCommand(TEXT("quit")); }
		return false;
	}), FMath::Max(Delay, 1.f) + 1.5f);
#endif
}

void AZSPlayerController::ZSZombies(int32 Count, int32 Type, float SpreadDegrees)
{
	APawn* P = GetPawn();
	UWorld* World = GetWorld();
	if (!P || !World)
	{
		return;
	}
	const FVector Origin = P->GetActorLocation();
	const float BaseYaw = GetControlRotation().Yaw;
	int32 Spawned = 0;
	for (int32 i = 0; i < FMath::Clamp(Count, 1, 60); ++i)
	{
		const float Yaw = BaseYaw + FMath::FRandRange(-SpreadDegrees, SpreadDegrees);
		float Dist = FMath::FRandRange(1200.f, 2500.f);
		float Near = 0.f;   // dev: -ZSAutoZombieDist=400 spawns them that close (close-up gore shots)
		if (FParse::Value(FCommandLine::Get(), TEXT("ZSAutoZombieDist="), Near) && Near > 0.f) { Dist = Near * FMath::FRandRange(0.9f, 1.15f); }
		const FVector Flat = Origin + FRotator(0.f, Yaw, 0.f).Vector() * Dist;

		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSZombieSpawn), false, P);
		if (!World->LineTraceSingleByChannel(Hit, Flat + FVector(0.f, 0.f, 600.f), Flat - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Params))
		{
			continue;
		}
		const FVector Loc = Hit.ImpactPoint + FVector(0.f, 0.f, 95.f);
		const FTransform T(FRotator(0.f, Yaw + 180.f, 0.f), Loc);
		if (AZSZombieBase* Z = World->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn))
		{
			// 0 walker, 1 runner, 2 mix, 3 crawler, 4 bloater, 5 spitter, 6 brute, 7 screamer, 8 all specials mixed
			Z->ZombieType = Type == 0 ? EZSZombieType::Walker : (Type == 1 ? EZSZombieType::Runner : (FMath::FRand() < 0.35f ? EZSZombieType::Runner : EZSZombieType::Walker));
			if (Type >= 3 && Type <= 7) { Z->ZombieType = static_cast<EZSZombieType>(static_cast<int32>(EZSZombieType::Crawler) + Type - 3); }
			if (Type == 8) { Z->ZombieType = static_cast<EZSZombieType>(static_cast<int32>(EZSZombieType::Crawler) + i % 5); }
			if (Type == 9) { Z->ZombieType = EZSZombieType::Walker; Z->bArmored = true; }   // plated walkers
			if (Type == 10) { Z->ZombieType = EZSZombieType::Runner; Z->bAlpha = true; }    // a surge alpha
			Z->FinishSpawning(T);
			++Spawned;
		}
	}
	UE_LOG(LogZS, Log, TEXT("Spawned %d zombies (%d alive)."), Spawned, AZSZombieBase::GetLiveCount());
}

void AZSPlayerController::ZSThrow()
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		C->AddGrenades(1);
		C->ThrowGrenade();
	}
}

void AZSPlayerController::ZSHoleScan(int32 Step)
{
	UWorld* World = GetWorld();
	UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(World);
	const ANavigationData* Data = Nav ? Nav->GetDefaultNavDataInstance(FNavigationSystem::DontCreate) : nullptr;
	if (!World || !Data)
	{
		UE_LOG(LogZS, Warning, TEXT("HoleScan: no NavMesh"));
		return;
	}
	FBox Bounds(ForceInit);
	for (const FNavigationBounds& B : Nav->GetNavigationBounds()) { Bounds += B.AreaBox; }
	if (!Bounds.IsValid)
	{
		for (TActorIterator<AActor> It(World); It; ++It) { if (It->GetClass()->GetName().Contains(TEXT("NavMeshBoundsVolume"))) { Bounds += It->GetComponentsBoundingBox(true); } }
	}
	Step = FMath::Max(Step, 20);
	TMap<FIntVector, int32> Holes;
	TMap<FIntVector, FVector> HoleAt;
	int32 Samples = 0;
	FCollisionQueryParams Vis(SCENE_QUERY_STAT(ZSHoleVis), true, GetPawn());
	FCollisionQueryParams Simple(SCENE_QUERY_STAT(ZSHolePawn), false, GetPawn());
	for (float X = Bounds.Min.X; X <= Bounds.Max.X; X += Step)
	{
		for (float Y = Bounds.Min.Y; Y <= Bounds.Max.Y; Y += Step)
		{
			float Z = Bounds.Max.Z + 200.f;
			for (int32 Layer = 0; Layer < 6; ++Layer)
			{
				FHitResult Hit;
				if (!World->LineTraceSingleByChannel(Hit, FVector(X, Y, Z), FVector(X, Y, Bounds.Min.Z - 300.f), ECC_Visibility, Vis))
				{
					break;
				}
				Z = Hit.ImpactPoint.Z - 8.f;
				if (Hit.ImpactNormal.Z < 0.7f || Cast<APawn>(Hit.GetActor()))
				{
					continue;
				}
				++Samples;
				FHitResult Solid;
				const bool bSolid = World->SweepSingleByChannel(Solid, Hit.ImpactPoint + FVector(0, 0, 45.f), Hit.ImpactPoint - FVector(0, 0, 35.f),
					FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(8.f), Simple);
				if (bSolid)
				{
					continue;
				}
				FNavLocation Near;
				if (!Nav->ProjectPointToNavigation(Hit.ImpactPoint, Near, FVector(200.f, 200.f, 120.f), Data))
				{
					continue;
				}
				const FIntVector Cell(FMath::FloorToInt(X / 300.f), FMath::FloorToInt(Y / 300.f), FMath::FloorToInt(Hit.ImpactPoint.Z / 200.f));
				Holes.FindOrAdd(Cell)++;
				HoleAt.FindOrAdd(Cell, Hit.ImpactPoint);
			}
		}
	}
	UE_LOG(LogZS, Warning, TEXT("HoleScan: %d floor samples, %d cells with visible floor but no player collision"), Samples, Holes.Num());
	for (const TPair<FIntVector, int32>& H : Holes)
	{
		FHitResult Any;
		const FVector P = HoleAt[H.Key];
		const AActor* HitOwner = World->LineTraceSingleByChannel(Any, P + FVector(0, 0, 30.f), P - FVector(0, 0, 30.f), ECC_Visibility, Vis) ? Any.GetActor() : nullptr;
		UE_LOG(LogZS, Warning, TEXT("  hole x%d at %s (%s)"), H.Value, *P.ToCompactString(), HitOwner ? *HitOwner->GetActorNameOrLabel() : TEXT("?"));
	}
}

void AZSPlayerController::ZSLineup(int32 Count, float Distance)
{
	APawn* P = GetPawn();
	UWorld* World = GetWorld();
	IConsoleVariable* Force = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.ForceAppearance"));
	if (!P || !World || !Force)
	{
		return;
	}
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	const FVector Ahead = P->GetActorLocation() + Yaw.Vector() * Distance;
	const FVector Side = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
	for (int32 i = 0; i < Count; ++i)
	{
		const FVector Flat = Ahead + Side * (i - (Count - 1) * 0.5f) * 110.f;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLineup), false, P);
		if (!World->LineTraceSingleByChannel(Hit, Flat + FVector(0.f, 0.f, 300.f), Flat - FVector(0.f, 0.f, 800.f), ECC_Visibility, Params))
		{
			continue;
		}
		Force->Set(i, ECVF_SetByConsole);
		const FTransform T(Yaw + FRotator(0.f, 180.f, 0.f), Hit.ImpactPoint + FVector(0.f, 0.f, 92.f));
		if (AZSZombieBase* Z = World->SpawnActorDeferred<AZSZombieBase>(AZSZombieBase::StaticClass(), T, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
		{
			Z->ZombieType = EZSZombieType::Walker;
			Z->FinishSpawning(T);
			if (AController* C = Z->GetController())
			{
				C->UnPossess();
				C->Destroy();
			}
			UE_LOG(LogZS, Log, TEXT("Lineup %d: %s"), i, Z->GetMesh()->GetSkeletalMeshAsset() ? *Z->GetMesh()->GetSkeletalMeshAsset()->GetName() : TEXT("none"));
		}
	}
	Force->Set(-1, ECVF_SetByConsole);
}

void AZSPlayerController::ZSPreviewGun(const FString& Args)
{
	TArray<FString> Parts;
	Args.ParseIntoArrayWS(Parts);
	if (Parts.Num() == 0)
	{
		// No gun: put it away and look through your own eyes again.
		for (TActorIterator<AZSStation> It(GetWorld()); It; ++It) { It->HideWeaponPreview(); It->GetPreviewCamera()->SetActive(false); }
		if (GetPawn()) { SetViewTargetWithBlend(GetPawn(), 0.f); }
		return;
	}
	TArray<FName> Atts;
	for (int32 i = 1; i < Parts.Num(); ++i) { Atts.Add(FName(*Parts[i])); }
	for (TActorIterator<AZSStation> It(GetWorld()); It; ++It)
	{
		if (It->Type == EZSStationType::Armory)
		{
			It->GetPreviewCamera()->SetActive(true);
			SetViewTargetWithBlend(*It, 0.f);
			It->ShowWeaponPreview(FName(*Parts[0]), Atts);
			return;
		}
	}
}

void AZSPlayerController::ZSKillZombies()
{
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDead())
		{
			UGameplayStatics::ApplyDamage(*It, 1.0e6f, this, GetPawn(), UDamageType::StaticClass());   // credited to the player (testing rewards)
		}
	}
}

void AZSPlayerController::ZSProbeWindows()
{
	UWorld* World = GetWorld();
	FCollisionQueryParams Q(SCENE_QUERY_STAT(ZSProbeWindows), true, GetPawn());
	for (TActorIterator<APawn> It(World); It; ++It) { Q.AddIgnoredActor(*It); }
	for (TActorIterator<AZSBarricade> It(World); It; ++It)
	{
		const AZSBarricade* Bar = *It;
		const FVector Fwd = Bar->GetActorForwardVector();
		const FVector Right = Bar->GetActorRightVector();
		int32 Blocked = 0, Total = 0;
		TMap<FString, int32> Blockers;
		for (int32 ix = 0; ix < 5; ++ix)
		{
			for (int32 iz = 0; iz < 4; ++iz)
			{
				const FVector Mid = Bar->GetActorLocation() + Right * (Bar->OpeningSize.X * (-0.4f + 0.2f * ix)) +
					FVector(0.f, 0.f, Bar->SillHeight + Bar->OpeningSize.Y * (0.12f + 0.25f * iz));
				FHitResult H;
				++Total;
				if (World->LineTraceSingleByChannel(H, Mid - Fwd * 500.f, Mid + Fwd * 300.f, ZS_TRACE_WEAPON, Q))
				{
					++Blocked;
					const UStaticMeshComponent* SM = Cast<UStaticMeshComponent>(H.GetComponent());
					Blockers.FindOrAdd(FString::Printf(TEXT("%s/%s(%s) at %+.0f cm"), *GetNameSafe(H.GetActor()), *GetNameSafe(H.GetComponent()),
						SM ? *GetNameSafe(SM->GetStaticMesh()) : TEXT("-"), H.Distance - 500.f))++;
				}
			}
		}
		UE_LOG(LogZS, Warning, TEXT("ProbeWindows %s at %s: %d of %d rays blocked"), *Bar->GetName(), *Bar->GetActorLocation().ToCompactString(), Blocked, Total);
		for (const TPair<FString, int32>& P : Blockers)
		{
			UE_LOG(LogZS, Warning, TEXT("    x%d %s"), P.Value, *P.Key);
		}
	}
}

void AZSPlayerController::ZSHitCoverage()
{
	if (!PlayerCameraManager)
	{
		return;
	}
	const FVector Eye = PlayerCameraManager->GetCameraLocation();
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		AZSZombieBase* Z = *It;
		USkeletalMeshComponent* M = Z->GetMesh();
		if (Z->IsDead() || !M || FVector::Dist(Eye, M->Bounds.Origin) > 2500.f)
		{
			continue;
		}
		const FVector C = M->Bounds.Origin;
		const float R = M->Bounds.SphereRadius;
		const FVector F = (C - Eye).GetSafeNormal();
		const FVector Rt = FVector::CrossProduct(F, FVector::UpVector).GetSafeNormal();
		const FVector Up = FVector::CrossProduct(Rt, F);
		const int32 N = 60;
		int32 OnMesh = 0, OldCaught = 0, CapsCaught = 0, Air = 0;
		TMap<FName, int32> MissedBy;
		const float Reach = FVector::Dist(Eye, C) + R + 100.f;
		for (int32 ix = 0; ix < N; ++ix)
		{
			for (int32 iy = 0; iy < N; ++iy)
			{
				const FVector P = C + Rt * R * (-1.f + 2.f * (ix + 0.5f) / N) + Up * R * (-1.f + 2.f * (iy + 0.5f) / N);
				const FVector End = Eye + (P - Eye).GetSafeNormal() * Reach;
				FHitResult HM, HC, HP;
				const bool bMesh = Z->TraceMesh(Eye, End, HM);
				const bool bCaps = Z->TraceCapsules(Eye, End, HC);
				const bool bPhys = M->LineTraceComponent(HP, Eye, End, FCollisionQueryParams(SCENE_QUERY_STAT(ZSCoverage), false));
				if (bMesh)
				{
					++OnMesh;
					if (bCaps) { ++CapsCaught; }
					if (bCaps || bPhys) { ++OldCaught; }
					else { MissedBy.FindOrAdd(HM.BoneName)++; }
				}
				else if (bCaps || bPhys)
				{
					++Air;
				}
			}
		}
		const float Cell = FMath::Square(2.f * R / N);
		UE_LOG(LogZS, Warning, TEXT("HitCoverage %s (%s) at %.0f cm: drawn body %.0f cm2; old capsules+physics caught %.1f%% (capsules alone %.1f%%); old hits on thin air %.0f cm2 (the mesh test is the drawn body)"),
			*Z->GetName(), *GetNameSafe(M->GetSkeletalMeshAsset()), FVector::Dist(Eye, C), OnMesh * Cell,
			OnMesh ? 100.f * OldCaught / OnMesh : 0.f, OnMesh ? 100.f * CapsCaught / OnMesh : 0.f, Air * Cell);
		MissedBy.ValueSort([](int32 A, int32 B) { return A > B; });
		FString S;
		for (const TPair<FName, int32>& P : MissedBy) { S += FString::Printf(TEXT(" %s:%.0f%%"), *P.Key.ToString(), 100.f * P.Value / FMath::Max(1, OnMesh)); }
		UE_LOG(LogZS, Warning, TEXT("    old misses by part:%s"), *S);
	}
}

void AZSPlayerController::ZSPower()
{
	if (AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
	{
		GS->bPowerOn = true;
		GS->PowerOnTime = GetWorld()->GetTimeSeconds();
	}
}

void AZSPlayerController::ZSPerk(int32 Index)
{
	if (Index >= 0 && Index < (int32)EZSPerk::MAX)
	{
		AZSPerkMachine::ApplyPerk(Cast<AZSPlayerCharacter>(GetPawn()), (EZSPerk)Index);
	}
}

void AZSPlayerController::ZSForge()
{
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	if (AZSWeaponBase* W = Char && Char->GetWeaponComponent() ? Char->GetWeaponComponent()->GetCurrentWeapon() : nullptr)
	{
		W->Forge();
	}
}

void AZSPlayerController::ZSTraps()
{
	for (TActorIterator<AZSFireTrap> It(GetWorld()); It; ++It) { It->DevIgnite(this); }
}

void AZSPlayerController::ZSBoom(float Range)
{
	const APawn* P = GetPawn();
	for (TActorIterator<AZSExplosiveBarrel> It(GetWorld()); It; ++It)
	{
		if (P && FVector::Dist(It->GetActorLocation(), P->GetActorLocation()) < Range) { It->Explode(this); }
	}
}

void AZSPlayerController::ZSGun(FName ItemId, FName Attachment1, FName Attachment2)
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	if (!W)
	{
		return;
	}
	TArray<FName> Atts;
	for (const FName A : { Attachment1, Attachment2 })
	{
		if (!A.IsNone()) { Atts.Add(A); }
	}
	W->GiveWeapon(ItemId, Atts);
	const AZSWeaponBase* Cur = W->GetCurrentWeapon();
	UE_LOG(LogZS, Warning, TEXT("ZSGun %s -> %s (sight %s, muzzle %s)"), *ItemId.ToString(), *GetNameSafe(Cur),
		Cur ? *Cur->Stats.SightPoint.ToCompactString() : TEXT("-"), Cur ? *Cur->Stats.MuzzlePoint.ToCompactString() : TEXT("-"));
}

void AZSPlayerController::ZSRarity(int32 Rarity)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	if (AZSWeaponBase* Cur = W ? W->GetCurrentWeapon() : nullptr)
	{
		Cur->Rarity = (EZSRarity)FMath::Clamp(Rarity, 0, (int32)EZSRarity::Exotic);
		UE_LOG(LogZS, Warning, TEXT("Dev: %s shown as rarity %d"), *GetNameSafe(Cur), (int32)Cur->Rarity);
	}
#endif
}

void AZSPlayerController::ZSCaptureIcons(const FString& Kind)
{
#if !UE_BUILD_SHIPPING
	if (GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>())
	{
		UE_LOG(LogZS, Warning, TEXT("[Icons] run ZSCaptureIcons from the menu, not during an operation (it turns the level's lights off)"));
		return;
	}
	for (TActorIterator<AZSIconStudio> It(GetWorld()); It; ++It)
	{
		if (It->IsLive()) { continue; }   // (the gunsmith's live pictures: it never dims the level)
		UE_LOG(LogZS, Warning, TEXT("[Icons] a studio is already shooting - wait for it (or list several kinds: Gear,Valuables)"));
		return;
	}
	AZSIconStudio* Studio = GetWorld()->SpawnActor<AZSIconStudio>(AZSIconStudio::StaticClass(), FTransform(AZSIconStudio::StudioPoint()));
	if (Studio)
	{
		Studio->Start(Kind);
	}
#endif
}

void AZSPlayerController::ZSDropValuables(const FString& Ids)
{
#if !UE_BUILD_SHIPPING
	APawn* P = GetPawn();
	if (!P) { return; }
	TArray<FString> List;
	Ids.ParseIntoArray(List, TEXT(","));
	const FRotator Yaw(0.f, GetControlRotation().Yaw, 0.f);
	FRandomStream Rand(7);
	for (int32 i = 0; i < List.Num(); ++i)
	{
		const ZSValuableCatalog::FEntry* E = ZSValuableCatalog::Find(FName(*List[i].TrimStartAndEnd()));
		if (!E) { continue; }
		const FVector Off = Yaw.RotateVector(FVector(220.f, (i - (List.Num() - 1) * 0.5f) * 85.f, 0.f));
		FVector Spot = P->GetActorLocation() + Off;
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSDropValuables), false, P);
		if (GetWorld()->LineTraceSingleByChannel(Hit, Spot + FVector(0.f, 0.f, 100.f), Spot - FVector(0.f, 0.f, 400.f), ECC_Visibility, Params))
		{
			Spot = Hit.ImpactPoint;
		}
		FActorSpawnParameters SP;
		SP.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AZSLootItem* A = GetWorld()->SpawnActor<AZSLootItem>(AZSLootItem::StaticClass(), Spot + FVector(0.f, 0.f, 21.f), FRotator::ZeroRotator, SP))
		{
			A->Setup(ZSValuableCatalog::Roll(*E, Rand));
		}
	}
	SetControlRotation(FRotator(-28.f, Yaw.Yaw, 0.f));
#endif
}

void AZSPlayerController::ZSReloadSheet(const FString& Ids, int32 Shots)
{
#if UE_BUILD_SHIPPING
	return;
#endif
	ReloadSheetIds.Reset();
	if (Ids.IsEmpty() || Ids.Equals(TEXT("all"), ESearchCase::IgnoreCase))
	{
		for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All()) { ReloadSheetIds.Add(E.ItemId); }
	}
	else
	{
		TArray<FString> Parts;
		Ids.ParseIntoArray(Parts, TEXT(","));
		for (const FString& P : Parts) { ReloadSheetIds.Add(FName(*P.TrimStartAndEnd())); }
	}
	ReloadSheetShots = FMath::Clamp(Shots, 1, 12);
	ReloadSheetIndex = 0;
	ReloadSheetNext();
}

void AZSPlayerController::ReloadSheetNext()
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	if (!W || !ReloadSheetIds.IsValidIndex(ReloadSheetIndex))
	{
		UE_LOG(LogZS, Warning, TEXT("ZSReloadSheet: done"));
		return;
	}
	const FName Id = ReloadSheetIds[ReloadSheetIndex++];
	W->GiveWeapon(Id, TArray<FName>());
	W->SetADSHeld(false);
	FTimerHandle Start;
	GetWorldTimerManager().SetTimer(Start, FTimerDelegate::CreateWeakLambda(this, [this, Id]()
	{
		AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn());
		UZSWeaponComponent* WC = C ? C->FindComponentByClass<UZSWeaponComponent>() : nullptr;
		AZSWeaponBase* Gun = WC ? WC->GetCurrentWeapon() : nullptr;
		if (!Gun)
		{
			ReloadSheetNext();
			return;
		}
		Gun->SetAmmoInMagForTest(0);
		WC->RequestReload();
		const float T = FMath::Max(0.5f, Gun->Stats.EmptyReloadTime);
		UE_LOG(LogZS, Warning, TEXT("ZSReloadSheet %s: %.2f s, mag parts %d, rig %s"), *Id.ToString(), T, Gun->HasMagazineParts() ? 1 : 0,
			*GetNameSafe(Gun->GetClass()));
		for (int32 i = 0; i < ReloadSheetShots; ++i)
		{
			const float At = T * (0.06f + 0.88f * float(i) / float(FMath::Max(1, ReloadSheetShots - 1)));
			FTimerHandle Shot;
			GetWorldTimerManager().SetTimer(Shot, FTimerDelegate::CreateWeakLambda(this, [this, Id, i]()
			{
				UE_LOG(LogZS, Warning, TEXT("ZSReloadSheet shot %s %d"), *Id.ToString(), i);
				ConsoleCommand(TEXT("HighResShot 1"));
			}), At, false);
		}
		FTimerHandle Next;
		GetWorldTimerManager().SetTimer(Next, FTimerDelegate::CreateWeakLambda(this, [this]() { ReloadSheetNext(); }), T + 1.2f, false);
	}), 1.6f, false);
}

void AZSPlayerController::ZSGunSheet(float Interval, int32 bAim)
{
#if UE_BUILD_SHIPPING
	return;
#endif
	GetWorldTimerManager().ClearTimer(GunSheetTimer);
	GunSheetIndex = 0;
	if (Interval <= 0.f)
	{
		return;
	}
	const bool bHoldAim = bAim != 0;
	// Give a gun, then shoot it Interval - 0.6 s later (time to raise and settle the sights), then the next.
	GetWorldTimerManager().SetTimer(GunSheetTimer, FTimerDelegate::CreateWeakLambda(this, [this, bHoldAim, Interval]()
	{
		AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
		UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
		const TArray<ZSWeaponCatalog::FEntry>& All = ZSWeaponCatalog::All();
		if (!W || !All.IsValidIndex(GunSheetIndex))
		{
			GetWorldTimerManager().ClearTimer(GunSheetTimer);
			UE_LOG(LogZS, Warning, TEXT("ZSGunSheet: done"));
			return;
		}
		const FName Id = All[GunSheetIndex].ItemId;
		W->GiveWeapon(Id, TArray<FName>());
		W->SetADSHeld(bHoldAim);
		UE_LOG(LogZS, Warning, TEXT("ZSGunSheet %d: %s"), GunSheetIndex, *Id.ToString());
		++GunSheetIndex;
		FTimerHandle Shot;
		TWeakObjectPtr<AZSPlayerController> WeakThis(this);
		GetWorldTimerManager().SetTimer(Shot, FTimerDelegate::CreateLambda([WeakThis]()
		{
			if (AZSPlayerController* PC = WeakThis.Get()) { PC->ConsoleCommand(TEXT("HighResShot 1")); }
		}), FMath::Max(0.5f, Interval - 0.6f), false);
	}), Interval, true, 0.1f);
}

void AZSPlayerController::ZSReload(int32 Rounds)
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	AZSWeaponBase* Gun = W ? W->GetCurrentWeapon() : nullptr;
	if (!Gun)
	{
		return;
	}
	Gun->SetAmmoInMagForTest(Rounds);
	W->RequestReload();
	UE_LOG(LogZS, Warning, TEXT("ZSReload %s: %d in the mag, mag parts %d, centre %s"), *GetNameSafe(Gun), Rounds, Gun->HasMagazineParts() ? 1 : 0,
		*Gun->GetMagazineCenter().ToCompactString());
}

void AZSPlayerController::ZSLight()
{
	if (AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn())) { Char->ToggleFlashlight(); }
}

void AZSPlayerController::ZSCamo(FName CamoId)
{
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	const UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	if (AZSWeaponBase* Cur = W ? W->GetCurrentWeapon() : nullptr)
	{
		Cur->ApplyCamo(CamoId);
		UE_LOG(LogZS, Warning, TEXT("ZSCamo %s on %s"), *CamoId.ToString(), *GetNameSafe(Cur));
	}
}

void AZSPlayerController::ZSCharm(FName CharmId)
{
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	const UZSWeaponComponent* W = Char ? Char->FindComponentByClass<UZSWeaponComponent>() : nullptr;
	if (AZSWeaponBase* Cur = W ? W->GetCurrentWeapon() : nullptr)
	{
		Cur->ApplyCharm(CharmId);
		UE_LOG(LogZS, Warning, TEXT("ZSCharm %s on %s"), *CharmId.ToString(), *GetNameSafe(Cur));
		return;
	}
	for (TActorIterator<AZSStation> It(GetWorld()); It; ++It)
	{
		if (It->HasWeaponPreview()) { It->PreviewCharm(CharmId); UE_LOG(LogZS, Warning, TEXT("ZSCharm %s on the bench"), *CharmId.ToString()); }
	}
}

void AZSPlayerController::ZSGod()
{
	if (APawn* P = GetPawn())
	{
		P->SetCanBeDamaged(!P->CanBeDamaged());
		UE_LOG(LogZS, Log, TEXT("God mode %s"), P->CanBeDamaged() ? TEXT("off") : TEXT("on"));
	}
}

void AZSPlayerController::ZSRound(int32 Round)
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		GM->GetRoundManager()->SkipToRound(Round);
	}
	else
	{
		UE_LOG(LogZS, Warning, TEXT("ZSRound only works in survival mode (?game=Survival or the L_ZSTest map)."));
	}
}

void AZSPlayerController::ZSZombieInfo()
{
	const APawn* P = GetPawn();
	int32 N = 0;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		const AZSZombieBase* Z = *It;
		// Hit-box drift: where the spine's physics body is vs where the animated bone is drawn.
		float Drift = -1.f;
		if (const USkeletalMeshComponent* M = Z->GetMesh())
		{
			if (const FBodyInstance* BI = M->GetBodyInstance(TEXT("spine_02")))
			{
				Drift = FVector::Dist(BI->GetUnrealWorldTransform().GetLocation(), M->GetBoneLocation(TEXT("spine_02")));
			}
		}
		const UZSHealthComponent* HC = UZSHealthComponent::FindOn(Z);
		static TSet<FString> Dumped;
		if (Z->GetMesh() && Z->GetMesh()->GetPhysicsAsset() && !Dumped.Contains(GetNameSafe(Z->GetMesh()->GetSkeletalMeshAsset())) && (Dumped.Add(GetNameSafe(Z->GetMesh()->GetSkeletalMeshAsset())), true))
		{
			FString Bodies;
			for (const USkeletalBodySetup* BS : Z->GetMesh()->GetPhysicsAsset()->SkeletalBodySetups)
			{
				if (BS) { Bodies += BS->BoneName.ToString() + TEXT(" "); }
			}
			UE_LOG(LogZS, Warning, TEXT("Zombie mesh %s bodies: %s"), *GetNameSafe(Z->GetMesh()->GetSkeletalMeshAsset()), *Bodies);
		}
		UE_LOG(LogZS, Warning, TEXT("Zombie %s: dist %.0f state %d speed %.0f %s hp %.0f drift %.0f at %s"), *Z->GetName(),
			P ? FVector::Dist(P->GetActorLocation(), Z->GetActorLocation()) : -1.f, (int32)Z->GetZombieState(),
			Z->GetVelocity().Size2D(), Z->IsDirectChasing() ? TEXT("DIRECT") : TEXT("NAV"), HC ? HC->GetHealth() : -1.f, Drift, *Z->GetActorLocation().ToCompactString());
		if (const USkeletalMeshComponent* M = Z->GetMesh())
		{
			UE_LOG(LogZS, Warning, TEXT("  mesh %s PA %s bodies %d simulating %d pelvis %s head %s (hidden %d)"), *GetNameSafe(M->GetSkeletalMeshAsset()),
				*GetNameSafe(M->GetPhysicsAsset()), M->Bodies.Num(), M->IsSimulatingPhysics() ? 1 : 0, *M->GetBoneLocation(TEXT("pelvis")).ToCompactString(),
				*M->GetBoneLocation(TEXT("head")).ToCompactString(), const_cast<USkeletalMeshComponent*>(M)->IsBoneHiddenByName(TEXT("head")) ? 1 : 0);
		}
		++N;
	}
	UE_LOG(LogZS, Warning, TEXT("%d zombies"), N);
}

// ---- Pause menu / results input --------------------------------------------------------------

void AZSPlayerController::PlayMenuSound(EMenuSound Which)
{
	if (!bTriedMenuSounds)
	{
		bTriedMenuSounds = true;
		for (const TCHAR* Name : { TEXT("ZS_UI_Move"), TEXT("ZS_UI_Select"), TEXT("ZS_UI_Back"), TEXT("ZS_UI_Open"), TEXT("ZS_UI_Denied") })
		{
			const FString Path = FString::Printf(TEXT("/Game/ZS/Audio/UI/%s.%s"), Name, Name);
			MenuSounds.Add(LoadObject<USoundBase>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
		}
		UE_LOG(LogZS, Log, TEXT("Menu sounds: %d of %d loaded"), MenuSounds.FilterByPredicate([](const TObjectPtr<USoundBase>& S) { return S != nullptr; }).Num(), MenuSounds.Num());
	}
	const int32 I = static_cast<int32>(Which);
	USoundBase* Sound = MenuSounds.IsValidIndex(I) ? MenuSounds[I].Get() : nullptr;
	if (!Sound || !IsLocalController())
	{
		return;
	}
	static const float Volume[] = { 0.35f, 0.55f, 0.45f, 0.4f, 0.5f };
	// A hair of pitch variation so scrolling a long list doesn't machine-gun the same click.
	const float Pitch = Which == EMenuSound::Move ? FMath::FRandRange(0.96f, 1.04f) : 1.f;
	UGameplayStatics::PlaySound2D(this, Sound, Volume[I], Pitch, 0.f, nullptr, this, true);
}

void AZSPlayerController::PushMenu(const FZSMenuPage& Page)
{
	if (MenuStack.Num() == 0)
	{
		PlayMenuSound(EMenuSound::Open);
	}
	++MenuGeneration;
	FZSMenuPage& P = MenuStack.Add_GetRef(Page);
	if (P.Refresh)
	{
		P.Refresh(P);
	}
	P.Index = FMath::Clamp(P.Index, 0, FMath::Max(0, P.Items.Num() - 1));
	ApplyMenuInputMode();
}

// (A page rebuilt under the one just closed keeps its highlight on the same row by its label - the market's DEAL row goes
// once the deal is bought, and the highlight used to slide onto the next merchant - or, if that row is gone, stays in range.
// A QA review, 20 Dec.)
static void ZSRefreshKeepingFocus(FZSMenuPage& P)
{
	const FString Was = P.Items.IsValidIndex(P.Index) ? P.Items[P.Index].Label.ToString() : FString();
	const int32 OldIndex = P.Index;
	P.Refresh(P);
	int32 Found = INDEX_NONE;
	if (!Was.IsEmpty())
	{
		Found = P.Items.IndexOfByPredicate([&Was](const FZSMenuItem& It) { return It.Label.ToString() == Was; });
	}
	P.Index = Found != INDEX_NONE ? Found : FMath::Clamp(OldIndex, 0, FMath::Max(0, P.Items.Num() - 1));
}

void AZSPlayerController::PopMenu()
{
	if (MenuStack.Num() > 0 && !MenuStack.Last().bRoot)
	{
		const TFunction<void()> Closed = MenuStack.Last().OnClosed;
		MenuStack.Pop();
		++MenuGeneration;
		if (Closed) { Closed(); }
		if (MenuStack.Num() > 0 && MenuStack.Last().Refresh)
		{
			ZSRefreshKeepingFocus(MenuStack.Last());
		}
	}
	ApplyMenuInputMode();
}

void AZSPlayerController::CloseAllMenus(bool bEvenRoot)
{
	TArray<TFunction<void()>> Closed;
	const int32 Keep = (!bEvenRoot && IsFrontEnd()) ? 1 : 0;
	for (int32 i = MenuStack.Num() - 1; i >= Keep; --i)
	{
		if (MenuStack[i].OnClosed) { Closed.Add(MenuStack[i].OnClosed); }
	}
	MenuStack.SetNum(Keep);
	++MenuGeneration;
	for (const TFunction<void()>& F : Closed) { F(); }
	if (Keep > 0 && MenuStack[0].Refresh) { ZSRefreshKeepingFocus(MenuStack[0]); }
	bConfirmAbandon = false;
	bConfirmRestart = false;
	bConfirmQuit = false;
	ApplyMenuInputMode();
}

void AZSPlayerController::ApplyMenuInputMode()
{
	const bool bOpen = MenuStack.Num() > 0;
	const bool bPause = bOpen && MenuStack[0].bPausesGame;
	SetPause(bPause);
	if (APawn* P = GetPawn())
	{
		if (bOpen) { P->DisableInput(this); }
		else
		{
			const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
			const AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>();
			// (Nor to a man who is down: in the mission he may be waiting for his checkpoint.)
			const UZSHealthComponent* Health = P->FindComponentByClass<UZSHealthComponent>();
			// (The war's lift out counts as the outro here: a pause during the ride up gave him his gun back. QA, 20 Dec.)
			const AZSGameMode_War* WarMode = Cast<AZSGameMode_War>(Raid);
			// (Nor to a man on his knees at the bomb: the mouse button that cuts a wire fired his rifle as well. Round 10.)
			const AZSGameState_Raid* RaidState = Raid ? GetWorld()->GetGameState<AZSGameState_Raid>() : nullptr;
			const bool bRunOver = (GS && GS->bShowResults) || (Raid && (Raid->IsMissionOver() || Raid->IsIntro() || Raid->IsOutro())) || (WarMode && WarMode->IsLifting()) || (Health && Health->IsDead()) || (RaidState && RaidState->Defuse.bOn);
			// (The key that closed the menu - A, Space, B - is still down: forget it, or it jumps him over his cover or crouches
			// him on the next frame. Held keys count again once pressed again.)
			if (PlayerInput)
			{
				PlayerInput->FlushPressedKeys();
			}
			if (!bRunOver) { P->EnableInput(this); }
		}
	}
}

void AZSPlayerController::OpenPauseMenu()
{
	if (IsMenuOpen())
	{
		return;
	}
	FZSMenuPage Page;
	Page.Title = NSLOCTEXT("ZS", "Paused", "PAUSED");
	Page.bPausesGame = true;
	TWeakObjectPtr<AZSPlayerController> WeakThis(this);
	Page.Refresh = [WeakThis](FZSMenuPage& P)
	{
		AZSPlayerController* PC = WeakThis.Get();
		if (!PC) { return; }
		P.Items.Reset();
		P.Items.Emplace(NSLOCTEXT("ZS", "Pause_Resume", "RESUME"), [WeakThis]() { if (WeakThis.IsValid()) { WeakThis->CloseAllMenus(); } });
		AZSGameMode_Survival* GM = PC->GetWorld()->GetAuthGameMode<AZSGameMode_Survival>();
		if (GM && !GM->IsRunOver())
		{
			P.Items.Emplace(PC->bConfirmAbandon ? NSLOCTEXT("ZS", "Pause_AbandonConfirm", "CONFIRM ABANDON") : NSLOCTEXT("ZS", "Pause_Abandon", "ABANDON RUN"),
				[WeakThis]()
				{
					AZSPlayerController* Me = WeakThis.Get();
					if (!Me) { return; }
					if (!Me->bConfirmAbandon) { Me->bConfirmAbandon = true; return; }   // ask twice
					Me->CloseAllMenus();
					if (AZSGameMode_Survival* M = Me->GetWorld()->GetAuthGameMode<AZSGameMode_Survival>()) { M->AbandonRun(); }
				},
				FText::GetEmpty(), NSLOCTEXT("ZS", "Pause_AbandonDetail", "Counts as a failed run: your deployed gear and everything earned this run are lost."));
		}
		// The SEAL mission keeps no record: starting again or walking away costs nothing. Asked twice all the same.
		if (AZSGameMode_Raid* Raid = PC->GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Raid && !Raid->IsMissionOver())
		{
			// (20 Dec: in the war you have one life, and walking away from a mission is a loss - it says so.)
			const bool bWarLoss = Raid->IsWar();
			const int32 Give = FMath::RoundToInt32(ZSWar::LossGive());
			const FText RestartDetail = bWarLoss ? FText::Format(NSLOCTEXT("ZS", "Pause_WarRestartDetail", "Start the mission again from the drop. It counts as a mission lost: they win {0}% back here."), FText::AsNumber(Give))
				: NSLOCTEXT("ZS", "Pause_RaidRestartDetail2", "Start this mission again from the beginning. Nothing is paid for this attempt.");
			const FText LeaveDetail = bWarLoss ? FText::Format(NSLOCTEXT("ZS", "Pause_WarLeaveDetail", "Leave the mission. It counts as lost: they win {0}% back here, or at full strength they strike your nearest ground. In Defend the President, the war is lost."), FText::AsNumber(Give))
				: NSLOCTEXT("ZS", "Pause_RaidLeaveDetail2", "Call it off and go back to base. Nothing is paid, and it does not go on your record.");
			const AZSGameState_Raid* RaidNow = PC->GetWorld()->GetGameState<AZSGameState_Raid>();
			const bool bSealCost = !bWarLoss && AZSRaidTerrain::IsSealTheatre() && RaidNow && RaidNow->MissionTime >= 15.f;
			P.Items.Emplace(PC->bConfirmRestart ? NSLOCTEXT("ZS", "Pause_RaidRestartConfirm", "CONFIRM RESTART") : NSLOCTEXT("ZS", "Pause_RaidRestart", "RESTART MISSION"),
				[WeakThis]()
				{
					AZSPlayerController* Me = WeakThis.Get();
					if (!Me) { return; }
					if (!Me->bConfirmRestart) { Me->bConfirmRestart = true; Me->bConfirmAbandon = Me->bConfirmQuit = false; return; }
					Me->CloseAllMenus();
					if (AZSGameMode_Raid* M = Me->GetWorld()->GetAuthGameMode<AZSGameMode_Raid>()) { M->AbandonMission(true); }
				},
				FText::GetEmpty(), bSealCost ? NSLOCTEXT("ZS", "Pause_SealRestart", "Start this mission again from the beginning. It counts as a mission lost: one of everything you paid for and have with you is gone.") : RestartDetail);
			P.Items.Emplace(PC->bConfirmAbandon ? NSLOCTEXT("ZS", "Pause_RaidLeaveConfirm", "CONFIRM: LEAVE THE MISSION") : NSLOCTEXT("ZS", "Pause_RaidLeaveBase", "BACK TO BASE"),
				[WeakThis]()
				{
					AZSPlayerController* Me = WeakThis.Get();
					if (!Me) { return; }
					if (!Me->bConfirmAbandon) { Me->bConfirmAbandon = true; Me->bConfirmRestart = Me->bConfirmQuit = false; return; }
					Me->CloseAllMenus();
					if (AZSGameMode_Raid* M = Me->GetWorld()->GetAuthGameMode<AZSGameMode_Raid>()) { M->AbandonMission(false); }
				},
				FText::GetEmpty(), bSealCost ? NSLOCTEXT("ZS", "Pause_SealLeave", "Call it off and go back to base. It counts as a mission lost: one of everything you paid for and have with you is gone.") : LeaveDetail);
		}
		if (AZSRaidTerrain::IsSealTheatre()) { P.Items.Emplace(NSLOCTEXT("ZS", "Pause_Settings", "SETTINGS"), [WeakThis]() { if (WeakThis.IsValid()) { ZSSealMenus::OpenSettings(WeakThis.Get()); } }); }
		const bool bAskQuit = AZSRaidTerrain::IsSealTheatre();
		P.Items.Emplace(PC->bConfirmQuit ? NSLOCTEXT("ZS", "Pause_QuitConfirm", "CONFIRM: QUIT THE GAME") : NSLOCTEXT("ZS", "Pause_Quit", "QUIT GAME"), [WeakThis, bAskQuit]()
		{
			AZSPlayerController* Me = WeakThis.Get();
			if (!Me) { return; }
			if (bAskQuit && !Me->bConfirmQuit) { Me->bConfirmAbandon = Me->bConfirmRestart = false; Me->bConfirmQuit = true; return; }      // (asked twice, like the others: one press threw the mission away)
			// Quitting mid-run is a fail (same as the force-quit rule), so settle it first.
			if (AZSGameMode_Survival* M = Me->GetWorld()->GetAuthGameMode<AZSGameMode_Survival>(); M && !M->IsRunOver()) { M->AbandonRun(); }
			if (AZSGameMode_War* W = Me->GetWorld()->GetAuthGameMode<AZSGameMode_War>()) { W->ForfeitMission(); }   // (quitting mid-mission is a loss, as walking away is)
			if (AZSGameMode_Raid* R = Me->GetWorld()->GetAuthGameMode<AZSGameMode_Raid>()) { R->WalkedAway(); }
			Me->ConsoleCommand(TEXT("quit"));
		}, FText::GetEmpty(), bAskQuit ? NSLOCTEXT("ZS", "Pause_QuitDetail2", "Close the game. This mission counts as lost, with everything you paid for and have with you.") : FText::GetEmpty());
	};
	bConfirmAbandon = false;
	bConfirmRestart = false;
	bConfirmQuit = false;
	PushMenu(Page);
}

void AZSPlayerController::PauseWhileAway(const TCHAR* Why, bool bTest)
{
	// (Test runs sit in windows nobody looks at: only when a test asks for it.)
	if (!bTest && FCString::Strifind(FCommandLine::Get(), TEXT("-ZSAuto")) != nullptr) { return; }
	const AZSGameMode_Raid* Raid = GetWorld() ? GetWorld()->GetAuthGameMode<AZSGameMode_Raid>() : nullptr;
	if (!Raid || !GetPawn() || IsFrontEnd() || Raid->IsMissionOver() || IsMenuOpen() || IsPaused()) { return; }
	UE_LOG(LogZS, Log, TEXT("Paused: %s."), Why);
	OpenPauseMenu();
}

void AZSPlayerController::ZSAway(int32 Which)
{
#if !UE_BUILD_SHIPPING
	// (Tests: what happens when the window goes to the back, 0, or the controller is pulled out, 1.)
	PauseWhileAway(Which == 1 ? TEXT("the controller is gone") : TEXT("another window is in front"), true);
	TWeakObjectPtr<AZSPlayerController> WeakThis(this);
	FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
	{
		if (AZSPlayerController* PC = WeakThis.Get()) { UE_LOG(LogZS, Log, TEXT("PROVE away: paused %d, menu open %d."), PC->IsPaused() ? 1 : 0, PC->IsMenuOpen() ? 1 : 0); PC->CloseAllMenus(); }
		return false;
	}), 1.5f);
#endif
}

void AZSPlayerController::Input_Pause(const FInputActionValue& Value)
{
	const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>();
	if (GS && GS->bShowResults)
	{
		return;
	}
	if (const AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Raid && Raid->IsMissionOver() && !IsMenuOpen())
	{
		return;   // the SEAL mission's end screen has the screen (its own keys leave it)
	}
	// (Escape is the key the foot of every page calls BACK: one page at a time. The pad's Start leaves the menus altogether.)
	if (MenuStack.Num() > 1 && !IsInputKeyDown(EKeys::Gamepad_Special_Right)) { Input_MenuBack(Value); return; }
	if (IsFrontEnd())
	{
		// The main menu is the front-end: Start/Esc steps back to it, never past it.
		if (MenuStack.Num() > 1) { PlayMenuSound(EMenuSound::Back); CloseAllMenus(); }
		return;
	}
	if (IsMenuOpen()) { PlayMenuSound(EMenuSound::Back); CloseAllMenus(); } else { OpenPauseMenu(); }
}

void AZSPlayerController::Input_MenuConfirm(const FInputActionValue& Value)
{
	if (const AZSHUD* Hud = Cast<AZSHUD>(GetHUD()); Hud && Hud->IsDeploying()) { return; }      // (on his way: the menu behind the card still answered)
	// Results screen: continue.
	if (const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>(); GS && GS->bShowResults && !IsMenuOpen())
	{
		if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
		{
			GM->RestartRun();
		}
		return;
	}
	// The SEAL mission's briefing: the next page.
	if (AZSGameMode_Raid* Brief = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Brief && Brief->IsBriefing() && !IsMenuOpen())
	{
		Brief->AdvanceBriefing();
		return;
	}
	if (AZSGameMode_Raid* Ride = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Ride && Ride->IsInsertion() && !IsMenuOpen())
	{
		if (!Ride->HoldsToSkip()) { Ride->SkipInsertion(); }
		return;
	}
	// The SEAL mission's end screen: back to the bunker.
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>(); Raid && Raid->IsMissionOver() && !IsMenuOpen())
	{
		Raid->LeaveEndScreen(false);
		return;
	}
	if (MenuStack.Num() == 0)
	{
		return;
	}
	const int32 Depth = MenuStack.Num();
	FZSMenuPage& Top = MenuStack.Last();
	if (!Top.Items.IsValidIndex(Top.Index) || !Top.Items[Top.Index].bEnabled)
	{
		if (Top.Items.IsValidIndex(Top.Index))
		{
			PlayMenuSound(EMenuSound::Denied);
		}
		return;
	}
	PlayMenuSound(EMenuSound::Select);
	const FString Pressed = Top.Items[Top.Index].Label.ToString();
	const TFunction<void()> Action = Top.Items[Top.Index].OnSelect;   // copy: the callback may change the stack
	if (Action)
	{
		Action();
	}
	// Refresh the page that is now on top (if the callback didn't close / replace it).
	if (MenuStack.Num() > 0 && MenuStack.Num() <= Depth && MenuStack.Last().Refresh)
	{
		FZSMenuPage& Now = MenuStack.Last();
		Now.Refresh(Now);
		Now.Index = FMath::Clamp(Now.Index, 0, FMath::Max(0, Now.Items.Num() - 1));
		// (Putting something on can put a new tile at the head of the page - its colour - and everything moves up by one: the
		// highlight stays on what was pressed, not on whatever has its place now, which a second press would have bought.)
		if (MenuStack.Num() == Depth && !(Now.Items.IsValidIndex(Now.Index) && Now.Items[Now.Index].Label.ToString() == Pressed))
		{
			const int32 At = Now.Items.IndexOfByPredicate([&Pressed](const FZSMenuItem& I) { return I.Label.ToString() == Pressed; });
			if (At != INDEX_NONE) { Now.Index = At; }
		}
	}
}

void AZSPlayerController::RefreshMenu()
{
	if (MenuStack.Num() > 0 && MenuStack.Last().Refresh) { MenuStack.Last().Refresh(MenuStack.Last()); }
}

void AZSPlayerController::ZSRecord(int32 bOn)
{
	if (bOn != 0) { FApp::SetUnfocusedVolumeMultiplier(1.f); UAudioMixerBlueprintLibrary::StartRecordingOutput(this, 60.f); }
	else { UAudioMixerBlueprintLibrary::StopRecordingOutput(this, EAudioRecordingExportType::WavFile, TEXT("raid"), FString()); FApp::SetUnfocusedVolumeMultiplier(0.f); }
}

void AZSPlayerController::ZSWords(float Size) { UZSGameUserSettings::Get()->SubtitleSize = Size; SaveSettings(); }

void AZSPlayerController::ZSBind(const FString& Id, const FString& Name)
{
	UZSInputSet::Rebind(*Id, FKey(*Name));
	GetInputSet()->Remap(this);
	FString All;
	for (const UZSInputSet::FBind& B : UZSInputSet::Binds()) { All += FString::Printf(TEXT(" %s=%s"), B.Id, *UZSInputSet::KeyWord(B.Id)); }
	UE_LOG(LogZS, Log, TEXT("PROVE keys:%s"), *All);
}

void AZSPlayerController::ZSTap(const FString& Name)
{
	const FKey Key(*Name);
	InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Pressed, 1.f));
	InputKey(FInputKeyEventArgs::CreateSimulated(Key, IE_Released, 0.f));
}

void AZSPlayerController::ForgetConfirms()
{
	if (!bConfirmAbandon && !bConfirmRestart && !bConfirmQuit) { return; }
	bConfirmAbandon = bConfirmRestart = bConfirmQuit = false;
	if (MenuStack.Num() > 0 && MenuStack.Last().Refresh) { MenuStack.Last().Refresh(MenuStack.Last()); }
}

void AZSPlayerController::Input_MenuBack(const FInputActionValue& Value)
{
	if (bConfirmAbandon || bConfirmRestart || bConfirmQuit)
	{
		PlayMenuSound(EMenuSound::Back);
		ForgetConfirms();
		return;
	}
	if (MenuStack.Num() > 0 && !MenuStack.Last().bRoot)
	{
		PlayMenuSound(EMenuSound::Back);
		PopMenu();
	}
}

void AZSPlayerController::MoveMenuSelection(int32 Dx, int32 Dy)
{
	const AZSHUD* Hud = Cast<AZSHUD>(GetHUD());
	if (MenuStack.Num() == 0 || MenuStack.Last().Items.Num() == 0 || (Hud && Hud->IsDeploying()))
	{
		return;
	}
	FZSMenuPage& P = MenuStack.Last();
	const int32 N = P.Items.Num();
	const int32 Old = P.Index;
	if (Dx != 0 && P.GridCols == 0 && P.Items.IsValidIndex(Old) && P.Items[Old].OnTurn)
	{
		const TFunction<void(int32)> Turn = P.Items[Old].OnTurn;
		Turn(Dx);
		if (MenuStack.Num() > 0 && MenuStack.Last().Refresh) { ZSRefreshKeepingFocus(MenuStack.Last()); }
		PlayMenuSound(EMenuSound::Move);
		return;
	}
	if (P.GridCols > 0)
	{
		const int32 C = P.GridCols;
		const int32 LastRow = (N - 1) / C;
		if (Dx != 0)
		{
			P.Index = (P.Index + Dx + N) % N;
		}
		else if (Dy > 0)
		{
			// Down a row; off the bottom back to the top of the column (a short last row: its last tile).
			P.Index = P.Index / C < LastRow ? FMath::Min(P.Index + C, N - 1) : P.Index % C;
		}
		else if (Dy < 0)
		{
			P.Index = P.Index >= C ? P.Index - C : FMath::Min(LastRow * C + P.Index % C, N - 1);
		}
	}
	else if (Dy != 0 || (P.bGunBench && Dx != 0))
	{
		P.Index = (P.Index + Dy + Dx + N) % N;   // (the gunsmith's callouts: left / right too)
	}
	if (P.Index != Old) { PlayMenuSound(EMenuSound::Move); }
	bShowMouseCursor = false;      // (the keys or the stick have it now)
	ForgetConfirms();
}

void AZSPlayerController::Input_MenuUp(const FInputActionValue& Value)
{
	MoveMenuSelection(0, -1);
}

void AZSPlayerController::Input_MenuLeft(const FInputActionValue& Value)
{
	MoveMenuSelection(-1, 0);
}

void AZSPlayerController::Input_MenuRight(const FInputActionValue& Value)
{
	MoveMenuSelection(1, 0);
}

void AZSPlayerController::SpinBenchGun(float Yaw, float Roll)
{
	if (!IsMenuOpen())
	{
		return;   // in play the pawn has the look input
	}
	// The page decides what turns: the survivor (locker and gear pages) or the gun on the bench - never the other.
	const FZSMenuPage* Top = GetTopMenu();
	const bool bSurvivor = Top && Top->bTurnSurvivor;
	if (!bSurvivor && !(Top && Top->bShowcase))
	{
		return;
	}
	if (AZSFrontEndGameMode* Front = bSurvivor && !ZSWar::IsOn() ? GetWorld()->GetAuthGameMode<AZSFrontEndGameMode>() : nullptr)
	{
		Front->TurnOperator(-Yaw);
		return;
	}
	for (TActorIterator<AZSStation> It(GetWorld()); It; ++It)
	{
		if (bSurvivor && It->Type == EZSStationType::Character)
		{
			It->TurnSurvivor(-Yaw);   // the survivor turns the way the stick pushes
			return;
		}
		if (!bSurvivor && It->HasWeaponPreview())
		{
			It->SpinWeaponPreview(Yaw, Roll);
			return;
		}
	}
}

void AZSPlayerController::Input_MenuLookMouse(const FInputActionValue& Value)
{
	const FVector2D D = Value.Get<FVector2D>();
	SpinBenchGun(D.X * 0.35f, D.Y * 0.2f);
}

void AZSPlayerController::Input_MenuLookGamepad(const FInputActionValue& Value)
{
	const FVector2D D = Value.Get<FVector2D>();
	const float Dt = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	SpinBenchGun(D.X * 200.f * Dt, -D.Y * 90.f * Dt);
}

void AZSPlayerController::Input_MenuDown(const FInputActionValue& Value)
{
	MoveMenuSelection(0, 1);
}

// ---- Profile debug --------------------------------------------------------------------------

void AZSPlayerController::ZSProfile()
{
	if (const UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this))
	{
		FString Weapons;
		for (const FZSInventoryWeapon& W : P->GetWeapons())
		{
			Weapons += W.ItemId.ToString() + TEXT(" ");
		}
		const FZSLifetimeStats& S = P->GetStats();
		UE_LOG(LogZS, Warning, TEXT("Profile: level %d (%d / %d XP), $%lld, weapons [%s], runs %d wins %d kills %d best round %d, run active %d"),
			P->GetLevel(), P->GetLevelXP(), P->GetXPToNextLevel(), P->GetCash(), *Weapons, S.Runs, S.Wins, S.Kills, S.HighestRound, P->IsRunActive());
	}
}

void AZSPlayerController::ZSResetProfile()
{
	if (UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this)) { P->ResetProfile(); ZSProfile(); }
}

void AZSPlayerController::ZSGiveCash(int32 Amount)
{
	if (UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this)) { P->GiveCash(Amount); ZSProfile(); }
}

void AZSPlayerController::ZSRunCash(int32 Amount)
{
	if (AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
	{
		GS->RunCash += Amount;
		UE_LOG(LogZS, Warning, TEXT("Run cash: %d"), GS->RunCash);
	}
}

void AZSPlayerController::ZSBuyWall(FName ItemId)
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	for (TActorIterator<AZSWallBuy> It(GetWorld()); It; ++It)
	{
		if (It->ItemId == ItemId)
		{
			UE_LOG(LogZS, Warning, TEXT("WallBuy %s: %s"), *It->GetName(), *It->GetInteractPrompt().ToString());
			It->Interact(Char);
			return;
		}
	}
	UE_LOG(LogZS, Warning, TEXT("No wall buy for %s"), *ItemId.ToString());
}

void AZSPlayerController::ZSUseBox()
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	for (TActorIterator<AZSMysteryBox> It(GetWorld()); It; ++It)
	{
		AZSMysteryBox* Box = *It;
		Box->Interact(Char);
		UE_LOG(LogZS, Warning, TEXT("Box: rolling"));
		FTimerHandle H;
		TWeakObjectPtr<AZSMysteryBox> WeakBox = Box;
		GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, WeakBox]()
		{
			if (WeakBox.IsValid())
			{
				UE_LOG(LogZS, Warning, TEXT("Box: %s"), *WeakBox->GetInteractPrompt().ToString());
				WeakBox->Interact(Cast<AZSPlayerCharacter>(GetPawn()));
			}
		}), 4.6f, false);
		return;
	}
}

void AZSPlayerController::ZSUseDoors()
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	for (TActorIterator<AZSBuyDoor> It(GetWorld()); It; ++It)
	{
		if (!It->IsOpen())
		{
			UE_LOG(LogZS, Warning, TEXT("Door %s: %s"), *It->GetName(), *It->GetInteractPrompt().ToString());
			It->Interact(Char);
			UE_LOG(LogZS, Warning, TEXT("Door %s open: %d"), *It->GetName(), It->IsOpen() ? 1 : 0);
		}
	}
}

void AZSPlayerController::ZSWarp(float X, float Y, float Yaw)
{
	APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSWarp), true, P);
	if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 30000.f), FVector(X, Y, -30000.f), ECC_Visibility, Params))
	{
		P->TeleportTo(Hit.ImpactPoint + FVector(0.f, 0.f, 100.f), P->GetActorRotation());
		if (Yaw > -999.f) { SetControlRotation(FRotator(-4.f, Yaw, 0.f)); }   // given: look that way (dev shots)
		if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(P); C && C->GetZSMovement()) { C->GetZSMovement()->SetPlayAnchor(Hit.ImpactPoint); }
		UE_LOG(LogZS, Log, TEXT("Warped to %s"), *Hit.ImpactPoint.ToCompactString());
	}
}

void AZSPlayerController::ZSRaid(const FString& What, float A, float B, float C)
{
#if !UE_BUILD_SHIPPING
	if (AZSGameMode_Raid* Raid = GetWorld()->GetAuthGameMode<AZSGameMode_Raid>())
	{
		Raid->DevCommand(this, What, A, B, C);
	}
	else if (What == TEXT("press") && FSlateApplication::IsInitialized())
	{
		// (The menus: the pad's A, 1 its B, 2 down, 3 up, through the window as a real press comes.)
		const FKey Keys[] = { EKeys::Gamepad_FaceButton_Bottom, EKeys::Gamepad_FaceButton_Right, EKeys::Gamepad_DPad_Down, EKeys::Gamepad_DPad_Up };
		const FKeyEvent Press(Keys[FMath::Clamp(FMath::RoundToInt32(A), 0, 3)], FModifierKeysState(), 0, false, 0, 0);
		const FString Was = MenuStack.Num() ? MenuStack.Last().Title.ToString() : FString(TEXT("no menu"));
		FSlateApplication::Get().ProcessKeyDownEvent(Press);
		FTimerHandle Up;
		TWeakObjectPtr<AZSPlayerController> Me(this);
		GetWorldTimerManager().SetTimer(Up, FTimerDelegate::CreateLambda([Press, Was, Me]()
		{
			if (FSlateApplication::IsInitialized()) { FSlateApplication::Get().ProcessKeyUpEvent(Press); }
			if (Me.IsValid()) { UE_LOG(LogZS, Log, TEXT("Menu press %s: '%s' -> '%s' row %d"), *Press.GetKey().ToString(), *Was, Me->MenuStack.Num() ? *Me->MenuStack.Last().Title.ToString() : TEXT("no menu"), Me->MenuStack.Num() ? Me->MenuStack.Last().Index : -1); }
		}), 0.12f, false);
	}
#endif
}

void AZSPlayerController::ZSWar(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	if (AZSGameMode_War* War = GetWorld()->GetAuthGameMode<AZSGameMode_War>())
	{
		War->WarCommand(What, A);
	}
#endif
}

void AZSPlayerController::ZSExert(float Amount)
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetZSMovement())
	{
		C->GetZSMovement()->Exertion = FMath::Clamp(Amount, 0.f, 1.f);
	}
}

void AZSPlayerController::ZSAim(int32 bHold)
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetWeaponComponent())
	{
		C->GetWeaponComponent()->SetADSHeld(bHold != 0);
	}
}

void AZSPlayerController::ZSHerd()
{
	int32 Lurk = 0, Look = 0, Chase = 0, Watch = 0, Grab = 0;
	float NearLook = -1.f;
	const UZSPackSubsystem* Pack = GetWorld()->GetSubsystem<UZSPackSubsystem>();
	const FVector Me = GetPawn() ? GetPawn()->GetActorLocation() : FVector::ZeroVector;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead()) { continue; }
		if (It->IsInvestigating())
		{
			++Look;
			const float D = FVector::Dist2D(It->GetActorLocation(), Me) / 100.f;
			NearLook = NearLook < 0.f ? D : FMath::Min(NearLook, D);
		}
		else if (It->IsLurking()) { ++Lurk; }
		else { ++Chase; }
		if (Pack && Pack->IsStalking(*It)) { ++Watch; }
		if (It->IsGrabbing()) { ++Grab; }
	}
	UE_LOG(LogZS, Log, TEXT("ZSHerd: t=%.0f lurking=%d investigating=%d (nearest %.0f m) hunting=%d watching=%d grabbing=%d trailmarks=%d exposedhits=%d phase=%s"),
		GetWorld()->GetTimeSeconds(), Lurk, Look, NearLook, Chase, Watch, Grab, AZSZombieBase::TrailMarks, AZSZombieBase::ExposedHits,
		Pack && Pack->IsGathering() ? TEXT("gather") : (Pack && Pack->IsRushing() ? TEXT("rush") : TEXT("hunt")));
}

void AZSPlayerController::ZSMelee()
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetWeaponComponent())
	{
		UE_LOG(LogZS, Log, TEXT("ZSMelee: grabbed=%d"), C->IsGrabbed() ? 1 : 0);
		C->GetWeaponComponent()->RequestMelee();
	}
}

void AZSPlayerController::ZSDash()
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		UE_LOG(LogZS, Log, TEXT("ZSDash: grabbed=%d"), C->IsGrabbed() ? 1 : 0);
		C->DevDash();
	}
}

void AZSPlayerController::ZSSlide()
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetZSMovement())
	{
		UZSMovementComponent* Move = C->GetZSMovement();
		UE_LOG(LogZS, Log, TEXT("ZSSlide: speed %.0f sprinting=%d"), C->GetVelocity().Size2D(), Move->IsSprinting() ? 1 : 0);
		Move->HandleCrouchPressed(false);
		FTimerHandle Up;
		GetWorldTimerManager().SetTimer(Up, FTimerDelegate::CreateWeakLambda(Move, [Move]() { Move->HandleCrouchReleased(false); }), 0.9f, false);
	}
}

void AZSPlayerController::ZSDrop(float Height)
{
	if (ACharacter* P = Cast<ACharacter>(GetPawn()))
	{
		// Thrown up rather than teleported (a teleport into the air trips the out-of-bounds guard): what goes up at
		// this speed comes down at it.
		const float Gravity = FMath::Abs(P->GetCharacterMovement()->GetGravityZ());
		P->LaunchCharacter(FVector(0.f, 0.f, FMath::Sqrt(2.f * Gravity * FMath::Clamp(Height, 100.f, 3000.f))), false, true);
		UE_LOG(LogZS, Log, TEXT("ZSDrop: %.0f cm"), Height);
	}
}

void AZSPlayerController::ZSNoise(float Radius)
{
	if (!GetPawn())
	{
		return;
	}
	ZSHerd();
	AZSZombieBase::AlertNoise(GetWorld(), GetPawn()->GetActorLocation(), Radius);
	UE_LOG(LogZS, Log, TEXT("ZSNoise: %.0f m noise"), Radius / 100.f);
	ZSHerd();
}

void AZSPlayerController::ZSBreath(int32 bHold)
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetWeaponComponent())
	{
		C->GetWeaponComponent()->SetBreathInput(bHold != 0);
		UE_LOG(LogZS, Log, TEXT("ZSBreath %d: sway %.3f deg, air %.2f"), bHold, C->GetWeaponComponent()->GetAimSwayAmount(), C->GetWeaponComponent()->GetBreathLeft());
	}
}

void AZSPlayerController::ZSRun(float Seconds)
{
	const double End = GetWorld()->GetTimeSeconds() + FMath::Clamp(Seconds, 0.5f, 60.f);
	TSharedRef<double> NextLog = MakeShared<double>(0.0);
	GetWorldTimerManager().SetTimer(DevRunTimer, FTimerDelegate::CreateWeakLambda(this, [this, End, NextLog]()
	{
		AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn());
		UZSMovementComponent* Move = C ? C->GetZSMovement() : nullptr;
		const double Now = GetWorld()->GetTimeSeconds();
		if (!Move || Now >= End)
		{
			if (Move) { Move->SetSprintInput(false); }
			GetWorldTimerManager().ClearTimer(DevRunTimer);
			return;
		}
		C->AddMovementInput(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector(), 1.f);
		Move->SetSprintInput(true);
		if (Now >= *NextLog)
		{
			*NextLog = Now + 0.5;
			UE_LOG(LogZS, Log, TEXT("ZSRun: speed=%.0f cm/s tac=%d ready=%.2f exertion=%.2f fov=%.1f"), C->GetVelocity().Size2D(), Move->IsTacSprinting() ? 1 : 0,
				Move->GetTacSprintReady(), Move->GetExertion(), PlayerCameraManager ? PlayerCameraManager->GetFOVAngle() : 0.f);
		}
	}), 0.01f, true);
}

void AZSPlayerController::ZSTacSprint()
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()); C && C->GetZSMovement())
	{
		C->GetZSMovement()->SetSprintInput(true);
		const bool bStarted = C->GetZSMovement()->TryTacticalSprint();
		UE_LOG(LogZS, Log, TEXT("ZSTacSprint: %s (speed now %.0f cm/s)"), bStarted ? TEXT("started") : TEXT("refused"), C->GetVelocity().Size2D());
	}
}

void AZSPlayerController::ZSCallout(int32 Kind)
{
#if !UE_BUILD_SHIPPING
	AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>();
	if (!GM) { return; }
	switch (Kind)
	{
	case 0: GM->Announce(TEXT("DoubleKill"), NSLOCTEXT("ZS", "Ann_Double", "DOUBLE KILL"), 1, FText::FromString(TEXT("+50 XP"))); break;
	case 1: GM->Announce(TEXT("TripleKill"), NSLOCTEXT("ZS", "Ann_Triple", "TRIPLE KILL"), 2, FText::FromString(TEXT("+100 XP"))); break;
	case 2: GM->Announce(TEXT("Excommunicated"), NSLOCTEXT("ZS", "Ann_Excommunicated", "EXCOMMUNICATED"), 6, FText::FromString(TEXT("+400 XP"))); break;
	case 3: GM->Announce(TEXT("Horde"), NSLOCTEXT("ZS", "HordeInbound", "HORDE INBOUND"), 4, FText::FromString(TEXT("FROM THE NORTH-EAST - FIND A CORRIDOR"))); break;
	case 4: GM->Announce(TEXT("Exotic"), NSLOCTEXT("ZS", "AnnExotic", "EXOTIC DROP"), 6, FText::FromString(TEXT("EXOTIC M4 TACTICAL  GS 480"))); break;
	default: GM->Announce(TEXT("Headshot"), NSLOCTEXT("ZS", "Ann_Headshot", "HEADSHOT"), 1); break;
	}
#endif
}

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<int32> CVarPausePress(TEXT("zs.Test.PausePress"), 0, TEXT("Tests: the row of the pause menu that \"ZSPause N\" presses while it is open (1 = the second), plus 100 for every press (204 = the fifth row, twice)."));
#endif

void AZSPlayerController::ZSPause(float ResumeAfter)
{
	Input_Pause(FInputActionValue());
#if !UE_BUILD_SHIPPING
	// (Tests: the -ZSAutoSteps run on world timers, which stop with the game - a test that paused never came back. "ZSPause 3"
	// picks RESUME on the real clock instead, through the menu as a player would. QA round 5.)
	if (ResumeAfter > 0.f)
	{
		TWeakObjectPtr<AZSPlayerController> WeakThis(this);
		if (const int32 Press = CVarPausePress.GetValueOnGameThread(); Press > 0)
		{
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis, Press](float)
			{
				if (AZSPlayerController* PC = WeakThis.Get()) { for (int32 i = 0; i < FMath::Max(1, Press / 100); ++i) { PC->ZSMenuPick(Press % 100, 1); } }
				return false;
			}), ResumeAfter * 0.2f);
		}
		if (ResumeAfter >= 1.f)
		{
			// (And a picture of the menu once it has slid in: a "shot" in the same step as ZSPause caught its first frame, empty.)
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
			{
				if (AZSPlayerController* PC = WeakThis.Get()) { PC->ConsoleCommand(TEXT("HighResShot 1")); }
				return false;
			}), ResumeAfter * 0.5f);
		}
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakThis](float)
		{
			if (AZSPlayerController* PC = WeakThis.Get())
			{
				const bool bWas = PC->IsPaused();
				if (bWas)
				{
					PC->ZSMenuPick(0, 1);   // (RESUME, the pause menu's first row; nothing picked if it was closed already)
				}
				UE_LOG(LogZS, Log, TEXT("ZSPause: RESUME picked on the real clock - the game was %s, now %s."),
					bWas ? TEXT("paused") : TEXT("running"), PC->IsPaused() ? TEXT("paused") : TEXT("running"));
			}
			return false;
		}), ResumeAfter);
	}
#endif
}

void AZSPlayerController::ZSInspect()
{
	const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSWeaponComponent* Weapons = Char ? Char->GetWeaponComponent() : nullptr;
	UE_LOG(LogZS, Log, TEXT("Dev: inspect %s"), Weapons && Weapons->Inspect() ? TEXT("started") : TEXT("refused"));
}

void AZSPlayerController::ZSBenchSpin(float Yaw, float Roll)
{
	SpinBenchGun(Yaw, Roll);
}

void AZSPlayerController::ZSMenuBack()
{
	Input_MenuBack(FInputActionValue());
}

void AZSPlayerController::ZSMenuPick(int32 Index, int32 bSelect)
{
	if (MenuStack.Num() == 0 || !MenuStack.Last().Items.IsValidIndex(Index))
	{
		UE_LOG(LogZS, Warning, TEXT("ZSMenuPick: no row %d"), Index);
		return;
	}
	MenuStack.Last().Index = Index;
	UE_LOG(LogZS, Log, TEXT("ZSMenuPick %d on %s: %s"), Index, *MenuStack.Last().Title.ToString(), *MenuStack.Last().Items[Index].Label.ToString());
	if (bSelect)
	{
		Input_MenuConfirm(FInputActionValue());
	}
}

void AZSPlayerController::ZSTowerView(int32 View)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	const AZSExfilTower* T = GM ? GM->GetTower() : nullptr;
	APawn* P = GetPawn();
	if (!T || !P)
	{
		UE_LOG(LogZS, Warning, TEXT("ZSTowerView: no exfil building"));
		return;
	}
	const float H = AZSExfilTower::Half;
	FVector At, LookAt;
	switch (View)
	{
	case 1: At = T->RoofPoint(-H + 100.f, -(H + 128.f)); LookAt = T->RampFoot(-1); break;
	case 2: At = T->RampFoot(1) + T->GetActorForwardVector() * 300.f; LookAt = T->RoofPoint(-H + 100.f, H + 128.f); break;
	case 3: At = T->RoofPoint(-H - 1400.f, -900.f) + FVector(0.f, 0.f, 500.f); LookAt = T->RoofPoint(0.f, 0.f) - FVector(0.f, 0.f, 300.f); break;
	case 4: At = T->RoofPoint(-100.f, 0.f); LookAt = T->RoofPoint(3000.f, 0.f) - FVector(0.f, 0.f, 600.f); break;
	default: At = T->RoofPoint(H + 2200.f, -1100.f); LookAt = T->RoofPoint(0.f, 0.f) - FVector(0.f, 0.f, 250.f); break;
	}
	if (View == 0 || View == 2)
	{
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSTowerView), true, P);
		if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.f, 0.f, 3000.f), At - FVector(0.f, 0.f, 3000.f), ECC_Visibility, Params))
		{
			At = Hit.ImpactPoint;
		}
	}
	const FRotator Look = (LookAt - (At + FVector(0.f, 0.f, 160.f))).Rotation();
	P->TeleportTo(At + FVector(0.f, 0.f, 95.f), FRotator(0.f, Look.Yaw, 0.f), false, View == 3);
	if (View == 3)
	{
		if (ACharacter* C = Cast<ACharacter>(P)) { C->GetCharacterMovement()->SetMovementMode(MOVE_Flying); }
	}
	SetControlRotation(Look);
	UE_LOG(LogZS, Log, TEXT("ZSTowerView %d at %s"), View, *At.ToCompactString());
}

void AZSPlayerController::ZSTour(float Interval)
{
	GetWorldTimerManager().ClearTimer(TourTimer);
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	if (Interval <= 0.f || !GM)
	{
		return;
	}
	GetWorldTimerManager().SetTimer(TourTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		const AZSGameMode_Expedition* G = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
		if (!G || !GetPawn())
		{
			return;
		}
		for (int32 Try = 0; Try < 40; ++Try)
		{
			const float In = G->AreaInset(3000.f);
			const float X = FMath::FRandRange(G->OperationMin.X + In, G->OperationMax.X - In);
			const float Y = FMath::FRandRange(G->OperationMin.Y + In, G->OperationMax.Y - In);
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSTour), false, GetPawn());
			// Open ground only (the landscape, low): a street or a yard, not a roof or a hilltop.
			if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 30000.f), FVector(X, Y, -30000.f), ECC_Visibility, Params)
				&& Hit.GetActor() && Hit.ImpactNormal.Z > 0.9f
				&& (Hit.GetActor()->GetClass()->GetName().Contains(TEXT("Landscape")) ? Hit.ImpactPoint.Z < 600.f : Hit.ImpactPoint.Z < 350.f))   // street level on a city without a landscape
			{
				ZSWarp(X, Y);
				UE_LOG(LogZS, Log, TEXT("Tour: stop at %s"), *Hit.ImpactPoint.ToCompactString());
				return;
			}
		}
	}), Interval, true);
}

void AZSPlayerController::ZSLootWarp(int32 MinTier)
{
	APawn* P = GetPawn();
	if ((MinTier == -4 || MinTier == -5) && P)
	{
		// -4: 4 m out from the nearest stash house's door, looking in.
		const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
		const AZSLootHouse* Best = nullptr;
		for (const TWeakObjectPtr<AZSLootHouse>& H : GM ? GM->GetHouses() : TArray<TWeakObjectPtr<AZSLootHouse>>())
		{
			if (H.IsValid() && (!Best || FVector::DistSquared(H->GetActorLocation(), P->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), P->GetActorLocation())))
			{
				Best = H.Get();
			}
		}
		if (!Best) { return; }
		// -5: inside, in the front room by the door, looking at the back.
		const FVector Stand = MinTier == -5 ? Best->InteriorPoint(AZSLootHouse::HalfX - 90.f, 0.f) : Best->GetDoor() + Best->GetActorForwardVector() * 300.f;
		if (MinTier == -5)
		{
			P->TeleportTo(Stand + FVector(0.f, 0.f, 100.f), P->GetActorRotation());   // under the roof (ZSWarp drops from the sky)
		}
		else
		{
			ZSWarp(Stand.X, Stand.Y);
		}
		SetControlRotation(FRotator(-4.f, MinTier == -5 ? (-Best->GetActorForwardVector()).Rotation().Yaw : (Best->GetDoor() - Stand).Rotation().Yaw, 0.f));
		UE_LOG(LogZS, Log, TEXT("LootWarp: stash house at %s"), *Best->GetActorLocation().ToCompactString());
		return;
	}
	if (MinTier == -3 && P)
	{
		// -3: 2.4 m in front of the nearest unsearched container (military crates and lockers first), looking at it.
		const AZSLootCrate* Best = nullptr;
		float BestScore = TNumericLimits<float>::Max();
		for (const TWeakObjectPtr<AZSLootCrate>& W : AZSLootCrate::GetAll())
		{
			const AZSLootCrate* C = W.Get();
			if (!C || C->IsOpened()) { continue; }
			const float Score = FVector::Dist(C->GetActorLocation(), P->GetActorLocation()) / (C->GetKind() > 0 ? 3.f : 1.f);
			if (Score < BestScore) { BestScore = Score; Best = C; }
		}
		if (!Best) { return; }
		for (int32 i = 0; i < 12; ++i)
		{
			const FVector Dir = FRotator(0.f, Best->GetActorRotation().Yaw + 90.f + i * 30.f, 0.f).Vector();
			const FVector Stand = Best->GetActorLocation() + Dir * 240.f + FVector(0.f, 0.f, 60.f);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSCrateWarp), false, P);
			Params.AddIgnoredActor(Best);
			if (!GetWorld()->LineTraceTestByChannel(Best->GetActorLocation() + FVector(0.f, 0.f, 40.f), Stand, ECC_Visibility, Params))
			{
				ZSWarp(Stand.X, Stand.Y);
				SetControlRotation((Best->GetActorLocation() - P->GetPawnViewLocation()).Rotation());
				break;
			}
		}
		UE_LOG(LogZS, Log, TEXT("LootWarp: %s at %s"), *Best->GetKindName().ToString(), *Best->GetActorLocation().ToCompactString());
		return;
	}
	if (MinTier == -2 && P)
	{
		// -2: stand 9 m off the nearest street fire and look at it.
		const AActor* Best = nullptr;
		for (TActorIterator<AZSFireSpot> It(GetWorld()); It; ++It)
		{
			if (!Best || FVector::DistSquared(It->GetActorLocation(), P->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), P->GetActorLocation())) { Best = *It; }
		}
		if (!Best) { return; }
		for (int32 i = 0; i < 8; ++i)
		{
			const FVector Stand = Best->GetActorLocation() + FRotator(0.f, i * 45.f, 0.f).Vector() * 900.f + FVector(0.f, 0.f, 100.f);
			FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSFireWarp), false, P);
			if (!GetWorld()->LineTraceTestByChannel(Best->GetActorLocation() + FVector(0.f, 0.f, 100.f), Stand, ECC_Visibility, Params))
			{
				ZSWarp(Stand.X, Stand.Y);
				SetControlRotation((Best->GetActorLocation() + FVector(0.f, 0.f, 150.f) - P->GetPawnViewLocation()).Rotation());
				break;
			}
		}
		UE_LOG(LogZS, Log, TEXT("LootWarp: fire at %s"), *Best->GetActorLocation().ToCompactString());
		return;
	}
	if (MinTier < 0)
	{
		// -1: the second-nearest ammo cache (the nearest is the LZ's).
		const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
		TArray<const AActor*> Caches;
		for (const TWeakObjectPtr<AActor>& W : GM ? GM->GetSupplyCaches() : TArray<TWeakObjectPtr<AActor>>()) { if (W.IsValid()) { Caches.Add(W.Get()); } }
		if (!P || Caches.Num() < 2) { return; }
		Caches.Sort([P](const AActor& A, const AActor& B) { return FVector::DistSquared(A.GetActorLocation(), P->GetActorLocation()) < FVector::DistSquared(B.GetActorLocation(), P->GetActorLocation()); });
		const AActor* Crate = Caches[1];
		const FVector Stand = Crate->GetActorLocation() + Crate->GetActorForwardVector() * 450.f;
		ZSWarp(Stand.X, Stand.Y);
		SetControlRotation((Crate->GetActorLocation() + FVector(0.f, 0.f, 40.f) - P->GetPawnViewLocation()).Rotation());
		UE_LOG(LogZS, Log, TEXT("LootWarp: ammo cache at %s"), *Crate->GetActorLocation().ToCompactString());
		return;
	}
	// 9: the nearest of the operation's own (regional) finds, any tier.
	const bool bRegional = MinTier == 9;
	const AZSLootItem* Best = nullptr;
	float BestD = TNumericLimits<float>::Max();
	for (const TWeakObjectPtr<AZSLootItem>& W : AZSLootItem::GetAll())
	{
		const AZSLootItem* V = W.Get();
		const ZSValuableCatalog::FEntry* VE = V ? ZSValuableCatalog::Find(V->GetValuable().Id) : nullptr;
		if (P && V && (bRegional ? (VE && VE->Region) : V->GetValuable().Tier >= MinTier))
		{
			const float D = FVector::DistSquared(V->GetActorLocation(), P->GetActorLocation());
			if (D < BestD) { BestD = D; Best = V; }
		}
	}
	if (!Best || !P)
	{
		return;
	}
	// Step back from it along an open line (try a few directions), then look at it.
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Dir = FRotator(0.f, i * 45.f, 0.f).Vector();
		const FVector Stand = Best->GetActorLocation() + Dir * (bRegional ? 200.f : 300.f) + FVector(0.f, 0.f, 60.f);
		FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSLootWarp), false, P);
		if (!GetWorld()->LineTraceTestByChannel(Best->GetActorLocation() + FVector(0.f, 0.f, 60.f), Stand, ECC_Visibility, Params))
		{
			ZSWarp(Stand.X, Stand.Y);
			SetControlRotation((Best->GetActorLocation() - (P->GetActorLocation() + FVector(0.f, 0.f, 60.f))).Rotation());
			UE_LOG(LogZS, Log, TEXT("LootWarp: %s ($%d, tier %d) at %s"), *Best->GetValuable().Name, Best->GetValuable().Value, Best->GetValuable().Tier, *Best->GetActorLocation().ToCompactString());
			return;
		}
	}
}

void AZSPlayerController::ZSTakeLoot()
{
	APawn* P = GetPawn();
	AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(P);
	for (const TWeakObjectPtr<AZSLootItem>& W : AZSLootItem::GetAll())
	{
		AZSLootItem* V = W.Get();
		if (C && V && FVector::Dist(V->GetActorLocation(), P->GetActorLocation()) < 900.f && V->CanInteract(C))
		{
			V->Interact(C);
			return;
		}
	}
	UE_LOG(LogZS, Warning, TEXT("ZSTakeLoot: nothing within 9 m"));
}

void AZSPlayerController::ZSGoCheckpoint(int32 Index, int32 Side)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	APawn* P = GetPawn();
	if (!GM || !P || !GM->GetCheckpoints().IsValidIndex(Index))
	{
		UE_LOG(LogZS, Warning, TEXT("ZSGoCheckpoint: no checkpoint %d (%d placed)"), Index, GM ? GM->GetCheckpoints().Num() : 0);
		return;
	}
	const FVector C = GM->GetCheckpoints()[Index];
	const FVector Along = FRotator(0.f, GM->GetCheckpointAxes()[Index] + (Side ? 180.f : 0.f), 0.f).Vector();
	const FVector At = C + Along * 1400.f + FVector(0.f, 0.f, 120.f);
	P->TeleportTo(At, P->GetActorRotation());
	SetControlRotation(((C + FVector(0.f, 0.f, 60.f)) - (At + FVector(0.f, 0.f, 60.f))).Rotation() + FRotator(-8.f, 0.f, 0.f));
	UE_LOG(LogZS, Log, TEXT("ZSGoCheckpoint %d: centre %s"), Index, *C.ToCompactString());
}

void AZSPlayerController::ZSGoJam(int32 Index, int32 Side)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	APawn* P = GetPawn();
	if (!GM || !P || !GM->GetJams().IsValidIndex(Index))
	{
		UE_LOG(LogZS, Warning, TEXT("ZSGoJam: no jam %d (%d placed)"), Index, GM ? GM->GetJams().Num() : 0);
		return;
	}
	const FVector C = GM->GetJams()[Index];
	const FVector Along = FRotator(0.f, GM->GetJamAxes()[Index] + (Side ? 180.f : 0.f), 0.f).Vector();
	const FVector At = C + Along * 1600.f + FVector(0.f, 0.f, 120.f);
	P->TeleportTo(At, P->GetActorRotation());
	SetControlRotation(((C + FVector(0.f, 0.f, 60.f)) - (At + FVector(0.f, 0.f, 60.f))).Rotation() + FRotator(-6.f, 0.f, 0.f));
	UE_LOG(LogZS, Log, TEXT("ZSGoJam %d: centre %s"), Index, *C.ToCompactString());
}

void AZSPlayerController::ZSGoBlood(int32 Index)
{
	const AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>();
	APawn* P = GetPawn();
	// A negative index: a rubble heap instead (-1 the first), seen from further out.
	const bool bHeap = Index < 0;
	const int32 I = bHeap ? -Index - 1 : Index;
	const TArray<FVector>* Spots = GM ? (bHeap ? &GM->GetHeapSpots() : &GM->GetBloodScenes()) : nullptr;
	if (!GM || !P || !Spots->IsValidIndex(I))
	{
		UE_LOG(LogZS, Warning, TEXT("ZSGoBlood: no %s %d (%d placed)"), bHeap ? TEXT("heap") : TEXT("scene"), I, Spots ? Spots->Num() : 0);
		return;
	}
	const FVector C = (*Spots)[I];
	const FVector Out = (bHeap ? GM->GetHeapOut() : GM->GetBloodSceneOut())[I];
	const FVector At = C + (Out * (bHeap ? 800.f : 400.f)).RotateAngleAxis(bHeap ? 30.f : 0.f, FVector::UpVector) + FVector(0.f, 0.f, 120.f);
	P->TeleportTo(At, P->GetActorRotation());
	SetControlRotation(((C + FVector(0.f, 0.f, 50.f)) - (At + FVector(0.f, 0.f, 60.f))).Rotation());
	UE_LOG(LogZS, Log, TEXT("ZSGoBlood %d: %s"), Index, *C.ToCompactString());
}

void AZSPlayerController::ZSFaceCrows()
{
	APawn* P = GetPawn();
	for (TActorIterator<AZSCityLife> It(GetWorld()); P && It; ++It)
	{
		FVector Crow;
		if (It->GetNearestCrow(P->GetPawnViewLocation(), Crow))
		{
			SetControlRotation((Crow - P->GetPawnViewLocation()).Rotation());
			UE_LOG(LogZS, Log, TEXT("FaceCrows: nearest crow %.0f m"), FVector::Dist(Crow, P->GetPawnViewLocation()) / 100.f);
			return;
		}
	}
	UE_LOG(LogZS, Log, TEXT("FaceCrows: none"));
}

void AZSPlayerController::ZSFaceLurker()
{
	APawn* P = GetPawn();
	const AZSZombieBase* Best = nullptr;
	int32 Lurking = 0, Hunting = 0;
	for (TActorIterator<AZSZombieBase> It(GetWorld()); P && It; ++It)
	{
		if (It->IsDead()) { continue; }
		if (!It->IsLurking()) { ++Hunting; continue; }
		++Lurking;
		if (!Best || FVector::DistSquared(It->GetActorLocation(), P->GetActorLocation()) < FVector::DistSquared(Best->GetActorLocation(), P->GetActorLocation()))
		{
			Best = *It;
		}
	}
	UE_LOG(LogZS, Log, TEXT("FaceLurker: %d lurking, %d hunting%s"), Lurking, Hunting, Best ? *FString::Printf(TEXT(", nearest %.0f m"), FVector::Dist(Best->GetActorLocation(), P->GetActorLocation()) / 100.f) : TEXT(""));
	if (Best && P)
	{
		SetControlRotation((Best->GetActorLocation() - P->GetPawnViewLocation()).Rotation());
	}
}

void AZSPlayerController::ZSDie()
{
	if (APawn* P = GetPawn())
	{
		UGameplayStatics::ApplyDamage(P, 100000.f, this, P, nullptr);
	}
}

void AZSPlayerController::ZSExfil()
{
	if (AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>())
	{
		GM->CallExfil(true);   // dev: even before the objective is done
	}
}

void AZSPlayerController::ZSAddValue(int32 Value)
{
	if (AZSGameMode_Expedition* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Expedition>(); GM && GetPawn())
	{
		FZSValuable V;
		V.Id = TEXT("Debug");
		V.Name = TEXT("Test valuable");
		V.Value = FMath::Max(1, Value);
		V.Tier = 2;
		GM->AddValuable(V, GetPawn()->GetActorLocation());
	}
}

void AZSPlayerController::ZSHeightMap(int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Step)
{
	Step = FMath::Max(Step, 50);
	FString Out = FString::Printf(TEXT("x %d..%d y %d..%d step %d  (floor z in dm; '.' = no hit; '~' = water/below -300)\n"), X0, X1, Y0, Y1, Step);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSHeightMap), true, GetPawn());
	for (int32 Y = Y0; Y <= Y1; Y += Step)
	{
		Out += FString::Printf(TEXT("%6d "), Y);
		for (int32 X = X0; X <= X1; X += Step)
		{
			FHitResult Hit;
			if (GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, 20000.f), FVector(X, Y, -5000.f), ECC_Visibility, Params))
			{
				Out += Hit.ImpactPoint.Z < -300.f ? TEXT("    ~") : FString::Printf(TEXT("%5d"), FMath::RoundToInt(Hit.ImpactPoint.Z / 10.f));
			}
			else
			{
				Out += TEXT("    .");
			}
		}
		Out += TEXT("\n");
	}
	const FString Path = FPaths::ProjectSavedDir() / TEXT("ZSHeightMap.txt");
	FFileHelper::SaveStringToFile(Out, *Path);
	UE_LOG(LogZS, Warning, TEXT("Height map written to %s"), *Path);
}

void AZSPlayerController::ZSThumb()
{
#if UE_BUILD_SHIPPING
	return;
#endif
	if (AHUD* H = GetHUD()) { H->bShowHUD = false; }
	if (APawn* P = GetPawn())
	{
		TArray<AActor*> Attached;
		P->GetAttachedActors(Attached, true, true);
		for (AActor* A : Attached) { if (A) { A->SetActorHiddenInGame(true); } }
		P->SetActorHiddenInGame(true);
	}
}

void AZSPlayerController::ZSFloorMap(int32 X0, int32 X1, int32 Y0, int32 Y1, int32 Step, int32 TopZ)
{
#if UE_BUILD_SHIPPING
	return;
#endif
	Step = FMath::Max(Step, 25);
	if (int64(X1 - X0) / Step * (int64(Y1 - Y0) / Step) > 250000) { return; }   // keep it to a sane grid
	FString Out = FString::Printf(TEXT("x %d..%d y %d..%d step %d top %d  (floor z in dm with 180 cm headroom; '.' = none)\n"), X0, X1, Y0, Y1, Step, TopZ);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(ZSFloorMap), true, GetPawn());
	for (int32 X = X0; X <= X1; X += Step)
	{
		Out += FString::Printf(TEXT("%6d "), X);
		for (int32 Y = Y0; Y <= Y1; Y += Step)
		{
			FHitResult Hit, Up;
			const bool bFloor = GetWorld()->LineTraceSingleByChannel(Hit, FVector(X, Y, TopZ), FVector(X, Y, TopZ - 1500.f), ECC_Visibility, Params)
				&& Hit.ImpactNormal.Z > 0.75f
				&& !GetWorld()->LineTraceSingleByChannel(Up, Hit.ImpactPoint + FVector(0, 0, 15), Hit.ImpactPoint + FVector(0, 0, 185), ECC_Visibility, Params);
			Out += bFloor ? FString::Printf(TEXT("%4d"), FMath::RoundToInt(Hit.ImpactPoint.Z / 10.f)) : FString(TEXT("   ."));
		}
		Out += TEXT("\n");
	}
	const FString Path = FPaths::ProjectSavedDir() / FString::Printf(TEXT("ZSFloorMap_%d.txt"), TopZ);
	FFileHelper::SaveStringToFile(Out, *Path);
	UE_LOG(LogZS, Warning, TEXT("Floor map written to %s"), *Path);
}

void AZSPlayerController::ZSPrestige(int32 Rank)
{
	UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this);
	if (!P) { return; }
	if (Rank < 0)
	{
		FText Msg;
		P->DoPrestige(Msg);
		UE_LOG(LogZS, Warning, TEXT("%s"), *Msg.ToString());
	}
	else
	{
		P->SetPrestigeDebug(Rank);
	}
	ZSProfile();
}

void AZSPlayerController::ZSGiveXP(int32 Amount)
{
	if (UZSProfileSubsystem* P = UZSProfileSubsystem::Get(this)) { P->GiveXP(Amount); ZSProfile(); }
}

void AZSPlayerController::ZSWinRun()
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		GM->EndRun(EZSRunOutcome::Won);
	}
}

void AZSPlayerController::ZSShoulder()
{
	if (AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		Char->SwapShoulder();
	}
}

void AZSPlayerController::ZSProne(int32 Action)
{
	if (AZSPlayerCharacter* C = Cast<AZSPlayerCharacter>(GetPawn()))
	{
		C->SetProne(Action == 1, Action == 2);
		const UZSPlayerBodyAnimInstance* Body = C->GetBodyAnim();
		UE_LOG(LogZS, Log, TEXT("ZSProne %d: prone %d, crouched %d, clips %d"), Action, C->IsProne() ? 1 : 0, C->bIsCrouched ? 1 : 0, Body && Body->HasProne() ? 1 : 0);
	}
}

void AZSPlayerController::ZSCover(int32 Action)
{
	AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetPawn());
	UZSCoverComponent* Cover = Char ? Char->GetCover() : nullptr;
	if (!Cover)
	{
		return;
	}
	bool bOk = false;
	switch (Action)
	{
	case 0: bOk = Cover->TryEnterCover(FRotator(0.f, GetControlRotation().Yaw, 0.f).Vector()); break;
	case 1: Cover->ExitCover(); bOk = true; break;
	case 2: bOk = Cover->TryVault(); break;
	case 3: bOk = Cover->TryCoverToCover(); break;   // (round 4: cover to cover, toward where the camera looks)
	default: break;
	}
	UE_LOG(LogZS, Warning, TEXT("ZSCover %d: %s (in cover %d, low %d, edge %d)"), Action, bOk ? TEXT("ok") : TEXT("nothing"),
		Cover->IsInCover() ? 1 : 0, Cover->IsLowCover() ? 1 : 0, Cover->IsAtEdge() ? 1 : 0);
}

void AZSPlayerController::ZSProbe()
{
	const APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	FCollisionQueryParams Params(TEXT("ZSProbe"), false, P);
	const FVector Eye = P->GetActorLocation() + FVector(0.f, 0.f, 40.f);
	FHitResult Hit;
	const float ProbeFloorZ = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye - FVector(0, 0, 1000), ECC_Visibility, Params) ? Hit.ImpactPoint.Z : -1.f;
	const float CeilZ = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + FVector(0, 0, 2000), ECC_Visibility, Params) ? Hit.ImpactPoint.Z : -1.f;
	FString Dirs;
	for (int32 i = 0; i < 16; ++i)
	{
		const FVector Dir = FRotator(0.f, i * 22.5f, 0.f).Vector();
		const float D = GetWorld()->LineTraceSingleByChannel(Hit, Eye, Eye + Dir * 5000.f, ECC_Visibility, Params) ? Hit.Distance : 5000.f;
		Dirs += FString::Printf(TEXT(" %.0f:%.0f"), i * 22.5f, D);
	}
	UE_LOG(LogZS, Warning, TEXT("ZSProbe at %s floor %.0f ceiling %.0f |%s"), *P->GetActorLocation().ToString(), ProbeFloorZ, CeilZ, *Dirs);
}

void AZSPlayerController::ZSTask(int32 Type)
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		GM->GetTasks()->StartTask(static_cast<EZSRunTaskType>(FMath::Clamp(Type, 1, 3)));
	}
}

void AZSPlayerController::ZSGore(int32 Level)
{
	if (UZSGameUserSettings* S = UZSGameUserSettings::Get())
	{
		S->GoreLevel = FMath::Clamp(Level, 0, 2);
		S->SaveSettings();
		UE_LOG(LogZS, Warning, TEXT("Gore level %d (0 off, 1 reduced, 2 full)."), S->GoreLevel);
	}
}

void AZSPlayerController::ZSPowerUp(int32 Type)
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		GM->ActivatePowerUp(static_cast<EZSPowerUp>(FMath::Clamp(Type, 1, 4)));
	}
}

void AZSPlayerController::ZSHurtBone(const FString& Bone, float Damage)
{
	for (TActorIterator<AZSZombieBase> It(GetWorld()); It; ++It)
	{
		if (It->IsDead())
		{
			continue;
		}
		FPointDamageEvent Ev;
		Ev.Damage = Damage;
		Ev.HitInfo.BoneName = FName(*Bone);
		Ev.HitInfo.ImpactPoint = It->GetMesh()->GetSocketLocation(Ev.HitInfo.BoneName);
		Ev.ShotDirection = (Ev.HitInfo.ImpactPoint - PlayerCameraManager->GetCameraLocation()).GetSafeNormal();
		It->TakeDamage(Damage, Ev, this, GetPawn());
	}
}

void AZSPlayerController::ZSBoss()
{
	if (AZSGameMode_Survival* GM = GetWorld()->GetAuthGameMode<AZSGameMode_Survival>())
	{
		if (const AZSGameState_Survival* GS = GetWorld()->GetGameState<AZSGameState_Survival>())
		{
			GM->GetRoundManager()->SkipToRound(GS->WinRound);
		}
	}
}

void AZSPlayerController::ZSNavCheck()
{
	const APawn* P = GetPawn();
	if (!P)
	{
		return;
	}
	auto Check = [&](const FString& Name, const FVector& To)
	{
		UNavigationPath* Path = UNavigationSystemV1::FindPathToLocationSynchronously(this, P->GetActorLocation(), To);
		const bool bValid = Path && Path->IsValid();
		const bool bPartial = bValid && Path->IsPartial();
		FString Pts;
		if (Path && (bPartial || !bValid))
		{
			for (const FVector& V : Path->PathPoints) { Pts += FString::Printf(TEXT(" (%.0f,%.0f,%.0f)"), V.X, V.Y, V.Z); }
		}
		UE_LOG(LogZS, Warning, TEXT("NavCheck %s at %s: %s len %.0f%s"), *Name, *To.ToCompactString(),
			!bValid ? TEXT("NO PATH") : (bPartial ? TEXT("PARTIAL") : TEXT("ok")), Path ? Path->GetPathLength() : -1.f, *Pts);
	};
	for (TActorIterator<AZSSpawnPoint> It(GetWorld()); It; ++It) { Check(It->GetName(), It->GetActorLocation()); }
	for (TActorIterator<AZSBarricade> It(GetWorld()); It; ++It) { Check(It->GetName() + TEXT(" inside"), It->GetInsidePoint()); }
}
