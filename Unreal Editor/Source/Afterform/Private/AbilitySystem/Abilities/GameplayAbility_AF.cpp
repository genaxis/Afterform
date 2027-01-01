#include "AbilitySystem/Abilities/GameplayAbility_AF.h"

#include "AbilitySystemBlueprintLibrary.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterBase_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "DrawDebugHelpers.h"
#include "Engine/OverlapResult.h"
#include "EngineUtils.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"

bool UGameplayAbility_AF::GetAimViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	const ACharacterBase_AF* Character = GetELCharacter();
	if (!Character)
	{
		return false;
	}

	// For a player this is the camera; on the server it is the camera position the client last reported.
	if (const AController* Controller = Character->GetController())
	{
		Controller->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}

	Character->GetActorEyesViewPoint(OutLocation, OutRotation);
	return true;
}

UGameplayAbility_AF::UGameplayAbility_AF()
{
	// One instance per actor: abilities can keep state (combo step, timers) between activations.
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;

	// The owning client starts the ability immediately (responsive), the server confirms it.
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;

	// Nobody acts while dead, stunned or in Soul Form. Soul Form abilities will override this list.
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateDead);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateStunned);
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateSoul);

	// A Shock jolt: for a fraction of a second no action starts (GDD 14.12, Shock I: micro-delays before actions).
	ActivationBlockedTags.AddTag(GameplayTags_AF::StateJolted);
}

void UGameplayAbility_AF::TryActivateOnSpawn(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec) const
{
	if (ActivationPolicy != EAbilityActivationPolicy_AF::OnSpawn || !ActorInfo || Spec.IsActive())
	{
		return;
	}

	UAbilitySystemComponent* AbilitySystem = ActorInfo->AbilitySystemComponent.Get();
	if (AbilitySystem && ActorInfo->AvatarActor.IsValid() && ActorInfo->IsNetAuthority())
	{
		AbilitySystem->TryActivateAbility(Spec.Handle);
	}
}

void UGameplayAbility_AF::OnGiveAbility(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnGiveAbility(ActorInfo, Spec);
	TryActivateOnSpawn(ActorInfo, Spec);
}

void UGameplayAbility_AF::OnAvatarSet(const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilitySpec& Spec)
{
	Super::OnAvatarSet(ActorInfo, Spec);
	TryActivateOnSpawn(ActorInfo, Spec);
}

bool UGameplayAbility_AF::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}

	// A key shorted out in the Amber Domain stays locked for a few seconds.
	const AHeroCharacter_AF* Hero = ActorInfo ? Cast<AHeroCharacter_AF>(ActorInfo->AvatarActor.Get()) : nullptr;
	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	const FGameplayAbilitySpec* Spec = AbilitySystem ? AbilitySystem->FindAbilitySpecFromHandle(Handle) : nullptr;
	if (Hero && Spec)
	{
		for (const FGameplayTag& Tag : Spec->GetDynamicSpecSourceTags())
		{
			const int32 Slot = AHeroCharacter_AF::GetOverloadSlot(Tag);
			if (Slot != INDEX_NONE && Hero->IsSlotLocked(Slot))
			{
				return false;
			}
		}
	}
	return true;
}

bool UGameplayAbility_AF::IsFreeForDebug(const FGameplayAbilityActorInfo* ActorInfo)
{
	// Debug "no cooldowns, no costs" (F1 panel, Afterform.Debug.Free) applies to heroes only.
	const AHeroCharacter_AF* Hero = ActorInfo ? Cast<AHeroCharacter_AF>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Hero && UDebugSubsystem_AF::AreAbilitiesFree(Hero);
}

bool UGameplayAbility_AF::CheckCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (IsFreeForDebug(ActorInfo))
	{
		return true;
	}
	if (!Super::CheckCost(Handle, ActorInfo, OptionalRelevantTags))
	{
		return false;
	}

	if (ResourceCost <= 0.0f)
	{
		return true;
	}

	const UAbilitySystemComponent* AbilitySystem = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr;
	bool bFound = false;
	const float CurrentResource = AbilitySystem ? AbilitySystem->GetGameplayAttributeValue(UResourceSet_AF::GetResourceAttribute(), bFound) : 0.0f;
	return bFound && CurrentResource >= ResourceCost;
}

void UGameplayAbility_AF::ApplyCost(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (IsFreeForDebug(ActorInfo))
	{
		return;
	}
	Super::ApplyCost(Handle, ActorInfo, ActivationInfo);

	if (ResourceCost > 0.0f && ActorInfo && ActorInfo->IsNetAuthority())
	{
		if (UAbilitySystemComponent_AF* AbilitySystem = Cast<UAbilitySystemComponent_AF>(ActorInfo->AbilitySystemComponent.Get()))
		{
			AbilitySystem->ChangeResource(-ResourceCost);
		}
	}
}

