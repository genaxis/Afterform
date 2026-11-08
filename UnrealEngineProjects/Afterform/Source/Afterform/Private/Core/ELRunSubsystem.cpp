#include "Core/ELRunSubsystem.h"

#include "AbilitySystem/Attributes/ELHealthSet.h"
#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELPlayerController.h"
#include "Core/ELPlayerState.h"
#include "Core/ELSaveSubsystem.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Misc/Guid.h"
#include "UObject/SoftObjectPath.h"
#include "World/ELAbyssGenerator.h"

namespace ELRunSettings
{
	/** Above 0: every attempt uses this seed, so a run can be repeated. */
	static TAutoConsoleVariable<int32> FixedSeed(TEXT("Afterform.Run.Seed"), 0, TEXT("Above 0: every attempt uses this seed."));

	/** 1: the Heart of the Rift is open without three Guardians (for testers). */
	static TAutoConsoleVariable<int32> FinaleOpen(TEXT("Afterform.Finale.Open"), 0, TEXT("1: the Heart of the Rift is open without three defeated Guardians."));

	/** Key of the person at this machine: a name may change between launches, a profile may not lose its owner. */
	static const TCHAR* LocalKey = TEXT("Local");

	/** Switches saves from the console (the main menu does it for players); any slot from 1, a new number starts a new save. */
	static FAutoConsoleCommandWithWorldAndArgs UseProfileCommand(TEXT("Afterform.Save.UseProfile"), TEXT("Opens a save slot (1 or more)."),
		FConsoleCommandWithWorldAndArgsDelegate::CreateStatic([](const TArray<FString>& Arguments, UWorld* World)
		{
			if (UELRunSubsystem* Run = Arguments.Num() > 0 ? UELRunSubsystem::Get(World) : nullptr)
			{
				Run->UseProfile(FCString::Atoi(*Arguments[0]));
			}
		}));
}

UELRunSubsystem* UELRunSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<UELRunSubsystem>() : nullptr;
}

void UELRunSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<UELSaveSubsystem>();
	ApplyProfile();
}

void UELRunSubsystem::ApplyProfile()
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	const UELProfileSave* Profile = Save ? Save->GetProfile() : nullptr;
	Banked.Remove(ELRunSettings::LocalKey);
	ChosenHeroes.Remove(ELRunSettings::LocalKey);
	Saved = FELRunState();
	if (!Profile)
	{
		return;
	}
	Banked.Add(ELRunSettings::LocalKey, Profile->Banked);
	if (UClass* Hero = Profile->HeroPath.IsEmpty() ? nullptr : FSoftClassPath(Profile->HeroPath).TryLoadClass<AELHeroCharacter>())
	{
		ChosenHeroes.Add(ELRunSettings::LocalKey, Hero);
	}
	Save->LoadRunSave(Saved);
}

bool UELRunSubsystem::UseProfile(int32 Slot)
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (!Save || IsAttemptRunning())
	{
		return false;
	}
	Save->OpenProfile(Slot);
	ApplyProfile();
	return true;
}

void UELRunSubsystem::LeaveAttempt()
{
	// Nothing is banked and nothing is written: the run file keeps the last confirmed moment, and the hub offers it again.
	Run = FELRunState();
	Confirmed = FELRunState();
	ApplyProfile();
}

FString UELRunSubsystem::MakePlayerKey(const APlayerState* Player)
{
	const APlayerController* Controller = Player ? Player->GetPlayerController() : nullptr;
	if (Controller && Controller->IsLocalController())
	{
		return ELRunSettings::LocalKey;
	}

	// Names are not unique: in a built game every guest is called Player.
	if (!Player)
	{
		return FString();
	}
	return Player->GetUniqueId().IsValid() ? Player->GetUniqueId().ToString() : Player->GetPlayerName();
}

