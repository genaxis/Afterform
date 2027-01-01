#include "Core/RunSubsystem_AF.h"

#include "Data/DimensionData_AF.h"
#include "Data/ArtifactData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "Data/RouteData_AF.h"
#include "AbilitySystem/Attributes/HealthSet_AF.h"
#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/SessionSubsystem_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/SaveSubsystem_AF.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerState.h"
#include "HAL/IConsoleManager.h"
#include "Math/RandomStream.h"
#include "Misc/Guid.h"
#include "UObject/SoftObjectPath.h"
#include "World/AbyssGenerator_AF.h"

namespace RunSettings_AF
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
			if (URunSubsystem_AF* Run = Arguments.Num() > 0 ? URunSubsystem_AF::Get(World) : nullptr)
			{
				Run->UseProfile(FCString::Atoi(*Arguments[0]));
			}
		}));
}

URunSubsystem_AF* URunSubsystem_AF::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GameInstance = World ? World->GetGameInstance() : nullptr;
	return GameInstance ? GameInstance->GetSubsystem<URunSubsystem_AF>() : nullptr;
}

void URunSubsystem_AF::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	Collection.InitializeDependency<USaveSubsystem_AF>();
	ApplyProfile();
}

void URunSubsystem_AF::ApplyProfile()
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	const UProfileSave_AF* Profile = Save ? Save->GetProfile() : nullptr;
	Banked.Remove(RunSettings_AF::LocalKey);
	ChosenHeroes.Remove(RunSettings_AF::LocalKey);
	Saved = FRunState_AF();
	if (!Profile)
	{
		return;
	}
	Banked.Add(RunSettings_AF::LocalKey, Profile->Banked);
	if (UClass* Hero = Profile->HeroPath.IsEmpty() ? nullptr : FSoftClassPath(Profile->HeroPath).TryLoadClass<AHeroCharacter_AF>())
	{
		ChosenHeroes.Add(RunSettings_AF::LocalKey, Hero);
	}
	Save->LoadRunSave(Saved);
}

bool URunSubsystem_AF::UseProfile(int32 Slot)
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (!Save || IsAttemptRunning())
	{
		return false;
	}
	Save->OpenProfile(Slot);
	ApplyProfile();
	return true;
}

void URunSubsystem_AF::LeaveAttempt()
{
	// Nothing is banked and nothing is written: the run file keeps the last confirmed moment, and the hub offers it again.
	Run = FRunState_AF();
	Confirmed = FRunState_AF();
	ApplyProfile();
}

FString URunSubsystem_AF::MakePlayerKey(const APlayerState* Player)
{
	const APlayerController* Controller = Player ? Player->GetPlayerController() : nullptr;
	if (Controller && Controller->IsLocalController())
	{
		return RunSettings_AF::LocalKey;
	}

	// Names are not unique: in a built game every guest is called Player.
	if (!Player)
	{
		return FString();
	}
	return Player->GetUniqueId().IsValid() ? Player->GetUniqueId().ToString() : Player->GetPlayerName();
}

void URunSubsystem_AF::RememberHero(const APlayerState* Player, TSubclassOf<AHeroCharacter_AF> HeroClass)
{
	if (!Player || !HeroClass)
	{
		return;
	}
	const FString Key = MakePlayerKey(Player);
	ChosenHeroes.Add(Key, HeroClass);

	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (Save && Key == RunSettings_AF::LocalKey)
	{
		Save->GetProfile()->HeroPath = FSoftClassPath(HeroClass.Get()).ToString();
		Save->SaveProfileAtomic();
	}
}

void URunSubsystem_AF::BeginAttempt()
{
	// Jumping away from a suspended attempt gives it up: it counts as lost, so leaving a bad run never pays better than losing it.
	if (HasSavedAttempt())
	{
		Run = Saved;
		Saved = FRunState_AF();
		FinishAttempt(EAttemptOutcome_AF::Defeat);
	}

	Run = FRunState_AF();
	Run.Tempo = GameData_AF::GetRoute()->StartTempo;
	Confirmed = Run;
	Run.RunId = FGuid::NewGuid().ToString(EGuidFormats::Digits);
	const int32 Fixed = RunSettings_AF::FixedSeed.GetValueOnGameThread();
	Run.Seed = Fixed > 0 ? Fixed : FMath::RandRange(1, MAX_int32 - 1);
}

