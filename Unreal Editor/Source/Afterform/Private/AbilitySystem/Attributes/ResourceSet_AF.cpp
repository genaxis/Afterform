#include "AbilitySystem/Attributes/ResourceSet_AF.h"

#include "Data/ArtifactData_AF.h"
#include "Data/EconomyData_AF.h"
#include "Data/GameData_AF.h"
#include "Core/Artifacts_AF.h"
#include "Core/GameplayTags_AF.h"
#include "Core/PlayerState_AF.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UResourceSet_AF::UResourceSet_AF()
{
	InitResource(0.0f);
	InitMaxResource(100.0f);
	InitUltimateCharge(0.0f);
	InitMaxUltimateCharge(100.0f);
}

void UResourceSet_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UResourceSet_AF, Resource, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UResourceSet_AF, MaxResource, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UResourceSet_AF, UltimateCharge, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UResourceSet_AF, MaxUltimateCharge, COND_None, REPNOTIFY_Always);
}

void UResourceSet_AF::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetResourceAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxResource());
	}
	else if (Attribute == GetUltimateChargeAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxUltimateCharge());
	}
	else if (Attribute == GetMaxResourceAttribute() || Attribute == GetMaxUltimateChargeAttribute())
	{
		NewValue = FMath::Max(NewValue, 0.0f);
	}
}

void UResourceSet_AF::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Base values must also stay inside their limits, not only the displayed current values.
	if (Data.EvaluatedData.Attribute == GetResourceAttribute())
	{
		// Jammed by an Error Leech: no resource is gained (spending still works).
		if (Data.EvaluatedData.Magnitude > 0.0f && Data.Target.HasMatchingGameplayTag(GameplayTags_AF::StateStalled))
		{
			SetResource(FMath::Clamp(GetResource() - Data.EvaluatedData.Magnitude, 0.0f, GetMaxResource()));
			return;
		}
		// The Vessel of Echoes (server): what went over the maximum becomes Awakening charge instead of being lost.
		const float Excess = GetResource() - GetMaxResource();
		const APlayerState_AF* Player = Excess > 0.0f && GetMaxResource() > 0.0f ? Cast<APlayerState_AF>(GetOwningActor()) : nullptr;
		if (Player && Player->HasAuthority() && Player->HasArtifact(EArtifact_AF::VesselOfEchoes))
		{
			const float Gain = Excess / GetMaxResource() * GameData_AF::GetArtifacts()->OverflowChargePerBar;
			SetUltimateCharge(FMath::Clamp(GetUltimateCharge() + Gain, 0.0f, GetMaxUltimateCharge()));
		}
		SetResource(FMath::Clamp(GetResource(), 0.0f, GetMaxResource()));
	}
	else if (Data.EvaluatedData.Attribute == GetUltimateChargeAttribute())
	{
		SetUltimateCharge(FMath::Clamp(GetUltimateCharge(), 0.0f, GetMaxUltimateCharge()));
	}
}

void UResourceSet_AF::OnRepResource(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UResourceSet_AF, Resource, OldValue);
}

void UResourceSet_AF::OnRepMaxResource(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UResourceSet_AF, MaxResource, OldValue);
}

void UResourceSet_AF::OnRepUltimateCharge(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UResourceSet_AF, UltimateCharge, OldValue);
}

void UResourceSet_AF::OnRepMaxUltimateCharge(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UResourceSet_AF, MaxUltimateCharge, OldValue);
}