void UELRunSubsystem::RememberHero(const APlayerState* Player, TSubclassOf<AELHeroCharacter> HeroClass)
{
	if (!Player || !HeroClass)
	{
		return;
	}
	const FString Key = MakePlayerKey(Player);
	ChosenHeroes.Add(Key, HeroClass);

	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (Save && Key == ELRunSettings::LocalKey)
	{
		Save->GetProfile()->HeroPath = FSoftClassPath(HeroClass.Get()).ToString();
		Save->SaveProfileAtomic();
	}
}

void UELRunSubsystem::BeginAttempt()
{
	// Jumping away from a suspended attempt gives it up: it counts as lost, so leaving a bad run never pays better than losing it.
	if (HasSavedAttempt())
	{
		Run = Saved;
		Saved = FELRunState();
		FinishAttempt(EELAttemptOutcome::Defeat);
	}

	Run = FELRunState();
	Confirmed = FELRunState();
	Run.RunId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const int32 Fixed = ELRunSettings::FixedSeed.GetValueOnGameThread();
	Run.Seed = Fixed > 0 ? Fixed : FMath::RandRange(1, MAX_int32 - 1);
}

bool UELRunSubsystem::ResumeAttempt()
{
	if (!HasSavedAttempt())
	{
		return false;
	}
	Run = Saved;
	Confirmed = Saved;
	Saved = FELRunState();

	const FELPlayerRun* Record = Run.Players.Find(ELRunSettings::LocalKey);
	if (UClass* Hero = Record && !Record->HeroPath.IsEmpty() ? FSoftClassPath(Record->HeroPath).TryLoadClass<AELHeroCharacter>() : nullptr)
	{
		ChosenHeroes.Add(ELRunSettings::LocalKey, Hero);
	}
	return true;
}

void UELRunSubsystem::EnterPortal(const FELPortalSpec& Portal)
{
	Run.EnteredPortal = Portal;
	Run.VisitedDimensions.AddUnique(Portal.Dimension);
	++Run.RouteDepth;

	// A new dimension: nothing of the last one counts here, and a new second chance waits (GDD 23.15).
	Run.Dimension = FELDimensionProgress();
	ChangeInstability(Run, Portal.InstabilityDelta);
	for (TPair<FString, FELPlayerRun>& Entry : Run.Players)
	{
		Entry.Value.bSecondChanceUsed = false;
		Entry.Value.bHaloUsed = false;
	}
}

void UELRunSubsystem::Checkpoint(const TArray<AELHeroCharacter*>& Heroes)
{
	if (!IsAttemptRunning())
	{
		return;
	}
	StoreHeroes(Heroes);
	bSoloRun = Heroes.Num() <= 1;
	Confirmed = Run;
	WriteConfirmed();
}

void UELRunSubsystem::WriteConfirmed()
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (Save && bSoloRun)
	{
		Save->SaveRunState(Confirmed);
	}
}

void UELRunSubsystem::ChangeInstability(FELRunState& State, float Amount)
{
	const float Before = State.Instability;
	State.Instability = FMath::Clamp(Before + Amount, 0.0f, ELRoute::MaxInstability);
	if (Before < ELRoute::DangerThreshold && State.Instability >= ELRoute::DangerThreshold)
	{
		ChangeTempo(State, ELRoute::TempoDangerCrossed);
	}
}

void UELRunSubsystem::ChangeTempo(FELRunState& State, int32 Amount)
{
	State.Tempo = FMath::Clamp(State.Tempo + Amount, 0, ELRoute::MaxTempo);
}

void UELRunSubsystem::AddInstability(float Amount)
{
	ChangeInstability(Run, Amount);
}

void UELRunSubsystem::AddTempo(int32 Amount)
{
	ChangeTempo(Run, Amount);
}

