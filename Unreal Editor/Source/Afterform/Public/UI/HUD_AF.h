#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "GameplayTagContainer.h"
#include "HUD_AF.generated.h"

class ACharacterBase_AF;
class AHeroCharacter_AF;
class UTexture2D;

/** Where one letter of the pixel font sits in the font atlas. */
struct FPixelGlyph_AF
{
	/** Left edge of the letter in the atlas, in texels. */
	int32 AtlasX = 0;

	/** Top edge of the letter cell in the atlas, in texels. */
	int32 AtlasY = 0;

	/** Width of the lit part of the letter, in texels. */
	int32 Width = 0;
};

/** A tooltip waiting to be drawn on top of everything this frame (the cursor points at an icon or a slot). */
struct FHudTooltip_AF
{
	/** Title line and its color. */
	FString Title;
	FLinearColor TitleColor = FLinearColor::White;

	/** A dim second line (kind, tier, time left, key...). */
	FString Subtitle;

	/** What it does (wrapped). */
	FString Body;

	/** The top-left corner of the thing pointed at: the tooltip opens above it. */
	FVector2D Anchor = FVector2D::ZeroVector;

	/** False when nothing is pointed at. */
	bool bValid = false;
};

/** What the HUD remembers about one enemy for its plate: health seen, when it was last hurt, how visible the plate is. */
struct FPlateMemory_AF
{
	/** Health seen last frame (to notice hits). */
	float LastHealth = -1.0f;

	/** Health shown by the pale "recent loss" part of the bar. */
	float GhostHealth = -1.0f;

	/** World time of the last health loss. */
	float LastHurtTime = -100.0f;

	/** Plate opacity, eased toward 1 (shown) or 0 (hidden) so plates never blink. */
	float Fade = 0.0f;
};

/**
 * Pixel-art HUD (GDD 21) drawn with the Canvas on a pixel grid: every element is a whole number of "UI pixels"
 * (Unit screen pixels each, picked from the screen height), so the art stays sharp at any resolution.
 * Text uses the bitmap font GLYPH:STATE Micro with the game's Russian letters, icons come from /Game/Afterform/UI/Icons (both made by Utilities/MakeUIArt.py).
 *
 * Layout: compass with ping/ally/shell markers on top, hero block (heart, health, posture, resource, statuses)
 * bottom-left, ability slots and the ultimate seal bottom-center, allies on the left, controls reminder top-left.
 * Soul Form swaps the hero block for its own ritual panel (GDD 21.11).
 */
UCLASS()
class AFTERFORM_API AHUD_AF : public AHUD
{
	GENERATED_BODY()

public:
	virtual void BeginPlay() override;
	virtual void DrawHUD() override;

	/** Screen rectangles of the status tiles drawn last frame (tests, tooltips). */
	const TArray<FBox2D>& GetStatusTileRects() const { return StatusTileRects; }

	/** How many enemy plates are clearly visible now (tests: a crowd must not fill the screen). */
	int32 CountVisiblePlates() const;

	/** The tooltip drawn last frame (tests). */
	const FHudTooltip_AF& GetLastTooltip() const { return LastTooltip; }

	/** Width in screen pixels of a text drawn with DrawPixelText (Scale = font pixel size). */
	float MeasurePixelText(const FString& Text, int32 Scale) const;

protected:
	/** Horizontal alignment of pixel text. */
	enum class ETextAlign : uint8
	{
		Left,
		Center,
		Right
	};

	/** Loads the font atlas and the icons, and builds the glyph table. */
	void LoadArt();

	/** Picks Unit and TextScale from the screen size. */
	void UpdateScale();

	/** Compass strip on top with pings, allies and shells (GDD 21.7, 21.8). */
	void DrawCompass(const AHeroCharacter_AF* Hero);

