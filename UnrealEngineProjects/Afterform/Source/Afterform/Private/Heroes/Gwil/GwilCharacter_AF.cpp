#include "Heroes/Gwil/GwilCharacter_AF.h"

#include "AbilitySystem/Abilities/AbilityMovement_AF.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "EngineUtils.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Core/GameplayTags_AF.h"
#include "Heroes/Gwil/GwilAbilities_AF.h"
#include "Heroes/Gwil/GwilSkills_AF.h"

AGwilCharacter_AF::AGwilCharacter_AF()
{
	BodyColor = FLinearColor(0.2f, 0.4f, 0.34f);
	DefaultHeroName = NSLOCTEXT("Afterform", "GwilName", "Gwil");
	DefaultResourceName = NSLOCTEXT("Afterform", "GwilResource", "Focus");
	DefaultResourceColor = FLinearColor(0.25f, 1.0f, 0.75f);

	// Gwil's starting values (HERO_002 in the old data table): fragile and fast.
	DefaultAttributes.MaxHealth = 90.0f;
	DefaultAttributes.MaxPosture = 70.0f;
	DefaultAttributes.MaxResource = 100.0f;
	DefaultAttributes.StartResource = 20.0f;
	DefaultAttributes.BlockReduction = 0.0f;
	DefaultAttributes.MoveSpeed = 1920.0f;

	// Replace Hans's kit inherited from the parent with Gwil's.
	DefaultAbilities.Reset();
	auto AddDefault = [this](TSubclassOf<UGameplayAbility_AF> AbilityClass, const FGameplayTag& InputTag)
	{
		FAbilitySetAbility_AF Entry;
		Entry.Ability = AbilityClass;
		Entry.InputTag = InputTag;
		DefaultAbilities.Add(Entry);
	};
	AddDefault(UAbilityJump_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityMantle_AF::StaticClass(), GameplayTags_AF::InputTagJump);
	AddDefault(UAbilityGwilDodge_AF::StaticClass(), GameplayTags_AF::InputTagAbilityOne);
	AddDefault(UAbilityGwilQuickShot_AF::StaticClass(), GameplayTags_AF::InputTagAttackPrimary);
	AddDefault(UAbilityGwilChargedShot_AF::StaticClass(), GameplayTags_AF::InputTagAttackHeavy);
	AddDefault(UAbilityGwilAim_AF::StaticClass(), GameplayTags_AF::InputTagAttackSecondary);
	AddDefault(UAbilityGwilKick_AF::StaticClass(), GameplayTags_AF::InputTagAttackMelee);
	AddDefault(UAbilityGwilFocus_AF::StaticClass(), FGameplayTag());
	// Active abilities (Q, X, C) and the Awakening (Z): GDD 14.2, prototype kit of GDD 18.3.
	AddDefault(UAbilityGwilEbbLeap_AF::StaticClass(), GameplayTags_AF::InputTagAbilityTwo);
	AddDefault(UAbilityGwilDexoVolley_AF::StaticClass(), GameplayTags_AF::InputTagAbilityThree);
	AddDefault(UAbilityGwilCoralSnare_AF::StaticClass(), GameplayTags_AF::InputTagSpecial);
	AddDefault(UAbilityGwilConstellation_AF::StaticClass(), GameplayTags_AF::InputTagUltimate);

	// Placeholder bow Kasken: a tall thin stave held upright in the left hand.
	WeaponPivot->SetRelativeLocation(BowRestLocation);
	WeaponPivot->SetRelativeRotation(FRotator::ZeroRotator);
	WeaponMesh->SetRelativeLocation(FVector::ZeroVector);
	WeaponMesh->SetRelativeScale3D(FVector(0.15f, 0.3f, 4.5f));
}

TArray<FString> AGwilCharacter_AF::GetControlsHint() const
{
	return {
		FString(TEXT("WASD|")) + NSLOCTEXT("AfterformControls", "MoveJog", "Move (jog)").ToString(),
		FString(TEXT("Shift|")) + NSLOCTEXT("AfterformControls", "HoldToRun", "Hold to run").ToString(),
		FString(TEXT("N|")) + NSLOCTEXT("AfterformControls", "WalkOnOff", "Walk on / off").ToString(),
		FString(TEXT("Space|")) + NSLOCTEXT("AfterformControls", "JumpClimbABoxOrFence", "Jump, climb a box or fence").ToString(),
		FString(TEXT("LMB|")) + NSLOCTEXT("AfterformControls", "KaskenShot", "Kasken shot").ToString(),
		FString(TEXT("Hold LMB|")) + NSLOCTEXT("AfterformControls", "DrawnShotFull25FocusPierces", "Drawn shot, full + 25 Focus pierces").ToString(),
		FString(TEXT("RMB|")) + NSLOCTEXT("AfterformControls", "AimWeakPointsHoldOnAFoeToMark", "Aim: weak points, hold on a foe to mark").ToString(),
		FString(TEXT("V|")) + NSLOCTEXT("AfterformControls", "Kick", "Kick").ToString(),
		FString(TEXT("E|")) + NSLOCTEXT("AfterformControls", "Dash", "Dash").ToString(),
		FString(TEXT("Q|")) + NSLOCTEXT("AfterformControls", "EbbLeapBackSlowingArrow", "Ebb: leap back, slowing arrow").ToString(),
		FString(TEXT("X|")) + NSLOCTEXT("AfterformControls", "DexoVolleyAtMarkedFoes30Focus", "Dexo Volley at marked foes (30 Focus)").ToString(),
		FString(TEXT("C|")) + NSLOCTEXT("AfterformControls", "CoralSnare15Focus", "Coral Snare (15 Focus)").ToString(),
		FString(TEXT("Z|")) + NSLOCTEXT("AfterformControls", "AwakeningConstellationKasken", "Awakening: Constellation Kasken").ToString(),
		FString(TEXT("MMB|")) + NSLOCTEXT("AfterformControls", "PingAPlaceOrAnEnemy", "Ping a place or an enemy").ToString(),
		FString(TEXT("F|")) + NSLOCTEXT("AfterformControls", "InteractRestoreAllySwitchHero", "Interact, restore ally, switch hero").ToString(),
	};
}

