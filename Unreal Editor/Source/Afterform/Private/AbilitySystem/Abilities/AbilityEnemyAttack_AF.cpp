#include "AbilitySystem/Abilities/AbilityEnemyAttack_AF.h"

#include "Data/ArtifactData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/Artifacts_AF.h"
#include "EngineUtils.h"

#include "Abilities/Tasks/AbilityTask_WaitDelay.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Characters/StatusEffectsComponent_AF.h"
#include "Components/CapsuleComponent.h"
#include "Core/GameplayTags_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "World/Projectile_AF.h"
#include "World/StatusZone_AF.h"
#include "World/TelegraphActor_AF.h"

UAbilityEnemyAttack_AF::UAbilityEnemyAttack_AF()
{
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
	DisplayName = NSLOCTEXT("Afterform", "EnemyAttack", "Enemy Attack");
	SetAssetTags(FGameplayTagContainer(GameplayTags_AF::AbilityEnemyAttack));
	ActivationOwnedTags.AddTag(GameplayTags_AF::StateAttacking);
	CooldownTag = GameplayTags_AF::CooldownEnemyAttack;
}

AEnemyCharacter_AF* UAbilityEnemyAttack_AF::GetEnemy() const
{
	return Cast<AEnemyCharacter_AF>(GetAvatarActorFromActorInfo());
}

void UAbilityEnemyAttack_AF::SetTelegraphing(bool bTelegraphing)
{
	UAbilitySystemComponent_AF* AbilitySystem = GetELAbilitySystem();
	if (!AbilitySystem || bTelegraphTagApplied == bTelegraphing)
	{
		return;
	}

	bTelegraphTagApplied = bTelegraphing;
	if (bTelegraphing)
	{
		AbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateTelegraphing, 1, EGameplayTagReplicationState::TagOnly);
	}
	else
	{
		AbilitySystem->RemoveLooseGameplayTag(GameplayTags_AF::StateTelegraphing, 1, EGameplayTagReplicationState::TagOnly);
	}
}

void UAbilityEnemyAttack_AF::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	if (!Enemy)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const FEnemyAttack_AF& Attack = Enemy->GetAttack();
	const AActor* Target = Enemy->GetCombatTarget();

	// Signal Moth: ranged attacks at a signaled hero are readied faster (the city system has its coordinates).
	const bool bSignaled = IsSignaled(Target);
	const bool bRangedAttack = Attack.bProjectile || Enemy->GetRole() == EEnemyRole_AF::Ranged;
	CurrentWindup = Attack.WindupTime * (bSignaled && bRangedAttack ? 0.75f : 1.0f);
	// Entropy Engine: the rules of time make every warning in range shorter or longer.
	const uint8 Rules = AEnemyCharacter_AF::GetRulesAt(Enemy->GetWorld(), Enemy->GetActorLocation());
	if (Rules & Rules_AF::Bit(EAreaRule_AF::FastTime))
	{
		CurrentWindup *= 0.65f;
	}
	if (Rules & Rules_AF::Bit(EAreaRule_AF::SlowTime))
	{
		CurrentWindup *= 1.5f;
	}

	// The cooldown comes from the enemy's data, so one ability class serves every enemy.
	// Projectiles repeat as a volley along one line (Terrace Needlecaster), other attacks as a rhythm of strikes.
	CooldownDuration = Attack.Cooldown + CurrentWindup + Attack.RecoveryTime + Attack.RepeatCount * Attack.RepeatInterval;

	// The price of the Torn Crown: elites come back to the attack sooner.
	if (Artifacts_AF::IsElite(Enemy))
	{
		for (TActorIterator<AHeroCharacter_AF> It(Enemy->GetWorld()); It; ++It)
		{
			if (Artifacts_AF::HeroHas(*It, EArtifact_AF::TornCrown))
			{
				CooldownDuration *= GameData_AF::GetArtifacts()->TornCrownEliteCooldown;
				break;
			}
		}
	}
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	RepeatsLeft = Attack.bProjectile ? 0 : Attack.RepeatCount;
	VolleyLeft = Attack.bProjectile ? Attack.RepeatCount : 0;

	// A terminal without a living partner has no current to run (the Warden's other terminal of the pair).
	if (Attack.Placement == EAttackPlacement_AF::ToPartner && !Enemy->GetLinkPartner())
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Commit to a direction: the hero can read it and step out of the line. A signaled hero is led: the line
	// points where it will be halfway through the windup.
	if (Target)
	{
		Enemy->FaceLocation(bSignaled ? PredictTargetLocation(Target, CurrentWindup * 0.5f) : Target->GetActorLocation());
	}
	Enemy->SetRotationLocked(true);
	SetTelegraphing(true);
	SpawnTelegraphs(Enemy, Attack, CurrentWindup);

	// Glass-Line Sniper: the line follows the target first, then locks for the rest of the windup. The locked part
	// keeps its length even when the windup is shorter (signaled hero): the moment to step out never shrinks.
	TrackElapsed = 0.0f;
	TrackLimit = FMath::Max(0.0f, CurrentWindup - (Attack.WindupTime - Attack.TrackTime));
	if (Attack.TrackTime > 0.0f && TrackLimit > 0.0f)
	{
		Enemy->GetWorldTimerManager().SetTimer(TrackTimer, FTimerDelegate::CreateUObject(this, &UAbilityEnemyAttack_AF::TrackTarget), 0.05f, true);
	}

	// Silicon Leaper: it takes off so that it lands on the marker exactly when the strike falls.
	if (Attack.bLeap && ActiveTelegraphs.Num() > 0)
	{
		Enemy->GetWorldTimerManager().SetTimer(LeapTimer, FTimerDelegate::CreateUObject(this, &UAbilityEnemyAttack_AF::LeapToMarker), FMath::Max(CurrentWindup - Attack.LeapTime, 0.05f), false);
	}

	UAbilityTask_WaitDelay* ReleaseTask = UAbilityTask_WaitDelay::WaitDelay(this, CurrentWindup);
	ReleaseTask->OnFinish.AddDynamic(this, &UAbilityEnemyAttack_AF::OnRelease);
	ReleaseTask->ReadyForActivation();
}

