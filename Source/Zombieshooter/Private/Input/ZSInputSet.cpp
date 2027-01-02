#include "Input/ZSInputSet.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "InputCoreTypes.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "GameFramework/PlayerController.h"
#include "Core/ZSGameUserSettings.h"

const TArray<UZSInputSet::FBind>& UZSInputSet::Binds()
{
	static const TArray<FBind> All = {
		{ TEXT("Forward"), TEXT("FORWARD"), TEXT("W"), TEXT("Walk.") },
		{ TEXT("Back"), TEXT("BACK"), TEXT("S"), TEXT("Walk.") },
		{ TEXT("Left"), TEXT("LEFT"), TEXT("A"), TEXT("Walk.") },
		{ TEXT("Right"), TEXT("RIGHT"), TEXT("D"), TEXT("Walk.") },
		{ TEXT("Fire"), TEXT("FIRE"), TEXT("LeftMouseButton"), TEXT("Squeeze.") },
		{ TEXT("Aim"), TEXT("AIM"), TEXT("RightMouseButton"), TEXT("Down the sights he steadies.") },
		{ TEXT("Reload"), TEXT("RELOAD"), TEXT("R"), TEXT("A fresh magazine.") },
		{ TEXT("Gun"), TEXT("CHANGE GUN"), TEXT("F"), TEXT("Rifle to pistol and back. The mouse wheel does it too.") },
		{ TEXT("Mode"), TEXT("FIRE SELECTOR"), TEXT("B"), TEXT("Automatic or single shots, on the guns that have both.") },
		{ TEXT("Grenade"), TEXT("GRENADE"), TEXT("G"), TEXT("Mind the families.") },
		{ TEXT("Strike"), TEXT("STRIKE"), TEXT("V"), TEXT("The butt of the gun.") },
		{ TEXT("Use"), TEXT("TAKE / OPEN"), TEXT("E"), TEXT("When there is something in front of you to use. With nothing there, he leans right.") },
		{ TEXT("LeanL"), TEXT("LEAN LEFT"), TEXT("Q"), TEXT("Press once and he stays leaned out. Press again and he stands straight.") },
		{ TEXT("LeanR"), TEXT("LEAN RIGHT"), TEXT("X"), TEXT("Press once and he stays leaned out. Press again and he stands straight.") },
		{ TEXT("Crouch"), TEXT("CROUCH"), TEXT("C"), TEXT("Smaller, steadier, slower. Left Ctrl does it too.") },
		{ TEXT("Prone"), TEXT("LIE DOWN"), TEXT("Z"), TEXT("Flat on the ground.") },
		{ TEXT("Jump"), TEXT("CLIMB / JUMP"), TEXT("SpaceBar"), TEXT("Over a wall, or up onto it.") },
		{ TEXT("Sprint"), TEXT("SPRINT"), TEXT("LeftShift"), TEXT("Gun across the chest and go.") },
		{ TEXT("Light"), TEXT("LIGHT"), TEXT("L"), TEXT("The light on the gun.") },
		{ TEXT("Night"), TEXT("NIGHT VISION"), TEXT("N"), TEXT("Night raids: the goggles down or up.") },
		{ TEXT("Team1"), TEXT("TEAM: WITH ME"), TEXT("One"), TEXT("They follow you.") },
		{ TEXT("Team2"), TEXT("TEAM: WAIT"), TEXT("Two"), TEXT("They hold where they are.") },
		{ TEXT("Team3"), TEXT("TEAM: MOVE UP"), TEXT("Three"), TEXT("To the place you are looking at.") },
		{ TEXT("Team4"), TEXT("TEAM: BREACH"), TEXT("Four"), TEXT("Look at a door. They stack up and go in.") },
		{ TEXT("Mark"), TEXT("TEAM: MARK HIM"), TEXT("T"), TEXT("By the lake, before the alarm: look at a man and tap. They shoot when you shoot, or when you hold it.") } };
	return All;
}

