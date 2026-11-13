#include "Characters/CameraArm_AF.h"

#include "CollisionQueryParams.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"

UCameraArm_AF::UCameraArm_AF()
{
	// The arm keeps its own lag (SideLagSpeed / HeightLagSpeed); the engine's flags only switch it on.
	bEnableCameraLag = true;
	bEnableCameraRotationLag = false;
	bDoCollisionTest = true;
	ProbeSize = 36.0f;
	// The arm never turns with the body (owner, 2026-11-09: the camera jumped for one frame on blows): a blow turns the hero
	// toward its target after the arm has placed the camera, and a camera that inherited the body's turn swung with it for
	// that frame. The view follows the player's control rotation only.
	SetUsingAbsoluteRotation(true);
}

void UCameraArm_AF::OnRegister()
{
	Super::OnRegister();
	bHasLaggedOrigin = false;
	SmoothedLength = -1.0f;
}

bool UCameraArm_AF::SweepStill(const FVector& From, const FVector& To, float Radius, FHitResult& OutHit) const
{
	const UWorld* World = GetWorld();
	if (!World)
	{
		return false;
	}
	// Only the still world (static geometry, the blocks of the Abyss, terraces): no body, effect or flying thing pulls the
	// camera; a start inside something does not count (bFindInitialOverlaps off), so a hero against a wall never snaps it in.
	FCollisionQueryParams Params(SCENE_QUERY_STAT(CameraArm_AF), false, GetOwner());
	Params.bFindInitialOverlaps = false;
	TArray<FHitResult> Hits;
	World->SweepMultiByObjectType(Hits, From, To, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(Radius), Params);
	Hits.Sort([](const FHitResult& A, const FHitResult& B) { return A.Distance < B.Distance; });
	for (const FHitResult& Hit : Hits)
	{
		const UPrimitiveComponent* Component = Hit.GetComponent();
		// Things that chose to let the camera through (and anything a pawn carries) stay see-through for it.
		if (!Component || Component->GetCollisionResponseToChannel(ECC_Camera) != ECR_Block || Cast<APawn>(Hit.GetActor()) || Hit.bStartPenetrating)
		{
			continue;
		}
		OutHit = Hit;
		return true;
	}
	return false;
}

void UCameraArm_AF::UpdateDesiredArmLocation(bool bDoTrace, bool bDoLocationLag, bool bDoRotationLag, float DeltaTime)
{
	const UWorld* World = GetWorld();
	// The world's clock, not the hero's: a hit stop slows the hero (CustomTimeDilation), never the camera.
	const float Delta = World ? FMath::Clamp(World->GetDeltaSeconds(), 0.0f, 0.1f) : DeltaTime;
	const FRotator DesiredRot = GetTargetRotation();
	PreviousDesiredRot = DesiredRot;

	// The origin follows the hero: the sides at one speed, the height at a lower one, never too far behind.
	const FVector ArmOrigin = GetComponentLocation() + TargetOffset;
	if (!bHasLaggedOrigin || !bDoLocationLag || Delta <= 0.0f)
	{
		LaggedOrigin = bHasLaggedOrigin && Delta <= 0.0f ? LaggedOrigin : ArmOrigin;
		bHasLaggedOrigin = true;
	}
	else
	{
		const float Side = 1.0f - FMath::Exp(-SideLagSpeed * Delta);
		const float Up = 1.0f - FMath::Exp(-HeightLagSpeed * Delta);
		LaggedOrigin = FVector(FMath::Lerp(LaggedOrigin.X, ArmOrigin.X, Side), FMath::Lerp(LaggedOrigin.Y, ArmOrigin.Y, Side), FMath::Lerp(LaggedOrigin.Z, ArmOrigin.Z, Up));
		const FVector Behind = LaggedOrigin - ArmOrigin;
		if (MaxLagDistance > 0.0f && Behind.SizeSquared() > FMath::Square(MaxLagDistance))
		{
			LaggedOrigin = ArmOrigin + Behind.GetClampedToMaxSize(MaxLagDistance);
		}
	}
	PreviousArmOrigin = ArmOrigin;
	PreviousDesiredLoc = LaggedOrigin;
	FocusPoint = ArmOrigin + FVector(0.0f, 0.0f, FocusHeight);

	// Where the camera wants to be: behind and over the shoulder.
	const FVector Desired = LaggedOrigin - DesiredRot.Vector() * TargetArmLength + FRotationMatrix(DesiredRot).TransformVector(SocketOffset);
	const FVector Arm = Desired - LaggedOrigin;
	const float FullLength = Arm.Size();
	const FVector Direction = FullLength > UE_KINDA_SMALL_NUMBER ? Arm / FullLength : -DesiredRot.Vector();
	float Allowed = FullLength;
	if (bDoTrace && FullLength > 1.0f)
	{
		FHitResult Hit;
		if (SweepStill(LaggedOrigin, Desired, ProbeSize, Hit))
		{
			// A thin obstacle with free space behind it: the camera stays where it is and the obstacle is dithered.
			// Anything thicker, or a camera place inside a wall, pulls the arm in to the wall.
			bool bLookThrough = false;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(CameraArmSpot_AF), false, GetOwner());
			const bool bSpotFree = World && !World->OverlapAnyTestByObjectType(Desired, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldStatic), FCollisionShape::MakeSphere(ProbeSize), Params);
			FHitResult Back;
			if (bSpotFree && SweepStill(Desired, LaggedOrigin, ProbeSize, Back))
			{
				bLookThrough = FullLength - Hit.Distance - Back.Distance <= MaxSeeThrough;
			}
			if (!bLookThrough)
			{
				Allowed = Hit.Distance;
			}
		}
	}

	// In at once (never a view from inside a wall), out slowly (no jump when a wall is passed).
	SmoothedLength = SmoothedLength < 0.0f || Allowed < SmoothedLength ? Allowed : FMath::FInterpTo(SmoothedLength, Allowed, Delta, ReleaseSpeed);
	const FVector Result = LaggedOrigin + Direction * SmoothedLength;
	UnfixedCameraPosition = Desired;
	bIsCameraFixed = SmoothedLength < FullLength - 1.0f;

	// Something of the still world between the camera and the hero: the materials dither it away around the hero.
	FHitResult Between;
	bViewBlocked = SweepStill(Result, FocusPoint, 8.0f, Between);

	const FTransform WorldCamTM(DesiredRot, Result);
	const FTransform RelCamTM = WorldCamTM.GetRelativeTransform(GetComponentTransform());
	RelativeSocketLocation = RelCamTM.GetLocation();
	RelativeSocketRotation = RelCamTM.GetRotation();
	UpdateChildTransforms();
}