	/** Lines of a description with marked words (<k> key term, <d> damage, <p> protection, <c> control, <n> number) in their colors. */
	void DrawRichLines(const TArray<FString>& Lines, float X, float Y, float LineHeight, const FLinearColor& Plain);

	/** Small "Build N" in the bottom right corner, so a screenshot or a bug report always tells the build. */
	void DrawBuildLabel();

	/** The menu of the player (main menu, pause, saves, co-op, settings), over everything but the controls reference. */
	void DrawMenu();

	/** Stamina charges under the crosshair (dash and second jump): shown while not full, they fade out once full. */
	void DrawStamina(const AHeroCharacter_AF* Hero);

	/** Real time stamina was last below full (the charges fade out after it). */
	double StaminaShownTime = -100.0;

	/**
	 * The pixel-art Interworld behind the main menu and its pages (Utilities/MakeMenuArt.py): sky, far clouds, the island,
	 * near clouds, scaled by whole pixels to cover the screen; the clouds drift.
	 */
	void DrawMenuBackground();

	/** The four layers of the menu picture, loaded the first time they are drawn. */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UTexture2D>> MenuLayers;

	/** Where the mouse was when the menu was drawn last: a line is picked by hovering only when the mouse really moves. */
	FVector2D LastMenuMouse = FVector2D(-1.0f, -1.0f);

	/**
	 * The menu's text size (one for every line, tab and hint of every page; the page titles and the logo keep theirs): the
	 * largest whole scale up to twice the HUD's at which the settings tabs fit one row (owner, 2026-11-09).
	 */
	int32 GetMenuTextScale(float WindowWidth, float Margin) const;

	/** Top of the menu window as drawn now: it slides to a new page's place instead of jumping (owner, 2026-11-09). */
	float ShownMenuTop = 0.0f;

	/** Height of the menu window as drawn now (see ShownMenuTop). */
	float ShownMenuHeight = 0.0f;

	/** True while the window has a place to slide from (false while the menu is closed). */
	bool bMenuShown = false;

	/** The page drawn last: a new page fades in. */
	int32 ShownMenuPage = -1;

	/** The tab drawn last: a new tab fades its lines in. */
	int32 ShownMenuTab = -1;

	/** Real time the page drawn now first showed. */
	double MenuPageSince = 0.0;

	/** Real time the lines drawn now (page or tab) first showed. */
	double MenuLinesSince = 0.0;

	/** Real time of the last menu frame. */
	double LastMenuFrame = 0.0;

	/**
	 * Bottom-left block of a living hero (GDD 21.3, the owner's sketch of 2026-11-15): the hero's emblem of health in a
	 * round socket, the thin arc of posture over it, the wide arc of health with one number that rides on the edge of
	 * what is left (owner, 2026-11-16), the states along the outer arc; the hero's name and the exact health under the
	 * ends of the arcs.
	 */
	void DrawHeroBlock(const AHeroCharacter_AF* Hero);

	/**
	 * A band of a ring drawn on the grid of the interface. Radii in UI pixels from the middle (screen pixels); angles
	 * in degrees, 0 = straight up, growing clockwise. Paint gets where a pixel lies (Along: 0 at StartAngle, 1 at EndAngle;
	 * Across: 0 at the inner edge, 1 at the outer one) and returns its color; a color without alpha leaves the pixel alone.
	 */
	void DrawArcBand(float CenterX, float CenterY, float InnerRadius, float OuterRadius, float StartAngle, float EndAngle,
		TFunctionRef<FLinearColor(float Along, float Across)> Paint);

	/**
	 * Pixel text laid along a ring (owner, 2026-11-16: the number of health reads along its arc): every letter is turned
	 * to the ring's direction at its own place. Radius in UI pixels from the middle (the middle line of the capitals lies
	 * on it); StartAngle in degrees like DrawArcBand, where the first letter begins; the text runs clockwise.
	 */
	void DrawPixelTextAlongArc(const FString& Text, float CenterX, float CenterY, float Radius, float StartAngle, const FLinearColor& Color, int32 Scale);