bool URunSubsystem_AF::ResumeAttempt()
{
	if (!HasSavedAttempt())
	{
		return false;
	}
	Run = Saved;
	Confirmed = Saved;
	Saved = FRunState_AF();

	const FPlayerRun_AF* Record = Run.Players.Find(RunSettings_AF::LocalKey);
	if (UClass* Hero = Record && !Record->HeroPath.IsEmpty() ? FSoftClassPath(Record->HeroPath).TryLoadClass<AHeroCharacter_AF>() : nullptr)
	{
		ChosenHeroes.Add(RunSettings_AF::LocalKey, Hero);
	}
	return true;
}

void URunSubsystem_AF::EnterPortal(const FPortalSpec_AF& Portal)
{
	NoteStatForEveryone(GetGameInstance()->GetWorld(), EStat_AF::PortalEntered);
	Run.EnteredPortal = Portal;
	Run.VisitedDimensions.AddUnique(Portal.Dimension);
	++Run.RouteDepth;
	Run.bInAbyss = false;
	if (Portal.Site >= 0)
	{
		Run.SpentSites.AddUnique(Portal.Site);
	}

	// A new dimension: nothing of the last one counts here, and a new second chance waits (GDD 23.15).
	Run.Dimension = FDimensionProgress_AF();
	ChangeInstability(Run, Portal.InstabilityDelta);
	ForgetFalls();
}

void URunSubsystem_AF::NoteBackInAbyss()
{
	Run.bInAbyss = true;
	ForgetFalls();
}

void URunSubsystem_AF::ForgetFalls()
{
	// The hero's state is made anew on every map and reads these marks (AGameMode_AF::HandleStartingNewPlayer):
	// a mark left standing would bring the scar of the last dimension along.
	for (TPair<FString, FPlayerRun_AF>& Entry : Run.Players)
	{
		Entry.Value.bSecondChanceUsed = false;
		Entry.Value.bHaloUsed = false;
	}
}

void URunSubsystem_AF::Checkpoint(const TArray<AHeroCharacter_AF*>& Heroes)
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

void URunSubsystem_AF::WriteConfirmed()
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (Save && bSoloRun)
	{
		Save->SaveRunState(Confirmed);
	}
}

void URunSubsystem_AF::ChangeInstability(FRunState_AF& State, float Amount)
{
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	const float Before = State.Instability;
	State.Instability = FMath::Clamp(Before + Amount, 0.0f, RouteData->MaxInstability);
	if (Before < RouteData->DangerThreshold && State.Instability >= RouteData->DangerThreshold)
	{
		ChangeTempo(State, RouteData->TempoDangerCrossed);
	}
}

void URunSubsystem_AF::ChangeTempo(FRunState_AF& State, int32 Amount)
{
	State.Tempo = FMath::Clamp(State.Tempo + Amount, 0, GameData_AF::GetRoute()->MaxTempo);
}

void URunSubsystem_AF::AddInstability(float Amount)
{
	ChangeInstability(Run, Amount);
}

void URunSubsystem_AF::AddTempo(int32 Amount)
{
	ChangeTempo(Run, Amount);
}

void URunSubsystem_AF::NoteGoalDone(float Seconds)
{
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	NoteStatForEveryone(GetGameInstance()->GetWorld(), EStat_AF::DimensionCleared);
	bool bSecondChanceSpent = false;
	for (const TPair<FString, FPlayerRun_AF>& Entry : Run.Players)
	{
		bSecondChanceSpent |= Entry.Value.bSecondChanceUsed;
	}
	AddTempo((Seconds <= RouteData->FastGoalSeconds ? RouteData->TempoFastGoal : 0)
		+ (Run.EnteredPortal.RiskTier >= RouteData->RiskyPortalTier ? RouteData->TempoRiskyPortal : 0)
		+ (Run.Dimension.Falls == 0 ? RouteData->TempoNoFall : 0)
		+ (bSecondChanceSpent ? 0 : RouteData->TempoNoSecondChance));
}

