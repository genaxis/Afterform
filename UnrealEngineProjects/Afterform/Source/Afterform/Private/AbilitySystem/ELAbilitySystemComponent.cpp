#include "AbilitySystem/ELAbilitySystemComponent.h"

#include "AbilitySystem/Abilities/ELGameplayAbility.h"
#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Effects/ELGameplayEffects.h"
#include "Characters/ELCharacterBase.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Characters/ELStatusEffectsComponent.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Heroes/Callisto/ELCallistoCharacter.h"
#include "Heroes/Okin/ELOkinCharacter.h"

namespace ELUltimateRules
{
	/** Ultimate charge (0..100) per point of health a hero's hit removes. */
	static constexpr float ChargePerDamage = 0.4f;

	/** Extra charge for a hit on a weak point and for breaking an enemy's posture. */
	static constexpr float ChargePerWeakPoint = 5.0f;
	static constexpr float ChargePerPostureBreak = 10.0f;

	/** Constellation Kasken: share of the damage carried to every other marked enemy, and how far the lines reach (cm). */
	static constexpr float LinkedDamageShare = 0.4f;
	static constexpr float LinkRange = 4500.0f;
}

UELAbilitySystemComponent::UELAbilitySystemComponent()
{
	SetIsReplicatedByDefault(true);
}

void UELAbilitySystemComponent::AbilityInputTagPressed(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputPressedSpecHandles.AddUnique(Spec.Handle);
			InputHeldSpecHandles.AddUnique(Spec.Handle);
		}
	}
}

void UELAbilitySystemComponent::AbilityInputTagReleased(const FGameplayTag& InputTag)
{
	if (!InputTag.IsValid())
	{
		return;
	}

	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			InputReleasedSpecHandles.AddUnique(Spec.Handle);
			InputHeldSpecHandles.Remove(Spec.Handle);
		}
	}
}

void UELAbilitySystemComponent::ProcessAbilityInput(float DeltaTime, bool bGamePaused)
{
	TArray<FGameplayAbilitySpecHandle> AbilitiesToActivate;

	// Held inputs: keep starting "while held" abilities.
	for (const FGameplayAbilitySpecHandle& SpecHandle : InputHeldSpecHandles)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SpecHandle);
		const UELGameplayAbility* Ability = Spec ? Cast<UELGameplayAbility>(Spec->Ability) : nullptr;
		if (Ability && !Spec->IsActive() && Ability->GetActivationPolicy() == EELAbilityActivationPolicy::WhileInputActive)
		{
			AbilitiesToActivate.AddUnique(SpecHandle);
		}
	}

	// Distortion II+ (GDD 15.3: delayed abilities): presses whose wait is over start now, if they still can.
	TArray<FGameplayAbilitySpecHandle> DelayedNow;
	for (int32 Index = DelayedActivations.Num() - 1; Index >= 0; --Index)
	{
		DelayedActivations[Index].TimeLeft -= DeltaTime;
		if (DelayedActivations[Index].TimeLeft <= 0.0f)
		{
			DelayedNow.AddUnique(DelayedActivations[Index].Handle);
			AbilitiesToActivate.AddUnique(DelayedActivations[Index].Handle);
			DelayedActivations.RemoveAt(Index);
		}
	}
	const float InputDelay = UELStatusEffectsComponent::GetInputDelay(this);

	// Pressed inputs: notify running abilities, start "on triggered" ones.
	for (const FGameplayAbilitySpecHandle& SpecHandle : InputPressedSpecHandles)
	{
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SpecHandle);
		if (!Spec || !Spec->Ability)
		{
			continue;
		}

		Spec->InputPressed = true;
		if (Spec->IsActive())
		{
			AbilitySpecInputPressed(*Spec);
		}
		else if (const UELGameplayAbility* Ability = Cast<UELGameplayAbility>(Spec->Ability))
		{
			if (Ability->GetActivationPolicy() == EELAbilityActivationPolicy::OnInputTriggered)
			{
				if (InputDelay > 0.0f)
				{
					// The press is heard, but the ability starts late (one wait per ability, repeated presses do not stack).
					if (!DelayedActivations.ContainsByPredicate([&SpecHandle](const FELDelayedActivation& Delayed) { return Delayed.Handle == SpecHandle; }))
					{
						DelayedActivations.Add({ SpecHandle, InputDelay });
					}
				}
				else
				{
					AbilitiesToActivate.AddUnique(SpecHandle);
				}
			}
		}
	}

	for (const FGameplayAbilitySpecHandle& SpecHandle : AbilitiesToActivate)
	{
		// A fresh press (or a delayed one starting now) tells the HUD what came of it; a held key does not.
		const bool bFromPress = InputPressedSpecHandles.Contains(SpecHandle) || DelayedNow.Contains(SpecHandle);
		const FGameplayAbilitySpec* PressedSpec = bFromPress ? FindAbilitySpecFromHandle(SpecHandle) : nullptr;
		const FText RefusalBefore = PressedSpec ? FindRefusalReason(*PressedSpec) : FText::GetEmpty();

		const bool bStarted = TryActivateAbility(SpecHandle);
		if (PressedSpec)
		{
			NoteAbilityPress(*FindAbilitySpecFromHandle(SpecHandle), bStarted, RefusalBefore);
		}

		// A delayed ability whose key was let go during the wait hears the release at once (a charge ends, a block drops).
		FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SpecHandle);
		if (Spec && DelayedNow.Contains(SpecHandle) && !InputHeldSpecHandles.Contains(SpecHandle) && Spec->IsActive())
		{
			Spec->InputPressed = false;
			AbilitySpecInputReleased(*Spec);
		}
	}

	// Released inputs: let running abilities react (block ends, charge releases...).
	for (const FGameplayAbilitySpecHandle& SpecHandle : InputReleasedSpecHandles)
	{
		if (FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SpecHandle))
		{
			Spec->InputPressed = false;
			if (Spec->IsActive())
			{
				AbilitySpecInputReleased(*Spec);
			}
		}
	}

	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
}