FKey UZSInputSet::KeyOf(const TCHAR* Id)
{
	if (const FString* Own = UZSGameUserSettings::Get()->OwnKeys.Find(Id))
	{
		const FKey K(**Own);
		if (K.IsValid()) { return K; }
	}
	for (const FBind& B : Binds()) { if (FCString::Strcmp(B.Id, Id) == 0) { return FKey(B.Key); } }
	return EKeys::Invalid;
}

FString UZSInputSet::WordFor(const FKey& Key)
{
	if (Key == EKeys::LeftMouseButton) { return TEXT("LEFT MOUSE"); }
	if (Key == EKeys::RightMouseButton) { return TEXT("RIGHT MOUSE"); }
	if (Key == EKeys::MiddleMouseButton) { return TEXT("WHEEL CLICK"); }
	if (Key == EKeys::ThumbMouseButton) { return TEXT("MOUSE 4"); }
	if (Key == EKeys::ThumbMouseButton2) { return TEXT("MOUSE 5"); }
	if (Key == EKeys::SpaceBar) { return TEXT("SPACE"); }
	if (Key == EKeys::LeftControl) { return TEXT("LEFT CTRL"); }
	if (Key == EKeys::RightControl) { return TEXT("RIGHT CTRL"); }
	// (1 to 0 along the top: their long names are ONE to ZERO.)
	static const FKey Digits[] = { EKeys::Zero, EKeys::One, EKeys::Two, EKeys::Three, EKeys::Four, EKeys::Five, EKeys::Six, EKeys::Seven, EKeys::Eight, EKeys::Nine };
	for (int32 i = 0; i < UE_ARRAY_COUNT(Digits); ++i) { if (Key == Digits[i]) { return FString::FromInt(i); } }
	return Key.GetDisplayName(false).ToString().ToUpper();
}

FString UZSInputSet::KeyWord(const TCHAR* Id) { return WordFor(KeyOf(Id)); }

bool UZSInputSet::MayUse(const FKey& Key)
{
	// (Not the pad, not the wheel or the mouse's own movement, not the keys the menus and the machine need.)
	if (!Key.IsValid() || Key.IsGamepadKey() || Key.IsTouch() || Key.IsGesture() || Key.IsAnalog()) { return false; }
	for (const FKey& No : { EKeys::Escape, EKeys::Enter, EKeys::MouseScrollUp, EKeys::MouseScrollDown, EKeys::MouseWheelAxis, EKeys::AnyKey, EKeys::LeftCommand, EKeys::RightCommand, EKeys::Tilde, EKeys::F3 }) { if (Key == No) { return false; } }
	return true;
}

int32 UZSInputSet::Rebind(const TCHAR* Id, const FKey& Key)
{
	UZSGameUserSettings* S = UZSGameUserSettings::Get();
	const FKey Was = KeyOf(Id);
	if (!MayUse(Key) || Was == Key) { return -1; }
	auto Put = [S](const TCHAR* What, const FKey& On)
	{
		for (const FBind& B : Binds()) { if (FCString::Strcmp(B.Id, What) == 0 && On == FKey(B.Key)) { S->OwnKeys.Remove(What); return; } }
		S->OwnKeys.Add(What, On.ToString());
	};
	int32 Other = -1;
	for (int32 i = 0; i < Binds().Num(); ++i) { if (KeyOf(Binds()[i].Id) == Key) { Other = i; break; } }
	Put(Id, Key);
	if (Other >= 0) { Put(Binds()[Other].Id, Was); }
	return Other;
}

void UZSInputSet::AllBack() { UZSGameUserSettings::Get()->OwnKeys.Empty(); }

void UZSInputSet::Remap(const APlayerController* PC)
{
	if (!GameplayContext) { return; }
	GameplayContext->UnmapAll();
	MapAll();
	UEnhancedInputLocalPlayerSubsystem* Sub = PC ? ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()) : nullptr;
	if (!Sub) { return; }
	FModifyContextOptions Now;
	Now.bForceImmediately = true;
	Now.bIgnoreAllPressedKeysUntilRelease = true;
	Sub->RequestRebuildControlMappings(Now);
}

