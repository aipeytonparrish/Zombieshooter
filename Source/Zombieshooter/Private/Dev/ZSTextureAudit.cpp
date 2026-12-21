// Dev: "zs.TexAudit [radius m = 60] [rows = 60]" - what the surfaces round the camera are made of, how fine their textures
// are, and what the texture streamer actually holds of them (tests: why does the map look low resolution?).
// Logs, as "TexAudit" lines: the streaming pool; the components within the radius, biggest on screen first, each with its
// material and its largest texture (size, resident size, texels per metre over the mesh's own UVs); then every texture
// they use, those held below their full size first.
#include "CoreMinimal.h"
#include "HAL/IConsoleManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Components/PrimitiveComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Materials/MaterialInterface.h"
#include "Materials/Material.h"
#include "MeshUVChannelInfo.h"
#include "ContentStreaming.h"
#include "GameFramework/PlayerController.h"
#include "Camera/PlayerCameraManager.h"
#include "Zombieshooter.h"

#if !UE_BUILD_SHIPPING
namespace
{
	struct FTexRow
	{
		UTexture2D* Tex = nullptr;
		float MinDist = 1.e9f;
		int32 Uses = 0;
		FString FirstUser;
	};

	struct FCompRow
	{
		float Dist = 0.f, Share = 0.f;
		FString Line;
	};

	int32 ResidentSize(const UTexture2D* T)
	{
		const FStreamableRenderResourceState& S = T->GetStreamableResourceState();
		const int32 Mips = T->GetNumMips();
		if (!S.IsValid() || Mips <= 0)
		{
			return T->GetSizeX();
		}
		const int32 Drop = FMath::Max(0, Mips - int32(S.NumResidentLODs));
		return FMath::Max(1, T->GetSizeX() >> Drop);
	}

	FString Describe(const UTexture2D* T)
	{
		const FStreamableRenderResourceState& S = T->GetStreamableResourceState();
		int32 SrcX = 0, SrcY = 0;
#if WITH_EDITORONLY_DATA
		SrcX = int32(T->Source.GetSizeX());
		SrcY = int32(T->Source.GetSizeY());
#endif
		return FString::Printf(TEXT("%s %dx%d (source %dx%d) resident %d of %d mips -> %d px, requested %d, wanted %d, LODBias %d (asset %d, cinematic mips %d), group %s, %s%s%s%s"),
			*T->GetName(), T->GetSizeX(), T->GetSizeY(), SrcX, SrcY, int32(S.NumResidentLODs), T->GetNumMips(), ResidentSize(T), int32(S.NumRequestedLODs),
			int32(T->GetCachedNumWantedLODs()), T->GetCachedLODBias(), T->LODBias, T->NumCinematicMipLevels, UTexture::GetTextureGroupString(T->LODGroup),
			T->NeverStream ? TEXT("NeverStream ") : TEXT(""), T->bForceMiplevelsToBeResident ? TEXT("ForceResident ") : TEXT(""),
			T->IsCurrentlyVirtualTextured() ? TEXT("VT ") : TEXT(""), T->IsStreamable() ? TEXT("streamed") : TEXT("not streamed"));
	}

