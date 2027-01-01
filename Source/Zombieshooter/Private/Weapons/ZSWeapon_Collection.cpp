#include "Weapons/ZSWeapon_Collection.h"
#include "Weapons/ZSWeapon_TacticalAR.h"
#include "Sound/SoundBase.h"
#include "Misc/Paths.h"
#include "Zombieshooter.h"
#include "HAL/IConsoleManager.h"
#include "Misc/PackageName.h"
#include "Seal/ZSSealGuns.h"
#include "Weapons/ZSWeaponComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Components/StaticMeshComponent.h"

static TAutoConsoleVariable<float> CVarZSAimSightBack(TEXT("zs.Aim.SightBack"), 20.f,
	TEXT("The sight view on a reflex-sighted 1947 gun: the eye this far (cm) behind the sight's rear, looking just over it (15 put the housing huge in the bottom of the screen; read when the gun is made)."));
static TAutoConsoleVariable<float> CVarZSAimIronBack(TEXT("zs.Aim.IronBack"), 27.f,
	TEXT("The sight view on an iron-sighted 1947 gun: the eye this far (cm) behind the rear sight (14 before 20 Dec: the BAR's rear ring filled 40% of the screen). Read when the gun is made."));
static TAutoConsoleVariable<float> CVarZSAimSightUp(TEXT("zs.Aim.SightUp"), 0.2f,
	TEXT("The sight view on a reflex-sighted 1947 gun: the eye this far (cm) over the top of the sight, so the reticle sits on its top edge with the gun under it (2.2 left it floating well above; these sights are solid, so not lower than about 0)."));