FWallet_AF URunSubsystem_AF::ScaleReward(const FWallet_AF& Reward) const
{
	FWallet_AF Scaled = Reward;
	// A Treasure portal: Echoes are worth more in its dimension (2026-11-08; the number is data, DA_Dimensions).
	const float Treasure = GameData_AF::GetDimensions()->FindType(GetDimensionPortalType()).EchoesScale;
	Scaled.Echoes = FMath::RoundToInt(Reward.Echoes * Route_AF::GetEchoBonus(GetInstabilityLevel()) * Treasure);
	return Scaled;
}

void URunSubsystem_AF::NoteFall(const APlayerState* Player, EFall_AF Fall)
{
	if (!Player || !IsAttemptRunning())
	{
		return;
	}

	// Only the fall joins the file: the gains since the last confirmed moment stay unconfirmed, their enemies come back with a crash.
	const URouteData_AF* RouteData = GameData_AF::GetRoute();
	const FString Key = MakePlayerKey(Player);
	for (FRunState_AF* State : { &Run, &Confirmed })
	{
		FPlayerRun_AF& Record = State->Players.FindOrAdd(Key);
		Record.bHaloUsed |= Fall == EFall_AF::Halo;
		Record.bSecondChanceUsed |= Fall == EFall_AF::SecondChance;

		const bool bRepeated = ++State->Dimension.Falls > 1;
		ChangeInstability(*State, bRepeated ? RouteData->RepeatedFallInstability : RouteData->FallInstability);
		ChangeTempo(*State, bRepeated ? RouteData->TempoRepeatedFall : 0);
	}
	WriteConfirmed();
}

bool URunSubsystem_AF::IsSecondChanceSpent(const APlayerState* Player) const
{
	const FPlayerRun_AF* Record = Player ? Run.Players.Find(MakePlayerKey(Player)) : nullptr;
	return Record && Record->bSecondChanceUsed && IsAttemptRunning();
}