FVector UAbilityEnemyAttack_AF::PredictTargetLocation(const AActor* Target, float Seconds)
{
	if (!Target)
	{
		return FVector::ZeroVector;
	}
	const FVector Velocity = Target->GetVelocity() * FVector(1.0f, 1.0f, 0.0f);
	return Target->GetActorLocation() + Velocity.GetClampedToMaxSize(1800.0f / FMath::Max(Seconds, 0.05f)) * Seconds;
}

bool UAbilityEnemyAttack_AF::IsSignaled(const AActor* Target)
{
	const ACharacterBase_AF* Character = Cast<ACharacterBase_AF>(Target);
	return Character && Character->HasGameplayTag(GameplayTags_AF::StateSignaled);
}

void UAbilityEnemyAttack_AF::TrackTarget()
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	TrackElapsed += 0.05f;
	if (!Enemy || TrackElapsed >= TrackLimit)
	{
		StopTracking();
		return;
	}
	const AActor* Target = Enemy->GetCombatTarget();
	if (!Target)
	{
		return;
	}
	Enemy->FaceLocation(Target->GetActorLocation());
	const FRotator Aim(0.0f, Enemy->GetActorRotation().Yaw, 0.0f);
	for (ATelegraphActor_AF* Telegraph : ActiveTelegraphs)
	{
		if (Telegraph)
		{
			Telegraph->SetActorRotation(Aim);
		}
	}
}

void UAbilityEnemyAttack_AF::StopTracking()
{
	if (const AEnemyCharacter_AF* Enemy = GetEnemy())
	{
		Enemy->GetWorldTimerManager().ClearTimer(TrackTimer);
	}
}

