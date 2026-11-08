#include "AI/EnemyAIController_AF.h"

#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/DebugSubsystem_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "World/SpiteTricks_AF.h"

AEnemyAIController_AF::AEnemyAIController_AF()
{
	PrimaryActorTick.bCanEverTick = true;
	StrafeSign = FMath::RandBool() ? 1.0f : -1.0f;
}

void AEnemyAIController_AF::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AEnemyCharacter_AF* Enemy = GetPawn<AEnemyCharacter_AF>();
	if (!Enemy || !Enemy->IsAlive())
	{
		return;
	}

	// Debug: the fight is stopped (Afterform.Debug.Freeze, F1 panel) - the enemy only stands.
	if (UDebugSubsystem_AF::AreEnemiesFrozen(this))
	{
		return;
	}

	// While attacking or stunned the enemy does nothing else: that is the player's window.
	if (Enemy->HasGameplayTag(GameplayTags_AF::StateAttacking) || Enemy->HasGameplayTag(GameplayTags_AF::StateStunned))
	{
		return;
	}

	// Spite's tricks come first: a decoy he left (it looks like him), then an ally under his false target sign.
	ASpiteDecoy_AF* Lure = ASpiteDecoy_AF::FindLureFor(Enemy);
	AActor* Target = Lure ? static_cast<AActor*>(Lure) : FindTargetError(Enemy);
	if (!Target)
	{
		Target = SelectTarget(Enemy);
	}
	Enemy->SetCombatTarget(Target);
	if (!Target)
	{
		return;
	}

	const float Distance = FVector::Dist2D(Enemy->GetActorLocation(), Target->GetActorLocation());
	const UAbilitySystemComponent_AF* AbilitySystem = Enemy->GetELAbilitySystem();
	const bool bAttackReady = AbilitySystem && AbilitySystem->GetCooldownRemaining(GameplayTags_AF::CooldownEnemyAttack) <= 0.0f;

	if (bAttackReady)
	{
		const int32 Choice = ChooseAttack(Enemy, Distance);
		if (Choice != INDEX_NONE)
		{
			Enemy->FaceLocation(Target->GetActorLocation());
			if (Enemy->TryStartAttack(Choice))
			{
				LastAttack = Choice;
				// The blow is wasted on a decoy: it counts as falling for Spite's trick.
				if (Lure)
				{
					Lure->NoteAttacked(Enemy);
				}
				return;
			}
		}
	}

	// Rooted (Gwil's Coral Snare): the enemy can still turn and attack, but not walk.
	const bool bRooted = Enemy->HasGameplayTag(GameplayTags_AF::StateRooted);
	const FVector Wanted = bRooted ? FVector::ZeroVector : (ComputeMoveDirection(Enemy, Target, Distance) + ComputeSeparation(Enemy)).GetSafeNormal2D();
	const FVector MoveDirection = KeepOnGround(Enemy, Wanted);
	if (!MoveDirection.IsNearlyZero())
	{
		Enemy->AddMovementInput(MoveDirection, 1.0f);
	}
	else
	{
		Enemy->FaceLocation(Target->GetActorLocation());
	}
}

bool AEnemyAIController_AF::HasGroundAt(const AEnemyCharacter_AF* Enemy, const FVector& Point) const
{
	const float HalfHeight = Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	const FVector Start(Point.X, Point.Y, Point.Z + 150.0f);
	const FVector End(Point.X, Point.Y, Point.Z - HalfHeight - LedgeMaxDrop);
	FCollisionObjectQueryParams Objects;
	Objects.AddObjectTypesToQuery(ECC_WorldStatic);
	Objects.AddObjectTypesToQuery(ECC_WorldDynamic);
	FCollisionQueryParams Params(SCENE_QUERY_STAT(LedgeCheck_AF), false, Enemy);
	FHitResult Hit;
	return GetWorld()->LineTraceSingleByObjectType(Hit, Start, End, Objects, Params) && Hit.ImpactNormal.Z > 0.6f;
}

