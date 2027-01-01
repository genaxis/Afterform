#include "UI/HUD_AF.h"
#include "Data/GameData_AF.h"
#include "Data/RouteData_AF.h"

#include "AbilitySystem/Abilities/AbilityRanged_AF.h"
#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Camera/PlayerCameraManager.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "Engine/Canvas.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "Engine/Texture2D.h"
#include "EngineUtils.h"
#include "GameFramework/GameStateBase.h"
#include "GeneralProjectSettings.h"
#include "GameplayEffect.h"
#include "World/AbyssGenerator_AF.h"
#include "World/AbyssPortal_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "World/DimensionGoal_AF.h"
#include "World/RewardShard_AF.h"
#include "World/HeroSwitchPoint_AF.h"
#include "World/HubLabel_AF.h"
#include "World/Obelisk_AF.h"
#include "World/PingMarker_AF.h"
#include "World/SoulShell_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "DrawDebugHelpers.h"
#include "UI/AbilityTexts_AF.h"
#include "Input/PadInput_AF.h"
#include "UI/ControlsReference_AF.h"
#include "UI/StatusCatalog_AF.h"
#include "World/TelegraphActor_AF.h"
#include "World/TerraceField_AF.h"

#define LOCTEXT_NAMESPACE "AfterformHUD"

namespace HudText_AF
{
	/** A whole number without group separators: the pixel font has no narrow space, which some languages put between thousands. */
	static FText Num(int32 Value)
	{
		static const FNumberFormattingOptions NoGrouping = FNumberFormattingOptions::DefaultNoGrouping();
		return FText::AsNumber(Value, &NoGrouping);
	}

	/** A key cap in the player's language. Inside the game keys keep their English names: hints are matched by them. */
	static FString KeyCap(const FString& Keys)
	{
		static const TCHAR* const Words[] = { TEXT("LMB"), TEXT("RMB"), TEXT("MMB"), TEXT("HOLD"), TEXT("Hold"), TEXT("Space"), TEXT("Mouse"),
			TEXT("Left"), TEXT("Right"), TEXT("stick"), TEXT("D-pad"), TEXT("up"), TEXT("Menu"), TEXT("View"), TEXT("D-up"), TEXT("D-down"),
			TEXT("D-left"), TEXT("D-right") };
		const FText Caps[] = { LOCTEXT("CapLMB", "LMB"), LOCTEXT("CapRMB", "RMB"), LOCTEXT("CapMMB", "MMB"), LOCTEXT("CapHOLD", "HOLD"), LOCTEXT("CapHold", "Hold"),
			LOCTEXT("CapSpace", "Space"), LOCTEXT("CapMouse", "Mouse"), LOCTEXT("CapLeft", "Left"), LOCTEXT("CapRight", "Right"), LOCTEXT("CapStick", "stick"),
			LOCTEXT("CapDPad", "D-pad"), LOCTEXT("CapUp", "up"), LOCTEXT("CapMenu", "Menu"), LOCTEXT("CapView", "View"), LOCTEXT("CapDUp", "D-up"),
			LOCTEXT("CapDDown", "D-down"), LOCTEXT("CapDLeft", "D-left"), LOCTEXT("CapDRight", "D-right") };
		// Left Ctrl / Alt / Shift are one name ("Левый Ctrl"), not the arrow key Left followed by a key.
		FString Phrase = Keys;
		Phrase.ReplaceInline(TEXT("Left Ctrl"), *LOCTEXT("CapLeftCtrl", "Left Ctrl").ToString().Replace(TEXT(" "), TEXT("\u00A0")), ESearchCase::CaseSensitive);
		Phrase.ReplaceInline(TEXT("Left Alt"), *LOCTEXT("CapLeftAlt", "Left Alt").ToString().Replace(TEXT(" "), TEXT("\u00A0")), ESearchCase::CaseSensitive);
		Phrase.ReplaceInline(TEXT("Left Shift"), *LOCTEXT("CapLeftShift", "Left Shift").ToString().Replace(TEXT(" "), TEXT("\u00A0")), ESearchCase::CaseSensitive);
		TArray<FString> Parts;
		Phrase.ParseIntoArray(Parts, TEXT(" "));
		for (FString& Part : Parts)
		{
			for (int32 Index = 0; Index < (int32)UE_ARRAY_COUNT(Words); ++Index)
			{
				if (Part == Words[Index])
				{
					Part = Caps[Index].ToString();
					break;
				}
			}
		}
		return FString::Join(Parts, TEXT(" ")).Replace(TEXT("\u00A0"), TEXT(" "));
	}

	/**
	 * Marked words of a description (item 4 of 2026-11-02): <k>key term</>, <d>damage</>, <p>protection or healing</>,
	 * <c>control</>, <n>number or time</>. A mark may span several words; the text without marks is what gets measured.
	 */
	static FString StripRich(const FString& Text)
	{
		FString Plain;
		Plain.Reserve(Text.Len());
		for (int32 Index = 0; Index < Text.Len(); ++Index)
		{
			if (Text[Index] == TEXT('<'))
			{
				const int32 Close = Text.Find(TEXT(">"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Index);
				if (Close != INDEX_NONE && Close - Index <= 2)
				{
					Index = Close;
					continue;
				}
			}
			Plain.AppendChar(Text[Index]);
		}
		return Plain;
	}

	/** The color of a mark letter (k, d, p, c, n); anything else is the plain text color. */
	static FLinearColor MarkColor(TCHAR Mark, const FLinearColor& Plain)
	{
		switch (Mark)
		{
		case TEXT('k'): return FLinearColor(0.95f, 0.72f, 0.28f);
		case TEXT('d'): return FLinearColor(1.0f, 0.38f, 0.24f);
		case TEXT('p'): return FLinearColor(0.42f, 0.92f, 0.56f);
		case TEXT('c'): return FLinearColor(0.74f, 0.52f, 1.0f);
		case TEXT('n'): return FLinearColor(0.5f, 0.92f, 0.95f);
		default: return Plain;
		}
	}

	/** The key under an ability slot: the slot is narrow, so the hold of the attack key has its own short word. */
	static FString SlotCap(const FString& Keys)
	{
		return Keys == TEXT("HOLD") ? LOCTEXT("SlotHold", "HOLD").ToString() : KeyCap(Keys);
	}
}

namespace HUDStyle_AF
{
	static const FLinearColor Ink(0.012f, 0.01f, 0.018f, 1.0f);
	static const FLinearColor PanelFill(0.035f, 0.03f, 0.05f, 0.8f);
	static const FLinearColor PanelBorder(0.34f, 0.3f, 0.42f);
	static const FLinearColor SlotBorder(0.62f, 0.58f, 0.72f);
	static const FLinearColor Trough(0.08f, 0.06f, 0.09f, 0.95f);
	static const FLinearColor Gold(0.95f, 0.72f, 0.28f);
	static const FLinearColor Text(0.93f, 0.9f, 0.84f);
	static const FLinearColor Dim(0.45f, 0.43f, 0.5f);
	static const FLinearColor Health(0.78f, 0.08f, 0.1f);
	static const FLinearColor HealthGhost(1.0f, 0.86f, 0.7f, 0.95f);
	static const FLinearColor Posture(0.95f, 0.78f, 0.22f);
	static const FLinearColor Soul(0.42f, 0.95f, 0.9f);
	static const FLinearColor Danger(1.0f, 0.26f, 0.14f);
	static const FLinearColor Mark(0.36f, 0.9f, 0.52f);
	static const FLinearColor Weak(0.66f, 0.42f, 0.9f);

	/** One ability slot: which input it shows and the key printed under it. */
	struct FSlot
	{
		FGameplayTag InputTag;
		const TCHAR* KeyLabel;

		/** Extra gap before this slot (separates basic attacks, core abilities and the special). */
		int32 GapBefore;
	};

	/**
	 * The font atlas (GLYPH:STATE Micro with the game's Russian letters, Utilities/MakeUIArt.py): the size of a cell, the
	 * row of the cell where capitals start, the gap between letters and the width of a space, all in texels.
	 * One pixel of the font is two texels, so at text scale 1 a letter's stroke is as thick as a frame's line.
	 */
	static constexpr int32 CellWidth = 18;
	static constexpr int32 CellHeight = 22;
	static constexpr int32 CapTop = 6;
	static constexpr int32 LetterSpacing = 2;
	static constexpr int32 SpaceWidth = 6;

	/** Same color with alpha multiplied. */
	static FLinearColor Faded(const FLinearColor& Color, float Alpha)
	{
		return FLinearColor(Color.R, Color.G, Color.B, Color.A * Alpha);
	}

	/** Same color darkened, alpha kept. */
	static FLinearColor Shaded(const FLinearColor& Color, float Amount)
	{
		return FLinearColor(Color.R * Amount, Color.G * Amount, Color.B * Amount, Color.A);
	}

	/** Look of a negative effect in the HUD (GDD 21.6: unique icon, color category, tier). */
	struct FEffectLook
	{
		const TCHAR* Icon;
		const TCHAR* Name;
		FLinearColor Color;
	};

	static FEffectLook GetEffectLook(EStatusEffect_AF Effect)
	{
		switch (Effect)
		{
		case EStatusEffect_AF::Burning:
			return { TEXT("Burn"), TEXT("BURNING"), FLinearColor(1.0f, 0.42f, 0.08f) };
		case EStatusEffect_AF::Poison:
			return { TEXT("Poison"), TEXT("POISON"), FLinearColor(0.35f, 0.95f, 0.3f) };
		case EStatusEffect_AF::Bleeding:
			return { TEXT("Blood"), TEXT("BLEEDING"), FLinearColor(0.85f, 0.12f, 0.14f) };
		case EStatusEffect_AF::Shock:
			return { TEXT("Shock"), TEXT("SHOCK"), FLinearColor(1.0f, 0.9f, 0.35f) };
		case EStatusEffect_AF::Distortion:
			return { TEXT("Distortion"), TEXT("DISTORTION"), FLinearColor(0.72f, 0.5f, 1.0f) };
		default:
			return { TEXT("Curse"), TEXT("WEAKENED"), FLinearColor(0.68f, 0.45f, 0.95f) };
		}
	}

	/** Roman numeral of a tier (the GDD names tiers I, II, III). */
	static const TCHAR* TierNumeral(int32 Tier)
	{
		return Tier >= 3 ? TEXT("III") : Tier == 2 ? TEXT("II") : Tier == 1 ? TEXT("I") : TEXT("");
	}
}

void AHUD_AF::BeginPlay()
{
	Super::BeginPlay();
	LoadArt();
}

void AHUD_AF::LoadArt()
{
	FontTexture = LoadObject<UTexture2D>(nullptr, TEXT("/Game/Afterform/UI/T_PixelFont.T_PixelFont"));

	static const TCHAR* IconNames[] = {
		TEXT("SwordLight"), TEXT("SwordHeavy"), TEXT("Shield"), TEXT("Dodge"), TEXT("Roll"), TEXT("Arrow"), TEXT("BowDraw"),
		TEXT("Eye"), TEXT("Kick"), TEXT("Lock"), TEXT("Ultimate"), TEXT("Ping"), TEXT("PingEnemy"), TEXT("Soul"), TEXT("Stun"),
		TEXT("Mark"), TEXT("Run"), TEXT("Walk"), TEXT("Weak"), TEXT("Protect"), TEXT("Heart"), TEXT("Burn"), TEXT("Poison"), TEXT("Curse"), TEXT("Blood"),
		TEXT("Shock"), TEXT("Signal"), TEXT("Distortion"),
		TEXT("Anvil"), TEXT("Bridge"), TEXT("Sunder"), TEXT("ChainZone"), TEXT("Ebb"), TEXT("Dexo"), TEXT("Snare"), TEXT("Constellation"),
	};
	for (const TCHAR* Name : IconNames)
	{
		const FString Path = FString::Printf(TEXT("/Game/Afterform/UI/Icons/T_Icon_%s.T_Icon_%s"), Name, Name);
		if (UTexture2D* Texture = LoadObject<UTexture2D>(nullptr, *Path))
		{
			Icons.Add(Name, Texture);
		}
	}

	// Glyph table generated by Utilities/MakeUIArt.py: character, cell column, cell row, first lit column, lit width.
	struct FGlyphEntry
	{
		int32 Code;
		int32 Column;
		int32 Row;
		int32 Left;
		int32 Width;
	};
	static const FGlyphEntry Entries[] = {
#include "PixelFontGlyphs_AF.inl"
	};

	Glyphs.Reset();
	for (const FGlyphEntry& Entry : Entries)
	{
		FPixelGlyph_AF Glyph;
		Glyph.AtlasX = 1 + Entry.Column * (HUDStyle_AF::CellWidth + 1) + Entry.Left;
		Glyph.AtlasY = 1 + Entry.Row * (HUDStyle_AF::CellHeight + 1);
		Glyph.Width = Entry.Width;
		Glyphs.Add(static_cast<TCHAR>(Entry.Code), Glyph);
	}
}

namespace HUDScaleSettings_AF
{
	/** GDD 21.18: HUD scale. 0 = picked from the screen height, 1..4 = fixed (1 = smallest). */
	static TAutoConsoleVariable<int32> CVarHudScale(TEXT("Afterform.HUDScale"), 0,
		TEXT("HUD size (GDD 21.18): 0 = by screen height, 1..4 = fixed (1 = smallest)."));
}

void AHUD_AF::UpdateScale()
{
	// One grid for text and frames: a pixel of the font is two texels of its atlas, so a UI pixel is always two texels
	// (a letter's stroke is exactly as thick as a frame's line - no thin text in chunky frames).
	// By screen height: 1x text up to ~1270 px (720p, 1080p), 2x at 1440p, 3x at 4K.
	const int32 Fixed = HUDScaleSettings_AF::CVarHudScale.GetValueOnGameThread();
	TextScale = Fixed > 0 ? FMath::Clamp(Fixed, 1, 4) : FMath::Max(1, FMath::RoundToInt(Canvas->ClipY / 850.0f));
	Unit = 2 * TextScale;
}

float AHUD_AF::Snap(float Value) const
{
	return FMath::FloorToFloat(Value / Unit) * Unit;
}

void AHUD_AF::DrawHUD()
{
	Super::DrawHUD();
	if (!Canvas)
	{
		return;
	}
	if (Glyphs.IsEmpty())
	{
		LoadArt();
	}
	UpdateScale();
	DrawOpacity = 1.0f;
	PendingTooltip = FHudTooltip_AF();
	StatusTileRects.Reset();
	FBox2D PortalCard(ForceInit);

	// Under the main menu the world is a backdrop: no hero interface.
	const APlayerController_AF* MenuOwner = Cast<APlayerController_AF>(GetOwningPlayerController());
	const bool bTitle = MenuOwner && MenuOwner->GetMenu().IsOpen() && !MenuOwner->GetMenu().IsInGame();
	const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(GetOwningPawn());
	if (Hero && !bTitle)
	{
		DrawScreenEdges(Hero);
		// An Editor of Names cut out the markers (State.Redacted): no plates, compass or target marks for a while.
		const bool bRedacted = Hero->HasGameplayTag(GameplayTags_AF::StateRedacted);
		if (!bRedacted)
		{
			DrawWorldMarkers(Hero);
		}
		DrawHeroCard(Hero);
		PortalCard = DrawPortalCard(Hero);
		DrawGoalPanel();
		DrawOfferCard(Hero);
		DrawTreeCard(Hero);
		DrawOffscreenThreats(Hero);
		DrawDamageNumbers();
		DrawWorldPings(Hero);
		DrawPortalMarks(Hero);
		DrawCrosshair(Hero);
		DrawStamina(Hero);
		if (!bRedacted)
		{
			DrawCompass(Hero);
		}
		DrawBossBar(Hero);
		if (Hero->IsInSoulForm())
		{
			DrawSoulBlock(Hero);
		}
		else
		{
			DrawHeroBlock(Hero);
			DrawAbilityBar(Hero);
		}
		DrawAllies(Hero);
		DrawChat();
		DrawControlsHint(Hero);
	}

	DrawCenterMessage(PortalCard);
	// What the cursor points at (Left Alt), above everything but the menus.
	DrawTooltip();
	LastTooltip = PendingTooltip;
#if !UE_BUILD_SHIPPING
	// Development keys belong to the game itself: under a menu they are neither shown nor working.
	if (!MenuOwner || !MenuOwner->GetMenu().IsOpen())
	{
		DrawCollisionOverlay();
		DrawDebugPanel();
	}
#endif
	DrawMenu();
	DrawBuildLabel();
	// The controls reference covers everything else while it is open.
	DrawControlsReference(Hero);
}

void AHUD_AF::DrawOffscreenThreats(const AHeroCharacter_AF* Hero)
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !PlayerController->PlayerCameraManager)
	{
		return;
	}
	// GDD 4.2: awareness of threats around the player. A real warning near the hero that the camera does not show gets
	// a red marker at the screen edge, toward it; it pulses faster as the strike comes.
	const FVector CameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
	const FRotator CameraRotation = PlayerController->PlayerCameraManager->GetCameraRotation();
	const float U = Unit;
	const float Margin = 26.0f * U;
	const FVector2D ScreenCenter(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	for (TActorIterator<ATelegraphActor_AF> It(GetWorld()); It; ++It)
	{
		const ATelegraphActor_AF* Telegraph = *It;
		if (Telegraph->IsHidden() || Telegraph->GetStyle() != ETelegraphStyle_AF::Danger)
		{
			continue;
		}
		const FVector Center = Telegraph->GetAreaCenter();
		if (FVector::Dist2D(Center, Hero->GetActorLocation()) > ThreatMarkerDistance)
		{
			continue;
		}
		const FVector Screen = Project(Center);
		const bool bOnScreen = Screen.Z > 0.0f && Screen.X > Margin && Screen.X < Canvas->ClipX - Margin && Screen.Y > Margin && Screen.Y < Canvas->ClipY - Margin;
		if (bOnScreen)
		{
			continue;
		}
		// The direction in the camera's own space: right is +X on screen, up is -Y (works for points behind it too).
		const FVector Local = CameraRotation.UnrotateVector(Center - CameraLocation);
		FVector2D Direction(Local.Y, -Local.Z);
		if (Direction.IsNearlyZero())
		{
			Direction = FVector2D(0.0f, 1.0f);
		}
		Direction.Normalize();
		const float HalfWidth = ScreenCenter.X - Margin;
		const float HalfHeight = ScreenCenter.Y - Margin;
		const float Reach = FMath::Min(Direction.X != 0.0f ? HalfWidth / FMath::Abs(Direction.X) : TNumericLimits<float>::Max(),
			Direction.Y != 0.0f ? HalfHeight / FMath::Abs(Direction.Y) : TNumericLimits<float>::Max());
		const FVector2D Edge = ScreenCenter + Direction * Reach;
		const float Speed = 4.0f + 10.0f * Telegraph->GetFillAlpha();
		const bool bBright = FMath::Fmod(GetWorld()->GetTimeSeconds() * Speed, 1.0f) < 0.6f;
		const FLinearColor Color = bBright ? HUDStyle_AF::Danger : HUDStyle_AF::Shaded(HUDStyle_AF::Danger, 0.55f);
		DrawDiamond(Snap(Edge.X), Snap(Edge.Y), 6, Color);
		DrawPixelText(TEXT("!"), Snap(Edge.X), Snap(Edge.Y - 7.0f * TextScale), HUDStyle_AF::Text, TextScale, ETextAlign::Center);
	}
}

void AHUD_AF::DrawDamageNumbers()
{
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	if (!PlayerController)
	{
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	for (const APlayerController_AF::FDamageNumber_AF& Number : PlayerController->GetDamageNumbers())
	{
		const float Age = Now - Number.Time;
		if (Age < 0.0f || Age > APlayerController_AF::DamageNumberLifetime)
		{
			continue;
		}
		// It pops up beside the blow (never over the enemy's middle), rises (slower and slower) and fades in its last third.
		// Hits added to it restart its life, so a combo keeps one growing number in place.
		const float Rise = FMath::Min(Now - Number.StartTime, 1.2f);
		const FVector Screen = Project(Number.Location + FVector(0.0f, 0.0f, 120.0f + 300.0f * Rise - 90.0f * Rise * Rise));
		if (Screen.Z <= 0.0f)
		{
			continue;
		}
		const float Life = Age / APlayerController_AF::DamageNumberLifetime;
		DrawOpacity = Life < 0.66f ? 1.0f : FMath::Clamp((1.0f - Life) / 0.34f, 0.0f, 1.0f);
		// Weak point: aquamarine with "!"; a broken guard: gold; big totals are drawn twice as large; a fresh hit pops a size up.
		const FLinearColor Color = Number.bWeakPoint ? HUDStyle_AF::Mark : Number.bBrokeGuard ? HUDStyle_AF::Gold : HUDStyle_AF::Text;
		const FString Text = FString::Printf(TEXT("%d%s"), FMath::RoundToInt(Number.Damage), Number.bWeakPoint ? TEXT("!") : TEXT(""));
		const int32 Scale = (Number.Damage >= 22.0f || Number.bBrokeGuard ? TextScale * 2 : TextScale) + (Age < 0.1f ? TextScale : 0);
		DrawPixelText(Text, Snap(Screen.X + Number.Side * Unit * 0.5f), Snap(Screen.Y), Color, Scale, ETextAlign::Center);
	}
	DrawOpacity = 1.0f;
}

TArray<FString> AHUD_AF::WrapPixelText(const FString& Text, float MaxWidth, int32 Scale) const
{
	// Word by word: a line takes words while they fit; a single word wider than the line gets a line of its own.
	TArray<FString> Lines;
	TArray<FString> Words;
	Text.ParseIntoArray(Words, TEXT(" "), true);
	FString Line;
	for (const FString& Word : Words)
	{
		const FString Candidate = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
		if (!Line.IsEmpty() && MeasurePixelText(HudText_AF::StripRich(Candidate), Scale) > MaxWidth)
		{
			Lines.Add(Line);
			Line = Word;
		}
		else
		{
			Line = Candidate;
		}
	}
	if (!Line.IsEmpty() || Lines.Num() == 0)
	{
		Lines.Add(Line);
	}
	return Lines;
}

void AHUD_AF::DrawControlsReference(const AHeroCharacter_AF* Hero)
{
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	if (!PlayerController || !PlayerController->IsControlsOpen())
	{
		return;
	}
	const TArray<FControlsPage_AF> Pages = ControlsReference_AF::BuildPages(Hero);
	if (Pages.Num() == 0)
	{
		return;
	}
	const int32 PageIndex = FMath::Clamp(PlayerController->GetControlsPage(), 0, Pages.Num() - 1);
	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float RowGap = 5.0f * U;
	const float IconSize = 16.0f * TextScale;
	const float Margin = 8.0f * U;

	// The world dims behind the reference: it is a menu, not a HUD element.
	DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.5f), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);

	// One window for every page: the same size and place whatever page is shown (nothing jumps when turning pages).
	// The key column is as wide as the widest key cap of all pages; long descriptions wrap onto more lines.
	float KeyColumn = 0.0f;
	for (const FControlsPage_AF& Each : Pages)
	{
		for (const FControlsRow_AF& Row : Each.Rows)
		{
			KeyColumn = FMath::Max(KeyColumn, MeasurePixelText(HudText_AF::KeyCap(Row.Keys), TextScale));
		}
	}
	const float KeyWidth = Snap(KeyColumn + 10.0f * U);
	const float Width = Snap(FMath::Clamp(Canvas->ClipX * 0.72f, FMath::Min(420.0f * U, Canvas->ClipX - 16.0f * U), Canvas->ClipX - 16.0f * U));
	// Inside a column: key cap, a gap, the icon, a gap, then the description.
	const float ActionOffset = KeyWidth + 6.0f * U + IconSize + 4.0f * U;

	// The frame around the rows (title, tabs, footer) is the same for every page.
	// The footer hints go on one line separated by "|"; a hint that does not fit starts a new line.
	const TArray<FString> FooterParts = { LOCTEXT("LeftRightOrADPages", "Left / Right or A / D: pages").ToString(), LOCTEXT("15APage", "1-5: a page").ToString(), LOCTEXT("F2EscClose", "F2 / Esc: close").ToString() };
	TArray<FString> FooterLines;
	for (const FString& Part : FooterParts)
	{
		const FString Joined = FooterLines.IsEmpty() ? Part : FooterLines.Last() + TEXT("   |   ") + Part;
		if (!FooterLines.IsEmpty() && MeasurePixelText(Joined, TextScale) <= Width - 2.0f * Margin)
		{
			FooterLines.Last() = Joined;
		}
		else
		{
			FooterLines.Add(Part);
		}
	}
	const float Chrome = Margin + LineHeight + 8.0f * U + LineHeight + 10.0f * U + 6.0f * U + FooterLines.Num() * LineHeight + Margin;
	const float Available = FMath::Max(Canvas->ClipY - 8.0f * U - Chrome, LineHeight * 4.0f);

	// A page lays out in one column; a page too tall for the screen lays out in two (rows split in half).
	struct FPageLayout { int32 Columns = 1; float ColumnWidth = 0.0f; float Height = 0.0f; };
	auto RowHeightOf = [LineHeight, RowGap](int32 LineCount) { return FMath::Max(LineCount, 1) * LineHeight + RowGap; };
	auto LayoutOf = [&](const FControlsPage_AF& Each)
	{
		FPageLayout Layout;
		for (int32 Columns = 1; Columns <= 2; ++Columns)
		{
			Layout.Columns = Columns;
			Layout.ColumnWidth = (Width - (Columns + 1) * Margin) / Columns;
			const int32 PerColumn = FMath::DivideAndRoundUp(Each.Rows.Num(), Columns);
			Layout.Height = 0.0f;
			float ColumnHeight = 0.0f;
			for (int32 Index = 0; Index < Each.Rows.Num(); ++Index)
			{
				if (Index > 0 && Index % PerColumn == 0)
				{
					ColumnHeight = 0.0f;
				}
				ColumnHeight += RowHeightOf(WrapPixelText(Each.Rows[Index].Action, Layout.ColumnWidth - ActionOffset, TextScale).Num());
				Layout.Height = FMath::Max(Layout.Height, ColumnHeight);
			}
			if (Layout.Height <= Available)
			{
				break;
			}
		}
		return Layout;
	};

	// One window for every page: as tall as the tallest page needs (never taller than the screen).
	float RowsHeight = 0.0f;
	for (const FControlsPage_AF& Each : Pages)
	{
		RowsHeight = FMath::Max(RowsHeight, LayoutOf(Each).Height);
	}
	RowsHeight = FMath::Min(RowsHeight, Available);
	const float Height = Snap(Chrome + RowsHeight);
	const float X = Snap((Canvas->ClipX - Width) * 0.5f);
	float Y = Snap(FMath::Max((Canvas->ClipY - Height) * 0.5f, 4.0f * U));
	DrawFrame(X, Y, Width, Height, HUDStyle_AF::Gold, FLinearColor(0.03f, 0.025f, 0.045f, 0.95f));

	// Title, and PAUSED when the reference paused the game.
	Y += Margin;
	DrawPixelText(LOCTEXT("Controls", "CONTROLS").ToString(), X + Margin, Y, HUDStyle_AF::Gold, TextScale);
	if (PlayerController->IsPaused())
	{
		DrawPixelText(LOCTEXT("Paused", "PAUSED").ToString(), X + Width - Margin, Y, HUDStyle_AF::Dim, TextScale, ETextAlign::Right);
	}
	Y += LineHeight + 8.0f * U;

	// Tabs spread over the whole width: the shown page in gold and underlined, the others dim, with page numbers.
	const float TabWidth = (Width - 2.0f * Margin) / Pages.Num();
	for (int32 Index = 0; Index < Pages.Num(); ++Index)
	{
		const FString Title = FString::Printf(TEXT("%d %s"), Index + 1, *Pages[Index].Title);
		const bool bCurrent = Index == PageIndex;
		const float TabCenter = X + Margin + TabWidth * (Index + 0.5f);
		const float TitleWidth = MeasurePixelText(Title, TextScale);
		DrawPixelText(Title, Snap(TabCenter), Y, bCurrent ? HUDStyle_AF::Gold : HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		if (bCurrent)
		{
			DrawRect(HUDStyle_AF::Gold, Snap(TabCenter - TitleWidth * 0.5f), Y + LineHeight - U, TitleWidth, U);
		}
	}
	Y += LineHeight + 10.0f * U;

	// Rows: key cap, the ability's icon, what it does (wrapped). Planned controls are dimmed.
	const float RowsTop = Y;
	const FControlsPage_AF& Page = Pages[PageIndex];
	const FPageLayout Layout = LayoutOf(Page);
	const int32 PerColumn = FMath::DivideAndRoundUp(Page.Rows.Num(), Layout.Columns);
	for (int32 Index = 0; Index < Page.Rows.Num(); ++Index)
	{
		const FControlsRow_AF& Row = Page.Rows[Index];
		const int32 Column = Index / FMath::Max(PerColumn, 1);
		if (Index > 0 && Index % PerColumn == 0)
		{
			Y = RowsTop;
		}
		const float ColumnX = X + Margin + Column * (Layout.ColumnWidth + Margin);
		const TArray<FString> Lines = WrapPixelText(Row.Action, Layout.ColumnWidth - ActionOffset, TextScale);
		const FLinearColor TextColor = Row.bPlanned ? HUDStyle_AF::Shaded(HUDStyle_AF::Dim, 0.7f) : HUDStyle_AF::Text;
		const float CapHeight = LineHeight + RowGap - U;
		const float TextOffset = Snap((CapHeight - 14.0f * TextScale) * 0.5f);
		if (!Row.Keys.IsEmpty())
		{
			DrawFrame(ColumnX, Y, KeyWidth, CapHeight, HUDStyle_AF::Shaded(HUDStyle_AF::SlotBorder, Row.bPlanned ? 0.5f : 0.9f), FLinearColor(0.1f, 0.09f, 0.13f, 0.95f));
			DrawPixelText(HudText_AF::KeyCap(Row.Keys), ColumnX + KeyWidth * 0.5f, Y + TextOffset, TextColor, TextScale, ETextAlign::Center, false);
		}
		if (!Row.Icon.IsNone())
		{
			DrawIcon(Row.Icon, ColumnX + KeyWidth + 6.0f * U, Y + Snap((CapHeight - IconSize) * 0.5f), IconSize);
		}
		for (int32 Line = 0; Line < Lines.Num(); ++Line)
		{
			DrawPixelText(Lines[Line], ColumnX + ActionOffset, Y + TextOffset + Line * LineHeight, TextColor, TextScale);
		}
		Y += RowHeightOf(Lines.Num());
	}

	// How to use it, always at the same place at the bottom of the window.
	Y = RowsTop + RowsHeight + 6.0f * U;
	for (const FString& Line : FooterLines)
	{
		DrawPixelText(Line, X + Width * 0.5f, Y, HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		Y += LineHeight;
	}
}

void AHUD_AF::DrawCollisionOverlay()
{
#if ENABLE_DRAW_DEBUG
	if (!UDebugSubsystem_AF::IsCollisionShown(this))
	{
		return;
	}
	// Capsules (heroes cyan, enemies red, false silhouettes violet) and weak points (yellow), for one frame.
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		const ACharacterBase_AF* Character = *It;
		if (!Character->IsAlive())
		{
			continue;
		}
		const AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Character);
		const FColor Color = !Enemy ? FColor(60, 230, 255) : Enemy->IsDecoy() ? FColor(180, 110, 255) : FColor(255, 70, 50);
		DrawDebugCapsule(GetWorld(), Character->GetActorLocation(), Character->GetSimpleCollisionHalfHeight(), Character->GetSimpleCollisionRadius(),
			Character->GetActorQuat(), Color, false, -1.0f, 0, 4.0f);
		if (Enemy)
		{
			DrawDebugSphere(GetWorld(), Enemy->GetWeakPointLocation(), Enemy->GetWeakPointRadius(), 12, FColor(255, 220, 60), false, -1.0f, 0, 3.0f);
		}
	}
#endif
}