	/** How many degrees a text takes on a ring of this radius (UI pixels). */
	float GetArcTextAngle(const FString& Text, float Radius, int32 Scale) const;

	/**
	 * An ability slot in the hero's own look (owner, 2026-11-16): a background of the hero's middle and deep tones in one
	 * of four patterns (a diagonal split, a halo, slanted stripes, rays from a corner), a dark outline and an edge of
	 * EdgeColor. Size in UI pixels.
	 */
	void DrawThemedSlot(float X, float Y, int32 Size, const struct FHudTheme_AF& Theme, int32 Pattern, const FLinearColor& EdgeColor);

	/**
	 * An icon with an outline and a small shadow and no frame (owner, 2026-11-16: state icons have no frames). The outline
	 * is the icon itself drawn in OutlineColor one UI pixel around. False when the icon does not exist.
	 */
	bool DrawIconOutlined(FName Name, float X, float Y, float Size, const FLinearColor& Tint, const FLinearColor& OutlineColor);

	/**
	 * An ability's picture in the hero's colors: its two-tone gray twin (T_Icon_<Name>_Gray) tinted with the hero's light
	 * tone and outlined with the dark one; the colored icon when there is no twin. False when neither exists.
	 */
	bool DrawThemedIcon(FName Name, float X, float Y, float Size, const struct FHudTheme_AF& Theme, const FLinearColor& Tint);

	/** The hero's personal resource as a strip over the ability slots: its name, its pips, its value (GDD 21.4). */
	void DrawResourceBar(const AHeroCharacter_AF* Hero, float X, float Y, float Width, float Height);

	/** Bottom-left block in Soul Form: shell distance, return progress, restrictions (GDD 21.11). */
	void DrawSoulBlock(const AHeroCharacter_AF* Hero);

	/** Active states as icon tiles along an arc around the hero's emblem, from its left side over the top (GDD 21.6). */
	void DrawStatusArc(const AHeroCharacter_AF* Hero, float CenterX, float CenterY, float Radius);

	/** Ability slots and the ultimate seal (GDD 21.5). */
	void DrawAbilityBar(const AHeroCharacter_AF* Hero);

	/** Other players: hero, health, Soul Form, distance (GDD 21.12). */
	void DrawAllies(const AHeroCharacter_AF* Hero);

	/**
	 * The team chat at the right edge (GDD 21.12, the owner's sketch of 2026-11-15): the last lines, each for
	 * ChatLineLife seconds, and the line being typed. Nothing is drawn while nobody writes.
	 */
	void DrawChat();

	/** Seconds a line of the chat stays on the screen after it arrived. */
	UPROPERTY(EditAnywhere, Category = "Afterform|HUD", meta = (ClampMin = "1"))
	float ChatLineLife = 12.0f;

	/** At most this many rows of chat text at once. */
	UPROPERTY(EditAnywhere, Category = "Afterform|HUD", meta = (ClampMin = "1"))
	int32 MaxChatRows = 7;

	/** Ping markers in the world, clamped to the screen edge when off-screen (GDD 21.8). */
	void DrawWorldPings(const AHeroCharacter_AF* Hero);

	/** A portal of the Abyss a player marked: where, in which color, and whose (owner, 2026-11-09). */
	struct FPortalMark_AF
	{
		/** Middle of the portal. */
		FVector Location = FVector::ZeroVector;

		/** Color of the player who marked it for the team, or white for a personal mark. */
		FLinearColor Color = FLinearColor::White;

		/** Who marked it ("mine" for a personal mark). */
		FString Label;
	};

	/** The marked portals the player at this machine sees: personal marks and every team mark. */
	TArray<FPortalMark_AF> GatherPortalMarks() const;

	/** Marked portals in the world: a diamond over the portal with the name and distance, or on the screen edge. */
	void DrawPortalMarks(const AHeroCharacter_AF* Hero);