	void Audit(const TArray<FString>& Args, UWorld* World)
	{
		if (!World)
		{
			return;
		}
		const float Radius = (Args.Num() > 0 ? FMath::Max(1.f, FCString::Atof(*Args[0])) : 60.f) * 100.f;
		const int32 Rows = Args.Num() > 1 ? FMath::Clamp(FCString::Atoi(*Args[1]), 1, 400) : 60;

		FVector Cam = FVector::ZeroVector;
		if (APlayerController* PC = World->GetFirstPlayerController(); PC && PC->PlayerCameraManager)
		{
			Cam = PC->PlayerCameraManager->GetCameraLocation();
		}

		// The pool first: if it is over budget, everything else is the streamer's doing.
		{
			IRenderAssetStreamingManager& SM = IStreamingManager::Get().GetRenderAssetStreamingManager();
			auto CV = [](const TCHAR* Name) { IConsoleVariable* V = IConsoleManager::Get().FindConsoleVariable(Name); return V ? V->GetString() : FString(TEXT("?")); };
			UE_LOG(LogZS, Log, TEXT("TexAudit pool: %.0f MB, required %.0f MB (most ever %.0f MB), over budget %.0f MB, cached mips %.0f MB; r.Streaming.PoolSize %s, r.Streaming.MipBias %s, r.MipMapLODBias %s, r.MaxAnisotropy %s, r.Streaming.Boost %s, r.TextureStreaming %s, r.Streaming.FullyLoadUsedTextures %s; camera %s"),
				SM.GetPoolSize() / 1048576.0, SM.GetRequiredPoolSize() / 1048576.0, SM.GetMaxEverRequired() / 1048576.0, SM.GetMemoryOverBudget() / 1048576.0, SM.GetCachedMips() / 1048576.0,
				*CV(TEXT("r.Streaming.PoolSize")), *CV(TEXT("r.Streaming.MipBias")), *CV(TEXT("r.MipMapLODBias")), *CV(TEXT("r.MaxAnisotropy")), *CV(TEXT("r.Streaming.Boost")),
				*CV(TEXT("r.TextureStreaming")), *CV(TEXT("r.Streaming.FullyLoadUsedTextures")), *Cam.ToCompactString());
		}

		TMap<UTexture2D*, FTexRow> Textures;
		TArray<FCompRow> Comps;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			TInlineComponentArray<UPrimitiveComponent*> Prims(*It);
			for (UPrimitiveComponent* P : Prims)
			{
				if (!P || !P->IsRegistered() || !P->IsVisible() || P->bHiddenInGame)
				{
					continue;
				}
				const FBox Box = P->Bounds.GetBox();
				const float Dist = FMath::Sqrt(float(Box.ComputeSquaredDistanceToPoint(Cam)));
				if (Dist > Radius)
				{
					continue;
				}
				const float Share = FMath::Min(1.f, float(P->Bounds.SphereRadius) / FMath::Max(Dist, 100.f));
				const UStaticMeshComponent* SMC = Cast<UStaticMeshComponent>(P);
				const UStaticMesh* Mesh = SMC ? SMC->GetStaticMesh() : nullptr;
				const float Scale = float(P->GetComponentTransform().GetMaximumAxisScale());
				const UInstancedStaticMeshComponent* ISM = Cast<UInstancedStaticMeshComponent>(P);
				for (int32 m = 0; m < P->GetNumMaterials(); ++m)
				{
					UMaterialInterface* Mat = P->GetMaterial(m);
					if (!Mat)
					{
						continue;
					}
					TArray<UTexture*> Used;
					Mat->GetUsedTextures(Used);
					UTexture2D* Biggest = nullptr;
					for (UTexture* T : Used)
					{
						UTexture2D* T2 = Cast<UTexture2D>(T);
						if (!T2)
						{
							continue;
						}
						FTexRow& R = Textures.FindOrAdd(T2);
						R.Tex = T2;
						if (Dist < R.MinDist)
						{
							R.MinDist = Dist;
							R.FirstUser = FString::Printf(TEXT("%s/%s"), *GetNameSafe(P->GetOwner()), *GetNameSafe(Mat));
						}
						++R.Uses;
						if (!Biggest || int64(T2->GetSizeX()) * T2->GetSizeY() > int64(Biggest->GetSizeX()) * Biggest->GetSizeY())
						{
							Biggest = T2;
						}
					}
					// Texels per metre over the mesh's own UVs (before the material's tiling, which world-projected
					// materials ignore anyway), and the material's own sampling scale for it if the editor built one.
					float TexelsPerM = -1.f, Sampling = -1.f;
					if (Mesh && Biggest)
					{
						if (const FMeshUVChannelInfo* UV = Mesh->GetUVChannelData(m); UV && UV->bInitialized && UV->LocalUVDensities[0] > 0.f)
						{
							TexelsPerM = Biggest->GetSizeX() * 100.f / (UV->LocalUVDensities[0] * FMath::Max(Scale, 0.01f));
						}
						for (const FMaterialTextureInfo& Info : Mat->GetTextureStreamingData())
						{
							if (Info.TextureName == Biggest->GetFName())
							{
								Sampling = Info.SamplingScale;
							}
						}
					}
					FCompRow Row;
					Row.Dist = Dist;
					Row.Share = Share;
					Row.Line = FString::Printf(TEXT("%5.1f m, share %.2f, r %.1f m: %s / %s%s [%d] %s (base %s) -> %s%s"),
						Dist / 100.f, Share, P->Bounds.SphereRadius / 100.f, *GetNameSafe(P->GetOwner()), *GetNameSafe(Mesh ? static_cast<const UObject*>(Mesh) : static_cast<const UObject*>(P)),
						ISM ? *FString::Printf(TEXT(" x%d"), ISM->GetInstanceCount()) : TEXT(""), m, *Mat->GetName(), *GetNameSafe(Mat->GetMaterial()),
						Biggest ? *Describe(Biggest) : TEXT("no 2D texture"),
						TexelsPerM > 0.f ? *FString::Printf(TEXT(", %.0f texels/m over its UVs (scale %.2f, material sampling %.2f)"), TexelsPerM, Scale, Sampling) : TEXT(""));
					Comps.Add(MoveTemp(Row));
				}
			}
		}
		Comps.Sort([](const FCompRow& A, const FCompRow& B) { return A.Share > B.Share; });
		UE_LOG(LogZS, Log, TEXT("TexAudit: %d material slots on components within %.0f m; the %d biggest on screen:"), Comps.Num(), Radius / 100.f, FMath::Min(Rows, Comps.Num()));
		for (int32 i = 0; i < FMath::Min(Rows, Comps.Num()); ++i)
		{
			UE_LOG(LogZS, Log, TEXT("TexAudit comp %02d: %s"), i, *Comps[i].Line);
		}