void AHUD_AF::DrawDebugPanel()
{
	const UDebugSubsystem_AF* Debug = UDebugSubsystem_AF::Get(this);
	if (!Debug)
	{
		return;
	}
	const float U = Unit;
	const float LineHeight = 16.0f * TextScale;
	const float X = 8.0f * U;
	float Y = 34.0f * U;
	if (!Debug->IsPanelOpen())
	{
		// A quiet reminder that the panel exists (development builds only).
		DrawPixelText((UsesGamepadPrompts() ? LOCTEXT("CornerKeysPad", "F1 DEBUG    VIEW CONTROLS") : LOCTEXT("CornerKeys", "F1 DEBUG    F2 CONTROLS")).ToString(), X, Y, HUDStyle_AF::Shaded(HUDStyle_AF::Dim, 0.6f), TextScale);
		return;
	}

	const TArray<UDebugSubsystem_AF::FPanelLine> Lines = Debug->GetPanelLines();
	const float Width = 190.0f * U;
	const float Height = (Lines.Num() + 4) * LineHeight + 8.0f * U;
	DrawFrame(X - 4.0f * U, Y - 4.0f * U, Width, Height, HUDStyle_AF::Gold, FLinearColor(0.02f, 0.02f, 0.03f, 0.82f));
	DrawPixelText(TEXT("DEBUG  (F1 closes, digits run a line)"), X, Y, HUDStyle_AF::Gold, TextScale);
	Y += LineHeight * 1.5f;
	for (const UDebugSubsystem_AF::FPanelLine& Line : Lines)
	{
		const FLinearColor StateColor = Line.bOn ? FLinearColor(0.35f, 1.0f, 0.5f) : HUDStyle_AF::Dim;
		DrawPixelText(FString::Printf(TEXT("[%s]"), *Line.Key), X, Y, HUDStyle_AF::Gold, TextScale);
		DrawPixelText(Line.Label, X + 16.0f * U, Y, HUDStyle_AF::Text, TextScale);
		if (!Line.State.IsEmpty())
		{
			DrawPixelText(Line.State, X + Width - 10.0f * U, Y, StateColor, TextScale, ETextAlign::Right);
		}
		Y += LineHeight;
	}
	Y += LineHeight * 0.5f;
	DrawPixelText(TEXT("Console: Afterform.Debug.Spawn <Name> [Count]"), X, Y, HUDStyle_AF::Dim, TextScale);
	Y += LineHeight;
	DrawPixelText(TEXT("Afterform.Debug.BossPhase <N>"), X, Y, HUDStyle_AF::Dim, TextScale);
	Y += LineHeight;

	// The last action, for a few seconds (real time: slow motion does not stretch it).
	if (!Debug->GetLastMessage().IsEmpty() && GetWorld()->GetRealTimeSeconds() - Debug->GetLastMessageTime() < 4.0f)
	{
		DrawPixelText(Debug->GetLastMessage(), X, Y + 6.0f * U, FLinearColor(0.35f, 1.0f, 0.5f), TextScale);
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Drawing helpers
// ---------------------------------------------------------------------------------------------------------------------

float AHUD_AF::MeasurePixelText(const FString& Text, int32 Scale) const
{
	float Width = 0.0f;
	for (const TCHAR Character : Text)
	{
		if (Character == TEXT(' '))
		{
			Width += HUDStyle_AF::SpaceWidth * Scale;
			continue;
		}
		const FPixelGlyph_AF* Glyph = Glyphs.Find(Character);
		Glyph = Glyph ? Glyph : Glyphs.Find(TEXT('?'));
		Width += ((Glyph ? Glyph->Width : 6) + HUDStyle_AF::LetterSpacing) * Scale;
	}
	return Text.IsEmpty() ? 0.0f : Width - HUDStyle_AF::LetterSpacing * Scale;
}

void AHUD_AF::DrawPixelText(const FString& Text, float X, float Y, const FLinearColor& Color, int32 Scale, ETextAlign Align, bool bShadow)
{
	if (Text.IsEmpty())
	{
		return;
	}
	const FLinearColor DrawColor = HUDStyle_AF::Faded(Color, DrawOpacity);

	// Without the font asset (content not imported yet) fall back to the engine font.
	if (!FontTexture || Glyphs.IsEmpty())
	{
		float Width = 0.0f;
		float Height = 0.0f;
		GetTextSize(Text, Width, Height, GEngine->GetSmallFont(), Scale);
		const float StartX = Align == ETextAlign::Center ? X - Width * 0.5f : (Align == ETextAlign::Right ? X - Width : X);
		DrawText(Text, DrawColor, StartX, Y, GEngine->GetSmallFont(), Scale);
		return;
	}

	const float Width = MeasurePixelText(Text, Scale);
	float StartX = X;
	if (Align == ETextAlign::Center)
	{
		StartX -= Width * 0.5f;
	}
	else if (Align == ETextAlign::Right)
	{
		StartX -= Width;
	}
	StartX = FMath::FloorToFloat(StartX);
	const float TopY = FMath::FloorToFloat(Y) - HUDStyle_AF::CapTop * Scale;
	const float AtlasWidth = FontTexture->GetSurfaceWidth();
	const float AtlasHeight = FontTexture->GetSurfaceHeight();

	// The outline first (the letters drawn dark one font pixel around, plus one more pixel down for depth), then the
	// letters, so an outline never covers a letter. Text reads the same on bright sand and dark stone.
	static const FVector2D OutlineOffsets[] = { { -1.0f, 0.0f }, { 1.0f, 0.0f }, { 0.0f, -1.0f }, { 0.0f, 1.0f },
		{ -1.0f, -1.0f }, { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f }, { 0.0f, 2.0f } };
	const int32 PassCount = bShadow ? UE_ARRAY_COUNT(OutlineOffsets) + 1 : 1;
	for (int32 Pass = bShadow ? 0 : PassCount - 1; Pass < PassCount; ++Pass)
	{
		const bool bOutline = Pass < PassCount - 1;
		const FVector2D Offset = bOutline ? OutlineOffsets[Pass] * Scale : FVector2D::ZeroVector;
		const FLinearColor PassColor = bOutline ? HUDStyle_AF::Faded(HUDStyle_AF::Ink, 0.92f * DrawColor.A) : DrawColor;
		float CursorX = StartX;
		for (const TCHAR Character : Text)
		{
			if (Character == TEXT(' '))
			{
				CursorX += HUDStyle_AF::SpaceWidth * Scale;
				continue;
			}
			const FPixelGlyph_AF* Glyph = Glyphs.Find(Character);
			Glyph = Glyph ? Glyph : Glyphs.Find(TEXT('?'));
			if (!Glyph)
			{
				continue;
			}
			DrawTexture(FontTexture, CursorX + Offset.X, TopY + Offset.Y, Glyph->Width * Scale, HUDStyle_AF::CellHeight * Scale,
				Glyph->AtlasX / AtlasWidth, Glyph->AtlasY / AtlasHeight, Glyph->Width / AtlasWidth, HUDStyle_AF::CellHeight / AtlasHeight,
				PassColor, BLEND_Translucent);
			CursorX += (Glyph->Width + HUDStyle_AF::LetterSpacing) * Scale;
		}
	}
}

void AHUD_AF::DrawFrame(float X, float Y, float Width, float Height, const FLinearColor& Border, const FLinearColor& Fill)
{
	// The common interface "Seam of Worlds" (owner, 2026-11-16): every panel is a piece of dark glass cut out of the space
	// between worlds, edged by a thin seam of light with cut corners. The seam is brightest in the middle of the top edge,
	// as if the light leaked through there. Border gives the seam's color (gold for a picked line, red for danger...).
	const float U = Unit;
	X = Snap(X);
	Y = Snap(Y);
	Width = Snap(Width);
	Height = Snap(Height);
	const FLinearColor Seam = HUDStyle_AF::Faded(HUDStyle_AF::Shaded(Border, 0.7f), DrawOpacity);
	const FLinearColor Bright = HUDStyle_AF::Faded(Border, DrawOpacity);
	const FLinearColor Glint = HUDStyle_AF::Faded(FLinearColor::LerpUsingHSV(Border, FLinearColor::White, 0.45f), DrawOpacity);

	DrawRect(HUDStyle_AF::Faded(Fill, DrawOpacity), X + U, Y + U, Width - 2.0f * U, Height - 2.0f * U);
	// The seam, its corners cut by one step.
	DrawRect(Seam, X + 2.0f * U, Y, Width - 4.0f * U, U);
	DrawRect(Seam, X + 2.0f * U, Y + Height - U, Width - 4.0f * U, U);
	DrawRect(Seam, X, Y + 2.0f * U, U, Height - 4.0f * U);
	DrawRect(Seam, X + Width - U, Y + 2.0f * U, U, Height - 4.0f * U);
	DrawRect(Seam, X + U, Y + U, U, U);
	DrawRect(Seam, X + Width - 2.0f * U, Y + U, U, U);
	DrawRect(Seam, X + U, Y + Height - 2.0f * U, U, U);
	DrawRect(Seam, X + Width - 2.0f * U, Y + Height - 2.0f * U, U, U);
	// The light in the seam: brighter over the middle half of the top edge, brightest over its middle sixth.
	if (Width > 12.0f * U)
	{
		DrawRect(Bright, Snap(X + Width * 0.25f), Y, Snap(Width * 0.5f), U);
		DrawRect(Glint, Snap(X + Width * 5.0f / 12.0f), Y, Snap(Width / 6.0f), U);
	}
}

void AHUD_AF::DrawPixelBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color, float GhostFraction, float SegmentFraction)
{
	const float U = Unit;
	X = Snap(X);
	Y = Snap(Y);
	Width = Snap(Width);
	Height = Snap(Height);
	Fraction = FMath::Clamp(Fraction, 0.0f, 1.0f);

	DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity), X - U, Y - U, Width + 2.0f * U, Height + 2.0f * U);
	DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Trough, DrawOpacity), X, Y, Width, Height);

	float FillWidth = Snap(Width * Fraction);
	if (Fraction > 0.0f && FillWidth < U)
	{
		FillWidth = U;
	}

	// Recently lost part, shrinking after a short delay (GDD 21.4: spending is shown immediately).
	if (GhostFraction > Fraction)
	{
		const float GhostWidth = Snap(Width * FMath::Clamp(GhostFraction, 0.0f, 1.0f));
		DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::HealthGhost, DrawOpacity), X + FillWidth, Y, GhostWidth - FillWidth, Height);
	}

	DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), X, Y, FillWidth, Height);
	if (Height >= 3.0f * U)
	{
		DrawRect(HUDStyle_AF::Faded(FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.4f), DrawOpacity), X, Y, FillWidth, U);
		DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Shaded(Color, 0.55f), DrawOpacity), X, Y + Height - U, FillWidth, U);
	}

	if (SegmentFraction > 0.01f)
	{
		for (float Mark = SegmentFraction; Mark < 0.999f; Mark += SegmentFraction)
		{
			DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Ink, 0.6f * DrawOpacity), X + Snap(Width * Mark), Y, U, Height);
		}
	}
}

bool AHUD_AF::DrawIcon(FName Name, float X, float Y, float Size, const FLinearColor& Tint)
{
	// Icons not loaded at the start (every hero's skills) are loaded the first time they are drawn; a missing one is
	// remembered as null so it is not looked for again every frame.
	TObjectPtr<UTexture2D>* Texture = Icons.Find(Name);
	if (!Texture && !Name.IsNone())
	{
		const FString NameText = Name.ToString();
		const FString Path = FString::Printf(TEXT("/Game/Afterform/UI/Icons/T_Icon_%s.T_Icon_%s"), *NameText, *NameText);
		Texture = &Icons.Add(Name, LoadObject<UTexture2D>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
	}
	if (!Texture || !*Texture)
	{
		return false;
	}
	DrawTexture(*Texture, FMath::FloorToFloat(X), FMath::FloorToFloat(Y), Size, Size, 0.0f, 0.0f, 1.0f, 1.0f,
		HUDStyle_AF::Faded(Tint, DrawOpacity), BLEND_Translucent);
	return true;
}

void AHUD_AF::DrawDiamond(float CenterX, float CenterY, int32 Radius, const FLinearColor& Color)
{
	const float U = Unit;
	CenterX = Snap(CenterX);
	CenterY = Snap(CenterY);
	for (int32 Row = -Radius; Row <= Radius; ++Row)
	{
		const int32 Half = Radius - FMath::Abs(Row);
		DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), CenterX - Half * U, CenterY + Row * U, (2 * Half + 1) * U, U);
	}
}

void AHUD_AF::DrawDisc(float CenterX, float CenterY, int32 Radius, const FLinearColor& Color)
{
	const float U = Unit;
	CenterX = Snap(CenterX);
	CenterY = Snap(CenterY);
	for (int32 Row = -Radius; Row <= Radius; ++Row)
	{
		// The widest run of pixels inside the circle on this row (a little over the radius rounds the edge nicely).
		const int32 Half = FMath::FloorToInt(FMath::Sqrt(FMath::Max((Radius + 0.4f) * (Radius + 0.4f) - Row * Row, 0.0f)));
		DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), CenterX - Half * U, CenterY + Row * U, (2 * Half + 1) * U, U);
	}
}

bool AHUD_AF::UsesGamepadPrompts() const
{
	return PadInput_AF::GetPromptDevice(GetOwningPlayerController()) == PadInput_AF::EPromptDevice::Gamepad;
}

FString AHUD_AF::PromptKeys(const AHeroCharacter_AF* Hero, const FString& KeyboardKeys) const
{
	return UsesGamepadPrompts() ? ControlsReference_AF::GamepadKeys(Hero ? Hero->GetInputConfig() : nullptr, KeyboardKeys) : KeyboardKeys;
}

FText AHUD_AF::InteractKeyText(const AHeroCharacter_AF* Hero) const
{
	const FString Key = ControlsReference_AF::KeyFor(Hero, GameplayTags_AF::InputTagInteract, UsesGamepadPrompts());
	return FText::FromString(HudText_AF::KeyCap(Key.IsEmpty() ? FString(TEXT("F")) : Key));
}

float AHUD_AF::DrawKeyGlyph(const FString& Key, float CenterX, float TopY, const FLinearColor& Color, bool bDraw)
{
	const float U = Unit;
	// The Xbox face buttons in their own colors (green A, red B, blue X, yellow Y).
	struct FFace { const TCHAR* Name; FLinearColor Color; };
	static const FFace Faces[] = {
		{ TEXT("A"), FLinearColor(FColor(0x5C, 0xB8, 0x3A)) }, { TEXT("B"), FLinearColor(FColor(0xD8, 0x43, 0x3A)) },
		{ TEXT("X"), FLinearColor(FColor(0x3A, 0x7C, 0xD8)) }, { TEXT("Y"), FLinearColor(FColor(0xE6, 0xB4, 0x32)) } };
	const bool bPad = UsesGamepadPrompts();
	for (const FFace& Face : Faces)
	{
		if (bPad && Key == Face.Name)
		{
			const int32 Radius = 6 * TextScale / 2 + 2;
			if (bDraw)
			{
				const float MiddleY = TopY + Radius * U;
				DrawDisc(CenterX, MiddleY, Radius + 1, HUDStyle_AF::Ink);
				DrawDisc(CenterX, MiddleY, Radius, HUDStyle_AF::Shaded(Face.Color, Color.A < 1.0f || Color == HUDStyle_AF::Dim ? 0.55f : 1.0f));
				DrawPixelText(Key, CenterX + U * 0.5f, MiddleY - 7.0f * TextScale, HUDStyle_AF::Ink, TextScale, ETextAlign::Center, false);
			}
			return (2 * Radius + 3) * U;
		}
	}
	// The D-pad: a small cross with the pressed arm lit.
	static const TCHAR* const PadArms[] = { TEXT("D-up"), TEXT("D-down"), TEXT("D-left"), TEXT("D-right") };
	for (int32 Arm = 0; Arm < 4; ++Arm)
	{
		if (bPad && Key == PadArms[Arm])
		{
			const float Cell = FMath::Max(Snap(4.0f * TextScale), 1.0f);
			if (bDraw)
			{
				const float X0 = Snap(CenterX - Cell * 1.5f);
				const float Y0 = Snap(TopY + TextScale);
				const FLinearColor Dark = HUDStyle_AF::Faded(FLinearColor(0.1f, 0.09f, 0.12f, 0.95f), DrawOpacity);
				const FLinearColor Edge = HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity);
				DrawRect(Edge, X0 + Cell - 1.0f, Y0 - 1.0f, Cell + 2.0f, 3.0f * Cell + 2.0f);
				DrawRect(Edge, X0 - 1.0f, Y0 + Cell - 1.0f, 3.0f * Cell + 2.0f, Cell + 2.0f);
				DrawRect(Dark, X0 + Cell, Y0, Cell, 3.0f * Cell);
				DrawRect(Dark, X0, Y0 + Cell, 3.0f * Cell, Cell);
				const FVector2D Lit[] = { FVector2D(1, 0), FVector2D(1, 2), FVector2D(0, 1), FVector2D(2, 1) };
				DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), X0 + Lit[Arm].X * Cell, Y0 + Lit[Arm].Y * Cell, Cell, Cell);
			}
			return 3.0f * FMath::Max(Snap(4.0f * TextScale), 1.0f) + 2.0f;
		}
	}
	// The other gamepad buttons: a small dark cap with the short name (LB, RT, L3, Menu...).
	static const TCHAR* const PadCaps[] = { TEXT("LB"), TEXT("RB"), TEXT("LT"), TEXT("RT"), TEXT("L3"), TEXT("R3"), TEXT("LS"), TEXT("RS"),
		TEXT("Menu"), TEXT("View") };
	for (const TCHAR* Cap : PadCaps)
	{
		if (bPad && Key == Cap)
		{
			const FString Text = HudText_AF::KeyCap(Key);
			const float Width = Snap(MeasurePixelText(Text, TextScale) + 4.0f * U);
			if (bDraw)
			{
				const float X0 = Snap(CenterX - Width * 0.5f);
				const float Height = Snap(14.0f * TextScale + 2.0f * U);
				DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity), X0, TopY - U, Width, Height);
				DrawRect(HUDStyle_AF::Faded(FLinearColor(0.16f, 0.15f, 0.2f, 1.0f), DrawOpacity), X0 + U, TopY, Width - 2.0f * U, Height - 2.0f * U);
				DrawPixelText(Text, CenterX + U * 0.5f, TopY, Color, TextScale, ETextAlign::Center, false);
			}
			return Width;
		}
	}
	const FString Text = HudText_AF::KeyCap(Key);
	if (bDraw)
	{
		DrawPixelText(Text, CenterX, TopY, Color, TextScale, ETextAlign::Center);
	}
	return MeasurePixelText(Text, TextScale);
}

void AHUD_AF::DrawShardBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color, float GhostFraction, bool bStraight)
{
	const float U = Unit;
	X = Snap(X);
	Y = Snap(Y);
	Width = FMath::Max(Snap(Width), U);
	const int32 Rows = FMath::Max(1, FMath::RoundToInt(Height / U));
	Fraction = FMath::Clamp(Fraction, 0.0f, 1.0f);
	GhostFraction = FMath::Clamp(GhostFraction, Fraction, 1.0f);

	// Every row leans one UI pixel further right for every two rows up: a slanted shard, "/" like a blade.
	auto RowShift = [Rows, U, bStraight](int32 Row) { return bStraight ? 0.0f : FMath::FloorToFloat((Rows - 1 - FMath::Clamp(Row, 0, Rows - 1)) / 2.0f) * U; };
	const FLinearColor Ink = HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity);
	for (int32 Row = -1; Row <= Rows; ++Row)
	{
		DrawRect(Ink, X + RowShift(Row) - U, Y + Row * U, Width + 2.0f * U, U);
	}

	float FillWidth = Snap(Width * Fraction);
	if (Fraction > 0.0f && FillWidth < U)
	{
		FillWidth = U;
	}
	const float GhostWidth = Snap(Width * GhostFraction);
	const FLinearColor Light = HUDStyle_AF::Faded(FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.45f), DrawOpacity);
	const FLinearColor Dark = HUDStyle_AF::Faded(HUDStyle_AF::Shaded(Color, 0.55f), DrawOpacity);
	for (int32 Row = 0; Row < Rows; ++Row)
	{
		const float RowX = X + RowShift(Row);
		const float RowY = Y + Row * U;
		DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Trough, DrawOpacity), RowX, RowY, Width, U);
		if (GhostWidth > FillWidth)
		{
			DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::HealthGhost, DrawOpacity), RowX + FillWidth, RowY, GhostWidth - FillWidth, U);
		}
		// A light top edge and a darker bottom edge give the shard its glassy volume.
		const FLinearColor RowColor = Rows >= 3 && Row == 0 ? Light : (Rows >= 3 && Row == Rows - 1 ? Dark : HUDStyle_AF::Faded(Color, DrawOpacity));
		DrawRect(RowColor, RowX, RowY, FillWidth, U);
	}
}

void AHUD_AF::DrawShardRow(float X, float Y, float Width, float Height, float Value, float Max, float Step, const FLinearColor& Color, float Ghost, bool bStraight)
{
	const float U = Unit;
	const int32 Count = FMath::Clamp(FMath::CeilToInt(Max / FMath::Max(Step, 1.0f)), 1, 30);
	const float Gap = U;
	const float ShardWidth = FMath::Max(Snap((Width - Gap * (Count - 1)) / Count), 2.0f * U);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float From = Index * Step;
		const float To = FMath::Min(From + Step, Max);
		const float Span = FMath::Max(To - From, 0.01f);
		DrawShardBar(X + Index * (ShardWidth + Gap), Y, ShardWidth, Height,
			(Value - From) / Span, Color, (Ghost - From) / Span, bStraight);
	}
}

void AHUD_AF::DrawResourcePips(const AHeroCharacter_AF* Hero, float X, float Y, float Width, float Resource, float MaxResource, const FLinearColor& Color)
{
	const float U = Unit;
	// One pip per 10 points; a small resource (Nemo's 5 cells) has one pip per point.
	const int32 Count = FMath::Clamp(FMath::RoundToInt(MaxResource <= 10.0f ? MaxResource : MaxResource / 10.0f), 1, 20);
	const float PerPip = MaxResource / Count;
	const float Spacing = Width / Count;
	const EResourcePip_AF Shape = Hero->GetResourcePip();
	const FLinearColor Empty = HUDStyle_AF::Faded(HUDStyle_AF::Trough, DrawOpacity);
	const FLinearColor Lit = HUDStyle_AF::Faded(Color, DrawOpacity);
	const FLinearColor Ink = HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity);

	// Row widths of one pip (in UI pixels, top to bottom); every pip is outlined in ink and fills from the bottom.
	static const int32 DiamondRows[] = { 1, 3, 5, 3, 1 };
	static const int32 ArrowRows[] = { 1, 3, 5, 1, 1 };
	static const int32 BladeRows[] = { 5, 5, 3, 3, 1 };
	static const int32 SpearheadRows[] = { 1, 3, 3, 1, 1 };
	static const int32 CellRows[] = { 1, 3, 3, 3, 3 };
	static const int32 FlameRows[] = { 1, 1, 3, 5, 3 };
	static const int32 MaskRows[] = { 5, 5, 5, 3, 1 };
	static const int32 DropRows[] = { 1, 3, 3, 5, 3 };
	static const int32 SealRows[] = { 5, 3, 5, 3, 5 };
	static const int32 RingRows[] = { 3, 5, 5, 5, 3 };
	static const int32 FistRows[] = { 5, 5, 5, 3, 3 };
	static const int32 BellRows[] = { 1, 3, 3, 5, 1 };
	const int32* Rows = Shape == EResourcePip_AF::Arrowhead ? ArrowRows : Shape == EResourcePip_AF::Blade ? BladeRows
		: Shape == EResourcePip_AF::Spearhead ? SpearheadRows : Shape == EResourcePip_AF::Cell ? CellRows
		: Shape == EResourcePip_AF::Flame ? FlameRows : Shape == EResourcePip_AF::Mask ? MaskRows
		: Shape == EResourcePip_AF::Drop ? DropRows : Shape == EResourcePip_AF::Seal ? SealRows
		: Shape == EResourcePip_AF::Ring ? RingRows : Shape == EResourcePip_AF::Fist ? FistRows
		: Shape == EResourcePip_AF::Bell ? BellRows : DiamondRows;
	const int32 RowCount = 5;
	for (int32 Index = 0; Index < Count; ++Index)
	{
		const float CenterX = Snap(X + (Index + 0.5f) * Spacing);
		const float Fill = FMath::Clamp((Resource - Index * PerPip) / PerPip, 0.0f, 1.0f);
		const int32 LitRows = FMath::RoundToInt(Fill * RowCount);
		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const float Half = (Rows[Row] - 1) / 2 * U;
			const float RowY = Y + Row * U;
			DrawRect(Ink, CenterX - Half - U, RowY - U, Rows[Row] * U + 2.0f * U, 3.0f * U);
		}
		for (int32 Row = 0; Row < RowCount; ++Row)
		{
			const float Half = (Rows[Row] - 1) / 2 * U;
			const bool bLit = Row >= RowCount - LitRows;
			DrawRect(bLit ? Lit : Empty, CenterX - Half, Y + Row * U, Rows[Row] * U, U);
		}
		// A full pip gets a bright glint on its top.
		if (Fill >= 1.0f)
		{
			DrawRect(HUDStyle_AF::Faded(FLinearColor::LerpUsingHSV(Color, FLinearColor::White, 0.6f), DrawOpacity), CenterX, Y + U, U, U);
		}
	}
}

int32 AHUD_AF::CountVisiblePlates() const
{
	int32 Count = 0;
	for (const TPair<TWeakObjectPtr<const AActor>, FPlateMemory_AF>& Entry : PlateMemory)
	{
		Count += Entry.Key.IsValid() && Entry.Value.Fade > 0.5f ? 1 : 0;
	}
	return Count;
}

bool AHUD_AF::IsCursorOver(float X, float Y, float Width, float Height) const
{
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	float MouseX = 0.0f;
	float MouseY = 0.0f;
	if (!PlayerController || !PlayerController->IsFreeCursor() || !PlayerController->GetMousePosition(MouseX, MouseY))
	{
		return false;
	}
	return MouseX >= X && MouseX < X + Width && MouseY >= Y && MouseY < Y + Height;
}

void AHUD_AF::DrawTooltip()
{
	if (!PendingTooltip.bValid)
	{
		return;
	}
	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Margin = 4.0f * U;
	const float BodyWidth = FMath::Min(150.0f * U, Canvas->ClipX - 16.0f * U);
	const TArray<FString> BodyLines = PendingTooltip.Body.IsEmpty() ? TArray<FString>() : WrapPixelText(PendingTooltip.Body, BodyWidth, TextScale);
	float ContentWidth = FMath::Max(MeasurePixelText(PendingTooltip.Title, TextScale), MeasurePixelText(PendingTooltip.Subtitle, TextScale));
	for (const FString& Line : BodyLines)
	{
		ContentWidth = FMath::Max(ContentWidth, MeasurePixelText(HudText_AF::StripRich(Line), TextScale));
	}
	const int32 LineCount = 1 + (PendingTooltip.Subtitle.IsEmpty() ? 0 : 1) + BodyLines.Num();
	const float Width = Snap(ContentWidth + 2.0f * Margin + U);
	const float Height = Snap(LineCount * LineHeight + (BodyLines.Num() > 0 ? 2.0f * U : 0.0f) + 2.0f * Margin);

	// Above the thing pointed at, kept on the screen.
	const float X = Snap(FMath::Clamp(PendingTooltip.Anchor.X, 4.0f * U, Canvas->ClipX - Width - 4.0f * U));
	const float Y = Snap(FMath::Clamp(PendingTooltip.Anchor.Y - Height - 2.0f * U, 4.0f * U, Canvas->ClipY - Height - 4.0f * U));
	DrawFrame(X, Y, Width, Height, PendingTooltip.TitleColor, FLinearColor(0.03f, 0.025f, 0.045f, 0.96f));
	float LineY = Y + Margin;
	DrawPixelText(PendingTooltip.Title, X + Margin, LineY, PendingTooltip.TitleColor, TextScale);
	LineY += LineHeight;
	if (!PendingTooltip.Subtitle.IsEmpty())
	{
		DrawPixelText(PendingTooltip.Subtitle, X + Margin, LineY, HUDStyle_AF::Dim, TextScale);
		LineY += LineHeight;
	}
	LineY += 2.0f * U;
	DrawRichLines(BodyLines, X + Margin, LineY, LineHeight, HUDStyle_AF::Text);
}

void AHUD_AF::DrawRichLines(const TArray<FString>& Lines, float X, float Y, float LineHeight, const FLinearColor& Plain)
{
	// The mark open at the end of a line goes on in the next one (a marked phrase may wrap).
	TCHAR Mark = 0;
	for (const FString& Line : Lines)
	{
		float CursorX = X;
		FString Run;
		auto Flush = [&]()
		{
			if (!Run.IsEmpty())
			{
				DrawPixelText(Run, CursorX, Y, HudText_AF::MarkColor(Mark, Plain), TextScale);
				CursorX += MeasurePixelText(Run, TextScale) + HUDStyle_AF::LetterSpacing * TextScale;
				Run.Reset();
			}
		};
		for (int32 Index = 0; Index < Line.Len(); ++Index)
		{
			const int32 Close = Line[Index] == TEXT('<') ? Line.Find(TEXT(">"), ESearchCase::CaseSensitive, ESearchDir::FromStart, Index) : INDEX_NONE;
			if (Close != INDEX_NONE && Close - Index <= 2)
			{
				Flush();
				Mark = Close - Index == 2 && Line[Index + 1] != TEXT('/') ? Line[Index + 1] : 0;
				Index = Close;
				continue;
			}
			Run.AppendChar(Line[Index]);
		}
		Flush();
		Y += LineHeight;
	}
}

void AHUD_AF::DrawStamina(const AHeroCharacter_AF* Hero)
{
	const float Stamina = Hero->GetStamina();
	const float MaxStamina = AHeroCharacter_AF::MaxStamina;
	const double Now = FPlatformTime::Seconds();
	if (Stamina < MaxStamina - 0.001f)
	{
		StaminaShownTime = Now;
	}
	// Full stamina says nothing: the charges fade out half a second after the last one came back.
	const float Alpha = FMath::Clamp(1.0f - (float)(Now - StaminaShownTime - 0.5) / 0.4f, 0.0f, 1.0f);
	if (Alpha <= 0.0f || Hero->IsInSoulForm())
	{
		return;
	}
	const float U = Unit;
	const int32 Count = FMath::RoundToInt(MaxStamina);
	const float ChargeWidth = 9.0f * U;
	const float Gap = 2.0f * U;
	const float Total = Count * ChargeWidth + (Count - 1) * Gap;
	const float X = Snap(Canvas->ClipX * 0.5f - Total * 0.5f);
	const float Y = Snap(Canvas->ClipY * 0.5f + 22.0f * U);
	const float SavedOpacity = DrawOpacity;
	DrawOpacity = Alpha;
	const FLinearColor Charge(0.82f, 0.95f, 1.0f);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		// A whole charge is bright; the one refilling grows dim from the left.
		const float Fill = FMath::Clamp(Stamina - Index, 0.0f, 1.0f);
		DrawShardBar(X + Index * (ChargeWidth + Gap), Y, ChargeWidth, 2.0f * U, Fill, Fill >= 1.0f ? Charge : HUDStyle_AF::Shaded(Charge, 0.55f));
	}
	DrawOpacity = SavedOpacity;
}