	/** Boss bar under the compass while a mini-boss or boss is engaged: health with phase marks, phase, anchors. */
	void DrawBossBar(const AHeroCharacter_AF* Hero);

	/** Bars above enemies, pedestal and shell labels. */
	void DrawWorldMarkers(const AHeroCharacter_AF* Hero);

	/** Card of the hero whose pedestal is next to the player (GDD 8.1, 12). */
	void DrawHeroCard(const AHeroCharacter_AF* Hero);

	/** Card of the portal next to the player (GDD 11.3), its charge, and the worlds' names over far portals. Returns the card bounds. */
	FBox2D DrawPortalCard(const AHeroCharacter_AF* Hero);

	/** Panel with the dimension's number and its goal, during a run. */
	void DrawGoalPanel();

	/** Card of the reward or offer next to the player. */
	void DrawOfferCard(const AHeroCharacter_AF* Hero);

	/** Artifacts of this attempt: icon tiles, details under the Alt cursor (GDD 21.6). */
	void DrawArtifactRow(const AHeroCharacter_AF* Hero, float Top);

	/** The card of the Return Tree node the local hero stands at (GDD 18.1). */
	void DrawTreeCard(const AHeroCharacter_AF* Hero);

	/** One scale of the route: an icon and a bar; the words and numbers wait under the cursor (GDD 9.9). */
	void DrawRouteScale(const TCHAR* Icon, float X, float Y, float Width, float Fraction, const FLinearColor& Color, const FString& Title, const FString& Subtitle, const FString& Body);

	/**
	 * Enemy plates (GDD 21.1, 21.27: the fight stays visible even in a crowd): a plate shows only for an enemy that matters
	 * now - the one nearest the crosshair, one hurt in the last few seconds, one winding up an attack, an elite, a marked
	 * one - at most MaxEnemyPlates of them, nearest first. Plates stay on their enemy (never shuffled around) and fade in
	 * and out instead of blinking. The name shows for the enemy at the crosshair and for elites.
	 */
	void DrawEnemyPlates(const AHeroCharacter_AF* Hero);

	/** At most this many enemy plates at once (the one at the crosshair always counts). */
	UPROPERTY(EditAnywhere, Category = "Afterform|HUD", meta = (ClampMin = "1"))
	int32 MaxEnemyPlates = 6;

	/** Seconds a hurt enemy keeps its plate after the last hit. */
	UPROPERTY(EditAnywhere, Category = "Afterform|HUD", meta = (ClampMin = "0"))
	float PlateHurtMemory = 4.0f;