void UELRunSubsystem::NoteGoalDone(float Seconds)
{
	bool bSecondChanceSpent = false;
	for (const TPair<FString, FELPlayerRun>& Entry : Run.Players)
	{
		bSecondChanceSpent |= Entry.Value.bSecondChanceUsed;
	}
	AddTempo((Seconds <= ELRoute::FastGoalSeconds ? ELRoute::TempoFastGoal : 0)
		+ (Run.EnteredPortal.RiskTier >= ELRoute::RiskyPortalTier ? ELRoute::TempoRiskyPortal : 0)
		+ (Run.Dimension.Falls == 0 ? ELRoute::TempoNoFall : 0)
		+ (bSecondChanceSpent ? 0 : ELRoute::TempoNoSecondChance));
}

FELWallet UELRunSubsystem::ScaleReward(const FELWallet& Reward) const
{
	FELWallet Scaled = Reward;
	// A Treasure portal: Echoes are worth half again in its dimension (2026-11-08).
	const float Treasure = GetDimensionPortalType() == EELPortalType::Treasure ? 1.5f : 1.0f;
	Scaled.Echoes = FMath::RoundToInt(Reward.Echoes * ELRoute::GetEchoBonus(GetInstabilityLevel()) * Treasure);
	return Scaled;
}

void UELRunSubsystem::NoteFall(const APlayerState* Player, EELFall Fall)
{
	if (!Player || !IsAttemptRunning())
	{
		return;
	}

	// Only the fall joins the file: the gains since the last confirmed moment stay unconfirmed, their enemies come back with a crash.
	const FString Key = MakePlayerKey(Player);
	for (FELRunState* State : { &Run, &Confirmed })
	{
		FELPlayerRun& Record = State->Players.FindOrAdd(Key);
		Record.bHaloUsed |= Fall == EELFall::Halo;
		Record.bSecondChanceUsed |= Fall == EELFall::SecondChance;

		const bool bRepeated = ++State->Dimension.Falls > 1;
		ChangeInstability(*State, bRepeated ? ELRoute::RepeatedFallInstability : ELRoute::FallInstability);
		ChangeTempo(*State, bRepeated ? ELRoute::TempoRepeatedFall : 0);
	}
	WriteConfirmed();
}

bool UELRunSubsystem::IsSecondChanceSpent(const APlayerState* Player) const
{
	const FELPlayerRun* Record = Player ? Run.Players.Find(MakePlayerKey(Player)) : nullptr;
	return Record && Record->bSecondChanceUsed && IsAttemptRunning();
}

int32 UELRunSubsystem::PickNextDimension() const
{
	TArray<int32> Left;
	for (int32 Dimension = 0; Dimension < ELAbyssGenerator::DimensionCount; ++Dimension)
	{
		if (!Run.VisitedDimensions.Contains(Dimension))
		{
			Left.Add(Dimension);
		}
	}
	if (Left.IsEmpty())
	{
		return 0;
	}
	FRandomStream Random(Run.Seed + Run.RouteDepth);
	return Left[Random.RandHelper(Left.Num())];
}

void UELRunSubsystem::FinishAttempt(EELAttemptOutcome Outcome)
{
	// GDD 19.2: all of the rest after a safe return, a quarter after a defeat; Seals are meta and never go.
	const float Keep = Outcome == EELAttemptOutcome::Defeat ? ELArtifacts::DefeatKeeps : 1.0f;
	for (const TPair<FString, FELPlayerRun>& Entry : Run.Players)
	{
		FELWallet Kept;
		Kept.Echoes = FMath::FloorToInt(Entry.Value.Wallet.Echoes * Keep);
		Kept.Memories = FMath::FloorToInt(Entry.Value.Wallet.Memories * Keep);
		Kept.Sparks = FMath::FloorToInt(Entry.Value.Wallet.Sparks * Keep);
		Kept.Seals = Entry.Value.Wallet.Seals;
		Banked.FindOrAdd(Entry.Key) += Kept;

		// A guest's progress belongs to the guest's own profile, on the guest's machine.
		const UWorld* World = GetGameInstance()->GetWorld();
		if (World && Entry.Key != ELRunSettings::LocalKey)
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				AELPlayerController* Guest = Cast<AELPlayerController>(It->Get());
				if (Guest && MakePlayerKey(Guest->PlayerState) == Entry.Key)
				{
					Guest->ClientBankAttempt(Kept, Run.RunId, Run.RouteDepth, (uint8)Outcome);
				}
			}
		}
	}
	LastOutcome = Outcome;
	LastDepth = Run.RouteDepth;
	bLastFinale = Outcome == EELAttemptOutcome::Victory && Run.EnteredPortal.Action == EELPortalAction::FinalRift;
	if (Run.Seed != 0)
	{
		WriteBank(Run.RunId, Run.RouteDepth, Outcome);
	}
	Run = FELRunState();
	Confirmed = FELRunState();
}

