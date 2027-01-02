#include "Seal/ZSGameMode_Hosp.h"
#include "Input/ZSInputSet.h"
#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Combat/ZSHealthComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Core/ZSCharacterCatalog.h"
#include "Core/ZSGameUserSettings.h"
#include "UI/ZSHUD.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Raid/ZSRaidCivilian.h"
#include "Raid/ZSRaidSoldier.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealHelo.h"
#include "Seal/ZSSealMap.h"
#include "Seal/ZSStreetLife.h"
#include "Weapons/ZSBallistics.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Zombieshooter.h"

#define LOCTEXT_NAMESPACE "ZSHosp"

static TAutoConsoleVariable<float> CVarHospClock(TEXT("zs.Hosp.Clock"), 330.f, TEXT("AMBER WARD: seconds on the clock from the moment they are in the building (STANDARD has a quarter more)."));
static TAutoConsoleVariable<int32> CVarHospRoom(TEXT("zs.Hosp.Room"), -1, TEXT("AMBER WARD, tests: which of the five rooms it is in (-1 = drawn anew each time)."));
static TAutoConsoleVariable<float> CVarHospSmoke(TEXT("zs.Hosp.Smoke"), 1.f, TEXT("AMBER WARD: the smoke over the burning wells (0 = none)."));
static TAutoConsoleVariable<int32> CVarHospPeople(TEXT("zs.Hosp.People"), 2300, TEXT("AMBER WARD: how many people are in the streets (read when the level starts)."));
static TAutoConsoleVariable<int32> CVarHospCars(TEXT("zs.Hosp.Cars"), 70, TEXT("AMBER WARD: how many cars are moving round the quarter (hundreds more stand at the kerbs)."));

namespace
{
	const TCHAR* const RoomName[] = { TEXT("LINEN STORE"), TEXT("DAY ROOM, UPSTAIRS"), TEXT("THEATRE, UPSTAIRS"), TEXT("THEATRE"), TEXT("OFFICE, UPSTAIRS") };
	const TCHAR* const RoomWord[] = { TEXT("the linen store"), TEXT("the day room upstairs"), TEXT("the theatre upstairs"), TEXT("the theatre below"), TEXT("the office upstairs") };
	constexpr int32 Rooms = UE_ARRAY_COUNT(RoomName), Pages = 3;
	bool Hard() { static IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Seal.Hardcore")); const int32 K = V ? V->GetInt() : -1; return K < 0 ? UZSGameUserSettings::Get()->bHardcoreRaid : K != 0; }
	FVector RoomAt(int32 i) { return AZSSealMap::Layout().Point(*FString::Printf(TEXT("bomb%d"), i)); }
	/** Anywhere between the hospital's outer walls. */
	bool Indoors(const FVector& P) { return P.X > 780.0 && P.X < 3220.0 && FMath::Abs(P.Y) < 2720.0; }
}

void AZSGameMode_Hosp::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	SetOperation(5);
	FZSBallistics::Get() = FZSBallistics();
	Super::InitGame(MapName, Options, ErrorMessage);
	FMath::RandInit(int32(FPlatformTime::Cycles()));
}

void AZSGameMode_Hosp::InitGameState()
{
	Super::InitGameState();
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->InsertionPlace = OperationPlace(); GS->InsertionClock = TEXT("11:30 LOCAL"); }
}

int32 AZSGameMode_Hosp::PickFighterBody(const FZSSealPost& Post, bool bPatrol)
{
	using namespace ZSCharacterCatalog;
	if (Post.Gun == TEXT("pkm")) { return HospGunner; }
	if (Post.Gun == TEXT("svd")) { return HospRifleman; }
	const int32 Any[] = { HospGuard, HospRifleman, HospRifleman, HospTanker, HospGuard };
	return Any[FMath::RandHelper(UE_ARRAY_COUNT(Any))];
}