int32 URunSubsystem_AF::PickNextDimension() const
{
	TArray<int32> Left;
	for (const int32 Dimension : AbyssGenerator_AF::GetDrawnDimensions())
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

FPortalSpec_AF URunSubsystem_AF::GetAbyssPortal(const FPortalSpec_AF& Generated) const
{
	FPortalSpec_AF Spec = Generated;
	if (!IsAttemptRunning())
	{
		return Spec;
	}
	if (IsRouteComplete() || Run.SpentSites.Contains(Spec.Site))
	{
		Spec.bActive = false;
		Spec.bSpent = true;
		return Spec;
	}
	if (!Run.VisitedDimensions.Contains(Spec.Dimension))
	{
		return Spec;
	}

	// The same answer on every machine and after a crash: the draw follows the portal's own seed.
	TArray<int32> SameWorld;
	TArray<int32> Others;
	for (const int32 Dimension : AbyssGenerator_AF::GetDrawnDimensions())
	{
		if (!Run.VisitedDimensions.Contains(Dimension))
		{
			(AbyssGenerator_AF::GetDimensionWorld(Dimension) == Spec.World ? SameWorld : Others).Add(Dimension);
		}
	}
	const TArray<int32>& Pool = SameWorld.IsEmpty() ? Others : SameWorld;
	if (Pool.IsEmpty())
	{
		Spec.bActive = false;
		Spec.bSpent = true;
		return Spec;
	}
	FRandomStream Random(Spec.Seed + Run.RouteDepth);
	Spec.Dimension = Pool[Random.RandHelper(Pool.Num())];
	Spec.World = AbyssGenerator_AF::GetDimensionWorld(Spec.Dimension);
	return Spec;
}

void URunSubsystem_AF::FinishAttempt(EAttemptOutcome_AF Outcome)
{
	// GDD 19.2: all of the rest after a safe return, a quarter after a defeat; Seals are meta and never go.
	const float Keep = Outcome == EAttemptOutcome_AF::Defeat ? GameData_AF::GetEconomy()->DefeatKeeps : 1.0f;
	for (const TPair<FString, FPlayerRun_AF>& Entry : Run.Players)
	{
		FWallet_AF Kept;
		Kept.Echoes = FMath::FloorToInt(Entry.Value.Wallet.Echoes * Keep);
		Kept.Memories = FMath::FloorToInt(Entry.Value.Wallet.Memories * Keep);
		Kept.Sparks = FMath::FloorToInt(Entry.Value.Wallet.Sparks * Keep);
		Kept.Seals = Entry.Value.Wallet.Seals;
		Banked.FindOrAdd(Entry.Key) += Kept;

		// A guest's progress belongs to the guest's own profile, on the guest's machine.
		const UWorld* World = GetGameInstance()->GetWorld();
		if (World && Entry.Key != RunSettings_AF::LocalKey)
		{
			for (FConstPlayerControllerIterator It = World->GetPlayerControllerIterator(); It; ++It)
			{
				APlayerController_AF* Guest = Cast<APlayerController_AF>(It->Get());
				if (Guest && MakePlayerKey(Guest->PlayerState) == Entry.Key)
				{
					Guest->ClientBankAttempt(Kept, Run.RunId, Run.RouteDepth, (uint8)Outcome);
				}
			}
		}
	}
	LastOutcome = Outcome;
	LastDepth = Run.RouteDepth;
	bLastFinale = Outcome == EAttemptOutcome_AF::Victory && Run.EnteredPortal.Action == EPortalAction_AF::FinalRift;
	if (Run.Seed != 0)
	{
		WriteBank(Run.RunId, Run.RouteDepth, Outcome);
	}
	Run = FRunState_AF();
	Confirmed = FRunState_AF();
}

void URunSubsystem_AF::WriteBank(const FString& RunId, int32 Depth, EAttemptOutcome_AF Outcome)
{
	// The profile first: with its mark in place, a crash before the last line can no longer pay this attempt twice.
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (!Save)
	{
		return;
	}
	UProfileSave_AF* Profile = Save->GetProfile();
	const FWallet_AF* Local = Banked.Find(RunSettings_AF::LocalKey);
	Profile->Banked = Local ? *Local : FWallet_AF();
	Profile->LastBankedRunId = RunId;
	Profile->BestDepth = FMath::Max(Profile->BestDepth, Depth);
	Profile->Victories += Outcome == EAttemptOutcome_AF::Victory ? 1 : 0;
	Profile->Returns += Outcome == EAttemptOutcome_AF::Returned ? 1 : 0;
	Profile->Defeats += Outcome == EAttemptOutcome_AF::Defeat ? 1 : 0;
	++Profile->AttemptsTotal;
	Save->SaveProfileAtomic();
	Save->ClearRunSave();
	// The deepest route of this profile goes to Steam's leaderboard (nothing without Steam).
	if (USessionSubsystem_AF* Sessions = GetGameInstance()->GetSubsystem<USessionSubsystem_AF>())
	{
		Sessions->WriteBestDepth(Profile->BestDepth);
	}
}

bool URunSubsystem_AF::IsFinaleOpen() const
{
	return RunSettings_AF::FinaleOpen.GetValueOnGameThread() > 0 || GetGuardiansDefeated() >= GuardiansForFinale;
}

bool URunSubsystem_AF::IsFinaleDone() const
{
	const USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	return Save && Save->GetProfile() && Save->GetProfile()->FinalesWon > 0;
}

int32 URunSubsystem_AF::GetGuardiansDefeated() const
{
	const USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	return Save && Save->GetProfile() ? Save->GetProfile()->GuardiansDefeated.Num() : 0;
}

bool URunSubsystem_AF::NoteGuardian(FName Code)
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	UProfileSave_AF* Profile = Save ? Save->GetProfile() : nullptr;
	if (!Profile || Code.IsNone() || Profile->GuardiansDefeated.Contains(Code.ToString()))
	{
		return false;
	}
	const bool bWasOpen = IsFinaleOpen();
	Profile->GuardiansDefeated.Add(Code.ToString());
	Save->SaveProfileAtomic();
	return !bWasOpen && IsFinaleOpen();
}

