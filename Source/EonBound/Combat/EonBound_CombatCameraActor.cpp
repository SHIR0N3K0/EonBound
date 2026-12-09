// Fill out your copyright notice in the Description page of Project Settings.


#include "EonBound/Combat/EonBound_CombatCameraActor.h"

#include "Camera/CameraComponent.h"


AEonBound_CombatCameraActor::AEonBound_CombatCameraActor()
{
	PrimaryActorTick.bCanEverTick = true;
	GetCameraComponent()->SetConstraintAspectRatio(false);
}

void AEonBound_CombatCameraActor::BeginPlay()
{
	Super::BeginPlay();
	
	BasePose = GetCurrentPose();
	
	UE_LOG(LogTemp, Warning, TEXT("[Camera] Base pose memorized: %s"), *BasePose.Location.ToString());
}

FCameraPoses AEonBound_CombatCameraActor::GetCurrentPose() const
{
	FCameraPoses Pose;
	Pose.Location = GetActorLocation();
	Pose.Rotation = GetActorRotation();
	Pose.FieldOfView = GetCameraComponent()->FieldOfView;
	return Pose;
}

void AEonBound_CombatCameraActor::BlendToPose(const FCameraPoses& Pose, float BlendTime)
{
	StartLocation = GetActorLocation();
	StartRotation = GetActorQuat();
	StartFOV = GetCameraComponent()->FieldOfView;
	
	TargetPose = Pose;
	BlendElapsedTime = 0.0f;
	BlendDuration = FMath::Max(BlendTime, 0.0f);
	
	if (BlendDuration <= KINDA_SMALL_NUMBER)
	{
		ApplyBlend(1.0f);
		bBlending = false;
		return;
	}
	
	bBlending = true;
}

void AEonBound_CombatCameraActor::BlendToBase(float BlendTime)
{
	BlendToPose(BasePose, BlendTime);
}

void AEonBound_CombatCameraActor::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	
	if (!bBlending)
	{
		return;
	}
	
	BlendElapsedTime += DeltaTime;
	
	// Calculer le pourcentage de progression du blend
	const float TimeProgression = FMath::Clamp(BlendElapsedTime / BlendDuration, 0.0f, 1.0f);
	const float Alpha = FMath::InterpEaseInOut(0.0f, 1.0f, TimeProgression, 2.0f);
	
	ApplyBlend(Alpha);
	
	if (TimeProgression >= 1.0f)
	{
		bBlending = false;
		return;
	}
}

void AEonBound_CombatCameraActor::ApplyBlend(float Alpha)
{
	const FVector NewLocation = FMath::Lerp(StartLocation, TargetPose.Location, Alpha);
	const FQuat NewRotation = FQuat::Slerp(StartRotation, TargetPose.Rotation.Quaternion(), Alpha);
	
	SetActorLocationAndRotation(NewLocation, NewRotation);
	GetCameraComponent()->SetFieldOfView(FMath::Lerp(StartFOV, TargetPose.FieldOfView, Alpha));
}