void AZSGameMode_Hosp::Populate()
{
	ParkCars();
	// ---- The city: it goes on with its day round the avenue, as far as it can ----
	Life = GetWorld()->SpawnActor<AZSStreetLife>();
	if (Life) { Life->Begin(FMath::Clamp(CVarHospPeople.GetValueOnGameThread(), 0, 3000), FMath::Clamp(CVarHospCars.GetValueOnGameThread(), 0, 200)); }
	const FZSSealLayout& L = AZSSealMap::Layout();
	// (And along the avenue itself, where he fights.)
	if (Life) { Life->SetLine(FVector(-18500.0, 0.0, 0.0), L.Point(TEXT("door")) - FVector(2500.0, 0.0, 0.0)); }
	// ---- The wells that burn ----
	if (UMaterialInterface* Smoke = CVarHospSmoke.GetValueOnGameThread() > 0.f ? LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_OilSmoke.M_ZS_OilSmoke"), nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr)
	{
		UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
		for (int32 i = 0; i < 7; ++i)
		{
			const FVector At = L.Point(*FString::Printf(TEXT("smoke%d"), i));
			const FVector Side = FVector(-At.Y, At.X, 0.0).GetSafeNormal();
			const double D = At.Size2D(), High = FMath::Clamp(D * 0.5, 24000.0, 110000.0), Wide = High * 0.95;
			// (A standing sheet that looks at the middle of the quarter: nobody gets near enough to see its edge.)
			if (AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FVector(At.X, At.Y, High * 0.5 + 200.0) - Side * 0.066 * Wide /* (the picture's flame is that far right of its middle) */, FRotationMatrix::MakeFromZX(FVector(-At.X, -At.Y, 0.0), FVector::DownVector).Rotator()))
			{
				A->SetMobility(EComponentMobility::Movable);
				UStaticMeshComponent* C = A->GetStaticMeshComponent();
				C->SetStaticMesh(Plane);
				C->SetMaterial(0, Smoke);
				C->SetWorldScale3D(FVector(High / 100.0, Wide / 100.0, 1.0));
				C->SetCastShadow(false);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				if (UMaterialInstanceDynamic* M = C->CreateDynamicMaterialInstance(0)) { M->SetScalarParameterValue(TEXT("Seed"), i * 3.7f); }
			}
		}
	}
	// ---- The case ----
	const int32 Want = CVarHospRoom.GetValueOnGameThread();
	Room = Want >= 0 ? Want % Rooms : FMath::RandHelper(Rooms);
	Puzzle.Draw(Hard() ? 6 : 5, 3, Pages);
	const FString Key = FString::Printf(TEXT("bomb%d"), Room);
	// (The point's yaw is the way the man who looks at it faces.)
	Device = GetWorld()->SpawnActor<AZSHospDevice>(AZSHospDevice::StaticClass(), L.Point(*Key), FRotator(0.f, L.PointYaw(*Key) + 180.f, 0.f));
	if (Device)
	{
		Device->Set(Puzzle);
		Device->OnBeep = [this]() { if (ClockEnd > 0.0 && !IsMissionOver()) { const FVector At = CaseAt() + FVector(0.0, 0.0, 110.0); Cue(TEXT("ZS_DeviceBeep"), bKneeling ? 0.35f : 0.8f, &At); } };
	}
	if (FParse::Param(FCommandLine::Get(), TEXT("ZSRaidEmpty"))) { return; }
	auto Name = [](AZSRaidSoldier* S) { if (S) { S->CallSign = LOCTEXT("Soldier", "Soldier"); } };
	for (const FZSSealPost& P : L.Posts) { if (AZSRaidSoldier* S = SpawnFighter(P, false)) { Name(S); Garrison.Add(S); } }
	for (const FZSSealPatrol& R : L.Patrols)
	{
		for (int32 m = 0; m < R.Men; ++m)
		{
			FZSSealPost P;
			P.At = R.Points[0] + FVector(m * 150.0, m * 110.0, 40.0);
			P.Gun = TEXT("ak");
			if (AZSRaidSoldier* S = SpawnFighter(P, true)) { Name(S); S->SetGuardPost(S->GetFeetLocation(), 0.f); S->SetPatrol(R.Points); Garrison.Add(S); }
		}
	}
	Broker = SpawnSoldier(EZSRaidTeam::Hostile, L.Point(TEXT("officer")) + FVector(0.0, 0.0, 40.0), L.PointYaw(TEXT("officer")), ZSCharacterCatalog::HospOfficer, TEXT("SF_AK"), LOCTEXT("Officer", "The Officer"), true, 1.2f);
	if (Broker) { Broker->SetGuardPost(Broker->GetFeetLocation(), L.PointYaw(TEXT("officer"))); Broker->bHoldsPost = true; }
	// ---- The sick, and those who look after them ----
	int32 People = 0;
	const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
	if (L.Json && L.Json->TryGetArrayField(TEXT("people"), List))
	{
		for (const TSharedPtr<FJsonValue>& V : *List)
		{
			const TArray<TSharedPtr<FJsonValue>>& N = V->AsArray();
			if (N.Num() < 5) { continue; }
			const FVector2D At(N[0]->AsNumber(), N[1]->AsNumber());
			if (SpawnCivilian(At, float(N[3]->AsNumber()), At, true, TArray<FVector2D>(), 100 + int32(N[4]->AsNumber()), float(N[2]->AsNumber()), 0)) { ++People; }
		}
	}
	// ---- His notes: two lie about, one he has on him ----
	UStaticMesh* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
	for (int32 i = 0; i < 2; ++i)
	{
		const FVector At = L.Point(*FString::Printf(TEXT("page%d"), i));
		AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), At, FRotator(0.f, 20.f + 70.f * i, 0.f));
		if (!A) { continue; }
		A->SetMobility(EComponentMobility::Movable);
		A->GetStaticMeshComponent()->SetStaticMesh(Plane);
		A->GetStaticMeshComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		A->SetActorScale3D(FVector(0.30f, 0.21f, 1.f));
		if (UMaterialInterface* W = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Wire.M_ZS_Wire"), nullptr, LOAD_NoWarn | LOAD_Quiet)) { if (UMaterialInstanceDynamic* M = A->GetStaticMeshComponent()->CreateDynamicMaterialInstance(0, W)) { M->SetVectorParameterValue(TEXT("Colour"), FLinearColor(0.72f, 0.66f, 0.50f)); M->SetScalarParameterValue(TEXT("Glow"), 0.35f); } }
		// (Down onto whatever is under it.)
		FHitResult Hit;
		if (GetWorld()->LineTraceSingleByChannel(Hit, At + FVector(0.0, 0.0, 90.0), At - FVector(0.0, 0.0, 130.0), ECC_Visibility)) { A->SetActorLocation(Hit.ImpactPoint + FVector(0.0, 0.0, 0.8)); }
		Paper.Add(A);
	}
	UE_LOG(LogZS, Log, TEXT("AMBER WARD: %d men, %d people in the wards; the case is in %s."), Garrison.Num(), People, RoomWord[Room]);
}