void UAbilityEnemyAttack_AF::SpawnTelegraphs(AEnemyCharacter_AF* Enemy, const FEnemyAttack_AF& Attack, float WarningSeconds)
{
	// A false silhouette's warnings are pale and flicker: the real signal is always the cleanest (GDD 24.12).
	// A projection that looks real (Perspective Decomposition) shows a real-looking warning.
	const ETelegraphStyle_AF DangerStyle = Enemy->IsDecoy() && !Enemy->DoesDecoyLookReal() ? ETelegraphStyle_AF::FalseDanger : ETelegraphStyle_AF::Danger;
	auto SpawnTelegraph = [this, Enemy, WarningSeconds, &Attack, DangerStyle](const FTransform& Transform, ETelegraphShape_AF Shape, float Size, float Reach,
		ETelegraphStyle_AF Style = ETelegraphStyle_AF::Danger) -> ATelegraphActor_AF*
	{
		ATelegraphActor_AF* Telegraph = Enemy->GetWorld()->SpawnActorDeferred<ATelegraphActor_AF>(ATelegraphActor_AF::StaticClass(), Transform, Enemy, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
		if (Telegraph)
		{
			const bool bIsland = Style == ETelegraphStyle_AF::SafeIsland || Style == ETelegraphStyle_AF::FalseIsland;
			Telegraph->Configure(Shape, Size, Reach, WarningSeconds, bIsland ? Style : DangerStyle);
			// A tracking line turns during the windup: clients must see it turn.
			Telegraph->SetReplicatingMovement(Attack.TrackTime > 0.0f);
			Telegraph->FinishSpawning(Transform);
			// Islands are not part of the hit area (they are holes in it).
			(bIsland ? IslandTelegraphs : ActiveTelegraphs).Add(Telegraph);
		}
		return Telegraph;
	};
	auto FeetOf = [](const AActor* Actor)
	{
		return Actor->GetActorLocation() - FVector(0.0f, 0.0f, Actor->GetSimpleCollisionHalfHeight());
	};
	const AActor* AttackTarget = Enemy->GetCombatTarget();
	// Entropy Engine: Shifting form turns circles into lines and lines into circles; Inversion mirrors the pattern.
	const uint8 Rules = AEnemyCharacter_AF::GetRulesAt(Enemy->GetWorld(), Enemy->GetActorLocation());
	const bool bForm = (Rules & Rules_AF::Bit(EAreaRule_AF::Form)) != 0;
	const bool bInvert = (Rules & Rules_AF::Bit(EAreaRule_AF::Inversion)) != 0;

	if (Attack.Placement == EAttackPlacement_AF::MirageField && !Attack.bProjectile)
	{
		// Cartographer of Mirages (GDD 15.9: false safe zones and real traps): a big field on the target with safe
		// islands evenly around its middle - one true (steady ring), the others mirages (flickering rings).
		const FVector Center = AttackTarget ? FeetOf(AttackTarget) : FeetOf(Enemy) + Enemy->GetActorForwardVector() * Attack.Reach;
		SpawnTelegraph(FTransform(FRotator::ZeroRotator, Center), ETelegraphShape_AF::Circle, Attack.Size, 0.0f);
		const int32 Islands = 1 + Attack.FalseIslands;
		const int32 TrueIsland = FMath::RandRange(0, Islands - 1);
		const float StartAngle = FMath::FRandRange(0.0f, 360.0f);
		SafeIsland = nullptr;
		for (int32 Index = 0; Index < Islands; ++Index)
		{
			const float Angle = FMath::DegreesToRadians(StartAngle + 360.0f * Index / Islands);
			const FVector Spot = Center + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Attack.Size * 0.55f;
			const bool bTrue = Index == TrueIsland;
			ATelegraphActor_AF* Island = SpawnTelegraph(FTransform(FRotator::ZeroRotator, Spot), ETelegraphShape_AF::Circle, Attack.IslandRadius, 0.0f,
				bTrue ? ETelegraphStyle_AF::SafeIsland : ETelegraphStyle_AF::FalseIsland);
			if (bTrue)
			{
				SafeIsland = Island;
			}
		}
	}
	else if (Attack.Placement == EAttackPlacement_AF::FromSide && !Attack.bProjectile)
	{
		// Obsidian Refractor (GDD 15.9: redirects shots from the side): the line starts beside the target - left or
		// right of the line between them - and runs across it.
		if (!AttackTarget)
		{
			return;
		}
		const FVector TargetFeet = FeetOf(AttackTarget);
		const FVector ToTarget = (TargetFeet - FeetOf(Enemy)).GetSafeNormal2D();
		const FVector Side = FVector::CrossProduct(FVector::UpVector, ToTarget) * (FMath::RandBool() ? 1.0f : -1.0f);
		const FVector Origin = TargetFeet + Side * Attack.Reach * 0.5f;
		SpawnTelegraph(FTransform((-Side).Rotation(), Origin), ETelegraphShape_AF::Line, Attack.Size, Attack.Reach);
	}
	else if (Attack.Placement == EAttackPlacement_AF::OnTargets && Attack.bLeap && !Attack.bProjectile)
	{
		// Silicon Leaper: one landing marker under its target.
		if (AttackTarget)
		{
			SpawnTelegraph(FTransform(FRotator::ZeroRotator, FeetOf(AttackTarget)), ETelegraphShape_AF::Circle, Attack.Size, 0.0f);
		}
	}
	else if (Attack.Placement == EAttackPlacement_AF::ToPartner)
	{
		// The current between two terminals (Terminal Warden): a line from this terminal to its partner.
		const AEnemyCharacter_AF* Partner = Enemy->GetLinkPartner();
		if (!Partner)
		{
			return;
		}
		const FVector Feet = Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const FVector ToPartner = (Partner->GetActorLocation() - Enemy->GetActorLocation()) * FVector(1.0f, 1.0f, 0.0f);
		SpawnTelegraph(FTransform(ToPartner.Rotation(), Feet), ETelegraphShape_AF::Line, Attack.Size, ToPartner.Size());
	}
	else if (Attack.Placement == EAttackPlacement_AF::OnTargets && !Attack.bProjectile)
	{
		// Ground markers (GDD 15, Chain Herald): one under every hero in range, the rest scattered around the target.
		// Each marker is a circle centered on its spot; the strike falls there when the fill reaches the edge.
		TArray<FVector> Spots;
		for (TActorIterator<AHeroCharacter_AF> It(Enemy->GetWorld()); It && Spots.Num() < Attack.MarkerCount; ++It)
		{
			if (It->IsAlive() && Enemy->IsHostileTo(*It) && FVector::Dist2D(It->GetActorLocation(), Enemy->GetActorLocation()) <= Attack.TriggerDistance * 1.2f)
			{
				Spots.Add(It->GetActorLocation() - FVector(0.0f, 0.0f, It->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()));
			}
		}
		if (const ACharacterBase_AF* Target = Cast<ACharacterBase_AF>(Enemy->GetCombatTarget()))
		{
			const FVector TargetFeet = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
			const int32 Extra = Attack.MarkerCount - Spots.Num();
			const float StartAngle = FMath::FRandRange(0.0f, 360.0f);
			for (int32 Index = 0; Index < Extra; ++Index)
			{
				// Evenly around the target so the markers form a readable pattern with gaps to escape through.
				const float Angle = FMath::DegreesToRadians(StartAngle + 360.0f * Index / FMath::Max(Extra, 1));
				const float Distance = Attack.MarkerScatter * FMath::FRandRange(0.6f, 1.0f);
				Spots.Add(TargetFeet + FVector(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f) * Distance);
			}
		}
		const FVector EnemyFeet = FeetOf(Enemy);
		for (FVector Spot : Spots)
		{
			// Inversion: the marker falls on the other side of the enemy, as in a mirror.
			if (bInvert)
			{
				Spot = FVector(2.0f * EnemyFeet.X - Spot.X, 2.0f * EnemyFeet.Y - Spot.Y, Spot.Z);
			}
			if (bForm)
			{
				// Shifting form: the circle becomes a bar across the spot, as long as the circle was wide.
				const FVector Across = FVector::CrossProduct(FVector::UpVector, (Spot - EnemyFeet).GetSafeNormal2D());
				const FVector Dir = Across.IsNearlyZero() ? FVector::ForwardVector : Across;
				SpawnTelegraph(FTransform(Dir.Rotation(), Spot - Dir * Attack.Size), ETelegraphShape_AF::Line, Attack.Size * 0.5f, Attack.Size * 2.0f);
			}
			else
			{
				SpawnTelegraph(FTransform(FRotator::ZeroRotator, Spot), ETelegraphShape_AF::Circle, Attack.Size, 0.0f);
			}
		}
	}
	else if (Attack.Placement == EAttackPlacement_AF::Radial && !Attack.bProjectile)
	{
		// Chain corridors (GDD 15, Warden phase 1): lines like the spokes of a wheel, the first one at the target.
		// The gaps between them are the corridors the heroes have to stand in.
		const FVector Feet = Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const int32 Lines = FMath::Max(Attack.MarkerCount, 1);
		// Inversion: the spokes turn half a step - the corridors become the lines.
		const float FirstYaw = Enemy->GetActorRotation().Yaw + (bInvert ? 180.0f / Lines : 0.0f);
		for (int32 Index = 0; Index < Lines; ++Index)
		{
			const FRotator Spoke(0.0f, FirstYaw + 360.0f * Index / Lines, 0.0f);
			if (bForm)
			{
				// Shifting form: every spoke becomes a circle out on its line.
				SpawnTelegraph(FTransform(FRotator::ZeroRotator, Feet + Spoke.Vector() * Attack.Reach * 0.6f), ETelegraphShape_AF::Circle, FMath::Max(Attack.Size * 1.6f, Attack.Reach * 0.18f), 0.0f);
			}
			else
			{
				SpawnTelegraph(FTransform(Spoke, Feet), ETelegraphShape_AF::Line, Attack.Size, Attack.Reach);
			}
		}
	}
	else
	{
		const FVector Feet = Enemy->GetActorLocation() - FVector(0.0f, 0.0f, Enemy->GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
		const ETelegraphShape_AF Shape = Attack.bProjectile ? ETelegraphShape_AF::Line : Attack.Shape;
		const float Size = Attack.bProjectile ? Attack.ProjectileRadius : Attack.Size;
		const bool bAroundSelf = !Attack.bProjectile && Shape == ETelegraphShape_AF::Circle && Attack.Reach <= 1.0f;
		// Inversion of a blow in front: it lands behind. Of a slam around itself: inside is safe, all around it is not.
		const float Yaw = Enemy->GetActorRotation().Yaw + (bInvert && !Attack.bProjectile && !bAroundSelf ? 180.0f : 0.0f);
		const FTransform SpawnTransform(FRotator(0.0f, Yaw, 0.0f), Feet);
		if (Attack.bProjectile)
		{
			SpawnTelegraph(SpawnTransform, Shape, Size, Attack.Reach);
		}
		else if (bInvert && bAroundSelf)
		{
			SpawnTelegraph(SpawnTransform, ETelegraphShape_AF::Circle, Size * 2.2f, 0.0f);
			SafeIsland = SpawnTelegraph(SpawnTransform, ETelegraphShape_AF::Circle, Size, 0.0f, ETelegraphStyle_AF::SafeIsland);
		}
		else if (bForm && Shape == ETelegraphShape_AF::Circle)
		{
			// Shifting form: the circle becomes a line ahead as long as the circle was wide.
			SpawnTelegraph(SpawnTransform, ETelegraphShape_AF::Line, Size * 0.7f, Size * 2.0f + Attack.Reach);
		}
		else if (bForm && Shape == ETelegraphShape_AF::Line)
		{
			// ...and the line becomes a circle out where the line ran.
			SpawnTelegraph(SpawnTransform, ETelegraphShape_AF::Circle, FMath::Max(Attack.Reach * 0.4f, Size), Attack.Reach * 0.6f);
		}
		else
		{
			SpawnTelegraph(SpawnTransform, Shape, Size, Attack.Reach);
		}
	}
}

void UAbilityEnemyAttack_AF::OnRelease()
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	if (!Enemy)
	{
		EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, true);
		return;
	}

	const FEnemyAttack_AF& Attack = Enemy->GetAttack();
	SetTelegraphing(false);
	StopTracking();

	// The strike itself on every machine: slam for circle attacks, punch / thrust / throw for lines, spokes and markers.
	const bool bSlam = !Attack.bProjectile && Attack.Shape == ETelegraphShape_AF::Circle && Attack.Placement == EAttackPlacement_AF::InFront;
	// In a rhythm the swing must end before the next strike falls.
	const float SwingTime = RepeatsLeft > 0 ? Attack.RepeatInterval * 0.75f : Attack.RecoveryTime;
	const float SwingDuration = FMath::Max(SwingTime, 0.4f) * (bSlam && RepeatsLeft == 0 ? 1.3f : 1.0f);
	// The AI counts as "locally controlled" on the server, so the multicast skips it there: play it here directly.
	Enemy->PlayWeaponSwing(SwingDuration, bSlam ? 0.0f : 90.0f, bSlam);
	Enemy->MulticastPlayWeaponSwing(SwingDuration, bSlam ? 0.0f : 90.0f, bSlam);

	if (Attack.bProjectile)
	{
		// A signaled hero is led: the shot flies to where the hero will be when it arrives.
		const AActor* Target = Enemy->GetCombatTarget();
		if (IsSignaled(Target))
		{
			const float FlightTime = FVector::Dist(Target->GetActorLocation(), Enemy->GetActorLocation()) / FMath::Max(Attack.ProjectileSpeed, 100.0f);
			Enemy->FaceLocation(PredictTargetLocation(Target, FlightTime));
		}
		FireProjectile();

		// Terrace Needlecaster: the rest of the volley follows along the same locked line.
		if (VolleyLeft > 0)
		{
			Enemy->GetWorldTimerManager().SetTimer(VolleyTimer, FTimerDelegate::CreateUObject(this, &UAbilityEnemyAttack_AF::FireVolleyShot), Attack.RepeatInterval, true);
		}
	}
	else if (!Enemy->IsDecoy() || Enemy->GetDecoyDamageScale() > 0.0f)
	{
		// Obsidian Refractor: every caught shot comes back in this one strike.
		FHitParameters_AF Hit = Attack.Hit;
		if (Attack.bRefracted)
		{
			Hit.Damage *= FMath::Max(Enemy->ConsumeRefractCharges(), 1);
		}
		// Saint Parallax's projections (Multiple Projections): false strikes break the pace but deal only a share,
		// and carry nothing else (no effect, no mark, no pull, nothing left behind).
		const bool bProjection = Enemy->IsDecoy();
		if (bProjection)
		{
			Hit.Damage *= Enemy->GetDecoyDamageScale();
			Hit.PostureDamage *= Enemy->GetDecoyDamageScale();
		}

		// The hit area is exactly the telegraphs (plus the hero's body radius): never wider than what was shown.
		// A hero standing where two markers overlap is still hit only once; a hero on the true island of a mirage
		// field is safe (the island is a hole in the field).
		for (TActorIterator<AHeroCharacter_AF> It(Enemy->GetWorld()); It; ++It)
		{
			AHeroCharacter_AF* Hero = *It;
			if (!Hero || !Hero->IsAlive() || !Enemy->IsHostileTo(Hero))
			{
				continue;
			}
			const bool bInside = ActiveTelegraphs.ContainsByPredicate([Hero](const TObjectPtr<ATelegraphActor_AF>& Telegraph)
			{
				return Telegraph && Telegraph->IsInsideArea(Hero->GetActorLocation(), Hero->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.5f);
			});
			const bool bSheltered = SafeIsland && SafeIsland->IsInsideArea(Hero->GetActorLocation());
			if (bInside && !bSheltered)
			{
				const bool bDodged = Hero->HasGameplayTag(GameplayTags_AF::StateDodging);
				if (!bProjection)
				{
					ApplyStatusBuildup(Enemy, Hero, Attack.StatusEffect, Attack.StatusBuildup * GetStatusScale(Enemy));
				}
				ApplyHitToTarget(Hero, Hit);
				if (bProjection)
				{
					continue;
				}
				// Mother Traffic Core: a hero caught by a yellow targeting line breaks the clean run of the signal.
				if (Attack.RequiredSignal == ETrafficSignal_AF::Yellow && !bDodged)
				{
					Enemy->NotifySignalViolation();
				}
				// Signal Moth: the scan beam marks the hero for the city's shooters (a dodge slips out of it).
				if (Attack.MarkSeconds > 0.0f && !bDodged && GetStatusScale(Enemy) >= 1.0f)
				{
					if (UAbilitySystemComponent_AF* HeroAbilitySystem = Cast<UAbilitySystemComponent_AF>(Hero->GetAbilitySystemComponent()))
					{
						HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateSignaled), Attack.MarkSeconds, true);
					}
				}
				// The Archive of the Nameless: a hand that holds the legs, scissors that cut out the interface, a debt seal.
				if (!bDodged && (Attack.HoldSeconds > 0.0f || Attack.RedactSeconds > 0.0f || Attack.DebtSeconds > 0.0f || Attack.StallSeconds > 0.0f
					|| Attack.MaskSeconds > 0.0f || Attack.StealSeconds > 0.0f))
				{
					if (UAbilitySystemComponent_AF* HeroAbilitySystem = Cast<UAbilitySystemComponent_AF>(Hero->GetAbilitySystemComponent()))
					{
						if (Attack.HoldSeconds > 0.0f)
						{
							HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateHeld), Attack.HoldSeconds, true);
						}
						if (Attack.RedactSeconds > 0.0f)
						{
							HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateRedacted), Attack.RedactSeconds, true);
						}
						if (Attack.DebtSeconds > 0.0f)
						{
							HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateIndebted), Attack.DebtSeconds, true);
						}
						if (Attack.StallSeconds > 0.0f)
						{
							HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateStalled), Attack.StallSeconds, true);
						}
						if (Attack.MaskSeconds > 0.0f)
						{
							HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMasked), Attack.MaskSeconds, true);
						}
						if (Attack.StealSeconds > 0.0f)
						{
							// The Face Thief takes some speed and a part of the resource; it grows bolder with its loot.
							Enemy->NoteStolen(HeroAbilitySystem, HeroAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateRobbed), Attack.StealSeconds, true));
							HeroAbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), FMath::Max(Hero->GetResource() - Hero->GetMaxResource() * 0.15f, 0.0f));
							if (UAbilitySystemComponent_AF* ThiefAbilitySystem = Cast<UAbilitySystemComponent_AF>(Enemy->GetAbilitySystemComponent()))
							{
								ThiefAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateEmpowered), Attack.StealSeconds, true);
							}
						}
					}
				}
				if (Attack.PullStrength > 0.0f && !bDodged)
				{
					if (!Attack.bDragToEdge || !DragTowardEdge(Hero, Attack.PullStrength, Attack.DragDistance))
					{
						PullTowardEnemy(Enemy, Hero, Attack.PullStrength);
					}
				}
			}
		}
		// Spite's false target sign: the ally it was aimed at takes the blow if it stands in the hit area.
		if (AEnemyCharacter_AF* Marked = Cast<AEnemyCharacter_AF>(Enemy->GetCombatTarget()))
		{
			const bool bInside = ActiveTelegraphs.ContainsByPredicate([Marked](const TObjectPtr<ATelegraphActor_AF>& Telegraph)
			{
				return Telegraph && Telegraph->IsInsideArea(Marked->GetActorLocation(), Marked->GetCapsuleComponent()->GetScaledCapsuleRadius() * 0.5f);
			});
			if (Marked != Enemy && Marked->IsAlive() && Marked->HasGameplayTag(GameplayTags_AF::StateTargetError) && bInside)
			{
				ApplyHitToTarget(Marked, Hit);
			}
		}
		if (!bProjection)
		{
			// Stabilized by Zart: the blow leaves no zone behind.
			if (GetStatusScale(Enemy) >= 1.0f)
			{
				LeaveZones(Enemy, Attack);
			}
			SpawnSummons(Enemy, Attack);
		}

		// Amber Bruiser: the body follows the blow - a short rush to the far end of the line (a low hop: no friction).
		if (Attack.bChargeForward && Attack.Reach > 0.0f && !bProjection)
		{
			const float RushTime = 0.4f;
			Enemy->LaunchCharacter(Enemy->GetActorForwardVector().GetSafeNormal2D() * (Attack.Reach / RushTime) + FVector(0.0f, 0.0f, 600.0f), true, true);
		}
	}
	// A harmless false silhouette's strike is only a show: no damage, no effect, nothing left behind.

	Enemy->NotifyAttackReleased();
	DestroyTelegraphs();

	// Rhythm (Aspect of Tarvel): the next strike is aimed again at the target and shown at once, with a short warning.
	// Too fast to dodge every one: the heroes have to block some of them, and every block costs posture.
	if (RepeatsLeft > 0)
	{
		--RepeatsLeft;
		if (const AActor* Target = Enemy->GetCombatTarget())
		{
			Enemy->FaceLocation(Target->GetActorLocation());
		}
		SetTelegraphing(true);
		SpawnTelegraphs(Enemy, Attack, Attack.RepeatInterval);
		UAbilityTask_WaitDelay* NextTask = UAbilityTask_WaitDelay::WaitDelay(this, Attack.RepeatInterval);
		NextTask->OnFinish.AddDynamic(this, &UAbilityEnemyAttack_AF::OnRelease);
		NextTask->ReadyForActivation();
		return;
	}

	// A volley keeps the shooter busy until its last needle is out.
	UAbilityTask_WaitDelay* RecoveryTask = UAbilityTask_WaitDelay::WaitDelay(this, Attack.RecoveryTime + VolleyLeft * Attack.RepeatInterval);
	RecoveryTask->OnFinish.AddDynamic(this, &UAbilityEnemyAttack_AF::OnRecovered);
	RecoveryTask->ReadyForActivation();
}