void URunSubsystem_AF::NoteFinale()
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (UProfileSave_AF* Profile = Save ? Save->GetProfile() : nullptr)
	{
		++Profile->FinalesWon;
		Save->SaveProfileAtomic();
	}
}

void URunSubsystem_AF::BeginFinale()
{
	BeginAttempt();
	FPortalSpec_AF Heart;
	Heart.Action = EPortalAction_AF::FinalRift;
	Heart.Type = EPortalType_AF::Normal;
	Heart.bActive = true;
	Heart.Dimension = AbyssGenerator_AF::HeartDimension;
	Heart.RiskTier = 5;
	Heart.RewardTier = 5;
	Heart.Seed = Run.Seed;
	// The Heart is the culmination of its own attempt (GDD 26.4): the goal there is its boss, and only the way home follows.
	Run.RouteDepth = DimensionsPerAttempt - 1;
	EnterPortal(Heart);
}

const TArray<FString>& URunSubsystem_AF::GetTreeNodes() const
{
	static const TArray<FString> None;
	const USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	return Save && Save->GetProfile() ? Save->GetProfile()->TreeNodes : None;
}

ETreeNodeState_AF URunSubsystem_AF::GetNodeState(const FTreeNode_AF& Node) const
{
	const TArray<FString>& Owned = GetTreeNodes();
	if (Owned.Contains(Node.Id))
	{
		return ETreeNodeState_AF::Owned;
	}
	if (!ReturnTree_AF::GetNodeTag(Node.Id).IsValid())
	{
		return ETreeNodeState_AF::NotBuilt;
	}
	for (const TCHAR* Need : { Node.FirstNeed, Node.SecondNeed })
	{
		if (Need[0] != 0 && !Owned.Contains(Need))
		{
			return ETreeNodeState_AF::Locked;
		}
	}
	const FWallet_AF* Bank = Banked.Find(RunSettings_AF::LocalKey);
	const FWallet_AF Price = ReturnTree_AF::GetPrice(Node.Tier);
	const bool bCanPay = Bank && Bank->Echoes >= Price.Echoes && Bank->Memories >= Price.Memories && Bank->Sparks >= Price.Sparks;
	return bCanPay ? ETreeNodeState_AF::Available : ETreeNodeState_AF::TooDear;
}

bool URunSubsystem_AF::BuyTreeNode(const FString& Id)
{
	const FTreeNode_AF* Node = ReturnTree_AF::Find(Id);
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (!Node || !Save || IsAttemptRunning() || GetNodeState(*Node) != ETreeNodeState_AF::Available)
	{
		return false;
	}

	// The bank pays, the node stays for good (GDD 18.1); one write keeps both or neither.
	FWallet_AF& Bank = Banked.FindOrAdd(RunSettings_AF::LocalKey);
	const FWallet_AF Price = ReturnTree_AF::GetPrice(Node->Tier);
	Bank.Echoes -= Price.Echoes;
	Bank.Memories -= Price.Memories;
	Bank.Sparks -= Price.Sparks;
	UProfileSave_AF* Profile = Save->GetProfile();
	Profile->Banked = Bank;
	Profile->TreeNodes.AddUnique(Id);
	Save->SaveProfileAtomic();
	return true;
}

