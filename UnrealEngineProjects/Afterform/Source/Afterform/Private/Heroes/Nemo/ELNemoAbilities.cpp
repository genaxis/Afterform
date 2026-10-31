#include "Heroes/Nemo/ELNemoAbilities.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "Abilities/Tasks/AbilityTask_WaitGameplayEvent.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterBase.h"
#include "Core/ELGameplayTags.h"
#include "Engine/World.h"
#include "Heroes/Nemo/ELNemoCharacter.h"
#include "TimerManager.h"
#include "World/ELLancerLine.h"

FELHitParameters ELNemoRules::ArcHit()
{
	FELHitParameters Hit;
	Hit.Damage = 16.0f;
	Hit.PostureDamage = 12.0f;
	Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	return Hit;
}

bool ELNemoRules::IsOverloaded(const AActor* Nemo)
{
	const UAbilitySystemComponent* AbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(const_cast<AActor*>(Nemo));
	return AbilitySystem && AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAwakeningShellOverload);
}

void ELNemoRules::SendArc(const UELGameplayAbility& Ability, AActor* Nemo)
{
	AELCharacterBase* Character = Cast<AELCharacterBase>(Nemo);
	const FGameplayAbilityActorInfo* ActorInfo = Ability.GetCurrentActorInfo();
	if (!Character || !ActorInfo || !ActorInfo->IsNetAuthority())
	{
		return;
	}
	// The arc runs from Nemo's feet straight along his facing; a red line on the ground shows where it went.
	const FVector Forward = Character->GetActorForwardVector().GetSafeNormal2D();
	const FVector Feet = Character->GetActorLocation() - FVector(0.0f, 0.0f, Character->GetSimpleCollisionHalfHeight());
	Ability.StrikeAlongLine(Character->GetActorLocation(), Forward, ArcLength, ArcWidth, ArcTargets, ArcHit());
	AELLancerLine::SpawnLine(Character, Feet, Character->GetActorRotation().Yaw, EELLancerLineMode::Flash, ArcLength, ArcWidth * 0.5f, 0.35f);
}

// ------------------------------------------------------------------------------------------------
// Vex
// ------------------------------------------------------------------------------------------------

UELAbilityNemoVexShot::UELAbilityNemoVexShot()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexShot", "Vex");
	HudIcon = TEXT("Blaster");
	SetAssetTags(FGameplayTagContainer(ELGameplayTags::AbilityAttackLight));
	ActivationRequiredTags.AddTag(ELGameplayTags::StateVexMode);
	// Holding LMB charges the beam instead.
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDrawing);

	// Quick red bolts from the left hand; the blaster only recoils (no side swing).
	bFromLeftHand = true;
	KickArc = 0.0f;
	Interval = 0.2f;
	MuzzleOffset = FVector(150.0f, -70.0f, 150.0f);
	Shot.Hit.Damage = 7.0f;
	Shot.Hit.PostureDamage = 4.0f;
	Shot.Hit.DamageType = ELGameplayTags::DamageTypeProjectile;
	Shot.Color = FLinearColor(1.0f, 0.12f, 0.08f);
}

void UELAbilityNemoVexShot::ModifyShot(FELShotParameters& InOutShot)
{
	// Shell Overload: the bolts go through two enemies.
	if (ELNemoRules::IsOverloaded(GetAvatarActorFromActorInfo()))
	{
		InOutShot.MaxTargets = 3;
		InOutShot.VisualLength *= 1.5f;
	}
}

UELAbilityNemoVexBeam::UELAbilityNemoVexBeam()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexBeam", "Vex Beam");
	HudIcon = TEXT("BlasterBeam");
	ActivationRequiredTags.AddTag(ELGameplayTags::StateVexMode);
	MuzzleOffset = FVector(150.0f, -70.0f, 150.0f);

	// Charged in 0.6 s; a full charge spends a cell and pierces three.
	MinShot.Hit.Damage = 12.0f;
	MinShot.Hit.PostureDamage = 8.0f;
	MinShot.Color = FLinearColor(1.0f, 0.2f, 0.1f);
	FullHit.Damage = 30.0f;
	FullHit.PostureDamage = 24.0f;
	FullHit.DamageType = ELGameplayTags::DamageTypeHeavy;
	FullDrawTime = 0.6f;
	FocusedResourceCost = 1.0f;
	FocusedMaxTargets = 3;
}