const FGameplayTagContainer* UGameplayAbility_AF::GetCooldownTags() const
{
	if (!CooldownTag.IsValid())
	{
		return Super::GetCooldownTags();
	}

	if (!CooldownTagContainer.HasTagExact(CooldownTag))
	{
		CooldownTagContainer.Reset();
		CooldownTagContainer.AddTag(CooldownTag);
	}
	return &CooldownTagContainer;
}

void UGameplayAbility_AF::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (IsFreeForDebug(ActorInfo))
	{
		return;
	}
	if (CooldownDuration <= 0.0f || !CooldownTag.IsValid())
	{
		Super::ApplyCooldown(Handle, ActorInfo, ActivationInfo);
		return;
	}

	FGameplayEffectSpecHandle SpecHandle = MakeOutgoingGameplayEffectSpec(Handle, ActorInfo, ActivationInfo, UTimedTagEffect_AF::StaticClass(), GetAbilityLevel(Handle, ActorInfo));
	if (SpecHandle.IsValid())
	{
		// After a Shock stun abilities recover slower (Shock III: cooldowns +30%, the cap of cooldown penalties).
		const float Multiplier = UStatusEffectsComponent_AF::GetCooldownMultiplier(ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr);
		SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDuration, CooldownDuration * Multiplier);
		SpecHandle.Data->DynamicGrantedTags.AddTag(CooldownTag);
		ApplyGameplayEffectSpecToOwner(Handle, ActorInfo, ActivationInfo, SpecHandle);
	}
}

ACharacterBase_AF* UGameplayAbility_AF::GetELCharacter() const
{
	return CurrentActorInfo ? Cast<ACharacterBase_AF>(CurrentActorInfo->AvatarActor.Get()) : nullptr;
}

UAbilitySystemComponent_AF* UGameplayAbility_AF::GetELAbilitySystem() const
{
	return CurrentActorInfo ? Cast<UAbilitySystemComponent_AF>(CurrentActorInfo->AbilitySystemComponent.Get()) : nullptr;
}

bool UGameplayAbility_AF::OwnerHasTag(FGameplayTag Tag) const
{
	const UAbilitySystemComponent* AbilitySystem = GetELAbilitySystem();
	return AbilitySystem && Tag.IsValid() && AbilitySystem->HasMatchingGameplayTag(Tag);
}

bool UGameplayAbility_AF::ApplyHitToTarget(AActor* Target, const FHitParameters_AF& Hit) const
{
	UAbilitySystemComponent_AF* SourceAbilitySystem = GetELAbilitySystem();
	AActor* Avatar = GetAvatarActorFromActorInfo();
	if (!SourceAbilitySystem || !Avatar || !Target || !CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return false;
	}

	UAbilitySystemComponent* TargetAbilitySystem = UAbilitySystemBlueprintLibrary::GetAbilitySystemComponent(Target);
	if (!TargetAbilitySystem)
	{
		return false;
	}

	// The origin lets the damage calculation know where the hit came from (needed for blocking).
	FGameplayEffectContextHandle Context = MakeEffectContext(CurrentSpecHandle, CurrentActorInfo);
	Context.AddOrigin(Avatar->GetActorLocation());

	FGameplayEffectSpecHandle SpecHandle = SourceAbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), GetAbilityLevel(), Context);
	if (!SpecHandle.IsValid())
	{
		return false;
	}

	SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Hit.Damage);
	SpecHandle.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, Hit.PostureDamage);
	if (Hit.DamageType.IsValid())
	{
		SpecHandle.Data->AddDynamicAssetTag(Hit.DamageType);
	}

	SourceAbilitySystem->ApplyHitSpecToTarget(*SpecHandle.Data.Get(), TargetAbilitySystem, false);

	// Grace of the Fall (Hans's Awakening): every hit on an enemy inside the chain zone adds Fracture.
	if (SourceAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateAwakeningChain) && TargetAbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::StateChainBound))
	{
		if (ACharacterBase_AF* TargetCharacter = Cast<ACharacterBase_AF>(Target))
		{
			TargetCharacter->AddFracture(1);
		}
	}
	return true;
}

void UGameplayAbility_AF::PlaySwingEverywhere(float Duration, float ArcDegrees, bool bHeavy) const
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character)
	{
		return;
	}
	if (Character->IsLocallyControlled())
	{
		Character->PlayWeaponSwing(Duration, ArcDegrees, bHeavy);
	}
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		Character->MulticastPlayWeaponSwing(Duration, ArcDegrees, bHeavy);
	}
}

