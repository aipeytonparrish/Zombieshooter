#include "UI/ZSHUD.h"
#include "Input/ZSInputSet.h"

#include "Seal/ZSGameMode_Seal.h"
#include "CommonInputSubsystem.h"
#include "Engine/Canvas.h"
#include "Engine/LocalPlayer.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "Player/ZSPlayerCharacter.h"
#include "Player/ZSPlayerController.h"
#include "Profile/ZSProfileSubsystem.h"
#include "Raid/ZSRaidTerrain.h"
#include "Seal/ZSSealKit.h"
#include "Seal/ZSSealMenus.h"
#include "UI/ZSFonts.h"
#include "UI/ZSMenu.h"
#include "Weapons/ZSWeaponBase.h"
#include "Weapons/ZSWeaponComponent.h"

/**
 * The SEAL game's menus (front end and pause): one quiet look over the live shot. White capitals, hairlines, one sand accent;
 * the man on the right stays clear, everything else keeps to the left half. Laid out on a 1280 x 720 grid.
 */
namespace
{
	const FLinearColor Ink(0.0028f, 0.0032f, 0.0036f);
	const FLinearColor Bone(0.83f, 0.84f, 0.80f);
	const FLinearColor SealMid(0.40f, 0.41f, 0.40f);
	const FLinearColor Dim(0.17f, 0.18f, 0.18f);
	const FLinearColor Sand(0.80f, 0.50f, 0.185f);
	const FLinearColor Good(0.30f, 0.55f, 0.24f);
	const FLinearColor Bad(0.62f, 0.12f, 0.07f);
	FLinearColor Fade(FLinearColor C, float A) { C.A *= A; return C; }
	float Ease(float T) { T = FMath::Clamp(T, 0.f, 1.f); return 1.f - (1.f - T) * (1.f - T) * (1.f - T); }
	FString Pic(const TCHAR* Name) { return FString::Printf(TEXT("/Game/ZS_Imported/Seal/UI/T_SealUI_%s.T_SealUI_%s"), Name, Name); }
}

void AZSHUD::DrawSealMap(const FZSMenuPage& Page, float MX, float MY, float MS, float In, float Age)
{
	const float K = Canvas->ClipY / 720.f;
	UFont* Cond = ZSFonts::Condensed();
	auto TS = [this, K](UFont* F, float Px) { float A = 0.f, B = 0.f; GetTextSize(TEXT("Ag"), A, B, F, 1.f); return Px * 1.2f * K / FMath::Max(1.f, B); };
	auto Size = [this](const FString& S, UFont* F, float Sc) { float A = 0.f, B = 0.f; GetTextSize(S, A, B, F, Sc); return FVector2D(A, B); };
	auto Text = [this, K](const FString& S, const FLinearColor& C, float X, float Y, UFont* F, float Sc, bool bShade = false)
	{
		if (bShade) { DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.55f * C.A), X + 1.f * K, Y + 1.2f * K, F, Sc); }
		DrawText(S, C, X, Y, F, Sc);
	};
	auto Box = [this](float X, float Y, float BW, float BH, const FLinearColor& C, float T) { DrawRect(C, X, Y, BW, T); DrawRect(C, X, Y + BH - T, BW, T); DrawRect(C, X, Y + T, T, BH - 2.f * T); DrawRect(C, X + BW - T, Y + T, T, BH - 2.f * T); };
	// The valley from above, as the drone saw it, with the plan drawn on.
	if (UTexture2D* T = GetMenuImage(Page.MapImage)) { DrawTexture(T, MX, MY, MS, MS, 0.f, 0.f, 1.f, 1.f, FLinearColor(0.92f, 0.92f, 0.92f, In), BLEND_Translucent); }
	const float S = TS(Cond, 13.f), S2 = TS(Cond, 10.5f);
	for (int32 g = 1; g < 6; ++g) { DrawRect(Fade(Bone, 0.10f * In), MX + MS * g / 6.f, MY, 1.f, MS); DrawRect(Fade(Bone, 0.10f * In), MX, MY + MS * g / 6.f, MS, 1.f); }
	auto On = [&](const FVector2D& P) { const FVector2D U = (P - Page.MapMid) / FMath::Max(1.0, Page.MapSpan); return FVector2D(MX + MS * (0.5f + U.Y), MY + MS * (0.5f - U.X)); };
	const float Run = Ease((Age - 0.35f) / 1.6f) * (Page.MapMarks.Num() - 1);
	for (int32 i = 0; i + 1 < Page.MapMarks.Num(); ++i)
	{
		const float P = FMath::Clamp(Run - i, 0.f, 1.f);
		if (P <= 0.f) { break; }
		const FVector2D A2 = On(Page.MapMarks[i].At), B2 = On(Page.MapMarks[i + 1].At), D = B2 - A2;
		const int32 Dashes = FMath::Max(1, FMath::RoundToInt32(D.Size() / (9.f * K)));
		for (int32 d = 0; d < Dashes; ++d) { const float U0 = (d + 0.2f) / Dashes, U1 = (d + 0.75f) / Dashes; if (U1 > P) { break; } DrawLine(A2.X + D.X * U0, A2.Y + D.Y * U0, A2.X + D.X * U1, A2.Y + D.Y * U1, Fade(Sand, In), 2.f * K); }
	}
	for (int32 i = 0; i < Page.MapMarks.Num(); ++i)
	{
		if (Run < i - 0.05f) { break; }
		const FVector2D P = On(Page.MapMarks[i].At);
		const FString Num = FString::FromInt(i + 1), L = Page.MapMarks[i].Name.ToUpper();
		const FVector2D NM = Size(Num, Cond, S), LM = Size(L, Cond, S2);
		const float B = 9.f * K;
		DrawRect(Fade(Ink, 0.9f), P.X - B, P.Y - B, B * 2.f, B * 2.f);
		Box(P.X - B, P.Y - B, B * 2.f, B * 2.f, Sand, 1.4f * K);
		Text(Num, Bone, P.X - NM.X * 0.5f, P.Y - NM.Y * 0.5f, Cond, S);
		bool bLeft = P.X + B + LM.X + 18.f * K > MX + MS;
		for (int32 o = 0; o < Page.MapMarks.Num(); ++o)      // (never over another point's number)
		{
			const FVector2D O = On(Page.MapMarks[o].At);
			if (o != i && O.X > P.X && O.X - B < P.X + B + LM.X + 14.f * K && FMath::Abs(O.Y - P.Y) < B * 2.f) { bLeft = true; }
		}
		const float LX = bLeft ? P.X - B - LM.X - 11.f * K : P.X + B + 3.f * K;
		DrawRect(Fade(Ink, 0.78f), LX, P.Y - LM.Y * 0.5f - 1.5f * K, LM.X + 8.f * K, LM.Y + 3.f * K);
		Text(L, Bone, LX + 4.f * K, P.Y - LM.Y * 0.5f, Cond, S2);
	}
	Box(MX, MY, MS, MS, Fade(Bone, 0.3f * In), 1.f * K);
	for (int32 c = 0; c < 4; ++c)      // (corner ticks, as on a print)
	{
		const float CX = c & 1 ? MX + MS : MX, CY = c & 2 ? MY + MS : MY, SX = c & 1 ? -1.f : 1.f, SY = c & 2 ? -1.f : 1.f, L = 16.f * K, T = 2.f * K;
		DrawRect(Fade(Bone, In), SX > 0 ? CX : CX - L, SY > 0 ? CY : CY - T, L, T);
		DrawRect(Fade(Bone, In), SX > 0 ? CX : CX - T, SY > 0 ? CY : CY - L, T, L);
	}
	Text(Page.MapNote, Fade(SealMid, In), MX, MY + MS + 6.f * K, Cond, S2, true);
}

