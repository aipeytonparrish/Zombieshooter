#include "Dev/ZSIconStudio.h"
#include "Zombieshooter.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/LightComponentBase.h"
#include "UObject/UObjectIterator.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "ImageUtils.h"
#include "ImageCore.h"
#include "Misc/Paths.h"
#include "HAL/IConsoleManager.h"
#include "RenderingThread.h"
#include "TextureResource.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponCatalog.h"
#include "Core/ZSGearCatalog.h"
#include "Core/ZSValuableCatalog.h"
#include "Profile/ZSProfileTypes.h"
#include "Engine/SkeletalMesh.h"
#include "Rendering/SkeletalMeshRenderData.h"
#include "Core/ZSCharacterCatalog.h"
#include "Animation/AnimSequence.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"

#if !UE_BUILD_SHIPPING
static TAutoConsoleVariable<float> CVarIconKey(TEXT("zs.Icon.Key"), 20.f, TEXT("Icon studio: key light brightness."));
static TAutoConsoleVariable<float> CVarIconFill(TEXT("zs.Icon.Fill"), 8.f, TEXT("Icon studio: fill light brightness."));
static TAutoConsoleVariable<float> CVarIconRim(TEXT("zs.Icon.Rim"), 50.f, TEXT("Icon studio: rim light brightness."));
static TAutoConsoleVariable<float> CVarIconEV(TEXT("zs.Icon.EV"), 2.5f, TEXT("Icon studio: exposure bias."));
static TAutoConsoleVariable<float> CVarIconWait(TEXT("zs.Icon.Wait"), 1.6f, TEXT("Icon studio: seconds a subject stands before its shot (texture streaming)."));
#endif

AZSIconStudio::AZSIconStudio()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bTickEvenWhenPaused = true;
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Capture = CreateDefaultSubobject<USceneCaptureComponent2D>(TEXT("Capture"));
	Capture->SetupAttachment(Root);
	Capture->bCaptureEveryFrame = false;
	Capture->bCaptureOnMovement = false;
	Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
	Capture->FOVAngle = 20.f;   // close to a flat product shot, without the orthographic renderer's gaps
	Capture->ShowFlags.SetFog(false);
	Capture->ShowFlags.SetVolumetricFog(false);
	Capture->ShowFlags.SetAtmosphere(false);
	Capture->ShowFlags.SetMotionBlur(false);
	Capture->ShowFlags.SetBloom(false);
	Capture->ShowFlags.SetTemporalAA(false);
	Capture->ShowFlags.SetAntiAliasing(true);
	Capture->ShowFlags.SetLensFlares(false);
	Capture->ShowFlags.SetVignette(false);
	Capture->ShowFlags.SetGrain(false);
	Capture->ShowFlags.SetDepthOfField(false);
	Capture->ShowFlags.SetEyeAdaptation(false);
	FPostProcessSettings& PP = Capture->PostProcessSettings;
	PP.bOverride_AutoExposureMethod = true;
	PP.AutoExposureMethod = AEM_Manual;
	PP.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
	PP.AutoExposureApplyPhysicalCameraExposure = false;
	PP.bOverride_AutoExposureBias = true;
	PP.AutoExposureBias = 0.f;
	PP.bOverride_BloomIntensity = true;
	PP.BloomIntensity = 0.f;
	PP.bOverride_VignetteIntensity = true;
	PP.VignetteIntensity = 0.f;
	PP.bOverride_FilmGrainIntensity = true;
	PP.FilmGrainIntensity = 0.f;
	PP.bOverride_SceneFringeIntensity = true;
	PP.SceneFringeIntensity = 0.f;
	Capture->PostProcessBlendWeight = 1.f;

	auto MakeLight = [this, Root](const TCHAR* Name, const FLinearColor& Color)
	{
		UPointLightComponent* L = CreateDefaultSubobject<UPointLightComponent>(Name);
		L->SetupAttachment(Root);
		L->SetCastShadows(false);
		L->bUseInverseSquaredFalloff = false;
		L->LightFalloffExponent = 2.f;
		L->SetLightColor(Color);
		L->LightingChannels.bChannel0 = true;    // also channel 0: a camo layer is see-through, lit through the translucency volume, which only takes channel-0 lights (nothing else is up here)
		L->LightingChannels.bChannel2 = true;   // the subjects only (they are moved to channel 2)
		return L;
	};
	KeyLight = MakeLight(TEXT("KeyLight"), FLinearColor(1.f, 0.95f, 0.88f));
	FillLight = MakeLight(TEXT("FillLight"), FLinearColor(0.78f, 0.86f, 1.f));
	RimLight = MakeLight(TEXT("RimLight"), FLinearColor(1.f, 0.82f, 0.62f));
}

void AZSIconStudio::VisibleComponents(AActor* Subject, TArray<UPrimitiveComponent*>& Out)
{
	if (!Subject)
	{
		return;
	}
	TArray<UPrimitiveComponent*> Prims;
	Subject->GetComponents<UPrimitiveComponent>(Prims);
	for (UPrimitiveComponent* Prim : Prims)
	{
		if (Prim && Prim->IsRegistered() && Prim->IsVisible() && !Prim->bHiddenInGame && Prim->GetFName() != TEXT("DriverMesh")
			&& (Prim->IsA<UStaticMeshComponent>() || Prim->IsA<USkinnedMeshComponent>()))
		{
			Out.Add(Prim);
		}
	}
}