float UAbilityEnemyAttack_AF::GetStatusScale(const AEnemyCharacter_AF* Enemy)
{
	if (!Enemy->HasGameplayTag(GameplayTags_AF::StateStabilized))
	{
		const URunSubsystem_AF* Run = URunSubsystem_AF::Get(Enemy);
		return Run && Run->IsAttemptRunning() ? Route_AF::GetStatusScale(Run->GetInstabilityLevel()) : 1.0f;
	}
	return Enemy->IsBoss() ? 0.5f : 0.0f;
}

void UAbilityEnemyAttack_AF::FireProjectile()
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	if (!Enemy)
	{
		return;
	}
	const FEnemyAttack_AF& Attack = Enemy->GetAttack();

	// Prepare the damage now; the projectile applies it when it touches a hero.
	FGameplayEffectContextHandle Context = MakeEffectContext(CurrentSpecHandle, CurrentActorInfo);
	Context.AddOrigin(Enemy->GetActorLocation());
	FGameplayEffectSpecHandle Spec = GetELAbilitySystem()->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), GetAbilityLevel(), Context);
	if (Spec.IsValid())
	{
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Attack.Hit.Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, Attack.Hit.PostureDamage);
		Spec.Data->AddDynamicAssetTag(Attack.Hit.DamageType.IsValid() ? Attack.Hit.DamageType : GameplayTags_AF::DamageTypeProjectile);
	}

	// Shots fly level from the chest (the enemy only turns around Z): a hero on another terrace is above or below them.
	const FVector Muzzle = Enemy->GetActorLocation() + Enemy->GetActorForwardVector() * 180.0f;
	const FTransform SpawnTransform(Enemy->GetActorRotation(), Muzzle);
	if (AProjectile_AF* Projectile = Enemy->GetWorld()->SpawnActorDeferred<AProjectile_AF>(AProjectile_AF::StaticClass(), SpawnTransform, Enemy, nullptr, ESpawnActorCollisionHandlingMethod::AlwaysSpawn))
	{
		FProjectileSettings_AF Settings;
		Settings.Speed = Attack.ProjectileSpeed;
		Settings.Radius = Attack.ProjectileRadius;
		Settings.Range = Attack.Reach + 1200.0f;
		Settings.StatusEffect = Attack.StatusEffect;
		Settings.GlitchTurn = Attack.GlitchTurn;
		Settings.MaskSeconds = Attack.MaskSeconds;
		Settings.StatusBuildup = Attack.StatusBuildup * GetStatusScale(Enemy);
		Projectile->Configure(Enemy, Spec, Settings);
		Projectile->FinishSpawning(SpawnTransform);
	}
}