/** The orders, read while the valley is made ready: the five paragraphs every raid is briefed in, and the photograph. */
void AZSHUD::DrawSealShade(float X, float Y, float BW, float BH, float Alpha, int32 Side)
{
	if (UTexture2D* T = GetMenuImage(Pic(TEXT("FadeR"))))
	{
		// (The picture fades to the right only: its top and foot are softened with thinner strips.)
		const float E = FMath::Min(BH * 0.2f, 14.f);
		for (int32 i = 0; i < 6; ++i)
		{
			const float A = Alpha * (i + 0.5f) / 6.f, D = E / 6.f;
			DrawTexture(T, X, Y + i * D, BW, D, Side > 0 ? 0.f : 1.f, 0.f, Side > 0 ? 1.f : -1.f, 1.f, Fade(Ink, A), BLEND_Translucent);
			DrawTexture(T, X, Y + BH - (i + 1) * D, BW, D, Side > 0 ? 0.f : 1.f, 0.f, Side > 0 ? 1.f : -1.f, 1.f, Fade(Ink, A), BLEND_Translucent);
		}
		DrawTexture(T, X, Y + E, BW, BH - 2.f * E, Side > 0 ? 0.f : 1.f, 0.f, Side > 0 ? 1.f : -1.f, 1.f, Fade(Ink, Alpha), BLEND_Translucent);
	}
}

void AZSHUD::DrawSealAmmo(UZSWeaponComponent* Weapons, float Scale)
{
	const AZSWeaponBase* G = Weapons ? Weapons->GetCurrentWeapon() : nullptr;
	if (!G) { return; }
	UFont* Cond = ZSFonts::Condensed();
	const float W = Canvas->ClipX, H = Canvas->ClipY, Right = W - 48.f * Scale, Foot = H - 46.f * Scale;
	auto Text = [this](const FString& S, const FLinearColor& C, float X, float Y, UFont* F, float Sc) { DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.6f * C.A), X + 2.f, Y + 2.f, F, Sc); DrawText(S, C, X, Y, F, Sc); };
	DrawSealShade(W - 520.f * Scale, H - 172.f * Scale, 520.f * Scale, 150.f * Scale, 0.62f, -1);
	const int32 Mag = G->GetAmmoInMag(), Size = FMath::Max(1, G->Stats.MagSize);
	const FLinearColor Low(0.86f, 0.14f, 0.07f), Count = Mag <= FMath::Max(Size / 10, 1) ? Low : (Mag * 10 <= Size * 3 ? FLinearColor(0.95f, 0.62f, 0.2f) : FLinearColor(0.93f, 0.93f, 0.90f));
	// The magazine: a hairline that empties from the left, a notch every ten rounds.
	const float BW = 250.f * Scale, BY = Foot - 4.f * Scale, Left = Right - BW;
	DrawRect(Fade(Bone, 0.22f), Left, BY, BW, 3.f * Scale);
	const float Full = BW * FMath::Clamp(Mag / float(Size), 0.f, 1.f);
	DrawRect(Count, Right - Full, BY, Full, 3.f * Scale);
	for (int32 r = 10; r < Size && Size <= 100; r += 10) { DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.75f), Right - BW * r / Size - 1.f * Scale, BY, 2.f * Scale, 3.f * Scale); }
	// The count, and what is left for it.
	float RW, RH, NW, NH;
	const FString Rest = G->HasInfiniteReserve() ? FString(TEXT("\u221E")) : FString::Printf(TEXT("%d"), G->GetReserveAmmo()), Now = FString::Printf(TEXT("%d"), Mag);
	const float RS = 1.55f * Scale, NS = 3.1f * Scale;
	GetTextSize(Rest, RW, RH, Cond, RS); GetTextSize(Now, NW, NH, Cond, NS);
	const float RestW = FMath::Max(RW, 34.f * Scale), Base = BY - 8.f * Scale;
	Text(Rest, Fade(Bone, 0.75f), Right - RW, Base - RH, Cond, RS);
	DrawRect(Fade(Bone, 0.35f), Right - RestW - 11.f * Scale, Base - RH * 0.92f, 1.5f * Scale, RH * 0.8f);
	Text(Now, Count, Right - RestW - 23.f * Scale - NW, Base - NH * 0.90f, Cond, NS);
	// The gun and how it is set, over the left end of the line.
	const FString Name = G->Stats.DisplayName.ToString().ToUpper();
	const TCHAR* Mode = G->GetFireMode() == EZSFireMode::Auto ? TEXT("AUTO") : (G->GetFireMode() == EZSFireMode::Burst ? TEXT("BURST") : TEXT("SEMI"));
	float MW, MH, GW, GH;
	const float GS2 = 1.08f * Scale, MS2 = 0.95f * Scale;
	GetTextSize(Mode, MW, MH, Cond, MS2); GetTextSize(Name, GW, GH, Cond, GS2);
	const float Fit = FMath::Min(1.f, (BW - RestW - 40.f * Scale - NW) / FMath::Max(GW, 1.f));
	Text(Mode, Fade(Sand, 0.95f), Left, Base - MH, Cond, MS2);
	Text(Name, FLinearColor(0.83f, 0.84f, 0.80f, 0.95f), Left, Base - MH - GH * Fit - 2.f * Scale, Cond, GS2 * Fit);
	// The grenades: two short uprights after the mode.
	if (const AZSPlayerCharacter* Char = Cast<AZSPlayerCharacter>(GetOwningPawn()))
	{
		for (int32 g = 0; g < 2; ++g) { DrawRect(g < Char->Grenades ? Fade(Bone, 0.95f) : Fade(Bone, 0.2f), Left + MW + (14.f + g * 8.f) * Scale, Base - MH * 0.78f, 4.f * Scale, MH * 0.52f); }
	}
}