static TAutoConsoleVariable<FString> CVarZSAimSightUpGun(TEXT("zs.Aim.SightUpGun"), TEXT("MP40:-2.4"),
	TEXT("The sight view on a reflex-sighted 1947 gun: a further eye height (cm) for one gun, \"Gun:cm Gun:cm\" - the MP 40's sight is an open notch with a ring foresight, and the reticle floated over the ring's post at the plain height. Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSGripSupportFwd(TEXT("zs.Grip.SupportFwd"), TEXT("Garand:17 BAR:16 G41:16 G41B:16 Thompson:9 MG42:0,-5"),
	TEXT("1947 guns: each support hand this far (cm) further along its handguard than its listed hold, \"Gun:cm Gun:cm\", or \"Gun:cm,up\" to raise (up above 0) or lower it too (the owner's reference pictures: the hand well out, the arm long; the Garand's was 1 cm from the back of a 30 cm handguard). Read when the gun is made."));
static TAutoConsoleVariable<int32> CVarZSAimSightWindow(TEXT("zs.Aim.SightWindow"), 1,
	TEXT("The sight view on a reflex / frame-sighted 1947 gun (Garand, MG 42, Gewehr 41, MP 40): 1 = looked THROUGH - the eye on the sight's axis just past its solid glass, the gun ahead of it in view, the HUD draws the housing round a clear window; 0 = the old view over the sight's top. Read when the gun is made."));
static TAutoConsoleVariable<float> CVarZSAimWindowFwd(TEXT("zs.Aim.WindowFwd"), 1.f,
	TEXT("The sight view through a reflex / frame sight: the eye this far (cm) ahead of the front of the sight's solid lump (below 0 puts it inside the lump; the 5 cm near clip takes what is closer). Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSAimWindowGun(TEXT("zs.Aim.WindowGun"), TEXT("MG42:10"),
	TEXT("The sight view through a reflex / frame sight: a further eye place for one gun, \"Gun:forward Gun:forward,up\" (cm; or forward/up). MG42:10 puts the eye past its tall rear sight (at 0 its two guard ears filled the window; forward is held to -10..10 cm, so the 14 first written here was 10 on screen - the pictures that chose it. A review, 20 Dec). Read when the gun is made."));
static TAutoConsoleVariable<float> CVarZSAimIronUp(TEXT("zs.Aim.IronUp"), 2.8f,
	TEXT("The sight view on an iron-sighted 1947 gun: the eye this far (cm) over the rear sight's top (1.8 before 20 Dec: the Thompson's rear block hid the front post and the point of aim). Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSAimIronEye(TEXT("zs.Aim.IronEye"), TEXT("Thompson:,2.6 BAR:,0.55"),
	TEXT("Round 5: iron sights lined up, per gun \"Gun:eye,zero\" (or \"Gun:eye/zero\") - the eye's height (weapon space, cm) behind the rear sight (empty: zs.Aim.IronUp's) and the gun's zero (degrees nose-up, turned about the eye) that puts the front post's tip on the point of aim. Measured in the sight view: the Thompson's rear block stands over its post (the post was hidden behind it, the tip 3.2 degrees under the aim), the BAR's post sat 0.55 degrees under it. Unlisted guns keep zs.Aim.IronUp and no zero. Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSOpticMount(TEXT("zs.Optic.Mount"), TEXT("G41B:US4x G41:DE4x Garand:US2x"),
	TEXT("Round 5: the owner's 3D scopes mounted on 1947 guns as parts of their own, \"Gun:Optic Gun:Optic\" (optics US4x, DE4x, US2x, DE2x; guns G41B, G41, Garand - the ones whose moulded sight is cut off in SM_<Gun>_BodyBare; empty = none, the guns' old sights). Read when the gun is made."));
static TAutoConsoleVariable<int32> CVarZSOpticPIP(TEXT("zs.Optic.PIP"), 1,
	TEXT("Round 5: the sight view of a mounted 3D scope. 1 = looked INTO - the eye behind the eyepiece, the scope and the gun in view, the magnified picture (a scene capture, only while on the sights) drawn in the eyepiece's glass; 0 = the round-4 full-screen scope (the gun hidden, the whole view zoomed by the scope's power). Read when the gun is made."));
static TAutoConsoleVariable<float> CVarZSOpticEyeRelief(TEXT("zs.Optic.EyeRelief"), 0.f,
	TEXT("Round 5: the eye this far (cm) behind a mounted scope's eyepiece in the sight view (5-15: closer, the glass fills more of the picture; the near clip is 5 cm). 0 = each scope's own (US 4x 8, Reich 4x 9.5, US 2x 10, Reich 2x 6.5: the glass about 640 px across at 1080p on all of them). Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSOpticPlace(TEXT("zs.Optic.Place"), TEXT(""),
	TEXT("Round 5: a mounted scope moved on its gun, \"Gun:forward,up\" (cm, or forward/up). Read when the gun is made."));
static TAutoConsoleVariable<int32> CVarZSAimIrons(TEXT("zs.Aim.Irons"), 1,
	TEXT("Round 6: real iron sights on the 1947 guns - the moulded sight lumps cut off the bodies and plain sights of our own (an aperture or a notch leaf, a blade or a hooded post) in their place, the eye on the line from the post's tip through the rear sight (0 = the round-5 sights: the HUD's drawn window on the MP 40 and MG 42, zs.Aim.IronEye on the Thompson and BAR). A gun wearing a scope (zs.Optic.Mount) keeps the scope. Read when the gun is made."));
static TAutoConsoleVariable<FString> CVarZSAimIronTune(TEXT("zs.Aim.IronTune"), TEXT(""),
	TEXT("Round 6: an iron-sighted gun's eye moved, \"Gun:relief,up,zero\" (or relief/up/zero; * = every gun): cm behind the rear sight (each gun's own is 12-14), cm up along the rear sight, degrees added to the zero. Read when the gun is made."));

namespace
{
	struct FGunPart
	{
		const TCHAR* Name;
		EZSGunPartRole Role;
		FVector Min, Max;
	};

	// Every gun's parts, generated by Tools/Import/import_gun_collection.py.
#define ZS_GUN_BEGIN(G) static const FGunPart G##_Parts[] = {
#define ZS_GUN_PART(G, N, R, Mn, Mx) { N, R, Mn, Mx },
#define ZS_GUN_END(G) };
#include "ZSGunCollectionParts.inl"
	// The owner's Ultimate Modular Guns Bundle, baked the same way by Tools/Import/import_modular_guns.py.
#include "ZSGunModularParts.inl"
	// The owner's Meshy AI guns for the 1947 war: one body each, the "~" places read off their pictures.
#include "ZSGunMeshyParts.inl"
	// The SEAL raid's guns (Meshy again, Tools/Seal): the same one-body scans, with real sights mounted as parts.
#include "ZSGunSealParts.inl"
#undef ZS_GUN_BEGIN
#undef ZS_GUN_PART
#undef ZS_GUN_END

	/** Handling per gun. Sounds are the owner's RealWeaponSoundFX single-shot cues. */
	struct FGunSpec
	{
		const TCHAR* Gun;
		const FGunPart* Parts;
		int32 NumParts;
		const TCHAR* DisplayName;
		EZSWeaponClass Class;
		float Damage, RPM;
		int32 Mag;
		float ScopeFOV;          // ADS FOV multiplier (dots ~0.8, scopes zoom in)
		const TCHAR* Sound;      // under /Game/RealWeaponSoundFX/
		FVector RightHand;       // ZeroVector = from the pistol grip / magazine
		FVector LeftHand = FVector::ZeroVector;   // ZeroVector = under the handguard / ahead of the magazine
		bool bWhole = false;     // one mesh, sight and all (the Meshy guns): no swap-in sights, rail devices or long magazines
		float CheekUp = 0.f;     // third person: the gun raised at the cheek weld (cm; a sight standing high over the stock left it under the chin)
		float CheekFwd = 0.f;    // third person: the gun forward at the cheek weld (cm; the sight-to-butt distance differs - the Garand's sight sits 7.5 cm further from its butt than the Gewehr 41's)
	};

#define ZS_PARTS(G) G##_Parts, UE_ARRAY_COUNT(G##_Parts)
	const FGunSpec GunSpecs[] = {
		// SMGs
		{ TEXT("MP7A2"), ZS_PARTS(MP7A2), TEXT("MP7A2"), EZSWeaponClass::SMG, 23.f, 950.f, 40, 0.82f, TEXT("WeaponSubMG003/Combined_Cues/Cue_WpnSubMG003_Shot_Single"), FVector(-10.f, 3.f, 1.5f) },
		{ TEXT("Vector"), ZS_PARTS(Vector), TEXT("Vector .45"), EZSWeaponClass::SMG, 22.f, 1100.f, 33, 0.82f, TEXT("WeaponSubMG005/Combined_Cues/Cue_WpnSubMG005_Shot_Single"), FVector(-14.f, 3.f, -1.f) },
		{ TEXT("EVO3"), ZS_PARTS(EVO3), TEXT("Scorpion EVO 3"), EZSWeaponClass::SMG, 24.f, 900.f, 35, 0.82f, TEXT("WeaponSubMG006/Combined_Cues/Cue_WpnSubMG006_Shot_Single"), FVector(-7.f, 3.f, 1.5f) },
		{ TEXT("MP9"), ZS_PARTS(MP9), TEXT("MP9"), EZSWeaponClass::SMG, 22.f, 1000.f, 30, 0.82f, TEXT("WeaponSubMG007/Combined_Cues/Cue_WpnSubMG007_Shot_Single"), FVector(-5.f, 3.f, 2.f) },
		{ TEXT("MPX"), ZS_PARTS(MPX), TEXT("SIG MPX"), EZSWeaponClass::SMG, 25.f, 850.f, 30, 0.82f, TEXT("WeaponSubMG008/Combined_Cues/Cue_WpnSubMG008_Shot_Single"), FVector::ZeroVector },
		// Assault / battle rifles
		{ TEXT("M4A1"), ZS_PARTS(M4A1), TEXT("M4A1 Drum"), EZSWeaponClass::AssaultRifle, 30.f, 800.f, 60, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("MK47"), ZS_PARTS(MK47), TEXT("Mk47 Mutant"), EZSWeaponClass::AssaultRifle, 34.f, 650.f, 30, 0.62f, TEXT("WeaponARifle003/Combined_Cues/Cue_WpnARifle003_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SA58"), ZS_PARTS(SA58), TEXT("SA-58 FAL"), EZSWeaponClass::AssaultRifle, 39.f, 650.f, 20, 0.78f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SCARH"), ZS_PARTS(SCARH), TEXT("SCAR-H"), EZSWeaponClass::AssaultRifle, 40.f, 600.f, 20, 0.8f, TEXT("WeaponARifle005/Combined_Cues/Cue_WpnARifle005_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SCARL"), ZS_PARTS(SCARL), TEXT("SCAR-L"), EZSWeaponClass::AssaultRifle, 33.f, 680.f, 30, 0.8f, TEXT("WeaponARifle001/Combained_Cues/Cue_WpnARifle001_Shot_Single"), FVector::ZeroVector },
		// Marksman rifles (semi-auto, scoped)
		{ TEXT("RSASS"), ZS_PARTS(RSASS), TEXT("R11 RSASS"), EZSWeaponClass::Marksman, 60.f, 320.f, 20, 0.4f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SR25"), ZS_PARTS(SR25), TEXT("SR-25"), EZSWeaponClass::Marksman, 56.f, 340.f, 20, 0.42f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("G28"), ZS_PARTS(G28), TEXT("HK G28"), EZSWeaponClass::Marksman, 62.f, 300.f, 20, 0.38f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("G28P"), ZS_PARTS(G28P), TEXT("G28 Patrol"), EZSWeaponClass::Marksman, 55.f, 360.f, 20, 0.45f, TEXT("WeaponARifle005/Combined_Cues/Cue_WpnARifle005_Shot_Single"), FVector::ZeroVector },
		{ TEXT("MK18"), ZS_PARTS(MK18), TEXT("Mk18 Mjolnir .338"), EZSWeaponClass::Marksman, 145.f, 110.f, 10, 0.3f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		// The Modular Guns Bundle's Kalashnikovs (iron sights): the Sarab Network's rifles, and yours if you take one.
		{ TEXT("AKS74"), ZS_PARTS(AKS74), TEXT("AKS-74"), EZSWeaponClass::AssaultRifle, 31.f, 650.f, 30, 0.86f, TEXT("WeaponARifle003/Combined_Cues/Cue_WpnARifle003_Shot_Single"), FVector::ZeroVector },
		{ TEXT("AKS74T"), ZS_PARTS(AKS74T), TEXT("AKS-74 Tactical"), EZSWeaponClass::AssaultRifle, 31.f, 650.f, 60, 0.86f, TEXT("WeaponARifle003/Combined_Cues/Cue_WpnARifle003_Shot_Single"), FVector::ZeroVector },
		// More of the bundle: an AR carbine and a bullpup on irons, and two SMGs (the grips are moulded into their
		// receivers; the bullpup's grip is ahead of its magazine, and the UMP's forend is part of its receiver).
		{ TEXT("A15"), ZS_PARTS(A15), TEXT("A15 Carbine"), EZSWeaponClass::AssaultRifle, 30.f, 780.f, 30, 0.86f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("T21"), ZS_PARTS(T21), TEXT("T21 Bullpup"), EZSWeaponClass::AssaultRifle, 31.f, 850.f, 30, 0.86f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector(-5.5f, 3.f, -3.f), FVector(15.f, -4.5f, -5.5f) },
		{ TEXT("MP5"), ZS_PARTS(MP5), TEXT("MP5"), EZSWeaponClass::SMG, 22.f, 800.f, 30, 0.86f, TEXT("WeaponSubMG007/Combined_Cues/Cue_WpnSubMG007_Shot_Single"), FVector::ZeroVector },
		{ TEXT("UMP45"), ZS_PARTS(UMP45), TEXT("UMP45"), EZSWeaponClass::SMG, 28.f, 650.f, 25, 0.86f, TEXT("WeaponSubMG005/Combined_Cues/Cue_WpnSubMG005_Shot_Single"), FVector(-6.5f, 3.f, -2.5f), FVector(24.f, -4.5f, -5.5f) },
		// 1947 (the support hands, the second vector, where period photographs and manuals put them, measured from the
		// trigger: the Garand and the captured G41 just ahead of the trigger guard on the stock, the BAR short of its
		// handguard's middle, the Thompson on its forend, the MP40 under the receiver at the front of the magazine housing, the MG 42 under its
		// barrel jacket ahead of the feed - its assault carry).
		// 1947: the US's blue-glowing guns...
		{ TEXT("Thompson"), ZS_PARTS(Thompson), TEXT("M1A1 Thompson-X"), EZSWeaponClass::SMG, 27.f, 700.f, 30, 0.86f, TEXT("WeaponSubMG005/Combined_Cues/Cue_WpnSubMG005_Shot_Single"), FVector::ZeroVector, FVector(15.f, -4.5f, 5.5f), true, 2.5f, -2.f },   // (15: at 17 the little finger lay on the barrel fins; 4 up was under the chin with the old shoulder - 0.5 with 9 5 3: a review saw the comb over the mouth, the eye 4 cm under the sights; 2 back: the butt at the collarbone)
		{ TEXT("Garand"), ZS_PARTS(Garand), TEXT("M1 Garand-X"), EZSWeaponClass::Marksman, 58.f, 380.f, 8, 0.72f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector(-29.f, 3.f, 1.5f), FVector(7.f, -4.5f, -2.5f), true, 2.f, 7.5f },   // (7.5 forward: its butt rode over the shoulder by the neck)   // (right: where the old wrist box put it - the first-person hold stays as it was)
		{ TEXT("BAR"), ZS_PARTS(BAR), TEXT("M1918 BAR-X"), EZSWeaponClass::AssaultRifle, 40.f, 560.f, 30, 0.86f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector, FVector(9.f, -4.5f, 3.5f), true },
		// ...and the Reich's red ones (and a Gewehr 41 the US took and refitted, blue-sighted).
		{ TEXT("MP40"), ZS_PARTS(MP40), TEXT("MP 40/47"), EZSWeaponClass::SMG, 25.f, 600.f, 32, 0.84f, TEXT("WeaponSubMG007/Combined_Cues/Cue_WpnSubMG007_Shot_Single"), FVector::ZeroVector, FVector(15.f, -4.5f, 6.5f), true },
		{ TEXT("G41"), ZS_PARTS(G41), TEXT("Gewehr 41/47"), EZSWeaponClass::Marksman, 55.f, 360.f, 10, 0.72f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector, FVector(9.f, -4.5f, 2.f), true },   // (a listed hold since 20 Dec, as the captured one's, so zs.Grip.SupportFwd moves it too)
		{ TEXT("MG42"), ZS_PARTS(MG42), TEXT("MG 42/47"), EZSWeaponClass::LMG, 31.f, 900.f, 75, 0.84f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector, FVector(16.f, -4.5f, 2.5f), true },   // (the folded bipod legs, their middle: not the hot barrel jacket; 28 to 16, 07:00: at the hip the arm locked straight and the hand fell short onto the top of the jacket - zs.Grip.Debug showed the hold out of reach)
		{ TEXT("G41B"), ZS_PARTS(G41B), TEXT("Gewehr 41 (captured)"), EZSWeaponClass::Marksman, 55.f, 360.f, 10, 0.55f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector, FVector(9.f, -4.5f, 0.5f), true, 0.f, 5.f },   // (5 forward: the scope sits 5 cm further from the butt than the plain rifle's sights)
		// The SEAL raid (Tools/Seal). Full-power numbers: two rounds in the chest put a man down.
		{ TEXT("SFCQB"), ZS_PARTS(SFCQB), TEXT("MK18 Carbine"), EZSWeaponClass::AssaultRifle, 38.f, 820.f, 30, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFSCAR"), ZS_PARTS(SFSCAR), TEXT("MK17 Battle Rifle"), EZSWeaponClass::AssaultRifle, 54.f, 560.f, 20, 0.8f, TEXT("WeaponARifle005/Combined_Cues/Cue_WpnARifle005_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFDMR"), ZS_PARTS(SFDMR), TEXT("MK11 Marksman Rifle"), EZSWeaponClass::Marksman, 82.f, 300.f, 20, 0.3f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFLMG"), ZS_PARTS(SFLMG), TEXT("MK46 Machine Gun"), EZSWeaponClass::LMG, 40.f, 760.f, 100, 0.82f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFShot"), ZS_PARTS(SFShot), TEXT("Breaching Shotgun"), EZSWeaponClass::Shotgun, 17.f, 75.f, 7, 0.86f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFM4"), ZS_PARTS(SFM4), TEXT("M4A1 Carbine"), EZSWeaponClass::AssaultRifle, 40.f, 800.f, 30, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SF416"), ZS_PARTS(SF416), TEXT("Type 416 Carbine"), EZSWeaponClass::AssaultRifle, 39.f, 850.f, 30, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFMK48"), ZS_PARTS(SFMK48), TEXT("MK48 Machine Gun"), EZSWeaponClass::LMG, 54.f, 700.f, 100, 0.82f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFBolt"), ZS_PARTS(SFBolt), TEXT("MK13 Sniper Rifle"), EZSWeaponClass::Marksman, 150.f, 42.f, 5, 0.8f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFPDW"), ZS_PARTS(SFPDW), TEXT("Compact PDW"), EZSWeaponClass::SMG, 27.f, 950.f, 40, 0.82f, TEXT("WeaponSubMG007/Combined_Cues/Cue_WpnSubMG007_Shot_Single"), FVector::ZeroVector },
		// (31 Dec: twelve more for the armoury.)
		{ TEXT("SFSMG"), ZS_PARTS(SFSMG), TEXT("SD9 Submachine Gun"), EZSWeaponClass::SMG, 26.f, 800.f, 30, 0.82f, TEXT("WeaponSubMG007/Combined_Cues/Cue_WpnSubMG007_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFBLK"), ZS_PARTS(SFBLK), TEXT(".300 Quiet Carbine"), EZSWeaponClass::AssaultRifle, 43.f, 720.f, 30, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFLong"), ZS_PARTS(SFLong), TEXT("M16A4 Rifle"), EZSWeaponClass::AssaultRifle, 42.f, 750.f, 30, 0.86f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFSPR"), ZS_PARTS(SFSPR), TEXT("MK12 Special Purpose Rifle"), EZSWeaponClass::Marksman, 62.f, 400.f, 20, 0.8f, TEXT("WeaponARifle002/Combined_Cues/Cue_WpnARifle002_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFEBR"), ZS_PARTS(SFEBR), TEXT("Scout Chassis Rifle"), EZSWeaponClass::Marksman, 112.f, 58.f, 10, 0.8f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFAR10"), ZS_PARTS(SFAR10), TEXT("M110K Carbine"), EZSWeaponClass::AssaultRifle, 56.f, 600.f, 20, 0.8f, TEXT("WeaponARifle005/Combined_Cues/Cue_WpnARifle005_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFAuto"), ZS_PARTS(SFAuto), TEXT("M1014 Shotgun"), EZSWeaponClass::Shotgun, 15.f, 210.f, 7, 0.86f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFFifty"), ZS_PARTS(SFFifty), TEXT("M107 Anti-Materiel Rifle"), EZSWeaponClass::Marksman, 240.f, 80.f, 10, 0.8f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFMG60"), ZS_PARTS(SFMG60), TEXT("MK43 Machine Gun"), EZSWeaponClass::LMG, 52.f, 560.f, 100, 0.86f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFAKS"), ZS_PARTS(SFAKS), TEXT("Captured Short AK"), EZSWeaponClass::AssaultRifle, 41.f, 650.f, 30, 0.86f, TEXT("WeaponARifle003/Combined_Cues/Cue_WpnARifle003_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFAK"), ZS_PARTS(SFAK), TEXT("AKM"), EZSWeaponClass::AssaultRifle, 44.f, 600.f, 30, 0.86f, TEXT("WeaponARifle003/Combined_Cues/Cue_WpnARifle003_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFPKM"), ZS_PARTS(SFPKM), TEXT("PKM"), EZSWeaponClass::LMG, 46.f, 680.f, 100, 0.86f, TEXT("WeaponARifle004/Combined_Cues/Cue_WpnARifle004_Shot_Single"), FVector::ZeroVector },
		{ TEXT("SFSVD"), ZS_PARTS(SFSVD), TEXT("SVD"), EZSWeaponClass::Marksman, 80.f, 220.f, 10, 0.32f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector },
		{ TEXT("SFRPG"), ZS_PARTS(SFRPG), TEXT("RPG-7"), EZSWeaponClass::AssaultRifle, 90.f, 60.f, 5, 0.86f, TEXT("WeaponSniperRifle001/Combined_Cues/Cue_Sniper_Rifle_Single_Shot"), FVector::ZeroVector, FVector(17.f, -3.f, -1.f) },
	};
#undef ZS_PARTS

	FVector Centre(const FGunPart& P) { return (P.Min + P.Max) * 0.5f; }
}

namespace
{
	/** Sights that swap onto any red-dot gun of the collection: taken from the gun that came with it. */
	struct FOpticAlt
	{
		const TCHAR* Id;
		const TCHAR* SourceGun;
		const FGunPart* Parts;
		int32 NumParts;
	};
	const FOpticAlt OpticAlts[] = {
		{ TEXT("OPT_MICRO"), TEXT("MP7A2"), MP7A2_Parts, UE_ARRAY_COUNT(MP7A2_Parts) },    // Romeo5 micro dot
		{ TEXT("OPT_REDDOT"), TEXT("M4A1"), M4A1_Parts, UE_ARRAY_COUNT(M4A1_Parts) },     // Aimpoint Micro reflex
		{ TEXT("OPT_HOLO"), TEXT("MP9"), MP9_Parts, UE_ARRAY_COUNT(MP9_Parts) },          // Holosun open-window holographic
	};

	/** Rail devices and long magazines (Tools/Import/import_gun_devices.py): bounds in their own gun's weapon space. */
	struct FGunDevice { const TCHAR* Gun; const TCHAR* Name; FVector Min, Max; };
#define ZS_GUN_DEVICE(G, N, Mn, Mx) { G, N, Mn, Mx },
	const FGunDevice GunDevices[] = {
#include "ZSGunCollectionDevices.inl"
		{ nullptr, nullptr, FVector::ZeroVector, FVector::ZeroVector }
	};
#undef ZS_GUN_DEVICE

	const FGunDevice* FindDevice(const TCHAR* Gun, const TCHAR* Name)
	{
		for (const FGunDevice& D : GunDevices)
		{
			if (D.Gun && FCString::Strcmp(D.Gun, Gun) == 0 && FCString::Strcmp(D.Name, Name) == 0) { return &D; }
		}
		return nullptr;
	}

	/** The rail devices as attachments for every gun of the collection, each taken from the gun it came with. */
	struct FDeviceAtt { const TCHAR* Id; const TCHAR* Gun; const TCHAR* Part; };
	const FDeviceAtt DeviceAtts[] = {
		{ TEXT("LAS_LIGHT"), TEXT("MP9"), TEXT("weapon_light_baldrPRO") },
		{ TEXT("LAS_LASER"), TEXT("MPX"), TEXT("tactical_device_holosun_LS321") },
		{ TEXT("LAS_COMBO"), TEXT("M4A1"), TEXT("weaponlight_Surefire_X400") },
	};

	/** The gun whose sight this gun already wears (the MPX carries the MP9's). */
	const TCHAR* OwnSightGun(const TCHAR* Gun) { return FCString::Strcmp(Gun, TEXT("MPX")) == 0 ? TEXT("MP9") : Gun; }

	/** A red-dot gun that can take the swap-in sights (not the scoped marksman rifles or the Mk47's HAMR). */
	bool TakesOptics(const FGunSpec& S)
	{
		if (S.ScopeFOV < 0.7f || S.bWhole) { return false; }
		if (FCString::Strcmp(S.Gun, TEXT("MPX")) == 0) { return true; }
		for (int32 i = 0; i < S.NumParts; ++i) { if (S.Parts[i].Role == EZSGunPartRole::Optic) { return true; } }
		return false;
	}
}

namespace
{
	/** The owner's Meshy scopes (Tools/Import/import_meshy.py; measured by Tools/Blender/optic_mount_prep.py -- measure,
	 *  Saved/Blender/Meshy/<mesh>/optic.json). Places are in the scope's own prepped space (as bounds.json: X along the
	 *  tube toward the end the prep took for a muzzle - the slim one -, Y right, Z up, cm). */
	struct FOpticModel
	{
		const TCHAR* Id;
		const TCHAR* Mesh;
		float Power;
		bool bFlip;          // the eyepiece is the slim (+X) end: turned round to face the eye
		FVector Eyepiece;    // the eyepiece glass's middle
		float Glass;         // its radius (the clear glass inside the rim)
		FVector Objective;   // the front glass's middle
		float Bottom;        // the mount's foot
		float Sink;          // how far the mount's base may sit down into the receiver (its clamp block)
		uint8 Reticle;       // 0 the US's fine cross, 1 the Reich's post
		float EyeRelief;     // cm behind the eyepiece: its glass about 640 px across at 1080p (zs.Optic.EyeRelief 0)
	};
	const FOpticModel OpticModels[] = {
		{ TEXT("US4x"), TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_US4x.SM_ZS_US4x"), 4.f, true, FVector(12.f, -0.59f, 0.31f), 1.3f, FVector(-12.f, -0.59f, 0.2f), -3.08f, 0.f, 0, 8.f },
		{ TEXT("DE4x"), TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_DE4x.SM_ZS_DE4x"), 4.f, true, FVector(12.f, -0.73f, 2.32f), 1.55f, FVector(-12.f, -0.64f, 1.99f), -5.91f, 2.6f, 1, 9.5f },
		// (The US 2x's eyepiece is its big end - the flared eyecup; its slim end wears a lens cap.)
		{ TEXT("US2x"), TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_US2x.SM_ZS_US2x"), 2.f, false, FVector(-7.f, -0.42f, 0.99f), 1.65f, FVector(7.f, -0.6f, 1.34f), -4.44f, 1.2f, 0, 10.f },
		{ TEXT("DE2x"), TEXT("/Game/ZS_Imported/Meshy/Props/SM_ZS_DE2x.SM_ZS_DE2x"), 2.f, true, FVector(7.f, -0.4f, 1.68f), 1.05f, FVector(-7.f, -0.36f, 1.5f), -4.49f, 1.2f, 1, 6.5f },
		// The SEAL raid's variable scope, turned up to 4 (its big end is the eyepiece; the scan wears its lens caps shut, so
		// both ends get a dark glass of their own - AddGlass).
		{ TEXT("LPVO"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFLPVO/SM_SFLPVO_Body.SM_SFLPVO_Body"), 4.f, false, FVector(-13.5f, 0.f, 0.72f), 2.05f, FVector(13.5f, 0.f, 0.68f), -4.28f, 0.35f, 0, 9.5f },
		// ...and its two fixed four-powers.
		{ TEXT("PRISM"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFPrism/SM_SFPrism_Body.SM_SFPrism_Body"), 4.f, false, FVector(-7.45f, 0.f, 1.0f), 1.15f, FVector(5.5f, 0.f, 1.15f), -3.7f, 0.5f, 0, 6.5f },
		{ TEXT("ELCAN"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFElcan/SM_SFElcan_Body.SM_SFElcan_Body"), 4.f, false, FVector(-7.7f, -0.6f, 0.5f), 1.1f, FVector(7.7f, -0.6f, 0.6f), -3.7f, 0.5f, 0, 6.5f },
		// Round 7: a holographic sight with a magnifier swung in behind it, a six-power with a small sight on its back, and the long glass.
		{ TEXT("HYBRID"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFHybrid/SM_SFHybrid_Body.SM_SFHybrid_Body"), 3.f, false, FVector(-8.45f, -0.43f, 1.05f), 0.98f, FVector(-1.7f, -0.43f, 1.05f), -2.77f, 0.3f, 0, 6.f },
		{ TEXT("PIGGY"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFPiggy/SM_SFPiggy_Body.SM_SFPiggy_Body"), 6.f, false, FVector(-13.05f, -0.05f, -0.19f), 1.8f, FVector(13.f, -0.05f, -0.38f), -5.85f, 0.35f, 0, 8.5f },
		{ TEXT("TEN"), TEXT("/Game/ZS_Imported/Weapons/Collection/SFTen/SM_SFTen_Body.SM_SFTen_Body"), 8.f, false, FVector(-18.05f, 0.15f, -0.21f), 1.55f, FVector(18.f, 0.16f, 0.f), -4.16f, 0.35f, 0, 8.f },
	};

	/** Where a scope sits on each gun that takes one (weapon space, cm): the top of the receiver where its own sight was cut
	 *  off (SM_<Gun>_BodyBare), and the eyepiece's place along it - ahead of the third-person cheek weld (the gun's sight
	 *  point less its eye relief: the G41B's at -24.5, the G41's at -31.5, the Garand's at -22.5) so the head stays clear. */
	struct FOpticPlace { const TCHAR* Gun; float RailZ; float EyepieceX; };
	const FOpticPlace OpticPlaces[] = {
		{ TEXT("G41B"), 8.0f, -19.f },
		{ TEXT("G41"), 8.6f, -25.f },
		{ TEXT("Garand"), 7.9f, -16.5f },
		{ TEXT("SFSCAR"), 10.4f, -21.5f },
	};

	/** The suppressor of the SEAL raid's rifles (SFSupp, modelled with its thread end toward the muzzle: turned round): where
	 *  its back edge sits on the barrel, and the bore's height. */
	struct FSuppPlace { const TCHAR* Gun; float X; float BoreZ; bool bMoulded; };   // (moulded: the scan was made with one on)
	const FSuppPlace SuppPlaces[] = { { TEXT("SFCQB"), 26.f, 7.05f, true }, { TEXT("SFSCAR"), 37.f, 6.0f, false }, { TEXT("SFDMR"), 34.f, 3.4f, true },
		{ TEXT("SFM4"), 37.5f, 8.35f, false }, { TEXT("SF416"), 35.5f, 8.9f, false }, { TEXT("SFPDW"), 25.f, 9.3f, false }, { TEXT("SFBolt"), 47.f, 5.8f, false }, { TEXT("SFLMG"), 43.5f, 8.f, false }, { TEXT("SFMK48"), 44.5f, 5.1f, false },
		{ TEXT("SFSMG"), 24.4f, 7.5f, true }, { TEXT("SFBLK"), 26.2f, 7.2f, true }, { TEXT("SFLong"), 45.f, 6.1f, false }, { TEXT("SFSPR"), 44.8f, 6.5f, false }, { TEXT("SFEBR"), 42.4f, 5.5f, false }, { TEXT("SFAR10"), 41.f, 6.4f, false } };
	const FSuppPlace* SuppPlace(const TCHAR* Gun)
	{
		for (const FSuppPlace& P : SuppPlaces) { if (FCString::Stricmp(P.Gun, Gun) == 0) { return &P; } }
		return nullptr;
	}

	FVector OpticToGun(const FOpticModel& M, const FVector& P, const FVector& Origin)
	{
		return (M.bFlip ? FVector(-P.X, -P.Y, P.Z) : P) + Origin;
	}

	/** Round 5 (the owner: "the scopes, like we have to be able to actually see through the scopes"): one of the owner's
	 *  3D scopes as a part of its own on a 1947 gun (zs.Optic.Mount), the gun's moulded-in sight cut off its body. The
	 *  sight view then looks into the scope's eyepiece and the HUD draws the magnified picture in its glass (zs.Optic.PIP),
	 *  or, with zs.Optic.PIP 0, the round-4 full-screen scope at the scope's power. The hold is not touched: the sight
	 *  point (the third-person cheek weld) stays where the old sight's was. */
	void MountModel(FZSWeaponStats& S, const TCHAR* Gun, const FOpticModel& Model, const FOpticPlace& Place, bool bOwnRail);
	void MountOptic(FZSWeaponStats& S, const TCHAR* Gun)
	{
		const FOpticPlace* Place = nullptr;
		for (const FOpticPlace& P : OpticPlaces) { if (FCString::Stricmp(P.Gun, Gun) == 0) { Place = &P; } }
		if (!Place)
		{
			return;
		}
		const FOpticModel* Model = nullptr;
		TArray<FString> Each;
		CVarZSOpticMount.GetValueOnGameThread().ParseIntoArrayWS(Each);
		for (const FString& E : Each)
		{
			FString Name, Id;
			if (E.Split(TEXT(":"), &Name, &Id) && Name.Equals(Gun, ESearchCase::IgnoreCase))
			{
				for (const FOpticModel& M : OpticModels) { if (Id.Equals(M.Id, ESearchCase::IgnoreCase)) { Model = &M; } }
			}
		}
		const FString Bare = FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_BodyBare"), Gun, Gun);
		const bool bOwnRail = FCString::Strncmp(Gun, TEXT("SF"), 2) == 0;   // (a flat rail with nothing moulded on it: no cut body)
		if (!Model || (!bOwnRail && !FPackageName::DoesPackageExist(Bare)) || !FPackageName::DoesPackageExist(FSoftObjectPath(Model->Mesh).GetLongPackageName()))
		{
			return;   // (no scope wanted, or the cut body / the scope not imported here: the gun keeps its own sight)
		}
		MountModel(S, Gun, *Model, *Place, bOwnRail);
	}

	void MountModel(FZSWeaponStats& S, const TCHAR* Gun, const FOpticModel& ModelIn, const FOpticPlace& PlaceIn, bool bOwnRail)
	{
		const FOpticModel* Model = &ModelIn;
		const FOpticPlace* Place = &PlaceIn;
		if (!FPackageName::DoesPackageExist(FSoftObjectPath(Model->Mesh).GetLongPackageName())) { return; }
		const FString Bare = FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_BodyBare"), Gun, Gun);
		// The body without its sight.
		for (FZSWeaponPart& P : S.Parts)
		{
			if (!bOwnRail && P.Name == FName(TEXT("Body")))
			{
				P.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Bare + TEXT(".SM_") + Gun + TEXT("_BodyBare")));
			}
		}
		// The scope: its foot on the receiver (its clamp block let down into it by Sink), its tube on the bore line, the
		// eyepiece at the gun's place.
		float Fwd = 0.f, Up = 0.f;
		TArray<FString> Moves;
		CVarZSOpticPlace.GetValueOnGameThread().ParseIntoArrayWS(Moves);
		for (const FString& E : Moves)
		{
			FString Name, Cm;
			if (E.Split(TEXT(":"), &Name, &Cm) && Name.Equals(Gun, ESearchCase::IgnoreCase))
			{
				const FString Both = Cm.Replace(TEXT("/"), TEXT(","));
				FString F = Both, U;
				Both.Split(TEXT(","), &F, &U);
				Fwd = FMath::Clamp(FCString::Atof(*F), -15.f, 15.f);
				Up = U.IsEmpty() ? 0.f : FMath::Clamp(FCString::Atof(*U), -5.f, 8.f);
			}
		}
		const FVector EyeOwn = Model->bFlip ? FVector(-Model->Eyepiece.X, -Model->Eyepiece.Y, Model->Eyepiece.Z) : Model->Eyepiece;
		const FVector Origin(Place->EyepieceX + Fwd - EyeOwn.X, -EyeOwn.Y, Place->RailZ - Model->Bottom - Model->Sink + Up);
		FZSWeaponPart Part;
		Part.Name = FName(FString::Printf(TEXT("Optic_%s"), Model->Id));
		Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Model->Mesh));
		// (Modelled along +Y like the guns: yaw -90 puts its slim end toward the muzzle, +90 turns it round.)
		Part.Offset = FTransform(FRotator(0.f, Model->bFlip ? 90.f : -90.f, 0.f), Origin);
		Part.bNoCamo = true;
		if (bOwnRail)
		{
			// (Instead of the holographic sight.)
			S.Parts.RemoveAll([](const FZSWeaponPart& P) { return P.Mesh.ToSoftObjectPath().ToString().Contains(TEXT("/SFHolo/")) || P.Name == FName(TEXT("Reticle")); });
			auto AddGlass = [&S](const TCHAR* Name, const FVector& At, float R)
			{
				FZSWeaponPart G;
				G.Name = FName(Name);
				G.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Cylinder.Cylinder")));
				G.Offset = FTransform(FRotator(90.f, 0.f, 0.f), At, FVector(R * 0.02f, R * 0.02f, 0.002f));
				G.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/ZS/Materials/M_ZS_SealGlass.M_ZS_SealGlass")));
				G.bNoCamo = true;
				S.Parts.Add(G);
			};
			AddGlass(TEXT("GlassRear"), OpticToGun(*Model, Model->Eyepiece, Origin), Model->Glass);
			AddGlass(TEXT("GlassFront"), OpticToGun(*Model, Model->Objective, Origin), FCString::Strcmp(Model->Id, TEXT("LPVO")) == 0 ? 1.35f : FCString::Strcmp(Model->Id, TEXT("PIGGY")) == 0 ? 1.4f : FCString::Strcmp(Model->Id, TEXT("TEN")) == 0 ? 2.5f : Model->Glass * 1.1f);
		}
		S.Parts.Add(Part);
		S.OpticPower = Model->Power;
		S.OpticPowerUp = FCString::Strcmp(Model->Id, TEXT("LPVO")) == 0 ? 8.f : FCString::Strcmp(Model->Id, TEXT("TEN")) == 0 ? 12.f : 0.f;
		S.bOpticUpFirst = FCString::Strcmp(Model->Id, TEXT("LPVO")) == 0 && (FCString::Stricmp(Gun, TEXT("SFBolt")) == 0 || FCString::Stricmp(Gun, TEXT("SFFifty")) == 0);   // (the long guns look a long way first)
		S.OpticEyepiece = OpticToGun(*Model, Model->Eyepiece, Origin);
		S.OpticObjective = OpticToGun(*Model, Model->Objective, Origin);
		S.OpticGlassRadius = Model->Glass;
		S.OpticReticle = Model->Reticle;
		S.bSightWindow = false;
		S.bSightOver = false;
		if (CVarZSOpticPIP.GetValueOnGameThread() != 0)
		{
			// Looked into: the eye on the tube's axis, behind the eyepiece.
			S.bSightScope = false;
			const float Relief = CVarZSOpticEyeRelief.GetValueOnGameThread();
			S.SightViewEye = S.OpticEyepiece - FVector(FMath::Clamp(Relief > 0.f ? Relief : Model->EyeRelief, 5.f, 15.f), 0.f, 0.f);
		}
		else
		{
			// The round-4 scope: the eye just ahead of the front glass, the gun hidden, the view zoomed by the power.
			S.bSightScope = true;
			S.SightViewEye = S.OpticObjective + FVector(1.5f, 0.f, 0.f);
		}
		// (Once per gun and scope: every soldier's gun is made with it too.)
		static TSet<FString> Told;
		bool bTold = false;
		Told.Add(FString::Printf(TEXT("%s:%s:%d"), Gun, Model->Id, S.bSightScope ? 0 : 1), &bTold);
		if (!bTold)
		UE_LOG(LogZS, Log, TEXT("Optic: %s wears %s (x%.0f) at %s, eyepiece %s, glass %.2f cm, %s."), Gun, Model->Id, Model->Power, *Origin.ToCompactString(),
			*S.OpticEyepiece.ToCompactString(), Model->Glass, S.bSightScope ? TEXT("full-screen scope") : TEXT("picture in the glass"));
	}

	/** Round 6 (the owner: "improvements to the iron sights, all the guns on the iron sights ... it still just doesn't
	 *  look good enough"): real iron sights on the 1947 guns. The moulded lumps that stood for sights on the one-mesh
	 *  bodies (solid blocks with no notch, the MP 40's and MG 42's solid reflex boxes the HUD drew a window over, the
	 *  BAR's carry handle across the line of sight) are cut off (Tools/Blender/iron_sight_prep.py: SM_<Gun>_BodyBare, the
	 *  three scope guns' SM_<Gun>_BodyBare6), and plain sights of our own stand in their place as parts (SM_<Gun>_IronRear:
	 *  a US aperture between two ears or a German notch leaf; SM_<Gun>_IronFront: a blade between ears or a hooded post).
	 *  The sight line is known exactly: the eye sits on the line from the front post's tip back through the rear sight,
	 *  Relief cm behind it, and the gun's zero is that line's slope - the post's tip is on the point of aim by construction.
	 *  Weapon space, cm: Rear = (x, z) of the aperture's centre / the notch's shoulders, Front = (x, z) of the post's tip
	 *  (the MP 40 keeps its own hooded post, the MG 42 its own notch and ring). The hold is not touched. */
	struct FIronSpec { const TCHAR* Gun; const TCHAR* Body; bool bRear; bool bFront; float RearX, RearZ, FrontX, FrontZ, Relief; };
	const FIronSpec IronSpecs[] = {
		{ TEXT("Thompson"), TEXT("BodyBare"),  true,  true,  -15.4f, 16.75f, 32.5f, 16.3f,  17.f },
		{ TEXT("BAR"),      TEXT("BodyBare"),  true,  true,  -3.6f,  17.2f,  49.8f, 16.9f,  15.f },
		{ TEXT("MP40"),     TEXT("BodyBare"),  true,  false, -2.5f,  17.05f, 38.f,  16.95f, 28.f },
		{ TEXT("MG42"),     TEXT("BodyBare"),  false, false, 6.f,    19.1f,  44.3f, 19.45f, 19.f },
		{ TEXT("Garand"),   TEXT("BodyBare6"), true,  true,  -18.3f, 10.f,   48.6f, 9.65f,  12.f },
		{ TEXT("G41"),      TEXT("BodyBare6"), true,  true,  -15.f,  10.3f,  48.2f, 10.f,   15.f },
		{ TEXT("G41B"),     TEXT("BodyBare6"), true,  true,  -14.f,  9.8f,   48.2f, 9.5f,   15.f },
	};

	bool MountIrons(FZSWeaponStats& S, const TCHAR* Gun)
	{
		if (CVarZSAimIrons.GetValueOnGameThread() == 0)
		{
			return false;
		}
		const FIronSpec* Spec = nullptr;
		for (const FIronSpec& I : IronSpecs) { if (FCString::Stricmp(I.Gun, Gun) == 0) { Spec = &I; } }
		if (!Spec)
		{
			return false;
		}
		const FString Dir = FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_"), Gun, Gun);
		const FString Body = Dir + Spec->Body, Rear = Dir + TEXT("IronRear"), Front = Dir + TEXT("IronFront");
		if (!FPackageName::DoesPackageExist(Body) || (Spec->bRear && !FPackageName::DoesPackageExist(Rear)) || (Spec->bFront && !FPackageName::DoesPackageExist(Front)))
		{
			return false;   // (not imported here: the gun keeps its old sights and its old sight view)
		}
		auto MeshPath = [](const FString& Pkg) { return FSoftObjectPath(Pkg + TEXT(".") + FPackageName::GetShortName(Pkg)); };
		FTransform BodyOffset = FTransform::Identity;
		for (FZSWeaponPart& P : S.Parts)
		{
			if (P.Name == FName(TEXT("Body")))
			{
				P.Mesh = TSoftObjectPtr<UStaticMesh>(MeshPath(Body));
				BodyOffset = P.Offset;
			}
		}
		// (Modelled in the gun's own space, so they sit exactly where the body does.)
		auto AddPart = [&S, &BodyOffset, &MeshPath](const TCHAR* Name, const FString& Pkg)
		{
			FZSWeaponPart Part;
			Part.Name = FName(Name);
			Part.Mesh = TSoftObjectPtr<UStaticMesh>(MeshPath(Pkg));
			Part.Offset = BodyOffset;
			Part.bNoCamo = true;
			S.Parts.Add(Part);
		};
		if (Spec->bRear) { AddPart(TEXT("IronRear"), Rear); }
		if (Spec->bFront) { AddPart(TEXT("IronFront"), Front); }
		// (28 December: a machined cover over the cut on the MG 42 and the BAR, Tools/Blender/gun_top_covers.py.)
		if (const FString Cover = Dir + TEXT("TopCover"); FPackageName::DoesPackageExist(Cover)) { AddPart(TEXT("TopCover"), Cover); }
		// The eye on the sight line, behind the rear sight; "Gun:relief,up,zero" in zs.Aim.IronTune moves it (cm behind the
		// rear sight; cm up along the rear sight - the post then sits lower in the aperture; degrees of zero added).
		float Relief = Spec->Relief, Up = 0.f, Zero = 0.f;
		{
			TArray<FString> Each;
			CVarZSAimIronTune.GetValueOnGameThread().ParseIntoArrayWS(Each);
			for (const FString& E : Each)
			{
				FString Name, Vals;
				if (E.Split(TEXT(":"), &Name, &Vals) && (Name.Equals(Gun, ESearchCase::IgnoreCase) || Name == TEXT("*")))
				{
					TArray<FString> V;
					Vals.Replace(TEXT("/"), TEXT(",")).ParseIntoArray(V, TEXT(","), false);
					if (V.Num() > 0 && !V[0].IsEmpty()) { Relief = FMath::Clamp(FCString::Atof(*V[0]), 6.f, 30.f); }
					if (V.Num() > 1 && !V[1].IsEmpty()) { Up = FMath::Clamp(FCString::Atof(*V[1]), -2.f, 2.f); }
					if (V.Num() > 2 && !V[2].IsEmpty()) { Zero = FMath::Clamp(FCString::Atof(*V[2]), -3.f, 3.f); }
				}
			}
		}
		const FVector RearP(Spec->RearX, 0.f, Spec->RearZ + Up), FrontP(Spec->FrontX, 0.f, Spec->FrontZ);
		const FVector Line = (FrontP - RearP).GetSafeNormal();
		S.SightViewEye = RearP - Line * Relief;
		S.SightZeroPitch = -FMath::RadiansToDegrees(FMath::Atan2(Line.Z, Line.X)) + Zero;
		S.IronRear = RearP;
		S.IronFront = FrontP;
		S.bIronSights = true;
		S.bSightWindow = false;
		S.bSightOver = false;
		S.bSightScope = false;
		static TSet<FString> Told;
		bool bTold = false;
		Told.Add(FString(Gun), &bTold);
		if (!bTold)
		{
			UE_LOG(LogZS, Log, TEXT("Irons: %s - rear %s, post %s, eye %s (%.1f cm behind the rear sight), zero %.2f deg."), Gun,
				*RearP.ToCompactString(), *FrontP.ToCompactString(), *S.SightViewEye.ToCompactString(), Relief, S.SightZeroPitch);
		}
		return true;
	}
}

bool AZSWeapon_Collection::PartPoint(const FString& GunIn, EZSGunPartRole Role, FVector& Out)
{
	const FString Gun = GunIn.StartsWith(TEXT("WW_")) ? GunIn.RightChop(3) : GunIn.StartsWith(TEXT("SF_")) ? TEXT("SF") + GunIn.RightChop(3) : GunIn;
	const FGunSpec* Spec = nullptr;
	for (const FGunSpec& S : GunSpecs)
	{
		if (Gun.Equals(S.Gun, ESearchCase::IgnoreCase)) { Spec = &S; break; }
	}
	if (!Spec)
	{
		return false;
	}
	const FGunPart* Found = nullptr;
	const FGunPart* Body = nullptr;
	const FGunPart* Iron = nullptr;
	for (int32 i = 0; i < Spec->NumParts; ++i)
	{
		const FGunPart& P = Spec->Parts[i];
		if (P.Role == EZSGunPartRole::Receiver && (!Body || P.Max.X - P.Min.X > Body->Max.X - Body->Min.X)) { Body = &P; }
		if (P.Role == EZSGunPartRole::Ironsight) { Iron = &P; }
		if (P.Role == Role && !Found) { Found = &P; }
	}
	if (Role == EZSGunPartRole::Stock && !Found && Body)
	{
		Out = FVector(Body->Min.X + (Body->Max.X - Body->Min.X) * 0.1f, 0.f, (Body->Min.Z + Body->Max.Z) * 0.5f);
		return true;
	}
	if (Role == EZSGunPartRole::Optic && !Found && Iron)
	{
		Out = FVector(Iron->Min.X + 3.f, 0.f, Iron->Max.Z);   // (the rear sight)
		return true;
	}
	if (!Found)
	{
		return false;
	}
	Out = Centre(*Found);
	if (Role == EZSGunPartRole::Barrel) { Out.X = Found->Max.X - 2.f; }
	return true;
}

TArray<FName> AZSWeapon_Collection::AttachmentsFor(const TCHAR* Gun)
{
	TArray<FName> Out;
	for (const FGunSpec& S : GunSpecs)
	{
		if (FCString::Strcmp(S.Gun, Gun) != 0)
		{
			continue;
		}
		if (S.bWhole)
		{
			return Out;   // one mesh: nothing bolts on
		}
		bool bSupp = false, bBrake = false, bGrip = false;
		for (int32 i = 0; i < S.NumParts; ++i)
		{
			bSupp |= S.Parts[i].Role == EZSGunPartRole::Suppressor;
			bBrake |= S.Parts[i].Role == EZSGunPartRole::Brake;
			bGrip |= S.Parts[i].Role == EZSGunPartRole::Vgrip;
		}
		bSupp |= SuppPlace(Gun) != nullptr;
		if (bSupp) { Out.Add(TEXT("MUZ_SUPPRESSOR")); }
		if (bBrake) { Out.Add(TEXT("MUZ_BRAKE")); }
		if (bGrip) { Out.Add(TEXT("UB_VGRIP")); }
		if (TakesOptics(S))
		{
			for (const FOpticAlt& A : OpticAlts)
			{
				if (FCString::Strcmp(A.SourceGun, OwnSightGun(Gun)) != 0) { Out.Add(A.Id); }
			}
		}
	}
	Out.Add(TEXT("MAG_EXT"));
	Out.Add(TEXT("STK_LIGHT"));
	for (const FDeviceAtt& D : DeviceAtts)
	{
		if (FindDevice(D.Gun, D.Part)) { Out.Add(D.Id); }   // only once the device has been imported
	}
	return Out;
}

void AZSWeapon_Collection::InitGun(const TCHAR* Gun)
{
	// Hands from motion capture: every collection gun rides the rifle rig (see AZSWeaponBase::SolveBorrowedRig).
	BorrowRifleRig();
	const FGunSpec* Spec = nullptr;
	for (const FGunSpec& S : GunSpecs)
	{
		if (FCString::Strcmp(S.Gun, Gun) == 0) { Spec = &S; break; }
	}
	if (!Spec)
	{
		UE_LOG(LogZS, Error, TEXT("Collection gun %s has no spec"), Gun);
		return;
	}
	FZSWeaponStats& S = Stats;
	S.DisplayName = FText::FromString(Spec->DisplayName);
	S.WeaponClass = Spec->Class;
	const bool bSMG = Spec->Class == EZSWeaponClass::SMG;
	const bool bDMR = Spec->Class == EZSWeaponClass::Marksman;

	// ---- Handling by class, scaled by the gun's own numbers ----
	S.Damage = Spec->Damage;
	S.FireRateRPM = Spec->RPM;
	S.MagSize = Spec->Mag;
	// (Round 6: a round kept in the chamber over a fresh magazine only where the real gun could - the Gewehr 41, closed bolt.
	// The Garand's clip goes in only at eight, and the Thompson, MP 40, BAR and MG 42 fire from an open bolt: 9 of 8 was shown.)
	for (const TCHAR* NoRound : { TEXT("Garand"), TEXT("Thompson"), TEXT("MP40"), TEXT("BAR"), TEXT("MG42") })
	{
		S.bChamberRound &= FCString::Strcmp(Gun, NoRound) != 0;
	}
	S.MaxReserve = Spec->Mag * (bDMR ? 5 : 6);
	S.HeadshotMultiplier = bDMR ? 2.5f : 2.f;
	S.LimbMultiplier = 0.8f;
	S.FalloffStart = bSMG ? 1300.f : (bDMR ? 6000.f : 2500.f);
	S.FalloffEnd = bSMG ? 3500.f : (bDMR ? 14000.f : 6000.f);
	S.MinDamageMultiplier = bSMG ? 0.6f : (bDMR ? 0.8f : 0.65f);
	S.PenetrationDepth = bSMG ? 10.f : (bDMR ? 45.f : 25.f);
	S.MaxPenetrations = bSMG ? 1 : (bDMR ? 3 : 2);
	S.FireModes = bDMR ? TArray<EZSFireMode>{ EZSFireMode::Semi } : (bSMG ? TArray<EZSFireMode>{ EZSFireMode::Auto, EZSFireMode::Semi }
		: TArray<EZSFireMode>{ EZSFireMode::Auto, EZSFireMode::Burst, EZSFireMode::Semi });
	S.BurstCount = 3;
	const bool bRaid = FCString::Strnicmp(Gun, TEXT("SF"), 2) == 0;   // (the SEAL raid's own)
	RaidGun = bRaid ? Spec->Gun : nullptr;
	bNoLaserBeam = bRaid;   // (by day nobody sees the beam: the dot, where it lands, is all there is)
	if (bRaid && Spec->Class == EZSWeaponClass::Shotgun)
	{
		S.PelletCount = 9;
		S.FireModes = { EZSFireMode::Semi };
		S.FalloffStart = 900.f; S.FalloffEnd = 2800.f; S.MinDamageMultiplier = 0.35f;
	}
	else if (bRaid && Spec->Class == EZSWeaponClass::LMG)
	{
		S.FireModes = { EZSFireMode::Auto };
	}
	else if (bRaid && !bDMR)
	{
		S.FireModes = { EZSFireMode::Auto, EZSFireMode::Semi };
		S.FalloffStart = 10000.f; S.FalloffEnd = 45000.f;      // (round 8: a rifle still counts at 200 m; it was spent at 160)
	}
	// How far a round goes. It was 150 metres for every gun: past that it was simply gone, and the valley is seen for 600 and more
	// (the owner, 31 December: "I see people and I'm shooting them and nothing's happening").
	if (bRaid) { S.MaxRange = Spec->Class == EZSWeaponClass::Shotgun ? 12000.f : bSMG ? 40000.f : 250000.f; }
	if (bRaid && bDMR) { S.FalloffStart = 30000.f; S.FalloffEnd = 90000.f; }
	S.TacticalReloadTime = bSMG ? 1.9f : (bDMR ? 2.6f : 2.2f);
	S.EmptyReloadTime = bSMG ? 2.4f : (bDMR ? 3.2f : 2.8f);
	if (Spec->Mag >= 50) { S.TacticalReloadTime += 0.6f; S.EmptyReloadTime += 0.6f; }   // drum

	// Recoil: a strong first few kicks, then a climb that drifts; heavier calibres kick harder.
	const float Kick = FMath::Clamp(Spec->Damage / 34.f, 0.6f, 3.2f) * (bSMG ? 0.8f : 1.f);
	S.RecoilPattern.Reset();
	for (int32 i = 0; i < FMath::Max(Spec->Mag, 10); ++i)
	{
		const float Pitch = (i < 3 ? 0.5f : 0.28f) * Kick;
		const float Yaw = (i < 6 ? 0.05f : (i < 16 ? 0.14f : -0.16f)) * Kick;
		S.RecoilPattern.Add(FVector2D(Yaw, Pitch));
	}
	S.RecoilRandomYaw = 0.1f * Kick;
	S.RecoilADSScale = bDMR ? 0.6f : 0.72f;
	S.RecoilRecoveryRate = bDMR ? 8.f : 11.f;
	S.HipSpread = bSMG ? 1.6f : (bDMR ? 3.5f : 2.2f);
	// (The missions: a rifle puts its rounds in a hand's width at 100 m. At 0.08 a round could pass half a metre beside the sights at 300.)
	S.ADSSpread = bSMG ? 0.12f : (bDMR ? (bRaid ? 0.006f : 0.01f) : (bRaid ? 0.03f : 0.08f));
	S.MoveSpread = bSMG ? 1.1f : (bDMR ? 2.6f : 1.6f);
	S.AirSpread = 3.5f;
	S.SpreadPerShot = bSMG ? 0.18f : (bDMR ? 0.6f : 0.28f);
	S.MaxBloom = bSMG ? 2.f : 2.4f;
	S.ADSTime = bSMG ? 0.2f : (bDMR ? 0.34f : 0.27f);
	S.ADSFOVMultiplier = Spec->ScopeFOV;
	S.ADSMoveSpeedMultiplier = bSMG ? 0.85f : (bDMR ? 0.55f : 0.72f);
	S.EquipTime = bSMG ? 0.45f : (bDMR ? 0.75f : 0.6f);
	S.VisualKickBack = bSMG ? 1.6f : (bDMR ? 3.4f : 2.2f);
	S.VisualKickPitch = bSMG ? 1.2f : (bDMR ? 2.8f : 1.6f);

	// Round 4 (zs.Gun.Feel): each 1947 gun kicks in its own way - the Garand and the G41 a single heavy shove that
	// settles back onto the mark, the BAR a slow heavy climb pulling right, the Thompson's .45 a stiff climb, the MP 40
	// an easy one, the MG 42 a fast hammering that wanders. Degrees of aim per round (pitch; yaw +right).
	IConsoleVariable* const FeelVar = IConsoleManager::Get().FindConsoleVariable(TEXT("zs.Gun.Feel"));
	if ((Spec->bWhole || bRaid) && (!FeelVar || FeelVar->GetInt() != 0))
	{
		struct FFeel { const TCHAR* Gun; float First, Rest, Climb, Drift, Rand, ADS, Apply, Rate, Frac, Back, Pitch; };
		static const FFeel Feels[] = {
			//  gun               first  rest   climb   drift   rand   ads    apply  rate   frac   back  pitch
			{ TEXT("Garand"),   1.05f, 1.05f, 0.f,    0.06f,  0.16f, 0.62f, 34.f,  9.f,   0.88f, 3.8f, 3.2f },
			{ TEXT("G41"),      1.f,   1.f,   0.f,   -0.05f,  0.2f,  0.62f, 32.f,  8.5f,  0.85f, 3.6f, 3.f },
			{ TEXT("G41B"),     1.f,   1.f,   0.f,   -0.05f,  0.2f,  0.6f,  32.f,  8.5f,  0.85f, 3.6f, 3.f },
			{ TEXT("BAR"),      0.62f, 0.4f,  0.004f, 0.09f,  0.12f, 0.7f,  28.f,  10.f,  0.75f, 2.8f, 2.f },
			{ TEXT("Thompson"), 0.42f, 0.27f, 0.006f,-0.05f,  0.1f,  0.72f, 26.f,  12.f,  0.8f,  2.f,  1.5f },
			{ TEXT("MP40"),     0.3f,  0.19f, 0.003f, 0.03f,  0.07f, 0.75f, 24.f,  13.f,  0.85f, 1.5f, 1.1f },
			{ TEXT("MG42"),     0.5f,  0.31f, 0.005f, 0.12f,  0.24f, 0.7f,  30.f,  9.f,   0.7f,  2.4f, 1.9f },
			// The SEAL raid's: the carbine flat and quick, the 7.62s a shove a round, the machine guns a push that walks up.
			{ TEXT("SFCQB"),    0.42f, 0.27f, 0.004f, 0.04f,  0.1f,  0.7f,  28.f,  12.f,  0.8f,  1.9f, 1.4f },
			{ TEXT("SFSCAR"),   0.85f, 0.6f,  0.006f, 0.07f,  0.16f, 0.68f, 30.f,  9.5f,  0.75f, 3.f,  2.3f },
			{ TEXT("SFDMR"),    1.35f, 1.35f, 0.f,    0.06f,  0.18f, 0.6f,  34.f,  8.f,   0.88f, 3.8f, 3.f },
			{ TEXT("SFLMG"),    0.5f,  0.32f, 0.003f, 0.06f,  0.18f, 0.72f, 28.f,  9.f,   0.7f,  2.4f, 1.6f },
			{ TEXT("SFShot"),   3.2f,  3.2f,  0.f,    0.1f,   0.5f,  0.7f,  36.f,  7.f,   0.85f, 5.5f, 5.f },
			{ TEXT("SFM4"),     0.40f, 0.25f, 0.004f, 0.03f,  0.09f, 0.7f,  28.f,  12.f,  0.8f,  1.9f, 1.4f },
			{ TEXT("SF416"),    0.42f, 0.26f, 0.003f, 0.05f,  0.09f, 0.7f,  28.f,  12.f,  0.8f,  2.f,  1.4f },
			{ TEXT("SFMK48"),   0.7f,  0.46f, 0.004f, 0.08f,  0.22f, 0.7f,  28.f,  8.5f,  0.66f, 3.f,  2.1f },
			{ TEXT("SFBolt"),   2.8f,  2.8f,  0.f,    0.1f,   0.3f,  0.7f,  36.f,  6.5f,  0.9f,  5.8f, 5.f },
			{ TEXT("SFPDW"),    0.24f, 0.15f, 0.003f, 0.03f,  0.08f, 0.74f, 24.f,  14.f,  0.85f, 1.3f, 1.f },
			// (31 Dec.) The quiet ones a push, the 7.62 carbine a shove, the light bolt gun and the .50 one blow each.
			{ TEXT("SFSMG"),    0.24f, 0.16f, 0.003f, 0.03f,  0.07f, 0.74f, 24.f,  13.f,  0.85f, 1.4f, 1.f },
			{ TEXT("SFBLK"),    0.46f, 0.32f, 0.004f, 0.04f,  0.1f,  0.7f,  26.f,  11.f,  0.8f,  2.1f, 1.5f },
			{ TEXT("SFLong"),   0.38f, 0.25f, 0.004f, 0.03f,  0.08f, 0.72f, 28.f,  12.f,  0.82f, 1.9f, 1.3f },
			{ TEXT("SFSPR"),    0.7f,  0.7f,  0.f,    0.04f,  0.12f, 0.62f, 32.f,  10.f,  0.9f,  2.4f, 1.8f },
			{ TEXT("SFEBR"),    2.1f,  2.1f,  0.f,    0.08f,  0.26f, 0.66f, 36.f,  7.5f,  0.9f,  4.8f, 4.f },
			{ TEXT("SFAR10"),   0.88f, 0.62f, 0.006f, 0.08f,  0.17f, 0.68f, 30.f,  9.5f,  0.75f, 3.f,  2.3f },
			{ TEXT("SFAuto"),   2.7f,  2.7f,  0.f,    0.12f,  0.45f, 0.7f,  36.f,  8.f,   0.82f, 4.8f, 4.2f },
			{ TEXT("SFFifty"),  4.2f,  4.2f,  0.f,    0.14f,  0.4f,  0.7f,  38.f,  5.5f,  0.9f,  7.5f, 6.5f },
			{ TEXT("SFMG60"),   0.72f, 0.5f,  0.004f, 0.1f,   0.24f, 0.7f,  28.f,  8.f,   0.66f, 3.1f, 2.2f },
			{ TEXT("SFAKS"),    0.62f, 0.46f, 0.007f, 0.12f,  0.22f, 0.74f, 28.f,  10.f,  0.7f,  2.4f, 1.9f },
			{ TEXT("SFAK"),     0.66f, 0.46f, 0.006f, 0.1f,   0.18f, 0.72f, 28.f,  10.f,  0.72f, 2.6f, 2.f },
			{ TEXT("SFPKM"),    0.6f,  0.42f, 0.004f, 0.1f,   0.22f, 0.72f, 30.f,  8.5f,  0.68f, 2.8f, 2.f },
			{ TEXT("SFSVD"),    1.3f,  1.3f,  0.f,   -0.06f,  0.2f,  0.62f, 34.f,  8.f,   0.86f, 3.8f, 3.f },
		};
		for (const FFeel& F : Feels)
		{
			if (FCString::Stricmp(F.Gun, Gun) != 0)
			{
				continue;
			}
			S.RecoilPattern.Reset();
			for (int32 i = 0; i < FMath::Max(Spec->Mag, 10); ++i)
			{
				const float Pitch = (i == 0 ? F.First : F.Rest) * (1.f + F.Climb * FMath::Min(i, 20));
				// (To one side through the first third of a long burst, then wandering back the other way.)
				const float Yaw = F.Drift * (i < 10 ? 1.f : (i < 20 ? 0.4f : -0.8f));
				S.RecoilPattern.Add(FVector2D(Yaw, Pitch));
			}
			S.RecoilRandomYaw = F.Rand;
			S.RecoilADSScale = F.ADS;
			S.RecoilApplySpeed = F.Apply;
			S.RecoilRecoveryRate = F.Rate;
			S.RecoilRecoveryFraction = F.Frac;
			S.VisualKickBack = F.Back;
			S.VisualKickPitch = F.Pitch;
			break;
		}
	}

	FireSoundAsset = TSoftObjectPtr<USoundBase>(FSoftObjectPath(FString::Printf(TEXT("/Game/RealWeaponSoundFX/%s.%s"), Spec->Sound, *FPaths::GetBaseFilename(Spec->Sound))));

	// ---- Parts (modelled in place along +Y: yaw -90 puts the barrel on +X) ----
	const FTransform ToWeaponSpace(FRotator(0.f, -90.f, 0.f));
	const FGunPart *Reticle = nullptr, *Optic = nullptr, *Grip = nullptr, *Handguard = nullptr, *Barrel = nullptr, *Mag = nullptr,
		*Supp = nullptr, *Brake = nullptr, *VGrip = nullptr, *Receiver = nullptr;
	float FrontX = -1.e6f;
	const FGunPart* Front = nullptr;
	S.Parts.Reset();
	S.OpticPower = 0.f;
	S.bIronSights = false;
	// The gun's own parts, plus any borrowed from another gun of the pack (moved into place by Shift).
	struct FUsePart { FGunPart P; const TCHAR* MeshGun; FVector Shift; };
	TArray<FUsePart> Use;
	Use.Reserve(Spec->NumParts + 4);   // no reallocation: the role pointers below point into it
	for (int32 i = 0; i < Spec->NumParts; ++i)
	{
		Use.Add({ Spec->Parts[i], Gun, FVector::ZeroVector });
	}
	if (const FSuppPlace* Can = SuppPlace(Gun); Can && !Can->bMoulded)
	{
		const FVector At(Can->X + 8.5f, 0.f, Can->BoreZ);
		Use.Add({ { TEXT("Body"), EZSGunPartRole::Suppressor, At - FVector(8.5f, 1.95f, 1.95f), At + FVector(8.5f, 1.95f, 1.95f) }, TEXT("SFSupp"), At });
	}
	if (FCString::Strcmp(Gun, TEXT("MPX")) == 0)
	{
		// The MPX's flip-up irons are modelled folded down (the rear one sat right over the target): it carries the MP9's
		// Holosun dot on its top rail instead.
		const FVector Shift(-2.45f, 0.f, -0.12f);
		for (const FGunPart& Q : MP9_Parts)
		{
			if (Q.Role == EZSGunPartRole::Optic || Q.Role == EZSGunPartRole::Reticle)
			{
				Use.Add({ { Q.Name, Q.Role, Q.Min + Shift, Q.Max + Shift }, TEXT("MP9"), Shift });
			}
		}
	}
	for (int32 i = 0; i < Spec->NumParts; ++i)
	{
		// "~Rail": a flat top with nothing on it - the raid's own holographic sight goes there, its foot on the rail, its ring
		// over the bore.
		if (FCString::Strcmp(Spec->Parts[i].Name, TEXT("~Rail")) != 0) { continue; }
		const FGunPart& Sight = SFHolo_Parts[0];
		const FGunPart& Dot = SFHolo_Parts[1];
		const FVector Shift(Spec->Parts[i].Min.X - Sight.Min.X, 0.f, Spec->Parts[i].Max.Z - Sight.Min.Z);
		Use.Add({ { Sight.Name, Sight.Role, Sight.Min + Shift, Sight.Max + Shift }, TEXT("SFHolo"), Shift });
		Use.Add({ { Dot.Name, Dot.Role, Dot.Min + Shift, Dot.Max + Shift }, TEXT("SFHolo"), Shift });
	}
	for (int32 i = 0; i < Use.Num(); ++i)
	{
		const FGunPart& P = Use[i].P;
		bool bDuplicate = false;   // the pack exports some parts twice under two names
		for (int32 j = 0; j < i; ++j)
		{
			const FGunPart& Q = Use[j].P;
			bDuplicate |= Q.Role == P.Role && Q.Min.Equals(P.Min, 0.05f) && Q.Max.Equals(P.Max, 0.05f);
		}
		if (bDuplicate)
		{
			continue;
		}
		FName Requires = NAME_None;
		switch (P.Role)
		{
		case EZSGunPartRole::Suppressor: Requires = TEXT("MUZ_SUPPRESSOR"); if (!Supp || P.Max.X - P.Min.X > Supp->Max.X - Supp->Min.X) { Supp = &P; } break;
		case EZSGunPartRole::Brake: Requires = TEXT("MUZ_BRAKE"); Brake = &P; break;
		case EZSGunPartRole::Vgrip: Requires = TEXT("UB_VGRIP"); VGrip = &P; break;
		case EZSGunPartRole::Reticle: Reticle = &P; break;
		case EZSGunPartRole::Optic: Optic = &P; break;
		case EZSGunPartRole::Grip: Grip = &P; break;
		case EZSGunPartRole::Handguard: if (!Handguard || P.Max.X - P.Min.X > Handguard->Max.X - Handguard->Min.X) { Handguard = &P; } break;
		case EZSGunPartRole::Barrel: Barrel = &P; break;
		case EZSGunPartRole::Magazine: Mag = &P; break;
		case EZSGunPartRole::Receiver: if (!Receiver || P.Max.X - P.Min.X > Receiver->Max.X - Receiver->Min.X) { Receiver = &P; } break;
		default: break;
		}
		if ((P.Role == EZSGunPartRole::Receiver || P.Role == EZSGunPartRole::Barrel || P.Role == EZSGunPartRole::Handguard) && P.Max.X > FrontX)
		{
			FrontX = P.Max.X;
			Front = &P;
		}
		if (P.Name[0] == TEXT('~'))
		{
			continue;   // a place on a one-piece gun, not a mesh of its own
		}
		const bool bMag = P.Role == EZSGunPartRole::Magazine;
		FZSWeaponPart Part = MakeBoxPart(FName(P.Name), P.Min, P.Max,
			P.Role == EZSGunPartRole::Reticle ? FLinearColor::Red : FLinearColor(0.05f, 0.05f, 0.055f), bMag);
		const TCHAR* MeshGun = Use[i].MeshGun;
		Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_%s.SM_%s_%s"),
			MeshGun, MeshGun, P.Name, MeshGun, P.Name)));
		Part.Offset = ToWeaponSpace * FTransform(Use[i].Shift);
		if (FCString::Strcmp(MeshGun, TEXT("SFSupp")) == 0)
		{
			Part.Name = FName(TEXT("Suppressor"));
			Part.Offset = FTransform(FRotator(0.f, 90.f, 0.f), Use[i].Shift);
		}
		Part.RequiredAttachment = Requires;
		Part.bNoCamo = P.Role == EZSGunPartRole::Reticle;
		Part.bFactoryOptic = TakesOptics(*Spec) && (P.Role == EZSGunPartRole::Optic || P.Role == EZSGunPartRole::Reticle || P.Role == EZSGunPartRole::Mount);
		const bool bHolo = FCString::Strcmp(MeshGun, TEXT("SFHolo")) == 0;   // (hollow already, with a ring of its own)
		if (P.Role == EZSGunPartRole::Optic && !bHolo)
		{
			Part.bFlattenWhenAiming = true;   // a clear window through the whole rear of the sight once aimed
			Part.FlattenPivotX = P.Min.X;
		}
		if (Spec->ScopeFOV < 0.5f && (P.Role == EZSGunPartRole::Optic || P.Role == EZSGunPartRole::Reticle || P.Role == EZSGunPartRole::Mount))
		{
			Part.ScopedVisibility = 1;   // the scope body and its texture reticle go when fully scoped in (crosshair added below)
		}
		if (P.Role == EZSGunPartRole::Reticle && bHolo)
		{
			Part.Offset = ToWeaponSpace * FTransform(Centre(P));
			Part.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")));
		}
		else if (P.Role == EZSGunPartRole::Reticle && Spec->ScopeFOV >= 0.7f)
		{
			// Red-dot sights: the pack's dots are a couple of texels and vanish; a 3.5 mm glowing dot of our own instead.
			Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			Part.Offset = FTransform(FRotator::ZeroRotator, FVector(Centre(P).X, 0.f, Centre(P).Z), FVector(0.002f));
			Part.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")));
		}
		S.Parts.Add(Part);
	}

	// Swap-in sights from the other guns of the pack, sat on this gun's rail: rear face where its own sight's rear is,
	// bottom on the rail, dot on the bore's centre line.
	if (TakesOptics(*Spec) && Optic)
	{
		for (const FOpticAlt& A : OpticAlts)
		{
			if (FCString::Strcmp(A.SourceGun, OwnSightGun(Gun)) == 0) { continue; }
			const FGunPart *SrcOptic = nullptr, *SrcRet = nullptr;
			for (int32 i = 0; i < A.NumParts; ++i)
			{
				if (A.Parts[i].Role == EZSGunPartRole::Optic) { SrcOptic = &A.Parts[i]; }
				if (A.Parts[i].Role == EZSGunPartRole::Reticle) { SrcRet = &A.Parts[i]; }
			}
			if (!SrcOptic || !SrcRet) { continue; }
			const FVector Shift(Optic->Min.X - SrcOptic->Min.X, -Centre(*SrcRet).Y, Optic->Min.Z - SrcOptic->Min.Z);
			FZSWeaponPart Body = MakeBoxPart(FName(FString::Printf(TEXT("%s_%s"), A.Id, SrcOptic->Name)), SrcOptic->Min + Shift, SrcOptic->Max + Shift, FLinearColor(0.05f, 0.05f, 0.055f), false);
			Body.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_%s.SM_%s_%s"),
				A.SourceGun, A.SourceGun, SrcOptic->Name, A.SourceGun, SrcOptic->Name)));
			Body.Offset = ToWeaponSpace * FTransform(Shift);
			Body.RequiredAttachment = A.Id;
			Body.bFlattenWhenAiming = true;
			Body.FlattenPivotX = SrcOptic->Min.X + Shift.X;
			S.Parts.Add(Body);
			const FVector Dot(Centre(*SrcRet).X + Shift.X, 0.f, Centre(*SrcRet).Z + Shift.Z);
			FZSWeaponPart Ret;
			Ret.Name = FName(FString::Printf(TEXT("%s_Dot"), A.Id));
			Ret.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(TEXT("/Engine/BasicShapes/Sphere.Sphere")));
			Ret.Offset = FTransform(FRotator::ZeroRotator, Dot, FVector(0.002f));
			Ret.MaterialOverride = TSoftObjectPtr<UMaterialInterface>(FSoftObjectPath(TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")));
			Ret.bNoCamo = true;
			Ret.RequiredAttachment = A.Id;
			S.Parts.Add(Ret);
			S.OpticSightPoints.Add(FName(A.Id), Dot);
		}
	}

	// Rail devices from other guns of the pack, on this gun's handguard - on the left side, where the player sees it (a
	// device that came under its own gun's rail is turned onto the side, clear of a vertical grip), front kept the same
	// way back from the handguard's front as on the gun it came with.
	const FGunPart* Rail = Spec->bWhole || bRaid ? nullptr : (Handguard ? Handguard : (Receiver ? Receiver : Front));
	for (const FDeviceAtt& A : DeviceAtts)
	{
		const FGunDevice* Dev = FindDevice(A.Gun, A.Part);
		const FGunSpec* Src = nullptr;
		for (const FGunSpec& G : GunSpecs) { if (FCString::Strcmp(G.Gun, A.Gun) == 0) { Src = &G; break; } }
		const FGunPart* SrcRail = nullptr;
		for (int32 i = 0; Src && i < Src->NumParts; ++i)
		{
			const FGunPart& Q = Src->Parts[i];
			if (Q.Role == EZSGunPartRole::Handguard && (!SrcRail || Q.Max.X - Q.Min.X > SrcRail->Max.X - SrcRail->Min.X)) { SrcRail = &Q; }
		}
		if (!Dev || !SrcRail || !Rail)
		{
			continue;
		}
		const FVector D = Centre(FGunPart{ nullptr, EZSGunPartRole::Rail, Dev->Min, Dev->Max });
		const FVector SC = Centre(*SrcRail), TC = Centre(*Rail);
		const float DY = D.Y - SC.Y, DZ = D.Z - SC.Z;
		const bool bSide = FMath::Abs(DY) > FMath::Abs(DZ);
		const float SrcR = bSide ? (SrcRail->Max.Y - SrcRail->Min.Y) * 0.5f : (SrcRail->Max.Z - SrcRail->Min.Z) * 0.5f;
		const float TgtR = (Rail->Max.Y - Rail->Min.Y) * 0.5f;
		const FQuat Turn(FVector::ForwardVector, PI - FMath::Atan2(DZ, DY));   // its mounting side -> the left (-Y)
		const FVector Ps(D.X, SC.Y, SC.Z);
		const FVector Pt(D.X + (Rail->Max.X - SrcRail->Max.X), TC.Y - (TgtR - SrcR), TC.Z);
		FZSWeaponPart Part = MakeBoxPart(FName(FString::Printf(TEXT("%s_%s"), A.Id, A.Part)), Dev->Min, Dev->Max, FLinearColor(0.05f, 0.05f, 0.055f), false);
		Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_%s.SM_%s_%s"),
			A.Gun, A.Gun, A.Part, A.Gun, A.Part)));
		Part.Offset = ToWeaponSpace * FTransform(-Ps) * FTransform(Turn) * FTransform(Pt);
		Part.RequiredAttachment = A.Id;
		S.Parts.Add(Part);
		S.DevicePoints.Add(FName(A.Id), Turn.RotateVector(FVector(Dev->Max.X, D.Y, D.Z) - Ps) + Pt);
	}
	// The MP7's long (40-round) magazine replaces the short one with an extended mag fitted.
	if (const FGunDevice* LongMag = Spec->bWhole ? nullptr : FindDevice(Gun, TEXT("MP7A2_magazine_40round")))
	{
		for (FZSWeaponPart& P : S.Parts)
		{
			if (P.bIsMagazine) { P.ExcludedAttachment = TEXT("MAG_EXT"); }
		}
		FZSWeaponPart Part = MakeBoxPart(TEXT("MP7A2_magazine_40round"), LongMag->Min, LongMag->Max, FLinearColor(0.05f, 0.05f, 0.055f), true);
		Part.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(FString::Printf(TEXT("/Game/ZS_Imported/Weapons/Collection/%s/SM_%s_MP7A2_magazine_40round.SM_%s_MP7A2_magazine_40round"),
			Gun, Gun, Gun)));
		Part.Offset = ToWeaponSpace;
		Part.RequiredAttachment = TEXT("MAG_EXT");
		S.Parts.Add(Part);
	}

	// High-power scopes: the HUD draws the scope picture once aimed in (the 3D hairlines below are kept for reference, off).
	bScopeOverlay = Spec->ScopeFOV < 0.5f;
	if (false && Spec->ScopeFOV < 0.5f && Reticle)
	{
		const FVector C(Centre(*Reticle).X + 2.f, 0.f, Centre(*Reticle).Z);
		const TSoftObjectPtr<UMaterialInterface> Glow(FSoftObjectPath(TEXT("/Game/ZS_Imported/Materials/M_ZS_Reticle.M_ZS_Reticle")));
		auto Add = [&](FName Name, const TCHAR* Shape, const FVector& Scale)
		{
			FZSWeaponPart X;
			X.Name = Name;
			X.Mesh = TSoftObjectPtr<UStaticMesh>(FSoftObjectPath(Shape));
			X.Offset = FTransform(FRotator::ZeroRotator, C, Scale);
			X.MaterialOverride = Glow;
			X.ScopedVisibility = 2;
			S.Parts.Add(X);
		};
		Add(TEXT("ScopeHairH"), TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0.0001f, 0.05f, 0.0001f));
		Add(TEXT("ScopeHairV"), TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(0.0001f, 0.0001f, 0.05f));
		Add(TEXT("ScopeDot"), TEXT("/Engine/BasicShapes/Sphere.Sphere"), FVector(0.0005f));
	}

	// ---- View model from the parts (weapon space: X = barrel, Y = right, Z = up; cm) ----
	// Sight line: the optic's reticle (a dot or a scope's crosshair plane); else the top of the optic / receiver.
	if (Reticle)
	{
		S.SightPoint = FVector(Centre(*Reticle).X, 0.f, Centre(*Reticle).Z);
	}
	else if (const FGunPart* Iron = [Spec]() -> const FGunPart* { for (int32 i = 0; i < Spec->NumParts; ++i) { if (Spec->Parts[i].Role == EZSGunPartRole::Ironsight) { return &Spec->Parts[i]; } } return nullptr; }())
	{
		S.SightPoint = FVector(Iron->Min.X, 0.f, Iron->Max.Z - 0.6f);   // over the rear sight, lined up on the front post
	}
	else if (Optic)
	{
		S.SightPoint = FVector(Optic->Min.X, 0.f, Optic->Min.Z + (Optic->Max.Z - Optic->Min.Z) * 0.62f);
	}
	else if (Receiver)
	{
		S.SightPoint = FVector(Receiver->Min.X + 10.f, 0.f, Receiver->Max.Z + 2.5f);
	}
	S.ADSEyeRelief = Spec->ScopeFOV < 0.5f ? 6.f : (Spec->ScopeFOV < 0.7f ? 15.f : 17.f);   // high-power scopes right up to the eyepiece
	S.TPCheekUp = Spec->CheekUp;
	S.TPCheekFwd = Spec->CheekFwd;
	if (Spec->bWhole)
	{
		// The tapped sight view on a one-mesh gun: its sight is a solid lump (behind it the screen was all lump). A
		// reflex sight: the eye just ahead of the lump, on the reticle's line, and the HUD draws the scope. Iron sights:
		// the eye 14 cm behind the rear notch (past the 5 cm near clip) and a little over the sight line.
		const FGunPart* Iron = nullptr;
		for (int32 i = 0; i < Spec->NumParts && !Iron; ++i) { if (Spec->Parts[i].Role == EZSGunPartRole::Ironsight) { Iron = &Spec->Parts[i]; } }   // (the first: the rear sight, as SightPoint takes it)
		if (Optic && Reticle && Spec->ScopeFOV < 0.65f)
		{
			// (A magnifying scope - the captured G41: the eye just ahead of the lump, the HUD draws the glass.)
			S.SightViewEye = FVector(Optic->Max.X + 1.5f, 0.f, Centre(*Reticle).Z);
			S.bSightScope = true;
			if (bRaid && ZSScopeIsView())
			{
				// (Round 8: the marksman rifle's own scope is looked through as every other is.)
				S.bSightScope = false; S.OpticPower = 4.f; S.OpticPowerUp = 8.f; S.OpticGlassRadius = 1.9f;
				bScopeOverlay = false;
				S.OpticEyepiece = FVector(Optic->Min.X, 0.f, Centre(*Reticle).Z); S.OpticObjective = FVector(Optic->Max.X, 0.f, Centre(*Reticle).Z);
				S.SightViewEye = S.OpticEyepiece - FVector(9.f, 0.f, 0.f);
			}
		}
		else if (Optic && Reticle && CVarZSAimSightWindow.GetValueOnGameThread() != 0)
		{
			// A reflex / frame sight, looked THROUGH (the owner, 20 Dec, 15:00: "we have to be able to actually see through
			// the scopes"): the eye on the sight's own axis (the reticle's line), just past the solid lump that is its glass,
			// so the view runs down the gun - the receiver ahead of the sight, the handguard, the barrel and the support hand
			// stay in the picture - and the HUD draws the sight's housing round a clear window, the reticle in it. Nothing
			// of the gun is hidden (the old eye-ahead view hid it all, and the owner could not see his gun).
			float Fwd = FMath::Clamp(CVarZSAimWindowFwd.GetValueOnGameThread(), -8.f, 12.f), Up = 0.f;
			TArray<FString> Each;
			CVarZSAimWindowGun.GetValueOnGameThread().ParseIntoArrayWS(Each);
			for (const FString& E : Each)
			{
				FString Name, Cm;
				if (E.Split(TEXT(":"), &Name, &Cm) && Name.Equals(Gun, ESearchCase::IgnoreCase))
				{
					// "Gun:forward" or "Gun:forward,up" (or forward/up: the test steps split on commas) - cm.
					const FString Both = Cm.Replace(TEXT("/"), TEXT(","));
					FString F = Both, U;
					Both.Split(TEXT(","), &F, &U);
					Fwd += FMath::Clamp(FCString::Atof(*F), -10.f, 10.f);
					if (!U.IsEmpty()) { Up = FMath::Clamp(FCString::Atof(*U), -5.f, 5.f); }
				}
			}
			S.SightViewEye = FVector(Optic->Max.X + Fwd, 0.f, Centre(*Reticle).Z + Up);
			S.bSightWindow = true;
			S.SightWindowStyle = FCString::Stricmp(Gun, TEXT("G41")) == 0 ? 1 : 0;   // (the Gewehr 41's open frame sight; the rest mini reflex sights)
		}
		else if (Optic && Reticle)
		{
			// A reflex sight: the eye behind it and just over its top, so the sight, the receiver and the barrel stay in the
			// picture under the reticle the HUD draws (it was the eye just ahead of the lump with the whole gun hidden).
			// (20 Dec: level with the glass was tried - these sights are solid lumps, and the view was all housing. Just over
			// its top, further back: the reticle sits on the sight's top edge, the sight and the gun under it.)
			// (zs.Aim.SightWindow 0 only, since 20 Dec 15:00: the reticle floated over a sight you could not see through.)
			float GunUp = 0.f;
			TArray<FString> Each;
			CVarZSAimSightUpGun.GetValueOnGameThread().ParseIntoArrayWS(Each);
			for (const FString& E : Each)
			{
				FString Name, Cm;
				if (E.Split(TEXT(":"), &Name, &Cm) && Name.Equals(Gun, ESearchCase::IgnoreCase)) { GunUp = FMath::Clamp(FCString::Atof(*Cm), -8.f, 8.f); }
			}
			S.SightViewEye = FVector(Optic->Min.X - FMath::Clamp(CVarZSAimSightBack.GetValueOnGameThread(), 0.f, 60.f), 0.f,
				Optic->Max.Z + FMath::Clamp(CVarZSAimSightUp.GetValueOnGameThread(), -3.f, 15.f) + GunUp);
			S.bSightOver = true;
		}
		else if (Iron)
		{
			S.SightViewEye = FVector(Iron->Min.X - FMath::Clamp(CVarZSAimIronBack.GetValueOnGameThread(), 6.f, 60.f), 0.f, Iron->Max.Z + FMath::Clamp(CVarZSAimIronUp.GetValueOnGameThread(), -2.f, 10.f));   // (+0.5 put the rear sight's block over the point of aim)
			// (Round 5: the eye's height and the zero for a gun listed in zs.Aim.IronEye.)
			S.SightZeroPitch = 0.f;
			TArray<FString> Each;
			CVarZSAimIronEye.GetValueOnGameThread().ParseIntoArrayWS(Each);
			for (const FString& E : Each)
			{
				FString Name, Vals;
				if (E.Split(TEXT(":"), &Name, &Vals) && Name.Equals(Gun, ESearchCase::IgnoreCase))
				{
					const FString Both = Vals.Replace(TEXT("/"), TEXT(","));
					FString Eye = Both, Zero;
					Both.Split(TEXT(","), &Eye, &Zero);
					if (!Eye.TrimStartAndEnd().IsEmpty())
					{
						S.SightViewEye.Z = FMath::Clamp(FCString::Atof(*Eye), Iron->Min.Z - 5.f, Iron->Max.Z + 10.f);
					}
					S.SightZeroPitch = Zero.IsEmpty() ? 0.f : FMath::Clamp(FCString::Atof(*Zero), -6.f, 6.f);
				}
			}
		}
		MountOptic(S, Gun);
		// (Round 6: real iron sights on a gun that wears no scope.)
		if (S.OpticPower <= 0.f) { MountIrons(S, Gun); }
	}
	else { MountOptic(S, Gun); }   // (the SEAL raid's rifle with the variable scope)
	// Muzzle: the bore line where the suppressor mounts (exact), else the front of the barrel / receiver.
	if (Supp)
	{
		// (The attachment itself moves the muzzle 16 cm on. The raid's rifles are drawn bare: their own muzzle is the barrel's end.)
		S.MuzzlePoint = FVector(SuppPlace(Gun) && Barrel ? Barrel->Max.X : Supp->Min.X + 1.f, 0.f, Centre(*Supp).Z);
	}
	else if (const FSuppPlace* Can = SuppPlace(Gun); Can && Barrel)
	{
		S.MuzzlePoint = FVector(Barrel->Max.X - 16.f, 0.f, Can->BoreZ);   // (the attachment puts the 16 back)
	}
	else if (Brake)
	{
		S.MuzzlePoint = FVector(Brake->Max.X, 0.f, Centre(*Brake).Z);
	}
	else if (Front)
	{
		S.MuzzlePoint = FVector(Front->Max.X, 0.f, Centre(*Front).Z);
	}

	// Hands. Right: on the pistol grip (wrist just behind and above its top); grips built into the receiver come from the
	// spec. Left: under the handguard a third of the way along, or on the foregrip spot, or ahead of the magazine.
	FVector Right = Spec->RightHand;
	if (Right.IsZero())
	{
		if (Grip) { Right = FVector(Grip->Min.X - 2.f, 3.f, Grip->Max.Z - 1.5f); }
		else if (Mag) { Right = FVector(Mag->Min.X - 11.f, 3.f, Mag->Max.Z - 2.f); }
	}
	FVector Left(10.f, -4.5f, 0.f);
	if (Handguard && Handguard->Max.X - Handguard->Min.X > 12.f)
	{
		Left = FVector(Handguard->Min.X + (Handguard->Max.X - Handguard->Min.X) * 0.3f, -4.5f, Handguard->Min.Z - 1.5f);
	}
	else if (VGrip)
	{
		Left = FVector(Centre(*VGrip).X, -4.5f, VGrip->Max.Z - 1.f);
	}
	else if (Mag && Receiver)
	{
		Left = FVector(Mag->Max.X + (Receiver->Max.X - Mag->Max.X) * 0.4f, -4.5f, (Barrel ? Barrel->Min.Z : Receiver->Min.Z + 4.f) - 1.f);
	}
	bLeftHoldFromSpec = !Spec->LeftHand.IsZero();
	if (bLeftHoldFromSpec)
	{
		Left = Spec->LeftHand;   // (a forend moulded into the receiver, or a bullpup's; the 1947 guns' real holds)
		// (Further along the handguard on the long guns: the owner's reference pictures, 20 Dec - the support hand well out on
		// the handguard, the left arm long, its elbow down under the gun. zs.Grip.SupportFwd, read when the gun is made.)
		TArray<FString> Each;
		CVarZSGripSupportFwd.GetValueOnGameThread().ParseIntoArrayWS(Each);
		for (const FString& E : Each)
		{
			FString Name, Cm;
			if (E.Split(TEXT(":"), &Name, &Cm) && Name.Equals(Gun, ESearchCase::IgnoreCase))
			{
				// "Name:forward" or "Name:forward,up" (or forward/up: the test steps split on commas) - cm; up below 0 takes the hand down.
				const FString Both = Cm.Replace(TEXT("/"), TEXT(","));
				FString Fwd = Both, Up;
				Both.Split(TEXT(","), &Fwd, &Up);
				Left.X += FMath::Clamp(FCString::Atof(*Fwd), -20.f, 30.f);
				if (!Up.IsEmpty()) { Left.Z += FMath::Clamp(FCString::Atof(*Up), -15.f, 10.f); }
			}
		}
	}
	// At the hip the gun sits where the RD-704 does, measured at the shooting hand: its grip hand is at (21, 13.5, -21)
	// from the camera (the guns' sights sit at very different places along them, so the hand is the steady reference).
	S.HipOffset = Right.IsZero() ? FVector(27.5f, 10.f, -8.2f) - S.SightPoint : FVector(21.f, 13.5f, -21.f) - Right;
	// ...but the sight always ends up in the same band on screen (compact SMGs carry it low over the grip).
	S.HipOffset.Z = FMath::Clamp(S.HipOffset.Z, -5.5f - S.SightPoint.Z, -3.5f - S.SightPoint.Z);
	S.HipOffset.X = FMath::Max(S.HipOffset.X, 34.f - S.SightPoint.X);   // compact guns: not right under the chin
	S.RightHand.Location = Right;
	// Grip frames as the animated M4's own rig holds it (they read right on the third-person survivor).
	S.RightHand.FingerDirection = FVector(1.f, 0.07f, 0.08f);
	S.RightHand.PalmNormal = FVector(0.07f, -0.99f, -0.08f);
	S.RightHand.FingerCurl = 62.f;
	S.RightHand.IndexCurl = 28.f;
	S.RightHand.ThumbCurl = 22.f;
	S.RightHand.ElbowHint = FVector(-20.f, 25.f, -40.f);
	// Third person: the parts the hands close round - the pistol grip, and the handguard (or the barrel housing a gun
	// without one has). Guns without them get bars of the usual size at the wrists above (AZSWeaponBase::FillMissingGripBars).
	GripBar = Grip ? FZSGripBar::Grip(Grip->Min, Grip->Max) : FZSGripBar();
	// (Round 5, zs.Hold.PerGun: this gun's row of the per-gun hold table, the stock wrist it gives where the grip box above
	// is not the part really held - the Gewehr 41s' sat on the trigger guard - and the finger poses made for it in Blender.)
	bTrueBars = FCString::Strncmp(Gun, TEXT("SF"), 2) == 0;
	bTriggerAt = FindTrigger(Gun, TriggerAt);
	GunHold = FindGunHold(Gun);   // (the finger poses are loaded in AZSWeaponBase::BeginPlay: this runs in constructors)
	WristBar5 = FZSGripBar();
	if (GunHold && (GunHold->Wrist[0] != 0.f || GunHold->Wrist[2] != 0.f))
	{
		WristBar5.From = FVector(GunHold->Wrist[0], 0.f, GunHold->Wrist[1]);
		WristBar5.To = FVector(GunHold->Wrist[2], 0.f, GunHold->Wrist[3]);
		WristBar5.HalfWidth = 1.6f;
		WristBar5.HalfDepth = 2.3f;
	}
	const FGunPart* Fore = (Handguard && Handguard->Max.X - Handguard->Min.X > 12.f) ? Handguard
		: ((Barrel && Barrel->Max.X - Barrel->Min.X > 12.f && Barrel->Max.Z - Barrel->Min.Z > 3.5f) ? Barrel : nullptr);
	GuardBar = Fore ? FZSGripBar::Guard(Fore->Min, Fore->Max) : FZSGripBar();
	// (A gun held by an upright part of its own - the MP40 by its magazine housing - has it as a "~Housing": the
	// support hand closes round it as round a vertical grip, with nothing to fit.)
	const FGunPart* Housing = nullptr;
	for (const FUsePart& U : Use)
	{
		Housing = FCString::Strcmp(U.P.Name, TEXT("~Housing")) == 0 ? &U.P : Housing;
	}
	ForeGripBar = VGrip ? FZSGripBar::Upright(VGrip->Min, VGrip->Max) : Housing ? FZSGripBar::Upright(Housing->Min, Housing->Max) : FZSGripBar();
	bForeGripFixed = !VGrip && Housing;
	S.LeftHand.Location = Left;
	S.LeftHand.FingerDirection = FVector(0.99f, 0.03f, -0.13f);
	S.LeftHand.PalmNormal = FVector(0.05f, 0.84f, 0.54f);
	S.LeftHand.FingerCurl = 62.f;
	S.LeftHand.IndexCurl = 58.f;
	S.LeftHand.ThumbCurl = 22.f;
	S.LeftHand.ElbowHint = FVector(-20.f, -20.f, -45.f);
}

#include "ZSSealGunFit.inl"
