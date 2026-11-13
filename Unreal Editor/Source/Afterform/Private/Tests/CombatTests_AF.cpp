// Automated checks of the combat core. Run them in the editor: Tools -> Session Frontend -> Automation -> "Afterform",
// or from the command line with -ExecCmds="Automation RunTests Afterform".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystem/Effects/DamageExecution_AF.h"
#include "AbilitySystem/Effects/GameplayEffects_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"

namespace CombatTestUtils_AF
{
	/** Creates an empty game world that is "playing", and destroys it when the scope ends. */
	struct FScopedTestWorld
	{
		UWorld* World = nullptr;

		FScopedTestWorld()
		{
			World = UWorld::CreateWorld(EWorldType::Game, false, TEXT("CombatTestWorld_AF"));
			FWorldContext& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
			Context.SetCurrentWorld(World);
			World->InitializeActorsForPlay(FURL());

			// There is no game mode in this world, so start play directly: actors spawned from now on get BeginPlay.
			World->GetWorldSettings()->NotifyBeginPlay();
		}

		~FScopedTestWorld()
		{
			World->EndPlay(EEndPlayReason::Destroyed);
			GEngine->DestroyWorldContext(World);
			World->DestroyWorld(false);
		}

		/** Spawns an enemy (it initializes its own ability system and attributes in BeginPlay). */
		AEnemyCharacter_AF* SpawnEnemy(const FVector& Location, float Yaw) const
		{
			FActorSpawnParameters Parameters;
			Parameters.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			return World->SpawnActor<AEnemyCharacter_AF>(AEnemyCharacter_AF::StaticClass(), Location, FRotator(0.0f, Yaw, 0.0f), Parameters);
		}
	};