UELAbilityNemoVexAim::UELAbilityNemoVexAim()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoVexAim", "Aim");
	ActivationRequiredTags.AddTag(ELGameplayTags::StateVexMode);
	// Nemo aims, he does not scout: his marks come from True Line.
	MarkAimTime = 1000.0f;
}

// ------------------------------------------------------------------------------------------------
// Spek
// ------------------------------------------------------------------------------------------------

UELAbilityNemoSpekCombo::UELAbilityNemoSpekCombo()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSpekCombo", "Spek");
	HudIcon = TEXT("Saber");
	ActivationBlockedTags.AddTag(ELGameplayTags::StateVexMode);
	HiddenInModes.AddTag(ELGameplayTags::StateVexMode);

	Steps.Reset();

	// Spek is light and quick: two cuts from side to side, a third that steps in.
	FELMeleeStep First;
	First.Hit.Damage = 10.0f;
	First.Hit.PostureDamage = 7.0f;
	First.Hit.DamageType = ELGameplayTags::DamageTypeWeapon;
	First.Range = 640.0f;
	First.HitArc = 120.0f;
	First.ActiveTime = 0.08f;
	First.MaxTargets = 3;
	First.WindupTime = 0.14f;
	First.RecoveryTime = 0.22f;
	First.SwingArc = 100.0f;
	Steps.Add(First);

	FELMeleeStep Second = First;
	Second.Hit.Damage = 11.0f;
	Second.SwingArc = -100.0f;
	Steps.Add(Second);

	FELMeleeStep Third = First;
	Third.Hit.Damage = 16.0f;
	Third.Hit.PostureDamage = 14.0f;
	Third.Range = 700.0f;
	Third.WindupTime = 0.22f;
	Third.RecoveryTime = 0.4f;
	Third.SwingArc = 130.0f;
	Steps.Add(Third);
}

void UELAbilityNemoSpekCombo::OnStrikeImpact(const FELMeleeStep& Step)
{
	// Shell Overload: every cut sends an energy arc ahead.
	if (ELNemoRules::IsOverloaded(GetAvatarActorFromActorInfo()))
	{
		ELNemoRules::SendArc(*this, GetAvatarActorFromActorInfo());
	}
}

UELAbilityNemoSpekCut::UELAbilityNemoSpekCut()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSpekCut", "Arc Cut");
	HudIcon = TEXT("SaberArc");
	ActivationBlockedTags.AddTag(ELGameplayTags::StateVexMode);
	HiddenInModes.AddTag(ELGameplayTags::StateVexMode);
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

void UELAbilityNemoSpekCut::OnStrikeImpact(const FELMeleeStep& Step)
{
	const FGameplayAbilityActorInfo* ActorInfo = GetCurrentActorInfo();
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!ActorInfo || !ActorInfo->IsNetAuthority() || !AbilitySystem)
	{
		return;
	}
	// The arc needs a cell (free during Shell Overload); without one the cut is only a cut.
	AActor* Nemo = GetAvatarActorFromActorInfo();
	const bool bOverloaded = ELNemoRules::IsOverloaded(Nemo);
	bool bFound = false;
	const float Cells = AbilitySystem->GetGameplayAttributeValue(UELResourceSet::GetResourceAttribute(), bFound);
	if (bOverloaded || (bFound && Cells >= 1.0f))
	{
		if (!bOverloaded)
		{
			AbilitySystem->ChangeResource(-1.0f);
		}
		ELNemoRules::SendArc(*this, Nemo);
	}
}

UELAbilityNemoParry::UELAbilityNemoParry()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoParry", "Parry");
	HudIcon = TEXT("Shield");
	ActivationBlockedTags.AddTag(ELGameplayTags::StateVexMode);
	HiddenInModes.AddTag(ELGameplayTags::StateVexMode);
	// A blade parry: a short but rewarding window.
	PerfectBlockWindow = 0.2f;
	PerfectBlockCounterPosture = 40.0f;
}

// ------------------------------------------------------------------------------------------------
// C - Protocol Switch
// ------------------------------------------------------------------------------------------------