void AHUD_AF::DrawMenuBackground()
{
	static const TCHAR* const Names[] = { TEXT("T_MenuSky"), TEXT("T_MenuCloudsFar"), TEXT("T_MenuIsland"), TEXT("T_MenuCloudsNear") };
	if (MenuLayers.Num() == 0)
	{
		for (const TCHAR* Name : Names)
		{
			MenuLayers.Add(LoadObject<UTexture2D>(nullptr, *FString::Printf(TEXT("/Game/Afterform/UI/%s.%s"), Name, Name), nullptr, LOAD_NoWarn | LOAD_Quiet));
		}
	}
	DrawRect(FLinearColor(0.03f, 0.02f, 0.08f, 1.0f), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
	if (!MenuLayers.IsValidIndex(0) || !MenuLayers[0])
	{
		return;
	}
	// Whole pixels: the smallest scale that covers the screen; the picture is centered and cut at the sides.
	const float ArtWidth = MenuLayers[0]->GetSurfaceWidth();
	const float ArtHeight = MenuLayers[0]->GetSurfaceHeight();
	const float Scale = FMath::Max(FMath::CeilToFloat(FMath::Max(Canvas->ClipX / ArtWidth, Canvas->ClipY / ArtHeight)), 1.0f);
	const float Width = ArtWidth * Scale;
	const float Height = ArtHeight * Scale;
	const float X = FMath::FloorToFloat((Canvas->ClipX - Width) * 0.5f);
	const float Y = FMath::FloorToFloat((Canvas->ClipY - Height) * 0.5f);
	const float Seconds = GetWorld() ? GetWorld()->GetRealTimeSeconds() : 0.0f;
	// Art pixels a second each layer drifts (the sky and the island stand still).
	static const float Drift[] = { 0.0f, 2.5f, 0.0f, 7.0f };
	for (int32 Index = 0; Index < MenuLayers.Num(); ++Index)
	{
		if (!MenuLayers[Index])
		{
			continue;
		}
		const float Offset = FMath::FloorToFloat(FMath::Fmod(Seconds * Drift[Index], ArtWidth)) * Scale;
		DrawTexture(MenuLayers[Index], X - Offset, Y, Width, Height, 0.0f, 0.0f, 1.0f, 1.0f, FLinearColor::White, BLEND_Translucent);
		if (Offset > 0.0f)
		{
			DrawTexture(MenuLayers[Index], X - Offset + Width, Y, Width, Height, 0.0f, 0.0f, 1.0f, 1.0f, FLinearColor::White, BLEND_Translucent);
		}
	}
	// Stars twinkle: a few pixels of the sky light up and fade, each in its own rhythm.
	for (int32 Star = 0; Star < 24; ++Star)
	{
		const float Glow = FMath::Max(FMath::Sin(Seconds * (0.7f + Star * 0.13f) + Star * 2.1f), 0.0f);
		const float StarX = X + FMath::Fmod(Star * 197.0f, ArtWidth) * Scale;
		const float StarY = Y + FMath::Fmod(Star * 61.0f, ArtHeight * 0.6f) * Scale;
		DrawRect(FLinearColor(0.8f, 0.85f, 1.0f, Glow), StarX, StarY, Scale, Scale);
	}
}

void AHUD_AF::DrawFlag(const FString& Code, float X, float Y, int32 Pixel)
{
	// 15 x 9 pixel flags beside the language (owner, 2026-11-09), on the font's own pixel grid.
	const FLinearColor White(0.95f, 0.95f, 0.95f);
	const FLinearColor Red(0.78f, 0.06f, 0.12f);
	const FLinearColor Blue(0.0f, 0.14f, 0.5f);
	const FLinearColor RussianBlue(0.0f, 0.22f, 0.65f);
	for (int32 Row = 0; Row < 9; ++Row)
	{
		for (int32 Column = 0; Column < 15; ++Column)
		{
			FLinearColor Color = White;
			if (Code == TEXT("ru"))
			{
				// White, blue, red.
				Color = Row < 3 ? White : Row < 6 ? RussianBlue : Red;
			}
			else
			{
				// The flag of the United Kingdom for English: blue field, white and red diagonals, white cross with a red one.
				const float U = (Column + 0.5f) / 15.0f;
				const float V = (Row + 0.5f) / 9.0f;
				const float Diagonal = FMath::Min(FMath::Abs(V - U), FMath::Abs(V - (1.0f - U)));
				Color = Diagonal < 0.05f ? Red : Diagonal < 0.12f ? White : Blue;
				if (FMath::Abs(Column - 7) <= 1 || FMath::Abs(Row - 4) <= 1)
				{
					Color = White;
				}
				if (Column == 7 || Row == 4)
				{
					Color = Red;
				}
			}
			DrawRect(Color, X + Column * Pixel, Y + Row * Pixel, Pixel, Pixel);
		}
	}
}

int32 AHUD_AF::GetMenuTextScale(float WindowWidth, float Margin) const
{
	// The settings tabs are the widest thing that must stay on one row (owner, 2026-11-09: the Russian tabs went into two rows).
	for (int32 Scale = TextScale * 2; Scale > TextScale; --Scale)
	{
		float Row = 0.0f;
		for (int32 Tab = 0; Tab < FMenu_AF::GetSettingsTabCount(); ++Tab)
		{
			Row += MeasurePixelText(FMenu_AF::GetSettingsTabName(Tab), Scale) + 6.0f * Scale;
		}
		if (Row <= WindowWidth - 2.0f * Margin)
		{
			return Scale;
		}
	}
	return TextScale;
}

void AHUD_AF::DrawMenu()
{
	APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	if (!PlayerController || !PlayerController->GetMenu().IsOpen())
	{
		bMenuShown = false;
		return;
	}
	// A slider under a held mouse button follows the mouse (here, not in the controller's tick: the pause menu stops that one).
	PlayerController->UpdateSliderDrag();
	// The menu has its own window under the cursor (what a setting does); the game's one was drawn under the menu already.
	PendingTooltip = FHudTooltip_AF();
	FMenu_AF& Menu = PlayerController->GetMenu();
	const EMenuPage_AF Page = Menu.GetPage();
	const bool bTitle = Page == EMenuPage_AF::Title;
	const float U = Unit;
	const float Margin = 8.0f * U;
	const TArray<FMenuItem_AF>& Items = Menu.GetItems();
	const bool bScroll = Items.Num() > FMenu_AF::VisibleLines;
	const int32 First = bScroll ? Menu.GetFirstVisible() : 0;
	const int32 Last = bScroll ? FMath::Min(First + FMenu_AF::VisibleLines, Items.Num()) : Items.Num();
	const bool bTabs = Menu.HasTabs() && Menu.GetTabCount() > 0;

	// One width for every page and every language: it follows the screen only, never the words. In the main menu the window
	// stands on the left, so the island of the picture stays in sight.
	const bool bLeftLayout = !Menu.IsInGame() && Canvas->ClipX > Canvas->ClipY * 1.2f;
	const float Width = Snap(FMath::Clamp(Canvas->ClipX * 0.6f, FMath::Min(320.0f * U, Canvas->ClipX - 16.0f * U), Canvas->ClipX - 16.0f * U));
	const float X = Snap(bLeftLayout ? Canvas->ClipX * 0.04f : (Canvas->ClipX - Width) * 0.5f);
	// A long list keeps a scroll bar at its right edge (owner, 2026-11-16): the lines give it room.
	const float ScrollGutter = bScroll ? 9.0f * U : 0.0f;
	const float Inner = Width - 2.0f * Margin - 8.0f * U - ScrollGutter;
	const float TextLeft = X + Margin + 4.0f * U;
	const float TextRight = X + Width - Margin - 4.0f * U - ScrollGutter;

	// One text size for everything on every page (owner, 2026-11-09): lines, values, details, tabs and hints. Only the page
	// title and the name of the game keep their own sizes. What does not fit is wrapped, never written smaller.
	const int32 S = GetMenuTextScale(Width, Margin);
	const float Line = 18.0f * S;
	const float Gap = 7.0f * S;
	const int32 TitleScale = TextScale * 2;
	const float ArrowWidth = MeasurePixelText(TEXT("<"), S);

	// The value of a line as written: a key gets the player's key names.
	const auto ValueText = [](const FMenuItem_AF& Item)
	{
		return Item.bKeyValue ? HudText_AF::KeyCap(Item.Value.ToString()) : Item.Value.ToString();
	};
	// The settings of the page share one value column, so their arrows stand one under the other; a slider's bar fills the
	// same column (owner, 2026-11-16: the bar stands beside the setting's name, not under the whole line).
	float MostValue = 0.0f;
	bool bAnySlider = false;
	for (const FMenuItem_AF& Item : Items)
	{
		if (Item.bAdjustable && !Item.bSlider)
		{
			MostValue = FMath::Max(MostValue, MeasurePixelText(ValueText(Item), S) + (Item.Flag.IsEmpty() ? 0.0f : 18.0f * S));
		}
		bAnySlider |= Item.bSlider;
	}
	const float ArrowSpan = FMath::Max(2.0f * ArrowWidth + 2.0f * Gap + MostValue, bAnySlider ? 120.0f * S : 0.0f);

	// Each shown line: its label and detail cut into rows that fit, and its height.
	struct FRowLook
	{
		TArray<FString> Label;
		TArray<FString> Detail;
		float Height = 0.0f;
		bool bCentered = false;
	};
	TArray<FRowLook> Looks;
	Looks.SetNum(Items.Num());
	float RowsHeight = 0.0f;
	for (int32 Index = First; Index < Last; ++Index)
	{
		const FMenuItem_AF& Item = Items[Index];
		FRowLook& Look = Looks[Index];
		float RightPart = 0.0f;
		if (Item.bAdjustable || Item.bSlider)
		{
			RightPart = ArrowSpan;
		}
		else if (!Item.Value.IsEmpty())
		{
			RightPart = MeasurePixelText(ValueText(Item), S);
		}
		// Profiles keep to the left edge, chosen or not, so their lines stand one under the other.
		Look.bCentered = RightPart <= 0.0f && Item.Command != EMenuCommand_AF::OpenProfile;
		const float Room = FMath::Max(Inner - (Look.bCentered ? 0.0f : RightPart + 10.0f * U), 40.0f * S);
		const FString Label = Item.Label.ToString();
		Look.Label = MeasurePixelText(Label, S) <= Room ? TArray<FString>{ Label } : WrapPixelText(Label, Room, S);
		if (!Item.Detail.IsEmpty())
		{
			const FString Detail = Item.Detail.ToString();
			Look.Detail = MeasurePixelText(Detail, S) <= Inner ? TArray<FString>{ Detail } : WrapPixelText(Detail, Inner, S);
		}
		Look.Height = Snap(FMath::Max(Look.Label.Num(), 1) * Line + Look.Detail.Num() * Line + (Look.Detail.IsEmpty() ? 6.0f : 9.0f) * U);
		RowsHeight += Look.Height;
	}
	// A page with tabs keeps the height of its fullest tab, so the window stands still when the tab changes.
	const float StandardRow = Snap(Line + 6.0f * U);
	const float RowsRoom = bTabs ? FMath::Max(RowsHeight, Menu.GetMostTabLines() * StandardRow) : RowsHeight;

	const FText Title = Menu.GetTitle();
	const FString Hint = Menu.GetHint(UsesGamepadPrompts()).ToString();
	const TArray<FString> HintLines = MeasurePixelText(Hint, S) <= Width - 2.0f * Margin ? TArray<FString>{ Hint } : WrapPixelText(Hint, Width - 2.0f * Margin, S);
	const float TabsHeight = bTabs ? Line + 6.0f * U : 0.0f;
	const float TitleHeight = Title.IsEmpty() ? 0.0f : 18.0f * TitleScale + 6.0f * U + TabsHeight;
	const float Height = Snap(Margin + TitleHeight + RowsRoom + 6.0f * U + HintLines.Num() * Line + Margin);

	// The main menu and its pages stand over a pixel-art Interworld; the pause menu over the dimmed game.
	if (!Menu.IsInGame())
	{
		DrawMenuBackground();
	}
	else
	{
		DrawRect(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), 0.0f, 0.0f, Canvas->ClipX, Canvas->ClipY);
	}

	float Top = 4.0f * U;
	if (bTitle)
	{
		// The name of the game, large, over the menu; smaller when the screen is low.
		int32 LogoScale = TextScale * 5;
		if (Canvas->ClipY * 0.06f + 18.0f * LogoScale + 10.0f * U + Height > Canvas->ClipY)
		{
			LogoScale = TextScale * 3;
		}
		const float LogoY = Snap(FMath::Max(FMath::Min(Canvas->ClipY * 0.14f, Canvas->ClipY - Height - 18.0f * LogoScale - 10.0f * U), 4.0f * U));
		DrawPixelText(TEXT("AFTERFORM"), bLeftLayout ? X + Width * 0.5f : Canvas->ClipX * 0.5f, LogoY, HUDStyle_AF::Gold, LogoScale, ETextAlign::Center);
		Top = LogoY + 18.0f * LogoScale + 6.0f * U;
	}
	const float TargetTop = bTitle ? FMath::Max(Top, (Canvas->ClipY - Height) * 0.5f) : FMath::Max((Canvas->ClipY - Height) * 0.5f, 4.0f * U);

	// The window slides to the new page's size instead of jumping (owner, 2026-11-09); a new page or tab fades its lines in.
	const double Now = FPlatformTime::Seconds();
	const float Delta = bMenuShown ? FMath::Clamp(float(Now - LastMenuFrame), 0.0f, 0.1f) : 0.0f;
	LastMenuFrame = Now;
	if (!bMenuShown)
	{
		ShownMenuTop = TargetTop;
		ShownMenuHeight = Height;
		bMenuShown = true;
	}
	else
	{
		const float Blend = 1.0f - FMath::Exp(-20.0f * Delta);
		ShownMenuTop = FMath::Abs(ShownMenuTop - TargetTop) < 0.5f ? TargetTop : FMath::Lerp(ShownMenuTop, TargetTop, Blend);
		ShownMenuHeight = FMath::Abs(ShownMenuHeight - Height) < 0.5f ? Height : FMath::Lerp(ShownMenuHeight, Height, Blend);
	}
	if (ShownMenuPage != int32(Page))
	{
		ShownMenuPage = int32(Page);
		ShownMenuTab = Menu.GetTab();
		MenuPageSince = Now;
		MenuLinesSince = Now;
	}
	else if (bTabs && ShownMenuTab != Menu.GetTab())
	{
		ShownMenuTab = Menu.GetTab();
		MenuLinesSince = Now;
	}
	const float PageFade = FMath::Clamp(float(Now - MenuPageSince) / 0.14f, 0.0f, 1.0f);
	const float LinesFade = FMath::Clamp(float(Now - MenuLinesSince) / 0.14f, 0.0f, 1.0f);

	const float FrameTop = Snap(ShownMenuTop);
	const float FrameHeight = Snap(ShownMenuHeight);
	DrawFrame(X, FrameTop, Width, FrameHeight, HUDStyle_AF::Gold, FLinearColor(0.03f, 0.025f, 0.045f, bTitle ? 0.85f : 0.95f));
	// The hints keep to the bottom edge, the lines to the top: a growing window shows its lines as it opens.
	const float HintTop = Snap(FrameTop + FrameHeight - Margin - HintLines.Num() * Line);
	float Y = FrameTop + Margin;

	// The mouse picks the line under it, but only when it moves: the keys and the wheel keep their pick otherwise.
	float MouseX = -1.0f;
	float MouseY = -1.0f;
	const bool bMouse = PlayerController->GetMousePosition(MouseX, MouseY);
	const bool bMouseMoved = bMouse && !FVector2D(MouseX, MouseY).Equals(LastMenuMouse, 2.0f);
	if (bMouseMoved || !bMouse)
	{
		LastMenuMouse = FVector2D(MouseX, MouseY);
	}
	const FVector2D Mouse(MouseX, MouseY);

	Menu.TabBoxes.Init(FBox2D(ForceInit), Menu.GetTabCount());
	DrawOpacity = PageFade;
	if (!Title.IsEmpty())
	{
		// A long title (a long nickname) is cut to the window.
		FString TitleText = Title.ToString();
		while (TitleText.Len() > 4 && MeasurePixelText(TitleText, TitleScale) > Width - 2.0f * Margin)
		{
			TitleText.LeftChopInline(1);
		}
		DrawPixelText(TitleText, X + Width * 0.5f, Y, HUDStyle_AF::Gold, TitleScale, ETextAlign::Center);
		if (bTabs)
		{
			// The tabs share one row: each takes its name's width and an even share of the room left (owner, 2026-11-09).
			const int32 Count = Menu.GetTabCount();
			const float Room = Width - 2.0f * Margin;
			float Names = 0.0f;
			for (int32 Tab = 0; Tab < Count; ++Tab)
			{
				Names += MeasurePixelText(Menu.GetTabName(Tab), S);
			}
			const float Share = FMath::Max(Room - Names, 0.0f) / Count;
			const float TabY = Y + 18.0f * TitleScale + 4.0f * U;
			float Left = X + Margin;
			for (int32 Tab = 0; Tab < Count; ++Tab)
			{
				const FString Name = Menu.GetTabName(Tab);
				const float NameWidth = MeasurePixelText(Name, S);
				const float Right = Left + NameWidth + Share;
				const FBox2D Box(FVector2D(Left, TabY - U), FVector2D(Right, TabY + Line));
				Menu.TabBoxes[Tab] = Box;
				const bool bShown = Tab == Menu.GetTab();
				const bool bHover = bMouse && Box.IsInside(Mouse);
				const float Center = Snap((Left + Right) * 0.5f);
				DrawPixelText(Name, Center, TabY, bShown ? HUDStyle_AF::Gold : bHover ? HUDStyle_AF::Text : HUDStyle_AF::Dim, S, ETextAlign::Center);
				if (bShown)
				{
					DrawRect(HUDStyle_AF::Gold, Snap(Center - NameWidth * 0.5f), TabY + Line - U, NameWidth, U);
				}
				Left = Right;
			}
		}
		Y += TitleHeight;
	}

	Menu.ItemBoxes.Init(FBox2D(ForceInit), Items.Num());
	Menu.SliderBoxes.Init(FBox2D(ForceInit), Items.Num());
	Menu.LeftArrowBoxes.Init(FBox2D(ForceInit), Items.Num());
	Menu.RightArrowBoxes.Init(FBox2D(ForceInit), Items.Num());
	DrawOpacity = FMath::Min(PageFade, LinesFade);
	const float RowsTop = Y;
	for (int32 Index = First; Index < Last; ++Index)
	{
		const FMenuItem_AF& Item = Items[Index];
		const FRowLook& Look = Looks[Index];
		const float RowTop = Y;
		const float Row = Look.Height;
		// A line the sliding window does not hold yet waits.
		if (RowTop + Row > HintTop - 4.0f * U)
		{
			break;
		}
		const FBox2D Box(FVector2D(X + U, RowTop), FVector2D(X + Width - U, RowTop + Row));
		Menu.ItemBoxes[Index] = Box;
		if (bMouseMoved && Item.bEnabled && Box.IsInside(Mouse))
		{
			Menu.Select(Index);
		}
		const bool bPicked = Index == Menu.GetSelected();
		const FLinearColor Color = !Item.bEnabled ? HUDStyle_AF::Shaded(HUDStyle_AF::Dim, 0.7f) : bPicked ? HUDStyle_AF::Gold : HUDStyle_AF::Text;
		if (bPicked && Item.bEnabled)
		{
			DrawFrame(X + Margin * 0.5f, RowTop, Width - Margin - ScrollGutter, Row - 2.0f * U, HUDStyle_AF::SlotBorder, FLinearColor(0.12f, 0.1f, 0.16f, 0.95f));
		}
		const float TextY = RowTop + 3.0f * U;
		if (Item.bSlider)
		{
			// The bar of a slider fills the value column beside the setting's name (owner, 2026-11-16), filled to the setting with
			// the value written on it. A press anywhere on the bar puts the value there, and it follows the mouse while held.
			const float BarX = Snap(TextRight - ArrowSpan);
			const float BarWidth = Snap(ArrowSpan);
			const float BarTop = Snap(RowTop + U);
			const float BarHeight = Snap(Row - 4.0f * U);
			const bool bDragged = PlayerController->GetDraggedSlider() == Index;
			const FLinearColor Edge = bPicked || bDragged ? HUDStyle_AF::Gold : HUDStyle_AF::SlotBorder;
			DrawFrame(BarX, BarTop, BarWidth, BarHeight, Edge, FLinearColor(0.045f, 0.04f, 0.065f, 0.98f));
			const float Room = BarWidth - 4.0f * U;
			const float Filled = Snap(Room * FMath::Clamp(Item.SliderFraction, 0.0f, 1.0f));
			const FLinearColor Fill = bPicked || bDragged ? FLinearColor(0.42f, 0.3f, 0.1f, 1.0f) : FLinearColor(0.16f, 0.3f, 0.32f, 1.0f);
			DrawRect(Fill, BarX + 2.0f * U, BarTop + 2.0f * U, Filled, BarHeight - 4.0f * U);
			// The handle: a bright bar at the end of the fill, a little taller than it.
			const float HandleX = Snap(FMath::Clamp(BarX + 2.0f * U + Filled - U, BarX + 2.0f * U, BarX + BarWidth - 4.0f * U));
			DrawRect(bPicked || bDragged ? HUDStyle_AF::Text : HUDStyle_AF::Soul, HandleX, BarTop + U, 2.0f * U, BarHeight - 2.0f * U);
			Menu.SliderBoxes[Index] = FBox2D(FVector2D(BarX + 2.0f * U, BarTop), FVector2D(BarX + BarWidth - 2.0f * U, BarTop + BarHeight));
		}
		for (int32 Part = 0; Part < Look.Label.Num(); ++Part)
		{
			if (Look.bCentered)
			{
				DrawPixelText(Look.Label[Part], X + Width * 0.5f, TextY + Part * Line, Color, S, ETextAlign::Center);
			}
			else
			{
				DrawPixelText(Look.Label[Part], TextLeft, TextY + Part * Line, Color, S);
			}
		}

		const FLinearColor ValueColor = bPicked ? HUDStyle_AF::Gold : HUDStyle_AF::Soul;
		if (Item.bSlider)
		{
			DrawPixelText(ValueText(Item), Snap(TextRight - ArrowSpan * 0.5f), TextY, bPicked ? HUDStyle_AF::Text : ValueColor, S, ETextAlign::Center);
		}
		else if (Item.bAdjustable)
		{
			// "<  value  >": the arrows change the setting (owner, 2026-11-09), the value sits in the middle of the column.
			const float RightArrowLeft = TextRight - ArrowWidth;
			const float LeftArrowLeft = TextRight - ArrowSpan;
			const FBox2D RightBox(FVector2D(RightArrowLeft - Gap, RowTop), FVector2D(X + Width - U - ScrollGutter, RowTop + Row));
			const FBox2D LeftBox(FVector2D(LeftArrowLeft - Gap, RowTop), FVector2D(LeftArrowLeft + ArrowWidth + Gap, RowTop + Row));
			Menu.LeftArrowBoxes[Index] = LeftBox;
			Menu.RightArrowBoxes[Index] = RightBox;
			const bool bLeftHover = bMouse && LeftBox.IsInside(Mouse);
			const bool bRightHover = bMouse && RightBox.IsInside(Mouse);
			DrawPixelText(TEXT("<"), LeftArrowLeft, TextY, bLeftHover ? HUDStyle_AF::Text : ValueColor, S);
			DrawPixelText(TEXT(">"), RightArrowLeft, TextY, bRightHover ? HUDStyle_AF::Text : ValueColor, S);
			const FString Value = ValueText(Item);
			const float Middle = Snap(TextRight - ArrowSpan * 0.5f);
			if (!Item.Flag.IsEmpty())
			{
				// The flag before the language's name.
				const float Whole = 18.0f * S + MeasurePixelText(Value, S);
				const float Start = Snap(Middle - Whole * 0.5f);
				DrawFlag(Item.Flag, Start, Snap(TextY + (14.0f * S - 9.0f * S) * 0.5f), S);
				DrawPixelText(Value, Start + 18.0f * S, TextY, ValueColor, S);
			}
			else
			{
				DrawPixelText(Value, Middle, TextY, ValueColor, S, ETextAlign::Center);
			}
		}
		else if (!Item.Value.IsEmpty())
		{
			DrawPixelText(ValueText(Item), TextRight, TextY, ValueColor, S, ETextAlign::Right);
		}
		const float DetailY = TextY + FMath::Max(Look.Label.Num(), 1) * Line;
		for (int32 Part = 0; Part < Look.Detail.Num(); ++Part)
		{
			if (Look.bCentered)
			{
				DrawPixelText(Look.Detail[Part], X + Width * 0.5f, DetailY + Part * Line, HUDStyle_AF::Dim, S, ETextAlign::Center);
			}
			else
			{
				DrawPixelText(Look.Detail[Part], TextLeft, DetailY + Part * Line, HUDStyle_AF::Dim, S);
			}
		}
		// What the setting does (owner, 2026-11-12): Left Alt held and the mouse on the line, or LT held on a gamepad for the
		// picked line. The window opens above the line.
		if (!Item.Help.IsEmpty() && PlayerController->IsDescribeHeld() && (UsesGamepadPrompts() ? bPicked : (bMouse && Box.IsInside(Mouse))))
		{
			PendingTooltip = FHudTooltip_AF();
			PendingTooltip.Title = Item.Label.ToString();
			PendingTooltip.TitleColor = HUDStyle_AF::Gold;
			PendingTooltip.Body = Item.Help.ToString();
			PendingTooltip.Anchor = FVector2D(X + Margin, RowTop);
			PendingTooltip.bValid = true;
		}
		Y += Row;
	}

	// The scroll bar of a long list (owner, 2026-11-16: the scroll is seen, its two arrows are of one size): an arrow up, the
	// track with a thumb as long as the share of the list in view, an arrow down. The arrows are drawn, not letters, so they
	// are mirror images; an arrow with nothing more that way is dim.
	Menu.ScrollUpBox = FBox2D(ForceInit);
	Menu.ScrollDownBox = FBox2D(ForceInit);
	Menu.ScrollTrackBox = FBox2D(ForceInit);
	if (bScroll && Y > RowsTop + 20.0f * U)
	{
		const float BarLeft = Snap(X + Width - Margin * 0.5f - 8.0f * U);
		const float BarWidth = 7.0f * U;
		const float ArrowHeight = 4.0f * U;
		const float BarTop = Snap(RowsTop + U);
		const float BarBottom = Snap(Y - 3.0f * U);
		// Rows of 1, 3, 5, 7 UI pixels: a triangle on the pixel grid, the same both ways.
		const auto DrawArrow = [&](float Top, bool bUp, bool bLit, bool bHover)
		{
			const FLinearColor ArrowColor = !bLit ? HUDStyle_AF::Shaded(HUDStyle_AF::Dim, 0.5f) : bHover ? HUDStyle_AF::Text : HUDStyle_AF::Gold;
			for (int32 Step = 0; Step < 4; ++Step)
			{
				const float RowY = bUp ? Top + Step * U : Top + (3 - Step) * U;
				DrawRect(ArrowColor, BarLeft + (3 - Step) * U, RowY, (2 * Step + 1) * U, U);
			}
		};
		const FBox2D UpBox(FVector2D(BarLeft - U, BarTop - U), FVector2D(BarLeft + BarWidth + U, BarTop + ArrowHeight + U));
		const FBox2D DownBox(FVector2D(BarLeft - U, BarBottom - ArrowHeight - U), FVector2D(BarLeft + BarWidth + U, BarBottom + U));
		Menu.ScrollUpBox = UpBox;
		Menu.ScrollDownBox = DownBox;
		DrawArrow(BarTop, true, First > 0, bMouse && UpBox.IsInside(Mouse));
		DrawArrow(BarBottom - ArrowHeight, false, Last < Items.Num(), bMouse && DownBox.IsInside(Mouse));
		const float TrackTop = BarTop + ArrowHeight + 2.0f * U;
		const float TrackHeight = Snap(BarBottom - ArrowHeight - 2.0f * U - TrackTop);
		if (TrackHeight > 4.0f * U)
		{
			Menu.ScrollTrackBox = FBox2D(FVector2D(BarLeft - U, TrackTop), FVector2D(BarLeft + BarWidth + U, TrackTop + TrackHeight));
			// The track: a dark groove between two thin rails; the thumb: as long as the share of the list in view.
			DrawRect(HUDStyle_AF::SlotBorder, BarLeft + U, TrackTop, U, TrackHeight);
			DrawRect(HUDStyle_AF::SlotBorder, BarLeft + 5.0f * U, TrackTop, U, TrackHeight);
			DrawRect(HUDStyle_AF::Ink, BarLeft + 2.0f * U, TrackTop, 3.0f * U, TrackHeight);
			const float Shown = float(FMenu_AF::VisibleLines) / FMath::Max(Items.Num(), 1);
			const float ThumbHeight = Snap(FMath::Max(TrackHeight * Shown, 4.0f * U));
			const float Hidden = FMath::Max(Items.Num() - FMenu_AF::VisibleLines, 1);
			const float ThumbTop = Snap(TrackTop + (TrackHeight - ThumbHeight) * FMath::Clamp(First / Hidden, 0.0f, 1.0f));
			const bool bTrackHover = bMouse && Menu.ScrollTrackBox.IsInside(Mouse);
			DrawRect(bTrackHover ? HUDStyle_AF::Text : HUDStyle_AF::Gold, BarLeft + 2.0f * U, ThumbTop, 3.0f * U, ThumbHeight);
		}
	}

	DrawOpacity = PageFade;
	float HintY = HintTop;
	for (const FString& HintLine : HintLines)
	{
		DrawPixelText(HintLine, X + Width * 0.5f, HintY, HUDStyle_AF::Dim, S, ETextAlign::Center);
		HintY += Line;
	}
	DrawOpacity = 1.0f;
	if (PendingTooltip.bValid)
	{
		DrawTooltip();
		LastTooltip = PendingTooltip;
	}
}

void AHUD_AF::DrawBuildLabel()
{
	// ProjectVersion is "0.1.N" (DefaultGame.ini), its last number is the build.
	FString Version = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
	FString Build = Version;
	Version.Split(TEXT("."), nullptr, &Build, ESearchCase::IgnoreCase, ESearchDir::FromEnd);
	const FString Label = FText::Format(LOCTEXT("BuildLabel", "Build {0}"), FText::FromString(Build)).ToString();
	const float Margin = 2.0f * Unit;
	DrawPixelText(Label, Canvas->ClipX - Margin, Canvas->ClipY - Margin - 14.0f * TextScale, HUDStyle_AF::Faded(HUDStyle_AF::Dim, 0.7f), TextScale, ETextAlign::Right, false);
}

// ---------------------------------------------------------------------------------------------------------------------
// Compass and pings
// ---------------------------------------------------------------------------------------------------------------------