namespace ELAbilityFeedbackRules
{
	/** Keys whose presses the HUD answers (the attack buttons are pressed too often to talk about each press). */
	static FGameplayTag FindFeedbackInput(const FGameplayAbilitySpec& Spec)
	{
		const FGameplayTag Keys[] = { ELGameplayTags::InputTagAbilityOne, ELGameplayTags::InputTagAbilityTwo, ELGameplayTags::InputTagAbilityThree,
			ELGameplayTags::InputTagSpecial, ELGameplayTags::InputTagUltimate };
		for (const FGameplayTag& Tag : Keys)
		{
			if (Spec.GetDynamicSpecSourceTags().HasTagExact(Tag))
			{
				return Tag;
			}
		}
		return FGameplayTag();
	}
}

FText UELAbilitySystemComponent::FindRefusalReason(const FGameplayAbilitySpec& Spec) const
{
	const UELGameplayAbility* Ability = Cast<UELGameplayAbility>(Spec.Ability);
	const AELHeroCharacter* Hero = Cast<AELHeroCharacter>(GetAvatarActor());
	if (!Ability || !Hero || Spec.IsActive())
	{
		return FText::GetEmpty();
	}
	// In-world reasons (GDD 21.26), the most useful first.
	if (Spec.GetDynamicSpecSourceTags().HasTagExact(ELGameplayTags::InputTagUltimate) && Hero->GetMaxUltimateCharge() > 0.0f
		&& Hero->GetUltimateCharge() < Hero->GetMaxUltimateCharge() && !IsAwakened())
	{
		return FText::Format(NSLOCTEXT("Afterform", "UltimateCharging", "Awakening {0}%"),
			FText::AsNumber(FMath::FloorToInt(100.0f * Hero->GetUltimateCharge() / Hero->GetMaxUltimateCharge())));
	}
	const float Cooldown = GetCooldownRemaining(Ability->GetCooldownTag());
	if (Cooldown > 0.0f)
	{
		const FString Seconds = Cooldown >= 1.0f ? FString::FromInt(FMath::CeilToInt(Cooldown)) : FString::Printf(TEXT("%.1f"), Cooldown);
		return FText::Format(NSLOCTEXT("Afterform", "AbilityCooling", "{0}: ready in {1} s"), Ability->GetDisplayName(), FText::FromString(Seconds));
	}
	if (Hero->GetResource() < Ability->GetResourceCost())
	{
		return FText::Format(NSLOCTEXT("Afterform", "NotEnoughResource", "Not enough {0}"), Hero->GetResourceName());
	}
	if (HasMatchingGameplayTag(ELGameplayTags::StateStunned))
	{
		return NSLOCTEXT("Afterform", "RefusedStunned", "Stunned");
	}
	if (HasMatchingGameplayTag(ELGameplayTags::StateJolted))
	{
		return NSLOCTEXT("Afterform", "RefusedJolted", "Jolted");
	}
	return FText::GetEmpty();
}