void AZSGameMode_Hosp::StartMission()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	SleepValley(false);
	for (AZSRaidSoldier* S : Squad) { if (S) { S->SetHoldFire(false); } }
	AimedShootersHere = Hard() ? 3 : 2;
	GS->GuardsTotal = Garrison.Num();
	SetStep(EStep::Avenue);
	Radio(TEXT("ANCHOR"), TEXT("Kestrel, Anchor. They are pulling out, and they have left a bomb in the hospital. Nobody has moved the patients. Get up that avenue."));
}

void AZSGameMode_Hosp::SetStep(EStep New)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Step = New;
	StepAt = GetWorld()->GetTimeSeconds();
	ConfirmHeld = 0.f;
	if (!GS) { return; }
	GS->ConfirmProgress = 0.f;
	const APawn* Me = UGameplayStatics::GetPlayerPawn(this, 0);
	// (He steps out of the hummer into a street where they are already firing: time to see it and get behind something. The same as he gets up from the case.)
	if (New == EStep::Avenue) { NoHitBefore = StepAt + (Hard() ? 9.0 : 14.0); }
	else if (New == EStep::Out) { NoHitBefore = StepAt + (Hard() ? 3.0 : 5.0); }
	if (New == EStep::Avenue) { SetObjective(LOCTEXT("HospGo", "Fight your way to the hospital"), LOCTEXT("HospGoL", "HOSPITAL"), AZSSealMap::Layout().Point(TEXT("door")) + FVector(0.0, 0.0, 200.0)); }
	else if (New == EStep::Search)
	{
		ClockEnd = StepAt + CVarHospClock.GetValueOnGameThread() * (Hard() ? 1.0 : 1.25);
		GS->OpsClockEnd = ClockEnd;
		GS->OpsClockLabel = TEXT("UNTIL IT GOES OFF");
		PointOn(Me ? Me->GetActorLocation() : FVector::ZeroVector);
		Radio(TEXT("ANCHOR"), TEXT("They have started the clock. Find it. And find his notes: whoever wired it wrote it down."));
	}
	else if (New == EStep::Case)
	{
		GS->SideJobs.Reset();
		MarkPages();      // (the page he still lacks is what he needs now: its mark went out the moment he found the case)
		SetObjective(LOCTEXT("HospCase", "Make the bomb safe"), LOCTEXT("HospCaseL", "THE BOMB"), CaseAt() + FVector(0.0, 0.0, 165.0));
	}
	else
	{
		GS->Phase = EZSRaidPhase::Exfil;
		GS->bConfirmed = true;
		GS->SideJobs.Reset();
		GS->OpsClockEnd = -1.0;
		SetObjective(LOCTEXT("HospOut", "Out at the back, to the helicopter"), LOCTEXT("HospOutL", "LONGBOW"), AZSSealMap::Layout().Point(TEXT("lz")) + FVector(0.0, 0.0, 150.0));
		CodeWord(TEXT("AMBER WARD"), TEXT("the bomb is safe"));
		Radio(TEXT("ANCHOR"), TEXT("Good copy, AMBER WARD. Everybody in that building owes you a drink. Longbow is inbound to the open ground behind it."));
		NextHunt = StepAt + 8.0;
	}
	UE_LOG(LogZS, Log, TEXT("AMBER WARD: step %d at %.0f s."), int32(New), GS->MissionTime);
}

FVector AZSGameMode_Hosp::CaseAt() const { return Device ? Device->GetActorLocation() : RoomAt(Room); }

void AZSGameMode_Hosp::PointOn(const FVector& From)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	double Best = 1.e18;
	Goal = -1;
	for (int32 i = 0; i < Rooms; ++i)
	{
		const FVector D = RoomAt(i) - From;
		const double Cost = D.Size2D() + FMath::Abs(D.Z) * 8.0;      // (a floor is a long way)
		if (!(Looked & (1 << i)) && Cost < Best) { Best = Cost; Goal = i; }
	}
	GS->SideJobs.Reset();
	for (int32 i = 0; i < Rooms; ++i) { if (i != Goal && !(Looked & (1 << i))) { GS->SideJobs.Add({ RoomAt(i) + FVector(0.0, 0.0, 150.0), RoomName[i], true }); } }
	MarkPages();
	if (Goal >= 0) { SetObjective(LOCTEXT("HospFind", "Find the bomb"), FText::FromString(RoomName[Goal]), RoomAt(Goal) + FVector(0.0, 0.0, 150.0), true); }
}