void AZSIconStudio::EnsureTargets(int32 W, int32 H)
{
	if (!ColorTarget || ColorTarget->SizeX != W || ColorTarget->SizeY != H)
	{
		ColorTarget = NewObject<UTextureRenderTarget2D>(this);
		ColorTarget->RenderTargetFormat = RTF_RGBA8;
		ColorTarget->ClearColor = FLinearColor::Black;
		ColorTarget->InitAutoFormat(W, H);
		ColorTarget->UpdateResourceImmediate(true);
		DepthTarget = NewObject<UTextureRenderTarget2D>(this);
		DepthTarget->RenderTargetFormat = RTF_RGBA16f;
		DepthTarget->ClearColor = FLinearColor(65000.f, 0.f, 0.f, 0.f);
		DepthTarget->InitAutoFormat(W, H);
		DepthTarget->UpdateResourceImmediate(true);
	}
}

void AZSIconStudio::PlaceLights(const FVector& Center, const FRotator& View, float Radius)
{
	const FQuat Q = View.Quaternion();
	const FVector Fwd = Q.GetForwardVector(), Right = Q.GetRightVector(), Up = Q.GetUpVector();
	const float R = FMath::Max(Radius, 10.f);
	// Key: high on the camera's left, in front. Fill: low on the right. Rim: behind and above, for the edge highlight.
	KeyLight->SetWorldLocation(Center + (-Right * 0.9f + Up * 1.1f - Fwd * 1.2f) * R * 1.6f);
	FillLight->SetWorldLocation(Center + (Right * 1.2f + Up * 0.1f - Fwd * 1.f) * R * 1.8f);
	RimLight->SetWorldLocation(Center + (Right * 0.4f + Up * 1.2f + Fwd * 1.3f) * R * 1.5f);
	for (UPointLightComponent* L : { KeyLight.Get(), FillLight.Get(), RimLight.Get() })
	{
		L->SetAttenuationRadius(R * 8.f);
	}
#if !UE_BUILD_SHIPPING
	KeyLight->SetIntensity(CVarIconKey.GetValueOnGameThread());
	FillLight->SetIntensity(CVarIconFill.GetValueOnGameThread());
	RimLight->SetIntensity(CVarIconRim.GetValueOnGameThread());
	Capture->PostProcessSettings.AutoExposureBias = CVarIconEV.GetValueOnGameThread();
#endif
}