	/** Applies the standard damage effect from Source to Target, exactly like abilities do. */
	static void ApplyDamage(ACharacterBase_AF* Source, ACharacterBase_AF* Target, float Damage, float Posture, FGameplayTag DamageType = FGameplayTag())
	{
		UAbilitySystemComponent* SourceAbilitySystem = Source->GetAbilitySystemComponent();
		UAbilitySystemComponent* TargetAbilitySystem = Target->GetAbilitySystemComponent();
		if (!SourceAbilitySystem || !TargetAbilitySystem)
		{
			return;
		}

		FGameplayEffectContextHandle Context = SourceAbilitySystem->MakeEffectContext();
		Context.AddInstigator(Source, Source);
		Context.AddOrigin(Source->GetActorLocation());

		FGameplayEffectSpecHandle Spec = SourceAbilitySystem->MakeOutgoingSpec(UDamageEffect_AF::StaticClass(), 1.0f, Context);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataDamage, Damage);
		Spec.Data->SetSetByCallerMagnitude(GameplayTags_AF::DataPosture, Posture);
		if (DamageType.IsValid())
		{
			Spec.Data->AddDynamicAssetTag(DamageType);
		}
		SourceAbilitySystem->ApplyGameplayEffectSpecToTarget(*Spec.Data.Get(), TargetAbilitySystem);
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDamageTest_AF, "Afterform.Combat.DamageAndPosture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDamageTest_AF::RunTest(const FString& Parameters)
{
	using namespace CombatTestUtils_AF;
	FScopedTestWorld TestWorld;

	// Attacker looks along +X at the defender, the defender looks back.
	AEnemyCharacter_AF* Attacker = TestWorld.SpawnEnemy(FVector(0.0f, 0.0f, 100.0f), 0.0f);
	AEnemyCharacter_AF* Defender = TestWorld.SpawnEnemy(FVector(300.0f, 0.0f, 100.0f), 180.0f);
	if (!TestNotNull(TEXT("Attacker spawned"), Attacker) || !TestNotNull(TEXT("Defender spawned"), Defender))
	{
		return false;
	}

	TestEqual(TEXT("Default enemy health"), Defender->GetHealth(), 55.0f);
	TestEqual(TEXT("Default enemy posture"), Defender->GetPosture(), 40.0f);

	// Plain hit.
	ApplyDamage(Attacker, Defender, 10.0f, 5.0f);
	TestEqual(TEXT("Health after a 10 damage hit"), Defender->GetHealth(), 45.0f);
	TestEqual(TEXT("Posture after a 5 posture hit"), Defender->GetPosture(), 35.0f);

	// Breaking posture opens the target and stuns it.
	ApplyDamage(Attacker, Defender, 0.0f, 50.0f);
	TestTrue(TEXT("Broken posture gives State.Open"), Defender->HasGameplayTag(GameplayTags_AF::StateOpen));
	TestTrue(TEXT("Broken posture gives State.Stunned"), Defender->HasGameplayTag(GameplayTags_AF::StateStunned));

	// Open targets take +50% damage.
	ApplyDamage(Attacker, Defender, 10.0f, 0.0f);
	TestEqual(TEXT("Open target takes 15 from a 10 hit"), Defender->GetHealth(), 30.0f);

	// Lethal damage kills exactly once and marks the target dead.
	ApplyDamage(Attacker, Defender, 500.0f, 0.0f);
	TestEqual(TEXT("Health never goes below zero"), Defender->GetHealth(), 0.0f);
	TestTrue(TEXT("Dead target has State.Dead"), Defender->HasGameplayTag(GameplayTags_AF::StateDead));
	TestFalse(TEXT("Dead target is not alive"), Defender->IsAlive());

	// Dead targets ignore further damage (no negative health, no second death).
	ApplyDamage(Attacker, Defender, 10.0f, 0.0f);
	TestEqual(TEXT("Dead target ignores damage"), Defender->GetHealth(), 0.0f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FCombatDefenseTest_AF, "Afterform.Combat.BlockDodgeInvulnerability",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FCombatDefenseTest_AF::RunTest(const FString& Parameters)
{
	using namespace CombatTestUtils_AF;
	FScopedTestWorld TestWorld;

	AEnemyCharacter_AF* Attacker = TestWorld.SpawnEnemy(FVector(0.0f, 0.0f, 100.0f), 0.0f);
	AEnemyCharacter_AF* Defender = TestWorld.SpawnEnemy(FVector(300.0f, 0.0f, 100.0f), 180.0f);
	if (!TestNotNull(TEXT("Attacker spawned"), Attacker) || !TestNotNull(TEXT("Defender spawned"), Defender))
	{
		return false;
	}

	UAbilitySystemComponent* DefenderAbilitySystem = Defender->GetAbilitySystemComponent();

	// Normal block facing the attacker: 75% less health damage, posture still hit.
	DefenderAbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateBlocking);
	ApplyDamage(Attacker, Defender, 20.0f, 10.0f);
	TestEqual(TEXT("Blocked hit deals 25% damage"), Defender->GetHealth(), 50.0f);
	TestEqual(TEXT("Blocked hit still hits posture"), Defender->GetPosture(), 30.0f);

	// Perfect block: nothing gets through.
	DefenderAbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StatePerfectBlockWindow);
	ApplyDamage(Attacker, Defender, 20.0f, 10.0f);
	TestEqual(TEXT("Perfect block negates health damage"), Defender->GetHealth(), 50.0f);
	TestEqual(TEXT("Perfect block negates posture damage"), Defender->GetPosture(), 30.0f);
	DefenderAbilitySystem->RemoveLooseGameplayTag(GameplayTags_AF::StatePerfectBlockWindow);

	// Unblockable hits ignore the guard.
	ApplyDamage(Attacker, Defender, 10.0f, 0.0f, GameplayTags_AF::DamageTypeUnblockable);
	TestEqual(TEXT("Unblockable hit ignores the block"), Defender->GetHealth(), 40.0f);

	// A block does not protect the back.
	Defender->SetActorRotation(FRotator(0.0f, 0.0f, 0.0f));
	ApplyDamage(Attacker, Defender, 10.0f, 0.0f);
	TestEqual(TEXT("Block does not cover attacks from behind"), Defender->GetHealth(), 30.0f);
	DefenderAbilitySystem->RemoveLooseGameplayTag(GameplayTags_AF::StateBlocking);

	// Dodging and invulnerability avoid everything.
	DefenderAbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateDodging);
	ApplyDamage(Attacker, Defender, 10.0f, 10.0f);
	TestEqual(TEXT("Dodging avoids damage"), Defender->GetHealth(), 30.0f);
	DefenderAbilitySystem->RemoveLooseGameplayTag(GameplayTags_AF::StateDodging);