void AZSGameMode_Hosp::MarkPages()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	GS->SideJobs.RemoveAll([](const AZSGameState_Raid::FSideJob& J) { return J.Label == TEXT("HIS NOTES") || J.Label == TEXT("THE OFFICER"); });
	for (int32 i = 0; i < Paper.Num(); ++i) { if (Paper[i]) { GS->SideJobs.Add({ Paper[i]->GetActorLocation() + FVector(0.0, 0.0, 40.0), TEXT("HIS NOTES"), true }); } }
	if (Broker && !Broker->IsFit() && !(Found & (1u << 3))) { GS->SideJobs.Add({ Broker->GetActorLocation(), TEXT("THE OFFICER"), true }); }
}

void AZSGameMode_Hosp::TickSearch(float Dt, AZSPlayerCharacter* Me)
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->PlayerCameraManager) { return; }
	const FVector P = Me->GetActorLocation(), Eye = PC->PlayerCameraManager->GetCameraLocation(), At = CaseAt() + FVector(0.0, 0.0, 115.0);
	if (FVector::Dist(Eye, At) < 1100.0 && ((At - Eye).GetSafeNormal() | PC->PlayerCameraManager->GetCameraRotation().Vector()) > 0.72 && Clear(Eye, At, Me, Device))
	{
		Radio(SquadVoice(), TEXT("There it is. Kestrel One, that is yours. We have the door."));
		UE_LOG(LogZS, Log, TEXT("AMBER WARD: the case seen, %.0f s left."), ClockEnd - GetWorld()->GetTimeSeconds());
		SetStep(EStep::Case);
		return;
	}
	int32 In = -1;
	for (int32 i = 0; i < Rooms; ++i) { const FVector D = RoomAt(i) - P; if (!(Looked & (1 << i)) && D.Size2D() < 480.0 && FMath::Abs(D.Z) < 220.0) { In = i; } }
	InRoom = In >= 0 ? InRoom + Dt : 0.f;
	if (In >= 0 && In != Room && InRoom > 0.8f)
	{
		Looked |= 1 << In;
		InRoom = 0.f;
		PointOn(P);
		Radio(SquadVoice(), FString::Printf(TEXT("Nothing in %s. Try %s."), RoomWord[In], RoomWord[FMath::Max(Goal, 0)]));
	}
}

void AZSGameMode_Hosp::TickPages(AZSPlayerCharacter* Me)
{
	const FVector P = Me->GetActorLocation();
	auto Take = [this, &P](int32 Which)
	{
		Found |= 1u << Which;
		Radio(TEXT("DOC"), Which == 3 ? TEXT("He had a page on him. It is about the wires.") : TEXT("Got a page of his notes. It is about the wires."));
		UE_LOG(LogZS, Log, TEXT("AMBER WARD: page %d found; %d orders still fit."), Which, Puzzle.StillPossible(Found));
		if (Step == EStep::Search) { PointOn(P); } else { MarkPages(); }
		TellScreen();
	};
	for (int32 i = 0; i < Paper.Num(); ++i)
	{
		// (Any of them picks it up.)
		if (!Paper[i]) { continue; }
		const FVector At = Paper[i]->GetActorLocation();
		bool bNear = FVector::Dist2D(P, At) < 190.0 && FMath::Abs(P.Z - At.Z) < 200.0;
		for (const AZSRaidSoldier* S : Squad) { bNear |= S && S->IsFit() && FVector::Dist2D(S->GetActorLocation(), At) < 130.0 && FMath::Abs(S->GetActorLocation().Z - At.Z) < 200.0; }
		if (bNear) { Paper[i]->Destroy(); Paper[i] = nullptr; Take(1 + i); }
	}
	if (Broker && !(Found & (1u << 3)) && !Broker->IsFit())
	{
		const FVector At = Broker->GetActorLocation();
		if (!bOfficerWord) { bOfficerWord = true; if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->bBrokerDown = true; } MarkPages(); }
		if (FVector::Dist2D(P, At) < 220.0 && FMath::Abs(P.Z - At.Z) < 260.0) { Take(3); }
	}
}

void AZSGameMode_Hosp::TellScreen()
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS) { return; }
	AZSGameState_Raid::FDefuse& D = GS->Defuse;
	D.bOn = bKneeling;
	D.Chosen = Chosen;
	D.Mistakes = Mistakes;
	D.FlashAt = FlashAt;
	D.Notes.Reset();
	D.Missing = 0;
	for (const FZSWirePuzzle::FNote& N : Puzzle.Notes)
	{
		if (N.Where == 0 || (Found & (1u << N.Where))) { D.Notes.Add({ N.Clue.Text(), N.Where > 0 }); }
	}
	for (int32 i = 1; i <= Pages; ++i) { D.Missing += (Found & (1u << i)) ? 0 : 1; }
	D.Wires.Reset();
	for (int32 i = 0; i < Puzzle.Wires.Num(); ++i)
	{
		const int32 C = Puzzle.Wires[i], Turn = Puzzle.Order.IndexOfByKey(C);
		D.Wires.Add({ FZSWirePuzzle::ColourName(C), FZSWirePuzzle::Colour(C), Device ? Device->WireAt(i) : FVector::ZeroVector, Turn >= 0 && Turn < NextWire ? Turn + 1 : 0 });
	}
}

