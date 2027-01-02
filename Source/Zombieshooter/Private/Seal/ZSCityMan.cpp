#include "Seal/ZSCityMan.h"
#include "AIController.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Navigation/PathFollowingComponent.h"
#include "Seal/ZSStreetLife.h"

AZSCityMan::AZSCityMan()
{
	PrimaryActorTick.TickInterval = 0.f;
	// (Through the crowd as they pass through each other: only the cars and the walls stop him.)
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Ignore);
	GetCharacterMovement()->RotationRate = FRotator(0.f, 220.f, 0.f);
}

const TCHAR* AZSCityMan::ClothesWord(int32 Look)
{
	// (What they really wear. Until 2 January 2027 "a young man, no beard" had a black beard and "about forty, dark beard" a long white
	// one: in two missions out of three the man described did not exist.)
	return Look == 2 ? TEXT("White beard, green vest") : Look == 4 ? TEXT("A man of about forty, dark beard") : TEXT("White beard, brown shawl");
}

const TCHAR* AZSCityMan::BagWord(int32 Bag)
{
	static const TCHAR* W[Bags] = { TEXT("a red pack on his back"), TEXT("a blue pack on his back"), TEXT("a yellow pack on his back"), TEXT("a black pack on his back") };
	return W[FMath::Clamp(Bag, 0, Bags - 1)];
}

