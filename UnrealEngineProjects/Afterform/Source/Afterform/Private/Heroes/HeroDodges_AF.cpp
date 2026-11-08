#include "Heroes/HeroDodges_AF.h"

UAbilityHansDodge_AF::UAbilityHansDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "HansDodge", "Iron Roll");
	DodgeStyle = EDodgeStyle_AF::Roll;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.36f;
	CooldownDuration = 4.0f;
}

UAbilityGarkDodge_AF::UAbilityGarkDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkDodge", "Grim Stride");
	DodgeStyle = EDodgeStyle_AF::Stride;
	DodgeDistance = 1700.0f;
	DodgeDuration = 0.34f;
	CooldownDuration = 4.5f;
}

UAbilityLancerDodge_AF::UAbilityLancerDodge_AF()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerDodge", "Pole Vault");
	DodgeStyle = EDodgeStyle_AF::Vault;
	DodgeDistance = 2400.0f;
	DodgeDuration = 0.5f;
	DodgeHeight = 480.0f;
	CooldownDuration = 5.0f;
}
