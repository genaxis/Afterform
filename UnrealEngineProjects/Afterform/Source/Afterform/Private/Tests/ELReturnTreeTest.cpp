// The Return Tree (GDD 18.1). Afterform.ReturnTree.Data checks the nodes the sheet gave and their prices. Afterform.Map.ReturnTree
// plays the Obelisk: a node is returned with the bank, its requirement holds the next, the tag reaches the hero, and the first nodes
// of Hans and Gwil do what their cards say.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ELResourceSet.h"
#include "AbilitySystem/ELAbilitySystemComponent.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/ELCharacterData.h"
#include "Characters/ELEnemyCharacter.h"
#include "Characters/ELHeroCharacter.h"
#include "Core/ELGameMode.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerController.h"
#include "Core/ELPlayerState.h"
#include "Core/ELReturnTree.h"
#include "Core/ELRunSubsystem.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/ELHeroSwitchPoint.h"
#include "World/ELObelisk.h"

namespace ELReturnTreeTestUtils
{
	/** Nodes of a hero whose effect works (the only ones the Obelisk shows). */
	static int32 BuiltNodes(const TCHAR* Hero)
	{
		int32 Count = 0;
		for (const FELTreeNode* Node : ELReturnTree::GetHeroNodes(Hero))
		{
			Count += Node && ELReturnTree::GetNodeTag(Node->Id).IsValid() ? 1 : 0;
		}
		return Count;
	}

	/** Returns the running PIE world, if any. */
	static UWorld* GetPlayWorld()
	{
		for (const FWorldContext& Context : GEngine->GetWorldContexts())
		{
			if (Context.WorldType == EWorldType::PIE && Context.World())
			{
				return Context.World();
			}
		}
		return nullptr;
	}