TArray<AActor*> UGameplayAbility_AF::FindTargetsAlongLine(const FVector& Start, const FVector& Direction, float Length, float Width, int32 MaxTargets) const
{
	TArray<TPair<float, AActor*>> Found;
	const ACharacterBase_AF* Self = GetELCharacter();
	if (!Self)
	{
		return TArray<AActor*>();
	}
	const FVector Along = Direction.GetSafeNormal2D();
	for (TActorIterator<ACharacterBase_AF> It(Self->GetWorld()); It; ++It)
	{
		ACharacterBase_AF* Other = *It;
		if (!Other->IsAlive() || !Self->IsHostileTo(Other))
		{
			continue;
		}
		// How far along the path and how far to its side (both on the ground plane).
		const FVector Offset = Other->GetActorLocation() - Start;
		const FVector Flat(Offset.X, Offset.Y, 0.0f);
		const float Distance = FVector::DotProduct(Flat, Along);
		const float Side = FMath::Abs(FVector::CrossProduct(Along, Flat).Z);
		const float Radius = Other->GetSimpleCollisionRadius();
		if (Distance >= -Radius && Distance <= Length + Radius && Side <= Width + Radius && FMath::Abs(Offset.Z) <= 600.0f)
		{
			Found.Emplace(Distance, Other);
		}
	}
	Found.Sort([](const TPair<float, AActor*>& A, const TPair<float, AActor*>& B) { return A.Key < B.Key; });
	TArray<AActor*> Result;
	for (const TPair<float, AActor*>& Entry : Found)
	{
		if (Result.Num() >= MaxTargets)
		{
			break;
		}
		Result.Add(Entry.Value);
	}
	return Result;
}

int32 UGameplayAbility_AF::StrikeAlongLine(const FVector& Start, const FVector& Direction, float Length, float Width, int32 MaxTargets, const FHitParameters_AF& Hit) const
{
	if (!CurrentActorInfo || !CurrentActorInfo->IsNetAuthority())
	{
		return 0;
	}
	const TArray<AActor*> Targets = FindTargetsAlongLine(Start, Direction, Length, Width, MaxTargets);
	for (AActor* Target : Targets)
	{
		ApplyHitToTarget(Target, Hit);
	}
	return Targets.Num();
}

bool UGameplayAbility_AF::IsShownFor(const UAbilitySystemComponent* AbilitySystem) const
{
	return !AbilitySystem || (AbilitySystem->HasAllMatchingGameplayTags(ActivationRequiredTags) && !AbilitySystem->HasAnyMatchingGameplayTags(HiddenInModes));
}

void UGameplayAbility_AF::PlayMotionEverywhere(FName Clip, float Duration, bool bHoldLastFrame) const
{
	ACharacterBase_AF* Character = GetELCharacter();
	if (!Character)
	{
		return;
	}
	if (Character->IsLocallyControlled())
	{
		Character->PlayMotion(Clip, Duration, bHoldLastFrame);
	}
	if (CurrentActorInfo && CurrentActorInfo->IsNetAuthority())
	{
		// A server-only ability never ran on the owner's machine: the owner needs the multicast too.
		const bool bOwnerPlayedIt = GetNetExecutionPolicy() != EGameplayAbilityNetExecutionPolicy::ServerOnly;
		Character->MulticastPlayMotion(Clip, Duration, bHoldLastFrame, bOwnerPlayedIt);
	}
}

TArray<AActor*> UGameplayAbility_AF::FindTargetsAround(float Radius, int32 MaxTargets) const
{
	TArray<AActor*> Result;
	const ACharacterBase_AF* Owner = GetELCharacter();
	if (!Owner || MaxTargets <= 0)
	{
		return Result;
	}
	const FVector Origin = Owner->GetActorLocation();
	DrawAttackAreaForDebug(Origin, Radius, true);
	for (TActorIterator<ACharacterBase_AF> It(Owner->GetWorld()); It; ++It)
	{
		if (*It != Owner && It->IsAlive() && Owner->IsHostileTo(*It) && FVector::Dist2D(It->GetActorLocation(), Origin) <= Radius + It->GetSimpleCollisionRadius())
		{
			Result.Add(*It);
		}
	}
	Result.Sort([Origin](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
	});
	if (Result.Num() > MaxTargets)
	{
		Result.SetNum(MaxTargets);
	}
	return Result;
}

