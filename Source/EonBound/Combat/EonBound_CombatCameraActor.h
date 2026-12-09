// Fill out your copyright notice in the Description page of Project Settings.

#pragma once

#include "CoreMinimal.h"
#include "Camera/CameraActor.h"
#include "EonBound_CombatCameraActor.generated.h"

USTRUCT(BlueprintType)
struct FCameraPoses
{
	GENERATED_BODY()
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	FVector Location = FVector::ZeroVector;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	FRotator Rotation = FRotator::ZeroRotator;
	
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Camera")
	float FieldOfView = 90.0f;
};
/**
 * 
 */
UCLASS()
class EONBOUND_API AEonBound_CombatCameraActor : public ACameraActor
{
	GENERATED_BODY()
	
public:
	AEonBound_CombatCameraActor();
	
	virtual void Tick( float DeltaTime ) override;
	
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void BlendToPose(const FCameraPoses& Pose, float BlendTime = 0.6f);
	
	// Glisse vers le plan large mémorisé au lancement.
	UFUNCTION(BlueprintCallable, Category = "Camera")
	void BlendToBase(float BlendTime = 0.6f);
	
	const FCameraPoses& GetBasePose() const { return BasePose; }
	
	FCameraPoses GetCurrentPose() const;
	
protected:
	virtual void BeginPlay() override;
	
private:
	// Applique l'interpolation pour un Alpha entre 0 (départ) et 1 (arrivée).
	void ApplyBlend(float Alpha);
	
	FCameraPoses BasePose;
	
	FVector StartLocation = FVector::ZeroVector;
	FQuat StartRotation = FQuat::Identity;
	float StartFOV = 90.f;
	FCameraPoses TargetPose;
	
	bool bBlending = false;
	float BlendElapsedTime = 0.0f;
	float BlendDuration = 0.0f;
	
};
