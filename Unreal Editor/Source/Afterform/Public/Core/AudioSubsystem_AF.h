#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "AudioSubsystem_AF.generated.h"

class USoundMix;

/**
 * The sound mix of one game world (GDD 24.3). Sound categories and mixes are assets made by Utilities/CreateAudioSetup.py;
 * this subsystem only decides when each mix is on. Everything here is local to the machine that plays the sound.
 *  - a big boss telegraph ducks ambience, secondary enemies, music and interface;
 *  - while the local player is in Soul Form the fight sounds muffled, soul sounds and allied voices come closer.
 */
UCLASS()
class AFTERFORM_API UAudioSubsystem_AF : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	/** The subsystem of the world an object lives in (null outside game worlds and on a dedicated server). */
	static UAudioSubsystem_AF* Get(const UObject* WorldContext);

	/** A big boss telegraph appeared (true) or left (false). Several can overlap: the mix stays until the last one is gone. */
	void NoteBossTelegraph(bool bStarted);

	/** True while the boss telegraph mix is on. */
	bool IsBossTelegraphMixOn() const { return bBossTelegraphMixOn; }

	/** True while the Soul Form mix is on. */
	bool IsSoulFormMixOn() const { return bSoulFormMixOn; }

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

protected:
	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;

private:
	/** Turns one mix on or off, only when its state really changes. */
	void SetMix(USoundMix* Mix, bool bOn, bool& bCurrentlyOn);

	/** Mix of a big boss telegraph. */
	UPROPERTY(Transient)
	TObjectPtr<USoundMix> BossTelegraphMix;

	/** Mix of the local player's Soul Form. */
	UPROPERTY(Transient)
	TObjectPtr<USoundMix> SoulFormMix;

	/** Big boss telegraphs on the ground right now. */
	int32 BossTelegraphCount = 0;

	/** True while the boss telegraph mix is on. */
	bool bBossTelegraphMixOn = false;

	/** True while the Soul Form mix is on. */
	bool bSoulFormMixOn = false;
};