void UELAbilitySystemComponent::NoteAbilityPress(const FGameplayAbilitySpec& Spec, bool bStarted, const FText& RefusalBefore)
{
	const UELGameplayAbility* Ability = Cast<UELGameplayAbility>(Spec.Ability);
	const FGameplayTag InputTag = ELAbilityFeedbackRules::FindFeedbackInput(Spec);
	if (!Ability || !InputTag.IsValid() || !GetWorld())
	{
		return;
	}

	FELAbilityFeedback Feedback;
	Feedback.InputTag = InputTag;
	Feedback.Time = GetWorld()->GetTimeSeconds();
	// Did it really do something? It runs, or its cooldown started. A server-only ability pressed on a client is
	// trusted (the server's answer comes later).
	const bool bServerDecides = Ability->GetNetExecutionPolicy() == EGameplayAbilityNetExecutionPolicy::ServerOnly && !IsOwnerActorAuthoritative();
	const bool bDidSomething = bStarted && (Spec.IsActive() || GetCooldownRemaining(Ability->GetCooldownTag()) > 0.0f || bServerDecides
		|| (InputTag == ELGameplayTags::InputTagUltimate && IsAwakened()));
	if (bDidSomething)
	{
		// The dodge is used too often to name it each time; it only speaks when refused.
		if (InputTag == ELGameplayTags::InputTagAbilityOne)
		{
			return;
		}
		Feedback.Text = Ability->GetDisplayName();
	}
	else
	{
		Feedback.bRefused = true;
		const FText Reason = RefusalBefore.IsEmpty() ? FindRefusalReason(Spec) : RefusalBefore;
		Feedback.Text = Reason.IsEmpty() ? Ability->GetFailureHint() : Reason;
	}
	LastAbilityFeedback = Feedback;
}

void UELAbilitySystemComponent::ClearAbilityInput()
{
	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
	InputHeldSpecHandles.Reset();
	DelayedActivations.Reset();
}

void UELAbilitySystemComponent::AbilitySpecInputPressed(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputPressed(Spec);

	// Also tell the server, so ability tasks like WaitInputPress work there too.
	if (Spec.IsActive())
	{
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		const FPredictionKey OriginalKey = Instance ? Instance->GetCurrentActivationInfo().GetActivationPredictionKey() : FPredictionKey();
		InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputPressed, Spec.Handle, OriginalKey);
	}
}

void UELAbilitySystemComponent::AbilitySpecInputReleased(FGameplayAbilitySpec& Spec)
{
	Super::AbilitySpecInputReleased(Spec);

	// Also tell the server, so ability tasks like WaitInputRelease work there too.
	if (Spec.IsActive())
	{
		const UGameplayAbility* Instance = Spec.GetPrimaryInstance();
		const FPredictionKey OriginalKey = Instance ? Instance->GetCurrentActivationInfo().GetActivationPredictionKey() : FPredictionKey();
		InvokeReplicatedEvent(EAbilityGenericReplicatedEvent::InputReleased, Spec.Handle, OriginalKey);
	}
}

FActiveGameplayEffectHandle UELAbilitySystemComponent::ApplyTimedTags(const FGameplayTagContainer& Tags, float Duration, bool bRefreshExisting)
{
	if (!IsOwnerActorAuthoritative() || Tags.IsEmpty() || Duration <= 0.0f)
	{
		return FActiveGameplayEffectHandle();
	}

	if (bRefreshExisting)
	{
		RemoveActiveEffectsWithGrantedTags(Tags);
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UELTimedTagEffect::StaticClass(), 1.0f, MakeEffectContext());
	if (!SpecHandle.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}

	SpecHandle.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDuration, Duration);
	SpecHandle.Data->DynamicGrantedTags.AppendTags(Tags);
	return ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