bool AZSIconStudio::Shoot(const TArray<UPrimitiveComponent*>& Comps, const FRotator& View, int32 W, int32 H, float Fill, const FString& File, float ExtraEV, const FBox* FocusBox)
{
	// Framing: the subjects' bounds seen along View, generously (the picture is cropped to what was drawn afterwards).
	FBox Box(ForceInit);
	for (UPrimitiveComponent* Prim : Comps)
	{
		if (Prim)
		{
			const FBoxSphereBounds B = Prim->Bounds;
			Box += FBox::BuildAABB(B.Origin, B.BoxExtent / FMath::Max(1.f, Prim->BoundsScale));
		}
	}
	if (FocusBox && FocusBox->IsValid)
	{
		Box = *FocusBox;
	}
	if (!Box.IsValid)
	{
		return false;
	}
	const int32 SS = 3;   // shot at three times the size: smooth edges once averaged down
	const int32 CW = FMath::Min(W * SS, 4096), CH = FMath::Min(H * SS, 4096);
	EnsureTargets(CW, CH);

	const FQuat Q = View.Quaternion();
	const FVector Fwd = Q.GetForwardVector(), Right = Q.GetRightVector(), Up = Q.GetUpVector();
	FVector C = Box.GetCenter();
	float HW = 0.f, HH = 0.f, HD = 0.f;
	for (int32 i = 0; i < 8; ++i)
	{
		const FVector Corner((i & 1) ? Box.Max.X : Box.Min.X, (i & 2) ? Box.Max.Y : Box.Min.Y, (i & 4) ? Box.Max.Z : Box.Min.Z);
		const FVector D = Corner - C;
		HW = FMath::Max(HW, FMath::Abs(FVector::DotProduct(D, Right)));
		HH = FMath::Max(HH, FMath::Abs(FVector::DotProduct(D, Up)));
		HD = FMath::Max(HD, FMath::Abs(FVector::DotProduct(D, Fwd)));
	}
	const float TanH = FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle * 0.5f));
	const float TanV = TanH * CH / CW;
	float Dist = FMath::Max(HW / (TanH * 0.8f), HH / (TanV * 0.8f)) + HD + 5.f;
	float LightRadius = Box.GetExtent().Size();

	Capture->ClearShowOnlyComponents();
	for (UPrimitiveComponent* Prim : Comps)
	{
		if (Prim)
		{
			Prim->SetLightingChannels(false, false, true);
			Capture->ShowOnlyComponent(Prim);
		}
	}
	TArray<FColor> Colors;
	TArray<FFloat16Color> Depths;
	TArray<uint8> Mask;
	Mask.SetNumUninitialized(CW * CH);
	int32 MinX = CW, MinY = CH, MaxX = -1, MaxY = -1;
	double Lum = 0.0;
	int32 Covered = 0;
	float DMin = 0.f, DMax = 0.f;
	// Shot, then (when what was drawn is small in the frame - one part of a body, a small item) shot again, closer.
	for (int32 Pass = 0; Pass < 2; ++Pass)
	{
		Capture->SetWorldLocationAndRotation(C - Fwd * Dist, View);
		PlaceLights(C, View, LightRadius);
		Capture->PostProcessSettings.AutoExposureBias += ExtraEV;
		// The lights and the camera just moved: hand that to the renderer before the shot (captured at once, the lights'
		// GPU-scene data was a frame old - "Data for Id ... in GPU Scene Lights is stale", a handled ensure).
		GetWorld()->SendAllEndOfFrameUpdates();
		Capture->TextureTarget = ColorTarget;
		Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorLDR;
		Capture->CaptureScene();
		Capture->TextureTarget = DepthTarget;
		Capture->CaptureSource = ESceneCaptureSource::SCS_SceneDepth;
		Capture->CaptureScene();
		FlushRenderingCommands();
		if (!ColorTarget->GameThread_GetRenderTargetResource()->ReadPixels(Colors) || !DepthTarget->GameThread_GetRenderTargetResource()->ReadFloat16Pixels(Depths)
			|| Colors.Num() != CW * CH || Depths.Num() != CW * CH)
		{
			UE_LOG(LogZS, Warning, TEXT("[Icons] %s: could not read the shot back"), *File);
			return false;
		}
		// What was drawn: anything nearer than the far background.
		const float Far = Dist + HD * 3.f + 200.f;
		MinX = CW; MinY = CH; MaxX = -1; MaxY = -1;
		Lum = 0.0;
		Covered = 0;
		DMin = BIG_NUMBER; DMax = 0.f;
		for (int32 Y = 0; Y < CH; ++Y)
		{
			for (int32 X = 0; X < CW; ++X)
			{
				const int32 I = Y * CW + X;
				const float Dp = Depths[I].R.GetFloat();
				const bool bIn = Dp < Far;
				Mask[I] = bIn ? 1 : 0;
				if (bIn)
				{
					MinX = FMath::Min(MinX, X); MaxX = FMath::Max(MaxX, X);
					MinY = FMath::Min(MinY, Y); MaxY = FMath::Max(MaxY, Y);
					DMin = FMath::Min(DMin, Dp); DMax = FMath::Max(DMax, Dp);
					Lum += (Colors[I].R + Colors[I].G + Colors[I].B) / 3.0;
					++Covered;
				}
			}
		}
		if (Covered < 16)
		{
			UE_LOG(LogZS, Warning, TEXT("[Icons] %s: nothing was drawn"), *File);
			return false;
		}
		const float BW0 = MaxX - MinX + 1, BH0 = MaxY - MinY + 1;
		if (Pass > 0 || (BW0 > CW * 0.45f || BH0 > CH * 0.45f))
		{
			break;
		}
		// Re-aim at what was drawn: its middle, at its own depth, filling the frame.
		const float Dc = (DMin + DMax) * 0.5f;
		const float Upp = 2.f * Dc * TanH / CW;   // world units per capture pixel at that depth
		const FVector Cam = C - Fwd * Dist;
		C = Cam + Fwd * Dc + Right * (((MinX + MaxX + 1) * 0.5f - CW * 0.5f) * Upp) - Up * (((MinY + MaxY + 1) * 0.5f - CH * 0.5f) * Upp);
		HW = BW0 * 0.5f * Upp;
		HH = BH0 * 0.5f * Upp;
		HD = FMath::Max(2.f, (DMax - DMin) * 0.5f);
		Dist = FMath::Max(HW / (TanH * 0.8f), HH / (TanV * 0.8f)) + HD + 5.f;
		LightRadius = FMath::Max3(HW, HH, HD) * 1.7f;
	}
	// Crop: the drawn area, centred, filling Fill of the picture in its tighter direction.
	const float BW = MaxX - MinX + 1, BH = MaxY - MinY + 1;
	const float Scale = FMath::Max(BW / (W * Fill), BH / (H * Fill));   // capture pixels per output pixel
	const float CX = (MinX + MaxX + 1) * 0.5f, CY = (MinY + MaxY + 1) * 0.5f;
	const float X0 = CX - W * 0.5f * Scale, Y0 = CY - H * 0.5f * Scale;
	const int32 Taps = FMath::Clamp(FMath::CeilToInt(Scale), 1, 6);
	TArray<FColor> Out;
	Out.SetNumZeroed(W * H);
	for (int32 Y = 0; Y < H; ++Y)
	{
		for (int32 X = 0; X < W; ++X)
		{
			float R = 0.f, G = 0.f, B = 0.f;
			int32 In = 0, All = 0;
			for (int32 ty = 0; ty < Taps; ++ty)
			{
				for (int32 tx = 0; tx < Taps; ++tx)
				{
					const int32 SX = FMath::FloorToInt(X0 + (X + (tx + 0.5f) / Taps) * Scale);
					const int32 SY = FMath::FloorToInt(Y0 + (Y + (ty + 0.5f) / Taps) * Scale);
					++All;
					if (SX < 0 || SY < 0 || SX >= CW || SY >= CH) { continue; }
					const int32 I = SY * CW + SX;
					if (!Mask[I]) { continue; }
					++In;
					R += Colors[I].R; G += Colors[I].G; B += Colors[I].B;
				}
			}
			if (In > 0)
			{
				// Colour from the covered taps only (no dark fringe), alpha from the share covered.
				Out[Y * W + X] = FColor(FMath::RoundToInt(R / In), FMath::RoundToInt(G / In), FMath::RoundToInt(B / In), FMath::RoundToInt(255.f * In / All));
			}
		}
	}
	if (bLive)
	{
		// A menu's live picture: straight into a texture of its own (FColor is BGRA in memory), kept by key.
		UTexture2D* Tex = UTexture2D::CreateTransient(W, H, PF_B8G8R8A8);
		if (!Tex || !Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0)
		{
			Pending.Remove(File);
			return false;
		}
		Tex->SRGB = true;
		Tex->LODGroup = TEXTUREGROUP_UI;
		void* Data = Tex->GetPlatformData()->Mips[0].BulkData.Lock(LOCK_READ_WRITE);
		FMemory::Memcpy(Data, Out.GetData(), static_cast<SIZE_T>(W) * H * sizeof(FColor));
		Tex->GetPlatformData()->Mips[0].BulkData.Unlock();
		Tex->UpdateResource();
		Pictures.Add(File, Tex);
		Pending.Remove(File);
		UE_LOG(LogZS, Log, TEXT("[Icons] live picture %s (%dx%d, drawn %dx%d)"), *File, W, H, FMath::RoundToInt(BW), FMath::RoundToInt(BH));
		return true;
	}
	const FString Path = FPaths::ProjectSavedDir() / TEXT("Icons") / File;
	IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
	FImageView Image(Out.GetData(), W, H, ERawImageFormat::BGRA8);
	const bool bSaved = FImageUtils::SaveImageByExtension(*Path, Image);
	UE_LOG(LogZS, Warning, TEXT("[Icons] %s %s (%dx%d, drawn %dx%d of %dx%d, mean %.0f)"), bSaved ? TEXT("wrote") : TEXT("FAILED"), *File, W, H,
		FMath::RoundToInt(BW), FMath::RoundToInt(BH), CW, CH, Lum / Covered);
	return bSaved;
}