void AZSHUD::DrawSealOrders(float Age, float Ready)
{
	const float W = Canvas->ClipX, H = Canvas->ClipY, K = H / 720.f, X0 = 64.f * K;
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	auto TS = [this, K](UFont* F, float Px) { float A = 0.f, B = 0.f; GetTextSize(TEXT("Ag"), A, B, F, 1.f); return Px * 1.2f * K / FMath::Max(1.f, B); };
	auto Size = [this](const FString& S, UFont* F, float Sc) { float A = 0.f, B = 0.f; GetTextSize(S, A, B, F, Sc); return FVector2D(A, B); };
	auto Wide = [](const FString& S) { FString O; for (const TCHAR C : S) { if (C == TEXT(' ')) { O += TEXT("   "); continue; } O.AppendChar(C); O.AppendChar(TEXT(' ')); } return O.TrimEnd(); };
	DrawRect(FLinearColor(0.0022f, 0.0026f, 0.0030f, 1.f), 0.f, 0.f, W, H);
	const float In = Ease(Age / 0.5f);
	if (UTexture2D* T = GetMenuImage(Pic(TEXT("Panel")))) { DrawTexture(T, 0.f, 0.f, W, H, 0.f, 0.f, 1.f, 1.f, FLinearColor(1.f, 1.f, 1.f, 0.5f * In), BLEND_Translucent); }
	if (UTexture2D* T = GetMenuImage(Pic(TEXT("Emblem")))) { DrawTexture(T, X0 - 4.f * K, 19.f * K, 34.f * K, 34.f * K, 0.f, 0.f, 1.f, 1.f, Fade(Bone, In), BLEND_Translucent); }
	DrawText(Wide(TEXT("ORDERS")), Fade(Bone, In), X0 + 42.f * K, 28.f * K, Cond, TS(Cond, 13.f));
	DrawRect(Fade(Bone, 0.14f * In), X0, 60.f * K, W - X0 * 2.f, 1.f * K);
	const float MS = FMath::Min(540.f * K, W * 0.42f), MX = W - X0 - MS, MY = 84.f * K, LW = MX - X0 - 44.f * K;      // (a 4:3 screen: smaller, or it lay over the words)
	DrawText(AZSGameMode_Seal::OperationTitle(), Fade(Bone, In), X0, 78.f * K, Cond, TS(Cond, 40.f));
	DrawRect(Fade(Sand, In), X0, 135.f * K, 26.f * K, 2.f * K);
	DrawText(Wide(FString(AZSGameMode_Seal::OperationPlace()) + TEXT("  /  ") + AZSGameMode_Seal::OperationClock() + TEXT(" LOCAL")), Fade(SealMid, In), X0 + 36.f * K, 129.f * K, Cond, TS(Cond, 11.5f));
	const bool bRescue = AZSGameMode_Seal::IsRescue();
	const TCHAR* Paras[][2] = {
		{ TEXT("SITUATION"), TEXT("A man they call the Quartermaster arms every cell in this valley from a walled compound above the village. Some seventy fighters: rifles, machine guns, rockets. Families live among them.") },
		{ TEXT("MISSION"), bRescue ? TEXT("He took the valley's only doctor nineteen days ago and keeps him in whichever house he sleeps in. Find them, and bring the doctor out alive. He will follow you.") : TEXT("Find him and his records, and bring the records out. He sleeps in another house every night: main house, guest house or barracks.") },
		{ TEXT("EXECUTION"), TEXT("Longbow puts us down in the river bed. On foot through the village, in by the gate, house to house until you have him. Out by the east side, across the gully to the farm, and home. The radio mast and the arms store are yours if the chance comes.") },
		{ TEXT("RULES"), TEXT("Fire on men who carry weapons and nobody else. Harm a civilian and it is over.") },
		{ TEXT("SIGNAL"), bRescue ? TEXT("You are Kestrel One. Anchor is command, Longbow is the helicopter. JACKPOT: we have the doctor.") : TEXT("You are Kestrel One. Anchor is command, Longbow is the helicopter. JACKPOT: we have the records.") } };
	static const TCHAR* City[][2] = {
		{ TEXT("SITUATION"), TEXT("A man is walking through this city with a bomb somewhere ahead of him and the trigger on his telephone. He means to set it off where the street is fullest. Hundreds of people are out. None of them know.") },
		{ TEXT("MISSION"), TEXT("Find him and kill him before he makes the call. Take the telephone. It will lead to the man who planned it. Kill him too.") },
		{ TEXT("EXECUTION"), TEXT("Every call he makes puts a mark on your compass, and each mark is closer. Look at men through your sights for a second and Mako will say whether one fits. Keep your rifle down until you are sure. If he sees it coming he will run, and then you have seconds.") },
		{ TEXT("RULES"), TEXT("One civilian harmed and it is over. Look at what is behind him before you shoot.") },
		{ TEXT("SIGNAL"), TEXT("You are Kestrel One. Anchor is command. TALLOW: we have the telephone. PAPER KITE: the planner is dead.") } };
	static const TCHAR* Roof[][2] = {
		{ TEXT("SITUATION"), TEXT("There is a bomb in the middle of the road and Doc is taking it apart. Two rifles are somewhere in the buildings around him. They are there to stop him.") },
		{ TEXT("MISSION"), TEXT("Find both rifles and kill them before they kill our men. You have three minutes for the two of them.") },
		{ TEXT("EXECUTION"), TEXT("You stay on your roof. Look along the roof edges for a shape, a glint or a flash. Range and wind are in your glass. Rounds fall and the wind carries them: hold high, and hold into the wind. Three misses and they will know where you are. Then get down between shots.") },
		{ TEXT("RULES"), TEXT("People still live in those houses. Harm one and it is over.") },
		{ TEXT("SIGNAL"), TEXT("You are Kestrel One. Mako is on the next roof with the big glass. LONG DUSK: both rifles are down.") } };
	static const TCHAR* Hosp[][2] = {
		{ TEXT("SITUATION"), TEXT("The garrison is pulling out of the city, and the wells are burning behind it. Before they go they have wired the hospital. Nobody has been able to move the patients.") },
		{ TEXT("MISSION"), TEXT("Get to the hospital, find the bomb and make it safe.") },
		{ TEXT("EXECUTION"), TEXT("Up the avenue from the south, in at the front doors. The clock starts when you are inside. There are five rooms it could be in, on two floors. Its maker left notes: two pages lie about, one is on the officer upstairs. The notes say in what order the wires come out, and which one is never touched.") },
		{ TEXT("RULES"), TEXT("The wards are full. Know what is behind your target. A patient dies by your hand, and it is over. A wrong wire costs time. The third is the last.") },
		{ TEXT("SIGNAL"), TEXT("You are Kestrel One. Anchor is command. AMBER WARD: the bomb is safe. Longbow lifts you out from the open ground behind.") } };
	static const TCHAR* Lake[][2] = {
		{ TEXT("SITUATION"), TEXT("A garrison of fifty on a lake in the forest. Its colonel sells what is stored there to anybody who pays. Towers at the corners, patrols inside the wall and out, lamps on all night.") },
		{ TEXT("MISSION"), TEXT("Find the colonel and kill him. He sleeps in another building every night: headquarters, barracks, radio hut, garage or cottage.") },
		{ TEXT("EXECUTION"), TEXT("Out of the water, goggles down, suppressors on. Stay out of the light, or put it out: shoot the lamps, or cut the power at the substation. Mark men with T and the team shoots when you shoot. If one of them sees you he needs a few seconds to call it in. Stop him, and nobody knows.") },
		{ TEXT("RULES"), TEXT("If the alarm goes, all of them come, and more up the forest road. Then it is a fight, and not one we want.") },
		{ TEXT("SIGNAL"), TEXT("You are Kestrel One. Anchor is command. STILL WATER: the colonel is dead. The boat waits in the reeds.") } };
	if (const int32 Op = AZSGameMode_Seal::GetOperation(); Op >= 2) { for (int32 i = 0; i < 5; ++i) { for (int32 j = 0; j < 2; ++j) { Paras[i][j] = Op == 5 ? Hosp[i][j] : Op == 4 ? Lake[i][j] : Op == 3 ? Roof[i][j] : City[i][j]; } } }
	const float Tight = FMath::Clamp(LW / (500.f * K), 0.8f, 1.f);      // (a narrow screen: smaller words, so that the last order stays clear of the foot)
	const float HS = TS(Cond, 13.f), BS = TS(Body, 13.f * Tight), LineH = 19.f * K * Tight;
	float Y = 164.f * K;
	for (int32 i = 0; i < UE_ARRAY_COUNT(Paras); ++i)
	{
		const float A = Ease((Age - 0.25f - 0.22f * i) / 0.45f);
		DrawText(Wide(Paras[i][0]), Fade(Sand, A), X0, Y, Cond, HS);
		Y += 21.f * K;
		TArray<FString> Words;
		FString(Paras[i][1]).Replace(TEXT("with T and"), PadInHand(GetOwningPlayerController()) ? TEXT("(aim and tap VIEW) and") : *(TEXT("with ") + UZSInputSet::KeyWord(TEXT("Mark")) + TEXT(" and"))).ParseIntoArray(Words, TEXT(" "), true);
		FString Cur;
		for (int32 w = 0; w <= Words.Num(); ++w)
		{
			const FString Try = w < Words.Num() ? (Cur.IsEmpty() ? Words[w] : Cur + TEXT(" ") + Words[w]) : Cur;
			if (w == Words.Num() || (!Cur.IsEmpty() && Size(Try, Body, BS).X > LW)) { DrawText(Cur, Fade(Bone, 0.92f * A), X0, Y, Body, BS); Y += LineH; Cur = w < Words.Num() ? Words[w] : FString(); }
			else { Cur = Try; }
		}
		Y += 13.f * K;
	}
	FZSMenuPage Page;
	ZSSealMenus::FillMap(Page);
	DrawSealMap(Page, MX, MY, MS, In, Age);
	// Along the foot: what is still being made ready, then the key.
	const float FY = H - 50.f * K, S = TS(Cond, 13.f);
	if (Ready < 1.f)
	{
		DrawText(Wide(AZSGameMode_Seal::GetOperation() >= 2 ? TEXT("GETTING INTO PLACE") : TEXT("ROTORS TURNING")), Fade(SealMid, In), X0, FY, Cond, S);
		DrawRect(Fade(Bone, 0.12f * In), X0, FY + 23.f * K, 220.f * K, 2.f * K);
		DrawRect(Fade(Sand, In), X0, FY + 23.f * K, 220.f * K * FMath::Clamp(Ready, 0.f, 1.f), 2.f * K);
	}
	else
	{
		const UCommonInputSubsystem* CI = GetOwningPlayerController() && GetOwningPlayerController()->GetLocalPlayer() ? UCommonInputSubsystem::Get(GetOwningPlayerController()->GetLocalPlayer()) : nullptr;
		const FString Key = CI && CI->GetCurrentInputType() == ECommonInputType::Gamepad ? TEXT("A") : TEXT("ENTER");
		const FVector2D KM = Size(Key, Cond, S);
		const float Beat = 0.86f + 0.14f * FMath::Sin(Age * 3.4f);
		DrawRect(Fade(Bone, Beat), X0, FY - 2.f * K, KM.X + 14.f * K, KM.Y + 5.f * K);
		DrawText(Key, Ink, X0 + 7.f * K, FY, Cond, S);
		DrawText(AZSGameMode_Seal::GetOperation() == 5 ? TEXT("DRIVE INTO THE CITY") : AZSGameMode_Seal::GetOperation() == 4 ? TEXT("GO INTO THE WATER") : AZSGameMode_Seal::GetOperation() == 3 ? TEXT("TAKE THE ROOF") : AZSGameMode_Seal::GetOperation() == 2 ? TEXT("GET IN THE TAXI") : TEXT("BOARD THE HELICOPTER"), Fade(Bone, Beat), X0 + KM.X + 26.f * K, FY, Cond, S);
	}
}