void UELRunSubsystem::WriteBank(const FString& RunId, int32 Depth, EELAttemptOutcome Outcome)
{
	// The profile first: with its mark in place, a crash before the last line can no longer pay this attempt twice.
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (!Save)
	{
		return;
	}
	UELProfileSave* Profile = Save->GetProfile();
	const FELWallet* Local = Banked.Find(ELRunSettings::LocalKey);
	Profile->Banked = Local ? *Local : FELWallet();
	Profile->LastBankedRunId = RunId;
	Profile->BestDepth = FMath::Max(Profile->BestDepth, Depth);
	Profile->Victories += Outcome == EELAttemptOutcome::Victory ? 1 : 0;
	Profile->Returns += Outcome == EELAttemptOutcome::Returned ? 1 : 0;
	Profile->Defeats += Outcome == EELAttemptOutcome::Defeat ? 1 : 0;
	++Profile->AttemptsTotal;
	Save->SaveProfileAtomic();
	Save->ClearRunSave();
}

bool UELRunSubsystem::IsFinaleOpen() const
{
	return ELRunSettings::FinaleOpen.GetValueOnGameThread() > 0 || GetGuardiansDefeated() >= GuardiansForFinale;
}

bool UELRunSubsystem::IsFinaleDone() const
{
	const UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	return Save && Save->GetProfile() && Save->GetProfile()->FinalesWon > 0;
}

int32 UELRunSubsystem::GetGuardiansDefeated() const
{
	const UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	return Save && Save->GetProfile() ? Save->GetProfile()->GuardiansDefeated.Num() : 0;
}

bool UELRunSubsystem::NoteGuardian(FName Code)
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	UELProfileSave* Profile = Save ? Save->GetProfile() : nullptr;
	if (!Profile || Code.IsNone() || Profile->GuardiansDefeated.Contains(Code.ToString()))
	{
		return false;
	}
	const bool bWasOpen = IsFinaleOpen();
	Profile->GuardiansDefeated.Add(Code.ToString());
	Save->SaveProfileAtomic();
	return !bWasOpen && IsFinaleOpen();
}

void UELRunSubsystem::NoteFinale()
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (UELProfileSave* Profile = Save ? Save->GetProfile() : nullptr)
	{
		++Profile->FinalesWon;
		Save->SaveProfileAtomic();
	}
}

void UELRunSubsystem::BeginFinale()
{
	BeginAttempt();
	FELPortalSpec Heart;
	Heart.Action = EELPortalAction::FinalRift;
	Heart.Type = EELPortalType::Normal;
	Heart.bActive = true;
	Heart.Dimension = ELAbyssGenerator::HeartDimension;
	Heart.RiskTier = 5;
	Heart.RewardTier = 5;
	Heart.Seed = Run.Seed;
	// The Heart is the culmination of its own attempt (GDD 26.4): the goal there is its boss, and only the way home follows.
	Run.RouteDepth = DimensionsPerAttempt - 1;
	EnterPortal(Heart);
}

const TArray<FString>& UELRunSubsystem::GetTreeNodes() const
{
	static const TArray<FString> None;
	const UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	return Save && Save->GetProfile() ? Save->GetProfile()->TreeNodes : None;
}