AZSWeaponBase* AZSIconStudio::SpawnGun(FName ItemId, const TArray<FName>& Attachments, FName Camo)
{
	const ZSWeaponCatalog::FEntry* E = ZSWeaponCatalog::Find(ItemId);
	if (!E || !E->Class)
	{
		return nullptr;
	}
	const FTransform T(FRotator::ZeroRotator, StudioPoint());
	AZSWeaponBase* Gun = GetWorld()->SpawnActorDeferred<AZSWeaponBase>(E->Class, T, this, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
	if (!Gun)
	{
		return nullptr;
	}
	Gun->Attachments = Attachments;
	Gun->ItemId = ItemId;
	Gun->FinishSpawning(T);
	Gun->PrepareThirdPerson();
	Gun->SeatMagazinesForStill();   // (no hands here to pose its rig: the magazine where the gun's parts put it)
	Gun->SetActorEnableCollision(false);
	Gun->ApplyCamo(Camo.IsNone() ? FName(TEXT("NONE")) : Camo);
	return Gun;
}

void AZSIconStudio::QueueWeapons()
{
	for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
	{
		FJob Job;
		Job.File = FString::Printf(TEXT("Weapons/%s.png"), *E.ItemId.ToString());
		Job.W = 1024;
		Job.H = 512;
		Job.Fill = 0.9f;
		Job.View = FRotator(-3.f, -90.f, 0.f);   // from the gun's right: muzzle to the right of the picture
		const FName Id = E.ItemId;
		TSharedRef<TWeakObjectPtr<AZSWeaponBase>> Made = MakeShared<TWeakObjectPtr<AZSWeaponBase>>();
		Job.Spawn = [Id, Made](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			AZSWeaponBase* Gun = Studio.SpawnGun(Id, {}, NAME_None);
			*Made = Gun;
			VisibleComponents(Gun, Out);
			return Out.Num() > 0;
		};
		Job.Cleanup = [Made]() { if (Made->IsValid()) { Made->Get()->Destroy(); } };
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueCamos()
{
	// Each camo on the same rifle, side-on: what the pattern looks like on a gun. A camo shot straight after a different
	// camo material (or none) came out bare - its layer wasn't drawn yet - so each is put on a throwaway gun first.
	TArray<TPair<FName, bool>> Order;
	for (const ZSWeaponCatalog::FCamo& Cm : ZSWeaponCatalog::Camos())
	{
		if (Cm.Id != TEXT("NONE")) { Order.Add({ Cm.Id, false }); }
		Order.Add({ Cm.Id, true });
	}
	for (const TPair<FName, bool>& O : Order)
	{
		const ZSWeaponCatalog::FCamo& Cm = *ZSWeaponCatalog::FindCamo(O.Key);
		FJob Job;
		Job.File = O.Value ? FString::Printf(TEXT("Camos/%s.png"), *Cm.Id.ToString()) : FString();
		Job.W = 1024;
		Job.H = 512;
		Job.Fill = 0.9f;
		Job.View = FRotator(-3.f, -90.f, 0.f);
		const FName CamoId = Cm.Id;
		TSharedRef<TWeakObjectPtr<AZSWeaponBase>> Made = MakeShared<TWeakObjectPtr<AZSWeaponBase>>();
		Job.Spawn = [CamoId, Made](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			AZSWeaponBase* Gun = Studio.SpawnGun(TEXT("AR_SCARL"), {}, CamoId);
			*Made = Gun;
			// Full metal (gold) mirrors the studio's black sky and reads as black; ease it off for the picture.
			if (Gun)
			{
				TArray<UMeshComponent*> Meshes;
				Gun->GetComponents(Meshes);
				for (UMeshComponent* M : Meshes)
				{
					if (UMaterialInstanceDynamic* MID = M ? Cast<UMaterialInstanceDynamic>(M->GetOverlayMaterial()) : nullptr)
					{
						float Metal = 0.f;
						if (MID->GetScalarParameterValue(TEXT("Metal"), Metal) && Metal > 0.5f) { MID->SetScalarParameterValue(TEXT("Metal"), 0.3f); }
					}
				}
			}
			VisibleComponents(Gun, Out);
			return Out.Num() > 0;
		};
		Job.Cleanup = [Made]() { if (Made->IsValid()) { Made->Get()->Destroy(); } };
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueCharms()
{
	for (const ZSWeaponCatalog::FCharm& Ch : ZSWeaponCatalog::Charms())
	{
		if (!Ch.Mesh)
		{
			continue;
		}
		FJob Job;
		Job.File = FString::Printf(TEXT("Charms/%s.png"), *Ch.Id.ToString());
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.8f;
		Job.View = FRotator(-12.f, -70.f, 0.f);
		const FString MeshPath = Ch.Mesh;
		const FString MatFrom = Ch.MaterialFrom ? FString(Ch.MaterialFrom) : FString();
		const FRotator Rot = Ch.Rotation;
		Job.Spawn = [MeshPath, MatFrom, Rot](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *MeshPath);
			if (!Mesh) { return false; }
			UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(&Studio);
			Comp->SetStaticMesh(Mesh);
			if (!MatFrom.IsEmpty())
			{
				if (UStaticMesh* From = LoadObject<UStaticMesh>(nullptr, *MatFrom)) { Comp->SetMaterial(0, From->GetMaterial(0)); }
			}
			Comp->SetWorldLocationAndRotation(StudioPoint(), Rot);
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->RegisterComponentWithWorld(Studio.GetWorld());
			Studio.Hold(Comp);
			Out.Add(Comp);
			return true;
		};
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueAttachments()
{
	// Each attachment on its own: fitted to a gun that takes it, photographed without the gun (the parts a bare copy of
	// the same gun doesn't have). Ammo has no part - the menu shows a cartridge for it (UI/ZSIcons.h).
	for (const ZSWeaponCatalog::FAttachment& A : ZSWeaponCatalog::Attachments())
	{
		if (A.Id.ToString().StartsWith(TEXT("AMMO_")))
		{
			continue;
		}
		FJob Job;
		Job.File = FString::Printf(TEXT("Attachments/%s.png"), *A.Id.ToString());
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.86f;
		Job.View = FRotator(-12.f, -62.f, 0.f);
		Job.ExtraEV = 1.f;   // black anodised parts
		const FName AttId = A.Id;
		TSharedRef<TArray<TWeakObjectPtr<AActor>>> Made = MakeShared<TArray<TWeakObjectPtr<AActor>>>();
		Job.Spawn = [AttId, Made](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			for (const ZSWeaponCatalog::FEntry& E : ZSWeaponCatalog::All())
			{
				if (!E.Attachments.Contains(AttId))
				{
					continue;
				}
				AZSWeaponBase* Bare = Studio.SpawnGun(E.ItemId, {}, NAME_None);
				AZSWeaponBase* Fitted = Studio.SpawnGun(E.ItemId, { AttId }, NAME_None);
				TSet<const UStaticMesh*> BareMeshes;
				TArray<UPrimitiveComponent*> Comps;
				VisibleComponents(Bare, Comps);
				for (UPrimitiveComponent* P : Comps)
				{
					if (const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(P)) { BareMeshes.Add(S->GetStaticMesh()); }
				}
				Comps.Reset();
				VisibleComponents(Fitted, Comps);
				for (UPrimitiveComponent* P : Comps)
				{
					const UStaticMeshComponent* S = Cast<UStaticMeshComponent>(P);
					if (S && S->GetStaticMesh() && !BareMeshes.Contains(S->GetStaticMesh())) { Out.Add(P); }
				}
				if (Bare) { Bare->Destroy(); }
				if (Out.Num() > 0)
				{
					Made->Add(Fitted);
					return true;
				}
				if (Fitted) { Fitted->Destroy(); }
			}
			return false;
		};
		Job.Cleanup = [Made]() { for (const TWeakObjectPtr<AActor>& M : *Made) { if (M.IsValid()) { M->Destroy(); } } };
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueGear()
{
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const ZSGearCatalog::FGear& G : ZSGearCatalog::All())
	{
		FJob Job;
		Job.File = FString::Printf(TEXT("Gear/%s.png"), *G.Id.ToString());
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.86f;
		const FName GearId = G.Id;
		if (G.Mesh)
		{
			// A mask or head wrap: the piece itself, in its colour, three-quarters on.
			Job.View = FRotator(-6.f, -55.f, 0.f);
			Job.Spawn = [GearId, Paint](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
			{
				const ZSGearCatalog::FGear* Gear = ZSGearCatalog::Find(GearId);
				UStaticMesh* Mesh = Gear ? LoadObject<UStaticMesh>(nullptr, Gear->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet) : nullptr;
				if (!Mesh)
				{
					return false;
				}
				UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(&Studio);
				C->SetStaticMesh(Mesh);
				C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				C->SetWorldLocation(StudioPoint());
				if (Paint)
				{
					UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, C);
					MID->SetVectorParameterValue(TEXT("Color"), Gear->Color);
					C->SetMaterial(0, MID);
				}
				C->RegisterComponent();
				Studio.Hold(C);
				Out.Add(C);
				return true;
			};
		}
		else if (G.bModularOnly)
		{
			// One of the survivor's own parts: the survivor wearing it, every other part hidden, so the piece stands alone.
			// Packs, ropes and tools hang on the back: seen from behind.
			const bool bBack = G.Show.Contains(FName(TEXT("M_Backpack"))) || G.Show.Contains(FName(TEXT("M_Axe"))) || G.Show.Contains(FName(TEXT("M_Shovel")));
			Job.View = bBack ? FRotator(-8.f, 62.f, 0.f) : FRotator(-6.f, -62.f, 0.f);
			Job.ExtraEV = 1.2f;   // the survivor's cloth is dark under studio light
			Job.Spawn = [GearId](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
			{
				const ZSGearCatalog::FGear* Gear = ZSGearCatalog::Find(GearId);
				USkeletalMesh* Base = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/PostApoSurvivor/Models/SK_Post_Apo_Survivor_a.SK_Post_Apo_Survivor_a"), nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Gear || !Base)
				{
					return false;
				}
				USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(&Studio);
				Body->SetSkeletalMeshAsset(Base);
				Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Body->SetWorldLocation(StudioPoint());
				Body->RegisterComponent();
				FZSCharacterLook Look;
				ZSGearCatalog::WornIn(Look, Gear->Slot) = GearId;
				ZSGearCatalog::ApplyOutfit(Body, Look);
				TSet<FName> Keep(Gear->Show);
				if (!Gear->MatSlot.IsNone()) { Keep.Add(Gear->MatSlot); }
				USkeletalMesh* Mesh = Cast<USkeletalMesh>(Body->GetSkinnedAsset());
				const FSkeletalMeshRenderData* RD = Mesh ? Mesh->GetResourceForRendering() : nullptr;
				if (!RD)
				{
					Body->DestroyComponent();
					return false;
				}
				const TArray<FSkeletalMaterial>& Mats = Mesh->GetMaterials();
				for (int32 Lod = 0; Lod < RD->LODRenderData.Num(); ++Lod)
				{
					const TArray<FSkelMeshRenderSection>& Sections = RD->LODRenderData[Lod].RenderSections;
					for (int32 s = 0; s < Sections.Num(); ++s)
					{
						int32 MatIndex = Sections[s].MaterialIndex;
						if (const FSkeletalMeshLODInfo* Info = Mesh->GetLODInfo(Lod); Info && Info->LODMaterialMap.IsValidIndex(s) && Info->LODMaterialMap[s] != INDEX_NONE)
						{
							MatIndex = Info->LODMaterialMap[s];
						}
						const bool bShow = Mats.IsValidIndex(MatIndex) && Keep.Contains(Mats[MatIndex].MaterialSlotName);
						Body->ShowMaterialSection(MatIndex, s, bShow, Lod);
					}
				}
				Studio.Hold(Body);
				Out.Add(Body);
				return true;
			};
		}
		else
		{
			continue;
		}
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueBodies()
{
	// Each survivor standing in their own idle, three-quarters on (the modular one in the default outfit).
	for (int32 i = 0; i < ZSCharacterCatalog::Bodies().Num(); ++i)
	{
		FJob Job;
		Job.File = FString::Printf(TEXT("Bodies/BODY_%d.png"), i);
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.92f;
		Job.View = FRotator(-4.f, -68.f, 0.f);
		Job.ExtraEV = 1.2f;   // dark cloth under studio light
		Job.Spawn = [i](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			USkeletalMesh* Mesh = ZSCharacterCatalog::LoadBody(i);
			if (!Mesh)
			{
				return false;
			}
			USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(&Studio);
			Body->SetSkeletalMeshAsset(Mesh);
			Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Body->SetWorldLocation(StudioPoint());
			Body->RegisterComponent();
			if (i == ZSCharacterCatalog::ModularBody)
			{
				FZSCharacterLook Look;
				Look.Body = i;
				ZSGearCatalog::ApplyOutfit(Body, Look);
			}
			if (UAnimSequence* Idle = ZSCharacterCatalog::LoadIdle(i))
			{
				Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
				Body->PlayAnimation(Idle, true);
			}
			Studio.Hold(Body);
			Out.Add(Body);
			return true;
		};
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueGloves()
{
	// Each glove set: the right hand and forearm, back of the hand up, close (the rig's arms stand out to the sides).
	for (int32 i = 0; i < ZSCharacterCatalog::Arms().Num(); ++i)
	{
		FJob Job;
		Job.File = FString::Printf(TEXT("Gloves/ARMS_%d.png"), i);
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.9f;
		Job.View = FRotator(-50.f, -115.f, 0.f);   // from above: the back of the hand
		Job.ExtraEV = 0.8f;
		TSharedRef<TWeakObjectPtr<USkeletalMeshComponent>> ArmsRef = MakeShared<TWeakObjectPtr<USkeletalMeshComponent>>();
		Job.Spawn = [i, ArmsRef](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			USkeletalMesh* Mesh = ZSCharacterCatalog::LoadArms(i);
			if (!Mesh)
			{
				return false;
			}
			USkeletalMeshComponent* Arms = NewObject<USkeletalMeshComponent>(&Studio);
			Arms->SetSkeletalMeshAsset(Mesh);
			Arms->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Arms->SetWorldLocation(StudioPoint());
			Arms->RegisterComponent();
			ZSCharacterCatalog::ApplyTint(Arms, 0);
			*ArmsRef = Arms;
			Studio.Hold(Arms);
			Out.Add(Arms);
			return true;
		};
		Job.Focus = [ArmsRef]()
		{
			FBox B(ForceInit);
			if (const USkeletalMeshComponent* Arms = ArmsRef->Get())
			{
				for (const TCHAR* Bone : { TEXT("hand_r"), TEXT("index_03_r"), TEXT("middle_03_r"), TEXT("thumb_03_r"), TEXT("pinky_03_r") })
				{
					if (Arms->GetBoneIndex(Bone) != INDEX_NONE)
					{
						B += Arms->GetBoneLocation(Bone);
					}
				}
				// And the cuff: a hand's length back up the forearm from the wrist.
				if (Arms->GetBoneIndex(TEXT("lowerarm_r")) != INDEX_NONE && Arms->GetBoneIndex(TEXT("hand_r")) != INDEX_NONE)
				{
					const FVector W = Arms->GetBoneLocation(TEXT("hand_r"));
					B += W + (Arms->GetBoneLocation(TEXT("lowerarm_r")) - W).GetSafeNormal() * 9.f;
				}
			}
			return B.IsValid ? B.ExpandBy(3.f) : B;
		};
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::QueueZombies()
{
	// The two zombies (whole, and the head close up): pictures for the contracts about killing them.
	struct FZ { const TCHAR* Id; const TCHAR* Mesh; const TCHAR* Idle; };
	static const FZ Zs[] = {
		{ TEXT("CITY"), TEXT("/Game/ZombieCity01/Mesh/SK_ZombieCity01.SK_ZombieCity01"), TEXT("/Game/ZombieCity01/Animations/Anim_ZombieCity01_Idle1.Anim_ZombieCity01_Idle1") },
		{ TEXT("DOCTOR"), TEXT("/Game/ZombieDoctor/Mesh/SK_ZombieDoctor.SK_ZombieDoctor"), TEXT("/Game/ZombieDoctor/Animations/Anim_ZombieDoctor_Idle1.Anim_ZombieDoctor_Idle1") },
	};
	for (const FZ& Z : Zs)
	{
		for (int32 bHead = 0; bHead < 2; ++bHead)
		{
			FJob Job;
			Job.File = FString::Printf(TEXT("Zombies/%s%s.png"), Z.Id, bHead ? TEXT("_HEAD") : TEXT(""));
			Job.W = 512;
			Job.H = 512;
			Job.Fill = bHead ? 0.95f : 0.92f;
			Job.View = bHead ? FRotator(-2.f, -75.f, 0.f) : FRotator(-4.f, -68.f, 0.f);
			Job.ExtraEV = 1.3f;   // grey, dirty skin and cloth
			TSharedRef<TWeakObjectPtr<USkeletalMeshComponent>> BodyRef = MakeShared<TWeakObjectPtr<USkeletalMeshComponent>>();
			const FString MeshPath = Z.Mesh, IdlePath = Z.Idle;
			Job.Spawn = [MeshPath, IdlePath, BodyRef](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
			{
				USkeletalMesh* Mesh = LoadObject<USkeletalMesh>(nullptr, *MeshPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
				if (!Mesh)
				{
					return false;
				}
				USkeletalMeshComponent* Body = NewObject<USkeletalMeshComponent>(&Studio);
				Body->SetSkeletalMeshAsset(Mesh);
				Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
				Body->SetWorldLocation(StudioPoint());
				Body->RegisterComponent();
				if (UAnimSequence* Idle = LoadObject<UAnimSequence>(nullptr, *IdlePath, nullptr, LOAD_NoWarn | LOAD_Quiet))
				{
					Body->SetAnimationMode(EAnimationMode::AnimationSingleNode);
					Body->PlayAnimation(Idle, true);
				}
				*BodyRef = Body;
				Studio.Hold(Body);
				Out.Add(Body);
				return true;
			};
			if (bHead)
			{
				Job.Focus = [BodyRef]()
				{
					FBox B(ForceInit);
					if (const USkeletalMeshComponent* Body = BodyRef->Get())
					{
						if (Body->GetBoneIndex(TEXT("head")) != INDEX_NONE)
						{
							const FVector H = Body->GetBoneLocation(TEXT("head"));
							B += H + FVector(0.f, 0.f, 22.f);   // the crown
							B += H - FVector(0.f, 0.f, 14.f);   // the chin and neck
						}
					}
					return B.IsValid ? B.ExpandBy(12.f) : B;
				};
			}
			Jobs.Add(MoveTemp(Job));
		}
	}
}

void AZSIconStudio::QueueValuables()
{
	UMaterialInterface* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/ZS/Materials/M_ZS_Paint.M_ZS_Paint"), nullptr, LOAD_NoWarn | LOAD_Quiet);
	for (const ZSValuableCatalog::FEntry& V : ZSValuableCatalog::All())
	{
		FJob Job;
		Job.File = FString::Printf(TEXT("Valuables/%s.png"), *V.Id.ToString());
		Job.W = 512;
		Job.H = 512;
		Job.Fill = 0.84f;
		Job.View = FRotator(-24.f, -58.f, 0.f);   // from above at an angle: how it lies on a shelf
		const FName Id = V.Id;
		Job.Spawn = [Id, Paint](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
		{
			const ZSValuableCatalog::FEntry* E = ZSValuableCatalog::Find(Id);
			if (!E)
			{
				return false;
			}
			const bool bBlock = E->Mesh == nullptr;
			UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, bBlock ? TEXT("/Engine/BasicShapes/Cube.Cube") : E->Mesh, nullptr, LOAD_NoWarn | LOAD_Quiet);
			if (!Mesh)
			{
				return false;
			}
			UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(&Studio);
			C->SetStaticMesh(Mesh);
			C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			C->SetWorldLocation(StudioPoint());
			if (bBlock)
			{
				C->SetWorldScale3D(E->PaintSize / 100.f);
				if (Paint)
				{
					UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Paint, C);
					MID->SetVectorParameterValue(TEXT("Color"), E->Paint);
					C->SetMaterial(0, MID);
				}
			}
			C->RegisterComponent();
			Studio.Hold(C);
			Out.Add(C);
			return true;
		};
		Jobs.Add(MoveTemp(Job));
	}
}

void AZSIconStudio::Start(const FString& Kind)
{
	Jobs.Reset();
	JobIndex = -1;
	Written = 0;
	TArray<FString> Kinds;
	Kind.ParseIntoArray(Kinds, TEXT(","));
	const bool bAll = Kinds.Num() == 0 || Kinds.Contains(TEXT("All"));   // FString compares ignore case
	if (bAll || Kinds.Contains(TEXT("Weapons"))) { QueueWeapons(); }
	if (bAll || Kinds.Contains(TEXT("Camos"))) { QueueCamos(); }
	if (bAll || Kinds.Contains(TEXT("Charms"))) { QueueCharms(); }
	if (bAll || Kinds.Contains(TEXT("Attachments"))) { QueueAttachments(); }
	if (bAll || Kinds.Contains(TEXT("Gear"))) { QueueGear(); }
	if (bAll || Kinds.Contains(TEXT("Valuables"))) { QueueValuables(); }
	if (bAll || Kinds.Contains(TEXT("Bodies"))) { QueueBodies(); }
	if (bAll || Kinds.Contains(TEXT("Gloves"))) { QueueGloves(); }
	if (bAll || Kinds.Contains(TEXT("Zombies"))) { QueueZombies(); }
	UE_LOG(LogZS, Warning, TEXT("[Icons] %d pictures to take (%s)"), Jobs.Num(), *Kind);
	if (Jobs.Num() == 0)
	{
		Destroy();   // nothing to shoot (a mistyped kind): leave the level as it was
		return;
	}
	SetLevelLights(false);
}

void AZSIconStudio::ReleaseHeld()
{
	for (UObject* O : Held)
	{
		if (UActorComponent* AC = Cast<UActorComponent>(O)) { AC->DestroyComponent(); }
		else if (AActor* A = Cast<AActor>(O)) { A->Destroy(); }
	}
	Held.Reset();
	JobComps.Reset();
}

void AZSIconStudio::EndPlay(const EEndPlayReason::Type Reason)
{
	ReleaseHeld();
	SetLevelLights(true);   // however the studio goes (a level change, destroyed early), the level's lights come back
	Super::EndPlay(Reason);
}

void AZSIconStudio::SetLevelLights(bool bOn)
{
	if (bOn)
	{
		for (const TWeakObjectPtr<ULightComponentBase>& L : DimmedLights)
		{
			if (L.IsValid()) { L->SetVisibility(true); }
		}
		DimmedLights.Reset();
		return;
	}
	for (TObjectIterator<ULightComponentBase> It; It; ++It)
	{
		ULightComponentBase* L = *It;
		if (L && L->GetWorld() == GetWorld() && L->GetOwner() != this && L->IsVisible() && !L->IsTemplate())
		{
			L->SetVisibility(false);
			DimmedLights.Add(L);
		}
	}
}

void AZSIconStudio::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Jobs.Num() == 0)
	{
		return;
	}
	if (bJobUp)
	{
		JobWait -= DeltaSeconds;
		if (JobWait > 0.f)
		{
			return;
		}
		const FJob& Job = Jobs[JobIndex];
		if (!Job.File.IsEmpty())   // an empty file: a warm-up (a material's first use), not kept
		{
			const FBox Focus = Job.Focus ? Job.Focus() : FBox(ForceInit);
			Written += Shoot(JobComps, Job.View, Job.W, Job.H, Job.Fill, Job.File, Job.ExtraEV, Job.Focus ? &Focus : nullptr) ? 1 : 0;
			if (bLive) { Pending.Remove(Job.File); }   // (shot or not: asked again, it is tried again)
		}
		if (Job.Cleanup) { Job.Cleanup(); }
		ReleaseHeld();
		bJobUp = false;
	}
	++JobIndex;
	if (JobIndex >= Jobs.Num())
	{
		if (bLive)
		{
			Jobs.Reset();   // (a live studio stays: the next picture asked for starts a new list)
			JobIndex = -1;
			return;
		}
		const int32 Wanted = Jobs.FilterByPredicate([](const FJob& J) { return !J.File.IsEmpty(); }).Num();
		UE_LOG(LogZS, Warning, TEXT("[Icons] done: %d of %d pictures written to %s"), Written, Wanted, *(FPaths::ProjectSavedDir() / TEXT("Icons")));
		Jobs.Reset();
		SetLevelLights(true);
		Destroy();   // done: a later ZSCaptureIcons gets a fresh studio
		return;
	}
	FJob& Job = Jobs[JobIndex];
	JobComps.Reset();
	if (!Job.Spawn || !Job.Spawn(*this, JobComps))
	{
		UE_LOG(LogZS, Warning, TEXT("[Icons] %s: nothing to shoot"), *Job.File);
		if (Job.Cleanup) { Job.Cleanup(); }
		ReleaseHeld();   // whatever it spawned before giving up
		return;
	}
	for (UPrimitiveComponent* Prim : JobComps)
	{
		if (UMeshComponent* MC = Cast<UMeshComponent>(Prim)) { MC->PrestreamTextures(10.f, true); }
		Prim->SetLightingChannels(false, false, true);
	}
	bJobUp = true;
#if !UE_BUILD_SHIPPING
	JobWait = CVarIconWait.GetValueOnGameThread();
#else
	JobWait = 1.6f;
#endif
	if (bLive) { JobWait = FMath::Min(JobWait, 0.5f); }   // (a menu waits on it: the textures were asked in full at once)
}

UTexture2D* AZSIconStudio::LivePicture(UWorld* World, FName Gun, FName Finish, bool bRequest)
{
	if (!World || Gun.IsNone())
	{
		return nullptr;
	}
	const bool bFactory = Finish.IsNone() || Finish == FName(TEXT("NONE"));
	const FString Key = FString::Printf(TEXT("%s:%s"), *Gun.ToString(), bFactory ? TEXT("NONE") : *Finish.ToString());
	AZSIconStudio* Live = nullptr;
	for (TActorIterator<AZSIconStudio> It(World); It; ++It)
	{
		if (It->bLive) { Live = *It; break; }
	}
	if (Live)
	{
		if (const TObjectPtr<UTexture2D>* T = Live->Pictures.Find(Key)) { return *T; }
	}
	if (!bRequest)
	{
		return nullptr;
	}
	if (!Live)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		Live = World->SpawnActor<AZSIconStudio>(AZSIconStudio::StaticClass(), FTransform(StudioPoint()), P);
		if (!Live)
		{
			return nullptr;
		}
		Live->bLive = true;   // (set before its first tick: it never turns the level's lights off, and never goes)
	}
	Live->QueueLiveGun(Gun, bFactory ? FName(TEXT("NONE")) : Finish, Key);
	return nullptr;
}

void AZSIconStudio::QueueLiveGun(FName Gun, FName Finish, const FString& Key)
{
	if (Pending.Contains(Key) || Pictures.Contains(Key))
	{
		return;
	}
	Pending.Add(Key);
	FJob Job;
	Job.File = Key;   // (a live studio keeps it by this key instead of writing a file)
	Job.W = 640;
	Job.H = 320;
	Job.Fill = 0.92f;
	Job.View = FRotator(-3.f, -90.f, 0.f);   // from the gun's right: muzzle to the right, as the gunsmith shows it
	TSharedRef<TWeakObjectPtr<AZSWeaponBase>> Made = MakeShared<TWeakObjectPtr<AZSWeaponBase>>();
	Job.Spawn = [Gun, Finish, Made](AZSIconStudio& Studio, TArray<UPrimitiveComponent*>& Out)
	{
		AZSWeaponBase* G = Studio.SpawnGun(Gun, {}, Finish);
		*Made = G;
		VisibleComponents(G, Out);
		return Out.Num() > 0;
	};
	Job.Cleanup = [Made]() { if (Made->IsValid()) { Made->Get()->Destroy(); } };
	Jobs.Add(MoveTemp(Job));
}
