#include "Heroes/Nemo/NemoAbilities_AF.h"

#include "Characters/VoxelAnimator_AF.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterBase_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Engine/World.h"
#include "Heroes/Nemo/NemoCharacter_AF.h"
#include "TimerManager.h"
#include "World/LancerLine_AF.h"

FHitParameters_AF NemoRules_AF::ArcHit()
{
	FHitParameters_AF Hit;
	Hit.Damage = 16.0f;
	Hit.PostureDamage = 12.0f;
	Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	return Hit;
}

bool NemoRules_AF::IsOverloaded(const AActor* Nemo)
{
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Nemo));
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningShellOverload);
}

void NemoRules_AF::SendArc(const UGameplayAbility_AF& Ability, AActor* Nemo)
{
	ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(Nemo);
	const FGameplayAbilityActorInfo* ActorInfo = Ability.GetCurrentActorInfo();
	if (!Character || !ActorInfo || !ActorInfo->IsNetAuthority())
	{
		return;
	}
	// The arc runs from Nemo's feet straight along his facing; a red line on the ground shows where it went.
	const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
	const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
	Ability.StrikeAlongLine(Character->GetActorLocation(), Forward, ArcLength, ArcWidth, ArcTargets, ArcHit());
	ALancerLine_AF::SpawnLine(Character, Feet, Character->GetActorRotation().Yaw, ELancerLineMode_AF::Flash, ArcLength, ArcWidth * 0.5f, 0.35f);
}

// ------------------------------------------------------------------------------------------------
// Vex
// ------------------------------------------------------------------------------------------------

UAbilityNemoVexShot_AF::UAbilityNemoVexShot_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexShot", "Vex");
	HudIcon = TEXT("Blaster");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityAttackLight));
	ActivationRequiredTags.AddTag(GameplayTags_AF::StateVexMode);
	// Holding LMB charges the beam instead.
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDrawing);

	// Quick red bolts from the left hand; the blaster only recoils (no side swing).
	bFromLeftHand = true;
	KickArc = 0.0f;
	Interval = 0.2f;
	MuzzleOffset = FVector(150.0f, -70.0f, 150.0f);
	Shot.Hit.Damage = 7.0f;
	Shot.Hit.PostureDamage = 4.0f;
	Shot.Hit.DamageType = GameplayTags_AF::DamageTypeProjectile;
	Shot.Color = FLinearColor(1.0f, 0.12f, 0.08f);
}

void UAbilityNemoVexShot_AF::ModifyShot(FShotParameters_AF& InOutShot)
{
	// Shell Overload: the bolts go through two enemies.
	if (NemoRules_AF::IsOverloaded(GetAvatarActorFromActorInfo()))
	{
		InOutShot.MaxTargets = 3;
		InOutShot.VisualLength *= 1.5f;
	}
}

UAbilityNemoVexBeam_AF::UAbilityNemoVexBeam_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexBeam", "Vex Beam");
	HudIcon = TEXT("BlasterBeam");
	ActivationRequiredTags.AddTag(GameplayTags_AF::StateVexMode);
	MuzzleOffset = FVector(150.0f, -70.0f, 150.0f);

	// Charged in 0.6 s; a full charge spends a cell and pierces three.
	MinShot.Hit.Damage = 12.0f;
	MinShot.Hit.PostureDamage = 8.0f;
	MinShot.Color = FLinearColor(1.0f, 0.2f, 0.1f);
	FullHit.Damage = 30.0f;
	FullHit.PostureDamage = 24.0f;
	FullHit.DamageType = GameplayTags_AF::DamageTypeHeavy;
	FullDrawTime = 0.6f;
	FocusedResourceCost = 1.0f;
	FocusedMaxTargets = 3;
}

UAbilityNemoVexAim_AF::UAbilityNemoVexAim_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexAim", "Aim");
	ActivationRequiredTags.AddTag(GameplayTags_AF::StateVexMode);
	// Nemo aims, he does not scout: his marks come from True Line.
	MarkAimTime = 1000.0f;
}

// ------------------------------------------------------------------------------------------------
// Spek
// ------------------------------------------------------------------------------------------------

UAbilityNemoSpekCombo_AF::UAbilityNemoSpekCombo_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSpekCombo", "Spek");
	HudIcon = TEXT("Saber");
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateVexMode);
	HiddenInModes.AddTag(GameplayTags_AF::StateVexMode);

	Steps.Reset();

	// Spek is light and quick: two cuts from side to side, a third that steps in.
	FMeleeStep_AF First;
	First.Hit.Damage = 10.0f;
	First.Hit.PostureDamage = 7.0f;
	First.Hit.DamageType = GameplayTags_AF::DamageTypeWeapon;
	First.Range = 640.0f;
	First.HitArc = 120.0f;
	First.ActiveTime = 0.08f;
	First.MaxTargets = 3;
	First.WindupTime = 0.14f;
	First.RecoveryTime = 0.22f;
	First.SwingArc = 100.0f;
	Steps.Add(First);

	FMeleeStep_AF Second = First;
	Second.Hit.Damage = 11.0f;
	Second.SwingArc = -100.0f;
	Steps.Add(Second);

	FMeleeStep_AF Third = First;
	Third.Hit.Damage = 16.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.Range = 700.0f;
	Third.WindupTime = 0.22f;
	Third.RecoveryTime = 0.4f;
	Third.SwingArc = 130.0f;
	Steps.Add(Third);
}

void UAbilityNemoSpekCombo_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	// Shell Overload: every cut sends an energy arc ahead.
	if (NemoRules_AF::IsOverloaded(GetAvatarActorFromActorInfo()))
	{
		NemoRules_AF::SendArc(*this, GetAvatarActorFromActorInfo());
	}
}