int32 AZSHUD::MenuItemAt(const FVector2D& At) const
{
	for (const TPair<int32, FBox2D>& H : MenuHot) { if (H.Value.IsInside(At)) { return H.Key; } }
	return INDEX_NONE;
}

void AZSHUD::DrawSealMenu(const FZSMenuPage& Page, AZSPlayerController* PC)
{
	MenuHot.Reset();
	const float W = Canvas->ClipX, H = Canvas->ClipY, K = H / 720.f;
	UFont* Cond = ZSFonts::Condensed();
	UFont* Body = ZSFonts::Body();
	const bool bRoot = Page.bRoot, bFront = PC->IsFrontEnd();

	auto TS = [this, K](UFont* F, float Px) { float A = 0.f, B = 0.f; GetTextSize(TEXT("Ag"), A, B, F, 1.f); return Px * 1.2f * K / FMath::Max(1.f, B); };
	auto Size = [this](const FString& S, UFont* F, float Sc) { float A = 0.f, B = 0.f; GetTextSize(S, A, B, F, Sc); return FVector2D(A, B); };
	auto Wide = [](const FString& S) { FString O; for (const TCHAR C : S) { if (C == TEXT(' ')) { O += TEXT("   "); continue; } O.AppendChar(C); O.AppendChar(TEXT(' ')); } return O.TrimEnd(); };
	auto Text = [this, K](const FString& S, const FLinearColor& C, float X, float Y, UFont* F, float Sc, bool bShade = false)
	{
		if (bShade) { DrawText(S, FLinearColor(0.f, 0.f, 0.f, 0.55f * C.A), X + 1.f * K, Y + 1.2f * K, F, Sc); }
		DrawText(S, C, X, Y, F, Sc);
	};
	auto Fit = [&Size](const FString& S, UFont* F, float Sc, float MaxW, float Least) { const float X = Size(S, F, Sc).X; return X > MaxW ? Sc * FMath::Max(Least, MaxW / X) : Sc; };
	auto Wrap = [&Size](const FString& S, float MaxW, UFont* F, float Sc)
	{
		TArray<FString> Out, Paras;
		S.ParseIntoArray(Paras, TEXT("\n"), false);
		for (const FString& P : Paras)
		{
			if (Size(P, F, Sc).X <= MaxW) { Out.Add(P); continue; }
			TArray<FString> Words;
			P.ParseIntoArray(Words, TEXT(" "), true);
			FString Cur;
			for (const FString& Wd : Words)
			{
				const FString Try = Cur.IsEmpty() ? Wd : Cur + TEXT(" ") + Wd;
				if (!Cur.IsEmpty() && Size(Try, F, Sc).X > MaxW) { Out.Add(Cur); Cur = Wd; } else { Cur = Try; }
			}
			Out.Add(Cur);
		}
		return Out;
	};
	auto Box = [this](float X, float Y, float BW, float BH, const FLinearColor& C, float T) { DrawRect(C, X, Y, BW, T); DrawRect(C, X, Y + BH - T, BW, T); DrawRect(C, X, Y + T, T, BH - 2.f * T); DrawRect(C, X + BW - T, Y + T, T, BH - 2.f * T); };
	auto Soft = [this](const TCHAR* Name, float X, float Y, float BW, float BH, const FLinearColor& C, bool bFlipX = false, bool bFlipY = false)
	{
		if (UTexture2D* T = GetMenuImage(Pic(Name))) { DrawTexture(T, X, Y, BW, BH, bFlipX ? 1.f : 0.f, bFlipY ? 1.f : 0.f, bFlipX ? -1.f : 1.f, bFlipY ? -1.f : 1.f, C, BLEND_Translucent); }
	};
	// A picture kept in its shape inside a box; bFill: cut to fill it.
	auto Picture = [this](const FString& Path, float X, float Y, float BW, float BH, const FLinearColor& C, bool bFill = false)
	{
		UTexture2D* T = GetMenuImage(Path);
		if (!T) { return false; }
		const float A = float(T->GetSizeX()) / FMath::Max(1, T->GetSizeY()), B = BW / FMath::Max(1.f, BH);
		if (bFill)
		{
			const float UL = A > B ? B / A : 1.f, VL = A > B ? 1.f : A / B;
			DrawTexture(T, X, Y, BW, BH, (1.f - UL) * 0.5f, (1.f - VL) * 0.5f, UL, VL, C, BLEND_Translucent);
			return true;
		}
		const float DW = A > B ? BW : BH * A, DH = A > B ? BW / A : BH;
		DrawTexture(T, X + (BW - DW) * 0.5f, Y + (BH - DH) * 0.5f, DW, DH, 0.f, 0.f, 1.f, 1.f, C, BLEND_Translucent);
		return true;
	};
	auto Plate = [&](float X, float Y, float BW, float BH, float A)
	{
		DrawRect(Fade(Ink, 0.74f * A), X, Y, BW, BH);
		if (UTexture2D* T = GetMenuImage(Pic(TEXT("Panel")))) { DrawTexture(T, X, Y, BW, BH, X / W, Y / H, BW / W, BH / H, FLinearColor(1.f, 1.f, 1.f, 0.55f * A), BLEND_Translucent); }
	};

	const double Now = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0;
	const FString Key = FString::Printf(TEXT("%d|%u|%s"), PC->GetMenuDepth(), PC->GetMenuGeneration(), *Page.Title.ToString());
	if (Key != MenuPageKey) { MenuPageKey = Key; MenuOpenTime = Now; MenuSelY = -1.f; GridFirstRow = 0; }
	const float Dt = FMath::Clamp(static_cast<float>(Now - MenuLastDraw), 0.f, 0.1f);
	MenuLastDraw = Now;
	const float Age = static_cast<float>(Now - MenuOpenTime);
	const float In = Ease(Age / 0.28f);

	// ---- what lies between the shot and the words
	if (!bFront) { DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.62f), 0.f, 0.f, W, H); }
	const float Reach = Page.bTheatreMap ? 1.f : bRoot ? 0.56f : 0.66f;
	Soft(TEXT("FadeR"), 0.f, 0.f, W * Reach, H, Fade(Ink, bRoot ? 0.80f : 0.93f));
	if (Page.bTheatreMap || Page.bWide) { DrawRect(Fade(Ink, (Page.bWide ? 0.86f : 0.62f) * In), 0.f, 0.f, W, H); }
	Soft(TEXT("FadeD"), 0.f, 0.f, W, 110.f * K, Fade(Ink, 0.72f));
	Soft(TEXT("FadeD"), 0.f, H - 120.f * K, W, 120.f * K, Fade(Ink, 0.85f), false, true);

	// ---- the bar along the top: the unit's emblem, where you are, who you are
	const float X0 = 64.f * K, TopY = 24.f * K;
	{
		Picture(Pic(TEXT("Emblem")), X0 - 4.f * K, TopY - 5.f * K, 34.f * K, 34.f * K, Bone);
		const float S = TS(Cond, 13.f), LH = Size(TEXT("A"), Cond, S).Y;
		float X = X0 + 42.f * K;
		TArray<FString> Way;
		Way.Add(TEXT("KESTREL"));
		if (!bRoot)
		{
			for (int32 i = 0; i < PC->GetMenuStack().Num(); ++i) { const FZSMenuPage& P = PC->GetMenuStack()[i]; if (!P.bRoot && !P.Title.IsEmpty()) { Way.Add(P.Title.ToString().ToUpper()); } }
		}
		else { Way.Add(FString(AZSGameMode_Seal::OperationPlace()).ToUpper()); }
		for (int32 i = 0; i < Way.Num(); ++i)
		{
			const FString T = Wide(Way[i]);
			Text(T, i == Way.Num() - 1 ? Bone : SealMid, X, TopY + 12.f * K - LH * 0.5f, Cond, S, true);
			X += Size(T, Cond, S).X + 12.f * K;
			if (i < Way.Num() - 1) { DrawRect(Dim, X, TopY + 6.f * K, 1.f * K, 12.f * K); X += 13.f * K; }
		}
		DrawRect(Fade(Bone, 0.14f), X0, TopY + 36.f * K, W - X0 * 2.f, 1.f * K);
	}
	const UZSProfileSubsystem* Prof = UZSProfileSubsystem::Get(this);
	if (Prof && bFront)
	{
		// The man, his level, his money.
		const ZSSealKit::FKit Kit = ZSSealKit::Current(this);
		const ZSSealKit::FItem* Face = ZSSealKit::Find(Kit.Item[0]);
		const float R = W - X0, S1 = TS(Cond, 15.f), S2 = TS(Cond, 11.f);
		DrawSealShade(W - 420.f * K, 0.f, 420.f * K, TopY + 48.f * K, 0.6f, -1);   // (his name and rank stood on the yellow trees)
		const FString Cash = TEXT("$") + FText::AsNumber(Prof->GetCash()).ToString();
		const FVector2D CS = Size(Cash, Cond, S1);
		Text(Cash, Sand, R - CS.X, TopY + 12.f * K - CS.Y * 0.5f, Cond, S1, true);
		float X = R - CS.X - 18.f * K;
		DrawRect(Dim, X, TopY + 2.f * K, 1.f * K, 20.f * K);
		const float BarW = 120.f * K;
		X -= 18.f * K + BarW;
		const FString Who = Face ? FString(Face->Name).ToUpper() : TEXT("KESTREL ONE"), Lv = FString::Printf(TEXT("LEVEL %d"), Prof->GetLevel()), Rk = ZSSealMenus::RankName(Prof->GetLevel());
		Text(Who, Bone, X, TopY - 3.f * K, Cond, S1, true);
		Text(Lv, SealMid, X + BarW - Size(Lv, Cond, S2).X, TopY + 1.f * K, Cond, S2, true);
		Text(Rk, SealMid, X + BarW - Size(Rk, Cond, S2).X, TopY + 23.f * K, Cond, S2, true);
		if (const int32 Rank = Prof->GetPrestige(); Rank > 0)
		{
			// His badge, beside the name.
			const FZSSealState* Mine = ZSSealMenus::State(this);
			const int32 Which = Mine && Mine->Badge > 0 ? FMath::Min(Mine->Badge, Rank) : Rank;
			Picture(ZSSealProgress::BadgePicture(Which), X - 46.f * K, TopY - 7.f * K, 38.f * K, 38.f * K, FLinearColor::White, false);
		}
		DrawRect(Fade(Bone, 0.2f), X, TopY + 19.f * K, BarW, 2.f * K);
		DrawRect(Sand, X, TopY + 19.f * K, BarW * FMath::Clamp(float(Prof->GetLevelXP()) / FMath::Max(1, Prof->GetXPToNextLevel()), 0.f, 1.f), 2.f * K);
	}

	// ---- the page's name
	float Y = 0.f;
	if (bRoot)
	{
		Y = 104.f * K;
		const float S = TS(Cond, 78.f), S2 = TS(Cond, 13.f);
		const float TX = X0 - (1.f - In) * 40.f * K;
		Text(TEXT("KESTREL"), Fade(Bone, In), TX, Y, Cond, S, true);
		Y += Size(TEXT("K"), Cond, S).Y - 2.f * K;
		DrawRect(Fade(Sand, In), X0 + 2.f * K, Y + 6.f * K, 26.f * K, 2.f * K);
		Text(Wide(TEXT("NAVY SEALS  /  TASK UNIT KESTREL")), Fade(SealMid, In), X0 + 38.f * K, Y, Cond, S2, true);
		Y += 46.f * K;
	}
	else
	{
		Y = 78.f * K;
		const float S = TS(Cond, 40.f), S2 = TS(Body, 12.5f);
		Text(Page.Title.ToString().ToUpper(), Fade(Bone, In), X0 - (1.f - In) * 24.f * K, Y, Cond, S, true);
		Y += Size(TEXT("K"), Cond, S).Y;
		if (!Page.Subtitle.IsEmpty())
		{
			for (const FString& L : Wrap(Page.Subtitle.ToString().TrimStartAndEnd(), 560.f * K, Body, S2)) { Text(L, Fade(SealMid, In), X0 + 1.f * K, Y, Body, S2, true); Y += Size(TEXT("A"), Body, S2).Y; }
		}
		Y += 14.f * K;
	}

	const FZSMenuItem* Sel = Page.Items.IsValidIndex(Page.Index) ? &Page.Items[Page.Index] : nullptr;
	const float Foot = H - 52.f * K;
	// The highlighted row or tile in words: its name, its line, what it changes. Returns where it ended.
	auto Detail = [&](float X, float DY, float DW, float Bottom, bool bHead)
	{
		if (!Sel) { return DY; }
		FString Head, Rest = Sel->Detail.ToString();
		if (!Rest.Split(TEXT("\n"), &Head, &Rest)) { Head.Reset(); }
		if (bHead && Head.IsEmpty()) { Head = Sel->Label.ToString(); }
		const float A = Ease((Age - 0.08f) / 0.25f);
		if (!Head.IsEmpty() && bHead)
		{
			const float S = Fit(Head.ToUpper(), Cond, TS(Cond, 21.f), DW, 0.6f);
			Text(Head.ToUpper(), Fade(Bone, A), X, DY, Cond, S, true);
			DY += Size(TEXT("A"), Cond, S).Y + 3.f * K;
		}
		const float S = TS(Body, 12.5f), LH = Size(TEXT("A"), Body, S).Y * 1.14f;
		if (!Rest.IsEmpty())
		{
			for (const FString& L : Wrap(Rest.TrimStartAndEnd(), DW, Body, S)) { if (DY + LH > Bottom) { break; } Text(L, Fade(FLinearColor(0.56f, 0.57f, 0.55f), A), X, DY, Body, S, true); DY += LH; }
			DY += 8.f * K;
		}
		const float BS = TS(Cond, 11.5f);
		for (const FZSMenuItem::FStat& St : Sel->Stats)
		{
			if (DY + 15.f * K > Bottom) { break; }
			Text(St.Label.ToUpper(), Fade(SealMid, A), X, DY, Cond, BS, true);
			const float TX = X + 92.f * K, TW = DW - 92.f * K, TY = DY + 6.f * K, TH = 3.f * K, V = FMath::Clamp(St.Value, 0.f, 1.f) * Ease((Age - 0.1f) / 0.4f), B = St.Base >= 0.f ? FMath::Clamp(St.Base, 0.f, 1.f) : V;
			DrawRect(Fade(Bone, 0.16f * A), TX, TY, TW, TH);
			DrawRect(Fade(Bone, A), TX, TY, TW * FMath::Min(V, B), TH);
			if (FMath::Abs(V - B) > 0.004f) { DrawRect(Fade(V > B ? Good : Bad, A), TX + TW * FMath::Min(V, B), TY, TW * FMath::Abs(V - B), TH); }
			DY += 15.f * K;
		}
		return DY;
	};

	if (Page.GridCols > 0)
	{
		// ---- tiles: every piece as itself
		const int32 C = Page.GridCols, N = Page.Items.Num(), Rows = (N + C - 1) / C;
		const float Gap = 8.f * K, GW = Page.bWide ? W - X0 * 2.f - 14.f * K : 590.f * K, TW = (GW - Gap * (C - 1)) / C, Strip = 24.f * K, TH = TW / FMath::Max(0.3f, Page.TileAspect) + Strip;
		const float DetailH = (Page.bWide ? 84.f : 100.f) * K, Area = Foot - DetailH - Y;
		const int32 Seen = FMath::Max(1, FMath::FloorToInt32((Area + Gap) / (TH + Gap)));
		const int32 SelRow = Page.Index / C;
		GridFirstRow = FMath::Clamp(GridFirstRow, FMath::Max(0, SelRow - Seen + 1), SelRow);
		GridFirstRow = FMath::Clamp(GridFirstRow, 0, FMath::Max(0, Rows - Seen));
		MenuSelY = MenuSelY < 0.f ? float(GridFirstRow) : FMath::FInterpTo(MenuSelY, float(GridFirstRow), Dt, 16.f);
		const float NS = TS(Cond, 13.f), HS = TS(Cond, 10.f);
		for (int32 i = 0; i < N; ++i)
		{
			const FZSMenuItem& It = Page.Items[i];
			const float RowAt = i / C - MenuSelY;
			if (RowAt < -0.35f || RowAt > Seen - 0.65f) { continue; }
			const float A = Ease((Age - 0.012f * FMath::Min(i, 18)) / 0.22f) * FMath::Clamp(1.f - FMath::Max(-RowAt, RowAt - (Seen - 1)) * 2.8f, 0.f, 1.f);
			const float X = X0 + (i % C) * (TW + Gap), TY = Y + RowAt * (TH + Gap) + (1.f - A) * 10.f * K;
			const bool bSel = i == Page.Index;
			MenuHot.Add({ i, FBox2D(FVector2D(X, TY), FVector2D(X + TW, TY + TH)) });
			Plate(X, TY, TW, TH, A);
			const float PH = TH - Strip;
			if (bSel) { Soft(TEXT("FadeD"), X, TY, TW, PH, Fade(Sand, 0.34f * A), false, true); }
			if (It.Accent.A > 0.f) { Soft(TEXT("FadeD"), X, TY + PH * 0.45f, TW, PH * 0.55f, Fade(It.Accent, (bSel ? 0.30f : 0.20f) * A), false, true); }
			const float L = It.bLocked ? 0.34f : It.bEnabled ? 1.f : 0.4f, Pop = bSel ? 0.f : 4.f * K;
			if (It.Swatch.A > 0.f && It.Image.IsEmpty()) { DrawRect(FLinearColor(It.Swatch.R * L, It.Swatch.G * L, It.Swatch.B * L, A), X, TY, TW, PH); }
			else if (It.bFillImage) { Picture(It.Image, X, TY, TW, PH, FLinearColor(L, L, L, A), true); }
			else if (!Picture(It.Image, X + 6.f * K + Pop, TY + 6.f * K + Pop, TW - 12.f * K - Pop * 2.f, PH - 9.f * K - Pop * 2.f, FLinearColor(L, L, L, A * (bSel ? 1.f : 0.92f))) && !It.Icon.IsEmpty())
			{
				const float IS = FMath::Min(TW, PH) * 0.44f;
				Picture(It.Icon, X + (TW - IS) * 0.5f, TY + (PH - IS) * 0.5f, IS, IS, Fade(bSel ? Bone : SealMid, A));
			}
			if (It.bLocked && !Page.bWide)
			{
				const float LS2 = FMath::Min(TW, PH) * 0.30f;
				Picture(FString(TEXT("/Game/ZS_Imported/Seal/UI/T_SealUI_Lock.T_SealUI_Lock")), X + (TW - LS2) * 0.5f, TY + (PH - LS2) * 0.5f, LS2, LS2, Fade(Bone, 0.8f * A));
			}
			DrawRect(Fade(bSel ? Bone : FLinearColor(Ink.R, Ink.G, Ink.B, 0.85f), A), X, TY + PH, TW, Strip);
			FString Name = It.Label.ToString().ToUpper();
			const bool bBeside = Page.bWide && It.bFillImage && !It.Value.IsEmpty();      // (a mission: where it is stands beside its name, not over its picture)
			const float S = Fit(Name, Cond, NS, (bBeside ? TW * 0.5f : TW) - 14.f * K, 0.72f);
			while (Name.Len() > 4 && Size(Name, Cond, S).X > TW - 12.f * K) { Name = Name.LeftChop(2).TrimEnd() + TEXT("."); }
			Text(Name, Fade(bSel ? Ink : (It.bEnabled ? Bone : SealMid), A), X + 7.f * K, TY + PH + (Strip - Size(Name, Cond, S).Y) * 0.5f, Cond, S);
			if (It.Accent.A > 0.f) { DrawRect(Fade(It.Accent, A), X, TY + TH - 2.f * K, TW, 2.f * K); }
			if (bBeside)
			{
				const FString V = It.Value.ToString().ToUpper();
				const FVector2D VM = Size(V, Cond, HS);
				Text(V, Fade(bSel ? FLinearColor(0.16f, 0.17f, 0.17f) : SealMid, A), X + TW - VM.X - 7.f * K, TY + PH + (Strip - VM.Y) * 0.5f, Cond, HS);
			}
			else if (!It.Value.IsEmpty()) { Text(It.Value.ToString().ToUpper(), Fade(SealMid, A), X + 7.f * K, TY + 5.f * K, Cond, HS, true); }
			if (!It.Tag.IsEmpty())
			{
				const FString T = It.Tag.ToString().ToUpper();
				const bool bOn = T == TEXT("WORN") || T == TEXT("FITTED") || T == TEXT("CARRIED"), bPrice = T.StartsWith(TEXT("$"));
				const FVector2D M = Size(T, Cond, HS);
				const float CW = M.X + 10.f * K, CX = X + TW - CW, CH = M.Y + 3.f * K;
				DrawRect(Fade(bOn ? Sand : Ink, (bOn ? 1.f : 0.8f) * A), CX, TY, CW, CH);
				Text(T, Fade(bOn ? Ink : bPrice ? Sand : Bone, A), CX + 5.f * K, TY + 1.5f * K, Cond, HS);
			}
			Box(X, TY, TW, TH, Fade(bSel ? Bone : FLinearColor(1.f, 1.f, 1.f, 0.07f), A), (bSel ? 1.6f : 1.f) * K);
		}
		if (Rows > Seen)
		{
			const float SX = X0 + GW + 8.f * K, SH = Seen * (TH + Gap) - Gap;
			DrawRect(Fade(Bone, 0.16f), SX, Y, 4.f * K, SH);
			DrawRect(Sand, SX, Y + SH * MenuSelY / Rows, 4.f * K, SH * Seen / Rows);
		}
		float DY = Y + FMath::Min(Rows, Seen) * (TH + Gap) + 8.f * K;
		if (Rows > Seen)
		{
			// (31 Dec: a long rack showed two rows and nothing said that there were more.)
			const int32 Below = FMath::Max(0, N - (GridFirstRow + Seen) * C), Above = GridFirstRow * C;
			const FString Where = FString::Printf(TEXT("%d OF %d"), Page.Index + 1, N), More = Below > 0 ? FString::Printf(TEXT("%d MORE BELOW"), Below) : FString::Printf(TEXT("%d MORE ABOVE"), Above);
			const float MS = TS(Cond, 13.f); const FVector2D MM = Size(More, Cond, MS);
			Text(Where, Fade(SealMid, Ease(Age / 0.25f)), X0, DY - 4.f * K, Cond, MS, true);
			Text(More, Fade(Sand, Ease(Age / 0.25f)), X0 + Size(Where, Cond, MS).X + 16.f * K, DY - 4.f * K, Cond, MS, true);
			DY += MM.Y + 4.f * K;
		}
		Detail(X0, DY, GW, Foot, true);
	}
	else
	{
		// ---- rows
		const float LW = (bRoot ? 330.f : 420.f) * K;
		const float RowH = (bRoot ? 37.f : 31.f) * K, LS = TS(Cond, bRoot ? 25.f : 17.f), VS = TS(Cond, bRoot ? 12.f : 13.f);
		const bool bFeature = bRoot && Page.Items.Num() > 0 && !Page.Items[0].Image.IsEmpty();
		const float FeatH = 132.f * K;
		// (On a 4:3 screen the man stands where the words beside a long list go: there the list is shorter and the words stand under it.)
		const float Under = !bRoot && !Page.bTheatreMap && !Page.bHideDetail && W < H * 1.5f ? 112.f * K : 0.f;
		const int32 Seen = FMath::Max(4, FMath::FloorToInt32((Foot - 24.f * K - Under - Y - (bFeature ? FeatH - RowH : 0.f)) / RowH));
		const int32 First = FMath::Clamp(Page.Index - Seen / 2, 0, FMath::Max(0, Page.Items.Num() - Seen)), Last = FMath::Min(Page.Items.Num(), First + Seen);
		float RY = Y;
		for (int32 i = First; i < Last; ++i)
		{
			const FZSMenuItem& It = Page.Items[i];
			const bool bSel = i == Page.Index;
			const float A = Ease((Age - 0.03f * (i - First)) / 0.25f);
			const float X = X0 - (1.f - A) * 26.f * K;
			if (bFeature && i == 0)
			{
				// The operation on the board: its picture, its name.
				MenuHot.Add({ i, FBox2D(FVector2D(X, RY), FVector2D(X + LW, RY + FeatH - 12.f * K)) });
				const float FH = FeatH - 14.f * K;
				DrawRect(Fade(Ink, 0.8f * A), X, RY, LW, FH);
				Picture(It.Image, X, RY, LW, FH, bSel ? FLinearColor(1.f, 1.f, 1.f, A) : FLinearColor(0.62f, 0.62f, 0.62f, A), true);
				Soft(TEXT("FadeD"), X, RY + FH * 0.3f, LW, FH * 0.7f, Fade(Ink, 0.95f * A), false, true);
				const float S1 = TS(Cond, 29.f), S2 = TS(Cond, 11.5f);
				const float L1 = Size(TEXT("A"), Cond, S1).Y;
				Text(It.Label.ToString().ToUpper(), Fade(Bone, A), X + 13.f * K, RY + FH - L1 - 22.f * K, Cond, S1, true);
				Text(Wide(It.Value.ToString().ToUpper()), Fade(Sand, A), X + 14.f * K, RY + FH - 23.f * K, Cond, S2, true);
				if (bSel) { Box(X, RY, LW, FH, Fade(Bone, A), 1.8f * K); DrawRect(Fade(Sand, A), X, RY + FH - 3.f * K, LW, 3.f * K); }
				else { Box(X, RY, LW, FH, Fade(Bone, 0.18f * A), 1.f * K); }
				RY += FeatH;
				continue;
			}
			if (It.bGapBefore) { RY += 9.f * K; DrawRect(Fade(Bone, 0.12f * A), X0, RY - 5.f * K, LW, 1.f * K); }
			MenuHot.Add({ i, FBox2D(FVector2D(X, RY), FVector2D(X + LW, RY + RowH)) });
			const FString L = It.Label.ToString().ToUpper(), V = It.Value.ToString().ToUpper();
			const FVector2D LM = Size(L, Cond, LS), VM = Size(V, Cond, VS);
			if (bRoot)
			{
				if (bSel) { Soft(TEXT("FadeR"), X, RY, LW, RowH - 3.f * K, Fade(Bone, 0.16f * A)); DrawRect(Fade(Sand, A), X, RY, 3.f * K, RowH - 3.f * K); }
				Text(L, Fade(bSel ? Bone : FLinearColor(0.50f, 0.51f, 0.49f), A), X + (bSel ? 15.f : 3.f) * K, RY + (RowH - 3.f * K - LM.Y) * 0.5f, Cond, LS, true);
				if (!V.IsEmpty() && bSel) { Text(V, Fade(Sand, A), X + LW - VM.X - 8.f * K, RY + (RowH - 3.f * K - VM.Y) * 0.5f, Cond, VS, true); }
			}
			else
			{
				DrawRect(Fade(bSel ? Bone : FLinearColor(Ink.R, Ink.G, Ink.B, 0.45f), A), X, RY, LW, RowH - 3.f * K);
				if (It.Accent.A > 0.f) { DrawRect(Fade(It.Accent, A), X, RY, 3.f * K, RowH - 3.f * K); }
				const bool bInfo = !It.bEnabled && !V.IsEmpty() && !V.StartsWith(TEXT("$"));      // (a line to read, not to press)
				Text(L, Fade(bSel ? Ink : It.bEnabled ? Bone : SealMid, A), X + 12.f * K, RY + (RowH - 3.f * K - LM.Y) * 0.5f, Cond, LS);
				Text(V, Fade(bSel ? Ink : V.StartsWith(TEXT("$")) ? Sand : bInfo ? Bone : FLinearColor(0.52f, 0.53f, 0.51f), A), X + LW - VM.X - 12.f * K, RY + (RowH - 3.f * K - VM.Y) * 0.5f, Cond, VS);
			}
			RY += RowH;
		}
		if (Page.Items.Num() > Seen) { const float SH = RY - Y; DrawRect(Fade(Bone, 0.12f), X0 + LW + 8.f * K, Y, 2.f * K, SH); DrawRect(Sand, X0 + LW + 8.f * K, Y + SH * First / Page.Items.Num(), 2.f * K, SH * Seen / Page.Items.Num()); }
		if (bRoot) { if (Page.Index != 0) { Detail(X0 + 2.f * K, RY + 12.f * K, LW + 40.f * K, Foot, false); } }
		else if (Page.bTheatreMap)
		{
			const float MS = FMath::Clamp(W - X0 * 2.f - LW - 34.f * K, 240.f * K, 540.f * K), MX = W - X0 - MS, MY = 84.f * K;      // (a 4:3 screen: beside the rows, not over them)
			Plate(MX, MY, MS, MS, In);
			DrawSealMap(Page, MX, MY, MS, In, Age);
			Detail(X0 + 2.f * K, RY + 14.f * K, LW, Foot, true);
		}
		else if (!Page.bHideDetail)
		{
			// (Room under the rows? There. Else beside them.)
			if (Foot - RY > 130.f * K) { Detail(X0 + 2.f * K, RY + 14.f * K, LW, Foot, true); }
			else
			{
				DrawSealShade(X0 + LW + 12.f * K, Y - 12.f * K, 360.f * K, 150.f * K, 0.8f, 1);   // (a sunlit village behind small grey words)
				Detail(X0 + LW + 34.f * K, Y, 250.f * K, Foot, true);
			}
		}
	}

	// ---- the keys along the bottom
	{
		bool bPad = false;
		if (const UCommonInputSubsystem* Input = PC->GetLocalPlayer() ? PC->GetLocalPlayer()->GetSubsystem<UCommonInputSubsystem>() : nullptr) { bPad = Input->GetCurrentInputType() == ECommonInputType::Gamepad; }
		TArray<TPair<FString, FString>> Keys;
		Keys.Add({ bPad ? TEXT("A") : TEXT("ENTER"), Page.ConfirmWord.IsEmpty() ? FString(TEXT("SELECT")) : Page.ConfirmWord });
		if (Page.Items.IsValidIndex(Page.Index) && Page.Items[Page.Index].OnTurn) { Keys.Add({ bPad ? TEXT("D-PAD") : TEXT("LEFT / RIGHT"), TEXT("CHANGE") }); }
		if (!bRoot) { Keys.Add({ bPad ? TEXT("B") : TEXT("ESC"), TEXT("BACK") }); }
		if (Page.bTurnSurvivor) { Keys.Add({ bPad ? TEXT("RS") : TEXT("DRAG"), Page.bGunPage ? TEXT("TURN IT") : TEXT("TURN HIM") }); }
		const float S = TS(Cond, 12.f), KH = 18.f * K, KY = H - 36.f * K;
		float X = X0;
		for (const TPair<FString, FString>& P : Keys)
		{
			const FVector2D M = Size(P.Key, Cond, S), M2 = Size(P.Value, Cond, S);
			const float KW = FMath::Max(KH, M.X + 10.f * K);
			DrawRect(Fade(Bone, 0.92f), X, KY, KW, KH);
			Text(P.Key, Ink, X + (KW - M.X) * 0.5f, KY + (KH - M.Y) * 0.5f, Cond, S);
			X += KW + 7.f * K;
			Text(P.Value, FLinearColor(0.56f, 0.57f, 0.55f), X, KY + (KH - M2.Y) * 0.5f, Cond, S, true);
			X += M2.X + 22.f * K;
		}
		if (bRoot)
		{
			const FString T = Wide(FString(TEXT("OPERATION ")) + AZSGameMode_Seal::OperationTitle() + TEXT("  ") + AZSGameMode_Seal::OperationClock());
			Text(T, SealMid, W - X0 - Size(T, Cond, S).X, KY + 2.f * K, Cond, S, true);
		}
	}
}