float UELAbilitySystemComponent::ApplyHitSpecToTarget(const FGameplayEffectSpec& DamageSpec, UAbilitySystemComponent* TargetAbilitySystem, bool bWeakPoint)
{
	if (!IsOwnerActorAuthoritative() || !TargetAbilitySystem)
	{
		return 0.0f;
	}

	bool bFoundHealth = false;
	const float HealthBefore = TargetAbilitySystem->GetGameplayAttributeValue(UELHealthSet::GetHealthAttribute(), bFoundHealth);
	const bool bWasOpen = TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOpen);
	if (bWeakPoint)
	{
		// The damage calculation reads this tag and applies the weak point bonus.
		FGameplayEffectSpec WeakPointSpec(DamageSpec);
		WeakPointSpec.AddDynamicAssetTag(ELGameplayTags::DamageWeakPoint);
		ApplyGameplayEffectSpecToTarget(WeakPointSpec, TargetAbilitySystem);
	}
	else
	{
		ApplyGameplayEffectSpecToTarget(DamageSpec, TargetAbilitySystem);
	}
	const float HealthAfter = TargetAbilitySystem->GetGameplayAttributeValue(UELHealthSet::GetHealthAttribute(), bFoundHealth);
	const float HealthRemoved = FMath::Max(HealthBefore - HealthAfter, 0.0f);

	// Tell our own abilities that the hit landed; magnitude is the health actually removed (0 if blocked or evaded).
	FGameplayEventData Payload;
	Payload.EventTag = ELGameplayTags::EventHitConfirmed;
	Payload.Instigator = GetAvatarActor();
	Payload.Target = TargetAbilitySystem->GetAvatarActor();
	Payload.EventMagnitude = HealthRemoved;
	HandleGameplayEvent(ELGameplayTags::EventHitConfirmed, &Payload);

	// Callisto's Command Target: hits on it by anyone count toward his Command.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateCommandTarget))
	{
		AELCallistoCharacter::NoteHitOnTarget(TargetAbilitySystem->GetAvatarActor());
	}

	// Okin's mark: hits on it earn Authority and feed the shared strike of Rift Command.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateToriaMark))
	{
		AELOkinCharacter::NoteHitOnMark(TargetAbilitySystem->GetAvatarActor(), GetAvatarActor(), HealthRemoved);
	}

	// Frida's Ashen Mark: whoever strikes the enemy gains a small shield.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateAshenMark))
	{
		if (AELHeroCharacter* Striker = Cast<AELHeroCharacter>(GetAvatarActor()))
		{
			Striker->TakeAshenShield();
		}
	}

	if (bWeakPoint && HealthRemoved > 0.0f)
	{
		Payload.EventTag = ELGameplayTags::EventWeakPointHit;
		HandleGameplayEvent(ELGameplayTags::EventWeakPointHit, &Payload);
	}

	// A hero's ultimate charge (GDD 14.2): landed damage, weak points and broken guards fill the Awakening.
	const AELCharacterBase* SourceCharacter = Cast<AELCharacterBase>(GetAvatarActor());
	const bool bHeroSource = SourceCharacter && SourceCharacter->GetTeam() == EELTeam::Heroes;
	if (bHeroSource && !IsAwakened())
	{
		const bool bBrokeGuard = !bWasOpen && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOpen);
		const float Charge = HealthRemoved * ELUltimateRules::ChargePerDamage
			+ (bWeakPoint && HealthRemoved > 0.0f ? ELUltimateRules::ChargePerWeakPoint : 0.0f)
			+ (bBrokeGuard ? ELUltimateRules::ChargePerPostureBreak : 0.0f);
		if (Charge > 0.0f)
		{
			ChangeResource(0.0f, Charge);
		}
	}

	// Constellation Kasken (Gwil's Awakening): damage to a marked enemy carries along the lines of Focus to the others.
	if (HealthRemoved > 0.0f && HasMatchingGameplayTag(ELGameplayTags::StateAwakeningConstellation)
		&& TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateMarked) && !DamageSpec.GetDynamicAssetTags().HasTag(ELGameplayTags::DamageLinked))
	{
		CarryLinkedDamage(TargetAbilitySystem, HealthRemoved * ELUltimateRules::LinkedDamageShare);
	}

	// The feel of the hit on every machine (freeze frames, flash, sparks, camera kick) and the knockback here.
	AELCharacterBase* TargetCharacter = Cast<AELCharacterBase>(TargetAbilitySystem->GetAvatarActor());
	const bool bBrokeGuard = !bWasOpen && TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateOpen);
	const EELImpactWeight Weight = ClassifyImpact(DamageSpec, TargetAbilitySystem, HealthRemoved, bBrokeGuard);
	FVector ImpactPoint = FVector::ZeroVector;
	if (TargetCharacter && Weight != EELImpactWeight::None)
	{
		// The blow comes from the attacker (or from where the damage says it started: a shot's origin).
		const FHitResult* HitResult = DamageSpec.GetContext().GetHitResult();
		const FVector From = DamageSpec.GetContext().HasOrigin() ? DamageSpec.GetContext().GetOrigin()
			: SourceCharacter ? SourceCharacter->GetActorLocation() : TargetCharacter->GetActorLocation() - TargetCharacter->GetActorForwardVector() * 100.0f;
		const FVector Direction = (TargetCharacter->GetActorLocation() - From).GetSafeNormal2D();
		ImpactPoint = HitResult && HitResult->bBlockingHit ? FVector(HitResult->ImpactPoint)
			: TargetCharacter->GetActorLocation() - Direction * TargetCharacter->GetSimpleCollisionRadius() * 0.8f + FVector(0.0f, 0.0f, TargetCharacter->GetSimpleCollisionHalfHeight() * 0.25f);
		ApplyKnockback(TargetCharacter, Direction, Weight, SourceCharacter);
		TargetCharacter->MulticastHitImpact(ImpactPoint, Direction, Weight, bWeakPoint, const_cast<AELCharacterBase*>(SourceCharacter));
	}

	// Hit marker and damage number for the attacking player (GDD 21.2, 21.22: the player must see that the hit landed).
	const APawn* AttackerPawn = Cast<APawn>(GetAvatarActor());
	AELPlayerController* PlayerController = AttackerPawn ? AttackerPawn->GetController<AELPlayerController>() : nullptr;
	if (PlayerController && HealthRemoved > 0.0f)
	{
		PlayerController->ClientNotifyHit(bWeakPoint, HealthRemoved, ImpactPoint, bBrokeGuard, TargetAbilitySystem ? TargetAbilitySystem->GetAvatarActor() : nullptr);
	}
	return HealthRemoved;
}