	DefenderAbilitySystem->AddLooseGameplayTag(GameplayTags_AF::StateReturnProtection);
	ApplyDamage(Attacker, Defender, 10.0f, 10.0f);
	TestEqual(TEXT("Return protection avoids damage"), Defender->GetHealth(), 30.0f);
	DefenderAbilitySystem->RemoveLooseGameplayTag(GameplayTags_AF::StateReturnProtection);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FResourceAndCooldownTest_AF, "Afterform.Combat.ResourceAndTimedTags",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FResourceAndCooldownTest_AF::RunTest(const FString& Parameters)
{
	using namespace CombatTestUtils_AF;
	FScopedTestWorld TestWorld;

	// The player state owns the hero's ability system; it works even without a pawn.
	APlayerState_AF* PlayerState = TestWorld.World->SpawnActor<APlayerState_AF>();
	if (!TestNotNull(TEXT("Player state spawned"), PlayerState))
	{
		return false;
	}

	UAbilitySystemComponent_AF* AbilitySystem = PlayerState->GetELAbilitySystem();
	AbilitySystem->InitAbilityActorInfo(PlayerState, PlayerState);
	const UResourceSet_AF* ResourceSet = AbilitySystem->GetSet<UResourceSet_AF>();
	if (!TestNotNull(TEXT("Resource set registered"), ResourceSet))
	{
		return false;
	}

	AbilitySystem->ChangeResource(40.0f);
	TestEqual(TEXT("Resource gain"), ResourceSet->GetResource(), 40.0f);

	AbilitySystem->ChangeResource(150.0f);
	TestEqual(TEXT("Resource is capped at its maximum"), ResourceSet->GetResource(), 100.0f);

	AbilitySystem->ChangeResource(-130.0f);
	TestEqual(TEXT("Resource never goes below zero"), ResourceSet->GetResource(), 0.0f);

	// Timed tags power cooldowns and short states.
	AbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::CooldownDodge), 2.0f);
	TestTrue(TEXT("Timed tag is granted"), AbilitySystem->HasMatchingGameplayTag(GameplayTags_AF::CooldownDodge));
	const float Remaining = AbilitySystem->GetCooldownRemaining(GameplayTags_AF::CooldownDodge);
	TestTrue(TEXT("Cooldown remaining is reported"), Remaining > 1.9f && Remaining <= 2.0f);
	TestEqual(TEXT("Unknown cooldown is zero"), AbilitySystem->GetCooldownRemaining(GameplayTags_AF::CooldownHeavy), 0.0f);

	// The Return Protocol scar lowers maximum health by 10%.
	const UHealthSet_AF* HealthSet = AbilitySystem->GetSet<UHealthSet_AF>();
	const float MaxHealthBefore = HealthSet->GetMaxHealth();
	AbilitySystem->ApplyGameplayEffectToSelf(GetDefault<UReturnScarEffect_AF>(), 1.0f, AbilitySystem->MakeEffectContext());
	TestEqual(TEXT("Scar lowers max health by 10%"), HealthSet->GetMaxHealth(), MaxHealthBefore * 0.9f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FWeakPointTest_AF, "Afterform.Combat.WeakPoints",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FWeakPointTest_AF::RunTest(const FString& Parameters)
{
	using namespace CombatTestUtils_AF;
	FScopedTestWorld TestWorld;

	// The target faces the shooter. Fallback weak point: head, 54 cm forward and 210 cm up, radius 72.
	AEnemyCharacter_AF* Shooter = TestWorld.SpawnEnemy(FVector(0.0f, 0.0f, 100.0f), 0.0f);
	AEnemyCharacter_AF* Target = TestWorld.SpawnEnemy(FVector(1800.0f, 0.0f, 100.0f), 180.0f);
	if (!TestNotNull(TEXT("Shooter spawned"), Shooter) || !TestNotNull(TEXT("Target spawned"), Target))
	{
		return false;
	}

	const FVector WeakPoint = Target->GetWeakPointLocation();
	TestTrue(TEXT("Weak point follows the enemy's rotation"), WeakPoint.Equals(FVector(1746.0f, 0.0f, 310.0f), 0.5f));

	// A shot along +X at head height goes through the weak point; at chest height it does not.
	const FVector Forward(1.0f, 0.0f, 0.0f);
	const float ArrowRadius = 24.0f;
	TestTrue(TEXT("Shot through the head hits the weak point"), Target->IsWeakPointHit(FVector(1620.0f, 0.0f, 310.0f), Forward, ArrowRadius));
	TestFalse(TEXT("Shot at the chest misses the weak point"), Target->IsWeakPointHit(FVector(1620.0f, 0.0f, 100.0f), Forward, ArrowRadius));
	TestTrue(TEXT("Shot 90 cm off still touches it (72 + 24)"), Target->IsWeakPointHit(FVector(1620.0f, 0.0f, 220.0f), Forward, ArrowRadius));
	TestFalse(TEXT("Shot 114 cm off misses an unmarked weak point"), Target->IsWeakPointHit(FVector(1620.0f, 0.0f, 196.0f), Forward, ArrowRadius));

	// Marking enlarges the weak point; marking again restarts the timer instead of stacking.
	UAbilitySystemComponent_AF* TargetAbilitySystem = Target->GetELAbilitySystem();
	TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 8.0f, true);
	TargetAbilitySystem->ApplyTimedTags(FGameplayTagContainer(GameplayTags_AF::StateMarked), 8.0f, true);
	TestTrue(TEXT("Target is marked"), Target->IsMarked());
	TestEqual(TEXT("Re-marking refreshes instead of stacking"), TargetAbilitySystem->GetGameplayTagCount(GameplayTags_AF::StateMarked), 1);
	TestTrue(TEXT("Marked weak point is easier to hit (108 + 24)"), Target->IsWeakPointHit(FVector(1620.0f, 0.0f, 196.0f), Forward, ArrowRadius));

	// A weak point on the back cannot be hit through the chest.
	const FVector BackOutward(-1.0f, 0.0f, 0.0f);
	TestTrue(TEXT("Back weak point is hit from behind"), AEnemyCharacter_AF::DoesShotPassThroughWeakPoint(FVector::ZeroVector, BackOutward, 72.0f, FVector(-900.0f, 0.0f, 0.0f), Forward, ArrowRadius));
	TestFalse(TEXT("Back weak point is not hit from the front"), AEnemyCharacter_AF::DoesShotPassThroughWeakPoint(FVector::ZeroVector, BackOutward, 72.0f, FVector(900.0f, 0.0f, 0.0f), -Forward, ArrowRadius));

	// Damage rule: double health damage, +50% posture damage.
	ApplyDamage(Shooter, Target, 10.0f, 10.0f, GameplayTags_AF::DamageWeakPoint);
	TestEqual(TEXT("Weak point hit deals double damage"), Target->GetHealth(), 35.0f);
	TestEqual(TEXT("Weak point hit deals +50% posture damage"), Target->GetPosture(), 25.0f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