	/** Returns the hero of the first player. */
	static AELHeroCharacter* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AELHeroCharacter>(PlayerController->GetPawn()) : nullptr;
	}

	/** Returns the attempt of the running game. */
	static UELRunSubsystem* GetRun()
	{
		return UELRunSubsystem::Get(GetPlayWorld());
	}

	/** Returns the Obelisk of the hub. */
	static AELObelisk* GetObelisk()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELObelisk> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Name of the current hero. */
	static FString GetHeroName()
	{
		const AELHeroCharacter* Hero = GetHero();
		return Hero && Hero->GetHeroData() ? Hero->GetHeroData()->DisplayName.ToString() : FString();
	}

	/** Stands the hero at a node and holds F. */
	static void Reach(const FString& Id)
	{
		AELHeroCharacter* Hero = GetHero();
		AELObelisk* Obelisk = GetObelisk();
		if (Hero && Obelisk)
		{
			Obelisk->bHeldByTest = false;
			Hero->SetActorLocation(Obelisk->GetNodeSpot(Id) + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Holds F at the node the hero stands at. */
	static void Hold()
	{
		if (AELObelisk* Obelisk = GetObelisk())
		{
			Obelisk->bHeldByTest = true;
		}
	}

	/** True when this node is in the profile. */
	static bool Owns(const TCHAR* Id)
	{
		return GetRun() && GetRun()->GetTreeNodes().Contains(Id);
	}

	/** The hero's resource. */
	static float GetResource()
	{
		const AELHeroCharacter* Hero = GetHero();
		return Hero ? Hero->GetResource() : 0.0f;
	}

	/** Empties the resource bar. */
	static void EmptyResource()
	{
		AELHeroCharacter* Hero = GetHero();
		Hero->GetELAbilitySystem()->SetNumericAttributeBase(UELResourceSet::GetResourceAttribute(), 0.0f);
	}

	/** Sends a game event to the hero, as combat would. */
	static void Send(const FGameplayTag& Event)
	{
		FGameplayEventData Payload;
		Payload.EventTag = Event;
		Payload.EventMagnitude = 1.0f;
		UAbilitySystemBlueprintLibrary::SendGameplayEventToActor(GetHero(), Event, Payload);
	}

	/** Changes the hero to the one of this name. */
	static void BecomeHero(const FString& Name)
	{
		AELHeroCharacter* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AELHeroSwitchPoint> It(World); It; ++It)
		{
			const UClass* Class = It->GetHeroClass();
			const AELHeroCharacter* Default = Class ? Class->GetDefaultObject<AELHeroCharacter>() : nullptr;
			if (Default && Default->GetHeroData() && Default->GetHeroData()->DisplayName.ToString() == Name)
			{
				World->GetAuthGameMode<AELGameMode>()->SwitchHero(Hero, It->GetHeroClass(), true);
				return;
			}
		}
	}
}

using namespace ELReturnTreeTestUtils;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FELTreeStep, TFunction<void()>, Step);
bool FELTreeStep::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FELTreeWait, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FELTreeWait::Update()
{
	if (StartTime <= 0.0)
	{
		StartTime = FPlatformTime::Seconds();
	}
	if (Done())
	{
		return true;
	}
	if (FPlatformTime::Seconds() - StartTime > 30.0)
	{
		Test->AddError(FString::Printf(TEXT("Waited too long: %s"), *What));
		return true;
	}
	return false;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELReturnTreeDataTest, "Afterform.ReturnTree.Data",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELReturnTreeDataTest::RunTest(const FString& Parameters)
{
	// Every playable hero has a whole tree of the sheet.
	for (const TCHAR* Hero : { TEXT("Hans"), TEXT("Gwil"), TEXT("Callisto"), TEXT("Gark"), TEXT("Nemo"), TEXT("Frida"), TEXT("Lancer"), TEXT("Rice"), TEXT("Spite"), TEXT("Umas"), TEXT("Zart"), TEXT("Okin") })
	{
		TestEqual(FString::Printf(TEXT("%s has 12 nodes"), Hero), ELReturnTree::GetHeroNodes(Hero).Num(), 12);
	}

	// Every requirement is a node of the same hero; every working node is a node of the sheet.
	int32 Built = 0;
	for (const FELTreeNode& Node : ELReturnTree::GetAll())
	{
		for (const TCHAR* Need : { Node.FirstNeed, Node.SecondNeed })
		{
			const FELTreeNode* Before = Need[0] != 0 ? ELReturnTree::Find(Need) : nullptr;
			if (Need[0] != 0 && !(Before && FCString::Strcmp(Before->Hero, Node.Hero) == 0))
			{
				AddError(FString::Printf(TEXT("%s needs %s, which is not a node of %s"), Node.Id, Need, Node.Hero));
			}
		}
		Built += ELReturnTree::GetNodeTag(Node.Id).IsValid() ? 1 : 0;
	}
	TestEqual(TEXT("Six nodes work so far"), Built, 6);

	// GDD 18.1: the whole tree of one hero.
	FELWallet Whole;
	for (const FELTreeNode* Node : ELReturnTree::GetHeroNodes(TEXT("Hans")))
	{
		Whole += ELReturnTree::GetPrice(Node->Tier);
	}
	TestEqual(TEXT("The whole tree costs 7900 Echoes (GDD 18.1)"), Whole.Echoes, 7900);
	TestEqual(TEXT("The whole tree costs 54 Memories"), Whole.Memories, 54);
	TestEqual(TEXT("The whole tree costs 18 Sparks"), Whole.Sparks, 18);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FELReturnTreeMapTest, "Afterform.Map.ReturnTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FELReturnTreeMapTest::RunTest(const FString& Parameters)
{
	TSharedRef<float> Before = MakeShared<float>(0.0f);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_ELInterworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeWait(this, TEXT("the hub"), []() { return GetHero() && GetObelisk() && GetObelisk()->GetNodeCount() > 0; }, 0.0));

	// A bank, as a return would leave it; Hans first.
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([]()
	{
		FELWallet Gift;
		Gift.Echoes = 2000;
		Gift.Memories = 10;
		GetRun()->BankForGuest(Gift, TEXT("TreeTest"), 1, EELAttemptOutcome::Returned);
		if (GetHeroName() != TEXT("Hans"))
		{
			BecomeHero(TEXT("Hans"));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this]()
	{
		UELRunSubsystem* Run = GetRun();
		// Only nodes that work stand at the Obelisk (owner, 2026-11-07): Hans has three so far.
		TestEqual(TEXT("The working nodes of Hans stand"), GetObelisk()->GetNodeCount(), BuiltNodes(TEXT("Hans")));
		TestTrue(TEXT("Hans has working nodes"), BuiltNodes(TEXT("Hans")) > 0);
		TestTrue(TEXT("A node with a requirement waits for it"), Run->GetNodeState(*ELReturnTree::Find(TEXT("RT_HANS_A02"))) == EELTreeNodeState::Locked);
		TestTrue(TEXT("A node whose effect is not built is not for sale"), Run->GetNodeState(*ELReturnTree::Find(TEXT("RT_HANS_M01"))) == EELTreeNodeState::NotBuilt);
		TestTrue(TEXT("The first node is for sale"), Run->GetNodeState(*ELReturnTree::Find(TEXT("RT_HANS_A01"))) == EELTreeNodeState::Available);
		Reach(TEXT("RT_HANS_A01"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeWait(this, TEXT("the focus on Nesk Returned"), []() { return GetObelisk()->GetFocus() && FCString::Strcmp(GetObelisk()->GetFocus()->Id, TEXT("RT_HANS_A01")) == 0; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([]() { Hold(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeWait(this, TEXT("Nesk Returned"), []() { return Owns(TEXT("RT_HANS_A01")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this]()
	{
		TestEqual(TEXT("A first-tier node costs 300 Echoes (GDD 18.1)"), GetRun()->GetBanked(GetHero()->GetPlayerState()).Echoes, 1700);
		TestFalse(TEXT("Holding on buys nothing more"), Owns(TEXT("RT_HANS_A02")));
		TestTrue(TEXT("The hero carries the node"), GetHero()->HasGameplayTag(ELGameplayTags::ReturnTreeHansA01));
		TestTrue(TEXT("The next node opens"), GetRun()->BuyTreeNode(TEXT("RT_HANS_A02")));
		TestTrue(TEXT("A root node of another branch"), GetRun()->BuyTreeNode(TEXT("RT_HANS_E01")));
		TestFalse(TEXT("A node cannot be bought twice"), GetRun()->BuyTreeNode(TEXT("RT_HANS_E01")));
		Cast<AELPlayerController>(GetHero()->GetController())->ShareReturnTree();
		TestTrue(TEXT("The hero carries the new nodes"), GetHero()->HasGameplayTag(ELReturnTree::ReturnTreeHansE01) && GetHero()->HasGameplayTag(ELReturnTree::ReturnTreeHansA02));

		// RT_HANS_E01: a perfect block brings a whole charge of the heavy strike on top of its usual 25.
		EmptyResource();
		Send(ELGameplayTags::EventPerfectBlock);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this, Before]()
	{
		TestEqual(TEXT("Resolve from Impact: a perfect block brings 25 + 30"), GetResource(), 55.0f, 0.5f);

		// RT_HANS_A02: a heavy strike on an echo dummy of the Trial Ground leaves Fracture.
		AELHeroCharacter* Hero = GetHero();
		AELEnemyCharacter* Dummy = nullptr;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			Dummy = It->IsAlive() ? *It : Dummy;
		}
		if (TestNotNull(TEXT("An echo dummy"), Dummy))
		{
			const FVector Front = Dummy->GetActorLocation() - Dummy->GetActorForwardVector() * 380.0f;
			Hero->SetActorLocation(FVector(Front.X, Front.Y, Hero->GetActorLocation().Z), false, nullptr, ETeleportType::TeleportPhysics);
			Hero->GetController()->SetControlRotation((Dummy->GetActorLocation() - Front).Rotation());
			Hero->SetActorRotation(FRotator(0.0f, (Dummy->GetActorLocation() - Front).Rotation().Yaw, 0.0f));
			*Before = Dummy->GetFractureStacks();
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAttackHeavy);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAttackHeavy);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this, Before]()
	{
		int32 Most = 0;
		for (TActorIterator<AELEnemyCharacter> It(GetPlayWorld()); It; ++It)
		{
			Most = FMath::Max(Most, It->GetFractureStacks());
		}
		TestTrue(TEXT("Weight of the Fallen Blade: the heavy strike leaves Fracture"), Most > *Before);
		BecomeHero(TEXT("Gwil"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Gwil: his own tree, the same bank.
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this]()
	{
		TestEqual(TEXT("Gwil now"), GetHeroName(), FString(TEXT("Gwil")));
		TestEqual(TEXT("The tree changes with the hero"), GetObelisk()->GetNodeCount(), BuiltNodes(TEXT("Gwil")));
		TestTrue(TEXT("Tidal Step"), GetRun()->BuyTreeNode(TEXT("RT_GWIL_M01")));
		TestTrue(TEXT("Silent Focus"), GetRun()->BuyTreeNode(TEXT("RT_GWIL_E01")));
		Cast<AELPlayerController>(GetHero()->GetController())->ShareReturnTree();
		TestTrue(TEXT("Hans's nodes stay through the change of hero"), GetHero()->HasGameplayTag(ELGameplayTags::ReturnTreeHansA01));

		// RT_GWIL_E01: a weak point hit brings a whole charge of a focused arrow.
		EmptyResource();
		Send(ELGameplayTags::EventWeakPointHit);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this]()
	{
		TestEqual(TEXT("Silent Focus: a weak point hit brings 25"), GetResource(), 25.0f, 0.5f);
		AELHeroCharacter* Hero = GetHero();
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(ELGameplayTags::InputTagAbilityOne);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(ELGameplayTags::InputTagAbilityOne);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeWait(this, TEXT("Tidal Step after a dodge"), []() { return GetHero() && GetHero()->HasGameplayTag(ELReturnTree::StateTidalStep); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FELTreeStep([this]()
	{
		const FELWallet Bank = GetRun()->GetBanked(GetHero()->GetPlayerState());
		TestEqual(TEXT("Five first-tier nodes cost 1500 Echoes"), Bank.Echoes, 500);
		TestTrue(TEXT("What is left still pays for one more first-tier node"), GetRun()->GetNodeState(*ELReturnTree::Find(TEXT("RT_GWIL_A01"))) == EELTreeNodeState::Available);
		GetRun()->BuyTreeNode(TEXT("RT_GWIL_A01"));
		TestEqual(TEXT("Its price leaves 200 Echoes"), GetRun()->GetBanked(GetHero()->GetPlayerState()).Echoes, 200);
		TestTrue(TEXT("Gwil's next node is not in the game yet"), GetRun()->GetNodeState(*ELReturnTree::Find(TEXT("RT_GWIL_A02"))) == EELTreeNodeState::NotBuilt);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