void AZSGameMode_Hosp::Kneel(AZSPlayerCharacter* Me, bool bDown)
{
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || bKneeling == bDown || !Device) { return; }
	bKneeling = bDown;
	Device->Light(bDown);
	if (bDown)
	{
		if (UZSWeaponComponent* W = Me->GetWeaponComponent()) { W->SetTriggerHeld(false); W->SetADSHeld(false); }
		Me->DisableInput(PC);
		KneltAt = GetWorld()->GetTimeSeconds();
		bKeyFresh = false;
		const FTransform V = Device->GetView();
		if (!Close) { Close = GetWorld()->SpawnActor<ACameraActor>(V.GetLocation(), V.Rotator()); }
		if (Close)
		{
			Close->GetCameraComponent()->SetConstraintAspectRatio(false);
			Close->GetCameraComponent()->SetFieldOfView(52.f);
			PC->SetViewTargetWithBlend(Close, 0.45f, VTBlend_Cubic);
		}
		if (HuntersSent == 0) { NextHunt = KneltAt + 9.0; }
	}
	else
	{
		LeftAt = GetWorld()->GetTimeSeconds();
		Device->Point(-1);
		Me->EnableInput(PC);
		PC->SetViewTargetWithBlend(Me, 0.3f, VTBlend_Cubic);
	}
	TellScreen();
}

void AZSGameMode_Hosp::CutWire(int32 Wire)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || !Device || !Puzzle.Wires.IsValidIndex(Wire) || bSafe) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const int32 C = Puzzle.Wires[Wire], Turn = Puzzle.Order.IndexOfByKey(C);
	if (Turn >= 0 && Turn < NextWire) { return; }      // (that one is out already)
	LastCut = Now;
	if (Turn == NextWire)
	{
		++NextWire;
		Device->Cut(Wire);
		Cue(*FString::Printf(TEXT("ZS_WireSnip_%d"), FMath::RandHelper(2)), 0.9f);
		UE_LOG(LogZS, Log, TEXT("AMBER WARD: %s cut, right (%d of %d)."), FZSWirePuzzle::ColourName(C), NextWire, Puzzle.Order.Num());
		if (NextWire >= Puzzle.Order.Num())
		{
			bSafe = true;
			SafeWith = ClockEnd - Now;
			Device->MakeSafe();
			Cue(TEXT("ZS_DeviceSafe"), 0.7f);
			GS->OpsClockEnd = -1.0;
			UE_LOG(LogZS, Log, TEXT("AMBER WARD: the bomb is safe with %.0f s left, %d mistakes, %d pages found."), SafeWith, Mistakes, FMath::CountBits(uint64(Found)));
		}
	}
	else
	{
		++Mistakes;
		FlashAt = Now;
		Device->Jolt();
		Cue(TEXT("ZS_DeviceWrong"), 0.8f);
		const double Cost = Hard() ? 45.0 : 30.0;
		ClockEnd = Mistakes >= 3 ? Now : FMath::Max(FMath::Min(ClockEnd, Now + 4.0), ClockEnd - Cost);      // (four seconds' grace, and never more than there was)
		GS->OpsClockEnd = ClockEnd;
		UE_LOG(LogZS, Log, TEXT("AMBER WARD: %s was wrong, mistake %d; %.0f s left."), FZSWirePuzzle::ColourName(C), Mistakes, ClockEnd - Now);
		if (Mistakes < 3) { Radio(SquadVoice(), Mistakes == 1 ? TEXT("It jumped! The clock just lost time. Read the notes again.") : TEXT("One more like that and we are all done. Take your time. Not too much of it.")); }
	}
	TellScreen();
}