EELImpactWeight UELAbilitySystemComponent::ClassifyImpact(const FGameplayEffectSpec& DamageSpec, const UAbilitySystemComponent* TargetAbilitySystem, float HealthRemoved, bool bBrokeGuard)
{
	// A dodge leaves nothing to show; a block shows steel sparks; health removed decides the rest.
	if (!TargetAbilitySystem || TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateDodging))
	{
		return EELImpactWeight::None;
	}
	if (HealthRemoved <= 0.0f)
	{
		return TargetAbilitySystem->HasMatchingGameplayTag(ELGameplayTags::StateBlocking) ? EELImpactWeight::Blocked : EELImpactWeight::None;
	}
	if (bBrokeGuard || HealthRemoved >= 40.0f)
	{
		return EELImpactWeight::Crushing;
	}
	if (DamageSpec.GetDynamicAssetTags().HasTag(ELGameplayTags::DamageTypeHeavy) || HealthRemoved >= 22.0f)
	{
		return EELImpactWeight::Heavy;
	}
	return HealthRemoved >= 10.0f ? EELImpactWeight::Medium : EELImpactWeight::Light;
}

void UELAbilitySystemComponent::ApplyKnockback(AELCharacterBase* Target, const FVector& Direction, EELImpactWeight Weight, const AELCharacterBase* Source)
{
	// Heroes keep control (GDD 4.2: the camera and the hit feel must not disrupt control): only enemies are pushed.
	// Bosses, stationary enemies and the dead do not move; a shot from far away pushes half as much.
	AELEnemyCharacter* Enemy = Cast<AELEnemyCharacter>(Target);
	if (!Enemy || !Enemy->IsAlive() || Enemy->IsBoss() || Enemy->IsStationary() || Direction.IsNearlyZero())
	{
		return;
	}
	float Push = 0.0f;
	float Lift = 0.0f;
	switch (Weight)
	{
	case EELImpactWeight::Medium: Push = 450.0f; break;
	case EELImpactWeight::Heavy: Push = 1100.0f; Lift = 350.0f; break;
	case EELImpactWeight::Crushing: Push = 1500.0f; Lift = 450.0f; break;
	default: return;
	}
	if (Source && FVector::Dist(Source->GetActorLocation(), Enemy->GetActorLocation()) > 1500.0f)
	{
		Push *= 0.5f;
		Lift *= 0.5f;
	}
	Enemy->LaunchCharacter(Direction * Push + FVector(0.0f, 0.0f, Lift), true, Lift > 0.0f);
}

