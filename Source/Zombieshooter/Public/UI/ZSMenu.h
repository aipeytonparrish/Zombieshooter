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
	TFunction<void()> OnSelect;
	/** Called when the highlight lands on this row (the gunsmith tries the attachment / camo on the gun). */
	TFunction<void()> OnFocus;
	/** Optional picture for the detail panel (texture object path), e.g. a map's thumbnail. */
	FString Image;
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
	/** Called when the page leaves the stack (back or close-all). */
	TFunction<void()> OnClosed;
	/** The front-end's main menu: always at the bottom of the stack; Back and Pause never close it (only deploying or
	 *  quitting leaves it). Drawn in its own layout (logo, survivor card, field report). */
	bool bRoot = false;
	/** A gunsmith page with the gun on the bench: the detail card moves to the right column so the gun has the middle. */
	bool bShowcase = false;
	/** The survivor page: the look input (right stick / mouse) turns the survivor round. */
	bool bTurnSurvivor = false;
};
