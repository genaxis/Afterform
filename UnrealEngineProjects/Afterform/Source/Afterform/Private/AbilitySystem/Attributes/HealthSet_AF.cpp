#include "AbilitySystem/Attributes/HealthSet_AF.h"

#include "Core/GameplayTags_AF.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UHealthSet_AF::UHealthSet_AF()
{
	InitHealth(100.0f);
	InitMaxHealth(100.0f);
	InitPosture(100.0f);
	InitMaxPosture(100.0f);
	InitShield(0.0f);
	InitDamage(0.0f);
	InitPostureDamage(0.0f);
	InitHealing(0.0f);
}

void UHealthSet_AF::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UHealthSet_AF, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UHealthSet_AF, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UHealthSet_AF, Posture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UHealthSet_AF, MaxPosture, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UHealthSet_AF, Shield, COND_None, REPNOTIFY_Always);
}

void UHealthSet_AF::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetMaxHealthAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
		AdjustForMaxChange(Health, MaxHealth, NewValue, GetHealthAttribute());
	}
	else if (Attribute == GetMaxPostureAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.0f);
		AdjustForMaxChange(Posture, MaxPosture, NewValue, GetPostureAttribute());
	}
	else if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxHealth());
	}
	else if (Attribute == GetPostureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.0f, GetMaxPosture());
	}
}

void UHealthSet_AF::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	const FGameplayEffectContextHandle& Context = Data.EffectSpec.GetEffectContext();
	AActor* Instigator = Context.GetOriginalInstigator();
	AActor* Causer = Context.GetEffectCauser();

	if (Data.EvaluatedData.Attribute == GetDamageAttribute())
	{
		// Convert the meta "Damage" into a real health loss.
		float IncomingDamage = GetDamage();
		SetDamage(0.0f);

		// A shield takes the blow first; damage over time of a negative effect goes past it.
		if (GetShield() > 0.0f && !Data.EffectSpec.GetDynamicAssetTags().HasTag(GameplayTags_AF::DamageTypeStatus))
		{
			const float Absorbed = FMath::Min(GetShield(), IncomingDamage);
			SetShield(GetShield() - Absorbed);
			IncomingDamage -= Absorbed;
		}

		if (IncomingDamage > 0.0f && GetHealth() > 0.0f)
		{
			const float NewHealth = FMath::Clamp(GetHealth() - IncomingDamage, 0.0f, GetMaxHealth());
			const float LostHealth = GetHealth() - NewHealth;
			SetHealth(NewHealth);
			OnDamageTaken.Broadcast(Instigator, Causer, &Data.EffectSpec, LostHealth);
		}
	}
	else if (Data.EvaluatedData.Attribute == GetPostureDamageAttribute())
	{
		// Convert the meta "PostureDamage" into a real posture loss.
		const float IncomingPostureDamage = GetPostureDamage();
		SetPostureDamage(0.0f);

		if (IncomingPostureDamage > 0.0f && GetPosture() > 0.0f)
		{
			const float NewPosture = FMath::Clamp(GetPosture() - IncomingPostureDamage, 0.0f, GetMaxPosture());
			SetPosture(NewPosture);
			if (NewPosture <= 0.0f)
			{
				OnPostureBroken.Broadcast(Instigator, Causer, &Data.EffectSpec, IncomingPostureDamage);
			}
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealingAttribute())
	{
		float IncomingHealing = GetHealing();
		SetHealing(0.0f);
		// The Blood Debt of a Cursed portal halves every healing.
		if (Data.Target.HasMatchingGameplayTag(GameplayTags_AF::StateBloodDebt))
		{
			IncomingHealing *= 0.5f;
		}

		if (IncomingHealing > 0.0f && GetHealth() > 0.0f)
		{
			SetHealth(FMath::Clamp(GetHealth() + IncomingHealing, 0.0f, GetMaxHealth()));
		}
	}
	else if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.0f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetPostureAttribute())
	{
		SetPosture(FMath::Clamp(GetPosture(), 0.0f, GetMaxPosture()));
	}

	if (GetHealth() <= 0.0f && !bOutOfHealth)
	{
		bOutOfHealth = true;
		OnOutOfHealth.Broadcast(Instigator, Causer, &Data.EffectSpec, Data.EvaluatedData.Magnitude);
	}
}

void UHealthSet_AF::OnRepHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UHealthSet_AF, Health, OldValue);
}

void UHealthSet_AF::OnRepMaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UHealthSet_AF, MaxHealth, OldValue);
}

void UHealthSet_AF::OnRepPosture(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UHealthSet_AF, Posture, OldValue);
}

void UHealthSet_AF::OnRepMaxPosture(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UHealthSet_AF, MaxPosture, OldValue);
}

void UHealthSet_AF::OnRepShield(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UHealthSet_AF, Shield, OldValue);
}