void AGwilCharacter_AF::PlayWeaponSwing(float Duration, float ArcDegrees, bool bHeavy)
{
	if (HasVoxelModel())
	{
		Super::PlayWeaponSwing(Duration, ArcDegrees, bHeavy);
		return;
	}

	// Placeholder bow: the "swing" is the release kick of the stave.
	RecoilDuration = FMath::Max(Duration, 0.05f);
	RecoilElapsed = 0.0f;
}

void AGwilCharacter_AF::UpdateConstellationLines()
{
	// The marked enemies near Gwil, from the closest to the farthest (the same on every machine: tags replicate).
	TArray<ACharacterBase_AF*> Stars;
	if (HasGameplayTag(GameplayTags_AF::StateAwakeningConstellation) && IsAlive())
	{
		for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
		{
			if (It->IsAlive() && IsHostileTo(*It) && It->HasGameplayTag(GameplayTags_AF::StateMarked) && FVector::Dist(It->GetActorLocation(), GetActorLocation()) <= 9000.0f)
			{
				Stars.Add(*It);
			}
		}
		const FVector Origin = GetActorLocation();
		Stars.Sort([Origin](const ACharacterBase_AF& A, const ACharacterBase_AF& B)
		{
			return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
		});
	}

	const int32 Needed = FMath::Max(Stars.Num() - 1, 0);
	UStaticMesh* Cylinder = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	UMaterialInterface* BasicMaterial = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	while (ConstellationLines.Num() < Needed && Cylinder)
	{
		UStaticMeshComponent* Line = NewObject<UStaticMeshComponent>(this);
		Line->SetStaticMesh(Cylinder);
		Line->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Line->SetCastShadow(false);
		Line->SetUsingAbsoluteLocation(true);
		Line->SetUsingAbsoluteRotation(true);
		Line->SetUsingAbsoluteScale(true);
		Line->SetupAttachment(GetRootComponent());
		Line->RegisterComponent();
		if (BasicMaterial)
		{
			UMaterialInstanceDynamic* Material = UMaterialInstanceDynamic::Create(BasicMaterial, this);
			Material->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.25f, 1.0f, 0.75f));
			Line->SetMaterial(0, Material);
		}
		ConstellationLines.Add(Line);
	}

	for (int32 Index = 0; Index < ConstellationLines.Num(); ++Index)
	{
		UStaticMeshComponent* Line = ConstellationLines[Index];
		if (Index >= Needed)
		{
			Line->SetVisibility(false);
			continue;
		}
		// From chest to chest of two neighbouring stars; the basic cylinder is 100 cm tall along Z.
		const FVector Start = Stars[Index]->GetActorLocation() + FVector(0.0f, 0.0f, Stars[Index]->GetSimpleCollisionHalfHeight() * 0.5f);
		const FVector End = Stars[Index + 1]->GetActorLocation() + FVector(0.0f, 0.0f, Stars[Index + 1]->GetSimpleCollisionHalfHeight() * 0.5f);
		const FVector Span = End - Start;
		Line->SetWorldLocationAndRotation((Start + End) * 0.5f, FRotationMatrix::MakeFromZ(Span.GetSafeNormal()).Rotator());
		Line->SetWorldScale3D(FVector(0.1f, 0.1f, Span.Size() / 100.0f));
		Line->SetVisibility(true);
	}
}

void AGwilCharacter_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (GetNetMode() != NM_DedicatedServer)
	{
		UpdateConstellationLines();
	}
	if (HasVoxelModel())
	{
		return;
	}

	// Raise the bow while drawing or aiming, lower it otherwise.
	const bool bRaised = HasGameplayTag(GameplayTags_AF::StateDrawing) || HasGameplayTag(GameplayTags_AF::StateAiming);
	DrawBlend = FMath::FInterpTo(DrawBlend, bRaised ? 1.0f : 0.0f, DeltaSeconds, 10.0f);
	WeaponPivot->SetRelativeLocation(FMath::Lerp(BowRestLocation, BowDrawLocation, DrawBlend));

	float RecoilPitch = 0.0f;
	if (RecoilDuration > 0.0f)
	{
		RecoilElapsed += DeltaSeconds;
		const float Alpha = FMath::Clamp(RecoilElapsed / RecoilDuration, 0.0f, 1.0f);
		RecoilPitch = 18.0f * (1.0f - Alpha);
		if (Alpha >= 1.0f)
		{
			RecoilDuration = 0.0f;
		}
	}
	WeaponPivot->SetRelativeRotation(FRotator(RecoilPitch, 0.0f, 0.0f));
}
