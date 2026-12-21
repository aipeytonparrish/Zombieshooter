#include "UI/ZSFonts.h"

#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Misc/Paths.h"
#include "UObject/Package.h"

namespace
{
	constexpr int32 RasterSize = 72;
	float GBaseSize = 24.f;

	UFont* MakeFont(const TCHAR* File, const TCHAR* Name)
	{
		UFont* Fallback = GEngine ? GEngine->GetLargeFont() : nullptr;
		const FString Path = FPaths::EngineContentDir() / TEXT("Slate/Fonts") / File;
		if (!FPaths::FileExists(Path))
		{
			return Fallback;
		}
		UFont* F = NewObject<UFont>(GetTransientPackage(), Name);
		F->FontCacheType = EFontCacheType::Runtime;
		// Rasterised big; ScaleFor() brings it back to the engine font's size the HUD was laid out with.
		GBaseSize = Fallback ? float(FMath::Max(Fallback->LegacyFontSize, 1)) : 24.f;
		F->LegacyFontSize = RasterSize;
		F->GetMutableInternalCompositeFont() = FCompositeFont(TEXT("Regular"), Path, EFontHinting::Default, EFontLoadingPolicy::LazyLoad);
		F->AddToRoot();
		return F;
	}
}

namespace ZSFonts
{
	UFont* Display()
	{
		static UFont* F = MakeFont(TEXT("Roboto-BlackItalic.ttf"), TEXT("ZSFont_Display"));
		return F;
	}

	UFont* Condensed()
	{
		static UFont* F = MakeFont(TEXT("Roboto-BoldCondensed.ttf"), TEXT("ZSFont_Condensed"));
		return F;
	}

	UFont* Body()
	{
		static UFont* F = MakeFont(TEXT("Roboto-Medium.ttf"), TEXT("ZSFont_Body"));
		return F;
	}

	float ScaleFor(const UFont* Font)
	{
		return Font && (Font == Display() || Font == Condensed() || Font == Body()) && Font->LegacyFontSize == RasterSize ? GBaseSize / RasterSize : 1.f;
	}
}