void UZSInputSet::MapSpare(UInputAction* Action, const FKey& Key)
{
	for (const FBind& B : Binds()) { if (KeyOf(B.Id) == Key) { return; } }
	GameplayContext->MapKey(Action, Key);
}

UInputAction* UZSInputSet::MakeAction(const TCHAR* Name, EInputActionValueType ValueType)
{
	UInputAction* Action = NewObject<UInputAction>(this, FName(Name), RF_Transient);
	Action->ValueType = ValueType;
	return Action;
}

void UZSInputSet::MapKey(UInputAction* Action, const FKey& Key)
{
	GameplayContext->MapKey(Action, Key);
}

void UZSInputSet::MapWASD(UInputAction* Action)
{
	// D = +X
	GameplayContext->MapKey(Action, KeyOf(TEXT("Right")));

	// A = -X
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, KeyOf(TEXT("Left")));
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(GameplayContext));
	}

	// W = +Y (swizzle X into Y)
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, KeyOf(TEXT("Forward")));
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(GameplayContext);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}

	// S = -Y
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, KeyOf(TEXT("Back")));
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(GameplayContext);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(GameplayContext));
	}
}

void UZSInputSet::Build()
{
	if (IsBuilt())
	{
		return;
	}

	GameplayContext = NewObject<UInputMappingContext>(this, TEXT("IMC_ZS_Gameplay"), RF_Transient);

	// ---- Actions ----------------------------------------------------------------------------
	Move                = MakeAction(TEXT("IA_Move"), EInputActionValueType::Axis2D);
	LookMouse           = MakeAction(TEXT("IA_LookMouse"), EInputActionValueType::Axis2D);
	LookGamepad         = MakeAction(TEXT("IA_LookGamepad"), EInputActionValueType::Axis2D);
	Jump                = MakeAction(TEXT("IA_Jump"), EInputActionValueType::Boolean);
	CrouchSlide         = MakeAction(TEXT("IA_CrouchSlide"), EInputActionValueType::Boolean);
	Prone               = MakeAction(TEXT("IA_Prone"), EInputActionValueType::Boolean);
	ProneHold           = MakeAction(TEXT("IA_ProneHold"), EInputActionValueType::Boolean);
	SprintGamepad       = MakeAction(TEXT("IA_SprintGamepad"), EInputActionValueType::Boolean);
	SprintKeyboard      = MakeAction(TEXT("IA_SprintKeyboard"), EInputActionValueType::Boolean);
	Dash                = MakeAction(TEXT("IA_Dash"), EInputActionValueType::Boolean);
	Cover               = MakeAction(TEXT("IA_Cover"), EInputActionValueType::Boolean);
	ShoulderSwap        = MakeAction(TEXT("IA_ShoulderSwap"), EInputActionValueType::Boolean);
	LeanRightKey        = MakeAction(TEXT("IA_LeanRightKey"), EInputActionValueType::Boolean);

	Fire                = MakeAction(TEXT("IA_Fire"), EInputActionValueType::Boolean);
	AimDownSights       = MakeAction(TEXT("IA_AimDownSights"), EInputActionValueType::Boolean);
	Reload              = MakeAction(TEXT("IA_Reload"), EInputActionValueType::Boolean);
	Interact            = MakeAction(TEXT("IA_Interact"), EInputActionValueType::Boolean);
	SwitchWeapon        = MakeAction(TEXT("IA_SwitchWeapon"), EInputActionValueType::Boolean);
	Melee               = MakeAction(TEXT("IA_Melee"), EInputActionValueType::Boolean);
	Lethal              = MakeAction(TEXT("IA_Lethal"), EInputActionValueType::Boolean);
	Tactical            = MakeAction(TEXT("IA_Tactical"), EInputActionValueType::Boolean);
	FireMode            = MakeAction(TEXT("IA_FireMode"), EInputActionValueType::Boolean);

	Pause               = MakeAction(TEXT("IA_Pause"), EInputActionValueType::Boolean);
	MapToggle           = MakeAction(TEXT("IA_MapToggle"), EInputActionValueType::Boolean);
	Flashlight          = MakeAction(TEXT("IA_Flashlight"), EInputActionValueType::Boolean);
	NightVision         = MakeAction(TEXT("IA_NightVision"), EInputActionValueType::Boolean);
	ToggleMovementDebug = MakeAction(TEXT("IA_ToggleMovementDebug"), EInputActionValueType::Boolean);
	MenuConfirm         = MakeAction(TEXT("IA_MenuConfirm"), EInputActionValueType::Boolean);
	MenuBack            = MakeAction(TEXT("IA_MenuBack"), EInputActionValueType::Boolean);
	MenuUp              = MakeAction(TEXT("IA_MenuUp"), EInputActionValueType::Boolean);
	MenuDown            = MakeAction(TEXT("IA_MenuDown"), EInputActionValueType::Boolean);
	MenuLeft            = MakeAction(TEXT("IA_MenuLeft"), EInputActionValueType::Boolean);
	MenuRight           = MakeAction(TEXT("IA_MenuRight"), EInputActionValueType::Boolean);
	for (UInputAction* A : { Pause.Get(), MenuConfirm.Get(), MenuBack.Get(), MenuUp.Get(), MenuDown.Get(), MenuLeft.Get(), MenuRight.Get() })
	{
		A->bTriggerWhenPaused = true;
	}

	MapAll();
}