void AHUD_AF::DrawCompass(const AHeroCharacter_AF* Hero)
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController)
	{
		return;
	}

	const float U = Unit;
	const float Width = 160.0f * U;
	const float Height = 12.0f * U;
	const float X = Snap((Canvas->ClipX - Width) * 0.5f);
	const float Y = 4.0f * U;
	const float CenterX = X + Width * 0.5f;
	const float InnerWidth = Width - 8.0f * U;
	const float PixelsPerDegree = InnerWidth / CompassSpan;
	const float Heading = PlayerController->PlayerCameraManager ? PlayerController->PlayerCameraManager->GetCameraRotation().Yaw : PlayerController->GetControlRotation().Yaw;
	const float TextY = Y + FMath::FloorToFloat((Height - 14.0f * TextScale) * 0.5f);

	DrawFrame(X, Y, Width, Height, HUDStyle_AF::PanelBorder, HUDStyle_AF::PanelFill);

	// Headings every 15 degrees: letters for the 8 directions, short ticks between. North is world +X.
	// Translated letters (Russian С, СВ, В...); built each frame so a language switch shows at once.
	const FText DirectionNames[] = {
		LOCTEXT("CompassN", "N"), LOCTEXT("CompassNE", "NE"), LOCTEXT("CompassE", "E"), LOCTEXT("CompassSE", "SE"),
		LOCTEXT("CompassS", "S"), LOCTEXT("CompassSW", "SW"), LOCTEXT("CompassW", "W"), LOCTEXT("CompassNW", "NW") };
	const int32 FirstStep = FMath::CeilToInt((Heading - CompassSpan * 0.5f) / 15.0f);
	const int32 LastStep = FMath::FloorToInt((Heading + CompassSpan * 0.5f) / 15.0f);
	for (int32 Step = FirstStep; Step <= LastStep; ++Step)
	{
		const int32 Degrees = Step * 15;
		const float PosX = Snap(CenterX + (Degrees - Heading) * PixelsPerDegree);
		const int32 Normalized = ((Degrees % 360) + 360) % 360;
		if (Normalized % 45 == 0)
		{
			const bool bCardinal = Normalized % 90 == 0;
			DrawPixelText(DirectionNames[Normalized / 45].ToString(), PosX, TextY, bCardinal ? HUDStyle_AF::Gold : HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		}
		else
		{
			DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Dim, DrawOpacity), PosX, Y + Height - 5.0f * U, U, 2.0f * U);
		}
	}

	// Heading notch under the strip.
	DrawRect(HUDStyle_AF::Gold, Snap(CenterX) - U, Y + Height, 3.0f * U, U);
	DrawRect(HUDStyle_AF::Gold, Snap(CenterX), Y + Height + U, U, U);

	const FVector Origin = Hero->GetActorLocation();
	const int32 IconSize = 16 * FMath::Max(1, Unit / 2);
	const float LabelHeight = 16.0f * TextScale;

	// Distance labels under the strip; a label that would overlap an earlier one moves one row down.
	TArray<FVector2D> UsedLabels;
	auto DrawMarkerLabel = [&](const FString& Label, float PosX, const FLinearColor& Color)
	{
		const float HalfWidth = MeasurePixelText(Label, TextScale) * 0.5f + U;
		int32 Row = 0;
		for (bool bOverlap = true; bOverlap && Row < 3; )
		{
			bOverlap = false;
			for (const FVector2D& Used : UsedLabels)
			{
				if (FMath::RoundToInt(Used.Y) == Row && FMath::Abs(Used.X - PosX) < HalfWidth * 2.0f)
				{
					bOverlap = true;
					++Row;
					break;
				}
			}
		}
		UsedLabels.Add(FVector2D(PosX, Row));
		DrawPixelText(Label, PosX, Y + Height + 3.0f * U + Row * LabelHeight, Color, TextScale, ETextAlign::Center);
	};

	// Places a marker on the strip: returns its X; markers outside the span stick to the ends with an arrow.
	auto PlaceMarker = [&](const FVector& Location, bool& bOutEdge) -> float
	{
		const float Yaw = (Location - Origin).Rotation().Yaw;
		float Delta = FMath::FindDeltaAngleDegrees(Heading, Yaw);
		bOutEdge = FMath::Abs(Delta) > CompassSpan * 0.5f;
		Delta = FMath::Clamp(Delta, -CompassSpan * 0.5f, CompassSpan * 0.5f);
		return Snap(CenterX + Delta * PixelsPerDegree);
	};
	auto DrawEdgeArrow = [&](float PosX, bool bRight, const FLinearColor& Color)
	{
		const float Direction = bRight ? 1.0f : -1.0f;
		const float TipX = PosX + Direction * (IconSize * 0.5f + 2.0f * U);
		DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), TipX, Y + Height * 0.5f - U, U, 3.0f * U);
		DrawRect(HUDStyle_AF::Faded(Color, DrawOpacity), TipX + Direction * U, Y + Height * 0.5f, U, U);
	};

	// The goal of the dimension, then its exit: the way never has to be guessed (GDD 11.4: seen from afar, with a marker).
	for (TActorIterator<ADimensionGoal_AF> It(GetWorld()); It; ++It)
	{
		if (It->GetPhase() != EGoalPhase_AF::Inactive)
		{
			bool bEdge = false;
			const float PosX = PlaceMarker(It->GetMarker(), bEdge);
			DrawDiamond(PosX, Y + Height * 0.5f, 3, HUDStyle_AF::Gold);
			if (bEdge)
			{
				DrawEdgeArrow(PosX, PosX > CenterX, HUDStyle_AF::Gold);
			}
			DrawMarkerLabel(FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(FVector::Dist2D(Origin, It->GetMarker()) / 100.0f))).ToString(), PosX, HUDStyle_AF::Gold);
		}
	}

	// The Abyss: no automatic portal markers (owner, 2026-11-09, fourth round: the portals are searched for). Only the portals the
	// players marked themselves: a team mark in the color of the player who set it, a personal one in white.
	for (const FPortalMark_AF& Mark : GatherPortalMarks())
	{
		bool bEdge = false;
		const float PosX = PlaceMarker(Mark.Location, bEdge);
		DrawDiamond(PosX, Y + Height * 0.5f, 3, Mark.Color);
		if (bEdge)
		{
			DrawEdgeArrow(PosX, PosX > CenterX, Mark.Color);
		}
		DrawMarkerLabel(FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(FVector::Dist2D(Origin, Mark.Location) / 100.0f))).ToString(), PosX, Mark.Color);
	}

	// Allies: a small diamond in the player's color with their initial (GDD 21.12).
	if (const AGameStateBase* GameState = GetWorld()->GetGameState())
	{
		for (const APlayerState* Other : GameState->PlayerArray)
		{
			const APawn* OtherPawn = Other ? Other->GetPawn() : nullptr;
			if (!OtherPawn || OtherPawn == Hero)
			{
				continue;
			}
			bool bEdge = false;
			const float PosX = PlaceMarker(OtherPawn->GetActorLocation(), bEdge);
			const FLinearColor Color = APingMarker_AF::GetPlayerColor(Other->GetPlayerId());
			DrawDiamond(PosX, Y + Height * 0.5f, 2, Color);
			DrawMarkerLabel(Other->GetPlayerName().Left(1).ToUpper(), PosX, Color);
		}
	}

	// Shells of fallen heroes: soul icon and distance.
	for (TActorIterator<ASoulShell_AF> It(GetWorld()); It; ++It)
	{
		if (!It->GetOwnerHero())
		{
			continue;
		}
		bool bEdge = false;
		const float PosX = PlaceMarker(It->GetActorLocation(), bEdge);
		DrawIcon(TEXT("Soul"), PosX - IconSize * 0.5f, Y + (Height - IconSize) * 0.5f, IconSize);
		const int32 Meters = FMath::RoundToInt(FVector::Dist2D(Origin, It->GetActorLocation()) / 100.0f);
		DrawMarkerLabel(FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(Meters)).ToString(), PosX, HUDStyle_AF::Soul);
	}

	// Pings: far = direction and type only, medium = plus distance, close = bright (GDD 21.8).
	for (TActorIterator<APingMarker_AF> It(GetWorld()); It; ++It)
	{
		const APingMarker_AF* Ping = *It;
		bool bEdge = false;
		const float PosX = PlaceMarker(Ping->GetActorLocation(), bEdge);
		const float Distance = FVector::Dist2D(Origin, Ping->GetActorLocation());
		const bool bFar = Distance > PingMediumDistance;
		const float Fade = FMath::Clamp((Ping->GetLifetime() - Ping->GetAge()) / 1.5f, 0.0f, 1.0f) * (bFar ? 0.6f : 1.0f);
		const FLinearColor Color = HUDStyle_AF::Faded(Ping->GetPingColor(), Fade);

		DrawIcon(Ping->GetTarget() ? TEXT("PingEnemy") : TEXT("Ping"), PosX - IconSize * 0.5f, Y + (Height - IconSize) * 0.5f, IconSize, Color);
		if (bEdge)
		{
			DrawEdgeArrow(PosX, PosX > CenterX, Color);
		}
		if (!bFar)
		{
			DrawMarkerLabel(FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(Distance / 100.0f))).ToString(), PosX, Color);
		}
	}
}

void AHUD_AF::DrawBossBar(const AHeroCharacter_AF* Hero)
{
	// The closest living boss whose arena (aggro range) the hero has entered.
	const AEnemyCharacter_AF* Boss = nullptr;
	float BestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation());
		// A projection of a boss is not a boss of its own (its bar would give the real one away).
		if (It->IsBoss() && !It->IsDecoy() && It->IsAlive() && Distance <= It->GetAggroRange() * 1.1f && Distance < BestDistance)
		{
			Boss = *It;
			BestDistance = Distance;
		}
	}
	if (!Boss)
	{
		return;
	}

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = 200.0f * U;
	const float X = Snap((Canvas->ClipX - Width) * 0.5f);
	float Y = Snap(22.0f * U + LineHeight * 2.0f);
	const bool bAnchored = Boss->GetAnchorsAlive() > 0;
	const FLinearColor Chain(0.55f, 0.75f, 0.95f);

	// A Dimension Guardian says what it is above its name (GDD 15.12: not just a strong enemy, a law of the world).
	if (Boss->IsGuardian())
	{
		DrawPixelText(LOCTEXT("DimensionGuardian", "DIMENSION GUARDIAN").ToString(), Canvas->ClipX * 0.5f, Y - LineHeight, HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
	}

	// Name between two gold seals.
	const FString Name = Boss->GetDisplayName().ToUpper().ToString();
	const float HalfName = MeasurePixelText(Name, TextScale) * 0.5f;
	DrawPixelText(Name, Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Gold, TextScale, ETextAlign::Center);
	DrawDiamond(Canvas->ClipX * 0.5f - HalfName - 6.0f * U, Y + 7.0f * TextScale, 2, HUDStyle_AF::Gold);
	DrawDiamond(Canvas->ClipX * 0.5f + HalfName + 6.0f * U, Y + 7.0f * TextScale, 2, HUDStyle_AF::Gold);
	Y += LineHeight + 3.0f * U;

	// Health in a gold frame; gold marks where the next phases start. Anchored = the fill turns to cold chain blue.
	DrawFrame(X - 3.0f * U, Y - 3.0f * U, Width + 6.0f * U, 12.0f * U, HUDStyle_AF::Gold, FLinearColor(0.04f, 0.03f, 0.02f, 0.7f));
	const float HealthFraction = Boss->GetHealth() / FMath::Max(Boss->GetMaxHealth(), 1.0f);
	DrawPixelBar(X, Y, Width, 4.0f * U, HealthFraction, bAnchored ? Chain : HUDStyle_AF::Health);
	for (int32 Phase = 1; Phase < Boss->GetPhaseCount(); ++Phase)
	{
		const float Mark = Boss->GetPhase(Phase)->StartsBelowHealth;
		DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Gold, DrawOpacity), X + Snap(Width * Mark) - U, Y - 2.0f * U, 2.0f * U, 8.0f * U);
	}
	DrawPixelBar(X, Y + 5.0f * U, Width, U, Boss->GetPosture() / FMath::Max(Boss->GetMaxPosture(), 1.0f), HUDStyle_AF::Posture);
	Y += 12.0f * U;

	// Phase and what to do now.
	if (const FBossPhase_AF* Phase = Boss->GetPhase(Boss->GetCurrentPhase()))
	{
		const FString PhaseText = FString::Printf(TEXT("%d / %d  %s"), Boss->GetCurrentPhase() + 1, Boss->GetPhaseCount(), *Phase->Name.ToUpper().ToString());
		DrawPixelText(PhaseText, X, Y, HUDStyle_AF::Text, TextScale);
	}
	// What to do now, on its own line under the phase (centered).
	Y += LineHeight;

	// Furnace heat of overheating armor (Talos Varlo): fills with every strike; overheated = exposed. Own line.
	if (Boss->HasOverheatingArmor())
	{
		const FLinearColor HeatColor(1.0f, 0.45f, 0.08f);
		const float BarWidth = 80.0f * U;
		const float LabelWidth = MeasurePixelText(LOCTEXT("Furnaces", "FURNACES").ToString(), TextScale) + 4.0f * U;
		const float StartX = Snap((Canvas->ClipX - BarWidth - LabelWidth) * 0.5f);
		DrawPixelText(LOCTEXT("Furnaces", "FURNACES").ToString(), StartX, Y, HeatColor, TextScale);
		DrawPixelBar(StartX + LabelWidth, Y + 3.0f * TextScale, BarWidth, 3.0f * U, Boss->GetHeat() / 100.0f, HeatColor, 0.0f, 1.0f / 3.0f);
		Y += LineHeight;
	}
	if (Boss->IsOverheated())
	{
		const bool bBright = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.5f) < 0.3f;
		DrawPixelText(LOCTEXT("OverheatedStrikeTheFurnace", "OVERHEATED - STRIKE THE FURNACE").ToString(), Canvas->ClipX * 0.5f, Y, bBright ? HUDStyle_AF::Gold : FLinearColor(1.0f, 0.45f, 0.08f), TextScale, ETextAlign::Center);
	}
	else if (Boss->HasOverheatingArmor())
	{
		DrawPixelText(LOCTEXT("ArmoredEveryStrikeHeatsTheFurnaces", "ARMORED: EVERY STRIKE HEATS THE FURNACES").ToString(), Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
	}
	else if (bAnchored)
	{
		// Named after the anchors of the phase ("Chain Anchor", "Chain Link").
		const FBossPhase_AF* Phase = Boss->GetPhase(Boss->GetCurrentPhase());
		const FString AnchorName = Phase && Phase->AnchorData ? Phase->AnchorData->DisplayName.ToUpper().ToString() : FString(LOCTEXT("Anchor", "ANCHOR").ToString());
		const FString AnchorText = FText::Format(LOCTEXT("AnchoredBreak", "ANCHORED: BREAK {0} {1}S"), Boss->GetAnchorsAlive(), FText::FromString(AnchorName)).ToString();
		const bool bBright = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.8f) < 0.55f;
		const float HalfText = MeasurePixelText(AnchorText, TextScale) * 0.5f;
		DrawPixelText(AnchorText, Canvas->ClipX * 0.5f, Y, bBright ? Chain : HUDStyle_AF::Shaded(Chain, 0.6f), TextScale, ETextAlign::Center);
		DrawIcon(TEXT("Lock"), Canvas->ClipX * 0.5f - HalfText - 18.0f * TextScale, Y - 2.0f * TextScale, 16.0f * TextScale, Chain);
	}
	else if (Boss->HasGameplayTag(GameplayTags_AF::StateOpen))
	{
		// The Unbreakable Chain re-forges its links: the window is the only chance to push the phase on.
		DrawPixelText(Boss->DoesPhaseReforge() ? LOCTEXT("ExposedStrikeBeforeTheChainReForges", "EXPOSED - STRIKE BEFORE THE CHAIN RE-FORGES").ToString() : LOCTEXT("ExposedStrikeNow", "EXPOSED - STRIKE NOW").ToString(),
			Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Gold, TextScale, ETextAlign::Center);
	}

	// Traffic signals of the Mother Traffic Core: the lit signals in their colors, and what Network Overload wants.
	if (const uint8 Signals = Boss->GetActiveSignals())
	{
		Y += LineHeight + 2.0f * U;
		struct FSignalLook { ETrafficSignal_AF Signal; FText Text; FLinearColor Color; };
		const FSignalLook Looks[] = {
			{ ETrafficSignal_AF::Red, LOCTEXT("SignalRed", "RED: WALK"), FLinearColor(1.0f, 0.2f, 0.15f) },
			{ ETrafficSignal_AF::Yellow, LOCTEXT("SignalYellow", "YELLOW: LINES"), FLinearColor(1.0f, 0.78f, 0.15f) },
			{ ETrafficSignal_AF::Green, LOCTEXT("SignalGreen", "GREEN: SPEED"), FLinearColor(0.3f, 1.0f, 0.4f) },
		};
		TArray<const FSignalLook*> Lit;
		float SignalsWidth = 0.0f;
		for (const FSignalLook& Look : Looks)
		{
			if (Signals & SignalBit_AF(Look.Signal))
			{
				Lit.Add(&Look);
				SignalsWidth += MeasurePixelText(Look.Text.ToString(), TextScale) + 8.0f * U;
			}
		}
		float SignalX = Snap((Canvas->ClipX - SignalsWidth) * 0.5f);
		for (const FSignalLook* Look : Lit)
		{
			DrawPixelText(Look->Text.ToString(), SignalX, Y, Look->Color, TextScale);
			SignalX += MeasurePixelText(Look->Text.ToString(), TextScale) + 8.0f * U;
		}
		if (Boss->DoesPhaseExposeOnSignal() && !Boss->HasGameplayTag(GameplayTags_AF::StateOpen))
		{
			Y += LineHeight;
			const bool bBroken = Boss->IsSignalViolated();
			DrawPixelText(bBroken ? LOCTEXT("SignalBrokenTheCoreStaysSealed", "SIGNAL BROKEN - THE CORE STAYS SEALED").ToString() : LOCTEXT("SealedCompleteTheSignalCleanly", "SEALED: COMPLETE THE SIGNAL CLEANLY").ToString(),
				Canvas->ClipX * 0.5f, Y, bBroken ? HUDStyle_AF::Danger : HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		}
	}

	// The Amber Domain of the Aspect of Lumar: its law, and the charge of its cascade.
	if (Boss->HasAmberDomain())
	{
		const FLinearColor Amber(1.0f, 0.62f, 0.12f);
		Y += LineHeight + 2.0f * U;
		DrawPixelText(LOCTEXT("AmberDomainARepeatedActionOverloadsItsKe", "AMBER DOMAIN: A REPEATED ACTION OVERLOADS ITS KEY").ToString(), Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Shaded(Amber, 0.85f), TextScale, ETextAlign::Center);
		if (Boss->HasCascade())
		{
			Y += LineHeight;
			if (Boss->IsCascadeFiring())
			{
				const bool bBright = FMath::Fmod(GetWorld()->GetTimeSeconds(), 0.4f) < 0.25f;
				DrawPixelText(LOCTEXT("AmberCascadeDodgeNow", "AMBER CASCADE - DODGE NOW").ToString(), Canvas->ClipX * 0.5f, Y, bBright ? HUDStyle_AF::Danger : Amber, TextScale, ETextAlign::Center);
			}
			else
			{
				const float BarWidth = 80.0f * U;
				const float LabelWidth = MeasurePixelText(LOCTEXT("Cascade", "CASCADE").ToString(), TextScale) + 4.0f * U;
				const float StartX = Snap((Canvas->ClipX - BarWidth - LabelWidth) * 0.5f);
				DrawPixelText(LOCTEXT("Cascade", "CASCADE").ToString(), StartX, Y, Amber, TextScale);
				DrawPixelBar(StartX + LabelWidth, Y + 3.0f * TextScale, BarWidth, 3.0f * U, Boss->GetCascadeCharge() / 100.0f, Amber, 0.0f, 0.25f);
			}
		}
	}

	// The terraces of the Architect of False Steps: what the field asks now.
	if (const ATerraceField_AF* Field = Boss->GetTerraceField())
	{
		const FLinearColor Cyan(0.3f, 0.9f, 1.0f);
		FString FieldText;
		switch (Field->GetMode())
		{
		case ETerraceMode_AF::FalseStairs:
			FieldText = LOCTEXT("FalseStepsFlickerStandOnSteadyCyan", "FALSE STEPS FLICKER - STAND ON STEADY CYAN").ToString();
			break;
		case ETerraceMode_AF::Fracture:
			FieldText = LOCTEXT("AmberPlatformsMoveFalseStepsFlicker", "AMBER PLATFORMS MOVE - FALSE STEPS FLICKER").ToString();
			break;
		case ETerraceMode_AF::TruePath:
			FieldText = Boss->HasGameplayTag(GameplayTags_AF::StateOpen) ? FString() : LOCTEXT("SealedStandAtTheEndOfTheSteadyPath", "SEALED: STAND AT THE END OF THE STEADY PATH").ToString();
			break;
		default:
			break;
		}
		if (!FieldText.IsEmpty())
		{
			Y += LineHeight + 2.0f * U;
			DrawPixelText(FieldText, Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Shaded(Cyan, 0.9f), TextScale, ETextAlign::Center);
		}
	}

	// Saint Parallax: how to tell the real attack among the projections.
	if (const FBossPhase_AF* Phase = Boss->GetPhase(Boss->GetCurrentPhase()))
	{
		if (Phase->Projections > 0)
		{
			const FLinearColor Mirage(0.72f, 0.5f, 1.0f);
			Y += LineHeight + 2.0f * U;
			DrawPixelText(Phase->bProjectionsLookReal ? LOCTEXT("ProjectionsFindTheShadowAndTheLitLens", "PROJECTIONS: FIND THE SHADOW AND THE LIT LENS").ToString() : LOCTEXT("ProjectionsPaleWarningsAreFalse", "PROJECTIONS: PALE WARNINGS ARE FALSE").ToString(),
				Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Shaded(Mirage, 0.9f), TextScale, ETextAlign::Center);
		}
	}

	// The rules of the Entropy Engine: each rule in force on its line.
	if (const uint8 Rules = Boss->GetActiveRules())
	{
		const FLinearColor Glitch(0.3f, 0.95f, 0.85f);
		for (const EAreaRule_AF Rule : Rules_AF::All())
		{
			if (Rules & Rules_AF::Bit(Rule))
			{
				Y += LineHeight + 2.0f * U;
				DrawPixelText(FText::Format(LOCTEXT("RuleLine", "RULE: {0}"), Rules_AF::GetName(Rule)).ToString(), Canvas->ClipX * 0.5f, Y, Glitch, TextScale, ETextAlign::Center);
			}
		}
	}
	// The laws of the Archive (Judge of Unwritten Names, Aspect of Ordis): each law on its line, a suspended one dim.
	if (const uint8 Laws = Boss->GetActiveLaws())
	{
		const FLinearColor Ink(0.85f, 0.35f, 0.95f);
		for (const ELaw_AF Law : { ELaw_AF::NoJump, ELaw_AF::NoHeal, ELaw_AF::NoClose, ELaw_AF::NoDash, ELaw_AF::KeepMoving })
		{
			if (!(Laws & Laws_AF::Bit(Law)))
			{
				continue;
			}
			Y += LineHeight + 2.0f * U;
			const bool bSuspended = (Boss->GetSuspendedLaws() & Laws_AF::Bit(Law)) != 0;
			const FString Line = bSuspended ? FText::Format(LOCTEXT("LawSuspendedLine", "LAW: {0} (SUSPENDED)"), Laws_AF::GetName(Law)).ToString()
				: FText::Format(LOCTEXT("LawLine", "LAW: {0}"), Laws_AF::GetName(Law)).ToString();
			DrawPixelText(Line, Canvas->ClipX * 0.5f, Y, bSuspended ? HUDStyle_AF::Dim : Ink, TextScale, ETextAlign::Center);
		}
		if (Boss->IsLawVerdict() && !Boss->HasGameplayTag(GameplayTags_AF::StateOpen))
		{
			Y += LineHeight + 2.0f * U;
			DrawPixelText(LOCTEXT("VerdictHint", "VERDICT: BREAK ONE LAW, KEEP THE OTHER").ToString(), Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Gold, TextScale, ETextAlign::Center);
		}
	}

	// Weight of the Chain on the local hero: posture (blocking and dodging) comes back slowly - spend it with care.
	if (Hero->HasGameplayTag(GameplayTags_AF::StateChainWeight))
	{
		Y += LineHeight + 2.0f * U;
		DrawPixelText(LOCTEXT("ChainWeightPostureRecoversSlowly", "CHAIN WEIGHT: POSTURE RECOVERS SLOWLY").ToString(), Canvas->ClipX * 0.5f, Y, HUDStyle_AF::Shaded(Chain, 0.8f), TextScale, ETextAlign::Center);
	}
}

TArray<AHUD_AF::FPortalMark_AF> AHUD_AF::GatherPortalMarks() const
{
	TArray<FPortalMark_AF> Marks;
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	for (TActorIterator<AAbyssPortal_AF> It(GetWorld()); It; ++It)
	{
		FPortalMark_AF Mark;
		Mark.Location = It->GetMiddle();
		if (PlayerController && PlayerController->HasPersonalMark(*It))
		{
			Mark.Color = FLinearColor(0.95f, 0.95f, 0.9f);
			Mark.Label = LOCTEXT("PortalMarkLabelMine", "mine").ToString();
			Marks.Add(Mark);
		}
		else if (It->GetTeamMarks().Num() > 0)
		{
			const int32 Marker = It->GetTeamMarks()[0];
			Mark.Color = APingMarker_AF::GetPlayerColor(Marker);
			// The name of the player who marked it first (one initial is too little on a portal).
			if (const AGameStateBase* GameState = GetWorld()->GetGameState())
			{
				for (const APlayerState* Other : GameState->PlayerArray)
				{
					if (Other && Other->GetPlayerId() == Marker)
					{
						Mark.Label = Other->GetPlayerName();
					}
				}
			}
			Marks.Add(Mark);
		}
	}
	return Marks;
}

void AHUD_AF::DrawPortalMarks(const AHeroCharacter_AF* Hero)
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !PlayerController->PlayerCameraManager)
	{
		return;
	}
	const float U = Unit;
	const FVector CameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
	const FRotator CameraRotation = PlayerController->PlayerCameraManager->GetCameraRotation();
	const float Margin = 24.0f * U;
	for (const FPortalMark_AF& Mark : GatherPortalMarks())
	{
		const FString DistanceText = FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(FVector::Dist(Hero->GetActorLocation(), Mark.Location) / 100.0f))).ToString();
		const FVector Local = CameraRotation.UnrotateVector(Mark.Location - CameraLocation);
		const FVector Screen = Project(Mark.Location);
		FVector2D Spot(Screen.X, Screen.Y);
		FVector2D Direction = FVector2D::ZeroVector;
		if (!(Local.X > 0.0f && Screen.X > Margin && Screen.X < Canvas->ClipX - Margin && Screen.Y > Margin && Screen.Y < Canvas->ClipY - Margin))
		{
			// Off-screen: on the edge in its direction, like a ping.
			Direction = Local.X <= 0.0f ? FVector2D(Local.Y >= 0.0f ? 1.0f : -1.0f, 0.0f) : FVector2D(Local.Y, -Local.Z);
			Direction = Direction.IsNearlyZero() ? FVector2D(1.0f, 0.0f) : Direction.GetSafeNormal();
			const float EdgeScale = FMath::Min((Canvas->ClipX * 0.5f - Margin) / FMath::Max(FMath::Abs(Direction.X), 0.001f), (Canvas->ClipY * 0.5f - Margin) / FMath::Max(FMath::Abs(Direction.Y), 0.001f));
			Spot = FVector2D(Canvas->ClipX * 0.5f + Direction.X * EdgeScale, FMath::Clamp(Canvas->ClipY * 0.5f + Direction.Y * EdgeScale, 40.0f * U, Canvas->ClipY - 60.0f * U));
		}
		const float CenterX = Snap(Spot.X);
		const float CenterY = Snap(Spot.Y);
		DrawDiamond(CenterX, CenterY, 5, Mark.Color);
		if (!Direction.IsNearlyZero())
		{
			DrawRect(Mark.Color, Snap(CenterX + Direction.X * 9.0f * U), Snap(CenterY + Direction.Y * 9.0f * U), 2.0f * U, 2.0f * U);
		}
		else if (!Mark.Label.IsEmpty())
		{
			DrawPixelText(Mark.Label, CenterX, CenterY - 8.0f * U - 14.0f * TextScale, Mark.Color, TextScale, ETextAlign::Center);
		}
		DrawPixelText(DistanceText, CenterX, CenterY + 8.0f * U, Mark.Color, TextScale, ETextAlign::Center);
	}
}

void AHUD_AF::DrawWorldPings(const AHeroCharacter_AF* Hero)
{
	const APlayerController* PlayerController = GetOwningPlayerController();
	if (!PlayerController || !PlayerController->PlayerCameraManager)
	{
		return;
	}

	const float U = Unit;
	const FVector CameraLocation = PlayerController->PlayerCameraManager->GetCameraLocation();
	const FRotator CameraRotation = PlayerController->PlayerCameraManager->GetCameraRotation();
	const int32 IconSize = 16 * FMath::Max(1, Unit / 2);
	const float Margin = 24.0f * U;

	for (TActorIterator<APingMarker_AF> It(GetWorld()); It; ++It)
	{
		const APingMarker_AF* Ping = *It;
		const FVector Location = Ping->GetActorLocation();
		const float Distance = FVector::Dist(Hero->GetActorLocation(), Location);
		const bool bClose = Distance <= PingCloseDistance;
		const bool bFar = Distance > PingMediumDistance;
		const float Fade = FMath::Clamp((Ping->GetLifetime() - Ping->GetAge()) / 1.5f, 0.0f, 1.0f);
		const FLinearColor Color = HUDStyle_AF::Faded(Ping->GetPingColor(), Fade * (bFar ? 0.65f : 1.0f));
		const FName IconName = Ping->GetTarget() ? TEXT("PingEnemy") : TEXT("Ping");
		const FString DistanceText = FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(Distance / 100.0f))).ToString();

		// In front of the camera and inside the screen: mark the spot itself.
		const FVector Local = CameraRotation.UnrotateVector(Location - CameraLocation);
		const FVector Screen = Project(Location);
		const bool bOnScreen = Local.X > 0.0f && Screen.X > Margin && Screen.X < Canvas->ClipX - Margin && Screen.Y > Margin && Screen.Y < Canvas->ClipY - Margin;
		if (bOnScreen)
		{
			const float CenterX = Snap(Screen.X);
			const float CenterY = Snap(Screen.Y);
			if (bClose)
			{
				// Exact point: four corner brackets that close in when the ping appears.
				const float Pop = FMath::Clamp(Ping->GetAge() / 0.25f, 0.0f, 1.0f);
				const float Radius = Snap((14.0f - 6.0f * Pop) * U);
				for (const FVector2D Corner : { FVector2D(-1.0f, -1.0f), FVector2D(1.0f, -1.0f), FVector2D(-1.0f, 1.0f), FVector2D(1.0f, 1.0f) })
				{
					const float CornerX = CenterX + Corner.X * Radius;
					const float CornerY = CenterY + Corner.Y * Radius;
					DrawRect(Color, Corner.X < 0 ? CornerX : CornerX - 3.0f * U, CornerY, 4.0f * U, U);
					DrawRect(Color, CornerX, Corner.Y < 0 ? CornerY : CornerY - 3.0f * U, U, 4.0f * U);
				}
				DrawPixelText(Ping->GetOwnerName(), CenterX, CenterY - Radius - 8.0f * U, Color, TextScale, ETextAlign::Center);
				DrawPixelText(DistanceText, CenterX, CenterY + Radius + 3.0f * U, Color, TextScale, ETextAlign::Center);
			}
			else
			{
				DrawIcon(IconName, CenterX - IconSize * 0.5f, CenterY - IconSize * 0.5f, IconSize, Color);
				if (!bFar)
				{
					DrawPixelText(DistanceText, CenterX, CenterY + IconSize * 0.5f + 2.0f * U, Color, TextScale, ETextAlign::Center);
				}
			}
			continue;
		}

		// Off-screen: stick the icon to the screen edge in the ping's direction.
		// Pings behind the camera go to the left or right edge (whichever side is shorter to turn to).
		FVector2D Direction(Local.Y, -Local.Z);
		if (Local.X <= 0.0f)
		{
			Direction = FVector2D(Local.Y >= 0.0f ? 1.0f : -1.0f, 0.0f);
		}
		if (Direction.IsNearlyZero())
		{
			Direction = FVector2D(1.0f, 0.0f);
		}
		Direction.Normalize();
		const float HalfWidth = Canvas->ClipX * 0.5f - Margin;
		const float HalfHeight = Canvas->ClipY * 0.5f - Margin;
		const float EdgeScale = FMath::Min(HalfWidth / FMath::Max(FMath::Abs(Direction.X), 0.001f), HalfHeight / FMath::Max(FMath::Abs(Direction.Y), 0.001f));
		const float EdgeX = Snap(Canvas->ClipX * 0.5f + Direction.X * EdgeScale);
		// Keep clear of the compass on top and the ability bar at the bottom.
		const float EdgeY = Snap(FMath::Clamp(Canvas->ClipY * 0.5f + Direction.Y * EdgeScale, 40.0f * U, Canvas->ClipY - 60.0f * U));
		DrawIcon(IconName, EdgeX - IconSize * 0.5f, EdgeY - IconSize * 0.5f, IconSize, Color);
		DrawRect(Color, Snap(EdgeX + Direction.X * (IconSize * 0.5f + 3.0f * U)), Snap(EdgeY + Direction.Y * (IconSize * 0.5f + 3.0f * U)), 2.0f * U, 2.0f * U);
		if (!bFar)
		{
			DrawPixelText(DistanceText, EdgeX, EdgeY + IconSize * 0.5f + 2.0f * U, Color, TextScale, ETextAlign::Center);
		}
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Hero block, statuses, abilities
// ---------------------------------------------------------------------------------------------------------------------

void AHUD_AF::DrawArcBand(float CenterX, float CenterY, float InnerRadius, float OuterRadius, float StartAngle, float EndAngle,
	TFunctionRef<FLinearColor(float Along, float Across)> Paint)
{
	const float U = Unit;
	CenterX = Snap(CenterX);
	CenterY = Snap(CenterY);
	const int32 Reach = FMath::CeilToInt(OuterRadius) + 1;
	const float Span = FMath::Max(EndAngle - StartAngle, 0.01f);
	const float Thickness = FMath::Max(OuterRadius - InnerRadius, 0.01f);
	for (int32 Row = -Reach; Row < Reach; ++Row)
	{
		// Pixels of one color that follow each other on a row are drawn as one rectangle.
		int32 RunStart = 0;
		FLinearColor RunColor = FLinearColor::Transparent;
		bool bRun = false;
		auto EndRun = [&](int32 Column)
		{
			if (bRun)
			{
				DrawRect(HUDStyle_AF::Faded(RunColor, DrawOpacity), CenterX + RunStart * U, CenterY + Row * U, (Column - RunStart) * U, U);
				bRun = false;
			}
		};
		for (int32 Column = -Reach; Column < Reach; ++Column)
		{
			const float OffsetX = Column + 0.5f;
			const float OffsetY = Row + 0.5f;
			const float Distance = FMath::Sqrt(OffsetX * OffsetX + OffsetY * OffsetY);
			FLinearColor Color = FLinearColor::Transparent;
			if (Distance >= InnerRadius && Distance < OuterRadius)
			{
				const float Angle = FMath::RadiansToDegrees(FMath::Atan2(OffsetX, -OffsetY));
				if (Angle >= StartAngle && Angle <= EndAngle)
				{
					Color = Paint((Angle - StartAngle) / Span, (Distance - InnerRadius) / Thickness);
				}
			}
			if (Color.A <= 0.0f)
			{
				EndRun(Column);
			}
			else if (!bRun || !Color.Equals(RunColor, 0.002f))
			{
				EndRun(Column);
				bRun = true;
				RunStart = Column;
				RunColor = Color;
			}
		}
		EndRun(Reach);
	}
}