EELTreeNodeState UELRunSubsystem::GetNodeState(const FELTreeNode& Node) const
{
	const TArray<FString>& Owned = GetTreeNodes();
	if (Owned.Contains(Node.Id))
	{
		return EELTreeNodeState::Owned;
	}
	if (!ELReturnTree::GetNodeTag(Node.Id).IsValid())
	{
		return EELTreeNodeState::NotBuilt;
	}
	for (const TCHAR* Need : { Node.FirstNeed, Node.SecondNeed })
	{
		if (Need[0] != 0 && !Owned.Contains(Need))
		{
			return EELTreeNodeState::Locked;
		}
	}
	const FELWallet* Bank = Banked.Find(ELRunSettings::LocalKey);
	const FELWallet Price = ELReturnTree::GetPrice(Node.Tier);
	const bool bCanPay = Bank && Bank->Echoes >= Price.Echoes && Bank->Memories >= Price.Memories && Bank->Sparks >= Price.Sparks;
	return bCanPay ? EELTreeNodeState::Available : EELTreeNodeState::TooDear;
}

bool UELRunSubsystem::BuyTreeNode(const FString& Id)
{
	const FELTreeNode* Node = ELReturnTree::Find(Id);
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (!Node || !Save || IsAttemptRunning() || GetNodeState(*Node) != EELTreeNodeState::Available)
	{
		return false;
	}

	// The bank pays, the node stays for good (GDD 18.1); one write keeps both or neither.
	FELWallet& Bank = Banked.FindOrAdd(ELRunSettings::LocalKey);
	const FELWallet Price = ELReturnTree::GetPrice(Node->Tier);
	Bank.Echoes -= Price.Echoes;
	Bank.Memories -= Price.Memories;
	Bank.Sparks -= Price.Sparks;
	UELProfileSave* Profile = Save->GetProfile();
	Profile->Banked = Bank;
	Profile->TreeNodes.AddUnique(Id);
	Save->SaveProfileAtomic();
	return true;
}

void UELRunSubsystem::BankForGuest(const FELWallet& Kept, const FString& RunId, int32 Depth, EELAttemptOutcome Outcome)
{
	UELSaveSubsystem* Save = GetGameInstance()->GetSubsystem<UELSaveSubsystem>();
	if (!Save || Save->GetProfile()->LastBankedRunId == RunId)
	{
		return;
	}
	Banked.FindOrAdd(ELRunSettings::LocalKey) += Kept;
	LastOutcome = Outcome;
	LastDepth = Depth;
	WriteBank(RunId, Depth, Outcome);
}

void UELRunSubsystem::Earn(AELPlayerState* Player, const FELWallet& Reward)
{
	if (Player)
	{
		FELPlayerRun& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
		Record.Wallet += Reward;
		Player->SetRunRecord(Record.Wallet, Record.Artifacts);
	}
}

void UELRunSubsystem::EarnForEveryone(const UWorld* World, const FELWallet& Reward)
{
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* Player : GameState->PlayerArray)
	{
		Earn(Cast<AELPlayerState>(Player), Reward);
	}
}

bool UELRunSubsystem::Pay(AELPlayerState* Player, int32 Echoes, int32 Memories)
{
	if (!Player)
	{
		return false;
	}
	FELPlayerRun& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
	if (Record.Wallet.Echoes < Echoes || Record.Wallet.Memories < Memories)
	{
		return false;
	}
	Record.Wallet.Echoes -= Echoes;
	Record.Wallet.Memories -= Memories;
	Player->SetRunRecord(Record.Wallet, Record.Artifacts);
	return true;
}

void UELRunSubsystem::AddArtifact(AELPlayerState* Player, EELArtifact Artifact)
{
	if (Player && Artifact != EELArtifact::None)
	{
		FELPlayerRun& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
		Record.Artifacts.AddUnique(Artifact);
		Player->SetRunRecord(Record.Wallet, Record.Artifacts);
	}
}

