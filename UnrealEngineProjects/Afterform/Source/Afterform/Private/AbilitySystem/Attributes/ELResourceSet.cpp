#include "AbilitySystem/Attributes/ELResourceSet.h"

#include "Core/ELArtifacts.h"
#include "Core/ELGameplayTags.h"
#include "Core/ELPlayerState.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UELResourceSet::UELResourceSet()
{
	InitResource(0.0f);
	InitMaxResource(100.0f);
	InitUltimateCharge(0.0f);
	InitMaxUltimateCharge(100.0f);
}

void UELResourceSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UELResourceSet, Resource, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELResourceSet, MaxResource, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELResourceSet, UltimateCharge, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UELResourceSet, MaxUltimateCharge, COND_None, REPNOTIFY_Always);
}

void UELResourceSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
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

void UELResourceSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	// Base values must also stay inside their limits, not only the displayed current values.
	if (Data.EvaluatedData.Attribute == GetResourceAttribute())
	{
		// Jammed by an Error Leech: no resource is gained (spending still works).
		if (Data.EvaluatedData.Magnitude > 0.0f && Data.Target.HasMatchingGameplayTag(ELGameplayTags::StateStalled))
		{
			SetResource(FMath::Clamp(GetResource() - Data.EvaluatedData.Magnitude, 0.0f, GetMaxResource()));
			return;
		}
		// The Vessel of Echoes (server): what went over the maximum becomes Awakening charge instead of being lost.
		const float Excess = GetResource() - GetMaxResource();
		const AELPlayerState* Player = Excess > 0.0f && GetMaxResource() > 0.0f ? Cast<AELPlayerState>(GetOwningActor()) : nullptr;
		if (Player && Player->HasAuthority() && Player->HasArtifact(EELArtifact::VesselOfEchoes))
		{
			const float Gain = Excess / GetMaxResource() * ELArtifacts::OverflowChargePerBar;
			SetUltimateCharge(FMath::Clamp(GetUltimateCharge() + Gain, 0.0f, GetMaxUltimateCharge()));
		}
		SetResource(FMath::Clamp(GetResource(), 0.0f, GetMaxResource()));
	}
	else if (Data.EvaluatedData.Attribute == GetUltimateChargeAttribute())
	{
		SetUltimateCharge(FMath::Clamp(GetUltimateCharge(), 0.0f, GetMaxUltimateCharge()));
	}
}

void UELResourceSet::OnRepResource(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELResourceSet, Resource, OldValue);
}

void UELResourceSet::OnRepMaxResource(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELResourceSet, MaxResource, OldValue);
}

void UELResourceSet::OnRepUltimateCharge(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELResourceSet, UltimateCharge, OldValue);
}

void UELResourceSet::OnRepMaxUltimateCharge(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UELResourceSet, MaxUltimateCharge, OldValue);
}