	/**
	 * A slanted "shard" bar (GDD 21: shards and crystals): parallelogram rows leaning right, a dark outline, the fill, a
	 * pale ghost of recent loss and a light top edge. Sizes in screen pixels.
	 */
	void DrawShardBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color, float GhostFraction = 0.0f, bool bStraight = false);

	/**
	 * A row of shards, one per Step points of Max (hero health: 10 per shard). Full shards are lit, the current one partly,
	 * lost ones pale while the ghost drains.
	 */
	void DrawShardRow(float X, float Y, float Width, float Height, float Value, float Max, float Step, const FLinearColor& Color, float Ghost, bool bStraight = false);

	/** Width of the hero block in UI pixels: the emblem of health with its arcs and the ring of states around it. */
	static constexpr float HeroBlockWidth = 132.0f;

	/** The hero's resource as pips in its own shape (GDD 21.2: diamonds of Resolve, arrowheads of Focus). */
	void DrawResourcePips(const AHeroCharacter_AF* Hero, float X, float Y, float Width, float Resource, float MaxResource, const FLinearColor& Color);

	/** Draws the tooltip of this frame, if the cursor points at something (on top of the HUD). */
	void DrawTooltip();

	/** True when the cursor is out (Left Alt) and inside this rectangle (screen pixels). */
	bool IsCursorOver(float X, float Y, float Width, float Height) const;

	/** Crosshair (dot for melee heroes, reticle with draw meter for ranged heroes) and hit marker. */
	void DrawCrosshair(const AHeroCharacter_AF* Hero);

	/** Red edges at low health, cyan edges in Soul Form (GDD 21.3). */
	void DrawScreenEdges(const AHeroCharacter_AF* Hero);

	/** Distortion: shifted violet-cyan slices near the screen edges (fractures of perception), more per tier. */
	void DrawDistortionSlices(int32 Tier);

	/** Red markers at the screen edge toward real warnings near the hero that the camera does not show (GDD 4.2). */
	void DrawOffscreenThreats(const AHeroCharacter_AF* Hero);

	/** Threats farther than this from the hero get no edge marker (cm). */
	UPROPERTY(EditAnywhere, Category = "Afterform|HUD", meta = (ClampMin = "0"))
	float ThreatMarkerDistance = 4500.0f;

	/** Floating numbers of the local player's recent hits (GDD 21.22): white, gold on a broken guard, aquamarine on a weak point. */
	void DrawDamageNumbers();

	/** Splits Text into lines no wider than MaxWidth pixels (word by word). */
	TArray<FString> WrapPixelText(const FString& Text, float MaxWidth, int32 Scale) const;

	/** The controls reference (F2 / Esc): tabs of pages, key caps, ability icons and names, how to turn pages. */
	void DrawControlsReference(const AHeroCharacter_AF* Hero);

	/** Debug panel (F1) with its switches and the last action; closed, only a small "F1 DEBUG" reminder. */
	void DrawDebugPanel();

	/** Debug: capsules of every character and the weak points of enemies (when that switch is on). */
	void DrawCollisionOverlay();

	/** Message in the middle-top of the screen. */
	void DrawCenterMessage(const FBox2D& PortalCard);

	/** Controls reminder panel, shown again after every hero change. */
	void DrawControlsHint(const AHeroCharacter_AF* Hero);

	/**
	 * Pixel text. Y is the top of the capital letters; Scale is the size of one font pixel in screen pixels.
	 * bShadow = a dark outline around the letters (readable on any background).
	 */
	void DrawPixelText(const FString& Text, float X, float Y, const FLinearColor& Color, int32 Scale, ETextAlign Align = ETextAlign::Left, bool bShadow = true);

	/** Framed panel: dark outline with cut corners, colored bevel, translucent fill. Sizes in screen pixels. */
	void DrawFrame(float X, float Y, float Width, float Height, const FLinearColor& Border, const FLinearColor& Fill);

	/** A 15 x 9 pixel flag of a language ("en", "ru") at X, Y with Pixel screen pixels per flag pixel. */
	void DrawFlag(const FString& Code, float X, float Y, int32 Pixel);

	/** Pixel bar with outline, highlight, an optional "recent loss" ghost part and segment ticks. */
	void DrawPixelBar(float X, float Y, float Width, float Height, float Fraction, const FLinearColor& Color, float GhostFraction = 0.0f, float SegmentFraction = 0.0f);

	/** Draws an icon from /Game/Afterform/UI/Icons; returns false if it is missing. */
	bool DrawIcon(FName Name, float X, float Y, float Size, const FLinearColor& Tint = FLinearColor::White);

	/** Small filled pixel diamond (compass markers, ultimate seal). */
	void DrawDiamond(float CenterX, float CenterY, int32 Radius, const FLinearColor& Color);

	/** A filled pixel disc (the round face buttons of a gamepad). Radius in units. */
	void DrawDisc(float CenterX, float CenterY, int32 Radius, const FLinearColor& Color);

	/**
	 * A key prompt centered on CenterX, its top at TopY: the Xbox face buttons A, B, X, Y as colored discs with their
	 * letter, the other gamepad buttons (LB, RT, L3, D-pad...) as small dark caps, keyboard keys as plain text.
	 * Returns the width it takes; bDraw = false only measures.
	 */
	float DrawKeyGlyph(const FString& Key, float CenterX, float TopY, const FLinearColor& Color, bool bDraw = true);

	/** True when the interface shows gamepad buttons to this player now (setting, or the device touched last). */
	bool UsesGamepadPrompts() const;

	/** Keyboard keys as a hint writes them, turned into the gamepad buttons when the interface shows those ("Hold F" -> "Hold X"). */
	FString PromptKeys(const AHeroCharacter_AF* Hero, const FString& KeyboardKeys) const;

	/** The key of the interaction (F, or X on a gamepad), for texts like "Hold {0} to enter". */
	FText InteractKeyText(const AHeroCharacter_AF* Hero) const;

	/** Rounds a screen coordinate down to the UI pixel grid. */
	float Snap(float Value) const;

	/** Enemies farther than this (cm) get no bar. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float EnemyBarDistance = 9000.0f;

	/** Seconds the controls reminder stays visible after the hero appears. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float ControlsHintDuration = 15.0f;

	/** Seconds the name of a used ability (or why it did not start) stays over its slot. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float AbilityFeedbackDuration = 1.4f;

	/** Seconds a hit marker stays at the crosshair. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float HitMarkerDuration = 0.25f;

	/** Pings closer than this (cm) are "close": exact point, owner and distance (GDD 21.8). */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float PingCloseDistance = 4500.0f;

	/** Pings closer than this (cm) are "medium": type and distance; farther ones show only direction and type. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float PingMediumDistance = 15000.0f;

	/** Degrees of view the compass strip covers. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Afterform|HUD")
	float CompassSpan = 180.0f;

private:
	/** Atlas of the pixel font. */
	UPROPERTY(Transient)
	TObjectPtr<UTexture2D> FontTexture;

	/** HUD icons by name (T_Icon_<Name>). */
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UTexture2D>> Icons;

	/** Letters of the pixel font by character. */
	TMap<TCHAR, FPixelGlyph_AF> Glyphs;

	/** Screen pixels per UI pixel for frames, bars and icons. */
	int32 Unit = 2;

	/** Screen pixels per font pixel for normal text. */
	int32 TextScale = 1;

	/** Multiplies the alpha of everything drawn (used to fade whole panels). */
	float DrawOpacity = 1.0f;

	/** Health shown by the "recent loss" ghost part of the health bar. */
	float GhostHealth = -1.0f;

	/** Health seen last frame (to notice damage). */
	float LastHealth = -1.0f;

	/** Cooldown left per slot input last frame (to flash the slot when it becomes ready). */
	TMap<FGameplayTag, float> SlotCooldownSeen;

	/** World time each slot last became ready again. */
	TMap<FGameplayTag, float> SlotReadyTime;

	/** World time of the last health loss (the ghost waits a moment before shrinking). */
	float LastDamageTime = -100.0f;

	/** Resource value seen last frame (to flash the bar on change). */
	float LastResource = -1.0f;

	/** World time of the last resource change. */
	float ResourceChangeTime = -100.0f;

	/** True if the last resource change was a gain (bright flash) rather than spending (dark flash). */
	bool bResourceGained = false;

	/** The tooltip to draw this frame, and the one drawn last frame. */
	FHudTooltip_AF PendingTooltip;
	FHudTooltip_AF LastTooltip;

	/** Status tiles drawn this frame. */
	TArray<FBox2D> StatusTileRects;

	/** Plate memory of every enemy seen. */
	TMap<TWeakObjectPtr<const AActor>, FPlateMemory_AF> PlateMemory;

	/** Hero the controls reminder was last started for. */
	TWeakObjectPtr<const AHeroCharacter_AF> HintHero;

	/** World time when the controls reminder started. */
	float HintStartTime = 0.0f;
};
