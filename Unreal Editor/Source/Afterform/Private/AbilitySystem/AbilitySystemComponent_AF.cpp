#include "AbilitySystem/AbilitySystemComponent_AF.h"

#include "AbilitySystem/Abilities/GameplayAbility_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "EngineUtils.h"
#include "GameFramework/Pawn.h"
#include "Heroes/Callisto/CallistoCharacter_AF.h"
#include "Heroes/Okin/OkinCharacter_AF.h"

namespace UltimateRules_AF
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

UAbilitySystemComponent_AF::UAbilitySystemComponent_AF()
{
	SetIsReplicatedByDefault(true);
}

void UAbilitySystemComponent_AF::AbilityInputTagPressed(const FGameplayTag& InputTag)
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

void UAbilitySystemComponent_AF::AbilityInputTagReleased(const FGameplayTag& InputTag)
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

void UAbilitySystemComponent_AF::ProcessAbilityInput(float DeltaTime, bool bGamePaused)
{
	TArray<FGameplayAbilitySpecHandle> AbilitiesToActivate;

	// Held inputs: keep starting "while held" abilities.
	for (const FGameplayAbilitySpecHandle& SpecHandle : InputHeldSpecHandles)
	{
		const FGameplayAbilitySpec* Spec = FindAbilitySpecFromHandle(SpecHandle);
		const UGameplayAbility_AF* Ability = Spec ? Cast<UGameplayAbility_AF>(Spec->Ability) : nullptr;
		if (Ability && !Spec->IsActive() && Ability->GetActivationPolicy() == EAbilityActivationPolicy_AF::WhileInputActive)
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
	const float InputDelay = UStatusEffectsComponent_AF::GetInputDelay(this);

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
		else if (const UGameplayAbility_AF* Ability = Cast<UGameplayAbility_AF>(Spec->Ability))
		{
			if (Ability->GetActivationPolicy() == EAbilityActivationPolicy_AF::OnInputTriggered)
			{
				if (InputDelay > 0.0f)
				{
					// The press is heard, but the ability starts late (one wait per ability, repeated presses do not stack).
					if (!DelayedActivations.ContainsByPredicate([&SpecHandle](const FDelayedActivation_AF& Delayed) { return Delayed.Handle == SpecHandle; }))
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

namespace AbilityFeedbackRules_AF
{
	/** Keys whose presses the HUD answers (the attack buttons are pressed too often to talk about each press). */
	static FGameplayTag FindFeedbackInput(const FGameplayAbilitySpec& Spec)
	{
		static const FGameplayTag Keys[] = { GameplayTags_AF::InputTagAbilityOne, GameplayTags_AF::InputTagAbilityTwo, GameplayTags_AF::InputTagAbilityThree,
			GameplayTags_AF::InputTagSpecial, GameplayTags_AF::InputTagUltimate, GameplayTags_AF::InputTagZartAwakening };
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

FText UAbilitySystemComponent_AF::FindRefusalReason(const FGameplayAbilitySpec& Spec) const
{
	const UGameplayAbility_AF* Ability = Cast<UGameplayAbility_AF>(Spec.Ability);
	const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(GetAvatarActor());
	if (!Ability || !Hero || Spec.IsActive())
	{
		return FText::GetEmpty();
	}
	// In-world reasons (GDD 21.26), the most useful first.
	const bool bAwakeningInput = Spec.GetDynamicSpecSourceTags().HasTagExact(GameplayTags_AF::InputTagUltimate)
		|| Spec.GetDynamicSpecSourceTags().HasTagExact(GameplayTags_AF::InputTagZartAwakening);
	if (bAwakeningInput && Hero->GetMaxUltimateCharge() > 0.0f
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
	if (HasMatchingGameplayTag(GameplayTags_AF::StateStunned))
	{
		return NSLOCTEXT("Afterform", "RefusedStunned", "Stunned");
	}
	if (HasMatchingGameplayTag(GameplayTags_AF::StateJolted))
	{
		return NSLOCTEXT("Afterform", "RefusedJolted", "Jolted");
	}
	// A stance or a dodge of the hero's own holds the key back (found by the hero audit, 2026-11-09): say so instead of a
	// vague "can't use that now".
	const FGameplayTagContainer& Blocked = Ability->GetActivationBlockedTagsForHint();
	if (Blocked.HasTagExact(GameplayTags_AF::StateBlocking) && HasMatchingGameplayTag(GameplayTags_AF::StateBlocking))
	{
		return NSLOCTEXT("Afterform", "RefusedGuarding", "Not while holding a stance");
	}
	if (Blocked.HasTagExact(GameplayTags_AF::StateDodging) && HasMatchingGameplayTag(GameplayTags_AF::StateDodging))
	{
		return NSLOCTEXT("Afterform", "RefusedDodging", "Not while dodging");
	}
	return FText::GetEmpty();
}

void UAbilitySystemComponent_AF::NoteAbilityPress(const FGameplayAbilitySpec& Spec, bool bStarted, const FText& RefusalBefore)
{
	const UGameplayAbility_AF* Ability = Cast<UGameplayAbility_AF>(Spec.Ability);
	const FGameplayTag InputTag = AbilityFeedbackRules_AF::FindFeedbackInput(Spec);
	if (!Ability || !InputTag.IsValid() || !GetWorld())
	{
		return;
	}

	FAbilityFeedback_AF Feedback;
	Feedback.InputTag = InputTag;
	Feedback.Time = GetWorld()->GetTimeSeconds();
	// Did it really do something? It runs, or its cooldown started. A server-only ability pressed on a client is
	// trusted (the server's answer comes later).
	const bool bServerDecides = Ability->GetNetExecutionPolicy() == EGameplayAbilityNetExecutionPolicy::ServerOnly && !IsOwnerActorAuthoritative();
	const bool bDidSomething = bStarted && (Spec.IsActive() || GetCooldownRemaining(Ability->GetCooldownTag()) > 0.0f || bServerDecides
		|| ((InputTag == GameplayTags_AF::InputTagUltimate || InputTag == GameplayTags_AF::InputTagZartAwakening) && IsAwakened()));
	if (bDidSomething)
	{
		// The dodge is used too often to name it each time; it only speaks when refused.
		if (InputTag == GameplayTags_AF::InputTagAbilityOne)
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

void UAbilitySystemComponent_AF::ClearAbilityInput()
{
	InputPressedSpecHandles.Reset();
	InputReleasedSpecHandles.Reset();
	InputHeldSpecHandles.Reset();
	DelayedActivations.Reset();
}

void UAbilitySystemComponent_AF::AbilitySpecInputPressed(FGameplayAbilitySpec& Spec)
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

void UAbilitySystemComponent_AF::AbilitySpecInputReleased(FGameplayAbilitySpec& Spec)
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

FActiveGameplayEffectHandle UAbilitySystemComponent_AF::ApplyTimedTags(const FGameplayTagContainer& Tags, float Duration, bool bRefreshExisting)
{
	if (!IsOwnerActorAuthoritative() || Tags.IsEmpty() || Duration <= 0.0f)
	{
		return FActiveGameplayEffectHandle();
	}

	if (bRefreshExisting)
	{
		RemoveActiveEffectsWithGrantedTags(Tags);
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UTimedTagEffect_AF::StaticClass(), 1.0f, MakeEffectContext());
	if (!SpecHandle.IsValid())
	{
		return FActiveGameplayEffectHandle();
	}

	SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDuration, Duration);
	SpecHandle.Data->DynamicGrantedTags.AppendTags(Tags);
	return ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
}

float UAbilitySystemComponent_AF::ApplyHitSpecToTarget(const FGameplayEffectSpec& DamageSpec, UAbilitySystemComponent* TargetAbilitySystem, bool bWeakPoint)
{
	if (!IsOwnerActorAuthoritative() || !TargetAbilitySystem)
	{
		return 0.0f;
	}

	bool bFoundHealth = false;
	const float HealthBefore = TargetAbilitySystem->GetGameplayAttributeValue(UHealthSet_AF::GetHealthAttribute(), bFoundHealth);
	const bool bWasOpen = TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOpen);
	if (bWeakPoint)
	{
		// The damage calculation reads this tag and applies the weak point bonus.
		FGameplayEffectSpec WeakPointSpec(DamageSpec);
		WeakPointSpec.AddDynamicAssetTag(GameplayTags_AF::DamageWeakPoint);
		ApplyGameplayEffectSpecToTarget(WeakPointSpec, TargetAbilitySystem);
	}
	else
	{
		ApplyGameplayEffectSpecToTarget(DamageSpec, TargetAbilitySystem);
	}
	const float HealthAfter = TargetAbilitySystem->GetGameplayAttributeValue(UHealthSet_AF::GetHealthAttribute(), bFoundHealth);
	const float HealthRemoved = FMath::Max(HealthBefore - HealthAfter, 0.0f);

	// Tell our own abilities that the hit landed; magnitude is the health actually removed (0 if blocked or evaded).
	FGameplayEventData Payload;
	Payload.EventTag = GameplayTags_AF::EventHitConfirmed;
	Payload.Instigator = GetAvatarActor();
	Payload.Target = TargetAbilitySystem->GetAvatarActor();
	Payload.EventMagnitude = HealthRemoved;
	HandleGameplayEvent(GameplayTags_AF::EventHitConfirmed, &Payload);

	// Callisto's Command Target: hits on it by anyone count toward his Command.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateCommandTarget))
	{
		ACallistoCharacter_AF::NoteHitOnTarget(TargetAbilitySystem->GetAvatarActor());
	}

	// Okin's mark: hits on it earn Authority and feed the shared strike of Rift Command.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateToriaMark))
	{
		AOkinCharacter_AF::NoteHitOnMark(TargetAbilitySystem->GetAvatarActor(), GetAvatarActor(), HealthRemoved);
	}

	// Frida's Ashen Mark: whoever strikes the enemy gains a small shield.
	if (HealthRemoved > 0.0f && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAshenMark))
	{
		if (AHeroCharacter_AF* Striker = Cast<AHeroCharacter_AF>(GetAvatarActor()))
		{
			Striker->TakeAshenShield();
		}
	}

	if (bWeakPoint && HealthRemoved > 0.0f)
	{
		Payload.EventTag = GameplayTags_AF::EventWeakPointHit;
		HandleGameplayEvent(GameplayTags_AF::EventWeakPointHit, &Payload);
	}

	// A hero's ultimate charge (GDD 14.2): landed damage, weak points and broken guards fill the Awakening.
	const ACharacterBase_AF* SourceCharacter = Cast<ACharacterBase_AF>(GetAvatarActor());
	const bool bHeroSource = SourceCharacter && SourceCharacter->GetTeam() == ETeam_AF::Heroes;
	if (bHeroSource && !IsAwakened())
	{
		const bool bBrokeGuard = !bWasOpen && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOpen);
		const float Charge = HealthRemoved * UltimateRules_AF::ChargePerDamage
			+ (bWeakPoint && HealthRemoved > 0.0f ? UltimateRules_AF::ChargePerWeakPoint : 0.0f)
			+ (bBrokeGuard ? UltimateRules_AF::ChargePerPostureBreak : 0.0f);
		if (Charge > 0.0f)
		{
			ChangeResource(0.0f, Charge);
		}
	}

	// Constellation Kasken (Gwil's Awakening): damage to a marked enemy carries along the lines of Focus to the others.
	if (HealthRemoved > 0.0f && HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningConstellation)
		&& TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateMarked) && !DamageSpec.GetDynamicAssetTags().HasTag(GameplayTags_AF::DamageLinked))
	{
		CarryLinkedDamage(TargetAbilitySystem, HealthRemoved * UltimateRules_AF::LinkedDamageShare);
	}

	// The feel of the hit on every machine (freeze frames, flash, sparks, camera kick) and the knockback here.
	ACharacterBase_AF* TargetCharacter = Cast<ACharacterBase_AF>(TargetAbilitySystem->GetAvatarActor());
	const bool bBrokeGuard = !bWasOpen && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateOpen);
	const EImpactWeight_AF Weight = ClassifyImpact(DamageSpec, TargetAbilitySystem, HealthRemoved, bBrokeGuard);
	FVector ImpactPoint = FVector::ZeroVector;
	if (TargetCharacter && Weight != EImpactWeight_AF::None)
	{
		// The blow comes from the attacker (or from where the damage says it started: a shot's origin).
		const FHitResult* HitResult = DamageSpec.GetContext().GetHitResult();
		const FVector From = DamageSpec.GetContext().HasOrigin() ? DamageSpec.GetContext().GetOrigin()
			: SourceCharacter ? SourceCharacter->GetActorLocation() : TargetCharacter->GetActorLocation() - TargetCharacter->GetActorForwardVector() * 100.0f;
		const FVector Direction = (TargetCharacter->GetActorLocation() - From).GetSafeNormal2D();
		ImpactPoint = HitResult && HitResult->bBlockingHit ? FVector(HitResult->ImpactPoint)
			: TargetCharacter->GetActorLocation() - Direction * TargetCharacter->GetSimpleCollisionRadius() * 0.8f + FVector(0.0f, 0.0f, TargetCharacter->GetSimpleCollisionHalfHeight() * 0.25f);
		ApplyKnockback(TargetCharacter, Direction, Weight, SourceCharacter);
		TargetCharacter->MulticastHitImpact(ImpactPoint, Direction, Weight, bWeakPoint, const_cast<ACharacterBase_AF*>(SourceCharacter));
	}

	// Hit marker and damage number for the attacking player (GDD 21.2, 21.22: the player must see that the hit landed).
	const APawn* AttackerPawn = Cast<APawn>(GetAvatarActor());
	APlayerController_AF* PlayerController = AttackerPawn ? AttackerPawn->GetController<APlayerController_AF>() : nullptr;
	if (PlayerController && HealthRemoved > 0.0f)
	{
		PlayerController->ClientNotifyHit(bWeakPoint, HealthRemoved, ImpactPoint, bBrokeGuard, TargetAbilitySystem ? TargetAbilitySystem->GetAvatarActor() : nullptr);
	}
	return HealthRemoved;
}

EImpactWeight_AF UAbilitySystemComponent_AF::ClassifyImpact(const FGameplayEffectSpec& DamageSpec, const UAbilitySystemComponent* TargetAbilitySystem, float HealthRemoved, bool bBrokeGuard)
{
	// A dodge leaves nothing to show; a block shows steel sparks; health removed decides the rest.
	if (!TargetAbilitySystem || TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateDodging))
	{
		return EImpactWeight_AF::None;
	}
	if (HealthRemoved <= 0.0f)
	{
		return TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateBlocking) ? EImpactWeight_AF::Blocked : EImpactWeight_AF::None;
	}
	if (bBrokeGuard || HealthRemoved >= 40.0f)
	{
		return EImpactWeight_AF::Crushing;
	}
	if (DamageSpec.GetDynamicAssetTags().HasTag(GameplayTags_AF::DamageTypeHeavy) || HealthRemoved >= 22.0f)
	{
		return EImpactWeight_AF::Heavy;
	}
	return HealthRemoved >= 10.0f ? EImpactWeight_AF::Medium : EImpactWeight_AF::Light;
}

void UAbilitySystemComponent_AF::ApplyKnockback(ACharacterBase_AF* Target, const FVector& Direction, EImpactWeight_AF Weight, const ACharacterBase_AF* Source)
{
	// Heroes keep control (GDD 4.2: the camera and the hit feel must not disrupt control): only enemies are pushed.
	// Bosses, stationary enemies and the dead do not move; a shot from far away pushes half as much.
	AEnemyCharacter_AF* Enemy = Cast<AEnemyCharacter_AF>(Target);
	if (!Enemy || !Enemy->IsAlive() || Enemy->IsBoss() || Enemy->IsStationary() || Direction.IsNearlyZero())
	{
		return;
	}
	float Push = 0.0f;
	float Lift = 0.0f;
	switch (Weight)
	{
	case EImpactWeight_AF::Medium: Push = 450.0f; break;
	case EImpactWeight_AF::Heavy: Push = 1100.0f; Lift = 350.0f; break;
	case EImpactWeight_AF::Crushing: Push = 1500.0f; Lift = 450.0f; break;
	default: return;
	}
	if (Source && FVector::Dist(Source->GetActorLocation(), Enemy->GetActorLocation()) > 1500.0f)
	{
		Push *= 0.5f;
		Lift *= 0.5f;
	}
	Enemy->LaunchCharacter(Direction * Push + FVector(0.0f, 0.0f, Lift), true, Lift > 0.0f);
}

bool UAbilitySystemComponent_AF::IsAwakened() const
{
	// Any hero's Awakening: every one of them is a tag under State.Awakening (until 2026-11-09 only Hans's and Gwil's were
	// asked here, so the other ten heroes kept gaining charge during their Awakening and the HUD called a cast Awakening a refusal).
	static const FGameplayTag Awakening = FGameplayTag::RequestGameplayTag(TEXT("State.Awakening"));
	return HasMatchingGameplayTag(Awakening);
}

void UAbilitySystemComponent_AF::CarryLinkedDamage(UAbilitySystemComponent* FromTarget, float Damage)
{
	const AActor* From = FromTarget ? FromTarget->GetAvatarActor() : nullptr;
	if (!From || Damage <= 0.0f || !GetWorld())
	{
		return;
	}
	for (TActorIterator<ACharacterBase_AF> It(GetWorld()); It; ++It)
	{
		ACharacterBase_AF* Other = *It;
		UAbilitySystemComponent* OtherAbilitySystem = Other->GetAbilitySystemComponent();
		if (Other == From || !Other->IsAlive() || !OtherAbilitySystem || !Other->HasGameplayTag(GameplayTags_AF::StateMarked)
			|| FVector::Dist(Other->GetActorLocation(), From->GetActorLocation()) > UltimateRules_AF::LinkRange)
		{
			continue;
		}
		// The carried part ignores blocks (it travels along the line, not through the guard) and carries no further.
		FGameplayEffectSpecHandle Spec = MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, MakeEffectContext());
		if (Spec.IsValid())
		{
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
			Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, 0.0f);
			Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageTypeUnblockable);
			Spec.Data->AddDynamicAssetTag(GameplayTags_AF::DamageLinked);
			ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), OtherAbilitySystem);
		}
	}
}

