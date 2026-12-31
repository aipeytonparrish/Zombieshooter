// The SEAL raid's guns, put together from what the man has chosen (ZSSealGuns). Included by ZSWeapon_Collection.cpp: it uses
// that file's scopes and mounting. Weapon space, cm: X to the muzzle, Y right, Z up; read off each scan's profile.

namespace
{
	struct FSealFit
	{
		const TCHAR* Gun;
		const TCHAR* Optic;      // the glass it wears when nobody chose any (none: the holographic sight on its "~Rail")
		float RailZ;             // the top rail
		float DotX;              // where a small sight's middle goes
		float Eye4;              // the eyepiece of a short 4x
		float EyeLong;           // ...and of the long variable scope
		float LaserX, LaserZ;    // the aiming laser's middle on the top rail (0: none)
		FVector Light;           // the scout light: where its clamp meets the left rail
		FVector2D Under;         // a grip's place under the handguard (X, Z of the rail)
		FVector2D Bipod;
	};
	const FSealFit SealFits[] = {
		{ TEXT("SFCQB"),  nullptr,       10.35f, -7.f, -14.f, -21.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector },
		{ TEXT("SFM4"),   nullptr,       11.5f,  -6.f, -13.f, -20.f, 23.f, 11.5f, FVector(23.f, -2.45f, 8.5f), FVector2D(19.f, 5.7f), FVector2D(25.f, 5.7f) },
		{ TEXT("SF416"),  nullptr,       12.7f,  -5.f, -12.f, -19.f, 25.5f, 12.7f, FVector(25.5f, -2.95f, 9.2f), FVector2D(20.f, 5.6f), FVector2D(27.f, 5.6f) },
		{ TEXT("SFSCAR"), TEXT("LPVO"),  10.4f,  -6.f, -14.f, -21.5f, 12.f, 10.4f, FVector(13.f, -2.4f, 6.8f), FVector2D::ZeroVector, FVector2D::ZeroVector },
		{ TEXT("SFPDW"),  nullptr,       14.75f, -3.f, -8.f, -14.f, 16.f, 14.75f, FVector(17.f, -2.65f, 11.f), FVector2D::ZeroVector, FVector2D::ZeroVector },
		{ TEXT("SFShot"), nullptr,       10.3f,  -6.f, -13.f, -20.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector },
		{ TEXT("SFDMR"),  nullptr,       0.f,    0.f, 0.f, 0.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D(17.f, 1.5f) },
		{ TEXT("SFBolt"), TEXT("LPVO"),  8.9f,   -8.f, -22.f, -27.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D(15.f, 0.6f) },
		{ TEXT("SFLMG"),  nullptr,       12.8f,  -9.f, -17.f, -23.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector },
		{ TEXT("SFMK48"), TEXT("ELCAN"), 9.9f,   -7.f, -15.f, -22.f, 0.f, 0.f, FVector::ZeroVector, FVector2D::ZeroVector, FVector2D::ZeroVector },
	};

	FZSWeaponPart SealPart(const TCHAR* Name, const TCHAR* Mesh, const FTransform& At, bool bNoCamo)
	{
		FZSWeaponPart P;
		P.Name = FName(Name);
		P.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_Body.SM_%s_Body"), Mesh, Mesh, Mesh)));
		P.Offset = FTransform(FRotator(0.f, -90.f, 0.f)) * At;
		P.bNoCamo = bNoCamo;
		return P;
	}
}

static TAutoConsoleVariable<FString> CVarSealGunFit(TEXT("zs.Seal.GunFit"), TEXT(""),
	TEXT("SEAL raid, tuning: move a fitted part, \"Name:forward:right:up:size\" (cm, cm, cm, times; several with spaces; names Micro, Laser, Light, Grip, Bipod, Can). Read when the gun is made."));

static TAutoConsoleVariable<FString> CVarSealHip(TEXT("zs.Seal.Hip"), TEXT("3.4:-1.3:1.3"),
	TEXT("SEAL raid: his guns at the hip, moved by this from where the old rule puts them (forward:right:up, cm). Read when the gun is made."));