void AZSCityMan::BeginPlay()
{
	bStays = true;
	Super::BeginPlay();
	USkeletalMeshComponent* Body = GetMesh();
	auto Put = [this, Body](const TCHAR* Path, FName Bone, const FVector& CubeSize, const FLinearColor& Colour)
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this);
		UStaticMesh* M = LoadObject<UStaticMesh>(nullptr, Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
		const bool bCube = !M;
		if (bCube) { M = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")); }
		C->SetStaticMesh(M);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetupAttachment(Body, Bone);
		C->RegisterComponent();
		if (bCube) { C->SetWorldScale3D(CubeSize * 0.01); }
		if (UMaterialInstanceDynamic* D = bCube ? C->CreateDynamicMaterialInstance(0, LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"))) : C->CreateDynamicMaterialInstance(0))
		{
			D->SetVectorParameterValue(bCube ? TEXT("Color") : TEXT("Tint"), Colour);
		}
		return C;
	};
	static const FLinearColor Colours[Bags] = { FLinearColor(0.42f, 0.03f, 0.02f), FLinearColor(0.03f, 0.10f, 0.42f), FLinearColor(0.62f, 0.38f, 0.02f), FLinearColor(0.02f, 0.02f, 0.022f) };
	Phone = Put(TEXT("/Game/ZS_Imported/City/Props/SM_phone.SM_phone"), TEXT("hand_r"), FVector(0.9, 7.2, 15.0), FLinearColor(0.01f, 0.01f, 0.012f));
	Pack = Put(TEXT("/Game/ZS_Imported/City/Props/SM_backpack.SM_backpack"), TEXT("spine_03"), FVector(16.0, 30.0, 42.0), Colours[FMath::Clamp(Bag, 0, Bags - 1)]);
	const double Now = GetWorld()->GetTimeSeconds();
	NextCall = Now + FMath::FRandRange(8.0, 40.0);
	if (const AZSStreetLife* Life = AZSStreetLife::Get(GetWorld())) { Node = Life->NearestNode(GetActorLocation()); }
}

FVector AZSCityMan::GetPhoneLocation() const { return Phone ? Phone->GetComponentLocation() : GetActorLocation(); }

void AZSCityMan::NextLeg()
{
	const AZSStreetLife* Life = AZSStreetLife::Get(GetWorld());
	if (!Life) { return; }
	const int32 Next = Life->NextNode(Node, Before, bBolting ? &BoltFrom : nullptr);
	Before = Node;
	Node = Next;
	LegSince = GetWorld()->GetTimeSeconds();
	MoveTo(Life->NodeAt(Node), bBolting ? 400.f : 128.f);
}

void AZSCityMan::Bolt(const FVector& From)
{
	if (bBolting || !IsAlive()) { return; }
	bBolting = true;
	BoltFrom = From;
	Calling = false;
	PauseUntil = LookUntil = 0.0;
	SetState(EZSCivState::Stroll);
	if (BodyAnim) { BodyAnim->bCower = false; }
	NextLeg();
}

void AZSCityMan::Tick(float DeltaSeconds)
{
	// (Scared like the rest of them by shooting - except him, who does not run from it but with a purpose: Bolt.)
	// (Hit again as he runs he sank down on his knees and stayed there, the clock running out over him: he gets on with it.)
	if (bHim && IsAlive() && (State == EZSCivState::Flee || State == EZSCivState::Cower))
	{
		if (!bBolting) { Bolt(FearFrom); }
		else
		{
			SetState(EZSCivState::Stroll);
			if (BodyAnim) { BodyAnim->bCower = false; }
			NextLeg();
		}
	}
	Super::Tick(DeltaSeconds);
	if (!IsAlive() || !BodyAnim)
	{
		if (Phone && Phone->GetAttachParent() == GetMesh() && !IsAlive())
		{
			Phone->DetachFromComponent(FDetachmentTransformRules::KeepWorldTransform);
			Phone->SetWorldLocationAndRotation(FVector(GetActorLocation().X + 45.0, GetActorLocation().Y + 20.0, GetActorLocation().Z - 89.0), FRotator(90.f, 30.f, 0.f));
		}
		return;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const AZSStreetLife* Life = AZSStreetLife::Get(GetWorld());
	const bool bUp = State == EZSCivState::Idle || State == EZSCivState::Stroll;
	if (Life && bUp)
	{
		const AAIController* AI = Cast<AAIController>(GetController());
		const bool bThere = !AI || AI->GetMoveStatus() == EPathFollowingStatus::Idle;
		if (!bBolting && Now > NextCall && !Calling) { Calling = true; CallUntil = Now + FMath::FRandRange(7.0, 11.0); LastCall = Now; }
		if (Calling && Now > CallUntil) { Calling = false; NextCall = Now + FMath::FRandRange(26.0, 46.0); }
		if (bBolting) { if (bThere || Now - LegSince > 14.0) { NextLeg(); } }
		else if (bThere || Now - LegSince > 120.0)
		{
			SetState(EZSCivState::Idle);
			if (PauseUntil <= 0.0)
			{
				PauseUntil = Now + (FMath::FRand() < 0.45f ? FMath::FRandRange(3.0, 9.0) : 0.1);
				LookUntil = PauseUntil;
				WantYaw = GetActorRotation().Yaw;
			}
			else if (Now > PauseUntil && Life->MayCross(Node, Life->NextNode(Node, Before)))
			{
				PauseUntil = 0.0;
				SetState(EZSCivState::Stroll);
				NextLeg();
			}
		}
		StateTime = Now;      // (the villagers' own clock for a stroll is not his)
	}
	// (Running, he holds it in front of him; else at his ear, or down by his side, or before his eyes.)
	BodyAnim->PhoneAtEar = FMath::FInterpTo(BodyAnim->PhoneAtEar, Calling && bUp ? 1.f : 0.f, DeltaSeconds, 5.f);
	BodyAnim->PhoneAtEyes = FMath::FInterpTo(BodyAnim->PhoneAtEyes, !Calling && bUp && (bBolting || Now < LookUntil) ? 1.f : 0.f, DeltaSeconds, 5.f);
	// The telephone in his palm, its long side along the fingers; the pack flat on his back.
	const USkeletalMeshComponent* Body = GetMesh();
	const FVector Hand = Body->GetBoneLocation(TEXT("hand_r")), Mid = Body->GetBoneLocation(TEXT("middle_01_r")), Index = Body->GetBoneLocation(TEXT("index_01_r")), Pinky = Body->GetBoneLocation(TEXT("pinky_01_r"));
	const FVector Along = (Mid - Hand).GetSafeNormal();
	FVector Out = FVector::CrossProduct(Index - Pinky, Along).GetSafeNormal();
	if (((Body->GetBoneLocation(TEXT("thumb_02_r")) - (Hand + Mid) * 0.5) | Out) < 0.0) { Out = -Out; }
	Phone->SetWorldLocationAndRotation(Mid + Out * 2.2 + Along * 2.0, FRotationMatrix::MakeFromXZ(Out, Along).ToQuat());
	const FVector Neck = Body->GetBoneLocation(TEXT("neck_01")), Hips = Body->GetBoneLocation(TEXT("pelvis")), ShL = Body->GetBoneLocation(TEXT("upperarm_l")), ShR = Body->GetBoneLocation(TEXT("upperarm_r"));
	const FVector Up = (Neck - Hips).GetSafeNormal(), Fwd = FVector::CrossProduct(ShR - ShL, Up).GetSafeNormal();
	const FVector Ahead = (Fwd | GetActorForwardVector()) < 0.0 ? -Fwd : Fwd;
	Pack->SetWorldLocationAndRotation(Neck - Up * 24.0 - Ahead * 19.0, FRotationMatrix::MakeFromXZ(Ahead, Up).ToQuat());
}