void UAbilityEnemyAttack_AF::FireVolleyShot()
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	if (!Enemy || !IsActive() || VolleyLeft <= 0)
	{
		StopVolley();
		return;
	}
	--VolleyLeft;
	FireProjectile();
	if (VolleyLeft <= 0)
	{
		StopVolley();
	}
}

void UAbilityEnemyAttack_AF::StopVolley()
{
	VolleyLeft = 0;
	if (const AEnemyCharacter_AF* Enemy = GetEnemy())
	{
		Enemy->GetWorldTimerManager().ClearTimer(VolleyTimer);
	}
}

void UAbilityEnemyAttack_AF::LeapToMarker()
{
	AEnemyCharacter_AF* Enemy = GetEnemy();
	if (!Enemy || !IsActive() || ActiveTelegraphs.Num() == 0 || !ActiveTelegraphs[0])
	{
		return;
	}
	// A ballistic arc that lands on the marker after LeapTime (gravity is x3 in this world: the arc is computed from it).
	const float Time = FMath::Max(Enemy->GetAttack().LeapTime, 0.2f);
	const FVector Start = Enemy->GetActorLocation();
	const FVector Landing = ActiveTelegraphs[0]->GetActorLocation() + FVector(0.0f, 0.0f, Enemy->GetSimpleCollisionHalfHeight());
	const float Gravity = FMath::Abs(Enemy->GetCharacterMovement()->GetGravityZ());
	FVector Velocity = (Landing - Start) / Time;
	Velocity.Z = (Landing.Z - Start.Z) / Time + 0.5f * Gravity * Time;
	Enemy->LaunchCharacter(Velocity, true, true);
}