		TArray<FTexRow> Tex;
		Textures.GenerateValueArray(Tex);
		// Held below full size first (the streamer's doing), then the nearest.
		Tex.Sort([](const FTexRow& A, const FTexRow& B)
		{
			const bool AShort = ResidentSize(A.Tex) < A.Tex->GetSizeX(), BShort = ResidentSize(B.Tex) < B.Tex->GetSizeX();
			return AShort != BShort ? AShort : A.MinDist < B.MinDist;
		});
		int32 Short = 0;
		int64 Texels = 0;
		for (const FTexRow& R : Tex)
		{
			Short += ResidentSize(R.Tex) < R.Tex->GetSizeX() ? 1 : 0;
			Texels += int64(R.Tex->GetSizeX()) * R.Tex->GetSizeY();
		}
		UE_LOG(LogZS, Log, TEXT("TexAudit: %d textures in use within %.0f m, %d of them held below their full size; %.0f Mtexels at full size."), Tex.Num(), Radius / 100.f, Short, Texels / 1.e6);
		for (int32 i = 0; i < FMath::Min(Rows * 2, Tex.Num()); ++i)
		{
			const FTexRow& R = Tex[i];
			UE_LOG(LogZS, Log, TEXT("TexAudit tex %03d: %5.1f m, %3d uses: %s  [%s]"), i, R.MinDist / 100.f, R.Uses, *Describe(R.Tex), *R.FirstUser);
		}
	}
}

static FAutoConsoleCommandWithWorldAndArgs GZSTexAuditCmd(TEXT("zs.TexAudit"),
	TEXT("Dev: log the textures round the camera - zs.TexAudit [radius m = 60] [rows = 60]: the streaming pool, the components biggest on screen with their materials' largest textures (size, resident size, texels per metre), and every texture they use, those held below full size first."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateStatic(&Audit));
#endif