void UZSInputSet::MapAll()
{
	// ---- Gamepad (primary) ------------------------------------------------------------------
	// Sticks are mapped raw; dead zones and response curves are applied in C++ from user settings.
	MapKey(Move,                EKeys::Gamepad_Left2D);
	MapKey(LookGamepad,         EKeys::Gamepad_Right2D);
	MapKey(Jump,                EKeys::Gamepad_FaceButton_Bottom);
	MapKey(CrouchSlide,         EKeys::Gamepad_FaceButton_Right);
	{
		// (Held down: from the crouch the press gave, on down to prone - the usual pad way.)
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(ProneHold, EKeys::Gamepad_FaceButton_Right);
		UInputTriggerHold* Hold = NewObject<UInputTriggerHold>(GameplayContext);
		Hold->HoldTimeThreshold = 0.5f;
		Hold->bIsOneShot = true;
		Mapping.Triggers.Add(Hold);
	}
	MapKey(SprintGamepad,       EKeys::Gamepad_LeftThumbstick);
	MapKey(Dash,                EKeys::Gamepad_LeftShoulder);
	MapKey(Fire,                EKeys::Gamepad_RightTrigger);
	MapKey(AimDownSights,       EKeys::Gamepad_LeftTrigger);
	MapKey(Reload,              EKeys::Gamepad_FaceButton_Left);
	MapKey(Interact,            EKeys::Gamepad_FaceButton_Left);
	MapKey(SwitchWeapon,        EKeys::Gamepad_FaceButton_Top);
	MapKey(Melee,               EKeys::Gamepad_RightThumbstick);
	MapKey(Lethal,              EKeys::Gamepad_RightShoulder);
	MapKey(Tactical,            EKeys::Gamepad_DPad_Left);
	MapKey(FireMode,            EKeys::Gamepad_DPad_Up);
	MapKey(Pause,               EKeys::Gamepad_Special_Right);
	MapKey(MapToggle,           EKeys::Gamepad_Special_Left);
	{
		// (A tap is the light; held down, the night vision goggles. Until 31 Dec they shared D-pad right with the lean.)
		UInputTriggerTap* Tap = NewObject<UInputTriggerTap>(GameplayContext);
		Tap->TapReleaseTimeThreshold = 0.35f;
		GameplayContext->MapKey(Flashlight, EKeys::Gamepad_DPad_Down).Triggers.Add(Tap);
		UInputTriggerHold* Goggles = NewObject<UInputTriggerHold>(GameplayContext);
		Goggles->HoldTimeThreshold = 0.35f;
		Goggles->bIsOneShot = true;
		GameplayContext->MapKey(NightVision, EKeys::Gamepad_DPad_Down).Triggers.Add(Goggles);
	}
	MapKey(ShoulderSwap,        EKeys::Gamepad_DPad_Right);
	MapKey(MenuConfirm,         EKeys::Gamepad_FaceButton_Bottom);
	MapKey(MenuBack,            EKeys::Gamepad_FaceButton_Right);
	MapKey(MenuUp,              EKeys::Gamepad_DPad_Up);
	MapKey(MenuDown,            EKeys::Gamepad_DPad_Down);
	MapKey(MenuUp,              EKeys::Gamepad_LeftStick_Up);
	MapKey(MenuDown,            EKeys::Gamepad_LeftStick_Down);
	MapKey(MenuLeft,            EKeys::Gamepad_DPad_Left);
	MapKey(MenuRight,           EKeys::Gamepad_DPad_Right);
	MapKey(MenuLeft,            EKeys::Gamepad_LeftStick_Left);
	MapKey(MenuRight,           EKeys::Gamepad_LeftStick_Right);

	// ---- Keyboard + mouse -------------------------------------------------------------------
	MapWASD(Move);
	MapKey(LookMouse,           EKeys::Mouse2D);
	MapKey(Jump,                KeyOf(TEXT("Jump")));
	MapSpare(CrouchSlide,         EKeys::LeftControl);
	MapKey(CrouchSlide,         KeyOf(TEXT("Crouch")));
	MapKey(Prone,               KeyOf(TEXT("Prone")));
	MapKey(SprintKeyboard,      KeyOf(TEXT("Sprint")));
	MapSpare(Dash,                EKeys::LeftAlt);
	MapSpare(Dash,                EKeys::ThumbMouseButton2);
	MapKey(Fire,                KeyOf(TEXT("Fire")));
	MapKey(AimDownSights,       KeyOf(TEXT("Aim")));
	MapKey(Reload,              KeyOf(TEXT("Reload")));
	MapKey(Interact,            KeyOf(TEXT("Use")));
	MapKey(SwitchWeapon,        EKeys::MouseScrollUp);
	MapKey(SwitchWeapon,        EKeys::MouseScrollDown);
	MapKey(Melee,               KeyOf(TEXT("Strike")));
	MapSpare(Melee,               EKeys::ThumbMouseButton);
	MapKey(Lethal,              KeyOf(TEXT("Grenade")));
	MapKey(Tactical,            KeyOf(TEXT("LeanL")));
	MapKey(FireMode,            KeyOf(TEXT("Mode")));
	MapKey(Pause,               EKeys::Escape);
	MapSpare(MapToggle,           EKeys::M);
	MapSpare(MapToggle,           EKeys::Tab);
	// (Their pad mappings tell a tap from a hold, so these two fire on Triggered: once a press here, not every frame.)
	GameplayContext->MapKey(Flashlight, KeyOf(TEXT("Light"))).Triggers.Add(NewObject<UInputTriggerPressed>(GameplayContext));
	GameplayContext->MapKey(NightVision, KeyOf(TEXT("Night"))).Triggers.Add(NewObject<UInputTriggerPressed>(GameplayContext));
	MapKey(ToggleMovementDebug, EKeys::F3);
	MapKey(SwitchWeapon,        KeyOf(TEXT("Gun")));
	MapSpare(Cover,             EKeys::F);
	MapKey(ShoulderSwap,        KeyOf(TEXT("LeanR")));
	MapKey(LeanRightKey,        KeyOf(TEXT("Use")));
	MapKey(MenuConfirm,         EKeys::Enter);
	MapKey(MenuConfirm,         EKeys::SpaceBar);
	MapKey(MenuBack,            EKeys::BackSpace);
	MapKey(MenuUp,              EKeys::Up);
	MapKey(MenuDown,            EKeys::Down);
	MapKey(MenuLeft,            EKeys::Left);
	MapKey(MenuRight,           EKeys::Right);
}