void UAbilityEnemyAttack_AF::ApplyStatusBuildup(AActor* Source, ACharacterBase_AF* Target, EStatusEffect_AF Effect, float Amount)
{
	if (!Target || Effect == EStatusEffect_AF::None || Amount <= 0.0f || !Target->GetStatusEffects())
	{
		return;
	}

	// A dodge avoids the hit and its effect; a perfect block too; a normal block lets half of it through.
	if (Target->HasGameplayTag(GameplayTags_AF::StateDodging) || Target->HasGameplayTag(GameplayTags_AF::StatePerfectBlockWindow)
		|| Target->HasGameplayTag(GameplayTags_AF::StateReturnProtection))
	{
		return;
	}
	const float Blocked = Target->HasGameplayTag(GameplayTags_AF::StateBlocking) ? 0.5f : 1.0f;
	Target->GetStatusEffects()->AddBuildup(Effect, Amount * Blocked, Source);
}

void UAbilityEnemyAttack_AF::PullTowardEnemy(AEnemyCharacter_AF* Enemy, ACharacterBase_AF* Target, float Strength)
{
	// Chain grab (GDD 15, Chain Grip): a short arc toward the enemy that stops a few meters in front of it.
	// Gravity is x3 in this world: an upward speed of a quarter of the pull keeps the hero in the air ~0.7 s.
	const FVector ToEnemy = Enemy->GetActorLocation() - Target->GetActorLocation();
	const float Distance = ToEnemy.Size2D();
	const float StopDistance = Enemy->GetSimpleCollisionRadius() + 500.0f;
	if (Distance <= StopDistance)
	{
		return;
	}
	const float AirTime = 0.7f;
	const float Speed = FMath::Min(Strength, (Distance - StopDistance) / AirTime);
	Target->LaunchCharacter(ToEnemy.GetSafeNormal2D() * Speed + FVector(0.0f, 0.0f, Speed * 0.25f + 400.0f), true, true);
}

