// The Return Tree (GDD 18.1). Afterform.ReturnTree.Data checks the nodes the sheet gave and their prices. Afterform.Map.ReturnTree
// plays the Obelisk: a node is returned with the bank, its requirement holds the next, the tag reaches the hero, and the first nodes
// of Hans and Gwil do what their cards say.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AbilitySystem/Attributes/ResourceSet_AF.h"
#include "AbilitySystem/AbilitySystemComponent_AF.h"
#include "AbilitySystemBlueprintLibrary.h"
#include "Characters/CharacterData_AF.h"
#include "Characters/EnemyCharacter_AF.h"
#include "Characters/HeroCharacter_AF.h"
#include "Core/GameMode_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerController_AF.h"
#include "Core/PlayerState_AF.h"
#include "Core/ReturnTree_AF.h"
#include "Core/RunSubsystem_AF.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Tests/AutomationCommon.h"
#include "Tests/AutomationEditorCommon.h"
#include "World/HeroSwitchPoint_AF.h"
#include "World/Obelisk_AF.h"

namespace ReturnTreeTestUtils_AF
{
	/** Nodes of a hero whose effect works (the only ones the Obelisk shows). */
	static int32 BuiltNodes(const TCHAR* Hero)
	{
		int32 Count = 0;
		for (const FTreeNode_AF* Node : ReturnTree_AF::GetHeroNodes(Hero))
		{
			Count += Node && ReturnTree_AF::GetNodeTag(Node->Id).IsValid() ? 1 : 0;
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
	static AHeroCharacter_AF* GetHero()
	{
		UWorld* World = GetPlayWorld();
		APlayerController* PlayerController = World ? World->GetFirstPlayerController() : nullptr;
		return PlayerController ? Cast<AHeroCharacter_AF>(PlayerController->GetPawn()) : nullptr;
	}

	/** Returns the attempt of the running game. */
	static URunSubsystem_AF* GetRun()
	{
		return URunSubsystem_AF::Get(GetPlayWorld());
	}

	/** Returns the Obelisk of the hub. */
	static AObelisk_AF* GetObelisk()
	{
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AObelisk_AF> It(World); World && It; ++It)
		{
			return *It;
		}
		return nullptr;
	}

	/** Name of the current hero. */
	static FString GetHeroName()
	{
		const AHeroCharacter_AF* Hero = GetHero();
		return Hero && Hero->GetHeroData() ? Hero->GetHeroData()->DisplayName.ToString() : FString();
	}

	/** Stands the hero at a node and holds F. */
	static void Reach(const FString& Id)
	{
		AHeroCharacter_AF* Hero = GetHero();
		AObelisk_AF* Obelisk = GetObelisk();
		if (Hero && Obelisk)
		{
			Obelisk->bHeldByTest = false;
			Hero->SetActorLocation(Obelisk->GetNodeSpot(Id) + FVector(0.0f, 0.0f, Hero->GetSimpleCollisionHalfHeight() + 30.0f), false, nullptr, ETeleportType::TeleportPhysics);
		}
	}

	/** Holds F at the node the hero stands at. */
	static void Hold()
	{
		if (AObelisk_AF* Obelisk = GetObelisk())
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
		const AHeroCharacter_AF* Hero = GetHero();
		return Hero ? Hero->GetResource() : 0.0f;
	}

	/** Empties the resource bar. */
	static void EmptyResource()
	{
		AHeroCharacter_AF* Hero = GetHero();
		Hero->GetELAbilitySystem()->SetNumericAttributeBase(UResourceSet_AF::GetResourceAttribute(), 0.0f);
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
		AHeroCharacter_AF* Hero = GetHero();
		UWorld* World = GetPlayWorld();
		for (TActorIterator<AHeroSwitchPoint_AF> It(World); It; ++It)
		{
			const UClass* Class = It->GetHeroClass();
			const AHeroCharacter_AF* Default = Class ? Class->GetDefaultObject<AHeroCharacter_AF>() : nullptr;
			if (Default && Default->GetHeroData() && Default->GetHeroData()->DisplayName.ToString() == Name)
			{
				World->GetAuthGameMode<AGameMode_AF>()->SwitchHero(Hero, It->GetHeroClass(), true);
				return;
			}
		}
	}
}

using namespace ReturnTreeTestUtils_AF;

/** Runs a lambda once as a latent step. */
DEFINE_LATENT_AUTOMATION_COMMAND_ONE_PARAMETER(FTreeStep_AF, TFunction<void()>, Step);
bool FTreeStep_AF::Update()
{
	Step();
	return true;
}

/** Waits until a condition holds. */
DEFINE_LATENT_AUTOMATION_COMMAND_FOUR_PARAMETER(FTreeWait_AF, FAutomationTestBase*, Test, FString, What, TFunction<bool()>, Done, double, StartTime);
bool FTreeWait_AF::Update()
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReturnTreeDataTest_AF, "Afterform.ReturnTree.Data",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FReturnTreeDataTest_AF::RunTest(const FString& Parameters)
{
	// Every playable hero has a whole tree of the sheet.
	for (const TCHAR* Hero : { TEXT("Hans"), TEXT("Gwil"), TEXT("Callisto"), TEXT("Gark"), TEXT("Nemo"), TEXT("Frida"), TEXT("Lancer"), TEXT("Rice"), TEXT("Spite"), TEXT("Umas"), TEXT("Zart"), TEXT("Okin") })
	{
		TestEqual(FString::Printf(TEXT("%s has 12 nodes"), Hero), ReturnTree_AF::GetHeroNodes(Hero).Num(), 12);
	}

	// Every requirement is a node of the same hero; every working node is a node of the sheet.
	int32 Built = 0;
	for (const FTreeNode_AF& Node : ReturnTree_AF::GetAll())
	{
		for (const TCHAR* Need : { Node.FirstNeed, Node.SecondNeed })
		{
			const FTreeNode_AF* Before = Need[0] != 0 ? ReturnTree_AF::Find(Need) : nullptr;
			if (Need[0] != 0 && !(Before && FCString::Strcmp(Before->Hero, Node.Hero) == 0))
			{
				AddError(FString::Printf(TEXT("%s needs %s, which is not a node of %s"), Node.Id, Need, Node.Hero));
			}
		}
		Built += ReturnTree_AF::GetNodeTag(Node.Id).IsValid() ? 1 : 0;
	}
	TestEqual(TEXT("Six nodes work so far"), Built, 6);

	// GDD 18.1: the whole tree of one hero.
	FWallet_AF Whole;
	for (const FTreeNode_AF* Node : ReturnTree_AF::GetHeroNodes(TEXT("Hans")))
	{
		Whole += ReturnTree_AF::GetPrice(Node->Tier);
	}
	TestEqual(TEXT("The whole tree costs 7900 Echoes (GDD 18.1)"), Whole.Echoes, 7900);
	TestEqual(TEXT("The whole tree costs 54 Memories"), Whole.Memories, 54);
	TestEqual(TEXT("The whole tree costs 18 Sparks"), Whole.Sparks, 18);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FReturnTreeMapTest_AF, "Afterform.Map.ReturnTree",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FReturnTreeMapTest_AF::RunTest(const FString& Parameters)
{
	TSharedRef<float> Before = MakeShared<float>(0.0f);

	ADD_LATENT_AUTOMATION_COMMAND(FEditorLoadMap(TEXT("/Game/Afterform/Maps/L_Interworld")));
	ADD_LATENT_AUTOMATION_COMMAND(FStartPIECommand(false));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeWait_AF(this, TEXT("the hub"), []() { return GetHero() && GetObelisk() && GetObelisk()->GetNodeCount() > 0; }, 0.0));

	// A bank, as a return would leave it; Hans first.
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([]()
	{
		FWallet_AF Gift;
		Gift.Echoes = 2000;
		Gift.Memories = 10;
		GetRun()->BankForGuest(Gift, TEXT("TreeTest"), 1, EAttemptOutcome_AF::Returned);
		if (GetHeroName() != TEXT("Hans"))
		{
			BecomeHero(TEXT("Hans"));
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this]()
	{
		URunSubsystem_AF* Run = GetRun();
		// Only nodes that work stand at the Obelisk (owner, 2026-11-07): Hans has three so far.
		TestEqual(TEXT("The working nodes of Hans stand"), GetObelisk()->GetNodeCount(), BuiltNodes(TEXT("Hans")));
		TestTrue(TEXT("Hans has working nodes"), BuiltNodes(TEXT("Hans")) > 0);
		TestTrue(TEXT("A node with a requirement waits for it"), Run->GetNodeState(*ReturnTree_AF::Find(TEXT("RT_HANS_A02"))) == ETreeNodeState_AF::Locked);
		TestTrue(TEXT("A node whose effect is not built is not for sale"), Run->GetNodeState(*ReturnTree_AF::Find(TEXT("RT_HANS_M01"))) == ETreeNodeState_AF::NotBuilt);
		TestTrue(TEXT("The first node is for sale"), Run->GetNodeState(*ReturnTree_AF::Find(TEXT("RT_HANS_A01"))) == ETreeNodeState_AF::Available);
		Reach(TEXT("RT_HANS_A01"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeWait_AF(this, TEXT("the focus on Nesk Returned"), []() { return GetObelisk()->GetFocus() && FCString::Strcmp(GetObelisk()->GetFocus()->Id, TEXT("RT_HANS_A01")) == 0; }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([]() { Hold(); }));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeWait_AF(this, TEXT("Nesk Returned"), []() { return Owns(TEXT("RT_HANS_A01")); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(1.5f));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this]()
	{
		TestEqual(TEXT("A first-tier node costs 300 Echoes (GDD 18.1)"), GetRun()->GetBanked(GetHero()->GetPlayerState()).Echoes, 1700);
		TestFalse(TEXT("Holding on buys nothing more"), Owns(TEXT("RT_HANS_A02")));
		TestTrue(TEXT("The hero carries the node"), GetHero()->HasGameplayTag(GameplayTags_AF::ReturnTreeHansA01));
		TestTrue(TEXT("The next node opens"), GetRun()->BuyTreeNode(TEXT("RT_HANS_A02")));
		TestTrue(TEXT("A root node of another branch"), GetRun()->BuyTreeNode(TEXT("RT_HANS_E01")));
		TestFalse(TEXT("A node cannot be bought twice"), GetRun()->BuyTreeNode(TEXT("RT_HANS_E01")));
		Cast<APlayerController_AF>(GetHero()->GetController())->ShareReturnTree();
		TestTrue(TEXT("The hero carries the new nodes"), GetHero()->HasGameplayTag(ReturnTree_AF::ReturnTreeHansE01) && GetHero()->HasGameplayTag(ReturnTree_AF::ReturnTreeHansA02));

		// RT_HANS_E01: a perfect block brings a whole charge of the heavy strike on top of its usual 25.
		EmptyResource();
		Send(GameplayTags_AF::EventPerfectBlock);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this, Before]()
	{
		TestEqual(TEXT("Resolve from Impact: a perfect block brings 25 + 30"), GetResource(), 55.0f, 0.5f);

		// RT_HANS_A02: a heavy strike on an echo dummy of the Trial Ground leaves Fracture.
		AHeroCharacter_AF* Hero = GetHero();
		AEnemyCharacter_AF* Dummy = nullptr;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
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
			Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAttackHeavy);
			Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAttackHeavy);
		}
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(2.0f));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this, Before]()
	{
		int32 Most = 0;
		for (TActorIterator<AEnemyCharacter_AF> It(GetPlayWorld()); It; ++It)
		{
			Most = FMath::Max(Most, It->GetFractureStacks());
		}
		TestTrue(TEXT("Weight of the Fallen Blade: the heavy strike leaves Fracture"), Most > *Before);
		BecomeHero(TEXT("Gwil"));
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.5f));

	// Gwil: his own tree, the same bank.
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this]()
	{
		TestEqual(TEXT("Gwil now"), GetHeroName(), FString(TEXT("Gwil")));
		TestEqual(TEXT("The tree changes with the hero"), GetObelisk()->GetNodeCount(), BuiltNodes(TEXT("Gwil")));
		TestTrue(TEXT("Tidal Step"), GetRun()->BuyTreeNode(TEXT("RT_GWIL_M01")));
		TestTrue(TEXT("Silent Focus"), GetRun()->BuyTreeNode(TEXT("RT_GWIL_E01")));
		Cast<APlayerController_AF>(GetHero()->GetController())->ShareReturnTree();
		TestTrue(TEXT("Hans's nodes stay through the change of hero"), GetHero()->HasGameplayTag(GameplayTags_AF::ReturnTreeHansA01));

		// RT_GWIL_E01: a weak point hit brings a whole charge of a focused arrow.
		EmptyResource();
		Send(GameplayTags_AF::EventWeakPointHit);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FWaitLatentCommand(0.2f));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this]()
	{
		TestEqual(TEXT("Silent Focus: a weak point hit brings 25"), GetResource(), 25.0f, 0.5f);
		AHeroCharacter_AF* Hero = GetHero();
		Hero->GetELAbilitySystem()->AbilityInputTagPressed(GameplayTags_AF::InputTagAbilityOne);
		Hero->GetELAbilitySystem()->AbilityInputTagReleased(GameplayTags_AF::InputTagAbilityOne);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeWait_AF(this, TEXT("Tidal Step after a dodge"), []() { return GetHero() && GetHero()->HasGameplayTag(ReturnTree_AF::StateTidalStep); }, 0.0));
	ADD_LATENT_AUTOMATION_COMMAND(FTreeStep_AF([this]()
	{
		const FWallet_AF Bank = GetRun()->GetBanked(GetHero()->GetPlayerState());
		TestEqual(TEXT("Five first-tier nodes cost 1500 Echoes"), Bank.Echoes, 500);
		TestTrue(TEXT("What is left still pays for one more first-tier node"), GetRun()->GetNodeState(*ReturnTree_AF::Find(TEXT("RT_GWIL_A01"))) == ETreeNodeState_AF::Available);
		GetRun()->BuyTreeNode(TEXT("RT_GWIL_A01"));
		TestEqual(TEXT("Its price leaves 200 Echoes"), GetRun()->GetBanked(GetHero()->GetPlayerState()).Echoes, 200);
		TestTrue(TEXT("Gwil's next node is not in the game yet"), GetRun()->GetNodeState(*ReturnTree_AF::Find(TEXT("RT_GWIL_A02"))) == ETreeNodeState_AF::NotBuilt);
	}));
	ADD_LATENT_AUTOMATION_COMMAND(FEndPlayMapCommand());
	return true;
}

#endif