void URunSubsystem_AF::BankForGuest(const FWallet_AF& Kept, const FString& RunId, int32 Depth, EAttemptOutcome_AF Outcome)
{
	USaveSubsystem_AF* Save = GetGameInstance()->GetSubsystem<USaveSubsystem_AF>();
	if (!Save || Save->GetProfile()->LastBankedRunId == RunId)
	{
		return;
	}
	Banked.FindOrAdd(RunSettings_AF::LocalKey) += Kept;
	LastOutcome = Outcome;
	LastDepth = Depth;
	WriteBank(RunId, Depth, Outcome);
}

void URunSubsystem_AF::Earn(APlayerState_AF* Player, const FWallet_AF& Reward)
{
	if (Player)
	{
		FPlayerRun_AF& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
		Record.Wallet += Reward;
		Player->SetRunRecord(Record.Wallet, Record.Artifacts);
		NoteStat(Player, EStat_AF::EchoesEarned, Reward.Echoes);
	}
}

void URunSubsystem_AF::EarnForEveryone(const UWorld* World, const FWallet_AF& Reward)
{
	const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
	if (!GameState)
	{
		return;
	}
	for (APlayerState* Player : GameState->PlayerArray)
	{
		Earn(Cast<APlayerState_AF>(Player), Reward);
	}
}

bool URunSubsystem_AF::Pay(APlayerState_AF* Player, int32 Echoes, int32 Memories)
{
	if (!Player)
	{
		return false;
	}
	FPlayerRun_AF& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
	if (Record.Wallet.Echoes < Echoes || Record.Wallet.Memories < Memories)
	{
		return false;
	}
	Record.Wallet.Echoes -= Echoes;
	Record.Wallet.Memories -= Memories;
	Player->SetRunRecord(Record.Wallet, Record.Artifacts);
	return true;
}

void URunSubsystem_AF::AddArtifact(APlayerState_AF* Player, EArtifact_AF Artifact)
{
	if (Player && Artifact != EArtifact_AF::None)
	{
		FPlayerRun_AF& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
		Record.Artifacts.AddUnique(Artifact);
		Player->SetRunRecord(Record.Wallet, Record.Artifacts);
		NoteStat(Player, EStat_AF::ArtifactTaken);
	}
}

void URunSubsystem_AF::NoteStat(const APlayerState* Player, EStat_AF Stat, int32 Amount)
{
	if (APlayerController_AF* Controller = Player ? Cast<APlayerController_AF>(Player->GetOwningController()) : nullptr)
	{
		Controller->ClientNoteStat(uint8(Stat), Amount);
	}
}

void URunSubsystem_AF::NoteStatForEveryone(const UWorld* World, EStat_AF Stat, int32 Amount)
{
	if (const AGameStateBase* GameState = World ? World->GetGameState() : nullptr)
	{
		for (const APlayerState* Player : GameState->PlayerArray)
		{
			NoteStat(Player, Stat, Amount);
		}
	}
}