bool UAbilityEnemyAttack_AF::FindNearestEdge(const ACharacterBase_AF* Target, float SearchDistance, FVector& OutDirection, float& OutDistance)
{
	UWorld* World = Target ? Target->GetWorld() : nullptr;
	if (!World)
	{
		return false;
	}

	// Walk outward along 16 directions and look down: the first spot with no ground under it is the edge.
	const FVector Feet = Target->GetActorLocation() - FVector(0.0f, 0.0f, Target->GetSimpleCollisionHalfHeight());
	const FCollisionQueryParams Query(SCENE_QUERY_STAT(FindEdge_AF), false, Target);
	const float Step = 150.0f;
	OutDistance = TNumericLimits<float>::Max();
	for (int32 Direction = 0; Direction < 16; ++Direction)
	{
		const float Angle = FMath::DegreesToRadians(Direction * 22.5f);
		const FVector Along(FMath::Cos(Angle), FMath::Sin(Angle), 0.0f);
		for (float Distance = Step; Distance <= SearchDistance && Distance < OutDistance; Distance += Step)
		{
			const FVector Spot = Feet + Along * Distance;
			FHitResult Hit;
			// Only level geometry counts as ground (not characters standing there).
			if (!World->LineTraceSingleByObjectType(Hit, Spot + FVector(0.0f, 0.0f, 300.0f), Spot - FVector(0.0f, 0.0f, 900.0f), FCollisionObjectQueryParams(ECC_WorldStatic), Query))
			{
				OutDistance = Distance;
				OutDirection = Along;
				break;
			}
		}
	}
	return OutDistance < TNumericLimits<float>::Max();
}

bool UAbilityEnemyAttack_AF::DragTowardEdge(ACharacterBase_AF* Target, float Strength, float MaxDistance)
{
	// Celestial Hook-Executioner (GDD 15: drags a player toward the edge of a platform): a long arc toward the nearest
	// edge. If the edge is closer than the drag, the hero goes over it (a fall: AFallZone_AF).
	FVector Direction;
	float EdgeDistance = 0.0f;
	if (!Target || !FindNearestEdge(Target, MaxDistance * 2.0f, Direction, EdgeDistance))
	{
		return false;
	}
	const float AirTime = 0.7f;
	const float Travel = FMath::Min(MaxDistance, EdgeDistance + 400.0f);
	const float Speed = FMath::Min(Strength, Travel / AirTime);
	// The rise gives the flight its AirTime under the target's own gravity (heroes fall faster than enemies since 2026-11-02).
	const float Lift = FMath::Abs(Target->GetCharacterMovement()->GetGravityZ()) * AirTime * 0.5f;
	Target->LaunchCharacter(Direction * Speed + FVector(0.0f, 0.0f, Lift), true, true);
	return true;
}

void UAbilityEnemyAttack_AF::LeaveZones(AEnemyCharacter_AF* Enemy, const FEnemyAttack_AF& Attack)
{
	if (Attack.LeaveZoneSeconds <= 0.0f || Attack.bProjectile)
	{
		return;
	}

	// Fire stays where the blow landed (GDD 15: "fire zones", "dangerous lines"): one zone in the middle of a circle,
	// a row of zones along a line. They hurt heroes only and burn out after LeaveZoneSeconds.
	const float Radius = Attack.LeaveZoneRadius > 0.0f ? Attack.LeaveZoneRadius : Attack.Size;
	auto SpawnZone = [&](const FVector& Location)
	{
		const FTransform Transform(FRotator::ZeroRotator, Location + FVector(0.0f, 0.0f, 4.0f));
		if (AStatusZone_AF* Zone = Enemy->GetWorld()->SpawnActorDeferred<AStatusZone_AF>(AStatusZone_AF::StaticClass(), Transform))
		{
			Zone->Effect = Attack.LeaveZoneEffect;
			Zone->Radius = Radius;
			Zone->BuildupPerSecond = Attack.LeaveZoneBuildup;
			Zone->Height = 150.0f;
			Zone->bAffectsEnemies = false;
			Zone->bShowLight = false;
			Zone->FinishSpawning(Transform);
			Zone->SetLifeSpan(Attack.LeaveZoneSeconds);
		}
	};

	for (const ATelegraphActor_AF* Telegraph : ActiveTelegraphs)
	{
		if (!Telegraph)
		{
			continue;
		}
		const FVector Start = Telegraph->GetActorLocation();
		const FVector Forward = Telegraph->GetActorForwardVector().GetSafeNormal2D();
		const bool bLine = Attack.Shape == ETelegraphShape_AF::Line || Attack.Placement == EAttackPlacement_AF::Radial;
		if (bLine)
		{
			for (float Along = Radius; Along < Attack.Reach; Along += Radius * 2.0f)
			{
				SpawnZone(Start + Forward * Along);
			}
		}
		else
		{
			SpawnZone(Start + Forward * Attack.Reach);
		}
	}
}