namespace ArcText_AF
{
	/** Texels added to the advance of each letter written along an arc: one for the bold stroke, one for the wider outline. */
	static constexpr int32 BoldExtra = 2;
}

float AHUD_AF::GetArcTextAngle(const FString& Text, float Radius, int32 Scale) const
{
	const float Width = MeasurePixelText(Text, Scale) + Text.Len() * ArcText_AF::BoldExtra * Scale;
	return FMath::RadiansToDegrees(Width / FMath::Max(Radius * Unit, 1.0f));
}

void AHUD_AF::DrawPixelTextAlongArc(const FString& Text, float CenterX, float CenterY, float Radius, float StartAngle, const FLinearColor& Color, int32 Scale)
{
	if (Text.IsEmpty() || !FontTexture || Glyphs.IsEmpty())
	{
		return;
	}
	const FLinearColor DrawColor = HUDStyle_AF::Faded(Color, DrawOpacity);
	const float RadiusPixels = FMath::Max(Radius * Unit, 1.0f);
	const float AtlasWidth = FontTexture->GetSurfaceWidth();
	const float AtlasHeight = FontTexture->GetSurfaceHeight();
	// Every letter turns around the middle of the capitals (row CapTop + 6 of its cell), which lies on the ring.
	const float PivotRow = HUDStyle_AF::CapTop + 6.0f;
	const float CellHeight = HUDStyle_AF::CellHeight * Scale;

	// Turned letters lose their thin strokes on the pixel grid, so these are written bold and with a thick outline (owner,
	// 2026-11-16: the numbers must read well): every letter is drawn twice, one texel apart along its line, and the outline
	// is a whole font pixel (two texels) wide around that. The outline passes come first; all of them turn with the letter.
	TArray<FVector2D> Passes;
	TArray<bool> OutlinePasses;
	for (int32 OffsetY = -2; OffsetY <= 2; ++OffsetY)
	{
		for (int32 OffsetX = -2; OffsetX <= 3; ++OffsetX)
		{
			Passes.Add(FVector2D(OffsetX, OffsetY));
			OutlinePasses.Add(true);
		}
	}
	Passes.Add(FVector2D(0.0f, 0.0f));
	OutlinePasses.Add(false);
	Passes.Add(FVector2D(1.0f, 0.0f));
	OutlinePasses.Add(false);
	for (int32 Pass = 0; Pass < Passes.Num(); ++Pass)
	{
		const bool bOutline = OutlinePasses[Pass];
		const FVector2D Offset = Passes[Pass] * Scale;
		const FLinearColor PassColor = bOutline ? HUDStyle_AF::Faded(HUDStyle_AF::Ink, 0.95f * DrawColor.A) : DrawColor;
		float Cursor = 0.0f;
		for (const TCHAR Character : Text)
		{
			if (Character == TEXT(' '))
			{
				Cursor += HUDStyle_AF::SpaceWidth * Scale;
				continue;
			}
			const FPixelGlyph_AF* Glyph = Glyphs.Find(Character);
			Glyph = Glyph ? Glyph : Glyphs.Find(TEXT('?'));
			if (!Glyph)
			{
				continue;
			}
			const float GlyphWidth = Glyph->Width * Scale;
			// Where the middle of this letter lies on the ring, and the ring's direction there.
			const float Angle = StartAngle + FMath::RadiansToDegrees((Cursor + GlyphWidth * 0.5f) / RadiusPixels);
			const float Radians = FMath::DegreesToRadians(Angle);
			const float Sin = FMath::Sin(Radians);
			const float Cos = FMath::Cos(Radians);
			// The outline offset is given along the letter, so it turns with it.
			const float PivotX = CenterX + Sin * RadiusPixels + Offset.X * Cos - Offset.Y * Sin;
			const float PivotY = CenterY - Cos * RadiusPixels + Offset.X * Sin + Offset.Y * Cos;
			DrawTexture(FontTexture, PivotX - GlyphWidth * 0.5f, PivotY - PivotRow * Scale, GlyphWidth, CellHeight,
				Glyph->AtlasX / AtlasWidth, Glyph->AtlasY / AtlasHeight, Glyph->Width / AtlasWidth, HUDStyle_AF::CellHeight / AtlasHeight,
				PassColor, BLEND_Translucent, 1.0f, false, Angle, FVector2D(0.5f, PivotRow / HUDStyle_AF::CellHeight));
			// A bold letter is one texel wider; the outline needs one font pixel more between letters.
			Cursor += (Glyph->Width + HUDStyle_AF::LetterSpacing + ArcText_AF::BoldExtra) * Scale;
		}
	}
}

namespace HeroTheme_AF
{
	/** The emblem from the hero's data. Native pawns without assigned data use the matching hero asset if available. */
	static const FHealthEmblem_AF& GetEmblem(const AHeroCharacter_AF* Hero)
	{
		const UHeroData_AF* Data = Hero ? Hero->GetHeroData() : nullptr;
		if (Hero && !Data)
		{
			Data = GameData_AF::FindHero(Hero->GetDisplayName().BuildSourceString());
		}
		return (Data ? Data : GetDefault<UHeroData_AF>())->HealthEmblem;
	}

	/** The hero's own look of the HUD: from its data, or built from the color of its health emblem when it has none. */
	static FHudTheme_AF Get(const AHeroCharacter_AF* Hero)
	{
		const UHeroData_AF* Data = Hero ? Hero->GetHeroData() : nullptr;
		if (Data && Data->HudTheme.bThemed)
		{
			return Data->HudTheme;
		}
		const FLinearColor Base = GetEmblem(Hero).Color;
		FHudTheme_AF Theme;
		Theme.Light = FLinearColor::LerpUsingHSV(Base, FLinearColor::White, 0.6f);
		Theme.Bright = Base;
		Theme.Middle = HUDStyle_AF::Shaded(Base, 0.6f);
		Theme.Deep = HUDStyle_AF::Shaded(Base, 0.3f);
		Theme.Dark = HUDStyle_AF::Shaded(Base, 0.1f);
		return Theme;
	}

	/** The color of the rim around the heart at one place: Angle in degrees (0 = up, clockwise), Across 0 inner .. 1 outer. */
	static FLinearColor RimColor(const FHudTheme_AF& Theme, float Angle, float Across)
	{
		const float Turn = Angle + 180.0f;
		const FLinearColor Band = Across > 0.5f ? Theme.Middle : Theme.Deep;
		switch (Theme.Rim)
		{
		case EHudRim_AF::Chain:
			// Links of a chain: a gap of ink between links, every second link dark.
			if (FMath::Fmod(Turn, 14.0f) < 1.6f)
			{
				return HUDStyle_AF::Ink;
			}
			return FMath::FloorToInt(Turn / 14.0f) % 2 == 0 ? (Across > 0.5f ? Theme.Light : Theme.Bright) : Theme.Deep;
		case EHudRim_AF::Coral:
			// Small branches of coral rise out of the band.
			return FMath::Fmod(Turn, 30.0f) < 7.0f && Across > 0.35f ? Theme.Bright : Band;
		case EHudRim_AF::Machine:
			// Segments cut by notches, a bolt every sixty degrees.
			if (FMath::Fmod(Turn, 20.0f) < 2.5f)
			{
				return HUDStyle_AF::Ink;
			}
			return FMath::Fmod(Turn + 5.0f, 60.0f) < 5.0f ? Theme.Light : Band;
		case EHudRim_AF::Flame:
			// Tongues of flame: bright and dark stretches one after the other.
			return FMath::Fmod(Turn, 24.0f) < 10.0f ? (Across > 0.5f ? Theme.Light : Theme.Bright) : (Across > 0.5f ? Theme.Bright : Theme.Middle);
		case EHudRim_AF::Studs:
			// Round studs every forty-five degrees.
			if (FMath::Fmod(Turn + 3.5f, 45.0f) < 7.0f)
			{
				return Across > 0.3f && Across < 0.8f ? Theme.Light : Theme.Bright;
			}
			return Band;
		case EHudRim_AF::Stitches:
			// Stitches across the band, like a scar sewn up.
			return FMath::Fmod(Turn, 15.0f) < 3.0f && Across > 0.2f && Across < 0.85f ? Theme.Light : Band;
		default:
			return Band;
		}
	}

	/** True where the background of an ability slot is in its light tone: pixel (Column, Row) of a Size x Size slot. */
	static bool IsLitInPattern(int32 Pattern, int32 Column, int32 Row, int32 Size)
	{
		switch (Pattern % 4)
		{
		case 0:
			// A diagonal split: the upper left half lit.
			return Column + Row < Size;
		case 1:
		{
			// A halo behind the picture.
			const float OffsetX = Column + 0.5f - Size * 0.5f;
			const float OffsetY = Row + 0.5f - Size * 0.5f;
			return FMath::Sqrt(OffsetX * OffsetX + OffsetY * OffsetY) < Size * 0.36f;
		}
		case 2:
			// Slanted stripes four pixels wide.
			return ((Column - Row + 64) / 4) % 2 == 0;
		default:
			// Rays from the lower left corner.
			return FMath::FloorToInt(FMath::RadiansToDegrees(FMath::Atan2(float(Size - Row), float(Column + 1))) / 11.0f) % 2 == 0;
		}
	}
}

void AHUD_AF::DrawThemedSlot(float X, float Y, int32 Size, const FHudTheme_AF& Theme, int32 Pattern, const FLinearColor& EdgeColor)
{
	const float U = Unit;
	X = Snap(X);
	Y = Snap(Y);
	DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity), X - U, Y - U, (Size + 2) * U, (Size + 2) * U);
	// The background row by row; pixels of one tone that follow each other are one rectangle.
	for (int32 Row = 0; Row < Size; ++Row)
	{
		int32 RunStart = 0;
		bool bRunLit = HeroTheme_AF::IsLitInPattern(Pattern, 0, Row, Size);
		for (int32 Column = 1; Column <= Size; ++Column)
		{
			const bool bLit = Column < Size && HeroTheme_AF::IsLitInPattern(Pattern, Column, Row, Size);
			if (Column == Size || bLit != bRunLit)
			{
				DrawRect(HUDStyle_AF::Faded(bRunLit ? Theme.Middle : Theme.Deep, DrawOpacity), X + RunStart * U, Y + Row * U, (Column - RunStart) * U, U);
				RunStart = Column;
				bRunLit = bLit;
			}
		}
	}
	const FLinearColor Edge = HUDStyle_AF::Faded(EdgeColor, DrawOpacity);
	DrawRect(Edge, X, Y, Size * U, U);
	DrawRect(Edge, X, Y + (Size - 1) * U, Size * U, U);
	DrawRect(Edge, X, Y + U, U, (Size - 2) * U);
	DrawRect(Edge, X + (Size - 1) * U, Y + U, U, (Size - 2) * U);
}

bool AHUD_AF::DrawIconOutlined(FName Name, float X, float Y, float Size, const FLinearColor& Tint, const FLinearColor& OutlineColor)
{
	const float U = Unit;
	// The shadow a little lower, then the outline all around, then the picture.
	if (!DrawIcon(Name, X + U, Y + 2.0f * U, Size, HUDStyle_AF::Faded(OutlineColor, 0.5f * Tint.A)))
	{
		return false;
	}
	const FLinearColor Outline = HUDStyle_AF::Faded(OutlineColor, Tint.A);
	DrawIcon(Name, X - U, Y, Size, Outline);
	DrawIcon(Name, X + U, Y, Size, Outline);
	DrawIcon(Name, X, Y - U, Size, Outline);
	DrawIcon(Name, X, Y + U, Size, Outline);
	DrawIcon(Name, X, Y, Size, Tint);
	return true;
}

bool AHUD_AF::DrawThemedIcon(FName Name, float X, float Y, float Size, const FHudTheme_AF& Theme, const FLinearColor& Tint)
{
	if (Name.IsNone())
	{
		return false;
	}
	const FName Gray(*(Name.ToString() + TEXT("_Gray")));
	if (DrawIconOutlined(Gray, X, Y, Size, Theme.Light * Tint, Theme.Dark))
	{
		return true;
	}
	return DrawIcon(Name, X, Y, Size, Tint);
}

namespace VitalBlock_AF
{
	/**
	 * The arcs of the hero block, in UI pixels from the middle of the emblem. The emblem is drawn at one and a half times
	 * its texture (owner, 2026-11-16: a larger heart): 32 texels over 48 UI pixels, three screen pixels per texel at text
	 * scale 1, so its pixels stay square and even.
	 */
	static constexpr float EmblemSize = 48.0f;
	static constexpr float SocketRadius = 27.0f;
	static constexpr float PostureInner = 30.0f;
	static constexpr float PostureOuter = 32.0f;
	static constexpr float HealthInner = 35.0f;
	static constexpr float HealthOuter = 45.0f;
	static constexpr float ShieldOuter = 48.0f;
	static constexpr float StatusRadius = 58.0f;

	/** The arcs run from the lower left over the top to the lower right (degrees, 0 = up, clockwise). */
	static constexpr float ArcStart = -105.0f;
	static constexpr float ArcEnd = 105.0f;

	/** Room between the number of health and the edge it rides on, or an end of the arc (UI pixels along the arc). */
	static constexpr float NumberGap = 4.5f;
}

void AHUD_AF::DrawHeroBlock(const AHeroCharacter_AF* Hero)
{
	using namespace VitalBlock_AF;
	const UWorld* World = GetWorld();
	const float Now = World->GetTimeSeconds();
	const float DeltaSeconds = World->GetDeltaSeconds();
	const float U = Unit;

	const float MaxHealth = FMath::Max(Hero->GetMaxHealth(), 1.0f);
	const float Health = Hero->GetHealth();
	const float HealthFraction = FMath::Clamp(Health / MaxHealth, 0.0f, 1.0f);

	// Damage memory for the ghost part and the shake.
	if (LastHealth >= 0.0f && Health < LastHealth - 0.01f)
	{
		LastDamageTime = Now;
	}
	LastHealth = Health;
	if (GhostHealth < Health)
	{
		GhostHealth = Health;
	}
	else if (Now - LastDamageTime > 0.45f)
	{
		GhostHealth = FMath::FInterpConstantTo(GhostHealth, Health, DeltaSeconds, MaxHealth * 0.6f);
	}
	const float GhostFraction = FMath::Clamp(GhostHealth / MaxHealth, 0.0f, 1.0f);

	// Critical levels (GDD 21.3): warning below half, danger below a quarter.
	const bool bWarning = HealthFraction < 0.5f;
	const bool bDanger = HealthFraction < 0.25f;
	const float Pulse = 0.5f + 0.5f * FMath::Sin(Now * (bDanger ? 9.0f : 5.0f));

	const FHealthEmblem_AF& Vital = HeroTheme_AF::GetEmblem(Hero);

	// The middle of the emblem: the ring of states around it touches the left margin of the screen.
	float CenterX = Snap(8.0f * U + HeroBlockWidth * U * 0.5f);
	const float CenterY = Snap(Canvas->ClipY - 8.0f * U - (SocketRadius + 7.0f) * U);
	if (Now - LastDamageTime < 0.3f)
	{
		// A short shake on every hit.
		CenterX += (FMath::Sin(Now * 70.0f) > 0.0f ? 1.0f : -1.0f) * U;
	}

	// The socket: a dark round plate in a rim of the hero's own look (owner, 2026-11-16: every hero has an interface of its
	// own theme), the rim turning red and beating when the hero is close to death.
	const FHudTheme_AF Theme = HeroTheme_AF::Get(Hero);
	const int32 Socket = FMath::RoundToInt(SocketRadius);
	DrawDisc(CenterX, CenterY, Socket + 1, HUDStyle_AF::Ink);
	DrawArcBand(CenterX, CenterY, SocketRadius - 2.5f, SocketRadius + 0.5f, -180.0f, 180.0f,
		[&](float Along, float Across)
		{
			FLinearColor Color = HeroTheme_AF::RimColor(Theme, -180.0f + Along * 360.0f, Across);
			if (bDanger)
			{
				Color = FLinearColor::LerpUsingHSV(Color, HUDStyle_AF::Danger, 0.35f + 0.5f * Pulse);
			}
			else if (bWarning)
			{
				Color = FLinearColor::LerpUsingHSV(Color, HUDStyle_AF::Health, 0.3f);
			}
			return Color;
		});
	DrawDisc(CenterX, CenterY, Socket - 3, FLinearColor(0.035f, 0.03f, 0.05f, 0.92f));

	// Posture: the thin arc right over the socket, gold while it holds, flashing red when it is about to break.
	const float PostureFraction = FMath::Clamp(Hero->GetPosture() / FMath::Max(Hero->GetMaxPosture(), 1.0f), 0.0f, 1.0f);
	const FLinearColor PostureColor = PostureFraction < 0.25f ? FLinearColor::LerpUsingHSV(HUDStyle_AF::Posture, HUDStyle_AF::Danger, Pulse) : HUDStyle_AF::Posture;
	DrawArcBand(CenterX, CenterY, PostureInner - 1.0f, PostureOuter + 1.0f, ArcStart - 2.5f, ArcEnd + 2.5f,
		[](float, float) { return HUDStyle_AF::Ink; });
	DrawArcBand(CenterX, CenterY, PostureInner, PostureOuter, ArcStart, ArcEnd,
		[&](float Along, float Across)
		{
			// Posture fills the same way as health: from the right end to the left.
			// A full arc is lit to its very end (the last pixel stands at Place 1, which "less than 1" never took in).
			const bool bLit = PostureFraction >= 0.999f || 1.0f - Along < PostureFraction;
			return bLit ? (Across > 0.5f ? FLinearColor::LerpUsingHSV(PostureColor, FLinearColor::White, 0.4f) : PostureColor) : HUDStyle_AF::Trough;
		});

	// Health: the wide arc, whole (owner, 2026-11-16). What is lost darkens from the left end, what is left stays bright
	// at the right end; a lost piece stays pale for a moment, then drains. A dark cut marks the edge between them.
	const float MiddleRadius = (HealthInner + HealthOuter) * 0.5f;
	const float ArcLength = FMath::DegreesToRadians(ArcEnd - ArcStart) * MiddleRadius;
	// Blades lean (the cut is slanted), machines and seals are cut straight.
	const float Slant = Vital.bStraight ? 0.0f : 3.0f / ArcLength;
	const float HalfGap = 0.55f / ArcLength;
	const bool bCut = HealthFraction > 0.0f && HealthFraction < 1.0f;
	// The arc in the hero's own tones: what is left bright with a light outer edge, what is lost deep.
	const FLinearColor HealthColor = bDanger ? FLinearColor::LerpUsingHSV(Theme.Bright, FLinearColor(1.0f, 0.45f, 0.35f), Pulse) : Theme.Bright;
	const FLinearColor HealthLight = FLinearColor::LerpUsingHSV(HealthColor, Theme.Light, 0.6f);
	const FLinearColor HealthDark = Theme.Middle;
	const FLinearColor EmptyDark = Theme.Deep;
	DrawArcBand(CenterX, CenterY, HealthInner - 1.0f, HealthOuter + 1.0f, ArcStart - 1.8f, ArcEnd + 1.8f,
		[](float, float) { return HUDStyle_AF::Ink; });
	DrawArcBand(CenterX, CenterY, HealthInner, HealthOuter, ArcStart, ArcEnd,
		[&](float Along, float Across)
		{
			const float Place = FMath::Clamp(1.0f - Along + Slant * (Across - 0.5f), 0.0f, 1.0f);
			// The cut on the edge of what is left.
			if (bCut && FMath::Abs(Place - HealthFraction) < HalfGap)
			{
				return HUDStyle_AF::Ink;
			}
			// Full health fills the arc to its very end: the end pixels stand at Place 1 (owner, 2026-11-16: they looked empty).
			if (HealthFraction >= 0.999f || Place < HealthFraction)
			{
				return Across > 0.82f ? HealthLight : (Across < 0.18f ? HealthDark : HealthColor);
			}
			if (Place < GhostFraction)
			{
				return HUDStyle_AF::HealthGhost;
			}
			return Across > 0.82f ? HUDStyle_AF::Shaded(EmptyDark, 1.6f) : EmptyDark;
		});

	// A shield: a pale band on the outer edge of the health arc, as long as the shield is big.
	const float Shield = Hero->GetShield();
	if (Shield > 0.0f)
	{
		const float ShieldFraction = FMath::Min(Shield / MaxHealth, 1.0f);
		DrawArcBand(CenterX, CenterY, HealthOuter + 1.0f, ShieldOuter, ArcStart, ArcEnd,
			[&](float Along, float Across)
			{
				return 1.0f - Along < ShieldFraction ? (Across > 0.5f ? HUDStyle_AF::Ink : FLinearColor(0.95f, 0.9f, 0.7f)) : FLinearColor::Transparent;
			});
	}

	// The health as "now/most" written along the arc (owner, 2026-11-16: the numbers live in the arc, nothing under it): it
	// begins just past the edge of what is left and rides with that edge as health changes. Near the right end it stops
	// so its last letter stays on the arc; at zero it stands at the right end over the dark arc.
	{
		const FString Number = FString::Printf(TEXT("%d/%d"), FMath::CeilToInt(Health), FMath::RoundToInt(MaxHealth));
		const float Span = ArcEnd - ArcStart;
		const float TextAngle = GetArcTextAngle(Number, MiddleRadius, TextScale);
		const float GapAngle = FMath::RadiansToDegrees(NumberGap / MiddleRadius);
		const float EdgeAngle = ArcStart + (1.0f - HealthFraction) * Span;
		const float NumberStart = FMath::Clamp(EdgeAngle + GapAngle, ArcStart + GapAngle, ArcEnd - GapAngle - TextAngle);
		DrawPixelTextAlongArc(Number, CenterX, CenterY, MiddleRadius, NumberStart, bDanger ? FLinearColor::White : HUDStyle_AF::Text, TextScale);
	}

	// The hero's own emblem of health (32 x 32 texels over EmblemSize UI pixels): it beats faster the lower the health.
	const float HeartPeriod = bDanger ? 0.45f : (bWarning ? 0.9f : 0.0f);
	const bool bBeat = HeartPeriod > 0.0f && FMath::Fmod(Now, HeartPeriod) < 0.12f;
	const float HeartSize = (bBeat ? EmblemSize + 3.0f : EmblemSize) * U;
	const float HeartX = CenterX - HeartSize * 0.5f;
	const float HeartY = CenterY - HeartSize * 0.5f;
	if (!DrawIcon(Vital.Icon, HeartX, HeartY, HeartSize) && !DrawIcon(TEXT("Heart"), HeartX, HeartY, HeartSize))
	{
		DrawDiamond(CenterX, CenterY, 7, Vital.Color);
	}
	if (IsCursorOver(CenterX - HealthOuter * U, CenterY - HealthOuter * U, 2.0f * HealthOuter * U, (HealthOuter + SocketRadius) * U))
	{
		PendingTooltip.bValid = true;
		PendingTooltip.Title = (Vital.Title.IsEmpty() ? LOCTEXT("VitalHans", "Knight's Heart") : Vital.Title).ToString();
		PendingTooltip.TitleColor = Vital.Color;
		PendingTooltip.Subtitle = FText::Format(LOCTEXT("VitalSubtitleNumbers", "Health {0} of {1}"), HudText_AF::Num(FMath::CeilToInt(Health)), HudText_AF::Num(FMath::RoundToInt(MaxHealth))).ToString();
		PendingTooltip.Body = LOCTEXT("VitalBodyEdge", "The emblem of this hero's <k>health</>. The wide arc is health: what is lost darkens from the left, and the number on the edge is the health left; the thin arc under it is <k>posture</>. Below half the emblem <d>beats</>, below a quarter it beats fast and its rim <d>burns red</>. At zero the hero falls: alone the <p>second chance</> may catch it, in co-op the hero becomes a <p>soul</> an ally can restore.").ToString();
		PendingTooltip.Anchor = FVector2D(CenterX - HealthOuter * U, CenterY - (StatusRadius + 10.0f) * U);
	}

	// Nothing under the ends of the arcs any more (owner, 2026-11-16): no hero's name, the health is in the arc itself.

	if (const APlayerState_AF* PlayerState_AF = Hero->GetPlayerState<APlayerState_AF>())
	{
		// Second chance (Return Protocol): a soul seal hanging under the socket, lit while it is still available.
		const bool bUsed = PlayerState_AF->IsSecondChanceUsed();
		const float SealSize = 16.0f * TextScale;
		const float SealY = CenterY + (SocketRadius + 1.0f) * U;
		DrawDisc(CenterX, SealY, 5, HUDStyle_AF::Ink);
		DrawIcon(TEXT("Soul"), CenterX - SealSize * 0.5f + U * 0.5f, SealY - 4.0f * U + U * 0.5f, SealSize, bUsed ? FLinearColor(0.25f, 0.25f, 0.3f, 0.7f) : FLinearColor::White);
	}

	DrawStatusArc(Hero, CenterX, CenterY, (Shield > 0.0f ? StatusRadius + 2.0f : StatusRadius) * U);
}

void AHUD_AF::DrawResourceBar(const AHeroCharacter_AF* Hero, float X, float Y, float Width, float Height)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float U = Unit;

	// The resource flashes on gain or spending (GDD 21.4).
	const float Resource = Hero->GetResource();
	const float MaxResource = FMath::Max(Hero->GetMaxResource(), 1.0f);
	if (LastResource >= 0.0f && !FMath::IsNearlyEqual(Resource, LastResource, 0.01f))
	{
		ResourceChangeTime = Now;
		bResourceGained = Resource > LastResource;
	}
	LastResource = Resource;
	FLinearColor ResourceColor = Hero->GetResourceColor();
	const float Flash = FMath::Clamp(1.0f - (Now - ResourceChangeTime) / 0.3f, 0.0f, 1.0f);
	if (Flash > 0.0f)
	{
		ResourceColor = FLinearColor::LerpUsingHSV(ResourceColor, bResourceGained ? FLinearColor::White : HUDStyle_AF::Danger, Flash * 0.7f);
	}

	// A rising resource (Rice's Heat) is "cool" at zero and turns red near its top, where it overheats.
	const bool bHeat = Hero->GetResourcePip() == EResourcePip_AF::Flame;
	const bool bHot = bHeat && Resource >= MaxResource * 0.7f;
	// The strip in the hero's own tones (owner, 2026-11-16): the darkest as its backing, the middle as its seam.
	const FHudTheme_AF Theme = HeroTheme_AF::Get(Hero);
	DrawFrame(X, Y, Width, Height, bHot ? HUDStyle_AF::Danger : Theme.Middle, FLinearColor(Theme.Dark.R, Theme.Dark.G, Theme.Dark.B, 0.9f));

	// The name on the left, the value on the right, the hero's own pips between them (diamonds of Resolve, arrowheads of Focus).
	const float TextY = Y + Snap((Height - 6.0f * U) * 0.5f);
	const FString Name = Hero->GetResourceName().ToUpper().ToString();
	const FString Value = Resource < 1.0f
		? (bHeat ? LOCTEXT("ResourceCoolShort", "COOL") : LOCTEXT("ResourceEmptyShort", "EMPTY")).ToString()
		: FString::Printf(TEXT("%d/%d"), FMath::FloorToInt(Resource), FMath::RoundToInt(MaxResource));
	const FLinearColor TextColor = Resource < 1.0f ? HUDStyle_AF::Dim : (bHot ? HUDStyle_AF::Danger : Theme.Bright);
	DrawPixelText(Name, X + 5.0f * U, TextY, TextColor, TextScale);
	DrawPixelText(Value, X + Width - 5.0f * U, TextY, TextColor, TextScale, ETextAlign::Right);
	const float NameWidth = Snap(MeasurePixelText(Name, TextScale)) + 9.0f * U;
	const float ValueWidth = Snap(MeasurePixelText(TEXT("000/000"), TextScale)) + 9.0f * U;
	DrawResourcePips(Hero, X + NameWidth, Y + Snap((Height - 5.0f * U) * 0.5f), Width - NameWidth - ValueWidth, Resource, MaxResource, ResourceColor);
}

void AHUD_AF::DrawStatusArc(const AHeroCharacter_AF* Hero, float CenterX, float CenterY, float Radius)
{
	// GDD 21.6: icons only, no words on the screen. What a tile is reads from its shape and color; the details are in a
	// tooltip when the cursor (Left Alt) points at it.
	// - Debuff: frame in the effect's color with a downward notch below it; buff: gold frame with an upward notch above it;
	//   mode: a plain dim frame.
	// - Tier: 1-3 pips over the top edge. Time left: a strip along the bottom that drains (it blinks in the last 2 s).
	// - A negative effect still building up (no tier yet) is dimmed and its strip shows the buildup instead.
	// The tiles stand along an arc around the hero's emblem: the first at its left side, the next ones over the top to the
	// right side; when the arc is full a second, wider arc starts.
	const TArray<FActiveStatus_AF> Statuses = StatusCatalog_AF::Gather(Hero);
	const float Now = GetWorld()->GetTimeSeconds();
	const float U = Unit;
	const float IconSize = 16.0f * TextScale;
	const float Tile = Snap(IconSize + 4.0f * U);
	float RingRadius = Radius;
	float Angle = -90.0f;

	for (const FActiveStatus_AF& Status : Statuses)
	{
		// The place of this tile on the arc, then the step to the next one (a tile and a gap of arc length).
		const float X = Snap(CenterX + FMath::Sin(FMath::DegreesToRadians(Angle)) * RingRadius - Tile * 0.5f);
		const float Y = Snap(CenterY - FMath::Cos(FMath::DegreesToRadians(Angle)) * RingRadius - Tile * 0.5f);
		Angle += FMath::RadiansToDegrees((Tile + 4.0f * U) / RingRadius);
		if (Angle > 90.0f)
		{
			RingRadius += Tile + 6.0f * U;
			Angle = -90.0f;
		}

		// Only negative effects have a buildup: one without a tier yet is still building.
		const bool bEffectBuilding = Status.Kind == EStatusKind_AF::Debuff && Status.Tier == 0 && Status.Buildup > 0.0f;
		const bool bEnding = Status.Duration > 0.0f && Status.TimeLeft < 2.0f;
		const bool bBright = !(Status.bBlink || bEnding) || FMath::Fmod(Now, 0.6f) < 0.4f;
		const FLinearColor KindColor = Status.Kind == EStatusKind_AF::Buff ? HUDStyle_AF::Gold : Status.Kind == EStatusKind_AF::Mode ? HUDStyle_AF::Dim : Status.Color;
		const FLinearColor Border = bEffectBuilding ? HUDStyle_AF::Shaded(KindColor, 0.5f) : (bBright ? KindColor : HUDStyle_AF::Shaded(KindColor, 0.5f));

		// No frame (owner, 2026-11-16): the picture with a dark outline and a shadow; the kind still shows by its notch.
		DrawIconOutlined(Status.Icon, X + 2.0f * U, Y + 2.0f * U, IconSize, bEffectBuilding ? FLinearColor(0.55f, 0.55f, 0.6f, 0.8f) : FLinearColor::White, HUDStyle_AF::Ink);

		// The kind as a shape, not only a color (GDD 21.19): a notch pointing down under a debuff, up over a buff.
		const float MidX = Snap(X + Tile * 0.5f);
		if (Status.Kind == EStatusKind_AF::Debuff)
		{
			DrawRect(HUDStyle_AF::Faded(Border, DrawOpacity), MidX - U, Y + Tile, 3.0f * U, U);
			DrawRect(HUDStyle_AF::Faded(Border, DrawOpacity), MidX, Y + Tile + U, U, U);
		}
		else if (Status.Kind == EStatusKind_AF::Buff)
		{
			DrawRect(HUDStyle_AF::Faded(Border, DrawOpacity), MidX - U, Y - U, 3.0f * U, U);
			DrawRect(HUDStyle_AF::Faded(Border, DrawOpacity), MidX, Y - 2.0f * U, U, U);
		}

		// Tier pips on the top edge (left of the buff notch).
		for (int32 Pip = 0; Pip < Status.Tier; ++Pip)
		{
			const float PipX = X + 2.0f * U + Pip * 3.0f * U;
			DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Ink, DrawOpacity), PipX - U, Y - U, 4.0f * U, 3.0f * U);
			DrawRect(HUDStyle_AF::Faded(Status.Color, DrawOpacity), PipX, Y, 2.0f * U, U);
		}

		// The strip: time left, or the buildup toward tier I.
		const float Strip = Status.Duration > 0.0f ? FMath::Clamp(Status.TimeLeft / Status.Duration, 0.0f, 1.0f) : (bEffectBuilding ? Status.Buildup * 3.0f : 0.0f);
		if (Strip > 0.0f)
		{
			DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Trough, DrawOpacity), X + 2.0f * U, Y + Tile - 3.0f * U, Tile - 4.0f * U, U);
			DrawRect(HUDStyle_AF::Faded(bBright ? Status.Color : HUDStyle_AF::Shaded(Status.Color, 0.5f), DrawOpacity), X + 2.0f * U, Y + Tile - 3.0f * U,
				FMath::Max(U, Snap((Tile - 4.0f * U) * FMath::Min(Strip, 1.0f))), U);
		}
		if (Status.bSynergy)
		{
			DrawDiamond(X + Tile - 3.0f * U, Y + 2.0f * U, 1, HUDStyle_AF::Gold);
		}

		// The cursor on the tile: name, kind, tier, time, what it does.
		StatusTileRects.Add(FBox2D(FVector2D(X, Y), FVector2D(X + Tile, Y + Tile)));
		if (IsCursorOver(X, Y - 2.0f * U, Tile, Tile + 4.0f * U))
		{
			PendingTooltip.bValid = true;
			PendingTooltip.Title = Status.Name.ToString();
			if (Status.Tier > 0)
			{
				PendingTooltip.Title += FString(TEXT(" ")) + StatusCatalog_AF::TierNumeral(Status.Tier);
			}
			PendingTooltip.TitleColor = Status.Kind == EStatusKind_AF::Buff ? HUDStyle_AF::Gold : Status.Color;
			PendingTooltip.Subtitle = Status.Kind == EStatusKind_AF::Buff ? LOCTEXT("Buff", "Buff").ToString() : Status.Kind == EStatusKind_AF::Debuff ? LOCTEXT("Debuff", "Debuff").ToString() : LOCTEXT("Mode", "Mode").ToString();
			if (Status.Duration > 0.0f)
			{
				PendingTooltip.Subtitle += FText::Format(LOCTEXT("SecondsLeft", " - {0} s left"), FMath::CeilToInt(Status.TimeLeft)).ToString();
			}
			if (Status.bSynergy)
			{
				PendingTooltip.Subtitle += LOCTEXT("Strengthened", " - strengthened").ToString();
			}
			PendingTooltip.Body = Status.Description.ToString();
			PendingTooltip.Anchor = FVector2D(X, Y - 2.0f * U);
		}
	}
}