UELAbilityNemoSwitch::UELAbilityNemoSwitch()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoSwitch", "Protocol");
	HudIcon = TEXT("Protocol");
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	ActivationBlockedTags.AddTag(ELGameplayTags::StateDodging);
	// A switch drops whatever the other weapon was doing.
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackLight);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAttackHeavy);
	CancelAbilitiesWithTag.AddTag(ELGameplayTags::AbilityAim);
	CooldownDuration = 0.4f;
	CooldownTag = ELGameplayTags::CooldownSkillC;
}

void UELAbilityNemoSwitch::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	if (!AbilitySystem || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	// The block is held with RMB in Spek mode: a switch lets it go.
	const FGameplayTagContainer BlockTags(ELGameplayTags::AbilityBlock);
	AbilitySystem->CancelAbilities(&BlockTags);

	// The protocol is a replicated tag: every machine shows the right weapon pose and the right abilities on the HUD.
	const bool bToVex = !AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateVexMode);
	AbilitySystem->SetLooseGameplayTagCount(ELGameplayTags::StateVexMode, bToVex ? 1 : 0, EGameplayTagReplicationState::TagOnly);

	// Right after a landed hit the other weapon starts stronger.
	const AELNemoCharacter* Nemo = Cast<AELNemoCharacter>(GetAvatarActorFromActorInfo());
	if (Nemo && Nemo->HitWithin(SurgeWindow))
	{
		AbilitySystem->ApplyTimedTags(FGameplayTagContainer(ELGameplayTags::StateProtocolSurge), SurgeSeconds, true);
	}
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

// ------------------------------------------------------------------------------------------------
// Energy cells
// ------------------------------------------------------------------------------------------------

UELAbilityNemoCells::UELAbilityNemoCells()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoCells", "Energy Cells");
	ActivationPolicy = EELAbilityActivationPolicy::OnSpawn;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	// A passive keeps listening whatever the hero's state is.
	ActivationBlockedTags.Reset();
}

void UELAbilityNemoCells::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	VexHits = 0;
	UAbilityTask_WaitGameplayEvent* HitTask = UAbilityTask_WaitGameplayEvent::WaitGameplayEvent(this, ELGameplayTags::EventHitConfirmed, nullptr, false, true);
	HitTask->EventReceived.AddDynamic(this, &UELAbilityNemoCells::OnHitConfirmed);
	HitTask->ReadyForActivation();
	OnSecond();
}

void UELAbilityNemoCells::OnHitConfirmed(FGameplayEventData Payload)
{
	UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	AELNemoCharacter* Nemo = Cast<AELNemoCharacter>(GetAvatarActorFromActorInfo());
	// A blocked or evaded hit did not land: no reward.
	if (!AbilitySystem || !Nemo || Payload.EventMagnitude <= 0.0f)
	{
		return;
	}
	Nemo->NoteHit();

	// The protocol bonus is spent by the first hit of the new weapon (every target of that blow got it).
	if (AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateProtocolSurge))
	{
		TWeakObjectPtr<UELAbilitySystemComponent> WeakSystem(AbilitySystem);
		Nemo->GetWorld()->GetTimerManager().SetTimerForNextTick([WeakSystem]()
		{
			if (UELAbilitySystemComponent* Valid = WeakSystem.Get())
			{
				Valid->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(ELGameplayTags::StateProtocolSurge));
			}
		});
	}

	// Only the blaster charges cells.
	if (!AbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateVexMode))
	{
		return;
	}
	++VexHits;
	const int32 Needed = ELNemoRules::IsOverloaded(Nemo) ? OverloadHitsPerCell : HitsPerCell;
	if (VexHits >= Needed)
	{
		VexHits = 0;
		AbilitySystem->ChangeResource(1.0f);
	}
}

void UELAbilityNemoCells::OnSecond()
{
	// Shell Overload: the core makes a cell every second.
	if (UELAbilitySystemComponent* AbilitySystem = GetELAbilitySystem())
	{
		if (ELNemoRules::IsOverloaded(GetAvatarActorFromActorInfo()))
		{
			AbilitySystem->ChangeResource(1.0f);
		}
	}
	UAbilityTask_WaitDelay* SecondTask = UAbilityTask_WaitDelay::WaitDelay(this, 1.0f);
	SecondTask->OnFinish.AddDynamic(this, &UELAbilityNemoCells::OnSecond);
	SecondTask->ReadyForActivation();
}