FVector AEnemyAIController_AF::KeepOnGround(const AEnemyCharacter_AF* Enemy, const FVector& Direction) const
{
	// Only a walking enemy minds the edge; flyers (no gravity) and enemies in the air keep their way.
	const UCharacterMovementComponent* Movement = Enemy->GetCharacterMovement();
	if (Direction.IsNearlyZero() || !Movement || !Movement->IsMovingOnGround() || Movement->GravityScale <= 0.0f)
	{
		return Direction;
	}
	const FVector Feet = Enemy->GetActorLocation();
	const float Reach = Enemy->GetCapsuleComponent()->GetScaledCapsuleRadius() + LedgeLookAhead;
	// Straight on first, then ever wider to both sides: the enemy walks along the edge toward its target.
	for (const float Angle : { 0.0f, 35.0f, -35.0f, 70.0f, -70.0f, 100.0f, -100.0f })
	{
		const FVector Try = Direction.RotateAngleAxis(Angle, FVector::UpVector);
		if (HasGroundAt(Enemy, Feet + Try * Reach))
		{
			return Try;
		}
	}
	return FVector::ZeroVector;
}

int32 AEnemyAIController_AF::ChooseAttack(const AEnemyCharacter_AF* Enemy, float DistanceToTarget) const
{
	// Attacks whose trigger distance the target is in; with several, do not repeat the last one (variety, GDD 14.3).
	TArray<int32> Candidates;
	for (int32 Index = 0; Index < Enemy->GetAttackCount(); ++Index)
	{
		// Traffic signals: attacks bound to a signal wait for it (Mother Traffic Core).
		if (DistanceToTarget <= Enemy->GetAttackAt(Index).TriggerDistance && Enemy->IsAttackAllowed(Index))
		{
			Candidates.Add(Index);
		}
	}
	if (Candidates.Num() == 0)
	{
		return INDEX_NONE;
	}
	if (Candidates.Num() > 1)
	{
		Candidates.Remove(LastAttack);
	}
	return Candidates[FMath::RandRange(0, Candidates.Num() - 1)];
}

AEnemyCharacter_AF* AEnemyAIController_AF::FindTargetError(const AEnemyCharacter_AF* Enemy) const
{
	// Bosses see through the false sign; the marked enemy does not attack itself.
	if (Enemy->IsBoss() || Enemy->HasGameplayTag(GameplayTags_AF::StateTargetError))
	{
		return nullptr;
	}
	AEnemyCharacter_AF* Best = nullptr;
	float BestDistance = TargetErrorRange;
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		const float Distance = FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation());
		if (*It != Enemy && It->IsAlive() && It->HasGameplayTag(GameplayTags_AF::StateTargetError) && Distance <= BestDistance)
		{
			Best = *It;
			BestDistance = Distance;
		}
	}
	return Best;
}

AHeroCharacter_AF* AEnemyAIController_AF::SelectTarget(const AEnemyCharacter_AF* Enemy) const
{
	const FVector Location = Enemy->GetActorLocation();
	const float AggroRange = Enemy->GetAggroRange();

	// Keep the current target while it stays reasonably close: no constant switching. An unseen hero (Nemo's Servo Step)
	// is lost and cannot be picked for a moment.
	if (AHeroCharacter_AF* Current = Cast<AHeroCharacter_AF>(Enemy->GetCombatTarget()))
	{
		if (Current->IsAlive() && !Current->HasGameplayTag(GameplayTags_AF::StateUnseen) && FVector::Dist2D(Current->GetActorLocation(), Location) <= AggroRange * LoseTargetMultiplier)
		{
			return Current;
		}
	}

	AHeroCharacter_AF* Best = nullptr;
	float BestDistance = AggroRange;
	for (TActorIterator<AHeroCharacter_AF> It(GetWorld()); It; ++It)
	{
		AHeroCharacter_AF* Hero = *It;
		if (!Hero || !Hero->IsAlive() || !Enemy->IsHostileTo(Hero) || Hero->HasGameplayTag(GameplayTags_AF::StateUnseen))
		{
			continue;
		}

		const float Distance = FVector::Dist2D(Hero->GetActorLocation(), Location);
		if (Distance <= BestDistance)
		{
			BestDistance = Distance;
			Best = Hero;
		}
	}
	return Best;
}

