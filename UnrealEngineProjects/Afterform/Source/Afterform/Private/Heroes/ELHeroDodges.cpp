#include "Heroes/ELHeroDodges.h"

UELAbilityHansDodge::UELAbilityHansDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "HansDodge", "Iron Roll");
	DodgeStyle = EELDodgeStyle::Roll;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.36f;
	CooldownDuration = 4.0f;
}

UELAbilityGarkDodge::UELAbilityGarkDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkDodge", "Grim Stride");
	DodgeStyle = EELDodgeStyle::Stride;
	DodgeDistance = 1700.0f;
	DodgeDuration = 0.34f;
	CooldownDuration = 4.5f;
}

UELAbilityLancerDodge::UELAbilityLancerDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerDodge", "Pole Vault");
	DodgeStyle = EELDodgeStyle::Vault;
	DodgeDistance = 2400.0f;
	DodgeDuration = 0.5f;
	DodgeHeight = 480.0f;
	CooldownDuration = 5.0f;
}