void AHUD_AF::DrawAbilityBar(const AHeroCharacter_AF* Hero)
{
	using HUDStyle_AF::FSlot;
	static const FSlot Slots[] =
	{
		{ GameplayTags_AF::InputTagAttackPrimary, TEXT("LMB"), 0 },
		{ GameplayTags_AF::InputTagAttackHeavy, TEXT("HOLD"), 0 },
		{ GameplayTags_AF::InputTagAttackSecondary, TEXT("RMB"), 0 },
		{ GameplayTags_AF::InputTagAttackMelee, TEXT("V"), 0 },
		{ GameplayTags_AF::InputTagAbilityOne, TEXT("E"), 6 },
		{ GameplayTags_AF::InputTagAbilityTwo, TEXT("Q"), 0 },
		{ GameplayTags_AF::InputTagAbilityThree, TEXT("X"), 0 },
		{ GameplayTags_AF::InputTagSpecial, TEXT("C"), 6 },
	};

	const UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
	if (!AbilitySystem)
	{
		return;
	}

	const float Now = GetWorld()->GetTimeSeconds();
	const float U = Unit;
	const float SlotSize = 22.0f * U;
	const float LineHeight = 18.0f * TextScale;
	const int32 SealRadius = 13;

	// Only the keys this hero has: an empty slot would only say that something is missing (owner, 2026-11-07).
	TArray<const FSlot*> Present;
	for (const FSlot& Slot : Slots)
	{
		if (AbilitySystem->FindAbilitySpecByInputTag(Slot.InputTag))
		{
			Present.Add(&Slot);
		}
	}
	const bool bPadPrompts = UsesGamepadPrompts();
	auto SlotKey = [Hero, bPadPrompts](const FSlot& Slot)
	{
		if (Slot.InputTag == GameplayTags_AF::InputTagAttackHeavy)
		{
			return FString(TEXT("HOLD"));
		}
		return bPadPrompts ? ControlsReference_AF::KeyFor(Hero, Slot.InputTag, true) : FString(Slot.KeyLabel);
	};

	float TotalWidth = 0.0f;
	for (const FSlot* Slot : Present)
	{
		TotalWidth += Slot->GapBefore * U + SlotSize + 2.0f * U;
	}
	TotalWidth += 6.0f * U + (2.0f * SealRadius + 1.0f) * U;

	// Centered, but never on top of the hero block on narrow screens.
	const float HeroBlockRight = 8.0f * U + HeroBlockWidth * U + 6.0f * U;
	float X = Snap(FMath::Max((Canvas->ClipX - TotalWidth) * 0.5f, HeroBlockRight));
	const float Y = Snap(Canvas->ClipY - 11.0f * U - LineHeight - 2.0f * U - SlotSize);

	// One plinth under all the slots (the owner's sketch of 2026-11-15), and the hero's resource as a strip over it.
	const float PlinthX = X - 5.0f * U;
	const float PlinthY = Y - 5.0f * U;
	const float PlinthWidth = TotalWidth + 8.0f * U;
	const float ResourceHeight = 13.0f * U;
	DrawFrame(PlinthX, PlinthY, PlinthWidth, Snap(Canvas->ClipY - 5.0f * U) - PlinthY, HUDStyle_AF::PanelBorder, HUDStyle_AF::PanelFill);
	DrawResourceBar(Hero, PlinthX, PlinthY - ResourceHeight - U, PlinthWidth, ResourceHeight);

	// The hero's own look of the slots and the seal (owner, 2026-11-16); each slot has a background pattern of its own.
	const FHudTheme_AF Theme = HeroTheme_AF::Get(Hero);
	int32 SlotIndex = 0;
	const bool bBlocked = Hero->HasGameplayTag(GameplayTags_AF::StateStunned) || Hero->HasGameplayTag(GameplayTags_AF::StateDead) || Hero->HasGameplayTag(GameplayTags_AF::StateMantling);

	// The last press of an ability key: its name over the slot when it started, the reason in red when it did not.
	const UAbilitySystemComponent_AF::FAbilityFeedback_AF& Feedback = AbilitySystem->GetLastAbilityFeedback();
	const float FeedbackAge = Now - Feedback.Time;
	const bool bFeedbackShown = FeedbackAge >= 0.0f && FeedbackAge < AbilityFeedbackDuration;
	const bool bRefusalFlash = bFeedbackShown && Feedback.bRefused && FeedbackAge < 0.35f;
	float FeedbackX = -1.0f;

	// The cursor (Left Alt) on a slot: the ability's name, key, cooldown and cost, and what it does (the hero's hint line).
	const TArray<FString> Hints = Hero->GetControlsHint();
	auto PointAtSlot = [this, &Hints, Hero](const UGameplayAbility_AF* Ability, const FString& HintKey, const FString& KeyLabel, float SlotX, float SlotY, float Size)
	{
		if (!Ability || !IsCursorOver(SlotX, SlotY, Size, Size))
		{
			return;
		}
		PendingTooltip.bValid = true;
		PendingTooltip.Title = Ability->GetDisplayName().ToString();
		PendingTooltip.TitleColor = HUDStyle_AF::Gold;
		PendingTooltip.Subtitle = FText::Format(LOCTEXT("TooltipKey", "Key {0}"), FText::FromString(HudText_AF::KeyCap(KeyLabel))).ToString();
		if (Ability->GetCooldownDuration() > 0.0f)
		{
			PendingTooltip.Subtitle += FText::Format(LOCTEXT("CooldownSeconds", " - cooldown {0} s"), FText::AsNumber(Ability->GetCooldownDuration())).ToString();
		}
		if (Ability->GetResourceCost() > 0.0f)
		{
			PendingTooltip.Subtitle += FString::Printf(TEXT(" - %d %s"), FMath::RoundToInt(Ability->GetResourceCost()), *Hero->GetResourceName().ToString());
		}
		// What the ability is for, with its key words marked; the short controls hint when it has no description yet.
		PendingTooltip.Body = AbilityTexts_AF::Find(Ability->GetClass()).ToString();
		for (const FString& Hint : Hints)
		{
			FString Key;
			FString Text;
			if (PendingTooltip.Body.IsEmpty() && Hint.Split(TEXT("|"), &Key, &Text) && Key == HintKey)
			{
				PendingTooltip.Body = Text;
			}
		}
		PendingTooltip.Anchor = FVector2D(SlotX, SlotY - 2.0f * Unit);
	};

	for (const FSlot* SlotEntry : Present)
	{
		const FSlot& Slot = *SlotEntry;
		X += Slot.GapBefore * U;
		if (bFeedbackShown && Slot.InputTag == Feedback.InputTag)
		{
			FeedbackX = X + SlotSize * 0.5f;
		}
		const FGameplayAbilitySpec* Spec = AbilitySystem->FindAbilitySpecByInputTag(Slot.InputTag);
		const UGameplayAbility_AF* Ability = Spec ? Cast<UGameplayAbility_AF>(Spec->Ability) : nullptr;

		if (!Ability)
		{
			continue;
		}

		const float Cooldown = AbilitySystem->GetCooldownRemaining(Ability->GetCooldownTag());
		const float CooldownTotal = FMath::Max(Ability->GetCooldownDuration(), 0.01f);
		const bool bActive = Spec->IsActive();
		const bool bAffordable = Hero->GetResource() >= Ability->GetResourceCost();
		// Amber Domain (Aspect of Lumar): a shorted-out key is locked like a blocked one.
		const int32 OverloadSlot = AHeroCharacter_AF::GetOverloadSlot(Slot.InputTag);
		const bool bSlotBlocked = bBlocked || (OverloadSlot != INDEX_NONE && Hero->IsSlotLocked(OverloadSlot));

		// Flash the frame for a moment when the cooldown ends.
		const float CooldownBefore = SlotCooldownSeen.FindRef(Slot.InputTag);
		if (CooldownBefore > 0.0f && Cooldown <= 0.0f)
		{
			SlotReadyTime.Add(Slot.InputTag, Now);
		}
		SlotCooldownSeen.Add(Slot.InputTag, Cooldown);
		const bool bJustReady = Now - SlotReadyTime.FindRef(Slot.InputTag) < 0.25f && SlotReadyTime.Contains(Slot.InputTag);

		// The seven states of GDD 21.5 that exist so far: active, blocked, no resource, cooldown, ready.
		FLinearColor Border = HUDStyle_AF::SlotBorder;
		FLinearColor Tint = FLinearColor::White;
		if (bActive)
		{
			Border = FLinearColor::LerpUsingHSV(HUDStyle_AF::Gold, FLinearColor::White, 0.3f + 0.3f * FMath::Sin(Now * 12.0f));
		}
		else if (bSlotBlocked)
		{
			Border = HUDStyle_AF::Danger;
			Tint = FLinearColor(0.4f, 0.4f, 0.45f);
		}
		else if (!bAffordable)
		{
			Border = HUDStyle_AF::Shaded(Hero->GetResourceColor(), 0.7f);
			Tint = FLinearColor(0.35f, 0.4f, 0.55f);
		}
		else if (Cooldown > 0.0f)
		{
			Border = HUDStyle_AF::Dim;
			Tint = FLinearColor(0.6f, 0.6f, 0.62f);
		}
		if (bJustReady)
		{
			Border = FLinearColor::White;
		}
		if (bRefusalFlash && Slot.InputTag == Feedback.InputTag)
		{
			Border = HUDStyle_AF::Danger;
		}

		// A slot in its usual state has an edge of the hero's light tone, faint; a state of its own (active, blocked...) colors it.
		const FLinearColor Edge = Border.Equals(HUDStyle_AF::SlotBorder) ? FLinearColor::LerpUsingHSV(Theme.Middle, Theme.Light, 0.35f) : Border;
		DrawThemedSlot(X, Y, 22, Theme, SlotIndex * 3 + 1, Edge);
		++SlotIndex;
		if (!DrawThemedIcon(Ability->GetHudIcon(), X + 3.0f * U, Y + 3.0f * U, 16.0f * U, Theme, Tint))
		{
			DrawPixelText(Ability->GetDisplayName().ToString().Left(2), X + SlotSize * 0.5f, Y + Snap((SlotSize - 14.0f * TextScale) * 0.5f), Tint, TextScale, ETextAlign::Center);
		}

		if (Cooldown > 0.0f)
		{
			// Dark curtain covering the part of the cooldown that is left, plus the seconds.
			const float CurtainHeight = Snap(18.0f * U * FMath::Clamp(Cooldown / CooldownTotal, 0.0f, 1.0f));
			DrawRect(HUDStyle_AF::Faded(FLinearColor(0.0f, 0.0f, 0.0f, 0.6f), DrawOpacity), X + 2.0f * U, Y + 2.0f * U, 18.0f * U, FMath::Max(CurtainHeight, U));
			const FString Seconds = Cooldown >= 1.0f ? FString::FromInt(FMath::CeilToInt(Cooldown)) : FString::Printf(TEXT("%.1f"), Cooldown);
			DrawPixelText(Seconds, X + SlotSize * 0.5f, Y + Snap((SlotSize - 14.0f * TextScale) * 0.5f), HUDStyle_AF::Text, TextScale, ETextAlign::Center);
		}

		// The load of the key in the Amber Domain: an amber strip along the bottom of the slot (red when it shorted out).
		if (OverloadSlot != INDEX_NONE && (Hero->GetSlotOverload(OverloadSlot) > 0.0f || Hero->IsSlotLocked(OverloadSlot)))
		{
			const float Load = Hero->IsSlotLocked(OverloadSlot) ? 1.0f : Hero->GetSlotOverload(OverloadSlot) / 100.0f;
			const FLinearColor LoadColor = Hero->IsSlotLocked(OverloadSlot) ? HUDStyle_AF::Danger : FLinearColor(1.0f, 0.62f, 0.12f);
			DrawRect(HUDStyle_AF::Faded(LoadColor, DrawOpacity), X + 2.0f * U, Y + SlotSize - 4.0f * U, Snap(18.0f * U * Load), 2.0f * U);
		}

		if (bSlotBlocked && !bActive)
		{
			// A red cross over the icon: the ability is locked by a state, not by its cooldown.
			for (int32 Step = 2; Step < 14; ++Step)
			{
				DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Danger, 0.85f * DrawOpacity), X + (3.0f + Step) * U, Y + (3.0f + Step) * U, U, U);
				DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Danger, 0.85f * DrawOpacity), X + (18.0f - Step) * U, Y + (3.0f + Step) * U, U, U);
			}
		}
		else if (Ability->GetResourceCost() > 0.0f)
		{
			// Cost in the corner, in the resource color (dim when it cannot be paid).
			DrawPixelText(FString::FromInt(FMath::RoundToInt(Ability->GetResourceCost())), X + SlotSize - 3.0f * U, Y + SlotSize - 3.0f * U - 14.0f * TextScale,
				bAffordable ? Hero->GetResourceColor() : HUDStyle_AF::Danger, TextScale, ETextAlign::Right);
		}

		const bool bReady = !bSlotBlocked && bAffordable && Cooldown <= 0.0f;
		const FString ShownKey = SlotKey(Slot);
		if (ShownKey == TEXT("HOLD"))
		{
			DrawPixelText(HudText_AF::SlotCap(ShownKey), X + SlotSize * 0.5f, Y + SlotSize + 2.0f * U, bReady ? HUDStyle_AF::Text : HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		}
		else
		{
			DrawKeyGlyph(ShownKey, X + SlotSize * 0.5f, Y + SlotSize + 2.0f * U, bReady ? HUDStyle_AF::Text : HUDStyle_AF::Dim);
		}
		// The hint lines of a hero are written with keyboard keys; the tooltip names the key of the device in use.
		const FString HintKey = Slot.InputTag == GameplayTags_AF::InputTagAttackHeavy ? FString(TEXT("Hold LMB")) : FString(Slot.KeyLabel);
		PointAtSlot(Ability, HintKey, PromptKeys(Hero, HintKey), X, Y, SlotSize);
		X += SlotSize + 2.0f * U;
	}

	// Ultimate seal (GDD 21.5: a separate indicator that fills up visibly): the Awakening's charge rises inside it,
	// a full seal shines, and while the Awakening lasts it glows white.
	X += 6.0f * U;
	const float SealCenterX = X + SealRadius * U;
	const float SealCenterY = Y + SlotSize * 0.5f;
	const FGameplayAbilitySpec* UltimateSpec = AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagUltimate);
	const FGameplayTag UltimateInput = UltimateSpec ? GameplayTags_AF::InputTagUltimate : GameplayTags_AF::InputTagZartAwakening;
	UltimateSpec = UltimateSpec ? UltimateSpec : AbilitySystem->FindAbilitySpecByInputTag(UltimateInput);
	const UGameplayAbility_AF* Ultimate = UltimateSpec ? Cast<UGameplayAbility_AF>(UltimateSpec->Ability) : nullptr;
	const float MaxCharge = Hero->GetMaxUltimateCharge();
	const float Charge = UltimateSpec && MaxCharge > 0.0f ? FMath::Clamp(Hero->GetUltimateCharge() / MaxCharge, 0.0f, 1.0f) : 0.0f;
	const bool bAwakened = AbilitySystem->IsAwakened();
	FLinearColor SealColor = UltimateSpec ? Theme.Bright : HUDStyle_AF::Shaded(Theme.Bright, 0.45f);
	if (bAwakened)
	{
		SealColor = FLinearColor::White;
	}
	else if (Charge >= 1.0f)
	{
		SealColor = FLinearColor::LerpUsingHSV(Theme.Bright, Theme.Light, 0.35f + 0.35f * FMath::Sin(Now * 8.0f));
	}
	DrawDiamond(SealCenterX, SealCenterY, SealRadius + 1, HUDStyle_AF::Ink);
	DrawDiamond(SealCenterX, SealCenterY, SealRadius, SealColor);
	DrawDiamond(SealCenterX, SealCenterY, SealRadius - 2, FLinearColor(Theme.Dark.R, Theme.Dark.G, Theme.Dark.B, 0.95f));
	if (Charge > 0.0f)
	{
		// Charge rises from the bottom row by row.
		const int32 Inner = SealRadius - 3;
		const int32 FilledRows = FMath::RoundToInt(Charge * (2 * Inner + 1));
		for (int32 Row = Inner; Row > Inner - FilledRows; --Row)
		{
			const int32 Half = Inner - FMath::Abs(Row);
			DrawRect(Theme.Middle, Snap(SealCenterX) - Half * U, Snap(SealCenterY) + Row * U, (2 * Half + 1) * U, U);
		}
	}
	if (!UltimateSpec)
	{
		DrawIcon(TEXT("Lock"), SealCenterX - 8.0f * U + U, SealCenterY - 8.0f * U + U, 16.0f * U, FLinearColor(1.0f, 1.0f, 1.0f, 0.3f));
	}
	else
	{
		const FName UltimateIcon = Ultimate && !Ultimate->GetHudIcon().IsNone() ? Ultimate->GetHudIcon() : FName(TEXT("Ultimate"));
		const FLinearColor IconTint = Charge >= 1.0f || bAwakened ? FLinearColor::White : FLinearColor(0.55f, 0.55f, 0.6f);
		if (!DrawThemedIcon(UltimateIcon, SealCenterX - 8.0f * U + U, SealCenterY - 8.0f * U + U, 16.0f * U, Theme, IconTint))
		{
			DrawIcon(TEXT("Ultimate"), SealCenterX - 8.0f * U + U, SealCenterY - 8.0f * U + U, 16.0f * U, IconTint);
		}
	}
	const FString UltimateKey = bPadPrompts ? ControlsReference_AF::KeyFor(Hero, UltimateInput, true) : ControlsReference_AF::KeyFor(Hero, UltimateInput, false);
	DrawKeyGlyph(UltimateKey, SealCenterX + U * 0.5f, Y + SlotSize + 2.0f * U, UltimateSpec ? HUDStyle_AF::Gold : HUDStyle_AF::Dim);
	PointAtSlot(Ultimate, UltimateKey, UltimateKey, SealCenterX - SealRadius * U, SealCenterY - SealRadius * U, (2.0f * SealRadius + 1.0f) * U);
	if (PendingTooltip.bValid && Ultimate && PendingTooltip.Title == Ultimate->GetDisplayName().ToString())
	{
		PendingTooltip.Subtitle = FText::Format(LOCTEXT("AwakeningCharge", "Key {0} - Awakening {1}%"), FText::FromString(HudText_AF::KeyCap(UltimateKey)), FMath::FloorToInt(Charge * 100.0f)).ToString();
	}

	if (bFeedbackShown && (Feedback.InputTag == GameplayTags_AF::InputTagUltimate || Feedback.InputTag == GameplayTags_AF::InputTagZartAwakening))
	{
		FeedbackX = SealCenterX;
	}
	if (FeedbackX >= 0.0f && !Feedback.Text.IsEmpty())
	{
		// Rises a little and fades in its last third; never leaves the screen.
		const FString Text = Feedback.Text.ToString();
		const float HalfWidth = MeasurePixelText(Text, TextScale) * 0.5f;
		const float CenterX = FMath::Clamp(FeedbackX, HalfWidth + 4.0f * U, Canvas->ClipX - HalfWidth - 4.0f * U);
		const float Life = FeedbackAge / AbilityFeedbackDuration;
		DrawOpacity = Life < 0.66f ? 1.0f : FMath::Clamp((1.0f - Life) / 0.34f, 0.0f, 1.0f);
		const float TextY = Y - 22.0f * U - LineHeight - Snap(4.0f * U * FMath::Min(Life * 3.0f, 1.0f));
		DrawPixelText(Text, Snap(CenterX), TextY, Feedback.bRefused ? HUDStyle_AF::Danger : HUDStyle_AF::Gold, TextScale, ETextAlign::Center);
		DrawOpacity = 1.0f;
	}
}

void AHUD_AF::DrawSoulBlock(const AHeroCharacter_AF* Hero)
{
	// Soul Form has its own ritual panel instead of the health block (GDD 21.11): shell, return progress, restrictions.
	const float Now = GetWorld()->GetTimeSeconds();
	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = 160.0f * U;
	const float Height = 14.0f * U + 4.0f * LineHeight;
	const float X = 8.0f * U;
	const float Y = Snap(Canvas->ClipY - 8.0f * U - Height);
	const float Glow = 0.75f + 0.25f * FMath::Sin(Now * 2.5f);

	DrawFrame(X, Y, Width, Height, HUDStyle_AF::Faded(HUDStyle_AF::Soul, Glow), FLinearColor(0.02f, 0.06f, 0.08f, 0.82f));
	DrawIcon(TEXT("Soul"), X + 3.0f * U, Y + 3.0f * U + Snap(FMath::Sin(Now * 3.0f) * U), 16.0f * U);

	const float ContentX = X + 22.0f * U;
	const float ContentRight = X + Width - 4.0f * U;
	float RowY = Y + 4.0f * U;
	// No hero's name here either (owner, 2026-11-16: the hero's name is not shown on the HUD).
	DrawPixelText(LOCTEXT("SoulForm", "SOUL FORM").ToString(), ContentX, RowY, HUDStyle_AF::Soul, TextScale);

	// Own shell: distance and how far the allies got with the restoration.
	const ASoulShell_AF* OwnShell = nullptr;
	for (TActorIterator<ASoulShell_AF> It(GetWorld()); It; ++It)
	{
		if (It->GetOwnerHero() == Hero)
		{
			OwnShell = *It;
			break;
		}
	}

	RowY += LineHeight + 2.0f * U;
	if (OwnShell)
	{
		const int32 Meters = FMath::RoundToInt(FVector::Dist2D(Hero->GetActorLocation(), OwnShell->GetActorLocation()) / 100.0f);
		DrawPixelText(FText::Format(LOCTEXT("ShellMeters", "SHELL {0}m"), HudText_AF::Num(Meters)).ToString(), ContentX, RowY, HUDStyle_AF::Text, TextScale);
		DrawPixelText(FText::Format(LOCTEXT("ReturnPercent", "RETURN {0}%"), FMath::RoundToInt(OwnShell->GetRestoreProgress() * 100.0f)).ToString(), ContentRight, RowY, HUDStyle_AF::Soul, TextScale, ETextAlign::Right);
		RowY += LineHeight + U;
		DrawPixelBar(ContentX, RowY, ContentRight - ContentX, 4.0f * U, OwnShell->GetRestoreProgress(), HUDStyle_AF::Soul, 0.0f, 0.25f);
	}
	else
	{
		DrawPixelText(LOCTEXT("ShellLost", "SHELL LOST").ToString(), ContentX, RowY, HUDStyle_AF::Danger, TextScale);
		RowY += LineHeight + U;
	}

	// What the soul cannot do, so the player is not left guessing.
	RowY += 7.0f * U;
	DrawPixelText(LOCTEXT("NoAttacksAllyHoldsFAtYourShell", "No attacks. Ally holds F at your shell").ToString(), ContentX, RowY, HUDStyle_AF::Dim, TextScale);
	RowY += LineHeight;
	DrawPixelText(LOCTEXT("ToBringYouBack", "to bring you back.").ToString(), ContentX, RowY, HUDStyle_AF::Dim, TextScale);
}

// ---------------------------------------------------------------------------------------------------------------------
// Allies, world markers, crosshair, screen effects, messages
// ---------------------------------------------------------------------------------------------------------------------

void AHUD_AF::DrawAllies(const AHeroCharacter_AF* Hero)
{
	const AGameStateBase* GameState = GetWorld()->GetGameState();
	if (!GameState)
	{
		return;
	}

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = 96.0f * U;
	const float Height = 10.0f * U + LineHeight;
	float Y = Snap(Canvas->ClipY * 0.36f);

	for (const APlayerState* Other : GameState->PlayerArray)
	{
		const AHeroCharacter_AF* Ally = Other ? Cast<AHeroCharacter_AF>(Other->GetPawn()) : nullptr;
		if (!Ally || Ally == Hero)
		{
			continue;
		}

		const FLinearColor PlayerColor = APingMarker_AF::GetPlayerColor(Other->GetPlayerId());
		const bool bSoul = Ally->IsInSoulForm();
		const float HealthFraction = Ally->GetHealth() / FMath::Max(Ally->GetMaxHealth(), 1.0f);
		const bool bCritical = !bSoul && HealthFraction < 0.25f;
		DrawFrame(8.0f * U, Y, Width, Height, bSoul ? HUDStyle_AF::Soul : (bCritical ? HUDStyle_AF::Danger : PlayerColor), HUDStyle_AF::PanelFill);

		const float ContentX = 12.0f * U;
		const float ContentRight = 8.0f * U + Width - 4.0f * U;
		DrawPixelText(Other->GetPlayerName(), ContentX, Y + 3.0f * U, PlayerColor, TextScale);

		const float Distance = FVector::Dist2D(Hero->GetActorLocation(), Ally->GetActorLocation());
		const FString Right = bSoul ? LOCTEXT("Soul", "SOUL").ToString() : (Distance > 6000.0f ? FText::Format(LOCTEXT("Meters", "{0}m"), HudText_AF::Num(FMath::RoundToInt(Distance / 100.0f))).ToString() : Ally->GetDisplayName().ToString());
		DrawPixelText(Right, ContentRight, Y + 3.0f * U, bSoul ? HUDStyle_AF::Soul : HUDStyle_AF::Dim, TextScale, ETextAlign::Right);
		DrawPixelBar(ContentX, Y + 5.0f * U + LineHeight, ContentRight - ContentX, 2.0f * U, bSoul ? 0.0f : HealthFraction, HUDStyle_AF::Health);
		Y += Height + 3.0f * U;
	}
}

void AHUD_AF::DrawChat()
{
	const APlayerController_AF* Player = Cast<APlayerController_AF>(GetOwningPlayerController());
	if (!Player)
	{
		return;
	}
	const double Now = FPlatformTime::Seconds();
	const bool bOpen = Player->IsChatOpen();
	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = 150.0f * U;
	const float X = Snap(Canvas->ClipX - Width - 6.0f * U);
	const float TextWidth = Width - 10.0f * U;

	// The rows to show, newest at the bottom: every line still alive (all remembered ones while a line is typed),
	// wrapped to the panel, until the panel is full.
	struct FChatRow
	{
		FString Text;
		FString Author;
		FLinearColor Color;
		FLinearColor TextColor = FLinearColor::White;
		float Alpha = 1.0f;
	};
	TArray<FChatRow> Rows;
	const TArray<APlayerController_AF::FChatLine_AF>& Lines = Player->GetChatLines();
	for (int32 Index = Lines.Num() - 1; Index >= 0 && Rows.Num() < MaxChatRows; --Index)
	{
		const APlayerController_AF::FChatLine_AF& Line = Lines[Index];
		const float Age = Now - Line.Time;
		if (!bOpen && Age > ChatLineLife)
		{
			break;
		}
		// A written line is "name: text"; a line about the team already begins with the player's name and a colon
		// (ClientHearTeamEvent), and is drawn dimmer, so talk and events read apart.
		const FString Author = (Line.bEvent ? Line.Author : Line.Author.Left(16)) + TEXT(":");
		const TArray<FString> Wrapped = WrapPixelText(Line.bEvent ? Line.Text : Author + TEXT(" ") + Line.Text, TextWidth, TextScale);
		for (int32 Part = Wrapped.Num() - 1; Part >= 0 && Rows.Num() < MaxChatRows; --Part)
		{
			FChatRow Row;
			Row.Text = Wrapped[Part];
			Row.Author = Part == 0 && Row.Text.StartsWith(Author) ? Author : FString();
			Row.Color = Line.Color;
			Row.TextColor = Line.bEvent ? HUDStyle_AF::Dim : HUDStyle_AF::Text;
			// A line fades over its last second and a half.
			Row.Alpha = bOpen ? 1.0f : FMath::Clamp((ChatLineLife - Age) / 1.5f, 0.0f, 1.0f);
			Rows.Insert(Row, 0);
		}
	}
	if (Rows.IsEmpty() && !bOpen)
	{
		return;
	}

	// The panel grows upward from a fixed bottom line, so new lines never push the typed one around.
	const float InputHeight = bOpen ? LineHeight + 3.0f * U : 0.0f;
	const float Height = Snap(Rows.Num() * LineHeight + InputHeight + 7.0f * U);
	const float Bottom = Snap(Canvas->ClipY * 0.6f);
	const float Y = Bottom - Height;
	// No frame (owner, 2026-11-16): the lines stand over the world with their outlines; only the typed line has a rule over it.

	float RowY = Y + 4.0f * U;
	for (const FChatRow& Row : Rows)
	{
		DrawOpacity = Row.Alpha;
		DrawPixelText(Row.Text, X + 5.0f * U, RowY, Row.TextColor, TextScale);
		if (!Row.Author.IsEmpty())
		{
			// The writer's name in the writer's color, over the same letters.
			DrawPixelText(Row.Author, X + 5.0f * U, RowY, Row.Color, TextScale);
		}
		RowY += LineHeight;
	}
	DrawOpacity = 1.0f;

	if (bOpen)
	{
		// The line being typed: its end stays in view when it is longer than the panel; the caret blinks.
		const FString Prompt = LOCTEXT("ChatSay", "SAY").ToString() + TEXT(": ");
		const float PromptWidth = MeasurePixelText(Prompt, TextScale) + 2.0f * TextScale;
		FString Shown = Player->GetChatDraft();
		while (Shown.Len() > 1 && MeasurePixelText(Shown, TextScale) > TextWidth - PromptWidth - 6.0f * U)
		{
			Shown.RightChopInline(1);
		}
		const float InputY = Y + Height - LineHeight - 3.0f * U;
		DrawRect(HUDStyle_AF::Faded(HUDStyle_AF::Gold, 0.5f), X + 4.0f * U, InputY - 2.0f * U, Width - 8.0f * U, U);
		DrawPixelText(Prompt, X + 5.0f * U, InputY, HUDStyle_AF::Gold, TextScale);
		DrawPixelText(Shown, X + 5.0f * U + PromptWidth, InputY, HUDStyle_AF::Text, TextScale);
		if (FMath::Fmod(Now, 1.0) < 0.55)
		{
			const float CaretX = X + 5.0f * U + PromptWidth + MeasurePixelText(Shown, TextScale) + (Shown.IsEmpty() ? 0.0f : 2.0f * TextScale);
			DrawRect(HUDStyle_AF::Text, Snap(CaretX), InputY, U, 6.0f * U);
		}
		DrawPixelText(LOCTEXT("ChatHint", "Enter: send   Esc: close").ToString(), X + Width - 2.0f * U, Bottom + 3.0f * U, HUDStyle_AF::Dim, TextScale, ETextAlign::Right);
	}
}