bool UELAbilitySystemComponent::IsAwakened() const
{
	return HasMatchingGameplayTag(ELGameplayTags::StateAwakeningChain) || HasMatchingGameplayTag(ELGameplayTags::StateAwakeningConstellation);
}

void UELAbilitySystemComponent::CarryLinkedDamage(UAbilitySystemComponent* FromTarget, float Damage)
{
	const AActor* From = FromTarget ? FromTarget->GetAvatarActor() : nullptr;
	if (!From || Damage <= 0.0f || !GetWorld())
	{
		return;
	}
	for (TActorIterator<AELCharacterBase> It(GetWorld()); It; ++It)
	{
		AELCharacterBase* Other = *It;
		UAbilitySystemComponent* OtherAbilitySystem = Other->GetAbilitySystemComponent();
		if (Other == From || !Other->IsAlive() || !OtherAbilitySystem || !Other->HasGameplayTag(ELGameplayTags::StateMarked)
			|| FVector::Dist(Other->GetActorLocation(), From->GetActorLocation()) > ELUltimateRules::LinkRange)
		{
			continue;
		}
		// The carried part ignores blocks (it travels along the line, not through the guard) and carries no further.
		FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(UELDamageEffect::StaticClass(), 1.0f, MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataDamage, Damage);
			Spec.Data->SetSetByCallerMagnitude(ELGameplayTags::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageTypeUnblockable);
			Spec.Data->AddDynamicAssetTag(ELGameplayTags::DamageLinked);
			ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), OtherAbilitySystem);
		}
	}
}

void UELAbilitySystemComponent::ChangeResource(float ResourceDelta, float UltimateDelta)
{
	if (!IsOwnerActorAuthoritative() || (FMath::IsNearlyZero(ResourceDelta) && FMath::IsNearlyZero(UltimateDelta)))
	{
		return;
	}

	// Poison II+ slows down resource gains (GDD 14.12); spending is never changed.
	if (ResourceDelta > 0.0f)
	{
		ResourceDelta *= UELStatusEffectsComponent::GetResourceGainMultiplier(this);

		// Under Morf, Callisto's banner, resources come half again as fast (not Rice's Heat: for him that is a penalty).
		const AELHeroCharacter* Hero = Cast<AELHeroCharacter>(GetAvatarActor());
		if (Hero && Hero->GetResourcePip() != EELResourcePip::Flame && HasMatchingGameplayTag(ELGameplayTags::StateUnderBanner))
		{
			ResourceDelta *= 1.5f;
		}
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UELResourceChangeEffect::StaticClass(), 1.0f, MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(ELGameplayTags::DataResource, ResourceDelta);
		SpecHandle.Data->SetSetByCallerMagnitude(ELGameplayTags::DataUltimate, UltimateDelta);
		ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

void UELAbilitySystemComponent::Heal(float Amount)
{
	if (!IsOwnerActorAuthoritative() || Amount <= 0.0f)
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UELHealEffect::StaticClass(), 1.0f, MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		// Poison and Weakening III cut healing (together never by more than 55%).
		SpecHandle.Data->SetSetByCallerMagnitude(ELGameplayTags::DataHealing, Amount * UELStatusEffectsComponent::GetHealingMultiplier(this));
		ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

float UELAbilitySystemComponent::GetCooldownRemaining(const FGameplayTag& CooldownTag) const
{
	if (!CooldownTag.IsValid())
	{
		return 0.0f;
	}

	const FGameplayEffectQuery Query = FGameplayEffectQuery::MakeQuery_MatchAnyOwningTags(FGameplayTagContainer(CooldownTag));
	const TArray<float> Remaining = GetActiveEffectsTimeRemaining(Query);
	float Longest = 0.0f;
	for (const float Seconds : Remaining)
	{
		Longest = FMath::Max(Longest, Seconds);
	}
	return Longest;
}

const FGameplayAbilitySpec* UELAbilitySystemComponent::FindAbilitySpecByInputTag(const FGameplayTag& InputTag) const
{
	// A key may carry one ability per mode (Nemo's Vex and Spek): the one of the current mode wins.
	const FGameplayAbilitySpec* First = nullptr;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			const UELGameplayAbility* Ability = Cast<UELGameplayAbility>(Spec.Ability);
			if (!Ability || Ability->IsShownFor(this))
			{
				return &Spec;
			}
			First = First ? First : &Spec;
		}
	}
	return First;
}