void UAbilityEnemyAttack_AF::SpawnSummons(AEnemyCharacter_AF* Enemy, const FEnemyAttack_AF& Attack)
{
	if (Attack.bCopyNearestAlly)
	{
		SpawnMirrorCopy(Enemy, Attack);
		return;
	}
	if (!Attack.SummonData)
	{
		return;
	}

	// Terminal Warden (GDD 15: places terminals that create dangerous lines between them): a terminal rises on every
	// marker spot; the first of each pair is linked to the second, so the current runs across where the hero stood.
	TArray<AEnemyCharacter_AF*> Raised;
	for (const ATelegraphActor_AF* Telegraph : ActiveTelegraphs)
	{
		if (!Telegraph)
		{
			continue;
		}
		const FVector Spot = Telegraph->GetActorLocation() + Telegraph->GetActorForwardVector() * (Attack.Shape == ETelegraphShape_AF::Circle ? Attack.Reach : 0.0f);
		const FTransform SpawnTransform(FRotator(0.0f, Enemy->GetActorRotation().Yaw, 0.0f), Spot + FVector(0.0f, 0.0f, 400.0f));
		AEnemyCharacter_AF* Summon = Enemy->GetWorld()->SpawnActorDeferred<AEnemyCharacter_AF>(AEnemyCharacter_AF::StaticClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
		if (!Summon)
		{
			continue;
		}
		Summon->SetEnemyData(Attack.SummonData);
		Summon->FinishSpawning(SpawnTransform);
		if (Attack.SummonLifetime > 0.0f)
		{
			Summon->SetLifeSpan(Attack.SummonLifetime);
		}
		Enemy->RegisterSummon(Summon, Attack.MaxSummons);
		Raised.Add(Summon);
	}
	for (int32 Index = 0; Index + 1 < Raised.Num(); Index += 2)
	{
		Raised[Index]->SetLinkPartner(Raised[Index + 1]);
	}
}

void UAbilityEnemyAttack_AF::SpawnMirrorCopy(AEnemyCharacter_AF* Enemy, const FEnemyAttack_AF& Attack)
{
	// Mirror Seed (GDD 15.9: creates a weak copy of the nearest enemy): the copy rises beside the original, turned the
	// same way, glassy, with a share of its health and damage. It breaks when its time is up or the seed dies.
	AEnemyCharacter_AF* Original = Enemy->FindMirrorTarget(Attack.TriggerDistance * 1.2f);
	if (!Original)
	{
		return;
	}
	const FVector Away = (Original->GetActorLocation() - Enemy->GetActorLocation()).GetSafeNormal2D();
	const FVector Side = FVector::CrossProduct(FVector::UpVector, Away.IsNearlyZero() ? Original->GetActorForwardVector() : Away);
	const FVector Spot = Original->GetActorLocation() + Side * (Original->GetSimpleCollisionRadius() * 2.0f + 300.0f) + FVector(0.0f, 0.0f, 100.0f);
	const FTransform SpawnTransform(Original->GetActorRotation(), Spot);
	AEnemyCharacter_AF* Copy = Enemy->GetWorld()->SpawnActorDeferred<AEnemyCharacter_AF>(Original->GetClass(), SpawnTransform, nullptr, nullptr, ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn);
	if (!Copy)
	{
		return;
	}
	Copy->SetEnemyData(const_cast<UEnemyData_AF*>(Original->GetEnemyData()));
	Copy->SetMirrorCopy(Attack.CopyHealthScale, Attack.CopyDamageScale);
	Copy->FinishSpawning(SpawnTransform);
	if (Attack.SummonLifetime > 0.0f)
	{
		Copy->SetLifeSpan(Attack.SummonLifetime);
	}
	Copy->SetCombatTarget(Enemy->GetCombatTarget());
	Enemy->RegisterSummon(Copy, Attack.MaxSummons);
}

void UAbilityEnemyAttack_AF::DestroyTelegraphs()
{
	for (ATelegraphActor_AF* Telegraph : ActiveTelegraphs)
	{
		if (Telegraph)
		{
			Telegraph->Destroy();
		}
	}
	ActiveTelegraphs.Reset();
	for (ATelegraphActor_AF* Island : IslandTelegraphs)
	{
		if (Island)
		{
			Island->Destroy();
		}
	}
	IslandTelegraphs.Reset();
	SafeIsland = nullptr;
}

void UAbilityEnemyAttack_AF::OnRecovered()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}

void UAbilityEnemyAttack_AF::EndAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, bool bReplicateEndAbility, bool bWasCancelled)
{
	// Interrupted attacks (posture break, death) must not leave a telegraph behind, a volley half fired or a leap pending.
	StopTracking();
	StopVolley();
	if (const AEnemyCharacter_AF* Enemy = GetEnemy())
	{
		Enemy->GetWorldTimerManager().ClearTimer(LeapTimer);
	}
	DestroyTelegraphs();

	if (AEnemyCharacter_AF* Enemy = GetEnemy())
	{
		Enemy->SetRotationLocked(false);
	}
	SetTelegraphing(false);

	Super::EndAbility(Handle, ActorInfo, ActivationInfo, bReplicateEndAbility, bWasCancelled);
}