void UGameplayAbility_AF::DrawAttackAreaForDebug(const FVector& Center, float Radius, bool bFlatCircle) const
{
#if ENABLE_DRAW_DEBUG
	// Debug (F1 panel, Afterform.Debug.HeroAreas): the area a hero's hit was checked in, cold cyan, for half a second.
	const ACharacterBase_AF* Owner = GetELCharacter();
	if (!Owner || !Cast<AHeroCharacter_AF>(Owner) || !UDebugSubsystem_AF::AreHeroAttackAreasShown(Owner))
	{
		return;
	}
	const FColor Color(60, 230, 255);
	if (bFlatCircle)
	{
		// A ring around the hero at its feet (blows all around: Sundering).
		const FVector Feet = Center - FVector(0.0f, 0.0f, Owner->GetSimpleCollisionHalfHeight() - 10.0f);
		DrawDebugCircle(Owner->GetWorld(), Feet, Radius, 48, Color, false, 0.5f, 0, 12.0f, FVector(1.0f, 0.0f, 0.0f), FVector(0.0f, 1.0f, 0.0f), false);
	}
	else
	{
		DrawDebugSphere(Owner->GetWorld(), Center, Radius, 20, Color, false, 0.5f, 0, 6.0f);
	}
#endif
}

TArray<AActor*> UGameplayAbility_AF::FindTargetsInArc(float Range, float ArcDegrees, float CenterYaw, float HeightReach, int32 MaxTargets, const TArray<AActor*>& Exclude) const
{
	TArray<AActor*> Result;
	const ACharacterBase_AF* Owner = GetELCharacter();
	if (!Owner || MaxTargets <= 0)
	{
		return Result;
	}
	DrawAttackArcForDebug(Range, ArcDegrees, CenterYaw);

	// Colliders (2026-11-02): the strike is a blade-shaped box that sweeps the arc in steps of a few
	// degrees, and only the bodies its box really touches are hit (their capsules, at their height: a low enemy under a high
	// swing or a hero in the air above it is missed). The blade starts at the owner's middle, so an enemy pressed against the owner is hit too.
	const FVector Origin = Owner->GetActorLocation();
	const FVector Center = Owner->GetActorForwardVector().GetSafeNormal2D().RotateAngleAxis(CenterYaw, FVector::UpVector);
	const float Inner = 0.0f;
	const float Length = FMath::Max(Range - Inner, 10.0f);
	const int32 Steps = FMath::Max(1, FMath::CeilToInt(FMath::Min(ArcDegrees, 360.0f) / 8.0f));
	const float StepDegrees = FMath::Min(ArcDegrees, 360.0f) / Steps;
	// Half the blade's width closes the gap between two neighbouring boxes at the far end.
	const float HalfWidth = FMath::Max(60.0f, Range * FMath::Tan(FMath::DegreesToRadians(StepDegrees * 0.5f)) + 20.0f);
	const FCollisionShape Blade = FCollisionShape::MakeBox(FVector(Length * 0.5f, HalfWidth, FMath::Max(HeightReach, 50.0f)));
	FCollisionQueryParams Query(SCENE_QUERY_STAT(MeleeBlade_AF), false, Owner);
	TSet<ACharacterBase_AF*> Touched;
	for (int32 Step = 0; Step <= Steps; ++Step)
	{
		const float Yaw = ArcDegrees >= 360.0f && Step == Steps ? 0.0f : -ArcDegrees * 0.5f + Step * StepDegrees;
		const FVector Along = Center.RotateAngleAxis(Yaw, FVector::UpVector);
		const FQuat Turn = Along.ToOrientationQuat();
		TArray<FOverlapResult> Overlaps;
		Owner->GetWorld()->OverlapMultiByObjectType(Overlaps, Origin + Along * (Inner + Length * 0.5f), Turn, FCollisionObjectQueryParams(ECC_Pawn), Blade, Query);
		for (const FOverlapResult& Overlap : Overlaps)
		{
			ACharacterBase_AF* Candidate = Cast<ACharacterBase_AF>(Overlap.GetActor());
			if (Candidate && Candidate != Owner && Candidate->IsAlive() && Owner->IsHostileTo(Candidate) && !Exclude.Contains(Candidate))
			{
				Touched.Add(Candidate);
			}
		}
	}
	Result.Append(Touched.Array());
	Result.Sort([Origin](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
	});
	if (Result.Num() > MaxTargets)
	{
		Result.SetNum(MaxTargets);
	}
	return Result;
}