void UELRunSubsystem::NoteEnemyDefeated(AELEnemyCharacter* Enemy, AActor* Killer)
{
	if (!Enemy || !IsAttemptRunning())
	{
		return;
	}
	const FELWallet Reward = ScaleReward(ELArtifacts::RollEnemyReward(Enemy));
	EarnForEveryone(Enemy->GetWorld(), Reward);

	// The Mark of the Final Strike answers the hero who finished the enemy; the instigator may be the hero or its player state.
	const APlayerState* KillerState = Cast<APlayerState>(Killer);
	AELHeroCharacter* Finisher = KillerState ? KillerState->GetPawn<AELHeroCharacter>() : Cast<AELHeroCharacter>(Killer);
	if (Finisher && ELArtifacts::HeroHas(Finisher, EELArtifact::MarkOfFinalStrike))
	{
		const float Restored = FMath::Min(Finisher->GetResource() + Finisher->GetMaxResource() * ELArtifacts::FinalStrikeResource, Finisher->GetMaxResource());
		Finisher->GetELAbilitySystem()->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), Restored);
	}

	// The Execution Shard answers every owner: a personal wave from each.
	if (ELArtifacts::IsElite(Enemy))
	{
		if (const AGameStateBase* GameState = Enemy->GetWorld()->GetGameState())
		{
			for (APlayerState* Player : GameState->PlayerArray)
			{
				AELHeroCharacter* Hero = Player ? Player->GetPawn<AELHeroCharacter>() : nullptr;
				if (ELArtifacts::HeroHas(Hero, EELArtifact::ExecutionShard))
				{
					ELArtifacts::ReleaseExecutionWave(Hero, Enemy->GetActorLocation());
				}
			}
		}
	}
}

void UELRunSubsystem::StoreHeroes(const TArray<AELHeroCharacter*>& Heroes)
{
	for (const AELHeroCharacter* Hero : Heroes)
	{
		const APlayerState* Player = Hero ? Hero->GetPlayerState() : nullptr;
		if (Player && Hero->GetMaxHealth() > 0.0f && IsAttemptRunning())
		{
			FELPlayerRun& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
			Record.HeroPath = FSoftClassPath(Hero->GetClass()).ToString();
			Record.HealthFraction = FMath::Clamp(Hero->GetHealth() / Hero->GetMaxHealth(), 0.01f, 1.0f);
			Record.Resource = Hero->GetResource();
			if (const UELAbilitySystemComponent* AbilitySystem = Hero->GetELAbilitySystem())
			{
				Record.UltimateCharge = AbilitySystem->GetNumericAttribute(UELResourceSet::GetUltimateChargeAttribute());
			}
		}
	}
}

void UELRunSubsystem::RestorePlayer(AELPlayerState* Player, AELHeroCharacter* Hero)
{
	const FELPlayerRun* Record = Player ? Run.Players.Find(MakePlayerKey(Player)) : nullptr;
	if (!Record || !IsAttemptRunning())
	{
		return;
	}
	Player->SetRunRecord(Record->Wallet, Record->Artifacts);
	if (Record->bHaloUsed)
	{
		Player->MarkHaloUsed();
	}

	UELAbilitySystemComponent* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (AbilitySystem && Record->HealthFraction >= 0.0f)
	{
		AbilitySystem->SetNumericAttributeBase(UELHealthSet::GetHealthAttribute(), Hero->GetMaxHealth() * Record->HealthFraction);
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), Record->Resource);
		AbilitySystem->SetNumericAttributeBase(UELResourceSet::GetUltimateChargeAttribute(), Record->UltimateCharge);
	}
}

FELWallet UELRunSubsystem::GetBanked(const APlayerState* Player) const
{
	const FELWallet* Found = Player ? Banked.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? *Found : FELWallet();
}

UClass* UELRunSubsystem::FindHero(const APlayerState* Player) const
{
	const TSubclassOf<AELHeroCharacter>* Found = Player ? ChosenHeroes.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? Found->Get() : nullptr;
}