void UAbilitySystemComponent_AF::ChangeResource(float ResourceDelta, float UltimateDelta)
{
	if (!IsOwnerActorAuthoritative() || (FMath::IsNearlyZero(ResourceDelta) && FMath::IsNearlyZero(UltimateDelta)))
	{
		return;
	}

	// Poison II+ slows down resource gains (GDD 14.12); spending is never changed.
	if (ResourceDelta > 0.0f)
	{
		ResourceDelta *= UStatusEffectsComponent_AF::GetResourceGainMultiplier(this);

		// Under Morf, Callisto's banner, resources come half again as fast (not Rice's Heat: for him that is a penalty).
		const AHeroCharacter_AF* Hero = Cast<AHeroCharacter_AF>(GetAvatarActor());
		if (Hero && Hero->GetResourcePip() != EResourcePip_AF::Flame && HasMatchingGameplayTag(GameplayTags_AF::StateUnderBanner))
		{
			ResourceDelta *= 1.5f;
		}
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UResourceChangeEffect_AF::StaticClass(), 1.0f, MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataResource, ResourceDelta);
		SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataUltimate, UltimateDelta);
		ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

void UAbilitySystemComponent_AF::Heal(float Amount)
{
	if (!IsOwnerActorAuthoritative() || Amount <= 0.0f)
	{
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingSpec(UHealEffect_AF::StaticClass(), 1.0f, MakeEffectContext());
	if (SpecHandle.IsValid())
	{
		// Poison and Weakening III cut healing (together never by more than 55%).
		SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataHealing, Amount * UStatusEffectsComponent_AF::GetHealingMultiplier(this));
		ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get());
	}
}

float UAbilitySystemComponent_AF::GetCooldownRemaining(const FGameplayTag& CooldownTag) const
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

const FGameplayAbilitySpec* UAbilitySystemComponent_AF::FindAbilitySpecByInputTag(const FGameplayTag& InputTag) const
{
	// A key may carry one ability per mode (Nemo's Vex and Spek): the one of the current mode wins.
	const FGameplayAbilitySpec* First = nullptr;
	for (const FGameplayAbilitySpec& Spec : GetActivatableAbilities())
	{
		if (Spec.Ability && Spec.GetDynamicSpecSourceTags().HasTagExact(InputTag))
		{
			const UGameplayAbility_AF* Ability = Cast<UGameplayAbility_AF>(Spec.Ability);
			if (!Ability || Ability->IsShownFor(this))
			{
				return &Spec;
			}
			First = First ? First : &Spec;
		}
	}
	return First;
}
