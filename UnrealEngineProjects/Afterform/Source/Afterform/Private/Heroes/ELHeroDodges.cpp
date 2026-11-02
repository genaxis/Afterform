#include "Heroes/ELHeroDodges.h"

UELAbilityHansDodge::UELAbilityHansDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "HansDodge", "Iron Roll");
	DodgeStyle = EELDodgeStyle::Roll;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.36f;
}

UELAbilityGarkDodge::UELAbilityGarkDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "GarkDodge", "Grim Stride");
	DodgeStyle = EELDodgeStyle::Stride;
	DodgeDistance = 1700.0f;
	DodgeDuration = 0.34f;
}

UELAbilityLancerDodge::UELAbilityLancerDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "LancerDodge", "Pole Vault");
	DodgeStyle = EELDodgeStyle::Vault;
	DodgeDistance = 2400.0f;
	DodgeDuration = 0.5f;
	DodgeHeight = 480.0f;
	CooldownDuration = 1.0f;
}

UELAbilityNemoDodge::UELAbilityNemoDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "NemoDodge", "Blink");
	DodgeStyle = EELDodgeStyle::Blink;
	DodgeDistance = 1800.0f;
	DodgeDuration = 0.18f;
	CooldownDuration = 1.0f;
}

UELAbilityOkinDodge::UELAbilityOkinDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "OkinDodge", "Toria Pull");
	DodgeStyle = EELDodgeStyle::Dash;
	DodgeDistance = 2400.0f;
	DodgeDuration = 0.32f;
	CooldownDuration = 1.0f;
}

UELAbilityRiceDodge::UELAbilityRiceDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "RiceDodge", "Jet Burst");
	DodgeStyle = EELDodgeStyle::Jet;
	DodgeDistance = 2300.0f;
	DodgeDuration = 0.24f;
}

UELAbilityUmasDodge::UELAbilityUmasDodge()
{
	DisplayName = NSLOCTEXT("Afterform", "UmasDodge", "Tactical Roll");
	DodgeStyle = EELDodgeStyle::BarrelRoll;
	DodgeDistance = 1500.0f;
	DodgeDuration = 0.34f;
	HudIcon = TEXT("Roll");
}