void AZSGameMode_Hosp::TickCase(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	const AZSPlayerController* ZPC = Cast<AZSPlayerController>(PC);
	if (!PC || !Device) { return; }
	const double Now = GetWorld()->GetTimeSeconds();
	const bool bMenu = ZPC && ZPC->IsMenuOpen();
	if (!bKneeling)
	{
		const FVector D = CaseAt() - Me->GetActorLocation();
		const bool bNear = D.Size2D() < 190.0 && FMath::Abs(D.Z) < 200.0 && Now - LeftAt > 0.8;
		GS->bProgressAsk = bNear;
		GS->ProgressLabel = bNear ? (AZSHUD::PadInHand(PC) ? FString(TEXT("X")) : UZSInputSet::KeyWord(TEXT("Use"))) + TEXT("   WORK ON IT") : FString();
		GS->ConfirmProgress = bNear ? 0.02f : 0.f;
		if (bNear && !bMenu && (BotMode != 0 || PC->WasInputKeyJustPressed(UZSInputSet::KeyOf(TEXT("Use"))) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Left))) { GS->ProgressLabel.Empty(); GS->bProgressAsk = false; GS->ConfirmProgress = 0.f; Kneel(Me, true); }
		return;
	}
	if (bSafe)
	{
		// (A breath, with the green lamp on; then up.)
		if (Now - LastCut > 1.5) { Kneel(Me, false); SetStep(EStep::Out); }
		return;
	}
	const int32 N = Puzzle.Wires.Num();
	if (!bMenu && Now - KneltAt > 0.4)
	{
		// ---- His hand: the mouse or the stick slides it along, a key steps it ----
		float Dx = 0.f, Dy = 0.f;
		PC->GetInputMouseDelta(Dx, Dy);
		const float Stick = PC->GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
		Slide += Dx * 0.10f + (FMath::Abs(Stick) > 0.3f ? Stick * Dt * 5.f : 0.f);
		int32 By = 0;
		if (PC->WasInputKeyJustPressed(UZSInputSet::KeyOf(TEXT("Left"))) || PC->WasInputKeyJustPressed(EKeys::Left) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Left)) { By = -1; }
		if (PC->WasInputKeyJustPressed(UZSInputSet::KeyOf(TEXT("Right"))) || PC->WasInputKeyJustPressed(EKeys::Right) || PC->WasInputKeyJustPressed(EKeys::Gamepad_DPad_Right)) { By = 1; }
		if (FMath::Abs(Slide) > 1.f) { By = Slide > 0.f ? 1 : -1; Slide = 0.f; }
		if (By != 0) { Chosen = FMath::Clamp(Chosen + By, 0, N - 1); Slide = 0.f; TellScreen(); }
		const bool bCutKey = PC->IsInputKeyDown(EKeys::LeftMouseButton) || PC->IsInputKeyDown(EKeys::SpaceBar) || PC->IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom) || PC->IsInputKeyDown(EKeys::Gamepad_RightTrigger);
		if (bCutKey && bKeyFresh && Now - LastCut > 0.6) { bKeyFresh = false; CutWire(Chosen); }
		else if (!bCutKey) { bKeyFresh = true; }
		if (PC->WasInputKeyJustPressed(UZSInputSet::KeyOf(TEXT("Back"))) || PC->WasInputKeyJustPressed(UZSInputSet::KeyOf(TEXT("Use"))) || PC->WasInputKeyJustPressed(EKeys::RightMouseButton) || PC->WasInputKeyJustPressed(EKeys::Gamepad_FaceButton_Right)) { Kneel(Me, false); return; }
#if !UE_BUILD_SHIPPING
		// (The test player reads what he has found, and takes the first order that fits it: he can be wrong when a page is missing.)
		if (BotMode != 0 && Now - LastCut > 3.0 && Now - KneltAt > 4.0)
		{
			TArray<int32> Guess;
			Puzzle.StillPossible(Found, &Guess);
			for (int32 k = 0; k < Guess.Num(); ++k)
			{
				const int32 W = Puzzle.Wires.IndexOfByKey(Mistakes > 0 ? Puzzle.Order[NextWire] : Guess[FMath::Min(NextWire, Guess.Num() - 1)]);
				Chosen = FMath::Max(W, 0);
				CutWire(Chosen);
				break;
			}
		}
#endif
	}
	Device->Point(Chosen);
}

void AZSGameMode_Hosp::Detonate()
{
	if (IsMissionOver()) { return; }
	Blast(CaseAt() + FVector(0.0, 0.0, 90.0), 20000.f);
	if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->OpsClockEnd = -1.0; GS->Defuse.bOn = false; GS->bBlownUp = GS->bFolkLost = true; }
	if (bKneeling) { if (AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0))) { Kneel(Me, false); } }
	UE_LOG(LogZS, Log, TEXT("AMBER WARD: it went off."));
	Finish(false, LOCTEXT("HospBoom", "The hospital is gone, and everybody in it."));
}

void AZSGameMode_Hosp::TickOut(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds(), Since = Now - StepAt;
	const FVector P = Me->GetActorLocation();
	if (Stage == EZSSealStage::Outro) { TickOutro(); return; }
	if (!Helo && Since > 14.0 && NeedHelo())
	{
		Helo->SetActorTickEnabled(true);
		Helo->SetHideWhenDone(false);
		Helo->Fly(TEXT("pickup"));
		Helo->SetInside(false);
		Helo->bBothDoors = true;
		Helo->SetGunner(true, this);
		Radio(TEXT("LONGBOW"), TEXT("Kestrel, Longbow. I have your smoke, and everybody else's. Thirty seconds."));
	}
	const bool bDown = Helo && Helo->IsDown();
	if (bDown && !bHeloWord) { bHeloWord = true; Radio(TEXT("LONGBOW"), TEXT("Longbow is on the deck. Move, Kestrel, move!")); SetObjective(LOCTEXT("HospBoard", "Get aboard"), LOCTEXT("HospOutL", "LONGBOW"), BotExfilGoal() + FVector(0.0, 0.0, 150.0)); }
	if (Hold(Dt, bDown && FVector::Dist2D(P, BotExfilGoal()) < 300.0, 1.f, TEXT("GETTING ABOARD"))) { BeginOutro(Me); }
}