FVector AEnemyAIController_AF::ComputeMoveDirection(const AEnemyCharacter_AF* Enemy, const AActor* Target, float DistanceToTarget) const
{
	const FVector ToTarget = (Target->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, ToTarget) * StrafeSign;
	// The enemy walks into range of its main attack; longer-range extra attacks are used on the way.
	const float TriggerDistance = Enemy->GetAttackAt(0).TriggerDistance;

	// Stationary enemies (the Warden) hold their place: they turn toward the target and let their attacks reach it.
	if (Enemy->IsStationary())
	{
		return FVector::ZeroVector;
	}

	switch (Enemy->GetRole())
	{
	case EEnemyRole_AF::Ranged:
	{
		const float Preferred = FMath::Max(Enemy->GetPreferredDistance(), 900.0f);
		if (DistanceToTarget > Preferred + 450.0f)
		{
			return ToTarget;
		}
		if (DistanceToTarget < Preferred - 750.0f)
		{
			return -ToTarget;
		}
		// Comfortable distance: drift sideways so the shooter is not a static target.
		return Side * 0.4f;
	}

	case EEnemyRole_AF::Support:
	{
		// Anchor Acolyte: stays behind its allies, close enough to keep them chained, and away from the heroes.
		if (Enemy->GetSupportAuraRadius() > 0.0f)
		{
			const AEnemyCharacter_AF* Ally = nullptr;
			float AllyDistance = TNumericLimits<float>::Max();
			for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
			{
				const float Distance = FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation());
				if (*It != Enemy && It->IsAlive() && It->GetSupportAuraRadius() <= 0.0f && !It->IsStationary() && Distance < AllyDistance)
				{
					Ally = *It;
					AllyDistance = Distance;
				}
			}
			if (Ally && AllyDistance > Enemy->GetSupportAuraRadius() * 0.6f)
			{
				return (Ally->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
			}
		}
		const float Preferred = FMath::Max(Enemy->GetPreferredDistance(), 900.0f);
		if (DistanceToTarget < Preferred - 600.0f)
		{
			return -ToTarget;
		}
		return DistanceToTarget > Preferred + 450.0f ? ToTarget : Side * 0.25f;
	}

	case EEnemyRole_AF::Flanker:
	{
		// Aim for a point behind the hero, then close in from there.
		if (DistanceToTarget > 1050.0f)
		{
			const FVector BehindTarget = Target->GetActorLocation() - Target->GetActorForwardVector() * 660.0f;
			return (BehindTarget - Enemy->GetActorLocation()).GetSafeNormal2D() + Side * 0.3f;
		}
		return DistanceToTarget > TriggerDistance * 0.8f ? ToTarget : FVector::ZeroVector;
	}

	default:
		// Prismatic Walker: it approaches in a zigzag, changing side every second (hard to track, it leaves mirages on
		// the turns). The beat comes from the clock plus the enemy's id, so several walkers do not swing in step.
		if (Enemy->GetEnemyData() && Enemy->GetEnemyData()->bZigzag && DistanceToTarget > TriggerDistance * 0.8f)
		{
			const bool bLeft = FMath::Fmod(GetWorld()->GetTimeSeconds() + Enemy->GetUniqueID() * 0.31f, 2.0f) < 1.0f;
			return ToTarget + FVector::CrossProduct(FVector::UpVector, ToTarget) * (bLeft ? 0.9f : -0.9f);
		}
		return DistanceToTarget > TriggerDistance * 0.8f ? ToTarget : FVector::ZeroVector;
	}
}

FVector AEnemyAIController_AF::ComputeSeparation(const AEnemyCharacter_AF* Enemy) const
{
	FVector Push = FVector::ZeroVector;
	const FVector Location = Enemy->GetActorLocation();
	for (TActorIterator<AEnemyCharacter_AF> It(GetWorld()); It; ++It)
	{
		const AEnemyCharacter_AF* Other = *It;
		if (!Other || Other == Enemy || !Other->IsAlive())
		{
			continue;
		}

		const FVector Away = Location - Other->GetActorLocation();
		const float Distance = Away.Size2D();
		if (Distance > KINDA_SMALL_NUMBER && Distance < SeparationDistance)
		{
			Push += Away.GetSafeNormal2D() * (1.0f - Distance / SeparationDistance);
		}
	}
	return Push;
}
