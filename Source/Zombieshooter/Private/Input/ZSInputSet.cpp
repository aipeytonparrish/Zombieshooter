#include "Input/ZSInputSet.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputModifiers.h"
#include "InputTriggers.h"
#include "InputCoreTypes.h"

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
	GameplayContext->MapKey(Action, EKeys::D);

	// A = -X
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, EKeys::A);
		Mapping.Modifiers.Add(NewObject<UInputModifierNegate>(GameplayContext));
	}

	// W = +Y (swizzle X into Y)
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, EKeys::W);
		UInputModifierSwizzleAxis* Swizzle = NewObject<UInputModifierSwizzleAxis>(GameplayContext);
		Swizzle->Order = EInputAxisSwizzle::YXZ;
		Mapping.Modifiers.Add(Swizzle);
	}

	// S = -Y
	{
		FEnhancedActionKeyMapping& Mapping = GameplayContext->MapKey(Action, EKeys::S);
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
	MapKey(Jump,                EKeys::SpaceBar);
	MapKey(CrouchSlide,         EKeys::LeftControl);
	MapKey(CrouchSlide,         EKeys::C);
	MapKey(Prone,               EKeys::Z);
	MapKey(SprintKeyboard,      EKeys::LeftShift);
	MapKey(Dash,                EKeys::LeftAlt);
	MapKey(Dash,                EKeys::ThumbMouseButton2);
	MapKey(Fire,                EKeys::LeftMouseButton);
	MapKey(AimDownSights,       EKeys::RightMouseButton);
	MapKey(Reload,              EKeys::R);
	MapKey(Interact,            EKeys::E);
	MapKey(SwitchWeapon,        EKeys::MouseScrollUp);
	MapKey(SwitchWeapon,        EKeys::MouseScrollDown);
	MapKey(Melee,               EKeys::V);
	MapKey(Melee,               EKeys::ThumbMouseButton);
	MapKey(Lethal,              EKeys::G);
	MapKey(Tactical,            EKeys::Q);
	MapKey(FireMode,            EKeys::B);
	MapKey(Pause,               EKeys::Escape);
	MapKey(MapToggle,           EKeys::M);
	MapKey(MapToggle,           EKeys::Tab);
	// (Their pad mappings tell a tap from a hold, so these two fire on Triggered: once a press here, not every frame.)
	GameplayContext->MapKey(Flashlight, EKeys::L).Triggers.Add(NewObject<UInputTriggerPressed>(GameplayContext));
	GameplayContext->MapKey(NightVision, EKeys::N).Triggers.Add(NewObject<UInputTriggerPressed>(GameplayContext));
	MapKey(ToggleMovementDebug, EKeys::F3);
	MapKey(Cover,               EKeys::F);
	MapKey(ShoulderSwap,        EKeys::X);
	MapKey(LeanRightKey,        EKeys::E);
	MapKey(MenuConfirm,         EKeys::Enter);
	MapKey(MenuConfirm,         EKeys::SpaceBar);
	MapKey(MenuBack,            EKeys::BackSpace);
	MapKey(MenuUp,              EKeys::Up);
	MapKey(MenuDown,            EKeys::Down);
	MapKey(MenuLeft,            EKeys::Left);
	MapKey(MenuRight,           EKeys::Right);
}