static TAutoConsoleVariable<float> CVarSealDot(TEXT("zs.Seal.Dot"), 60.f, TEXT("SEAL raid: how bright the lit dot and ring of the sights are (12: the old guns', lost on sunlit ground)."));

void AZSWeapon_Collection::FitRaidParts()
{
	if (!RaidGun) { return; }
	const FSealFit* Fit = nullptr;
	for (const FSealFit& X : SealFits) { if (FCString::Strcmp(X.Gun, RaidGun) == 0) { Fit = &X; } }
	if (!Fit) { return; }
	FZSWeaponStats& S = Stats;
	auto Has = [this](const TCHAR* A) { return Attachments.Contains(FName(A)); };
	auto Place = [](const TCHAR* Name, FVector At, const FRotator& Turn, float Size)
	{
		TArray<FString> Each;
		CVarSealGunFit.GetValueOnGameThread().ParseIntoArrayWS(Each);
		for (const FString& E : Each)
		{
			TArray<FString> V;
			E.ParseIntoArray(V, TEXT(":"));
			if (V.Num() < 4 || V[0] != Name) { continue; }
			At += FVector(FCString::Atof(*V[1]), FCString::Atof(*V[2]), FCString::Atof(*V[3]));
			if (V.Num() > 4) { Size = FMath::Clamp(FCString::Atof(*V[4]), 0.3f, 3.f); }
		}
		return FTransform(Turn, At, FVector(Size));
	};

	// ---- What he looks through ----
	FString Glass = Fit->Optic ? FString(Fit->Optic) : FString();
	for (const FName A : Attachments) { const FString N = A.ToString(); if (N.StartsWith(TEXT("OPT_"))) { Glass = N.RightChop(4); } }
	if (Fit->RailZ > 0.f && Glass == TEXT("MICRO"))
	{
		// The little tube on its riser, opened out so he sees through it, and a dot of our own on its axis.
		S.Parts.RemoveAll([](const FZSWeaponPart& P) { return P.Mesh.ToSoftObjectPath().ToString().Contains(TEXT("/SFHolo/")) || P.Name == FName(TEXT("Reticle")); });
		const FTransform At = Place(TEXT("Micro"), FVector(Fit->DotX, -0.36f, Fit->RailZ + 3.33f - 0.55f), FRotator::ZeroRotator, 1.f);
		S.Parts.Add(SealPart(TEXT("Micro"), TEXT("SFMicro"), At, true));
		const FVector Dot = At.TransformPosition(FVector(0.6f, 0.36f, 1.62f));
		FZSWeaponPart D;
		D.Name = TEXT("Reticle");
		D.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
		D.Offset = FTransform(FRotator::ZeroRotator, Dot, FVector(0.0014f));
		D.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")));
		D.bNoCamo = true;
		S.Parts.Add(D);
		S.HipOffset -= Dot - S.SightPoint;
		S.SightPoint = Dot;
		S.ADSEyeRelief = 14.f;
	}
	else if (Fit->RailZ > 0.f && (Glass == TEXT("LPVO") || Glass == TEXT("ELCAN") || Glass == TEXT("PRISM")))
	{
		for (const FOpticModel& M : OpticModels)
		{
			if (Glass != M.Id) { continue; }
			const FOpticPlace At{ RaidGun, Fit->RailZ, Glass == TEXT("LPVO") ? Fit->EyeLong : Fit->Eye4 };
			MountModel(S, RaidGun, M, At, true);
		}
	}

	{
		TArray<FString> V;
		CVarSealHip.GetValueOnGameThread().ParseIntoArray(V, TEXT(":"));
		if (V.Num() == 3) { AnimSet.HipViewOffset += FVector(FCString::Atof(*V[0]), FCString::Atof(*V[1]), FCString::Atof(*V[2])); }
		// (The long glass ends under his eye: the whole gun a little further out and lower, or it fills the corner of the screen.)
		if (Glass == TEXT("LPVO")) { AnimSet.HipViewOffset += FVector(3.f, 0.5f, -1.2f); }
	}

	// ---- The muzzle: the thicker can in the other's place ----
	if (Has(TEXT("MUZ_CAN")))
	{
		for (FZSWeaponPart& P : S.Parts)
		{
			if (P.Name != FName(TEXT("Suppressor"))) { continue; }
			P = SealPart(TEXT("Suppressor"), TEXT("SFCan"), Place(TEXT("Can"), P.Offset.GetLocation(), FRotator::ZeroRotator, 1.f), false);
			P.RequiredAttachment = TEXT("MUZ_SUPPRESSOR");
		}
	}

	// ---- Under the handguard ----
	if (Has(TEXT("UB_VGRIP")) && !Fit->Under.IsZero())
	{
		const FVector At(Fit->Under.X, -0.2f, Fit->Under.Y - 5.2f + 0.8f);
		S.Parts.Add(SealPart(TEXT("VertGrip"), TEXT("SFVert"), Place(TEXT("Grip"), At, FRotator::ZeroRotator, 1.f), false));
		ForeGripBar = FZSGripBar::Upright(FVector(At.X - 1.6f, -1.6f, At.Z - 5.2f), FVector(At.X + 1.6f, 1.6f, At.Z + 4.2f));
	}
	if (Has(TEXT("UB_BIPOD")) && !Fit->Bipod.IsZero())
	{
		// (Folded forward along the barrel: his to drop when he lies down.)
		const FTransform Top(FVector(0.f, 0.f, -9.6f));
		S.Parts.Add(SealPart(TEXT("Bipod"), TEXT("SFBipod"), Top * Place(TEXT("Bipod"), FVector(Fit->Bipod.X, 0.f, Fit->Bipod.Y), FRotator(78.f, 0.f, 0.f), 1.f), false));
	}

	// ---- Rails ----
	const bool bBoth = Has(TEXT("LAS_COMBO"));
	if ((bBoth || Has(TEXT("LAS_LASER"))) && Fit->LaserX > 0.f)
	{
		const FTransform At = Place(TEXT("Laser"), FVector(Fit->LaserX, -1.05f, Fit->LaserZ + 1.15f), FRotator::ZeroRotator, 0.88f);
		S.Parts.Add(SealPart(TEXT("Laser"), TEXT("SFLaser"), At, false));
		S.DevicePoints.Add(bBoth ? TEXT("LAS_COMBO") : TEXT("LAS_LASER"), At.TransformPosition(FVector(5.8f, 0.f, 0.8f)));
	}
	if ((bBoth || Has(TEXT("LAS_LIGHT"))) && !Fit->Light.IsZero())
	{
		// Its clamp turned from below to the side.
		const FTransform At = Place(TEXT("Light"), Fit->Light + FVector(0.f, -1.55f, 0.f), FRotator(0.f, 0.f, 90.f), 1.f);
		S.Parts.Add(SealPart(TEXT("Light"), TEXT("SFLight"), At, false));
	}
}

void AZSWeapon_Collection::BeginPlay()
{
	FitRaidParts();
	Super::BeginPlay();
	if (RaidGun)
	{
		for (UStaticMeshComponent* C : GetNoCamoParts())
		{
			UMaterialInterface* M = C ? C->GetMaterial(0) : nullptr;
			if (!M || !M->GetName().StartsWith(TEXT("M_ZS_Reticle"))) { continue; }
			UMaterialInstanceDynamic* D = UMaterialInstanceDynamic::Create(M, this);
			D->SetScalarParameterValue(TEXT("Intensity"), CVarSealDot.GetValueOnGameThread());
			D->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.035f, 0.015f));
			C->SetMaterial(0, D);
		}
		ZSSealGuns::Paint(PartComponents, GetNoCamoParts(), Attachments, this);
	}
}