void AZSGameMode_Hosp::TickOps(float Dt, AZSPlayerCharacter* Me)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector P = Me->GetActorLocation();
	const float In = Indoors(P) ? 1.f : 0.f;
	Backdrop(TEXT("ZS_HospFarLoop"), 0.9f - 0.65f * In);
	Backdrop(TEXT("ZS_HospWardLoop"), 0.8f * In);
	if (Now > NextThump)
	{
		if (NextThump > 0.0) { Cue(TEXT("ZS_FarThump"), FMath::FRandRange(0.15f, 0.4f) * (1.f - 0.5f * In), nullptr, FMath::FRandRange(0.7f, 1.05f)); }
		NextThump = Now + FMath::FRandRange(9.f, 32.f);
	}
	int32 Down = 0;
	for (const AZSRaidSoldier* S : Garrison) { Down += IsValid(S) && S->IsFit() ? 0 : 1; }
	GS->GuardsDown = Down;
	if (Device) { Device->Left = bSafe ? 600.f : ClockEnd > 0.0 ? float(ClockEnd - Now) : 600.f; }
	if (Step != EStep::Out) { TickPages(Me); }
	if (Step == EStep::Avenue && Indoors(P)) { SetStep(EStep::Search); }
	if (Step == EStep::Search) { TickSearch(Dt, Me); }
	else if (Step == EStep::Case) { TickCase(Dt, Me); }
	else if (Step == EStep::Out) { TickOut(Dt, Me); }
	// (A man on his own: the building is a maze, so what is asked of him follows him from floor to floor.)
	if (!bSafe && ClockEnd > 0.0 && Now > ClockEnd) { Detonate(); return; }
	// ---- Those who come back for it: once while he works, and on his way out ----
	// (Nobody new once it is down: what is left is to cross the open to it, past those who are there already.)
	if (NextHunt > 0.0 && Now > NextHunt && !(Helo && Helo->IsDown()) && HuntersSent < (Hard() ? 4 : 3) && Stage != EZSSealStage::Outro)
	{
		static const int32 From[] = { 3, 1, 0, 2 };
		SendWave(From[HuntersSent % 4], P);
		++HuntersSent;
		NextHunt = Step == EStep::Out ? Now + (Hard() ? 26.0 : 36.0) : -1.0;
		Radio(SquadVoice(), Step == EStep::Out ? TEXT("More of them, coming round the building.") : !bKneeling ? TEXT("Behind us! They are coming back for it!") : TEXT("They are coming back for it. Keep cutting. We have them."));
	}
}

bool AZSGameMode_Hosp::HandlePlayerDeath(AZSPlayerCharacter* Player)
{
	if (bKneeling && Player) { Kneel(Player, false); }
	return Super::HandlePlayerDeath(Player);
}

FText AZSGameMode_Hosp::WonWords() const { return LOCTEXT("HospWon", "The bomb is safe, the wards are full, and you are out."); }

FText AZSGameMode_Hosp::DeathReason() const { return Step == EStep::Avenue ? LOCTEXT("HospDead0", "You never reached the door.") : bSafe ? LOCTEXT("HospDead2", "They are alive in there because of you.") : LOCTEXT("HospDead1", "Nobody was left to stop the clock."); }

void AZSGameMode_Hosp::WorkOutPay(bool bWon)
{
	AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	Pay.Reset();
	if (!GS) { return; }
	GS->Defuse.bOn = false;
	GS->OpsFacts.Reset();
	GS->OpsFacts.Add({ TEXT("THE BOMB"), bSafe ? FString::Printf(TEXT("SAFE, %d:%02d LEFT"), int32(SafeWith) / 60, int32(SafeWith) % 60) : FString(TEXT("NOT MADE SAFE")), bSafe });
	GS->OpsFacts.Add({ TEXT("WRONG WIRES"), Mistakes > 0 ? FString::FromInt(Mistakes) : FString(TEXT("NONE")), Mistakes == 0 });
	GS->OpsFacts.Add({ TEXT("PAGES OF HIS NOTES"), FString::Printf(TEXT("%d OF %d"), FMath::CountBits(uint64(Found)), Pages), Found != 0 });
	if (!bWon) { return; }
	Pay.Emplace(TEXT("THE HOSPITAL"), 8000);
	if (Mistakes == 0) { Pay.Emplace(TEXT("STEADY HANDS"), 2500); }
	if (SafeWith > 90.0) { Pay.Emplace(TEXT("TIME TO SPARE"), 1500); }
	if (GS->CiviliansHurt + GS->CiviliansKilled == 0) { Pay.Emplace(TEXT("NO PATIENT HURT"), 1500); }
	if (GS->SquadUp >= GS->SquadTotal) { Pay.Emplace(TEXT("EVERYONE HOME"), 2000); }
	if (Hard()) { Pay.Emplace(TEXT("HARDCORE"), 2000); }
	if (UZSGameUserSettings::bCombatLoadNow) { Pay.Emplace(TEXT("COMBAT LOAD"), 1000); }
}