void URunSubsystem_AF::NoteEnemyDefeated(AEnemyCharacter_AF* Enemy, AActor* Killer)
{
	// The profile of the player who finished it counts it, in an attempt or not (owner, 2026-11-09: statistics of everything);
	// a decoy or a copy is not an enemy of its own.
	if (Enemy && !Enemy->IsDecoy())
	{
		const APlayerState* KillerPlayer = Cast<APlayerState>(Killer);
		if (const APawn* KillerPawn = KillerPlayer ? nullptr : Cast<APawn>(Killer))
		{
			KillerPlayer = KillerPawn->GetPlayerState();
		}
		NoteStat(KillerPlayer, Enemy->IsBoss() ? EStat_AF::BossDefeated : Enemy->IsElite() ? EStat_AF::EliteDefeated : EStat_AF::EnemyDefeated);
	}
	if (!Enemy || !IsAttemptRunning())
	{
		return;
	}
	const FWallet_AF Reward = ScaleReward(Artifacts_AF::RollEnemyReward(Enemy));
	EarnForEveryone(Enemy->GetWorld(), Reward);

	// The Mark of the Final Strike answers the hero who finished the enemy; the instigator may be the hero or its player state.
	const APlayerState* KillerState = Cast<APlayerState>(Killer);
	AHeroCharacter_AF* Finisher = KillerState ? KillerState->GetPawn<AHeroCharacter_AF>() : Cast<AHeroCharacter_AF>(Killer);
	if (Finisher && Artifacts_AF::HeroHas(Finisher, EArtifact_AF::MarkOfFinalStrike))
	{
		const float Restored = FMath::Min(Finisher->GetResource() + Finisher->GetMaxResource() * GameData_AF::GetArtifacts()->FinalStrikeResource, Finisher->GetMaxResource());
		Finisher->GetELAbilitySystem()->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), Restored);
	}

	// The Execution Shard answers every owner: a personal wave from each.
	if (Artifacts_AF::IsElite(Enemy))
	{
		if (const AGameStateBase* GameState = Enemy->GetWorld()->GetGameState())
		{
			for (APlayerState* Player : GameState->PlayerArray)
			{
				AHeroCharacter_AF* Hero = Player ? Player->GetPawn<AHeroCharacter_AF>() : nullptr;
				if (Artifacts_AF::HeroHas(Hero, EArtifact_AF::ExecutionShard))
				{
					Artifacts_AF::ReleaseExecutionWave(Hero, Enemy->GetActorLocation());
				}
			}
		}
	}
}

void URunSubsystem_AF::StoreHeroes(const TArray<AHeroCharacter_AF*>& Heroes)
{
	for (const AHeroCharacter_AF* Hero : Heroes)
	{
		const APlayerState* Player = Hero ? Hero->GetPlayerState() : nullptr;
		if (Player && Hero->GetMaxHealth() > 0.0f && IsAttemptRunning())
		{
			FPlayerRun_AF& Record = Run.Players.FindOrAdd(MakePlayerKey(Player));
			Record.HeroPath = FSoftClassPath(Hero->GetClass()).ToString();
			Record.HealthFraction = FMath::Clamp(Hero->GetHealth() / Hero->GetMaxHealth(), 0.01f, 1.0f);
			Record.Resource = Hero->GetResource();
			if (const UAbilitySystemComponent_AF* AbilitySystem = Hero->GetELAbilitySystem())
			{
				Record.UltimateCharge = AbilitySystem->GetNumericAttribute(UResourceSet_AF::GetUltimateChargeAttribute());
			}
		}
	}
}

void URunSubsystem_AF::RestorePlayer(APlayerState_AF* Player, AHeroCharacter_AF* Hero)
{
	const FPlayerRun_AF* Record = Player ? Run.Players.Find(MakePlayerKey(Player)) : nullptr;
	if (!Record || !IsAttemptRunning())
	{
		return;
	}
	Player->SetRunRecord(Record->Wallet, Record->Artifacts);
	if (Record->bHaloUsed)
	{
		Player->MarkHaloUsed();
	}

	UAbilitySystemComponent_AF* AbilitySystem = Hero ? Hero->GetELAbilitySystem() : nullptr;
	if (AbilitySystem && Record->HealthFraction >= 0.0f)
	{
		AbilitySystem->SetNumericAttributeBase(UHealthSet_AF::GetHealthAttribute(), Hero->GetMaxHealth() * Record->HealthFraction);
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), Record->Resource);
		AbilitySystem->SetNumericAttributeBase(UResourceSet_AF::GetUltimateChargeAttribute(), Record->UltimateCharge);
	}
}

FWallet_AF URunSubsystem_AF::GetBanked(const APlayerState* Player) const
{
	const FWallet_AF* Found = Player ? Banked.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? *Found : FWallet_AF();
}

UClass* URunSubsystem_AF::FindHero(const APlayerState* Player) const
{
	const TSubclassOf<AHeroCharacter_AF>* Found = Player ? ChosenHeroes.Find(MakePlayerKey(Player)) : nullptr;
	return Found ? Found->Get() : nullptr;
}
