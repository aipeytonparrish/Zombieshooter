#pragma once

#include "CoreMinimal.h"

/**
 * Controller-first list menus (bunker stations, pause menu). A page is a title plus selectable items; selecting
 * an item runs its callback (which may push another page). The player controller owns the page stack and the input;
 * AZSHUD draws the top page. Replaced by CommonUI screens in the UI art pass (Milestone 14) without changing callers.
 */
struct FZSMenuItem
{
	FText Label;
	/** Right-aligned value, e.g. a price or "EQUIPPED". */
	FText Value;
	/** Shown in the detail panel while the item is highlighted. */
	FText Detail;
	bool bEnabled = true;
	/** Not open to him yet: shown darker, and it can still be looked at (a press says when it opens). */
	bool bLocked = false;
	TFunction<void()> OnSelect;
	/** Called when the highlight lands on this row (the gunsmith tries the attachment / camo on the gun). */
	TFunction<void()> OnFocus;
	/** A setting: left and right on its row change it (-1 less, 1 more), as well as a press. */
	TFunction<void(int32)> OnTurn;
	/** Optional picture (texture object path): a map's thumbnail in the detail panel, or the item's picture on a grid
	 *  page's tile (UI/ZSIcons.h). Several paths split by '|' are tried in order (a fallback when a picture is missing). */
	FString Image;
	/** The picture fills its tile (a camouflage cloth). */
	bool bFillImage = false;
	/** 1947 (the Bionic 47 look): a small icon (texture object path) at the right end of the row's plate. */
	FString Icon;
	/** Grid pages: a small badge in the tile's corner (EQUIPPED, DEAL, NEW...). */
	FText Tag;
	/** A thin rule and a gap above this row (sets apart OPTIONS / QUIT on the main menu). */
	bool bGapBefore = false;
	/** Gunsmith bars in the detail card: 0..1, with the value before this choice (Base >= 0) to show what it gains
	 *  (green) or costs (red). */
	struct FStat
	{
		FString Label;
		float Value = 0.f;
		float Base = -1.f;
	};
	TArray<FStat> Stats;
	/** A colour stripe at the row's left edge and on its value (a gun's rarity); transparent = none. */
	FLinearColor Accent = FLinearColor::Transparent;
	/** Grid pages: a colour chip as the tile's picture (a glove tint) when it has no Image; transparent = none. */
	FLinearColor Swatch = FLinearColor::Transparent;
	/** Where it is on the theatre map (latitude, longitude; zero = not on the map). */
	FVector2D MapAt = FVector2D::ZeroVector;
	/** 1947's war map: the territory this row is about (ZSWar::Territories id). */
	FName MapId;
	/** 1947 gunsmith (FZSMenuPage::bGunBench): a callout round the gun on the bench - 1 above it, 2 below it (0 = an
	 *  ordinary row) - drawn as a box with a line to GunPoint, a place on the gun in its own weapon space (cm). */
	int32 Callout = 0;
	FVector GunPoint = FVector::ZeroVector;

	FZSMenuItem() = default;
	FZSMenuItem(const FText& InLabel, TFunction<void()> InSelect, const FText& InValue = FText::GetEmpty(), const FText& InDetail = FText::GetEmpty(), bool bInEnabled = true)
		: Label(InLabel), Value(InValue), Detail(InDetail), bEnabled(bInEnabled), OnSelect(MoveTemp(InSelect)) {}
};

struct FZSMenuPage
{
	FText Title;
	FText Subtitle;
	TArray<FZSMenuItem> Items;
	int32 Index = 0;
	/** Rebuilds Items (e.g. after buying something). Called when the page is pushed and after every selection. */
	TFunction<void(FZSMenuPage&)> Refresh;
	/** True for the pause menu (the game is paused while it's open). */
	bool bPausesGame = false;
	/** No detail panel (e.g. the locker, where the preview is on the right). */
	bool bHideDetail = false;
	/** Draw the theatre map (Southwest Asia) under the list, with the items' MapAt markers. */
	bool bTheatreMap = false;
	/** The SEAL game's briefing (with bTheatreMap): the picture from above, its middle (X north, Y east, cm) and how much ground it
	 *  covers, the plan's numbered points in order, and the line under it. */
	struct FMark { FVector2D At; FString Name; };
	FString MapImage, MapNote;
	FVector2D MapMid = FVector2D::ZeroVector;
	double MapSpan = 1.0;
	TArray<FMark> MapMarks;
	/** What the confirm key says at the foot of the page (none: SELECT). */
	FString ConfirmWord;
	/** 1947: the war map of Western Europe fills the right of the screen (every territory, who holds it, how strong),
	 *  with the highlighted row's territory marked and its detail in the map's own card. */
	bool bWarMap = false;
	/** Called when the page leaves the stack (back or close-all). */
	TFunction<void()> OnClosed;
	/** The front-end's main menu: always at the bottom of the stack; Back and Pause never close it (only deploying or
	 *  quitting leaves it). Drawn in its own layout (logo, survivor card, field report). */
	bool bRoot = false;
	/** A gunsmith page with the gun on the bench: the detail card moves to the right column so the gun has the middle. */
	bool bShowcase = false;
	/** The survivor page: the look input (right stick / mouse) turns the survivor round. */
	/** ...and what turns is the gun on the bench. */
	bool bGunPage = false;
	bool bTurnSurvivor = false;
	/** > 0: a collection page - the items are picture tiles, this many to a row (left / right move along a row, up /
	 *  down between rows), with everything about the highlighted one on the left. Back is B / Esc (no BACK tile). */
	int32 GridCols = 0;
	/** The tiles' picture shape, width / height: 2 for guns and camos, 1 for gear, charms and parts. */
	float TileAspect = 2.f;
	/** The tiles take the whole width of the screen (the missions, each with its picture). */
	bool bWide = false;
	/** 1947 gunsmith: the gun big in the middle of the screen in its studio, its parts called out round it (the items
	 *  with a Callout; left / right move between them too), its level and bars bottom left, the chosen part's words
	 *  bottom right. Set with bShowcase (the right stick / mouse turns the gun). */
	bool bGunBench = false;
};