UAbilityNemoSpekCut_AF::UAbilityNemoSpekCut_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSpekCut", "Arc Cut");
	HudIcon = TEXT("SaberArc");
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateVexMode);
	HiddenInModes.AddTag(GameplayTags_AF::StateVexMode);
	Strike.Hit.Damage = 24.0f;
	Strike.Hit.PostureDamage = 28.0f;
	Strike.Range = 680.0f;
	Strike.HitArc = 100.0f;
	Strike.MaxTargets = 3;
	Strike.WindupTime = 0.42f;
	Strike.RecoveryTime = 0.45f;
	// The cell is spent on the arc, not on a stronger blow.
	EmpowerResourceCost = 0.0f;
	ResourceCost = 0.0f;
}

void UAbilityNemoSpekCut_AF::OnStrikeImpact(const FMeleeStep_AF& Step)
{
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !AbilitySystem)
	{
		return;
	}
	// The arc needs a cell (free during Shell Overload); without one the cut is only a cut.
	AActor* Nemo = GetAvatarActorFromActorInfo();
	const bool bOverloaded = NemoRules_AF::IsOverloaded(Nemo);
	bool bFound = false;
	const float Cells = AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound);
	if (bOverloaded || (bFound && Cells >= 1.0f))
	{
		if (!bOverloaded)
		{
			AbilitySystem->ChangeResource(-1.0f);
		}
		NemoRules_AF::SendArc(*this, Nemo);
	}
}

UAbilityNemoParry_AF::UAbilityNemoParry_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoParry", "Parry");
	HudIcon = TEXT("Shield");
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateVexMode);
	HiddenInModes.AddTag(GameplayTags_AF::StateVexMode);
	// A blade parry: a short but rewarding window.
	PerfectBlockWindow = 0.2f;
	PerfectBlockCounterPosture = 40.0f;
}

// ------------------------------------------------------------------------------------------------
// C - Protocol Switch
// ------------------------------------------------------------------------------------------------

UAbilityNemoSwitch_AF::UAbilityNemoSwitch_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSwitch", "Protocol");
	HudIcon = TEXT("Protocol");
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDodging);
	// A switch drops whatever the other weapon was doing.
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAttackHeavy);
	CancelAbilitiesWithTag.AddTag(GameplayTags_AF::AbilityAim);
	CooldownDuration = 0.4f;
	CooldownTag = GameplayTags_AF::CooldownSkillC;
}

void UAbilityNemoSwitch_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	// The block is held with RMB in Spek mode: a switch lets it go.
	const FGameplayTagContainer BlockTags(GameplayTags_AF::AbilityBlock);
	AbilitySystem->CancelAbilities(&BlockTags);

	// The protocol is a replicated tag: every machine shows the right weapon pose and the right abilities on the HUD.
	const bool bToVex = !AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateVexMode);
	AbilitySystem->SetLooseGameplayTagCount(GameplayTags_AF::StateVexMode, bToVex ? 1 : 0, EGameplayTagReplicationState::TagOnly);
	PlayMotionEverywhere(VoxelClips_AF::SkillSwitch, 0.45f);

	// Right after a landed hit the other weapon starts stronger.
	const ANemoCharacter_AF* Nemo = Cast<ANemoCharacter_AF>(GetAvatarActorFromActorInfo());
	if (Nemo && Nemo->HitWithin(SurgeWindow))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateProtocolSurge), SurgeSeconds, true);
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Energy cells
// ------------------------------------------------------------------------------------------------

UAbilityNemoCells_AF::UAbilityNemoCells_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoCells", "Energy Cells");
	ActivationPolicy = EAbilityActivationPolicy_AF::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UAbilityNemoCells_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	VexHits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, GameplayTags_AF::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UAbilityNemoCells_AF::OnHitConfirmed);
	HitTask->ReadyForActivation();
	OnSecond();
}

void UAbilityNemoCells_AF::OnHitConfirmed(FGameplayEventData Payload)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	ANemoCharacter_AF* Nemo = Cast<ANemoCharacter_AF>(GetAvatarActorFromActorInfo());
	// A blocked or evaded hit did not land: no reward.
	if (!AbilitySystem || !Nemo || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	Nemo->NoteHit();

	// The protocol bonus is spent by the first hit of the new weapon (every target of that blow got it).
	if (AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateProtocolSurge))
	{
		TWeakObjectPtr<UAbilitySystemComponent_AF> WeakSystem(AbilitySystem);
		Nemo->GetWorld()->GetTimerManager().SetTimerForNextTick([WeakSystem]()
		{
			if (UAbilitySystemComponent_AF* Valid = WeakSystem.Get())
			{
				Valid->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(GameplayTags_AF::StateProtocolSurge));
			}
		});
	}

	// Only the blaster charges cells.
	if (!AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateVexMode))
	{
		return;
	}
	++VexHits;
	const int32 Needed = NemoRules_AF::IsOverloaded(Nemo) ? OverloadHitsPerCell : HitsPerCell;
	if (VexHits >= Needed)
	{
		VexHits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}

void UAbilityNemoCells_AF::OnSecond()
{
	// Shell Overload: the core makes a cell every second.
	if (UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem())
	{
		if (NemoRules_AF::IsOverloaded(GetAvatarActorFromActorInfo()))
		{
			AbilitySystem->ChangeResource(1.0f);
		}
	}
	UAbilityTask_WaitDelay* SecondTask = UAbilityTask_WaitDelay::WaitDelay(this, 1.0f);
	SecondTask->OnFinish.AddDynamic(this, &UAbilityNemoCells_AF::OnSecond);
	SecondTask->ReadyForActivation();
}