void AHUD_AF::DrawEnemyPlates(const AHeroCharacter_AF* Hero)
{
	UWorld* World = GetWorld();
	const float U = Unit;
	const float Now = World->GetTimeSeconds();
	const float DeltaSeconds = World->GetDeltaSeconds();
	const FVector ViewOrigin = Hero->GetActorLocation();
	// Distortion III (GDD 25.4.1: may alter perceived position): enemy plates drift away from the bodies under them.
	const bool bPositionError = Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion) >= 3;

	/** One enemy that could have a plate this frame: where, how far, and whether it matters now. */
	struct FCandidate
	{
		const AEnemyCharacter_AF* Enemy = nullptr;
		FVector2D Anchor = FVector2D::ZeroVector;
		float Distance = 0.0f;
		bool bWanted = false;
	};
	TArray<FCandidate> Candidates;

	// The enemy nearest the crosshair is the one the player is looking at.
	const FVector2D ScreenCenter(Canvas->ClipX * 0.5f, Canvas->ClipY * 0.5f);
	float FocusDistance = Canvas->ClipY * 0.15f;
	const AEnemyCharacter_AF* Focus = nullptr;
	for (TActorIterator<AEnemyCharacter_AF> It(World); It; ++It)
	{
		const AEnemyCharacter_AF* Enemy = *It;
		// Bosses have their own bar under the compass.
		const float Distance = Enemy ? FVector::Dist(Enemy->GetActorLocation(), ViewOrigin) : 0.0f;
		if (!Enemy || !Enemy->IsAlive() || Enemy->IsBoss() || Distance > EnemyBarDistance)
		{
			continue;
		}

		// Remember its health: a hit keeps its plate up for a while and leaves a pale "recent loss" on the bar.
		FPlateMemory_AF& Memory = PlateMemory.FindOrAdd(Enemy);
		const float Health = Enemy->GetHealth();
		if (Memory.LastHealth >= 0.0f && Health < Memory.LastHealth - 0.01f)
		{
			Memory.LastHurtTime = Now;
		}
		Memory.LastHealth = Health;
		Memory.GhostHealth = Memory.GhostHealth < Health || Memory.GhostHealth < 0.0f ? Health
			: (Now - Memory.LastHurtTime > 0.4f ? FMath::FInterpConstantTo(Memory.GhostHealth, Health, DeltaSeconds, Enemy->GetMaxHealth() * 0.8f) : Memory.GhostHealth);

		const FVector Head = Enemy->GetActorLocation() + FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight() + 120.0f);
		FVector Screen = Project(Head);
		if (Screen.Z <= 0.0f || Screen.X < -40.0f * U || Screen.X > Canvas->ClipX + 40.0f * U || Screen.Y < 0.0f || Screen.Y > Canvas->ClipY)
		{
			continue;
		}
		if (bPositionError)
		{
			Screen.X += FMath::Sin(Now * 2.3f + Enemy->GetUniqueID()) * 30.0f * U;
		}
		FCandidate Candidate;
		Candidate.Enemy = Enemy;
		Candidate.Anchor = FVector2D(Screen.X, Screen.Y);
		Candidate.Distance = Distance;
		// Gark: an enemy he can execute always gets its plate (GDD 18.5, RT_GARK_E01: enemies under the threshold are lit).
		const float Threshold = Hero->GetExecutionThreshold(Enemy);
		const bool bExecutable = Threshold > 0.0f && Health <= Enemy->GetMaxHealth() * Threshold;
		Candidate.bWanted = bExecutable || Enemy->HasGameplayTag(GameplayTags_AF::StateSentenced) || Enemy->HasGameplayTag(GameplayTags_AF::StateComputed)
			|| Enemy->HasGameplayTag(GameplayTags_AF::StateTargetError) || Enemy->HasGameplayTag(GameplayTags_AF::StateCommandTarget)
			|| Enemy->HasGameplayTag(GameplayTags_AF::StateToriaMark) || Enemy->HasGameplayTag(GameplayTags_AF::StateAshenMark)
			|| Now - Memory.LastHurtTime < PlateHurtMemory || Enemy->IsElite() || Enemy->IsMarked()
			|| Enemy->HasGameplayTag(GameplayTags_AF::StateTelegraphing) || Enemy->HasGameplayTag(GameplayTags_AF::StateOpen) || Enemy->GetRefractCharges() > 0;
		const float FromCenter = FVector2D::Distance(Candidate.Anchor, ScreenCenter);
		if (FromCenter < FocusDistance)
		{
			FocusDistance = FromCenter;
			Focus = Enemy;
		}
		Candidates.Add(Candidate);
	}

	// At most MaxEnemyPlates plates, nearest first; the enemy at the crosshair always gets one.
	Candidates.Sort([](const FCandidate& A, const FCandidate& B) { return A.Distance < B.Distance; });
	TSet<const AActor*> Shown;
	if (Focus)
	{
		Shown.Add(Focus);
	}
	for (const FCandidate& Candidate : Candidates)
	{
		if (Shown.Num() >= MaxEnemyPlates)
		{
			break;
		}
		if (Candidate.bWanted)
		{
			Shown.Add(Candidate.Enemy);
		}
	}

	// Plates fade in and out (about a fifth of a second) instead of popping, so a crowd never makes them blink.
	for (auto It = PlateMemory.CreateIterator(); It; ++It)
	{
		const AActor* Enemy = It.Key().Get();
		if (!Enemy)
		{
			It.RemoveCurrent();
			continue;
		}
		It.Value().Fade = FMath::FInterpConstantTo(It.Value().Fade, Shown.Contains(Enemy) ? 1.0f : 0.0f, DeltaSeconds, 5.0f);
	}

	// Farthest drawn first, so nearer plates end up on top; far plates are fainter.
	for (int32 Index = Candidates.Num() - 1; Index >= 0; --Index)
	{
		const FCandidate& Candidate = Candidates[Index];
		const AEnemyCharacter_AF* Enemy = Candidate.Enemy;
		const FPlateMemory_AF& Memory = PlateMemory.FindChecked(Enemy);
		if (Memory.Fade <= 0.01f)
		{
			continue;
		}
		const bool bFocused = Enemy == Focus;
		const bool bElite = Enemy->IsElite();
		const float DistanceFade = bFocused ? 1.0f : FMath::GetMappedRangeValueClamped(FVector2D(EnemyBarDistance * 0.5f, EnemyBarDistance), FVector2D(1.0f, 0.6f), Candidate.Distance);
		DrawOpacity = Memory.Fade * DistanceFade;

		// The plate: a slanted shard of health with the pale recent loss, a thin golden shard of posture under it.
		// Elites: a wider shard under a small gold crown, their name always shown.
		const float BarWidth = (bElite ? 52.0f : 34.0f) * U;
		const float X = Snap(Candidate.Anchor.X - BarWidth * 0.5f);
		const float Y = Snap(Candidate.Anchor.Y);
		const float MaxHealth = FMath::Max(Enemy->GetMaxHealth(), 1.0f);
		// Under Gark's execution threshold the bar pulses bright and a skull hangs beside it.
		const float Threshold = Hero->GetExecutionThreshold(Enemy);
		const bool bExecutable = Threshold > 0.0f && Enemy->GetHealth() <= MaxHealth * Threshold;
		const FLinearColor BarColor = bExecutable ? FLinearColor::LerpUsingHSV(HUDStyle_AF::Health, FLinearColor(1.0f, 0.55f, 0.75f), 0.5f + 0.5f * FMath::Sin(Now * 10.0f)) : HUDStyle_AF::Health;
		DrawShardBar(X, Y - 4.0f * U, BarWidth, 3.0f * U, Enemy->GetHealth() / MaxHealth, BarColor, Memory.GhostHealth / MaxHealth);
		if (Threshold > 0.0f)
		{
			// The threshold itself: a small notch on the bar where executions begin.
			DrawRect(HUDStyle_AF::Faded(FLinearColor(1.0f, 0.55f, 0.75f), DrawOpacity), Snap(X + BarWidth * Threshold), Y - 6.0f * U, U, 2.0f * U);
		}
		if (bExecutable || Enemy->HasGameplayTag(GameplayTags_AF::StateSentenced))
		{
			const float SignSize = 16.0f * TextScale;
			DrawIcon(bExecutable ? TEXT("Execute") : TEXT("Sentence"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateComputed))
		{
			// Computed by Nemo's True Line: everyone's hits land 30% harder.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(TEXT("Computed"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateTargetError))
		{
			// Spite's false target sign: its allies attack it.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(TEXT("TargetError"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateCommandTarget))
		{
			// Callisto's Command Target; the window of Jata lights it up.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(Enemy->HasGameplayTag(GameplayTags_AF::StateCommandWindow) ? TEXT("Jata") : TEXT("CommandTarget"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateToriaMark))
		{
			// Okin's mark: everyone sees whom to press.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(TEXT("ToriaMark"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateAshenMark))
		{
			// Frida's Ashen Mark: hits on it give a shield.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(TEXT("AshenMark"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateStabilized))
		{
			// Stabilized by Zart: its attacks carry no effects.
			const float SignSize = 16.0f * TextScale;
			DrawIcon(TEXT("Stabilized"), X + BarWidth + 3.0f * U, Y - 2.0f * U - SignSize * 0.5f - 2.0f * U, SignSize);
		}
		DrawShardBar(X - U, Y + U, BarWidth, U, Enemy->GetPosture() / FMath::Max(Enemy->GetMaxPosture(), 1.0f), HUDStyle_AF::Posture);
		const float CenterX = Candidate.Anchor.X;
		if (bElite)
		{
			const float CrownX = Snap(CenterX);
			const FLinearColor Crown = HUDStyle_AF::Faded(HUDStyle_AF::Gold, DrawOpacity);
			DrawRect(Crown, CrownX - 3.0f * U, Y - 6.0f * U, 7.0f * U, U);
			DrawRect(Crown, CrownX - 3.0f * U, Y - 8.0f * U, U, 2.0f * U);
			DrawRect(Crown, CrownX, Y - 9.0f * U, U, 3.0f * U);
			DrawRect(Crown, CrownX + 3.0f * U, Y - 8.0f * U, U, 2.0f * U);
		}
		if (bFocused || bElite)
		{
			// A Mirror Seed's copy says so (a decoy does not: telling it apart is the player's job).
			const FString Name = Enemy->IsMirrorCopy() ? LOCTEXT("Mirror", "Mirror ").ToString() + Enemy->GetDisplayName().ToString() : Enemy->GetDisplayName().ToString();
			DrawPixelText(Name, CenterX, Y - (bElite ? 11.0f : 7.0f) * U - 14.0f * TextScale, bElite ? HUDStyle_AF::Gold : FLinearColor::White, TextScale, ETextAlign::Center);
		}

		// Danger always reads at full strength (GDD 21.27: a coming attack is top priority).
		DrawOpacity = Memory.Fade;
		if (Enemy->HasGameplayTag(GameplayTags_AF::StateOpen))
		{
			DrawPixelText(LOCTEXT("Open", "OPEN").ToString(), CenterX, Y + 4.0f * U, HUDStyle_AF::Gold, TextScale * 2, ETextAlign::Center);
		}
		else if (Enemy->HasGameplayTag(GameplayTags_AF::StateTelegraphing))
		{
			const float NameSpace = bFocused || bElite ? 14.0f * TextScale + 2.0f * U : 0.0f;
			DrawPixelText(TEXT("!"), CenterX, Y - (bElite ? 13.0f : 9.0f) * U - NameSpace - 28.0f * TextScale, HUDStyle_AF::Danger, TextScale * 2, ETextAlign::Center);
		}
		// Obsidian Refractor: how many caught shots wait in its shield (they come back from the side).
		if (Enemy->GetRefractCharges() > 0)
		{
			DrawPixelText(FString::Printf(TEXT("x%d"), Enemy->GetRefractCharges()), X + BarWidth + 3.0f * U, Y - 5.0f * U, FLinearColor(0.72f, 0.5f, 1.0f), TextScale);
		}
		if (Enemy->IsMarked())
		{
			const float MarkSize = 16.0f * TextScale;
			DrawIcon(TEXT("Mark"), X - MarkSize - 3.0f * U, Y - 2.0f * U - MarkSize * 0.5f, MarkSize);
		}

		// Negative effects on the enemy: small icons under the bar with tier pips (no words).
		if (const UStatusEffectsComponent_AF* Effects = Enemy->GetStatusEffects())
		{
			const float IconSize = 16.0f * TextScale;
			float IconX = X;
			for (const EStatusEffect_AF Effect : UStatusEffectsComponent_AF::GetHandledEffects())
			{
				const int32 Tier = Effects->GetEffectTier(Effect);
				if (Tier > 0)
				{
					const FActiveStatus_AF Look = StatusCatalog_AF::DescribeEffect(Effect, Tier);
					DrawIcon(Look.Icon, IconX, Y + 4.0f * U, IconSize);
					for (int32 Pip = 0; Pip < Tier; ++Pip)
					{
						DrawRect(HUDStyle_AF::Faded(Look.Color, DrawOpacity), IconX + Pip * 2.0f * U, Y + 4.0f * U + IconSize, U, U);
					}
					IconX += IconSize + U;
				}
			}
		}
	}
	DrawOpacity = 1.0f;
}

void AHUD_AF::DrawWorldMarkers(const AHeroCharacter_AF* Hero)
{
	UWorld* World = GetWorld();
	const FVector ViewOrigin = Hero->GetActorLocation();

	// Enemies: health plates laid out so they never cover each other.
	DrawEnemyPlates(Hero);

	// Hero pedestals of the test arena. Russian names are longer: a label that would cover an earlier one rises a line.
	TArray<FBox2D> UsedPedestalLabels;
	for (TActorIterator<AHeroSwitchPoint_AF> It(World); It; ++It)
	{
		const AHeroSwitchPoint_AF* Point = *It;
		if (!Point || FVector::Dist(Point->GetActorLocation(), ViewOrigin) > 6000.0f || (Point->IsResident() && Point->IsTaken()))
		{
			continue;
		}

		const FVector Screen = Project(Point->GetActorLocation() + FVector(0.0f, 0.0f, 870.0f));
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		const bool bCurrent = Point->GetHeroClass() && Hero->IsA(Point->GetHeroClass());
		const bool bInRange = FVector::Dist2D(Point->GetActorLocation(), ViewOrigin) <= Point->GetUseRadius();
		FString Label = Point->GetHeroName().ToString();
		if (bCurrent)
		{
			Label += LOCTEXT("Current", " (current)").ToString();
		}
		else if (bInRange)
		{
			Label += FText::Format(LOCTEXT("PressKey", " - press {0}"), InteractKeyText(Hero)).ToString();
		}
		const float HalfWidth = MeasurePixelText(Label, TextScale) * 0.5f + Unit;
		const float LineHeight = 16.0f * TextScale;
		float LabelY = Screen.Y;
		for (int32 Try = 0; Try < 4; ++Try)
		{
			const FBox2D Box(FVector2D(Screen.X - HalfWidth, LabelY), FVector2D(Screen.X + HalfWidth, LabelY + LineHeight));
			if (!UsedPedestalLabels.ContainsByPredicate([&Box](const FBox2D& Used) { return Used.Intersect(Box); }))
			{
				break;
			}
			LabelY -= LineHeight;
		}
		UsedPedestalLabels.Add(FBox2D(FVector2D(Screen.X - HalfWidth, LabelY), FVector2D(Screen.X + HalfWidth, LabelY + LineHeight)));
		DrawPixelText(Label, Screen.X, LabelY, bCurrent ? HUDStyle_AF::Dim : HUDStyle_AF::Gold, TextScale, ETextAlign::Center);
	}

	// Names of the zones of the Interworld.
	for (TActorIterator<AHubLabel_AF> It(World); It; ++It)
	{
		const AHubLabel_AF* Label = *It;
		if (!Label || FVector::Dist2D(Label->GetActorLocation(), ViewOrigin) > Label->ShowDistance)
		{
			continue;
		}
		const FVector Screen = Project(Label->GetActorLocation());
		if (Screen.Z > 0.0f)
		{
			DrawPixelText(Label->LabelText.ToString(), Screen.X, Screen.Y, HUDStyle_AF::Soul, TextScale, ETextAlign::Center);
		}
	}

	for (TActorIterator<ASoulShell_AF> It(World); It; ++It)
	{
		const ASoulShell_AF* Shell = *It;
		if (!Shell || !Shell->GetOwnerHero() || Shell->GetOwnerHero() == Hero)
		{
			continue;
		}

		const FVector Screen = Project(Shell->GetActorLocation() + FVector(0.0f, 0.0f, 450.0f));
		if (Screen.Z <= 0.0f)
		{
			continue;
		}

		const FString Label = FText::Format(LOCTEXT("HoldKeyToRestore", "{0} - hold {2} to restore {1}%"), Shell->GetOwnerHero()->GetDisplayName(), FMath::RoundToInt(Shell->GetRestoreProgress() * 100.0f), InteractKeyText(Hero)).ToString();
		DrawPixelText(Label, Screen.X, Screen.Y, HUDStyle_AF::Soul, TextScale, ETextAlign::Center);
	}
}

void AHUD_AF::DrawHeroCard(const AHeroCharacter_AF* Hero)
{
	// The nearest pedestal of the Circle of Embodiment within reach.
	const AHeroSwitchPoint_AF* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AHeroSwitchPoint_AF> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation());
		if (It->ShowsShell() && !It->IsTaken() && It->GetHeroClass() && Distance <= It->GetUseRadius() && Distance < NearestDistance)
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}
	const AHeroCharacter_AF* Shown = Nearest ? Nearest->GetHeroClass()->GetDefaultObject<AHeroCharacter_AF>() : nullptr;
	const UHeroData_AF* Data = Shown ? Shown->GetHeroData() : nullptr;
	if (!Data)
	{
		return;
	}

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = Snap(FMath::Max(Canvas->ClipX * 0.3f, 180.0f * U));
	const float TextWidth = Width - 8.0f * U;

	// Long values wrap at words: every line below is one row of the card.
	struct FCardLine
	{
		FString Text;
		FLinearColor Color;
	};
	TArray<FCardLine> Lines;
	const auto AddWrapped = [&](const FString& Text, const FLinearColor& Color)
	{
		TArray<FString> Words;
		Text.ParseIntoArray(Words, TEXT(" "));
		FString Line;
		for (const FString& Word : Words)
		{
			const FString Longer = Line.IsEmpty() ? Word : Line + TEXT(" ") + Word;
			if (!Line.IsEmpty() && MeasurePixelText(Longer, TextScale) > TextWidth)
			{
				Lines.Add({ Line, Color });
				Line = Word;
			}
			else
			{
				Line = Longer;
			}
		}
		if (!Line.IsEmpty())
		{
			Lines.Add({ Line, Color });
		}
	};
	const auto AddRow = [&](const FText& Name, const FText& Value)
	{
		AddWrapped(FText::Format(LOCTEXT("CardRow", "{0}: {1}"), Name, Value).ToString(), HUDStyle_AF::Text);
	};
	AddWrapped(Data->Role.ToString(), HUDStyle_AF::Dim);
	AddRow(LOCTEXT("Weapons", "Weapons"), Data->WeaponNames);
	AddRow(LOCTEXT("Resource", "Resource"), Data->ResourceName);
	AddRow(LOCTEXT("Style", "Style"), Data->Style);
	AddRow(LOCTEXT("Home", "Home"), Data->NativeDimension);
	AddRow(LOCTEXT("SoulForm547", "Soul Form"), Data->SoulFeature);

	const float Height = Snap(LineHeight * (Lines.Num() + 1) + 10.0f * U);
	const float X = Snap(Canvas->ClipX - Width - 6.0f * U);
	const float Y = Snap(26.0f * U + 2.0f * LineHeight);
	DrawFrame(X, Y, Width, Height, HUDStyle_AF::PanelBorder, HUDStyle_AF::PanelFill);
	DrawPixelText(Data->DisplayName.ToUpper().ToString(), X + 4.0f * U, Y + 4.0f * U, HUDStyle_AF::Gold, TextScale);
	float LineY = Y + 6.0f * U + LineHeight;
	for (const FCardLine& Line : Lines)
	{
		DrawPixelText(Line.Text, X + 4.0f * U, LineY, Line.Color, TextScale);
		LineY += LineHeight;
	}
}

FBox2D AHUD_AF::DrawPortalCard(const AHeroCharacter_AF* Hero)
{
	const AAbyssPortal_AF* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<AAbyssPortal_AF> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation());

		// The world reads from far away too, above the portal.
		const FVector Screen = Project(It->GetActorLocation() + FVector(0.0f, 0.0f, It->OutlineRadius * 2.0f + 500.0f));
		if (Screen.Z > 0.0f && Distance <= 16000.0f)
		{
			const EPortalAction_AF Action = It->GetSpec().Action;
			const FString Label = Action == EPortalAction_AF::Return ? FString(LOCTEXT("ReturnToTheInterworld", "Return to the Interworld").ToString()) : Action == EPortalAction_AF::Deeper ? FString(LOCTEXT("Deeper", "Deeper").ToString())
				: Action == EPortalAction_AF::ToAbyss ? FString(LOCTEXT("BackToTheAbyssLabel", "Back to the Abyss").ToString())
				: It->GetSpec().bSpent ? FString(LOCTEXT("PortalPassedLabel", "Passed").ToString())
				: Action == EPortalAction_AF::Resume ? FString(LOCTEXT("UnfinishedAttempt", "Unfinished attempt").ToString())
				: Action == EPortalAction_AF::FinalRift ? FString(LOCTEXT("HeartOfTheRiftLabel", "Heart of the Rift").ToString()) : FText::Format(LOCTEXT("WorldAndType", "{0}: {1}"), AbyssGenerator_AF::GetWorldName(It->GetSpec().World), AbyssGenerator_AF::GetTypeName(It->GetSpec().Type)).ToString();
			DrawPixelText(Label, Screen.X, Screen.Y, It->GetSpec().bActive ? HUDStyle_AF::Text : HUDStyle_AF::Dim, TextScale, ETextAlign::Center);
		}
		if (Distance <= It->GetUseRadius() && Distance < NearestDistance)
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}
	if (!Nearest)
	{
		return FBox2D(ForceInit);
	}

	const FPortalSpec_AF& Spec = Nearest->GetSpec();
	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	TArray<TPair<FString, FLinearColor>> Lines;
	if (Spec.Action == EPortalAction_AF::Return)
	{
		// GDD 11.5: the safe way, and it ends the attempt: the card says both.
		Lines.Emplace(LOCTEXT("BackToTheInterworld", "Back to the Interworld").ToString(), HUDStyle_AF::Text);
		Lines.Emplace(LOCTEXT("SafeTheAttemptEndsHere", "Safe: the attempt ends here").ToString(), HUDStyle_AF::Text);
	}
	else if (Spec.Action == EPortalAction_AF::ToAbyss)
	{
		// 2026-11-09: every dimension leads back to the Abyss; the next choice is made there.
		Lines.Emplace(LOCTEXT("CardToAbyss", "Back to the Abyss").ToString(), HUDStyle_AF::Text);
		Lines.Emplace(LOCTEXT("CardToAbyssChoice", "There: the next portal or the way home").ToString(), HUDStyle_AF::Soul);
	}
	else if (Spec.Action == EPortalAction_AF::Deeper)
	{
		Lines.Emplace(FText::Format(LOCTEXT("CardDimension", "Dimension: {0}"), AbyssGenerator_AF::GetDimensionName(Spec.Dimension)).ToString(), HUDStyle_AF::Text);
		if (Spec.Type != EPortalType_AF::Normal)
		{
			// Portals with meaning (2026-11-08): the way deeper has its scenario too.
			Lines.Emplace(FText::Format(LOCTEXT("CardType", "Type: {0}"), AbyssGenerator_AF::GetTypeName(Spec.Type)).ToString(), HUDStyle_AF::Text);
			Lines.Emplace(AbyssGenerator_AF::GetTypeEffect(Spec.Type).ToString(), HUDStyle_AF::Soul);
		}
		Lines.Emplace(FText::Format(LOCTEXT("CardRisk", "Risk: {0} of 5"), Spec.RiskTier).ToString(), HUDStyle_AF::Danger);
		Lines.Emplace(FText::Format(LOCTEXT("CardReward", "Reward: {0} of 5"), Spec.RewardTier).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardInstability", "Instability: +{0}"), Spec.InstabilityDelta).ToString(), HUDStyle_AF::Danger);
		Lines.Emplace(LOCTEXT("ANewSecondChance", "A new second chance").ToString(), HUDStyle_AF::Soul);
	}
	else if (Spec.Action == EPortalAction_AF::FinalRift)
	{
		// GDD 26.4: the finale names what waits inside and what its end means.
		Lines.Emplace(LOCTEXT("CardHeartWorlds", "Eydora, Mnemora, Nar-Kael and the Interworld in one fight").ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardRisk", "Risk: {0} of 5"), Spec.RiskTier).ToString(), HUDStyle_AF::Danger);
		Lines.Emplace(LOCTEXT("CardHeartEnd", "Its fall closes the Rift").ToString(), HUDStyle_AF::Soul);
	}
	else if (Spec.Action == EPortalAction_AF::Resume)
	{
		// GDD 23.14: the attempt goes on from its last confirmed moment, and the card names the price of leaving it.
		Lines.Emplace(FText::Format(LOCTEXT("CardDimension", "Dimension: {0}"), AbyssGenerator_AF::GetDimensionName(Spec.Dimension)).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardDepth", "Depth: {0}"), Spec.Depth).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(LOCTEXT("AJumpFromTheEdgeGivesItUpAQuarterIsKept", "Opening the Well gives it up: a quarter is kept").ToString(), HUDStyle_AF::Danger);
	}
	else
	{
		Lines.Emplace(FText::Format(LOCTEXT("CardWorld", "World: {0}"), AbyssGenerator_AF::GetWorldName(Spec.World)).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardType", "Type: {0}"), AbyssGenerator_AF::GetTypeName(Spec.Type)).ToString(), HUDStyle_AF::Text);
	}
	if (Spec.Action != EPortalAction_AF::Enter)
	{
		// The lines above are the whole promise of an exit.
	}
	else if (Spec.bSpent)
	{
		// The way back (2026-11-09): a portal already gone through, or a route with nothing left but home.
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
		Lines.Emplace((Run && Run->IsRouteComplete() ? LOCTEXT("CardRouteComplete", "The route is complete: the way home is in the middle")
			: LOCTEXT("CardPortalPassed", "Passed: this way is behind you")).ToString(), HUDStyle_AF::Dim);
	}
	else if (Spec.bHidden)
	{
		// GDD 11.9: only a broken portal may hide this, and the card says so.
		Lines.Emplace(LOCTEXT("DamagedItsPromiseCannotBeRead", "Damaged: its promise cannot be read").ToString(), HUDStyle_AF::Danger);
	}
	else
	{
		Lines.Emplace(FText::Format(LOCTEXT("CardDimension", "Dimension: {0}"), AbyssGenerator_AF::GetDimensionName(Spec.Dimension)).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardRisk", "Risk: {0} of 5"), Spec.RiskTier).ToString(), Spec.RiskTier >= 3 ? HUDStyle_AF::Danger : HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardReward", "Reward: {0} of 5"), Spec.RewardTier).ToString(), HUDStyle_AF::Text);
		Lines.Emplace(FText::Format(LOCTEXT("CardInstability", "Instability: +{0}"), Spec.InstabilityDelta).ToString(), Spec.InstabilityDelta > 0 ? HUDStyle_AF::Danger : HUDStyle_AF::Dim);
		const FText Effect = AbyssGenerator_AF::GetTypeEffect(Spec.Type);
		if (!Effect.IsEmpty())
		{
			Lines.Emplace(Effect.ToString(), HUDStyle_AF::Soul);
		}
	}
	if (Spec.bActive || !Spec.bSpent)
	{
		Lines.Emplace(Spec.bActive ? FText::Format(LOCTEXT("HoldKeyToEnter", "Hold {0} to enter"), InteractKeyText(Hero)).ToString() : LOCTEXT("SealedThisWayDoesNotOpen", "Sealed: this way does not open").ToString(), Spec.bActive ? HUDStyle_AF::Gold : HUDStyle_AF::Dim);
	}

	float Width = 150.0f * U;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		Width = FMath::Max(Width, MeasurePixelText(Line.Key, TextScale) + 8.0f * U);
	}
	Width = Snap(Width);
	const bool bCharging = Nearest->GetCharge() > 0.0f;
	const float Height = Snap(LineHeight * (Lines.Num() + 1) + 10.0f * U + (bCharging ? 8.0f * U : 0.0f));
	const float X = Snap(Canvas->ClipX - Width - 6.0f * U);
	const float Y = Snap(26.0f * U + 2.0f * LineHeight);
	DrawFrame(X, Y, Width, Height, HUDStyle_AF::PanelBorder, HUDStyle_AF::PanelFill);
	DrawPixelText(Spec.Action == EPortalAction_AF::Enter || Spec.Action == EPortalAction_AF::Resume || Spec.Action == EPortalAction_AF::FinalRift ? LOCTEXT("Portal", "PORTAL").ToString() : LOCTEXT("Exit", "EXIT").ToString(), X + 4.0f * U, Y + 4.0f * U, HUDStyle_AF::Gold, TextScale);
	float LineY = Y + 6.0f * U + LineHeight;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		DrawPixelText(Line.Key, X + 4.0f * U, LineY, Line.Value, TextScale);
		LineY += LineHeight;
	}
	if (bCharging)
	{
		DrawShardBar(X + 4.0f * U, LineY + 2.0f * U, Width - 8.0f * U, 4.0f * U, Nearest->GetCharge(), HUDStyle_AF::Soul, 0.0f);
	}
	return FBox2D(FVector2D(X, Y), FVector2D(X + Width, Y + Height));
}

void AHUD_AF::DrawGoalPanel()
{
	const ADimensionGoal_AF* Goal = nullptr;
	for (TActorIterator<ADimensionGoal_AF> It(GetWorld()); It; ++It)
	{
		Goal = *It;
	}
	if (!Goal || Goal->GetPhase() == EGoalPhase_AF::Inactive)
	{
		return;
	}

	FString Line;
	switch (Goal->GetPhase())
	{
	case EGoalPhase_AF::Gathering:
		Line = LOCTEXT("GoalDoneTheExitGathers", "Goal done: the exit gathers").ToString();
		break;
	case EGoalPhase_AF::Open:
		Line = Goal->IsFinale() ? LOCTEXT("TakeTheWayHome", "Take the way home").ToString() : LOCTEXT("TakeTheWayToTheAbyss", "Take the way back to the Abyss").ToString();
		break;
	default:
		Line = FText::Format(LOCTEXT("GoalDefeat", "Goal: defeat {0}"), Goal->GetTargetName()).ToString();
		break;
	}
	const FString Head = Goal->IsFinale() ? FString(LOCTEXT("HeartHead", "HEART OF THE RIFT").ToString()) : Goal->IsCulmination() ? FString(LOCTEXT("Culmination", "CULMINATION").ToString()) : FText::Format(LOCTEXT("DimensionOf", "DIMENSION {0} OF {1}"), Goal->GetDepth(), URunSubsystem_AF::DimensionsPerAttempt).ToString();
	const APawn* Pawn = GetOwningPawn();
	const APlayerState_AF* Player = Pawn ? Pawn->GetPlayerState<APlayerState_AF>() : nullptr;
	const FWallet_AF Wallet = Player ? Player->GetWallet() : FWallet_AF();
	const FString Money = FText::Format(LOCTEXT("WalletLine", "Echoes {0}  Memories {1}  Sparks {2}"), HudText_AF::Num(Wallet.Echoes), HudText_AF::Num(Wallet.Memories), HudText_AF::Num(Wallet.Sparks)).ToString();

	// Portals with meaning (2026-11-08): one line says what the portal of this dimension changes; an Unstable one names its rule.
	FString Effect = AbyssGenerator_AF::GetTypeEffect(Goal->GetPortalType()).ToString();
	for (const EAreaRule_AF Rule : Rules_AF::All())
	{
		if (Goal->GetDimensionRules() & Rules_AF::Bit(Rule))
		{
			Effect = FText::Format(LOCTEXT("RuleLine", "RULE: {0}"), Rules_AF::GetName(Rule)).ToString();
		}
	}
	const float EffectRows = Effect.IsEmpty() ? 0.0f : 1.0f;

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float Width = Snap(FMath::Max(FMath::Max3(MeasurePixelText(Line, TextScale), MeasurePixelText(Head, TextScale), MeasurePixelText(Money, TextScale)), MeasurePixelText(Effect, TextScale)) + 8.0f * U);
	const float X = Snap(Canvas->ClipX - Width - 6.0f * U);
	// Beside the compass (160 units wide, in the middle), or under it on a narrow screen.
	const float CompassRight = (Canvas->ClipX + 160.0f * U) * 0.5f;
	const float Y = X > CompassRight + 2.0f * U ? 4.0f * U : Snap(20.0f * U);
	const float PanelHeight = Snap(LineHeight * (4.0f + EffectRows) + 8.0f * U);
	DrawFrame(X, Y, Width, PanelHeight, HUDStyle_AF::PanelBorder, HUDStyle_AF::PanelFill);
	DrawPixelText(Head, X + 4.0f * U, Y + 2.0f * U, HUDStyle_AF::Gold, TextScale);
	DrawPixelText(Line, X + 4.0f * U, Y + 3.0f * U + LineHeight, HUDStyle_AF::Text, TextScale);
	DrawPixelText(Money, X + 4.0f * U, Y + 4.0f * U + LineHeight * 2.0f, HUDStyle_AF::Soul, TextScale);
	if (!Effect.IsEmpty())
	{
		const bool bHarsh = Goal->GetPortalType() == EPortalType_AF::Elite || Goal->GetPortalType() == EPortalType_AF::Cursed || Goal->GetDimensionRules() != 0;
		DrawPixelText(Effect, X + 4.0f * U, Y + 4.0f * U + LineHeight * 3.0f, bHarsh ? HUDStyle_AF::Danger : HUDStyle_AF::Gold, TextScale);
	}

	// Tempo reads as clarity, Instability as damage (GDD 9.9): two bars; the rest is under Alt.
	const float ScaleY = Y + 5.0f * U + LineHeight * (3.0f + EffectRows);
	const float ScaleWidth = Snap((Width - 11.0f * U) * 0.5f);
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	const ETempoLevel_AF TempoLevel = Route_AF::GetTempoLevel(Goal->GetTempo());
	const EInstabilityLevel_AF Level = Route_AF::GetInstabilityLevel(Goal->GetInstability());
	DrawRouteScale(TEXT("Tempo"), X + 4.0f * U, ScaleY, ScaleWidth, Goal->GetTempo() / (float)RouteData->MaxTempo, HUDStyle_AF::Soul,
		FText::Format(LOCTEXT("TempoTitle", "Tempo: {0}"), Route_AF::GetTempoName(TempoLevel)).ToString(), FText::Format(LOCTEXT("ScaleOf", "{0} of {1}"), Goal->GetTempo(), RouteData->MaxTempo).ToString(),
		Route_AF::GetTempoEffect(TempoLevel).ToString());
	DrawRouteScale(TEXT("Instability"), X + 7.0f * U + ScaleWidth, ScaleY, ScaleWidth, Goal->GetInstability() / RouteData->MaxInstability, HUDStyle_AF::Danger,
		FText::Format(LOCTEXT("InstabilityTitle", "Instability: {0}"), Route_AF::GetInstabilityName(Level)).ToString(), FText::Format(LOCTEXT("ScaleOf", "{0} of {1}"), FMath::FloorToInt(Goal->GetInstability()), FMath::RoundToInt(RouteData->MaxInstability)).ToString(),
		Route_AF::GetInstabilityEffect(Level).ToString());

	if (const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(Pawn))
	{
		DrawArtifactRow(Hero, Y + PanelHeight + 3.0f * U);
	}
}

void AHUD_AF::DrawRouteScale(const TCHAR* Icon, float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Title, const FString& Subtitle, const FString& Body)
{
	const float U = Unit;
	const float IconSize = 16.0f * TextScale;
	DrawIcon(Icon, X, Y, IconSize, Color);
	DrawShardBar(X + IconSize + 2.0f * U, Y + IconSize * 0.25f, Width - IconSize - 2.0f * U, IconSize * 0.5f, FMath::Clamp(Fraction, 0.0f, 1.0f), Color, 0.0f);

	StatusTileRects.Add(FBox2D(FVector2D(X, Y), FVector2D(X + Width, Y + IconSize)));
	if (IsCursorOver(X, Y, Width, IconSize))
	{
		PendingTooltip.bValid = true;
		PendingTooltip.Title = Title;
		PendingTooltip.TitleColor = Color;
		PendingTooltip.Subtitle = Subtitle;
		PendingTooltip.Body = Body;
		PendingTooltip.Anchor = FVector2D(X, Y);
	}
}

void AHUD_AF::DrawArtifactRow(const AHeroCharacter_AF* Hero, float Top)
{
	const APlayerState_AF* Player = Hero->GetPlayerState<APlayerState_AF>();
	if (!Player)
	{
		return;
	}
	const float U = Unit;
	const float IconSize = 16.0f * TextScale;
	const float Tile = Snap(IconSize + 4.0f * U);
	float X = Snap(Canvas->ClipX - Tile - 6.0f * U);
	for (const EArtifact_AF Artifact : Player->GetArtifacts())
	{
		const FArtifactInfo_AF& Info = Artifacts_AF::GetInfo(Artifact);
		const FLinearColor Color = Artifacts_AF::GetRarityColor(Info.Rarity);
		DrawFrame(X, Top, Tile, Tile, Color, HUDStyle_AF::PanelFill);
		DrawIcon(TEXT("Artifact"), X + 2.0f * U, Top + 2.0f * U, IconSize, Color);

		// The cursor on the tile: name, rarity, family, what it does.
		StatusTileRects.Add(FBox2D(FVector2D(X, Top), FVector2D(X + Tile, Top + Tile)));
		if (IsCursorOver(X, Top, Tile, Tile))
		{
			PendingTooltip.bValid = true;
			PendingTooltip.Title = Info.Name.ToString();
			PendingTooltip.TitleColor = Color;
			PendingTooltip.Subtitle = FString::Printf(TEXT("%s - %s"), *Artifacts_AF::GetRarityName(Info.Rarity).ToString(), *Info.Family.ToString());
			PendingTooltip.Body = Info.Effect.ToString();
			PendingTooltip.Anchor = FVector2D(X, Top);
		}
		X -= Tile + 3.0f * U;
	}
}

void AHUD_AF::DrawTreeCard(const AHeroCharacter_AF* Hero)
{
	const AObelisk_AF* Obelisk = nullptr;
	for (TActorIterator<AObelisk_AF> It(GetWorld()); It; ++It)
	{
		Obelisk = *It;
	}
	const FTreeNode_AF* Node = Obelisk ? Obelisk->GetFocus() : nullptr;
	const URunSubsystem_AF* Run = URunSubsystem_AF::Get(this);
	// What the keys do at the Tree (owner, 2026-11-12: the tree is looked at through its own camera).
	if (Obelisk && (Obelisk->IsViewing() || (Obelisk->IsNear() && !Node)))
	{
		const bool bPad = UsesGamepadPrompts();
		const FText Hint = !Obelisk->IsViewing()
			? FText::Format(LOCTEXT("TreeEnter", "{0}: look at the Return Tree"), InteractKeyText(Hero))
			: bPad ? FText::Format(LOCTEXT("TreeViewPad", "LB RB: another hero   D-pad down / up: the whole tree / closer   hold {0} on a crystal: return it   {0} away from them: leave"), InteractKeyText(Hero))
			: FText::Format(LOCTEXT("TreeViewKeys", "A D: another hero   S / W: the whole tree / closer   hold {0} on a crystal: return it   {0} away from them: leave"), InteractKeyText(Hero));
		float HintY = Canvas->ClipY * 0.8f;
		for (const FString& Line : WrapPixelText(Hint.ToString(), Canvas->ClipX * 0.7f, TextScale))
		{
			DrawPixelText(Line, Canvas->ClipX * 0.5f, HintY, HUDStyle_AF::Soul, TextScale, ETextAlign::Center);
			HintY += 18.0f * TextScale;
		}
	}
	if (!Node || !Run)
	{
		return;
	}

	const ETreeNodeState_AF State = Run->GetNodeState(*Node);
	const FWallet_AF Price = ReturnTree_AF::GetPrice(Node->Tier);
	const FWallet_AF Bank = Run->GetBanked(GetOwningPlayerController() ? GetOwningPlayerController()->PlayerState : nullptr);
	const auto Money = [](const FWallet_AF& Wallet)
	{
		FString Text = FText::Format(LOCTEXT("MoneyEchoes", "{0} Echoes"), HudText_AF::Num(Wallet.Echoes)).ToString();
		Text += Wallet.Memories > 0 ? FText::Format(LOCTEXT("MoneyMemories", ", {0} Memories"), HudText_AF::Num(Wallet.Memories)).ToString() : FString();
		Text += Wallet.Sparks > 0 ? FText::Format(LOCTEXT("MoneySparks", ", {0} Sparks"), HudText_AF::Num(Wallet.Sparks)).ToString() : FString();
		return Text;
	};

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const FLinearColor Color = State == ETreeNodeState_AF::Owned ? HUDStyle_AF::Gold : State == ETreeNodeState_AF::Available ? HUDStyle_AF::Soul : HUDStyle_AF::Dim;
	TArray<TPair<FString, FLinearColor>> Lines;
	Lines.Emplace(FText::Format(LOCTEXT("TreeNodeLine", "{0} - {1}, {2}"), Node->HeroName, ReturnTree_AF::GetBranchName(Node->Branch), ReturnTree_AF::GetTierName(Node->Tier)).ToString(), Color);
	for (const FString& Line : WrapPixelText(Node->Effect.ToString(), 230.0f * U, TextScale))
	{
		Lines.Emplace(Line, HUDStyle_AF::Text);
	}
	switch (State)
	{
	case ETreeNodeState_AF::Owned:
		Lines.Emplace(LOCTEXT("Returned", "Returned").ToString(), HUDStyle_AF::Gold);
		break;
	case ETreeNodeState_AF::NotBuilt:
		Lines.Emplace(LOCTEXT("NotInTheGameYet", "Not in the game yet").ToString(), HUDStyle_AF::Dim);
		break;
	case ETreeNodeState_AF::Locked:
	{
		const FTreeNode_AF* Need = ReturnTree_AF::Find(Node->FirstNeed);
		Lines.Emplace(FText::Format(LOCTEXT("TreeNeeds", "Needs: {0}"), Need ? Need->Name : FText::FromString(Node->FirstNeed)).ToString(), HUDStyle_AF::Danger);
		break;
	}
	default:
		Lines.Emplace(FText::Format(LOCTEXT("TreePrice", "Price: {0}"), FText::FromString(Money(Price))).ToString(), State == ETreeNodeState_AF::TooDear ? HUDStyle_AF::Danger : HUDStyle_AF::Text);
		Lines.Emplace(State == ETreeNodeState_AF::TooDear ? LOCTEXT("NotEnoughInTheBank", "Not enough in the bank").ToString() : FText::Format(LOCTEXT("HoldKeyToReturnIt", "Hold {0} to return it"), InteractKeyText(Hero)).ToString(), State == ETreeNodeState_AF::TooDear ? HUDStyle_AF::Dim : HUDStyle_AF::Gold);
		break;
	}
	Lines.Emplace(FText::Format(LOCTEXT("TreeBank", "Bank: {0}"), FText::FromString(Money(Bank))).ToString(), HUDStyle_AF::Soul);

	const FString Title = Node->Name.ToString();
	float Width = MeasurePixelText(Title, TextScale) + 8.0f * U;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		Width = FMath::Max(Width, MeasurePixelText(Line.Key, TextScale) + 8.0f * U);
	}
	Width = Snap(Width);
	const bool bCharging = Obelisk->GetCharge() > 0.0f;
	const float X = Snap((Canvas->ClipX - Width) * 0.5f);
	const float Y = Snap(Canvas->ClipY * 0.52f);
	DrawFrame(X, Y, Width, Snap(LineHeight * (Lines.Num() + 1) + 8.0f * U + (bCharging ? 6.0f * U : 0.0f)), Color, HUDStyle_AF::PanelFill);
	DrawPixelText(Title, X + 4.0f * U, Y + 3.0f * U, Color, TextScale);
	float LineY = Y + 4.0f * U + LineHeight;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		DrawPixelText(Line.Key, X + 4.0f * U, LineY, Line.Value, TextScale);
		LineY += LineHeight;
	}
	if (bCharging)
	{
		DrawShardBar(X + 4.0f * U, LineY + 1.0f * U, Width - 8.0f * U, 4.0f * U, Obelisk->GetCharge(), HUDStyle_AF::Soul, 0.0f);
	}
}