FString AZSGameMode_Hosp::MakeVerdict() const
{
	const AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>();
	if (!GS || GS->Phase != EZSRaidPhase::Success) { return bSafe ? TEXT("The bomb was the easy part.") : TEXT("Faster to the door. Slower with the wires."); }
	return Mistakes == 0 ? TEXT("Steady hands. I would let you cut my hair.") : TEXT("It jumped, and you did not.");
}

FVector AZSGameMode_Hosp::BotGoal() const
{
	// (Not through the door with a dozen of them round it: from behind something across the road first, until they thin out or stop coming.)
	// Up the avenue the same: from one piece of cover to the next, never down the middle of it.
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Me && Step == EStep::Avenue)
	{
		const FVector Hall = AZSSealMap::Layout().Point(TEXT("hall")), P = Me->GetActorLocation();
		FVector Off;
		if (FVector::Dist2D(P, Hall) > 6500.0 ? BotStandOff(P + (Hall - P).GetSafeNormal2D() * 4200.0, 900.f, 5200.f, 2, Off) : BotStandOff(Hall, 2200.f, 6000.f, 5, Off)) { return Off; }
	}
	if (Step == EStep::Avenue) { return AZSSealMap::Layout().Point(TEXT("hall")); }
	if (Step == EStep::Case && Device) { return CaseAt() + Device->GetActorForwardVector() * 110.0; }
	return RoomAt(Goal < 0 ? Room : Goal) + FRotator(0.f, AZSSealMap::Layout().PointYaw(*FString::Printf(TEXT("bomb%d"), Goal < 0 ? Room : Goal)) + 180.f, 0.f).Vector() * 130.0;
}

bool AZSGameMode_Hosp::BotHolds() const { return Step == EStep::Out && !(Helo && Helo->IsDown()); }

FVector AZSGameMode_Hosp::BotExfilGoal() const
{
	// (The test player waits with his team where the case was until it is down: there is nothing to be had outside before that.)
	if (const AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)); Me && BotMode != 0 && BotHolds() && Indoors(Me->GetActorLocation())) { return RoomAt(Room); }
	if (Helo && Helo->IsDown()) { FVector D = Helo->GetDoor(); D.Z = 0.0; return D; }
	return AZSSealMap::Layout().Point(TEXT("lz")) + FVector(-900.0, 400.0, 0.0);
}

bool AZSGameMode_Hosp::DevExtra(const FString& What, float A)
{
#if !UE_BUILD_SHIPPING
	AZSPlayerCharacter* Me = Cast<AZSPlayerCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0));
	if (!Me) { return Super::DevExtra(What, A); }
	if (What == TEXT("case") && Device)
	{
		const FVector At = Device->GetActorLocation() + Device->GetActorForwardVector() * 120.0;
		const float Yaw = Device->GetActorRotation().Yaw + 180.f;
		Me->TeleportTo(At + FVector(0.0, 0.0, 95.0), FRotator(0.f, Yaw, 0.f), false, true);
		if (AController* C = Me->GetController()) { C->SetControlRotation(FRotator(-18.f, Yaw, 0.f)); }
		if (A > 0.f) { Kneel(Me, true); }
		return true;
	}
	if (What == TEXT("clock"))
	{
		// (Tests: so many seconds left, and "clock -1": a wrong wire now.)
		if (A > 0.f) { ClockEnd = GetWorld()->GetTimeSeconds() + A; if (AZSGameState_Raid* GS = GetGameState<AZSGameState_Raid>()) { GS->OpsClockEnd = ClockEnd; } }
		UE_LOG(LogZS, Log, TEXT("PROVE clock: %.1f s left."), ClockEnd - GetWorld()->GetTimeSeconds());
		if (A < 0.f) { CutWire(Puzzle.Wires.IndexOfByKey(Puzzle.Order.Last())); UE_LOG(LogZS, Log, TEXT("PROVE clock, after a wrong wire: %.1f s left."), ClockEnd - GetWorld()->GetTimeSeconds()); }
		return true;
	}
	if (What == TEXT("cut")) { if (A >= 0.f) { Chosen = int32(A); CutWire(Chosen); } else { const int32 W = Puzzle.Wires.IndexOfByKey(Puzzle.Order[FMath::Min(NextWire, Puzzle.Order.Num() - 1)]); Chosen = W; CutWire(W); } return true; }
	if (What == TEXT("life")) { const FVector P = Me->GetActorLocation(); UE_LOG(LogZS, Log, TEXT("AMBER WARD: %d people, %d cars, %.2f ms a frame to move them; %d people within 50 m, %d within 100; %d of them in plain sight."), Life ? Life->CountPeople() : 0, Life ? Life->CountCars() : 0, Life ? Life->GetCost() : 0.0, Life ? Life->CountNear(P, 5000.f) : 0, Life ? Life->CountNear(P, 10000.f) : 0, Life ? Life->CountOpen(Me->GetPawnViewLocation(), 10000.f) : 0); return true; }
	if (What == TEXT("pages")) { Found = 0xE; TellScreen(); return true; }
	if (What == TEXT("step")) { SetStep(static_cast<EStep>(FMath::Clamp(int32(A), 0, 3))); return true; }
#endif
	return Super::DevExtra(What, A);
}

#undef LOCTEXT_NAMESPACE