void UGameplayAbility_AF::TurnTowardBestTarget(float Range, float MaxAngle) const
{
	ACharacterBase_AF* Owner = GetELCharacter();
	if (!Owner)
	{
		return;
	}
	const FVector Origin = Owner->GetActorLocation();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const ACharacterBase_AF* Best = nullptr;
	float BestScore = TNumericLimits<float>::Max();
	for (TActorIterator<ACharacterBase_AF> It(Owner->GetWorld()); It; ++It)
	{
		const ACharacterBase_AF* Candidate = *It;
		if (Candidate == Owner || !Candidate->IsAlive() || !Owner->IsHostileTo(Candidate))
		{
			continue;
		}
		const FVector ToCandidate = Candidate->GetActorLocation() - Origin;
		const float Distance = ToCandidate.Size2D() - Candidate->GetSimpleCollisionRadius();
		const float Angle = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Forward, ToCandidate.GetSafeNormal2D()), -1.0f, 1.0f)));
		if (Distance > Range || Angle > MaxAngle)
		{
			continue;
		}
		// Prefer the one nearest to the line of the attack, then the closer one.
		const float Score = Angle * 10.0f + FMath::Max(Distance, 0.0f) * 0.05f;
		if (Score < BestScore)
		{
			BestScore = Score;
			Best = Candidate;
		}
	}
	if (Best)
	{
		Owner->FaceLocation(Best->GetActorLocation());
	}
}

void UGameplayAbility_AF::DrawAttackArcForDebug(float Range, float ArcDegrees, float CenterYaw) const
{
#if ENABLE_DRAW_DEBUG
	const ACharacterBase_AF* Owner = GetELCharacter();
	if (!Owner || !Cast<AHeroCharacter_AF>(Owner) || !UDebugSubsystem_AF::AreHeroAttackAreasShown(Owner))
	{
		return;
	}
	// A fan at waist height: two edge lines and the arc between them, for half a second.
	const FColor Color(60, 230, 255);
	const FVector Origin = Owner->GetActorLocation();
	const FVector Center = Owner->GetActorForwardVector().GetSafeNormal2D().RotateAngleAxis(CenterYaw, FVector::UpVector);
	const int32 Segments = FMath::Max(4, FMath::CeilToInt(ArcDegrees / 10.0f));
	FVector Previous = Origin + Center.RotateAngleAxis(-ArcDegrees * 0.5f, FVector::UpVector) * Range;
	DrawDebugLine(Owner->GetWorld(), Origin, Previous, Color, false, 0.5f, 0, 6.0f);
	for (int32 Segment = 1; Segment <= Segments; ++Segment)
	{
		const FVector Next = Origin + Center.RotateAngleAxis(-ArcDegrees * 0.5f + ArcDegrees * Segment / Segments, FVector::UpVector) * Range;
		DrawDebugLine(Owner->GetWorld(), Previous, Next, Color, false, 0.5f, 0, 6.0f);
		Previous = Next;
	}
	DrawDebugLine(Owner->GetWorld(), Origin, Previous, Color, false, 0.5f, 0, 6.0f);
#endif
}

TArray<AActor*> UGameplayAbility_AF::FindTargetsInFront(float Range, float Radius, int32 MaxTargets) const
{
	TArray<AActor*> Result;
	const ACharacterBase_AF* Owner = GetELCharacter();
	UWorld* World = Owner ? Owner->GetWorld() : nullptr;
	if (!World || MaxTargets <= 0)
	{
		return Result;
	}

	const FVector Origin = Owner->GetActorLocation();
	const FVector Forward = Owner->GetActorForwardVector().GetSafeNormal2D();
	const FVector Center = Origin + Forward * (Range * 0.6f);
	DrawAttackAreaForDebug(Center, Radius, false);

	FCollisionQueryParams QueryParams(SCENE_QUERY_STAT(FindTargetsInFront_AF), false, Owner);
	TArray<FOverlapResult> Overlaps;
	World->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Radius), QueryParams);

	for (const FOverlapResult& Overlap : Overlaps)
	{
		ACharacterBase_AF* Candidate = Cast<ACharacterBase_AF>(Overlap.GetActor());
		if (!Candidate || Result.Contains(Candidate) || !Candidate->IsAlive() || !Owner->IsHostileTo(Candidate))
		{
			continue;
		}

		// Ignore targets behind the attacker: the hit must match what the player sees.
		const FVector ToCandidate = (Candidate->GetActorLocation() - Origin).GetSafeNormal2D();
		if (FVector::DotProduct(Forward, ToCandidate) < 0.0f)
		{
			continue;
		}

		Result.Add(Candidate);
	}

	Result.Sort([Origin](const AActor& A, const AActor& B)
	{
		return FVector::DistSquared(A.GetActorLocation(), Origin) < FVector::DistSquared(B.GetActorLocation(), Origin);
	});

	if (Result.Num() > MaxTargets)
	{
		Result.SetNum(MaxTargets);
	}
	return Result;
}