void AHUD_AF::DrawOfferCard(const AHeroCharacter_AF* Hero)
{
	const APlayerState_AF* Player = Hero->GetPlayerState<APlayerState_AF>();
	const ARewardShard_AF* Nearest = nullptr;
	float NearestDistance = TNumericLimits<float>::Max();
	for (TActorIterator<ARewardShard_AF> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Hero->GetActorLocation());
		if (Distance <= It->GetUseRadius() && Distance < NearestDistance && !It->IsTakenBy(Player))
		{
			Nearest = *It;
			NearestDistance = Distance;
		}
	}
	if (!Nearest || !Player)
	{
		return;
	}

	const FOffer_AF& Offer = Nearest->GetOffer();
	const bool bArtifact = Offer.Kind == EOfferKind_AF::Artifact;
	const FArtifactInfo_AF& Info = Artifacts_AF::GetInfo(Offer.Artifact);
	const FLinearColor Color = bArtifact ? Artifacts_AF::GetRarityColor(Info.Rarity) : HUDStyle_AF::Gold;
	const bool bCanPay = Player->GetWallet().Echoes >= Offer.Echoes && Player->GetWallet().Memories >= Offer.Memories;

	TArray<TPair<FString, FLinearColor>> Lines;
	if (bArtifact)
	{
		Lines.Emplace(FString::Printf(TEXT("%s - %s"), *Artifacts_AF::GetRarityName(Info.Rarity).ToString(), *Info.Family.ToString()), Color);
	}
	Lines.Emplace(Nearest->GetOfferText().ToString(), HUDStyle_AF::Text);
	if (Offer.bFreeChoice)
	{
		Lines.Emplace(FText::Format(LOCTEXT("HoldKeyToTakeOnlyOneOfThese", "Hold {0} to take: only one of these"), InteractKeyText(Hero)).ToString(), HUDStyle_AF::Gold);
	}
	else if (Offer.Kind == EOfferKind_AF::Artifact && Offer.Echoes == 0 && Offer.Memories == 0)
	{
		// The gift of a raised obelisk (Event portal): free, one for each player.
		Lines.Emplace(FText::Format(LOCTEXT("HoldKeyToTakeTheGift", "A gift: hold {0} to take"), InteractKeyText(Hero)).ToString(), HUDStyle_AF::Gold);
	}
	else
	{
		const FString Price = Offer.Memories > 0 ? FText::Format(LOCTEXT("OfferPriceMemories", "Price: {0} Echoes, {1} Memories"), HudText_AF::Num(Offer.Echoes), HudText_AF::Num(Offer.Memories)).ToString()
			: FText::Format(LOCTEXT("OfferPrice", "Price: {0} Echoes"), HudText_AF::Num(Offer.Echoes)).ToString();
		Lines.Emplace(Price, bCanPay ? HUDStyle_AF::Text : HUDStyle_AF::Danger);
		Lines.Emplace(bCanPay ? FText::Format(LOCTEXT("HoldKeyToBuy", "Hold {0} to buy"), InteractKeyText(Hero)).ToString() : LOCTEXT("NotEnoughCurrency", "Not enough currency").ToString(), bCanPay ? HUDStyle_AF::Gold : HUDStyle_AF::Dim);
	}

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const FString Title = Nearest->GetOfferName().ToString();
	float Width = MeasurePixelText(Title, TextScale) + 8.0f * U;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		Width = FMath::Max(Width, MeasurePixelText(Line.Key, TextScale) + 8.0f * U);
	}
	Width = Snap(Width);
	const float X = Snap((Canvas->ClipX - Width) * 0.5f);
	const float Y = Snap(Canvas->ClipY * 0.56f);
	DrawFrame(X, Y, Width, Snap(LineHeight * (Lines.Num() + 1) + 8.0f * U), Color, HUDStyle_AF::PanelFill);
	DrawPixelText(Title, X + 4.0f * U, Y + 3.0f * U, Color, TextScale);
	float LineY = Y + 4.0f * U + LineHeight;
	for (const TPair<FString, FLinearColor>& Line : Lines)
	{
		DrawPixelText(Line.Key, X + 4.0f * U, LineY, Line.Value, TextScale);
		LineY += LineHeight;
	}
}

void AHUD_AF::DrawCrosshair(const AHeroCharacter_AF* Hero)
{
	const float U = FMath::Max(1, Unit / 2);
	const float CenterX = FMath::FloorToFloat(Canvas->ClipX * 0.5f);
	const float CenterY = FMath::FloorToFloat(Canvas->ClipY * 0.5f);
	const FLinearColor ReticleColor(1.0f, 1.0f, 1.0f, 0.75f);
	const FLinearColor Shadow(0.0f, 0.0f, 0.0f, 0.5f);

	if (!Hero->UsesAimReticle())
	{
		// Melee heroes: a small dot.
		DrawRect(Shadow, CenterX - U, CenterY - U, 3.0f * U, 3.0f * U);
		DrawRect(ReticleColor, CenterX - U, CenterY - U, 2.0f * U, 2.0f * U);
	}
	else
	{
		// Ranged heroes: four ticks that close in while aiming.
		const float Gap = (Hero->HasGameplayTag(GameplayTags_AF::StateAiming) ? 3.0f : 6.0f) * U * 2.0f;
		const float Length = 5.0f * U;
		const float Thickness = U;
		DrawRect(ReticleColor, CenterX, CenterY - Gap - Length, Thickness, Length);
		DrawRect(ReticleColor, CenterX, CenterY + Gap, Thickness, Length);
		DrawRect(ReticleColor, CenterX - Gap - Length, CenterY, Length, Thickness);
		DrawRect(ReticleColor, CenterX + Gap, CenterY, Length, Thickness);
		DrawRect(ReticleColor, CenterX, CenterY, Thickness, Thickness);

		// Draw meter under the crosshair while a charged shot is held.
		const UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem();
		const FGameplayAbilitySpec* HeavySpec = AbilitySystem ? AbilitySystem->FindAbilitySpecByInputTag(GameplayTags_AF::InputTagAttackHeavy) : nullptr;
		const UAbilityChargedShot_AF* ChargedShot = HeavySpec ? Cast<UAbilityChargedShot_AF>(HeavySpec->GetPrimaryInstance()) : nullptr;
		if (ChargedShot && ChargedShot->IsActive())
		{
			const float Charge = ChargedShot->GetChargeFraction();
			const bool bFull = Charge >= 1.0f;
			const bool bFocused = bFull && ChargedShot->GetFocusedResourceCost() > 0.0f && Hero->GetResource() >= ChargedShot->GetFocusedResourceCost();
			const FLinearColor MeterColor = bFocused ? Hero->GetResourceColor() : (bFull ? HUDStyle_AF::Posture : HUDStyle_AF::Text);
			DrawPixelBar(CenterX - 20.0f * Unit, CenterY + 12.0f * Unit, 40.0f * Unit, 2.0f * Unit, Charge, MeterColor);
			if (bFocused)
			{
				DrawPixelText(LOCTEXT("Focused", "FOCUSED").ToString(), CenterX, CenterY + 17.0f * Unit, MeterColor, TextScale, ETextAlign::Center);
			}
		}
	}

	// Hit marker: a short X at the crosshair; bigger and colored for weak points.
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	const float SinceHit = PlayerController ? GetWorld()->GetTimeSeconds() - PlayerController->GetLastHitTime() : 1000.0f;
	if (SinceHit >= 0.0f && SinceHit < HitMarkerDuration)
	{
		const bool bWeakPoint = PlayerController->WasLastHitWeakPoint();
		const FLinearColor MarkerColor = bWeakPoint ? HUDStyle_AF::Mark : FLinearColor(1.0f, 1.0f, 1.0f, 0.9f);
		const int32 Inner = bWeakPoint ? 4 : 3;
		const int32 Outer = bWeakPoint ? 9 : 7;
		for (int32 Step = Inner; Step <= Outer; ++Step)
		{
			for (const FVector2D Corner : { FVector2D(1.0f, 1.0f), FVector2D(-1.0f, 1.0f), FVector2D(1.0f, -1.0f), FVector2D(-1.0f, -1.0f) })
			{
				DrawRect(MarkerColor, CenterX + Corner.X * Step * U, CenterY + Corner.Y * Step * U, U * (bWeakPoint ? 2.0f : 1.0f), U * (bWeakPoint ? 2.0f : 1.0f));
			}
		}
		if (bWeakPoint)
		{
			DrawPixelText(LOCTEXT("WeakPoint", "WEAK POINT").ToString(), CenterX, CenterY - 22.0f * Unit / 2.0f - 14.0f * TextScale, MarkerColor, TextScale, ETextAlign::Center);
		}
	}
}

void AHUD_AF::DrawScreenEdges(const AHeroCharacter_AF* Hero)
{
	const float Now = GetWorld()->GetTimeSeconds();
	const float HealthFraction = Hero->GetHealth() / FMath::Max(Hero->GetMaxHealth(), 1.0f);

	FLinearColor Color;
	if (Hero->IsInSoulForm())
	{
		Color = FLinearColor(0.2f, 0.75f, 0.8f, 0.14f + 0.04f * FMath::Sin(Now * 2.5f));
	}
	else if (HealthFraction < 0.25f && Hero->IsAlive())
	{
		// Danger: a red pulse on the edges only, the center stays clear for telegraphs (GDD 21.3).
		Color = FLinearColor(0.7f, 0.02f, 0.02f, 0.16f + 0.12f * (0.5f + 0.5f * FMath::Sin(Now * 9.0f)));
	}
	else if (Hero->HasGameplayTag(GameplayTags_AF::StateJolted))
	{
		// A Shock jolt: a short blue-white flash, so the blocked input reads as the effect, not as lag.
		Color = FLinearColor(0.45f, 0.8f, 1.0f, 0.24f);
	}
	else if (Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Shock) >= 3)
	{
		// Shock III: a blue-yellow crackle on the edges (design table: blue-yellow flash, UI crackle).
		const bool bYellow = FMath::Fmod(Now * 7.0f, 2.0f) < 1.0f;
		Color = bYellow ? FLinearColor(0.9f, 0.8f, 0.2f, 0.12f) : FLinearColor(0.3f, 0.6f, 1.0f, 0.12f);
	}
	else if (Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion) >= 1)
	{
		// Distortion: mirage-violet edges that stutter (design table: glitch, positional error), stronger by tier.
		const int32 Tier = Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Distortion);
		const bool bGlitch = FMath::Fmod(Now * 5.0f, 1.0f) < 0.25f;
		Color = FLinearColor(0.55f, 0.3f, 0.95f, (bGlitch ? 0.2f : 0.08f) + 0.03f * Tier);
		DrawDistortionSlices(Tier);
	}
	else if (Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Burning) >= 3)
	{
		// Burning III: heat at the screen edges (design table, UI visual).
		Color = FLinearColor(0.9f, 0.3f, 0.02f, 0.12f + 0.08f * (0.5f + 0.5f * FMath::Sin(Now * 7.0f)));
	}
	else if (Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Poison) >= 3)
	{
		// Poison III: the edges turn green and "breathe".
		Color = FLinearColor(0.15f, 0.7f, 0.1f, 0.1f + 0.08f * (0.5f + 0.5f * FMath::Sin(Now * 1.8f)));
	}
	else if (Hero->GetStatusEffects() && Hero->GetStatusEffects()->GetEffectTier(EStatusEffect_AF::Bleeding) >= 3)
	{
		// Bleeding III: dark red edges that beat only while the hero is active (design table: the screen darkens).
		const bool bActive = Hero->GetStatusEffects()->IsActiveForBleeding();
		Color = FLinearColor(0.35f, 0.0f, 0.02f, bActive ? 0.16f + 0.1f * (0.5f + 0.5f * FMath::Sin(Now * 6.0f)) : 0.1f);
	}
	else if (HealthFraction < 0.5f && Hero->IsAlive())
	{
		Color = FLinearColor(0.0f, 0.0f, 0.0f, 0.22f);
	}
	else
	{
		return;
	}

	// Stepped (pixel) gradient: four bands getting fainter toward the center.
	const float Band = 4.0f * Unit;
	for (int32 Step = 0; Step < 4; ++Step)
	{
		const FLinearColor StepColor = HUDStyle_AF::Faded(Color, 1.0f - Step * 0.25f);
		const float Offset = Step * Band;
		DrawRect(StepColor, 0.0f, Offset, Canvas->ClipX, Band);
		DrawRect(StepColor, 0.0f, Canvas->ClipY - Offset - Band, Canvas->ClipX, Band);
		DrawRect(StepColor, Offset, (Step + 1) * Band, Band, Canvas->ClipY - 2.0f * (Step + 1) * Band);
		DrawRect(StepColor, Canvas->ClipX - Offset - Band, (Step + 1) * Band, Band, Canvas->ClipY - 2.0f * (Step + 1) * Band);
	}
}

void AHUD_AF::DrawDistortionSlices(int32 Tier)
{
	// Fractures of perception: thin horizontal slices near the screen edges, shifted sideways, jumping a few times a
	// second (more slices per tier). They stay out of the middle of the screen, so telegraphs remain readable.
	const int32 Step = FMath::FloorToInt(GetWorld()->GetTimeSeconds() * 6.0f);
	const int32 Slices = 2 + Tier * 2;
	for (int32 Index = 0; Index < Slices; ++Index)
	{
		const uint32 Hash = static_cast<uint32>((Step * 7919 + Index * 104729) * 2654435761u);
		const float Y = Snap((Hash % 1000) / 1000.0f * Canvas->ClipY);
		const float Width = Canvas->ClipX * (0.08f + (Hash >> 10) % 100 / 100.0f * 0.12f);
		const bool bLeft = (Hash >> 20) % 2 == 0;
		const float Shift = ((Hash >> 12) % 9) * Unit;
		const float X = bLeft ? Shift : Canvas->ClipX - Width - Shift;
		DrawRect(FLinearColor(0.62f, 0.4f, 1.0f, 0.18f), X, Y, Width, 2.0f * Unit);
		DrawRect(FLinearColor(0.3f, 0.95f, 1.0f, 0.12f), X + 3.0f * Unit, Y + 2.0f * Unit, Width, Unit);
	}
}

void AHUD_AF::DrawCenterMessage(const FBox2D& PortalCard)
{
	const APlayerController_AF* PlayerController = Cast<APlayerController_AF>(GetOwningPlayerController());
	if (!PlayerController || !GetWorld() || GetWorld()->GetTimeSeconds() > PlayerController->GetCenterMessageEndTime())
	{
		return;
	}

	const FString Message = PlayerController->GetCenterMessage().ToString();
	const int32 Scale = FMath::Max(1, Unit - 1);
	const float X = Canvas->ClipX * 0.5f;
	float Y = Canvas->ClipY * 0.38f;
	if (PortalCard.bIsValid)
	{
		// Include the outline so every row of the portal card stays clear.
		float Width = MeasurePixelText(Message, Scale);
		float Above = (HUDStyle_AF::CapTop + 1.0f) * Scale;
		float Below = (HUDStyle_AF::CellHeight - HUDStyle_AF::CapTop + 2.0f) * Scale;
		if (!FontTexture || Glyphs.IsEmpty())
		{
			GetTextSize(Message, Width, Below, GEngine->GetSmallFont(), Scale);
			Above = 0.0f;
		}
		const float HalfWidth = Width * 0.5f + Scale;
		const FBox2D MessageBounds(FVector2D(X - HalfWidth, Y - Above), FVector2D(X + HalfWidth, Y + Below));
		if (PortalCard.Intersect(MessageBounds))
		{
			const float Gap = 2.0f * Unit;
			const float UnderCard = PortalCard.Max.Y + Gap + Above;
			Y = UnderCard + Below <= Canvas->ClipY ? UnderCard : PortalCard.Min.Y - Gap - Below;
		}
	}

	// Fades out during its last half second.
	DrawOpacity = FMath::Clamp((PlayerController->GetCenterMessageEndTime() - GetWorld()->GetTimeSeconds()) / 0.5f, 0.0f, 1.0f);
	DrawPixelText(Message, X, Y, HUDStyle_AF::Text, Scale, ETextAlign::Center);
	DrawOpacity = 1.0f;
}

void AHUD_AF::DrawControlsHint(const AHeroCharacter_AF* Hero)
{
	const float Now = GetWorld() ? GetWorld()->GetTimeSeconds() : 0.0f;
	if (HintHero.Get() != Hero)
	{
		// A new hero (first spawn or a switch): show its controls again.
		HintHero = Hero;
		HintStartTime = Now;
	}

	const float Shown = Now - HintStartTime;
	if (Shown > ControlsHintDuration)
	{
		return;
	}
	DrawOpacity = FMath::Clamp((ControlsHintDuration - Shown) / 1.5f, 0.0f, 1.0f);

	// Only what is new with this hero: its skills and Awakening (Q, X, C, Z); every other key is in the F2 reference.
	// Split every "Key|Action" row and measure the key column.
	TArray<TPair<FString, FString>> Rows;
	float KeyColumn = 0.0f;
	float ActionColumn = 0.0f;
	TArray<FString> Lines;
	for (const FString& Line : Hero->GetControlsHint())
	{
		// (The hero's own lines for its skills.)
		if (Line.StartsWith(TEXT("Q|")) || Line.StartsWith(TEXT("X|")) || Line.StartsWith(TEXT("C|")) || Line.StartsWith(TEXT("Z|")))
		{
			Lines.Add(Line);
		}
	}
	Lines.Add(LOCTEXT("F2AllControls", "F2|All controls").ToString());
	Lines.Add(LOCTEXT("AltCursorPointAtAnIconToReadIt", "Alt|Cursor: point at an icon to read it").ToString());
	for (const FString& Line : Lines)
	{
		FString Key;
		FString Action;
		if (!Line.Split(TEXT("|"), &Key, &Action))
		{
			Action = Line;
		}
		Key = PromptKeys(Hero, Key);
		if (Key.IsEmpty())
		{
			continue;
		}
		KeyColumn = FMath::Max(KeyColumn, DrawKeyGlyph(Key, 0.0f, 0.0f, HUDStyle_AF::Text, false));
		ActionColumn = FMath::Max(ActionColumn, MeasurePixelText(Action, TextScale));
		Rows.Emplace(Key, Action);
	}

	const float U = Unit;
	const float LineHeight = 18.0f * TextScale;
	const float RowHeight = Snap(LineHeight + 3.0f * U + U - 1.0f);
	const float KeyWidth = Snap(KeyColumn + 6.0f * U + U - 1.0f);
	const float Width = Snap(KeyWidth + ActionColumn + 14.0f * U + U - 1.0f);
	const float Height = Snap(RowHeight * Rows.Num() + 8.0f * U + LineHeight);
	// Below the compass and the "F1 / F2" reminder line, never over them.
	const float X = 6.0f * U;
	const float Y = Snap(26.0f * U + 2.0f * LineHeight);

	DrawFrame(X, Y, Width, Height, HUDStyle_AF::PanelBorder, FLinearColor(0.035f, 0.03f, 0.05f, 0.6f));
	DrawPixelText(Hero->GetDisplayName().ToUpper().ToString(), X + 4.0f * U, Y + 4.0f * U, HUDStyle_AF::Gold, TextScale);

	float RowY = Y + 5.0f * U + LineHeight;
	for (const TPair<FString, FString>& Row : Rows)
	{
		if (!Row.Key.IsEmpty())
		{
			// Key cap: small frame with the key name (a gamepad button draws its own shape).
			if (!UsesGamepadPrompts())
			{
				DrawFrame(X + 4.0f * U, RowY, KeyWidth, RowHeight - U, HUDStyle_AF::Shaded(HUDStyle_AF::SlotBorder, 0.8f), FLinearColor(0.1f, 0.09f, 0.13f, 0.95f));
			}
			DrawKeyGlyph(Row.Key, X + 4.0f * U + KeyWidth * 0.5f, RowY + Snap((RowHeight - U - 14.0f * TextScale) * 0.5f), HUDStyle_AF::Text);
		}
		DrawPixelText(Row.Value, X + 4.0f * U + KeyWidth + 4.0f * U, RowY + Snap((RowHeight - U - 14.0f * TextScale) * 0.5f), HUDStyle_AF::Dim, TextScale);
		RowY += RowHeight;
	}
	DrawOpacity = 1.0f;
}

#undef LOCTEXT_NAMESPACE
