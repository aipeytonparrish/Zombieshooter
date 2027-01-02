#include "Core/ZSCost.h"

namespace
{
	struct FRow { const TCHAR* Name = nullptr; double Ms = 0.0; int32 Times = 0; };
	FRow CostRows[32], CostSums[32];
	int32 CostFrames = 0;
}

FString FZSCost::TakeAverages()
{
	FString Out;
	for (int32 k = 0; k < 10; ++k)
	{
		FRow* Top = nullptr;
		for (FRow& R : CostSums) { if (R.Name && R.Ms > 0.03 * CostFrames && (!Top || R.Ms > Top->Ms)) { Top = &R; } }
		if (!Top) { break; }
		Out += FString::Printf(TEXT("%s%s %.2f"), k ? TEXT(", ") : TEXT(""), Top->Name, Top->Ms / FMath::Max(CostFrames, 1));
		Top->Ms = 0.0;
	}
	for (FRow& R : CostSums) { R = FRow(); }
	CostFrames = 0;
	return Out;
}

FZSCost::~FZSCost()
{
	if (!IsInGameThread()) { return; }
	const double Ms = FPlatformTime::ToMilliseconds64(FPlatformTime::Cycles64() - From);
	for (FRow& R : CostRows)
	{
		if (R.Name && R.Name != Name) { continue; }
		R.Name = Name;
		R.Ms += Ms;
		++R.Times;
		return;
	}
}

FString FZSCost::Take()
{
	FString Out;
	++CostFrames;
	for (const FRow& R : CostRows)
	{
		for (FRow& Sum : CostSums)
		{
			if (!R.Name || (Sum.Name && Sum.Name != R.Name)) { continue; }
			Sum.Name = R.Name; Sum.Ms += R.Ms; Sum.Times += R.Times;
			break;
		}
	}
	for (int32 k = 0; k < 6; ++k)
	{
		FRow* Top = nullptr;
		for (FRow& R : CostRows) { if (R.Name && R.Ms > 1.0 && (!Top || R.Ms > Top->Ms)) { Top = &R; } }
		if (!Top) { break; }
		Out += FString::Printf(TEXT("%s%s %.0f ms x%d"), k ? TEXT(", ") : TEXT(""), Top->Name, Top->Ms, Top->Times);
		Top->Ms = 0.0;
	}
	for (FRow& R : CostRows) { R = FRow(); }
	return Out;
}
